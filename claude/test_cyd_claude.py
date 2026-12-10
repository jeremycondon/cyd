import datetime
import unittest
from zoneinfo import ZoneInfo

from cyd_claude import line_for, reset_epoch, session_hash, state_from, usage_from

DETROIT = ZoneInfo("America/Detroit")
NOW = datetime.datetime(2026, 12, 7, 9, 0, tzinfo=DETROIT).timestamp()
OUTPUT = """Warning: this sign-in ends between 2026-12-10 and 2026-12-13.
You are currently using your subscription to power your Claude Code usage

Current session: 20% used · resets Dec 7 at 1:10pm (America/Detroit)
Current week (all models): 13% used · resets Dec 8 at 6pm (America/Detroit)

Last 24h · 4 requests · 1 session
  90%  Turn off skills you don't use · 12k tokens per request
"""


def at(*args):
    return int(datetime.datetime(*args, tzinfo=DETROIT).timestamp())


class T(unittest.TestCase):
    def test_usage(self):
        u = usage_from(OUTPUT, NOW)
        self.assertEqual(u, {"five_pct": 20.0, "five_reset": at(2026, 12, 7, 13, 10), "week_pct": 13.0, "week_reset": at(2026, 12, 8, 18)})
        self.assertEqual(line_for(u), "5h 20% · wk 13%")

    def test_resets(self):
        self.assertEqual(reset_epoch(" · resets 8am (America/Detroit)", NOW), at(2026, 12, 8, 8))  # no date: next one
        self.assertEqual(reset_epoch(" · resets Jan 2 at 12am (America/Detroit)", NOW), at(2027, 1, 2, 0))
        self.assertIsNone(reset_epoch("", NOW))
        self.assertIsNone(reset_epoch("resets 1pm (Not/AZone)", NOW))

    def test_missing_usage(self):
        self.assertEqual(usage_from("Not logged in", NOW), {})
        self.assertEqual(line_for({}), "usage n/a")

    def test_states(self):
        for event, want in (({"hook_event_name": "UserPromptSubmit"}, "running"), ({"hook_event_name": "PostToolUse"}, "running"),
                            ({"hook_event_name": "Stop"}, "idle"), ({"hook_event_name": "SessionEnd"}, "ended"),
                            ({"hook_event_name": "Notification", "notification_type": "permission_prompt"}, "waiting"),
                            ({"hook_event_name": "Notification", "notification_type": "idle_prompt"}, None),
                            ({"hook_event_name": "PreToolUse", "tool_name": "AskUserQuestion"}, "waiting"),
                            ({"hook_event_name": "PreToolUse", "tool_name": "Bash"}, None)):
            self.assertEqual(state_from(event), want, event)

    def test_session_is_hashed(self):
        self.assertNotIn("abc", session_hash({"session_id": "abc"}))


if __name__ == "__main__":
    unittest.main()
