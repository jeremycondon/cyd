import json
import unittest

from cyd_bridge import MAX_FEED_BYTES, build_feed, encode_feed, find_alerts

CONFIG = {
    "host": "tank",
    "thresholds": {"disk": [85, 95], "mem": [90, 97], "cpu": [90, 98]},
}


def vec(value, **labels):
    return [{"metric": labels, "value": [0, str(value)]}]


GB = 1e9


def fs(size, avail, device, mount, fstype="ext4"):
    return {"device": device, "mountpoint": mount, "fstype": fstype, "size": size, "avail": avail}


ROOT = fs(100 * GB, 29 * GB, "/dev/sda2", "/")


def fake(overrides=None, disks=None):
    overrides = overrides or {}
    disks = disks or [ROOT]

    def query(promql):
        for key, result in overrides.items():
            if key in promql:
                if isinstance(result, Exception):
                    raise result
                return result
        if "node_cpu" in promql:
            return vec(34.2)
        if "node_memory" in promql:
            return vec(61.0)
        if "node_filesystem" in promql:
            key = "size" if "size_bytes" in promql else "avail"
            return [r for d in disks for r in vec(d[key], **{k: d[k] for k in ("device", "mountpoint", "fstype")})]
        return vec(5)

    return query


def query_range(promql):
    return [{"metric": {}, "values": [[i, "10"] for i in range(30)]}]


def broken(promql):
    raise OSError("prometheus is down")


class BuildFeed(unittest.TestCase):
    def test_healthy(self):
        f = build_feed(fake(), query_range, CONFIG)
        self.assertTrue(f["ok"])
        self.assertEqual((f["v"], f["host"], f["cpu"]), (1, "tank", 34.2))
        self.assertEqual(f["disks"], [{"mount": "/", "pct": 71.0}])
        self.assertEqual(len(f["trend"]["cpu"]), 30)

    def test_one_failed_query_is_null_not_zero(self):
        f = build_feed(fake({"node_memory": OSError("x")}), query_range, CONFIG)
        self.assertIsNone(f["mem"])
        self.assertTrue(f["ok"])

    def test_missing_metric_is_null(self):
        self.assertIsNone(build_feed(fake({"node_memory": []}), query_range, CONFIG)["mem"])

    def test_nan_is_null(self):
        self.assertIsNone(build_feed(fake({"node_memory": vec("NaN")}), query_range, CONFIG)["mem"])

    def test_prometheus_down_is_not_ok(self):
        self.assertFalse(build_feed(broken, broken, CONFIG)["ok"])

    def test_many_mounts_stay_under_the_limit(self):
        disks = [fs(100 * GB, (100 - i * 2) * GB, f"/dev/sd{i}", "/mnt/" + "x" * 60 + str(i)) for i in range(40)]
        f = build_feed(fake(disks=disks), query_range, CONFIG)
        self.assertEqual(len(f["disks"]), 5)
        self.assertEqual(f["disks"][0]["pct"], 78.0)
        self.assertLess(len(encode_feed(f)), MAX_FEED_BYTES)
        json.loads(encode_feed(f))


class Disks(unittest.TestCase):
    def disks(self, *rows):
        return build_feed(fake(disks=list(rows)), query_range, CONFIG)["disks"]

    def test_zfs_datasets_become_one_pool_row(self):
        # 300 used in total, 700 still free and shared by every dataset
        self.assertEqual(self.disks(
            fs(800 * GB, 700 * GB, "tank", "/tank", "zfs"),
            fs(900 * GB, 700 * GB, "tank/media/tv", "/tank/media/tv", "zfs"),
        ), [{"mount": "tank", "pct": 30.0}, {"mount": "media/tv", "pct": 22.2, "sub": True}])

    def test_two_pools_stay_separate(self):
        self.assertEqual([d["mount"] for d in self.disks(
            fs(100 * GB, 10 * GB, "tank", "/tank", "zfs"),
            fs(100 * GB, 50 * GB, "fast/vm", "/fast/vm", "zfs"))], ["tank", "fast", "vm"])

    def test_only_the_three_fullest_volumes_are_listed(self):
        rows = [fs((700 + u) * GB, 700 * GB, f"tank/v{u}", f"/tank/v{u}", "zfs") for u in (10, 50, 30, 40, 20)]
        self.assertEqual([d["mount"] for d in self.disks(*rows)], ["tank", "v50", "v40", "v30"])

    def test_same_device_mounted_twice_is_one_row(self):
        self.assertEqual(self.disks(ROOT, fs(100 * GB, 29 * GB, "/dev/sda2", "/var/lib/x")),
                         [{"mount": "/", "pct": 71.0}])

    def test_small_boot_partitions_are_hidden(self):
        self.assertEqual(len(self.disks(ROOT, fs(1 * GB, 0.1 * GB, "/dev/sda1", "/boot"))), 1)


class Io(unittest.TestCase):
    def test_disk_and_network_rates(self):
        f = build_feed(fake({"node_disk_read": vec(1000), "node_disk_written": vec(2000)}), query_range, CONFIG)
        self.assertEqual(f["disk_io"], {"read_bps": 1000.0, "write_bps": 2000.0})
        for k in ("rx", "tx", "read", "write"):
            self.assertEqual(len(f["trend"][k]), 30)


class Alerts(unittest.TestCase):
    def alerts(self, **feed):
        return find_alerts({"cpu": None, "mem": None, "disks": [], **feed}, CONFIG["thresholds"])

    def test_disk_crit_and_warn(self):
        self.assertEqual(self.alerts(disks=[{"mount": "/data", "pct": 96.0}]),
                         [{"screen": "disks", "sev": "crit", "text": "/data 96%"}])
        self.assertEqual(self.alerts(disks=[{"mount": "/", "pct": 90.0}])[0]["sev"], "warn")

    def test_crit_sorts_first(self):
        a = self.alerts(cpu=91.0, disks=[{"mount": "/", "pct": 99.0}])
        self.assertEqual([x["sev"] for x in a], ["crit", "warn"])
        self.assertEqual(a[1]["screen"], "server")

    def test_missing_values_do_not_alert(self):
        self.assertEqual(self.alerts(), [])


if __name__ == "__main__":
    unittest.main()
