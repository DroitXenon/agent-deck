"""Saves the demo firmware's screen as PNG files: each state, then the usage, GitHub and music pages.

Usage: ~/.platformio/penv/bin/python tools/screenshot.py OUTPUT_FOLDER
Needs the demo build on the device and pyserial (bundled with PlatformIO).
"""
import glob
import os
import struct
import sys
import time
import zlib

import serial

W, H = 320, 240
STATES = ["idle", "thinking", "tool", "input", "done", "error", "asleep"]
WIDGETS = [["usage-limits", "usage-today", "usage-week"], ["github-graph", "github-activity", "github-profile"],
           ["music-1", "music-2"]]  # music starts with the player last chosen on the device


def png(path, rgb):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    rows = b"".join(b"\0" + rgb[y * W * 3:(y + 1) * W * 3] for y in range(H))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def capture(s, path):
    s.reset_input_buffer()
    s.write(b"!s\n")
    head = []
    while not head:  # replies are padded with blank lines
        line = s.read_until(b"\n")
        head = line.split()
        if not line:
            break
    if head[:1] != [b"SHOT"]:
        sys.exit("No answer. Is the demo build on the device?")
    if head[1:] != [str(W).encode(), str(H).encode()]:
        sys.exit(f"The display reports {head[1:]}, but pages are drawn for {W}x{H}.")
    raw = s.read(W * H * 2)
    if len(raw) != W * H * 2:
        sys.exit(f"Screenshot was cut short ({len(raw)} bytes).")
    out = bytearray()
    for (v,) in struct.iter_unpack(">H", raw):
        out += bytes(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31))
    png(path, bytes(out))


def touch(s, x0, x1):
    s.write(b"!t %d 120 %d 120 150\n" % (x0, x1))
    time.sleep(1)


def main(folder):
    os.makedirs(folder, exist_ok=True)
    s = serial.Serial()
    s.port, s.timeout, s.dtr, s.rts = glob.glob("/dev/cu.usbmodem*")[0], 5, False, False
    s.open()
    for i, name in enumerate(STATES):
        s.write(b"!%d\n" % i)
        time.sleep(0.6)
        capture(s, os.path.join(folder, name + ".png"))
    s.write(b"!0\n")
    for pages in WIDGETS:
        touch(s, 250, 50)  # swipe to the next widget
        for name in pages:
            capture(s, os.path.join(folder, name + ".png"))
            touch(s, 160, 160)  # tap for the next page
    touch(s, 250, 50)  # past the last one is the first
    s.write(b"!a\n")
    print("Saved", len(STATES) + sum(map(len, WIDGETS)), "screenshots to", folder)


if __name__ == "__main__":
    main(sys.argv[1])
