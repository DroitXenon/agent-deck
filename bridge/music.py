"""Reads what Apple Music and Spotify are playing, through macOS automation.

macOS asks once per player for permission. Players are never started: one that
is not open is only reported as closed.
"""
import json
import subprocess
import threading
import time
import unicodedata

REFRESH = 2    # seconds between looks at each player
TIMEOUT = 60   # long, because the first look waits for the permission prompt
TITLE, OTHER = 96, 63  # most bytes of text, as in AgentState.h

# key -> (process and application name, track durations per second)
PLAYERS = {"apple": ("Music", 1), "spotify": ("Spotify", 1000)}

SCRIPT = """
function run(argv) {
  const app = Application(argv[0]);
  const out = {state: app.playerState()};
  if (out.state === "stopped") return JSON.stringify(out);
  const read = (key, get) => { try { out[key] = get(); } catch (e) {} };
  read("position", () => app.playerPosition());
  read("title", () => app.currentTrack.name());
  read("artist", () => app.currentTrack.artist());
  read("album", () => app.currentTrack.album());
  read("duration", () => app.currentTrack.duration());
  return JSON.stringify(out);
}
"""

PLAIN = str.maketrans({"\u2018": "'", "\u2019": "'", "\u201c": '"', "\u201d": '"',
                       "\u2013": "-", "\u2014": "-", "\u2026": "...", "\u00a0": " "})


def clean(value, limit):
    """Text the device can draw, at most `limit` bytes of UTF-8."""
    value = unicodedata.normalize("NFC", str(value or "")).translate(PLAIN)
    value = "".join(c for c in value if c.isprintable() and ord(c) < 0x10000)  # no emoji
    return value.strip().encode("utf-8", "ignore")[:limit].decode("utf-8", "ignore")


def parse(raw, per_second=1):
    """One player's answer as sent to the device, times in milliseconds."""
    state = raw.get("state")
    if state == "stopped":
        return {"state": "stopped"}
    return {
        "state": "paused" if state == "paused" else "playing",
        "title": clean(raw.get("title"), TITLE),
        "artist": clean(raw.get("artist"), OTHER),
        "album": clean(raw.get("album"), OTHER),
        "position": int((raw.get("position") or 0) * 1000),
        "duration": int((raw.get("duration") or 0) * 1000 / per_second),
    }


def is_open(app):
    return subprocess.run(["pgrep", "-x", app], stdout=subprocess.DEVNULL, timeout=5).returncode == 0


def ask(app):
    """The player's raw answer, or None when macOS does not let us ask."""
    run = subprocess.run(["osascript", "-l", "JavaScript", "-e", SCRIPT, app],
                         capture_output=True, text=True, timeout=TIMEOUT)
    if run.returncode == 0:
        return json.loads(run.stdout)
    if "-1743" in run.stderr:
        return None
    return {"state": "stopped"}  # for example closed a moment ago


class Music:
    def __init__(self):
        self.players = {}  # key -> (time read, parsed answer)
        self.changes = 0   # goes up when something other than the position changed

    def start(self):
        for key in PLAYERS:
            threading.Thread(target=self._run, args=(key,), daemon=True).start()

    def _run(self, key):
        while True:
            self.look(key)
            time.sleep(REFRESH)

    def look(self, key):
        app, per_second = PLAYERS[key]
        try:
            if not is_open(app):
                self._set(key, {"state": "closed"})
                return
            if self.state(key) in (None, "closed"):
                self._set(key, {"state": "blocked"})  # until the first answer
            raw = ask(app)
            self._set(key, parse(raw, per_second) if raw else {"state": "blocked"})
        except subprocess.TimeoutExpired:
            self._set(key, {"state": "blocked"})
        except (OSError, ValueError, TypeError, AttributeError):
            self._set(key, {"state": "stopped"})

    def state(self, key):
        return self.players[key][1]["state"] if key in self.players else None

    def _set(self, key, new):
        def fixed(row):
            return {k: v for k, v in row.items() if k != "position"}
        old = self.players.get(key)
        self.players[key] = (time.monotonic(), new)
        if old is None or fixed(old[1]) != fixed(new):
            self.changes += 1

    def snapshot(self, now=None):
        now = time.monotonic() if now is None else now
        out = {}
        for key, (at, row) in list(self.players.items()):
            row = dict(row)
            if row["state"] == "playing":
                row["position"] += int((now - at) * 1000)
                if row["duration"]:
                    row["position"] = min(row["position"], row["duration"])
            out[key] = row
        return out
