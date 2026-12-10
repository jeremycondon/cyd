"""Serves one small JSON feed per CYD package, built from Prometheus. Standard library only."""
import hmac
import json
import logging
import math
import os
import threading
import time
import urllib.parse
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from claude_state import ClaudeState

MAX_FEED_BYTES = 8192
MAX_DISKS = 5
MAX_VOLUMES = 3  # listed under their ZFS pool
MIN_DISK_BYTES = 5e9  # hides /boot and friends
TREND_POINTS = 30
TREND_STEP_S = 120
CACHE_S = 10
QUERY_TIMEOUT_S = 2

CPU = '100 * (1 - avg(rate(node_cpu_seconds_total{mode="idle"}[5m])))'
MEM = "100 * (1 - sum(node_memory_MemAvailable_bytes) / sum(node_memory_MemTotal_bytes))"
REAL_FS = '{fstype!~"tmpfs|overlay|squashfs|ramfs|devtmpfs|efivarfs|vfat"}'
FS_SIZE = f"node_filesystem_size_bytes{REAL_FS}"
FS_AVAIL = f"node_filesystem_avail_bytes{REAL_FS}"
NET = 'sum(rate(node_network_%s_bytes_total{device!~"lo|veth.*|docker.*|br-.*"}[2m]))'
DISK_IO = 'sum(rate(node_disk_%s_bytes_total{device!~"loop.*|dm-.*|md.*|zd.*|zram.*|sr.*"}[2m]))'
LOAD = "max(node_load1)"
UPTIME = "max(node_time_seconds - node_boot_time_seconds)"
MAX_DNS = 2
DNS_PROBE = 'min by (instance) (probe_success{job="dns-probe"})'
DNS_STATUS = "min by (instance) (pihole_status)"
# Single probes spike to 100 ms; the median of the last ~5 keeps the screen and alert steady.
DNS_CACHED = ('1000 * max by (instance) (quantile_over_time(0.5, '
              'probe_dns_duration_seconds{job="dns-probe",kind="cached",phase="request"}[10m]))')
DNS_BLOCKED = "max by (instance) (pihole_ads_percentage_today)"
DNS_QPS = "sum by (instance) (pihole_request_rate)"
# Unused upstreams report 0, which would drag the average down.
DNS_UP_MS = ('1000 * avg by (instance) '
             '(pihole_forward_destinations_responsetime{destination!~"cache|blocklist"} > 0)')
DNS_QUERIES = {"probe": DNS_PROBE, "status": DNS_STATUS, "cached": DNS_CACHED,
               "blocked": DNS_BLOCKED, "qps": DNS_QPS, "upstream": DNS_UP_MS}


def _number(text):
    n = float(text)
    return round(n, 1) if math.isfinite(n) else None


def _scalar(result):
    return _number(result[0]["value"][1]) if result else None


def _by_mount(result):
    return {(r["metric"].get("device", "?"), r["metric"].get("mountpoint", "?")):
            (float(r["value"][1]), r["metric"].get("fstype", "")) for r in result}


def _disks(size_result, avail_result):
    """One row per ZFS pool or device. Datasets in a pool share the same free space, so a pool is
    its datasets' combined use against that one free amount."""
    avail = _by_mount(avail_result)
    rows, volumes = {}, {}
    for (device, mount), (size, fstype) in _by_mount(size_result).items():
        if (device, mount) not in avail or not (math.isfinite(size) and size > 0):
            continue
        free = avail[(device, mount)][0]
        if not math.isfinite(free):
            continue
        used = size - free
        if fstype == "zfs":
            pool, _, volume = device.partition("/")
            if volume and size > 0:
                volumes.setdefault(pool, []).append(
                    {"mount": volume[:32], "pct": round(100 * used / size, 1), "sub": True})
            old = rows.get(pool, {"label": pool, "used": 0, "free": 0})
            rows[pool] = {"label": pool, "used": old["used"] + used, "free": max(old["free"], free)}
        elif device not in rows or len(mount) < len(rows[device]["label"]):
            rows[device] = {"label": mount, "used": used, "free": free}
    big = [r for r in rows.values() if r["used"] + r["free"] >= MIN_DISK_BYTES]
    big.sort(key=lambda r: -r["used"] / (r["used"] + r["free"]))
    out = []
    for r in big[:MAX_DISKS]:
        out.append({"mount": r["label"][:32], "pct": round(100 * r["used"] / (r["used"] + r["free"]), 1)})
        out += sorted(volumes.get(r["label"], []), key=lambda v: -v["pct"])[:MAX_VOLUMES]
    return out


def _series(result):
    if not result:
        return []
    return [_number(v) for _, v in result[0]["values"]][-TREND_POINTS:]


def _by_instance(result):
    return {r["metric"]["instance"]: _number(r["value"][1]) for r in result if "instance" in r["metric"]}


def _dns(results, trend):
    """One row per Pi-hole. Down means its probe failed or is missing, or blocking is off. A missing
    status is not down: that is the exporter's trouble, and the probe already catches a dead resolver."""
    values = {key: _by_instance(results.get(key, [])) for key in DNS_QUERIES}
    trends = {r["metric"]["instance"]: [_number(v) for _, v in r["values"]][-TREND_POINTS:]
              for r in trend if "instance" in r["metric"]}
    names = sorted(set().union(*values.values()))[:MAX_DNS]
    return [{"name": n[:16], "up": values["probe"].get(n) == 1 and values["status"].get(n, 1) == 1,
             "cached_ms": values["cached"].get(n), "blocked_pct": values["blocked"].get(n),
             "qps": values["qps"].get(n), "upstream_ms": values["upstream"].get(n),
             "trend_qps": trends.get(n, [])} for n in names]


def find_alerts(feed, thresholds):
    found = []

    def check(value, kind, screen, label):
        if value is None:
            return
        warn, crit = thresholds[kind]
        if value >= warn:
            found.append({"screen": screen, "sev": "crit" if value >= crit else "warn",
                          "text": f"{label} {value:.0f}%"})

    check(feed["cpu"], "cpu", "server", "CPU")
    check(feed["mem"], "mem", "server", "Memory")
    for d in feed["disks"]:
        check(d["pct"], "disk", "disks", d["mount"])
    for d in feed.get("dns", []):
        if not d["up"]:
            found.append({"screen": "dns", "sev": "crit", "text": f"{d['name']} down"})
        elif d["cached_ms"] is not None and d["cached_ms"] > thresholds.get("dns_ms", 50):
            found.append({"screen": "dns", "sev": "warn", "text": f"{d['name']} slow"})
    return sorted(found, key=lambda a: a["sev"] != "crit")


def build_feed(query, query_range, config):
    jobs = {
        "cpu": lambda: _scalar(query(CPU)),
        "mem": lambda: _scalar(query(MEM)),
        "load1": lambda: _scalar(query(LOAD)),
        "uptime_s": lambda: _scalar(query(UPTIME)),
        "rx": lambda: _scalar(query(NET % "receive")),
        "tx": lambda: _scalar(query(NET % "transmit")),
        "read": lambda: _scalar(query(DISK_IO % "read")),
        "write": lambda: _scalar(query(DISK_IO % "written")),
        "disks": lambda: _disks(query(FS_SIZE), query(FS_AVAIL)),
        "t_cpu": lambda: _series(query_range(CPU)),
        "t_mem": lambda: _series(query_range(MEM)),
        "t_rx": lambda: _series(query_range(NET % "receive")),
        "t_tx": lambda: _series(query_range(NET % "transmit")),
        "t_read": lambda: _series(query_range(DISK_IO % "read")),
        "t_write": lambda: _series(query_range(DISK_IO % "written")),
        **{"dns_" + k: (lambda q=q: query(q)) for k, q in DNS_QUERIES.items()},
        "dns_trend": lambda: query_range(DNS_QPS),
    }
    out, good = {}, 0
    with ThreadPoolExecutor(len(jobs)) as pool:
        futures = {name: pool.submit(job) for name, job in jobs.items()}
    for name, future in futures.items():
        try:
            out[name] = future.result()
            good += 1
        except Exception as e:  # one bad query must not take down the feed
            logging.warning("%s: %s", name, e)
            out[name] = None
    # One failed DNS query leaves the list empty, so Prometheus trouble never reads as a Pi-hole outage.
    dns = [out["dns_" + k] for k in DNS_QUERIES] + [out["dns_trend"]]
    dns = [] if None in dns else _dns(dict(zip(DNS_QUERIES, dns)), out["dns_trend"])
    feed = {
        "v": 1, "ok": good > 0, "host": config["host"],
        "cpu": out["cpu"], "mem": out["mem"], "load1": out["load1"], "uptime_s": out["uptime_s"],
        "disks": out["disks"] or [],
        "net": {"rx_bps": out["rx"], "tx_bps": out["tx"]},
        "disk_io": {"read_bps": out["read"], "write_bps": out["write"]},
        "trend": {k: out["t_" + k] or [] for k in ("cpu", "mem", "rx", "tx", "read", "write")},
        "dns": dns,
    }
    feed["alerts"] = find_alerts(feed, config["thresholds"])
    return feed


def encode_feed(feed):
    return json.dumps(feed, separators=(",", ":"), allow_nan=False).encode()


class Prometheus:
    def __init__(self, url):
        self.url = url.rstrip("/")

    def _get(self, path, **params):
        full = f"{self.url}/api/v1/{path}?{urllib.parse.urlencode(params)}"
        with urllib.request.urlopen(full, timeout=QUERY_TIMEOUT_S) as r:
            body = json.load(r)
        if body.get("status") != "success":
            raise RuntimeError(body.get("error", "query failed"))
        return body["data"]["result"]

    def query(self, promql):
        return self._get("query", query=promql)

    def query_range(self, promql):
        now = int(time.time())
        return self._get("query_range", query=promql, end=now, step=TREND_STEP_S,
                         start=now - TREND_STEP_S * (TREND_POINTS - 1))


class Cache:
    """One Prometheus refresh serves every device."""

    def __init__(self, build):
        self.build, self.lock, self.at, self.feed = build, threading.Lock(), 0.0, None

    def get(self):
        with self.lock:
            if self.feed is None or time.monotonic() - self.at > CACHE_S:
                self.feed, self.at = self.build(), time.monotonic()
            return self.feed


def make_handler(feeds, claude, token):
    class Handler(BaseHTTPRequestHandler):
        timeout = 10

        def do_GET(self):
            path = self.path.split("?")[0]
            name = path.removeprefix("/v1/feed/")
            if path == "/healthz":
                self.reply(200, b"ok", "text/plain")
            elif name != path and name in feeds:
                self.reply(200, encode_feed(feeds[name]()), "application/json")
            else:
                self.reply(404, b"not found", "text/plain")

        def do_POST(self):
            if self.path != "/v1/claude":
                return self.reply(404, b"not found", "text/plain")
            sent = self.headers.get("Authorization", "").encode()
            if not token or not hmac.compare_digest(sent, b"Bearer " + token.encode()):
                return self.reply(403, b"forbidden", "text/plain")
            try:
                length = int(self.headers.get("Content-Length", "0"))
                if not 0 < length <= 2048:
                    raise ValueError("length")
                good = claude.update(json.loads(self.rfile.read(length)))
            except (ValueError, RecursionError):
                good = False
            self.reply(204 if good else 400, b"", "text/plain")

        def reply(self, status, body, kind):
            self.send_response(status)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *args):
            pass

    return Handler


def main():
    logging.basicConfig(level=logging.INFO)
    config = json.loads((Path(__file__).parent / "config.json").read_text())
    prom = Prometheus(os.environ.get("PROMETHEUS_URL", "http://prometheus:9090"))
    cache = Cache(lambda: build_feed(prom.query, prom.query_range, config))
    claude = ClaudeState()
    feeds = {name: cache.get for name in config["packages"]}
    # Claude status is added per request so it is never as old as the Prometheus cache.
    feeds["desk"] = lambda: {**cache.get(), "claude": claude.feed()}
    token = os.environ.get("CYD_TOKEN", "")
    port = int(os.environ.get("PORT", "8787"))
    logging.info("serving %s on :%d", ", ".join(feeds), port)
    ThreadingHTTPServer(("", port), make_handler(feeds, claude, token)).serve_forever()


if __name__ == "__main__":
    main()
