"""Claude Code hook and status line client.

Reads the event on stdin, keeps only display fields, and hands them to the
bridge over a local socket. Prints nothing and always exits 0, so it can never
change what Claude Code does. Does nothing when the bridge is not running.
"""
import json
import os
import socket
import sys
import time

SOCKET = os.environ.get("AGENT_DECK_SOCKET") or os.path.expanduser("~/.agent-deck/bridge.sock")


def pick(data):
    """The only fields that ever leave this process."""
    out = {
        "at": time.time(),
        "session": data.get("session_id"),
        "event": data.get("hook_event_name") or "StatusLine",
        "cwd": data.get("cwd"),
    }
    if out["event"] == "StatusLine":
        ctx = data.get("context_window") or {}
        out["cwd"] = (data.get("workspace") or {}).get("project_dir") or data.get("cwd")
        out["model"] = (data.get("model") or {}).get("display_name")
        out["context"] = ctx.get("used_percentage")
        out["cost"] = (data.get("cost") or {}).get("total_cost_usd")
        limits = data.get("rate_limits") or {}
        for key in ("five_hour", "seven_day"):
            one = limits.get(key) or {}
            out[key] = {"used": one.get("used_percentage"), "resets_at": one.get("resets_at")}
    else:
        out["tool"] = data.get("tool_name")
        out["kind"] = data.get("notification_type")
        out["subagent"] = bool(data.get("agent_id"))
    return out


def main():
    if not os.path.exists(SOCKET):
        return
    message = json.dumps(pick(json.load(sys.stdin))).encode()
    with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM) as s:
        s.setblocking(False)
        s.sendto(message, SOCKET)


if __name__ == "__main__":
    try:
        main()
    except Exception:
        pass
