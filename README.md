# agent-deck

A desk display for Claude Code on the M5Stack CoreS3 (320x240, landscape). The
left side shows an animated character, the right side shows what the agent is
doing: project, branch, model, status, time, context, limits and session cost.

The Mac sends the data over the USB cable. The device uses no Wi-Fi.

## Setup

Needs macOS, PlatformIO and Python 3.

    pio run -t upload                      # flash the firmware
    python3 tools/install_hooks.py         # show the Claude Code settings change
    python3 tools/install_hooks.py --apply # write it, keeping a backup
    ln -s "$PWD/bridge/deck" ~/.local/bin/deck   # once, so "deck" works anywhere
    deck run                               # show live status until Ctrl-C

The hooks do nothing while the bridge is not running. To take them out again:
`python3 tools/install_hooks.py --remove --apply`. Do that before moving or
deleting this folder, because the settings point into it.

Uploading frees the USB port from a running bridge by itself. For other tools,
use `deck pause` and `deck resume`. A pause ends after 3 minutes.

## Gestures

| Gesture | Action |
| --- | --- |
| Swipe left or right | Next or previous widget |
| Swipe up | Overview of all widgets, tap one to open it |
| Swipe down | Command centre: brightness, volume, battery, connection |
| Tap, long press | Different for each widget |

Swipe the other way to close the overview or the command centre. Volume starts
at Off. When it is on, a chime plays each time a session starts waiting for you.

## Session widget

- Tap: quiets an alert. Otherwise the character says hello.
- Long press: choose which Claude session to show. "Automatic" follows the most
  recently active one.
- A session that needs your input is shown first until you tap it.
- After you interrupt Claude with Esc, the old status can stay for up to
  15 minutes or until the next prompt, because Claude Code sends no event.
- Text outside ASCII is shown as "?".

## Usage widget

Tap for the next page.

- Limits: the 5 hour and 7 day limits. The white mark is the time passed in the
  window. "Full in" is an estimate from your average speed since the window began.
- Today and Last 7 days: tokens by kind, by model, and by hour or day. "Tokens"
  includes cache reads, which are usually most of the total.
- Limits cover your whole account. Tokens cover only Claude Code on this Mac.

## GitHub widget

Needs the [GitHub CLI](https://cli.github.com), logged in once with
`gh auth login`. Tap for the next page.

- Contributions: the graph of the last year, the older half on top.
- Activity: today, streaks, totals of the last year and the last 4 weeks by day.
  A day without contributions so far does not end the streak.
- Profile: followers, stars, open pull requests, reviews waiting for you, and
  the main languages of your public repositories, forks left out.

The numbers refresh every 5 minutes. Private contributions count only where your
`gh` login can see them.

## Music widget

Shows the track playing on the Mac: title, artist, album and progress. It starts
with Apple Music. Tap to switch to Spotify or back; the choice is kept.

- macOS asks once per player whether your terminal may control it. If you said
  no, change it in System Settings, Privacy & Security, Automation.
- The bridge only reads. It never opens a player or changes what is playing.
- Chinese, Japanese and Korean text is shown. Emoji are left out.

## What is sent

Session id (shortened), folder name, git branch, model, status, tool name,
times, context, cost, limits and token counts per model. Also the title, artist,
album and position of the current track in Apple Music and Spotify. Prompts, code, file
contents and tool arguments are never sent or stored. For token counts the
bridge reads Claude Code's transcripts in `~/.claude/projects` and keeps only
message ids, times, models and counts.

The bridge asks GitHub for your own account's numbers through `gh`. It never
sees your token, and nothing about Claude Code is sent to GitHub.

## Adding a widget

1. Branch from `main` as `widget/<name>`.
2. Add a class in `src/widgets/` that implements `Widget` (see `src/Widget.h`).
3. Register it with `shell.add(...)` in `src/main.cpp`, after the session widget.

The shell handles all swipes. Widgets draw a full 320x240 picture, get taps and
long presses, and only read `AgentState`. New data goes through
`bridge/model.py` and `src/Link.cpp`.

## Development

    python3 test/test_bridge.py            # bridge tests
    pio run -e demo -t upload              # made-up data, cycles through every state
    ~/.platformio/penv/bin/python tools/screenshot.py shots   # PNGs from the demo build

If an upload cannot connect, hold reset for about 3 seconds until the green
LED lights, then try again.
