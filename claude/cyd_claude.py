#!/usr/bin/python3
"""Reports Claude Code plan usage and activity to the CYD bridge.

`statusline` prints a short usage line and, at most once a minute, refreshes usage in the background
from `claude -p /usage`. `hook` reads a hook event and prints nothing (hook output can end up in
Claude's context). Only percentages, reset times, a hash of the
session id and a state word are ever sent. Failures are silent: this must never get in Claude's way.
"""
import datetime
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.request
from zoneinfo import ZoneInfo

HOME = os.path.expanduser("~/.config/cyd")
CONFIG = os.path.join(HOME, "claude.json")
LAST = os.path.join(HOME, "claude-usage.json")
REFRESH_S = 60
CHILD = "CYD_CLAUDE_CHILD"  # set on our own `claude -p`, so its hooks report nothing
WINDOWS = (("five", r"Current session"), ("week", r"Current week \(all models\)"))
MONTHS = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()
RESET = re.compile(r"(?:(\w{3}) (\d{1,2}),? at )?(\d{1,2})(?::(\d\d))?\s*(am|pm) \(([^)]+)\)", re.I)


def reset_epoch(text, now):
    """'Dec 7 at 1:10pm (America/Detroit)' or '1:10pm (America/Detroit)' -> the next such moment."""
    m = RESET.search(text or "")
    if not m:
        return None
    month, day, hour, minute, half, zone = m.groups()
    try:
        tz = ZoneInfo(zone)
    except Exception:
        return None
    local = datetime.datetime.fromtimestamp(now, tz)
    hour = int(hour) % 12 + (12 if half.lower() == "pm" else 0)
    if month:
        if month.title() not in MONTHS:
            return None
        when = local.replace(month=MONTHS.index(month.title()) + 1, day=int(day), hour=hour,
                             minute=int(minute or 0), second=0, microsecond=0)
        if when.timestamp() < now - 86400:  # "Jan 2" seen in late December
            when = when.replace(year=when.year + 1)
    else:
        when = local.replace(hour=hour, minute=int(minute or 0), second=0, microsecond=0)
        if when.timestamp() < now:
            when += datetime.timedelta(days=1)
    return int(when.timestamp())


def usage_from(text, now):
    """Parses the output of `claude -p /usage`."""
    out = {}
    for name, label in WINDOWS:
        m = re.search(rf"^{label}:\s*([\d.]+)% used(.*)$", text, re.M)
        if m:
            out[name + "_pct"] = round(float(m.group(1)), 1)
            out[name + "_reset"] = reset_epoch(m.group(2), now)
    return out


def fetch_usage():
    claude = shutil.which("claude") or os.path.expanduser("~/.local/bin/claude")
    done = subprocess.run([claude, "-p", "/usage"], capture_output=True, text=True, timeout=60,
                          cwd=HOME, env={**os.environ, CHILD: "1"})
    return usage_from(done.stdout, time.time())


def line_for(usage):
    parts = [f"{label} {usage[key]:.0f}%" for label, key in (("5h", "five_pct"), ("wk", "week_pct")) if key in usage]
    return " · ".join(parts) if parts else "usage n/a"


def state_from(event):
    name = event.get("hook_event_name")
    if name == "Notification":
        waiting = event.get("notification_type") in ("permission_prompt", "elicitation_dialog")
        return "waiting" if waiting else None
    if name == "PreToolUse":
        return "waiting" if event.get("tool_name") in ("AskUserQuestion", "ExitPlanMode") else None
    return {"UserPromptSubmit": "running", "PostToolUse": "running", "Stop": "idle", "SessionEnd": "ended"}.get(name)


def session_hash(event):
    return hashlib.sha256(str(event.get("session_id", "")).encode()).hexdigest()[:12]


def detached(work):
    """Runs work in a detached child so Claude Code never waits on it."""
    if os.fork():
        return
    try:
        os.setsid()
        null = os.open(os.devnull, os.O_RDWR)
        for fd in (0, 1, 2):
            os.dup2(null, fd)
        work()
    finally:
        os._exit(0)


def post(payload):
    with open(CONFIG) as f:
        config = json.load(f)
    request = urllib.request.Request(
        config["url"].rstrip("/") + "/v1/claude", json.dumps(payload).encode(),
        {"Content-Type": "application/json", "Authorization": "Bearer " + config["token"]})
    urllib.request.urlopen(request, timeout=3).close()


def refresh():
    usage = fetch_usage()
    if usage:
        with open(LAST, "w") as f:
            json.dump(usage, f)
        post({"usage": usage})


def statusline():
    try:
        with open(LAST) as f:
            usage = json.load(f)
        stale = time.time() - os.path.getmtime(LAST) >= REFRESH_S
    except (OSError, ValueError):
        usage, stale = {}, True
    print(line_for(usage), flush=True)
    if stale:
        os.makedirs(HOME, exist_ok=True)
        with open(LAST, "a"):
            os.utime(LAST)  # claims this refresh, so other sessions' statuslines skip it
        detached(refresh)


def main():
    try:
        if sys.argv[1:] == ["statusline"]:
            statusline()
        elif not os.environ.get(CHILD):
            data = json.load(sys.stdin)
            state = state_from(data)
            if state:
                detached(lambda: post({"session": session_hash(data), "state": state}))
    except Exception:
        pass


if __name__ == "__main__":
    main()
