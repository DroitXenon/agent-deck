import datetime
import json
import os
import pty
import socket
import subprocess
import sys
import tempfile
import time
import tty
import unittest
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "bridge"))
import device  # noqa: E402
import github  # noqa: E402
import hook  # noqa: E402
import model  # noqa: E402
import music  # noqa: E402
import usage  # noqa: E402

T = 1_800_000_000


def ev(event, at=T, sid="s1", **kw):
    return {"session": sid, "event": event, "at": at, "cwd": "/x/proj", **kw}


class ModelTest(unittest.TestCase):
    def play(self, *events, now=None):
        d = model.Deck()
        for e in events:
            d.handle(e)
        return d.snapshot(now or events[-1]["at"], lambda cwd: "main")

    def status(self, *events, now=None):
        return self.play(*events, now=now)["sessions"][0]["status"]

    def test_turn(self):
        a, b, c, d = (ev("UserPromptSubmit"), ev("PreToolUse", T + 1, tool="Bash"),
                      ev("PostToolUse", T + 2, tool="Bash"), ev("Stop", T + 5))
        self.assertEqual(self.status(a), "thinking")
        self.assertEqual(self.status(a, b), "tool")
        self.assertEqual(self.status(a, b, c), "thinking")
        done = self.play(a, b, c, d, now=T + 30)["sessions"][0]
        self.assertEqual((done["status"], done["elapsed"], done["running"]), ("done", 5, False))
        self.assertEqual(self.status(a, b, c, d, now=T + 100), "idle")

    def test_permission_then_approved(self):
        a, b = ev("PreToolUse", tool="Bash"), ev("PermissionRequest", T + 1, tool="Bash")
        self.assertEqual(self.status(a, b), "input")
        self.assertEqual(self.status(a, b, ev("PostToolUse", T + 2, tool="Bash")), "thinking")

    def test_questions_need_input(self):
        self.assertEqual(self.status(ev("PreToolUse", tool="AskUserQuestion")), "input")

    def test_idle_notification_is_not_input(self):
        self.assertEqual(self.status(ev("Stop"), ev("Notification", T + 1, kind="idle_prompt")), "done")

    def test_failure_and_interrupt(self):
        self.assertEqual(self.status(ev("StopFailure")), "error")
        self.assertEqual(self.status(ev("UserPromptSubmit"), now=T + 16 * 60), "idle")

    def test_subagent(self):
        stop = ev("Stop", T + 1)
        self.assertEqual(self.status(stop, ev("PreToolUse", T + 2, tool="Bash", subagent=True)), "done")
        ask = ev("PermissionRequest", T + 2, tool="Bash", subagent=True)
        self.assertEqual(self.status(stop, ask), "input")

    def test_out_of_order(self):
        self.assertEqual(self.status(ev("Stop", T + 2), ev("PostToolUse", T + 1)), "done")

    def test_input_first_then_recent(self):
        out = self.play(ev("PermissionRequest", T, "asks", tool="Bash"), ev("UserPromptSubmit", T + 1, "old"),
                        ev("UserPromptSubmit", T + 2, "new"))
        self.assertEqual([s["id"] for s in out["sessions"]], ["asks", "new", "old"])

    def test_session_end(self):
        self.assertEqual(self.play(ev("Stop"), ev("SessionEnd", T + 1))["sessions"], [])

    def test_limits(self):
        def line(used, resets):
            return ev("StatusLine", five_hour={"used": used, "resets_at": resets})
        out = self.play(line(50, T + 100), line(40, T + 100))
        self.assertEqual(out["five_hour"], {"used": 50, "resets_in": 100})
        self.assertEqual(self.play(line(90, T + 100), line(3, T + 9000))["five_hour"]["used"], 3)
        self.assertNotIn("five_hour", self.play(line(90, T + 100), now=T + 101))

    def test_fits_device_buffer(self):
        events = [ev("PermissionRequest", T, f"session-{i}-{'x' * 40}", tool="mcp__a__" + "t" * 80)
                  for i in range(9)]
        for e in events:
            e["cwd"] = "/x/" + "p\u00e9" * 60
        out = self.play(*events)
        self.assertEqual(len(out["sessions"]), 6)
        self.assertLess(len(json.dumps(out)), 4000)


class UsageTest(unittest.TestCase):
    NOON = datetime.datetime(2027, 1, 13, 12, 30).timestamp()  # a Wednesday, local time

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        os.makedirs(tmp.name + "/proj/s1/subagents")
        self.folder, self.path = tmp.name, tmp.name + "/proj/s1.jsonl"
        self.usage = usage.Usage(tmp.name)

    def line(self, mid, at, out=1, model="claude-opus-5-6", read=0):
        stamp = datetime.datetime.fromtimestamp(at, datetime.timezone.utc)
        return json.dumps({
            "type": "assistant", "timestamp": stamp.strftime("%Y-%m-%dT%H:%M:%S.000Z"),
            "message": {"id": mid, "model": model, "content": "SECRET",
                        "usage": {"input_tokens": 1, "output_tokens": out, "cache_read_input_tokens": read}}}) + "\n"

    def write(self, text, path=None):
        path = path or self.path
        with open(path, "a") as f:
            f.write(text)
        os.utime(path, (self.NOON, self.NOON))

    def scan(self):
        self.usage.scan(self.NOON)
        return self.usage.summarize(self.NOON)

    def test_periods(self):
        day = 86400
        self.write(self.line("a", self.NOON, 9) + self.line("b", self.NOON - 2 * day, 4)
                   + self.line("c", self.NOON - 7 * day, 100) + "not json \"usage\"\n")
        out = self.scan()
        self.assertEqual((out["hour"], out["weekday"]), (12, 2))
        self.assertEqual(out["today"]["tokens"], [1, 9, 0, 0])
        self.assertEqual((out["today"]["bars"][12], sum(out["today"]["bars"])), (100, 100))
        self.assertEqual(out["week"]["tokens"], [2, 13, 0, 0])
        self.assertEqual((out["week"]["bars"], out["week"]["peak"]), ([0, 0, 0, 0, 50, 0, 100], 10))
        self.assertNotIn("SECRET", json.dumps(out) + repr(self.usage.messages))

    def test_replies_count_once(self):
        self.write(self.line("a", self.NOON, 2) + self.line("a", self.NOON, 7))
        self.write(self.line("a", self.NOON, 7), self.folder + "/proj/resumed.jsonl")
        self.write(self.line("b", self.NOON, 5), self.folder + "/proj/s1/subagents/x.jsonl")
        self.assertEqual(self.scan()["today"]["tokens"], [2, 12, 0, 0])

    def test_reads_only_finished_lines(self):
        line = self.line("a", self.NOON, 3)
        self.write(line[:40])
        self.assertEqual(self.scan()["today"]["tokens"][1], 0)
        self.write(line[40:])
        self.assertEqual(self.scan()["today"]["tokens"][1], 3)
        self.write(self.line("b", self.NOON, 4))
        self.assertEqual(self.scan()["today"]["tokens"][1], 7)

    def test_models(self):
        self.assertEqual(usage.model_name("claude-opus-5-6"), "Opus 5.6")
        self.assertEqual(usage.model_name("claude-haiku-4-5-20251001"), "Haiku 4.5")
        self.assertEqual(usage.model_name("claude-sonnet-4-20250514"), "Sonnet 4")
        for i, name in enumerate(("claude-a-1", "claude-b-1", "claude-c-1", "claude-d-1", "<synthetic>")):
            self.write(self.line(name, self.NOON, 9 - i, name))
        self.assertEqual(self.scan()["today"]["models"], [["A 1", 10], ["B 1", 9], ["Other", 15]])

    def test_fits_device_buffer(self):
        sessions = ModelTest().play(*[ev("PermissionRequest", T, f"session-{i}-{'x' * 40}", tool="t" * 80,
                                         cwd="/x/" + "p" * 60) for i in range(9)])
        for h in range(13):
            for i in range(4):
                self.write(self.line(f"{h}{i}", self.NOON - h * 3600, 10 ** 11, "claude-" + "m" * 40 + str(i), 10 ** 11))
        account = github.summarize(GitHubTest.answer([10 ** 6] * 378, language="L" * 40))
        self.assertLess(len(json.dumps({**sessions, "usage": self.scan(), "github": account})), 6000)


class GitHubTest(unittest.TestCase):
    @staticmethod
    def answer(counts, first=datetime.date(2026, 1, 4), language="C"):
        """What GitHub sends. The default first day is a Sunday."""
        weeks = []
        for i, n in enumerate(counts):
            day = first + datetime.timedelta(i)
            if not weeks or day.isoweekday() == 7:
                weeks.append({"contributionDays": []})
            weeks[-1]["contributionDays"].append(
                {"date": day.isoformat(), "contributionCount": n,
                 "contributionLevel": "FOURTH_QUARTILE" if n else "NONE"})
        repos = [{"stargazerCount": 2, "primaryLanguage": {"name": language + str(i % 7)}} for i in range(99)]
        return {"open": {"issueCount": 3}, "review": {"issueCount": 1}, "viewer": {
            "login": "octocat", "createdAt": "2011-01-25T18:44:36Z", "followers": {"totalCount": 5},
            "repositories": {"totalCount": 100, "nodes": repos + [{"stargazerCount": 1, "primaryLanguage": None}]},
            "contributionsCollection": {
                "totalCommitContributions": 1, "totalPullRequestContributions": 2,
                "totalPullRequestReviewContributions": 3, "totalIssueContributions": 4,
                "contributionCalendar": {"totalContributions": sum(counts), "weeks": weeks}}}}

    def test_streaks(self):
        self.assertEqual(github.streaks([1, 1, 1, 0, 2, 5]), (2, 3))
        self.assertEqual(github.streaks([1, 0, 2, 5, 0]), (2, 2))  # nothing yet today
        self.assertEqual(github.streaks([1, 5, 0, 0]), (0, 2))
        self.assertEqual(github.streaks([0]), (0, 0))

    def test_summary(self):
        out = github.summarize(self.answer([0, 3, 9], first=datetime.date(2026, 1, 6)))  # a Tuesday
        self.assertEqual(out["days"], "--044")
        self.assertEqual((out["total"], out["best"], out["recent"], out["stars"]), (12, 9, [0, 3, 9], 199))
        self.assertEqual((out["since"], out["open_prs"], out["to_review"]), (2011, 3, 1))
        self.assertEqual(len(out["languages"]), 5)

    def test_full_year(self):
        out = github.summarize(self.answer([1] * 366, first=datetime.date(2026, 1, 25)))
        self.assertEqual((len(out["days"]), len(out["recent"])), (366, 28))
        self.assertEqual(out["months"][0], [1, 2])  # one week of January has no room for a label
        self.assertLessEqual(len(out["months"]), 14)

    def test_failure_keeps_old_numbers(self):
        g, real = github.GitHub(), github.fetch
        self.addCleanup(setattr, github, "fetch", real)

        def fail():
            raise github.Failed("Cannot reach GitHub")
        github.fetch = fail
        self.assertFalse(g.update())
        self.assertEqual(g.summary, {"error": "Cannot reach GitHub"})
        github.fetch = lambda: {"login": "octocat"}
        self.assertTrue(g.update())
        github.fetch = fail
        self.assertFalse(g.update())
        self.assertEqual(g.summary, {"login": "octocat"})


class HookTest(unittest.TestCase):
    def test_no_private_data(self):
        raw = {"hook_event_name": "PreToolUse", "session_id": "s", "cwd": "/x", "tool_name": "Bash",
               "tool_input": {"command": "SECRET"}, "prompt": "SECRET", "transcript_path": "/SECRET",
               "tool_response": "SECRET", "message": "SECRET", "last_assistant_message": "SECRET"}
        self.assertNotIn("SECRET", json.dumps(hook.pick(raw)))

    def test_status_line(self):
        out = hook.pick({"session_id": "s", "cwd": "/x", "model": {"display_name": "Opus"},
                         "context_window": {"used_percentage": 12.4}, "cost": {"total_cost_usd": 1.5},
                         "rate_limits": {"five_hour": {"used_percentage": 9, "resets_at": T}}})
        self.assertEqual((out["model"], out["context"], out["cost"]), ("Opus", 12.4, 1.5))
        self.assertEqual(out["five_hour"], {"used": 9, "resets_at": T})

    def test_silent_without_bridge(self):
        r = subprocess.run([sys.executable, os.path.join(ROOT, "bridge/hook.py")], input=b"not json",
                           capture_output=True, env={**os.environ, "AGENT_DECK_SOCKET": "/nonexistent"})
        self.assertEqual((r.returncode, r.stdout, r.stderr), (0, b"", b""))

    def test_status_line_wrapper_is_transparent(self):
        r = subprocess.run([os.path.join(ROOT, "bridge/statusline.sh"), "sh", "-c", "cat; exit 3"],
                           input=b'{"a": "b\\n c"}', capture_output=True,
                           env={**os.environ, "AGENT_DECK_SOCKET": "/nonexistent"})
        self.assertEqual((r.returncode, r.stdout), (3, b'{"a": "b\\n c"}'))


class MusicTest(unittest.TestCase):
    RAW = {"state": "playing", "title": "Don\u2019t \u6708\u4eae \U0001f600", "artist": "A", "album": None,
           "position": 1.5, "duration": 200000}

    def look(self, key="apple", opened=True, answer=None):
        m = music.Music()
        with mock.patch.object(music, "is_open", return_value=opened), \
                mock.patch.object(music, "ask", side_effect=[answer]):
            m.look(key)
        return m

    def test_track(self):
        row = music.parse(self.RAW, 1000)
        self.assertEqual(row, {"state": "playing", "title": "Don't \u6708\u4eae", "artist": "A", "album": "",
                               "position": 1500, "duration": 200000})
        self.assertEqual(music.parse({"state": "playing", "duration": 200})["duration"], 200000)
        self.assertEqual(music.parse({"state": "stopped"}), {"state": "stopped"})

    def test_text_is_cut_between_characters(self):
        self.assertEqual(music.clean("\u6708" * 50, 64), "\u6708" * 21)
        self.assertEqual(music.clean("a\nb\ud800", 9), "ab")

    def test_position_moves_only_while_playing(self):
        m = self.look("spotify", answer=self.RAW)
        at = m.players["spotify"][0]
        self.assertEqual(m.snapshot(at + 2)["spotify"]["position"], 3500)
        self.assertEqual(m.snapshot(at + 999)["spotify"]["position"], 200000)
        m = self.look("spotify", answer={**self.RAW, "state": "paused"})
        self.assertEqual(m.snapshot(at + 999)["spotify"]["position"], 1500)

    def test_player_states(self):
        self.assertEqual(self.look(opened=False).state("apple"), "closed")
        self.assertEqual(self.look(answer=None).state("apple"), "blocked")
        self.assertEqual(self.look(answer=subprocess.TimeoutExpired("x", 1)).state("apple"), "blocked")
        self.assertEqual(self.look(answer=ValueError()).state("apple"), "stopped")

    def test_changes_ignore_position(self):
        m = music.Music()
        m._set("apple", music.parse(self.RAW))
        m._set("apple", music.parse({**self.RAW, "position": 9}))
        self.assertEqual(m.changes, 1)
        m._set("apple", music.parse({**self.RAW, "title": "Next"}))
        self.assertEqual(m.changes, 2)

    def test_fits_device_buffer(self):
        d = model.Deck()
        for i in range(6):
            d.handle(ev("StatusLine", T, f"session-{i}-xxxx", model="m" * 40, context=100, cost=12345.67))
            d.handle(ev("PermissionRequest", T, f"session-{i}-xxxx", tool="t" * 80, cwd="/x/" + "p" * 80))
        out = d.snapshot(T + 99999, lambda cwd: "b" * 80)
        period = {"tokens": [10 ** 12] * 4, "models": [["m" * 23, 10 ** 12]] * 3, "peak": 10 ** 12, "bars": [100] * 24}
        out["usage"] = {"hour": 23, "weekday": 6, "today": period, "week": period}
        track = music.parse({"state": "playing", "title": '"' * 200, "artist": '"' * 200, "album": '"' * 200,
                             "position": 99999, "duration": 99999})
        out["music"] = {"apple": track, "spotify": track}
        out["github"] = github.summarize(GitHubTest.answer([10 ** 6] * 378, language="L" * 40))
        line = json.dumps(out, separators=(",", ":"), ensure_ascii=False)
        self.assertLess(len(line.encode()), 8192)  # kMaxLine in Link.h


class DeviceTest(unittest.TestCase):
    def test_find_port(self):
        tree = [{"idVendor": 1, "IORegistryEntryChildren": [{"IOCalloutDevice": "/dev/no"}]},
                {"idVendor": 0x303A, "IORegistryEntryChildren": [
                    {}, {"IORegistryEntryChildren": [{"IOCalloutDevice": "/dev/yes"}]}]}]
        self.assertEqual(device.find_port(tree), "/dev/yes")
        self.assertIsNone(device.find_port([]))


class EndToEndTest(unittest.TestCase):
    """Real bridge and hook processes, with a pseudo-terminal as the device."""

    def test_hook_to_serial(self):
        master, slave = pty.openpty()
        tty.setraw(slave)
        with tempfile.TemporaryDirectory(dir="/tmp") as tmp:
            env = {**os.environ, "AGENT_DECK_SOCKET": tmp + "/b.sock", "CLAUDE_CONFIG_DIR": tmp}
            stub = ("import sys; sys.path.insert(0, %r); import deck, device, fcntl, github, music; "
                    "github.GitHub.start = lambda self: None; "  # no network in tests
                    "music.PLAYERS = {}; "
                    "device.fcntl = type('F', (), {'ioctl': staticmethod(lambda *a: 0)}); "
                    "deck.run(%r)" % (os.path.join(ROOT, "bridge"), os.ttyname(slave)))
            proc = subprocess.Popen([sys.executable, "-c", stub], env=env, stdout=subprocess.DEVNULL)
            try:
                for _ in range(100):
                    if os.path.exists(tmp + "/b.sock"):
                        break
                    time.sleep(0.05)
                subprocess.run([sys.executable, os.path.join(ROOT, "bridge/hook.py")], env=env, input=json.dumps(
                    {"hook_event_name": "PreToolUse", "session_id": "abc", "cwd": ROOT, "tool_name": "Edit"}).encode())
                os.set_blocking(master, False)
                buf, rows, end = b"", [], time.time() + 5
                while not rows and time.time() < end:
                    try:
                        buf += os.read(master, 4096)
                    except BlockingIOError:
                        time.sleep(0.05)
                    rows = [r for l in buf.split(b"\n")[:-1] if l for r in json.loads(l)["sessions"]]
                self.assertEqual((rows[0]["tool"], rows[0]["status"]), ("Edit", "tool"))
            finally:
                proc.terminate()
                try:
                    proc.wait(5)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    raise
                os.close(master)
                os.close(slave)
            self.assertFalse(os.path.exists(tmp + "/b.sock"))


if __name__ == "__main__":
    unittest.main()
