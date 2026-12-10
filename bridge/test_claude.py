import unittest

from claude_state import ClaudeState


class T(unittest.TestCase):
    def setUp(self):
        self.now = 1000.0
        self.c = ClaudeState(clock=lambda: self.now)

    def put(self, session, state):
        self.assertTrue(self.c.update({"session": session, "state": state}))

    def test_nothing_reported(self):
        self.assertEqual(self.c.feed(), {"state": "unknown", "running": 0, "waiting": 0, "five_pct": None,
                                         "five_reset_s": None, "week_pct": None, "week_reset_s": None, "age_s": None})

    def test_usage_with_age_and_countdown(self):
        self.c.update({"usage": {"five_pct": 42, "five_reset": 4600, "week_pct": 18, "week_reset": 900}})
        self.now += 100
        f = self.c.feed()
        self.assertEqual((f["five_pct"], f["five_reset_s"], f["age_s"]), (42, 3500, 100))
        self.assertEqual((f["week_pct"], f["week_reset_s"]), (0, 0))  # its window has already reset

    def test_waiting_beats_running_beats_idle(self):
        self.put("a", "idle")
        self.assertEqual(self.c.feed()["state"], "idle")
        self.put("b", "running")
        self.assertEqual(self.c.feed()["state"], "running")
        self.put("c", "waiting")
        self.assertEqual((self.c.feed()["state"], self.c.feed()["running"], self.c.feed()["waiting"]), ("waiting", 1, 1))

    def test_ended_session_is_forgotten(self):
        self.put("a", "running")
        self.put("a", "ended")
        self.assertEqual(self.c.feed()["state"], "unknown")

    def test_silent_running_session_expires(self):  # interrupts and crashes send no Stop
        self.put("a", "running")
        self.now += 901
        self.assertEqual(self.c.feed()["running"], 0)

    def test_garbage_is_rejected(self):
        for bad in ([], {}, {"state": "running"}, {"session": "a", "state": "dancing"}, {"session": "a" * 99, "state": "idle"},
                    {"session": 5, "state": "idle"}, {"usage": {"five_pct": "high"}}, {"usage": {"five_pct": float("nan")}},
                    {"usage": {"five_pct": True}}, {"usage": 3}):
            self.assertFalse(self.c.update(bad), bad)

    def test_session_count_is_bounded(self):
        for i in range(500):
            self.put(f"s{i}", "idle")
        self.assertLessEqual(len(self.c.sessions), 64)


if __name__ == "__main__":
    unittest.main()
