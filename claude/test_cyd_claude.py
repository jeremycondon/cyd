import unittest

from cyd_claude import line_for, session_hash, state_from, usage_from


class T(unittest.TestCase):
    def test_usage(self):
        u = usage_from({"rate_limits": {"five_hour": {"used_percentage": 42.04, "resets_at": 5}, "seven_day": {"used_percentage": 0, "resets_at": 9}}})
        self.assertEqual(u, {"five_pct": 42.0, "five_reset": 5, "week_pct": 0.0, "week_reset": 9})
        self.assertEqual(line_for(u), "5h 42% · wk 0%")

    def test_missing_usage(self):
        self.assertEqual(usage_from({}), {})
        self.assertEqual(usage_from({"rate_limits": None}), {})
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
