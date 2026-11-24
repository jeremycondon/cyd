#!/bin/bash
# Installs the reporter and merges the statusline and hooks into Claude Code's user settings.
# Usage: claude/install.sh <bridge-url>      Safe to rerun. Keeps a backup of settings.json.
set -euo pipefail
url="${1:?usage: claude/install.sh <bridge-url>}"
here="$(cd "$(dirname "$0")" && pwd)"
dir="$HOME/.config/cyd"
settings="$HOME/.claude/settings.json"
umask 077
mkdir -p "$dir"
cp "$here/cyd_claude.py" "$dir/cyd_claude.py"
token=$(jq -r '.token // empty' "$dir/claude.json" 2>/dev/null || true)
[ -n "$token" ] || token=$(openssl rand -hex 24)
jq -n --arg u "$url" --arg t "$token" '{url:$u, token:$t}' > "$dir/claude.json"
printf 'CYD_TOKEN=%s\n' "$token" > "$dir/bridge.env"
run="/usr/bin/python3 $dir/cyd_claude.py"
if [ "$(jq -r '.statusLine.command // ""' "$settings")" != "" ] && ! jq -e '.statusLine.command | contains("cyd_claude.py")' "$settings" >/dev/null; then
  echo "another statusline is configured; not replacing it" >&2; exit 1
fi
cp "$settings" "$settings.before-cyd"
tmp=$(mktemp)
jq --arg run "$run" '
  def entry($m): {hooks:[{type:"command", command:($run+" hook"), async:true, timeout:10}]} + (if $m then {matcher:$m} else {} end);
  def put($e; $m): .hooks[$e] = ([(.hooks[$e] // [])[] | select((.hooks[0].command // "") | contains("cyd_claude.py") | not)] + [entry($m)]);
  .statusLine = {type:"command", command:($run+" statusline")}
  | put("UserPromptSubmit"; null) | put("PostToolUse"; "*") | put("PreToolUse"; "AskUserQuestion|ExitPlanMode")
  | put("Notification"; null) | put("Stop"; null) | put("SessionEnd"; null)' "$settings" > "$tmp"
jq -e . "$tmp" >/dev/null
cat "$tmp" > "$settings"; rm -f "$tmp"
echo "installed; the bridge needs the CYD_TOKEN line in $dir/bridge.env"
