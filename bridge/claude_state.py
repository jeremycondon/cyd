"""What Claude Code last reported: plan usage, and whether each session is running, waiting or idle."""
import math
import threading
import time

STATES = ("running", "waiting", "idle", "ended")
SILENT_S = {"running": 900, "waiting": 3600, "idle": 3600}
MAX_SESSIONS = 64
USAGE_KEYS = ("five_pct", "five_reset", "week_pct", "week_reset")


def _is_number(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool) and math.isfinite(v)


class ClaudeState:
    def __init__(self, clock=time.time):
        self.clock, self.lock = clock, threading.Lock()
        self.usage, self.usage_at, self.sessions = {}, None, {}

    def update(self, message):
        """Returns False if the message is not understood."""
        if not isinstance(message, dict):
            return False
        if "usage" in message:
            usage = message["usage"]
            if not isinstance(usage, dict):
                return False
            clean = {k: usage[k] for k in USAGE_KEYS if usage.get(k) is not None}
            if not clean or not all(_is_number(v) for v in clean.values()):
                return False
            with self.lock:
                self.usage, self.usage_at = clean, self.clock()
            return True
        session, state = message.get("session"), message.get("state")
        if not isinstance(session, str) or not 0 < len(session) <= 32 or state not in STATES:
            return False
        with self.lock:
            self.sessions.pop(session, None)
            if state != "ended":
                self.sessions[session] = (state, self.clock())
            while len(self.sessions) > MAX_SESSIONS:
                self.sessions.pop(next(iter(self.sessions)))  # oldest report
        return True

    def feed(self):
        with self.lock:
            now = self.clock()
            live = [s for s, at in self.sessions.values() if now - at <= SILENT_S[s]]
            out = {"state": next((s for s in ("waiting", "running", "idle") if s in live), "unknown"),
                   "running": live.count("running"), "waiting": live.count("waiting")}
            for name in ("five", "week"):
                pct, reset = self.usage.get(name + "_pct"), self.usage.get(name + "_reset")
                if pct is not None and reset is not None and reset <= now:
                    pct = 0  # the window rolled over since the last report
                out[name + "_pct"] = pct
                out[name + "_reset_s"] = None if reset is None else max(0, int(reset - now))
            out["age_s"] = None if self.usage_at is None else int(now - self.usage_at)
            return out
