"""Reads the user's GitHub contributions and profile numbers.

Asks GitHub through the "gh" command line tool, so the bridge never sees or
stores a token. Runs in its own thread because the network can be slow.
"""
import collections
import datetime
import json
import os
import subprocess
import threading
import time

REFRESH = 300  # seconds between requests
RETRY = 60     # after a failed one
RECENT = 28    # days in the bar chart
MAX_WEEKS = 54
MAX_LANGUAGES = 5
LEVELS = {"NONE": "0", "FIRST_QUARTILE": "1", "SECOND_QUARTILE": "2", "THIRD_QUARTILE": "3", "FOURTH_QUARTILE": "4"}

# Languages and stars come from the 100 most starred public repositories.
QUERY = """{
  viewer {
    login createdAt
    followers { totalCount }
    repositories(ownerAffiliations: OWNER, privacy: PUBLIC, isFork: false, first: 100,
                 orderBy: {field: STARGAZERS, direction: DESC}) {
      totalCount nodes { stargazerCount primaryLanguage { name } }
    }
    contributionsCollection {
      totalCommitContributions totalPullRequestContributions
      totalPullRequestReviewContributions totalIssueContributions
      contributionCalendar {
        totalContributions
        weeks { contributionDays { date contributionCount contributionLevel } }
      }
    }
  }
  open: search(type: ISSUE, query: "is:open is:pr author:@me archived:false") { issueCount }
  review: search(type: ISSUE, query: "is:open is:pr review-requested:@me archived:false") { issueCount }
}"""


class Failed(Exception):
    """The message is shown on the device, so keep it under 40 characters."""


def fetch():
    try:
        run = subprocess.run(["gh", "api", "graphql", "-f", "query=" + QUERY], capture_output=True, text=True,
                             timeout=30, env={**os.environ, "GH_PROMPT_DISABLED": "1"})
    except FileNotFoundError:
        raise Failed("Install the GitHub CLI (gh)")
    except (OSError, subprocess.SubprocessError):
        raise Failed("Cannot reach GitHub")
    if run.returncode == 4:  # gh's own code for "not logged in"
        raise Failed("Run on your Mac: gh auth login")
    if run.returncode:
        raise Failed("Cannot reach GitHub")
    try:
        return summarize(json.loads(run.stdout)["data"])
    except (ValueError, TypeError, KeyError, IndexError):
        raise Failed("Unexpected answer from GitHub")


def streaks(counts):
    """(current, longest). A day without contributions yet does not end the current one."""
    longest = run = 0
    for n in counts:
        run = run + 1 if n else 0
        longest = max(longest, run)
    current = 0
    for n in reversed(counts[:-1] if counts[-1] == 0 else counts):
        if not n:
            break
        current += 1
    return current, longest


def month_labels(weeks):
    """[week, month 1-12] where a new month starts, leaving room between labels."""
    out, previous = [], None
    for i, week in enumerate(weeks):
        month = datetime.date.fromisoformat(week[0]["date"]).month
        if month != previous:
            if out and i - out[-1][0] < 3:
                out.pop()
            out.append([i, month])
        previous = month
    return out


def summarize(data):
    me = data["viewer"]
    made, repos = me["contributionsCollection"], me["repositories"]
    weeks = [w["contributionDays"] for w in made["contributionCalendar"]["weeks"][-MAX_WEEKS:]]
    days = [d for w in weeks for d in w]
    counts = [d["contributionCount"] for d in days]
    # Weeks start on Sunday. "-" fills the days before the first one.
    gap = datetime.date.fromisoformat(days[0]["date"]).isoweekday() % 7
    current, longest = streaks(counts)
    languages = collections.Counter(r["primaryLanguage"]["name"] for r in repos["nodes"] if r["primaryLanguage"])
    return {
        "login": me["login"],
        "since": int(me["createdAt"][:4]),
        "days": "-" * gap + "".join(LEVELS.get(d["contributionLevel"], "0") for d in days),
        "months": month_labels(weeks),
        "recent": counts[-RECENT:],
        "total": made["contributionCalendar"]["totalContributions"],
        "streak": current,
        "longest": longest,
        "best": max(counts),
        "commits": made["totalCommitContributions"],
        "prs": made["totalPullRequestContributions"],
        "reviews": made["totalPullRequestReviewContributions"],
        "issues": made["totalIssueContributions"],
        "followers": me["followers"]["totalCount"],
        "repos": repos["totalCount"],
        "stars": sum(r["stargazerCount"] for r in repos["nodes"]),
        "open_prs": data["open"]["issueCount"],
        "to_review": data["review"]["issueCount"],
        "languages": [[name[:19], n] for name, n in languages.most_common(MAX_LANGUAGES)],
    }


class GitHub:
    def __init__(self):
        self.summary = None

    def start(self):
        threading.Thread(target=self._run, daemon=True).start()

    def _run(self):
        while True:
            time.sleep(REFRESH if self.update() else RETRY)

    def update(self):
        try:
            self.summary = fetch()
            return True
        except Failed as e:
            # Old numbers are better than an error, for example while offline.
            if not self.summary or "error" in self.summary:
                self.summary = {"error": str(e)}
            return False
