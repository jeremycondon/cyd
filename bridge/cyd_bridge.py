"""Serves one small JSON feed per CYD package, built from Prometheus. Standard library only."""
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

MAX_FEED_BYTES = 8192
MAX_DISKS = 5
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
    rows = {}
    for (device, mount), (size, fstype) in _by_mount(size_result).items():
        if (device, mount) not in avail or not (math.isfinite(size) and size > 0):
            continue
        free = avail[(device, mount)][0]
        if not math.isfinite(free):
            continue
        used = size - free
        if fstype == "zfs":
            pool = device.split("/")[0]
            old = rows.get(pool, {"label": pool, "used": 0, "free": 0})
            rows[pool] = {"label": pool, "used": old["used"] + used, "free": max(old["free"], free)}
        elif device not in rows or len(mount) < len(rows[device]["label"]):
            rows[device] = {"label": mount, "used": used, "free": free}
    big = [r for r in rows.values() if r["used"] + r["free"] >= MIN_DISK_BYTES]
    out = [{"mount": r["label"][:32], "pct": round(100 * r["used"] / (r["used"] + r["free"]), 1)} for r in big]
    return sorted(out, key=lambda r: -r["pct"])[:MAX_DISKS]


def _series(result):
    if not result:
        return []
    return [_number(v) for _, v in result[0]["values"]][-TREND_POINTS:]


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
    feed = {
        "v": 1, "ok": good > 0, "host": config["host"],
        "cpu": out["cpu"], "mem": out["mem"], "load1": out["load1"], "uptime_s": out["uptime_s"],
        "disks": out["disks"] or [],
        "net": {"rx_bps": out["rx"], "tx_bps": out["tx"]},
        "disk_io": {"read_bps": out["read"], "write_bps": out["write"]},
        "trend": {k: out["t_" + k] or [] for k in ("cpu", "mem", "rx", "tx", "read", "write")},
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
        self.build, self.lock, self.at, self.body = build, threading.Lock(), 0.0, b""

    def get(self):
        with self.lock:
            if not self.body or time.monotonic() - self.at > CACHE_S:
                self.body, self.at = encode_feed(self.build()), time.monotonic()
            return self.body


def make_handler(feeds):
    class Handler(BaseHTTPRequestHandler):
        timeout = 10

        def do_GET(self):
            path = self.path.split("?")[0]
            name = path.removeprefix("/v1/feed/")
            if path == "/healthz":
                self.reply(200, b"ok", "text/plain")
            elif name != path and name in feeds:
                self.reply(200, feeds[name].get(), "application/json")
            else:
                self.reply(404, b"not found", "text/plain")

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
    feeds = {name: cache for name in config["packages"]}
    port = int(os.environ.get("PORT", "8787"))
    logging.info("serving %s on :%d", ", ".join(feeds), port)
    ThreadingHTTPServer(("", port), make_handler(feeds)).serve_forever()


if __name__ == "__main__":
    main()
