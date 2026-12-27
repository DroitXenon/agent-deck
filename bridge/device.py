"""Finds and writes to the CoreS3's USB serial port. macOS, no dependencies."""
import fcntl
import os
import plistlib
import select
import struct
import subprocess
import termios

ESPRESSIF = 0x303A
TIOCMBIC = 0x8004746B  # clear modem lines
DTR_RTS = 0x002 | 0x004

def find_port(tree=None):
    if tree is None:
        run = subprocess.run(["ioreg", "-a", "-r", "-l", "-c", "IOUSBHostDevice"],
                             capture_output=True, timeout=5)
        tree = plistlib.loads(run.stdout) if run.stdout.strip() else []
    for node in tree:
        if node.get("idVendor") == ESPRESSIF:
            port = _callout(node)
            if port:
                return port
    return None

def _callout(node):
    if "IOCalloutDevice" in node:
        return node["IOCalloutDevice"]
    for child in node.get("IORegistryEntryChildren", []):
        port = _callout(child)
        if port:
            return port
    return None

class Port:
    def __init__(self, path):
        self.path = path
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            fcntl.ioctl(self.fd, termios.TIOCEXCL)
            attrs = termios.tcgetattr(self.fd)
            attrs[0] = attrs[1] = attrs[3] = 0
            # No HUPCL: closing the port must not toggle lines that reset the chip.
            attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
            termios.tcsetattr(self.fd, termios.TCSANOW, attrs)
            fcntl.ioctl(self.fd, TIOCMBIC, struct.pack("i", DTR_RTS))
        except BaseException:
            os.close(self.fd)
            raise

    def write(self, data):
        """Writes what fits now. False means the device is not keeping up."""
        while data:
            try:
                data = data[os.write(self.fd, data):]
            except BlockingIOError:

                if not select.select([], [self.fd], [], 0.5)[1]:
                    return False
        return True

    def read(self):
        try:
            return os.read(self.fd, 4096)
        except BlockingIOError:
            return b""

    def close(self):
        os.close(self.fd)
