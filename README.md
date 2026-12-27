# agent-deck

A desk display for Claude Code on the M5Stack CoreS3 (320x240, landscape). The
left side shows an animated character, the right side shows what the agent is
doing: project, branch, model, status, time, context, limits and session cost.

The Mac sends the data over the USB cable. No Wi-Fi is used.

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

## Using the main page

- Tap the screen to switch between sessions. The choice lasts a minute.
- A session that needs your input always comes first.
- After you interrupt Claude with Esc, the old status can stay for up to
  15 minutes or until the next prompt, because Claude Code sends no event.
- Text outside ASCII is shown as "?".

## What is sent

Session id (shortened), folder name, git branch, model, status, tool name,
times, context, cost and limits. Prompts, code, file contents and tool
arguments never leave the hook process.

## Adding a page

1. Branch from `main` as `page/<name>`.
2. Add a class in `src/pages/` that implements `Page` (see `src/Page.h`).
3. Register it with `pages.add(...)` in `src/main.cpp`. Swiping moves between pages.

Pages only read `AgentState`. New data goes through `bridge/model.py` and `src/Link.cpp`.

## Development

    python3 test/test_bridge.py            # bridge tests
    pio run -e demo -t upload              # made-up data, cycles through every state
    ~/.platformio/penv/bin/python tools/screenshot.py shots   # PNGs from the demo build

If an upload cannot connect, hold reset for about 3 seconds until the green
LED lights, then try again.
