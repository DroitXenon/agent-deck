"""Turns Claude Code events into the snapshot shown on the device."""
import os
import subprocess
import time

DONE_FOR = 60          # "Done" fades to "Idle" after this long
STALE_AFTER = 15 * 60  # busy with no events: probably interrupted, call it idle
DROP_AFTER = 12 * 3600
MAX_SESSIONS = 6
ASKING = {"AskUserQuestion", "ExitPlanMode"}  # tools that wait for the user
BUSY = {"thinking", "tool"}


class Session:
    def __init__(self, sid, at):
        self.id = sid
        self.cwd = None
        self.model = None
        self.context = None
        self.cost = None
        self.status = "idle"
        self.tool = None
        self.started = None   # start of the turn
        self.ended = None
        self.last = at        # last hook event, orders the list and ages status


class Deck:
    def __init__(self):
        self.sessions = {}
        self.limits = {}

    def handle(self, m):
        sid, event = m.get("session"), m.get("event")
        at = m.get("at") or time.time()
        if not sid:
            return
        if event == "SessionEnd":
            self.sessions.pop(sid, None)
            return
        s = self.sessions.get(sid)
        if s is None:
            s = self.sessions[sid] = Session(sid, at)
        if m.get("cwd") and (event == "StatusLine" or not s.cwd):
            s.cwd = m["cwd"]
        if event == "StatusLine":
            for key in ("model", "context", "cost"):
                if m.get(key) is not None:
                    setattr(s, key, m[key])
            for key in ("five_hour", "seven_day"):
                self._limit(key, m.get(key) or {})
            return
        if at < s.last:
            return  # hooks are separate processes and can arrive out of order
        self._status(s, event, m, at)
        s.last = at

    def _limit(self, key, new):
        used, resets = new.get("used"), new.get("resets_at")
        if used is None or not resets:
            return
        old = self.limits.get(key)
        # Idle sessions repeat old readings: newest window wins, then the highest.
        if old is None or resets > old[1] or (resets == old[1] and used > old[0]):
            self.limits[key] = (used, resets)

    def _status(self, s, event, m, at):
        tool = m.get("tool")
        if m.get("subagent"):
            # Background agents only matter when they need the user, or no longer do.
            if event == "PermissionRequest":
                s.status, s.tool = "input", tool
            elif s.status == "input" and event in ("PreToolUse", "PostToolUse", "PostToolUseFailure"):
                s.status, s.tool = "thinking", None
            return
        if event == "UserPromptSubmit":
            s.status, s.tool, s.started, s.ended = "thinking", None, at, None
        elif event == "PreToolUse":
            s.status, s.tool = ("input" if tool in ASKING else "tool"), tool
        elif event in ("PostToolUse", "PostToolUseFailure", "ElicitationResult"):
            s.status, s.tool = "thinking", None
        elif event in ("PermissionRequest", "Elicitation"):
            s.status, s.tool = "input", tool
        elif event == "Notification":
            if m.get("kind") in ("permission_prompt", "elicitation_dialog"):
                s.status = "input"
            return
        elif event in ("Stop", "StopFailure"):
            s.status, s.tool, s.ended = ("done" if event == "Stop" else "error"), None, at
            return
        elif event == "SessionStart":
            if s.status not in BUSY:  # also fires after compaction mid-turn
                s.status, s.tool, s.started, s.ended = "idle", None, None, None
            return
        else:
            return
        if s.started is None:
            s.started = at
        s.ended = None

    def tick(self, now):
        for sid, s in list(self.sessions.items()):
            quiet = now - s.last
            if quiet > DROP_AFTER:
                del self.sessions[sid]
            elif (s.status == "done" and quiet > DONE_FOR) or (s.status in BUSY and quiet > STALE_AFTER):
                s.status, s.tool, s.started, s.ended = "idle", None, None, None

    def snapshot(self, now, branch_of):
        self.tick(now)
        order = sorted(self.sessions.values(), key=lambda s: (s.status != "input", -s.last))
        out = {"v": 1, "sessions": []}
        for s in order[:MAX_SESSIONS]:
            elapsed = None if s.started is None else max(0, int((s.ended or now) - s.started))
            row = {
                "id": s.id[:11],
                "project": text(os.path.basename((s.cwd or "").rstrip("/")) or "unknown", 31),
                "branch": text(branch_of(s.cwd) if s.cwd else "", 31),
                "model": text(s.model or "", 23),
                "status": s.status,
                "tool": text(tool_name(s.tool), 23),
                "running": s.ended is None and s.started is not None,
            }
            if elapsed is not None:
                row["elapsed"] = elapsed
            if s.context is not None:
                row["context"] = round(s.context)
            if s.cost is not None:
                row["cost"] = round(s.cost, 2)
            out["sessions"].append(row)
        for key, (used, resets) in self.limits.items():
            if resets > now:
                out[key] = {"used": round(used), "resets_in": int(resets - now)}
        return out


def text(value, limit):
    """The device font is ASCII only."""
    return "".join(c if " " <= c <= "~" else "?" for c in value)[:limit]


def tool_name(tool):
    """mcp__server__do_thing -> do_thing"""
    return (tool or "").rsplit("__", 1)[-1]


class Branches:
    """Current git branch per folder, looked up at most every few seconds."""

    def __init__(self, ttl=5):
        self.ttl, self.cache = ttl, {}

    def __call__(self, cwd):
        now = time.monotonic()
        hit = self.cache.get(cwd)
        if hit and now - hit[0] < self.ttl:
            return hit[1]
        try:
            run = subprocess.run(["git", "-C", cwd, "branch", "--show-current"],
                                 capture_output=True, text=True, timeout=1)
            name = run.stdout.strip() if run.returncode == 0 else ""
        except (OSError, subprocess.SubprocessError):
            name = ""
        self.cache[cwd] = (now, name)
        return name
