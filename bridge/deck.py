"""Agent Deck bridge: shows Claude Code's status on the CoreS3 over USB."""
import argparse
import json
import os
import select
import signal
import socket
import sys
import time

from device import Port, find_port
from github import GitHub
from hook import SOCKET
from model import Branches, Deck
from music import Music
from usage import Usage

REPEAT = 2.0      # resend this often so the device knows we are alive
MIN_GAP = 0.1     # group bursts of events
PAUSE_MAX = 180   # a forgotten pause ends by itself


def log(message):
    print(time.strftime("%H:%M:%S"), message, flush=True)


def command(name):
    with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM) as s:
        s.sendto(json.dumps({"command": name}).encode(), SOCKET)


def running():
    try:
        command("ping")
        return True
    except OSError:
        return False


def stop(*_):
    raise KeyboardInterrupt


def run(fixed_port=None):
    # Stop cleanly on a plain kill as well, even if started in the background.
    for sig in (signal.SIGINT, signal.SIGTERM):
        signal.signal(sig, stop)
    if running():
        sys.exit("The bridge is already running.")
    os.makedirs(os.path.dirname(SOCKET), mode=0o700, exist_ok=True)
    if os.path.exists(SOCKET):
        os.unlink(SOCKET)  # left over from a crash; nobody answered above
    inbox = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
    inbox.bind(SOCKET)
    os.chmod(SOCKET, 0o600)
    inbox.setblocking(False)
    log("Listening for Claude Code. Press Ctrl-C to stop.")
    try:
        loop(inbox, fixed_port)
    except KeyboardInterrupt:
        log("Stopped.")
    finally:
        inbox.close()
        os.unlink(SOCKET)


def loop(inbox, fixed_port):
    deck, branches, usage, github = Deck(), Branches(), Usage(), GitHub()
    usage.start()
    github.start()
    music = Music()
    music.start()
    music_seen = 0
    port, waiting = None, False
    next_find = sent = paused_until = 0.0
    dirty = True
    while True:
        ready, _, _ = select.select([inbox], [], [], 0.1 if dirty else 0.5)
        while ready:
            try:
                message = json.loads(inbox.recv(65536))
            except BlockingIOError:
                break
            except ValueError:
                continue
            cmd = message.get("command")
            if cmd == "pause":
                paused_until = time.monotonic() + PAUSE_MAX
                if port:
                    port.close()
                    port = None
                log("Paused, the USB port is free.")
            elif cmd == "resume":
                paused_until, next_find = 0.0, 0.0
                log("Resumed.")
            elif not cmd:
                deck.handle(message)
                dirty = True

        if music.changes != music_seen:
            music_seen, dirty = music.changes, True
        now = time.monotonic()
        if now < paused_until:
            continue
        if port is None:
            if now < next_find:
                continue
            next_find = now + 2
            try:
                path = fixed_port or find_port()
                port = Port(path) if path else None
            except OSError as e:
                log(f"Cannot open the port yet: {e.strerror}")
            if port is None:
                if not waiting:
                    log("Waiting for the CoreS3...")
                waiting = True
                continue
            waiting, dirty = False, True
            log(f"Connected to {port.path}")
        if (dirty and now - sent >= MIN_GAP) or now - sent >= REPEAT:
            snapshot = deck.snapshot(time.time(), branches)
            if usage.summary:
                snapshot["usage"] = usage.summary
            if github.summary:
                snapshot["github"] = github.summary
            snapshot["music"] = music.snapshot()
            line = json.dumps(snapshot, separators=(",", ":"), ensure_ascii=False)
            try:
                port.read()  # drop acknowledgements
                port.write(b"\n" + line.encode() + b"\n")
            except OSError:
                log("CoreS3 disconnected.")
                port.close()
                port = None
                continue
            sent, dirty = now, False


def main():
    p = argparse.ArgumentParser(prog="deck", description=__doc__)
    sub = p.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("run", help="show live status until Ctrl-C")
    r.add_argument("--port", help="serial port, found automatically by default")
    sub.add_parser("pause", help="free the USB port for flashing")
    sub.add_parser("resume", help="use the USB port again")
    args = p.parse_args()
    if args.cmd == "run":
        run(args.port)
        return
    try:
        command(args.cmd)
    except OSError:
        print("The bridge is not running.")


if __name__ == "__main__":
    main()
