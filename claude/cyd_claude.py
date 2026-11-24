#!/usr/bin/python3
"""Reports Claude Code plan usage and activity to the CYD bridge.

`statusline` reads the statusline JSON and prints a short line. `hook` reads a hook event and prints
nothing (hook output can end up in Claude's context). Only percentages, reset times, a hash of the
session id and a state word are ever sent. Failures are silent: this must never get in Claude's way.
"""
import hashlib
import json
import os
import sys
import time
import urllib.request

HOME = os.path.expanduser("~/.config/cyd")
CONFIG = os.path.join(HOME, "claude.json")
LAST = os.path.join(HOME, "claude-usage.json")
RESEND_S = 30


def usage_from(status):
    limits = status.get("rate_limits") or {}
    out = {}
    for key, name in (("five_hour", "five"), ("seven_day", "week")):
        window = limits.get(key) or {}
        if isinstance(window.get("used_percentage"), (int, float)):
            out[name + "_pct"] = round(float(window["used_percentage"]), 1)
            out[name + "_reset"] = window.get("resets_at")
    return out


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


def send(payload):
    """Posts from a detached child so Claude Code never waits on the network."""
    if os.fork():
        return
    try:
        os.setsid()
        null = os.open(os.devnull, os.O_RDWR)
        for fd in (0, 1, 2):
            os.dup2(null, fd)
        with open(CONFIG) as f:
            config = json.load(f)
        request = urllib.request.Request(
            config["url"].rstrip("/") + "/v1/claude", json.dumps(payload).encode(),
            {"Content-Type": "application/json", "Authorization": "Bearer " + config["token"]})
        urllib.request.urlopen(request, timeout=3).close()
    finally:
        os._exit(0)


def statusline(status):
    usage = usage_from(status)
    print(line_for(usage), flush=True)
    if not usage:
        return
    try:
        with open(LAST) as f:
            same = json.load(f) == usage
        if same and time.time() - os.path.getmtime(LAST) < RESEND_S:
            return
    except (OSError, ValueError):
        pass
    with open(LAST, "w") as f:
        json.dump(usage, f)
    send({"usage": usage})


def main():
    try:
        data = json.load(sys.stdin)
        if sys.argv[1:] == ["statusline"]:
            statusline(data)
        else:
            state = state_from(data)
            if state:
                send({"session": session_hash(data), "state": state})
    except Exception:
        pass


if __name__ == "__main__":
    main()
