"""Adds Agent Deck to Claude Code's settings, next to existing hooks.

Shows the diff only. Use --apply to write it (a backup is kept) and --remove
to take Agent Deck out again (also needs --apply).
"""
import difflib
import json
import os
import shlex
import shutil
import sys
import time

BRIDGE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "bridge")
SETTINGS = os.path.expanduser("~/.claude/settings.json")
HOOK = "/usr/bin/env python3 -S -E " + shlex.quote(os.path.join(BRIDGE, "hook.py"))
WRAPPER = shlex.quote(os.path.join(BRIDGE, "statusline.sh"))
EVENTS = ["SessionStart", "SessionEnd", "UserPromptSubmit", "PreToolUse", "PostToolUse", "PostToolUseFailure",
          "PermissionRequest", "Notification", "Elicitation", "ElicitationResult", "Stop", "StopFailure"]


def change(settings, remove):
    hooks = settings.setdefault("hooks", {})
    for event in EVENTS:
        groups = hooks.get(event, [])
        groups = [g for g in groups if [h.get("command") for h in g.get("hooks", [])] != [HOOK]]
        if not remove:
            groups.append({"hooks": [{"type": "command", "command": HOOK, "timeout": 5}]})
        if groups:
            hooks[event] = groups
        else:
            hooks.pop(event, None)
    line = settings.get("statusLine") or {"type": "command", "command": ""}
    original = line["command"]
    if original.startswith(WRAPPER):
        original = original[len(WRAPPER):].strip()
    line["command"] = original if remove else f"{WRAPPER} {original}".strip()
    if line["command"]:
        settings["statusLine"] = line
    else:
        settings.pop("statusLine", None)


def main():
    with open(SETTINGS) as f:
        before = f.read()
    settings = json.loads(before)
    change(settings, "--remove" in sys.argv)
    after = json.dumps(settings, indent=2, ensure_ascii=False) + "\n"
    sys.stdout.writelines(difflib.unified_diff(before.splitlines(True), after.splitlines(True),
                                               "settings.json", "settings.json (new)", n=1))
    if "--apply" in sys.argv:
        backup = SETTINGS + time.strftime(".agent-deck-backup-%Y%m%d-%H%M%S")
        shutil.copy2(SETTINGS, backup)
        temp = SETTINGS + ".agent-deck-tmp"
        with open(temp, "w") as f:
            f.write(after)
        shutil.copymode(SETTINGS, temp)
        os.replace(temp, os.path.realpath(SETTINGS))
        print("\nApplied. Backup:", backup)
    else:
        print("\nNothing was changed. Add --apply to write this.")


main()
