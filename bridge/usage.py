"""Counts tokens from Claude Code's local transcripts, for today and 7 days.

Only the message id, time, model and token counts are kept. Runs in its own
thread because the first scan can read hundreds of megabytes.
"""
import datetime
import glob
import os
import json
import re
import threading
import time

DAYS = 7
REFRESH = 15  # seconds between scans; only new lines are read
MAX_MODELS = 3
FIELDS = ("input_tokens", "output_tokens", "cache_creation_input_tokens", "cache_read_input_tokens")


def projects_folder():
    home = os.environ.get("CLAUDE_CONFIG_DIR") or os.path.expanduser("~/.claude")
    return os.path.join(home, "projects")


def model_name(model):
    """claude-opus-5-6 -> Opus 5.6"""
    m = re.search(r"claude-([a-z]+)-(\d+)(?:-(\d{1,2}))?(?!\d)", model)
    if not m:
        return model[:23]
    return m[1].capitalize() + " " + m[2] + ("." + m[3] if m[3] else "")


def parse(line):
    """(message id, time, model, tokens), or None when the line has no usage."""
    if b'"usage"' not in line:
        return None
    try:
        row = json.loads(line)
        message = row["message"]
        if row["type"] != "assistant" or "claude" not in message["model"]:
            return None
        at = datetime.datetime.fromisoformat(row["timestamp"].replace("Z", "+00:00")).timestamp()
        tokens = tuple(int(message["usage"].get(f) or 0) for f in FIELDS)
        return message["id"], at, model_name(message["model"]), tokens
    except (ValueError, TypeError, KeyError, AttributeError):
        return None


class Usage:
    def __init__(self, folder=None):
        self.folder = folder or projects_folder()
        self.offsets = {}   # file -> bytes already read
        self.messages = {}  # message id -> (time, model, tokens)
        self.summary = None

    def start(self):
        threading.Thread(target=self._run, daemon=True).start()

    def _run(self):
        while True:
            now = time.time()
            self.scan(now)
            self.summary = self.summarize(now)
            time.sleep(REFRESH)

    def scan(self, now):
        oldest = now - (DAYS + 1) * 86400
        for path in glob.glob(os.path.join(glob.escape(self.folder), "**", "*.jsonl"), recursive=True):
            try:
                info = os.stat(path)
                if info.st_mtime >= oldest:
                    self._read(path, info.st_size)
            except OSError:
                continue  # deleted meanwhile
        self.messages = {k: v for k, v in self.messages.items() if v[0] >= oldest}

    def _read(self, path, size):
        offset = self.offsets.get(path, 0)
        if size == offset:
            return
        if size < offset:
            offset = 0  # rewritten
        with open(path, "rb") as f:
            f.seek(offset)
            for line in f:
                if not line.endswith(b"\n"):
                    break  # still being written, read it next time
                offset += len(line)
                found = parse(line)
                if found:
                    self._add(*found)
        self.offsets[path] = offset

    def _add(self, mid, at, model, tokens):
        # One reply spans several lines, and resumed sessions copy old replies.
        old = self.messages.get(mid)
        if old:
            at, tokens = min(at, old[0]), tuple(map(max, tokens, old[2]))
        self.messages[mid] = (at, model, tokens)

    def summarize(self, now):
        today = datetime.datetime.fromtimestamp(now)
        day, week = Period(24), Period(DAYS)
        for at, model, tokens in self.messages.values():
            when = datetime.datetime.fromtimestamp(at)
            age = today.toordinal() - when.toordinal()
            if age == 0:
                day.add(when.hour, model, tokens)
            if 0 <= age < DAYS:
                week.add(DAYS - 1 - age, model, tokens)
        return {"hour": today.hour, "weekday": today.weekday(), "today": day.row(), "week": week.row()}


class Period:
    def __init__(self, bars):
        self.tokens = [0] * len(FIELDS)
        self.models = {}
        self.bars = [0] * bars

    def add(self, bar, model, tokens):
        total = sum(tokens)
        self.tokens = [a + b for a, b in zip(self.tokens, tokens)]
        self.models[model] = self.models.get(model, 0) + total
        self.bars[bar] += total

    def row(self):
        models = sorted(self.models.items(), key=lambda m: -m[1])
        if len(models) > MAX_MODELS:
            rest = sum(n for _, n in models[MAX_MODELS - 1:])
            models = models[:MAX_MODELS - 1] + [("Other", rest)]
        peak = max(self.bars)
        # Bars are percentages of the peak, to keep the message short.
        bars = [-(-100 * b // peak) if peak else 0 for b in self.bars]
        return {"tokens": self.tokens, "models": [list(m) for m in models], "peak": peak, "bars": bars}
