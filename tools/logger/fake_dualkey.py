#!/usr/bin/env python3
"""Fake DualKey board: sends $EVT frames so the logger can be tried
without hardware, and answers $CMD frames with $ACK / $NAK.

macOS / Linux (virtual serial port through a pty):
    python fake_dualkey.py                 # prints e.g. /dev/ttys004
    python dualkey_logger.py -p /dev/ttys004 --test T-11 --count 50

Windows: create a virtual COM pair (e.g. com0com COM10<->COM11), then
    python fake_dualkey.py --port COM10
    python dualkey_logger.py -p COM11

The event codes/results used here are guesses until the firmware defines
them (see README, assumption A3).
"""

from __future__ import annotations

import argparse
import os
import random
import sys
import time

from dualkey_protocol import build_frame, parse_line

EVENTS = [
    ("GRANT", "U03", "OK"),
    ("GRANT", "U07", "OK"),
    ("DENY", "U03", "BAD_PIN"),
    ("DENY", "UID:9A3F", "UNKNOWN_CARD"),
    ("DENY", "U12", "TIMEOUT"),
    ("LOCKOUT", "U03", "30S"),
    ("EXIT", "-", "OK"),
    ("DOOR", "-", "OPEN"),
    ("DOOR", "-", "CLOSED"),
    ("ALARM", "-", "DOOR_OPEN"),
    ("VLOW", "-", "4.42V"),
]


class Port:
    def __init__(self, port: str | None, baud: int):
        if port:
            import serial
            self.ser = serial.serial_for_url(port, baudrate=baud, timeout=0)
            self.name = port
            self.fd = None
        else:
            import pty
            import tty
            master, slave = pty.openpty()
            tty.setraw(slave)
            os.set_blocking(master, False)
            self.fd, self.ser = master, None
            self.name = os.ttyname(slave)
            self._slave = slave  # keep open

    def write(self, s: str) -> None:
        data = s.encode("ascii")
        if self.ser:
            self.ser.write(data)
        else:
            os.write(self.fd, data)

    def read(self) -> bytes:
        try:
            return self.ser.read(256) if self.ser else os.read(self.fd, 256)
        except (BlockingIOError, OSError):
            return b""


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="real/virtual port to write to (default: create a pty)")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--rate", type=float, default=5.0, help="events per second (default 5)")
    ap.add_argument("--count", type=int, default=0, help="stop after N events (0 = forever)")
    ap.add_argument("--bad-crc", type=float, default=0.0, help="fraction of frames with a corrupted CRC")
    ap.add_argument("--seed", type=int)
    args = ap.parse_args()
    rnd = random.Random(args.seed)

    p = Port(args.port, args.baud)
    print(f"Fake DualKey on {p.name}  (Ctrl+C to stop)", flush=True)
    p.write("DualKey fw v0.1 boot\r\n")  # non-frame text line, like a banner

    t0 = time.monotonic()
    sent = 0
    rx = b""
    try:
        while not args.count or sent < args.count:
            t_ms = int((time.monotonic() - t0) * 1000)
            code, who, res = rnd.choice(EVENTS)
            frame = build_frame(f"EVT,{t_ms},{code},{who},{res}")
            if rnd.random() < args.bad_crc:
                frame = frame[:-4] + "00\r\n"
            p.write(frame)
            sent += 1

            end = time.monotonic() + 1.0 / args.rate
            while time.monotonic() < end:
                rx += p.read()
                while b"\n" in rx:
                    line, rx = rx.split(b"\n", 1)
                    fr = parse_line(line.decode("ascii", "replace"))
                    if fr.kind != "CMD":
                        continue
                    if not fr.crc_ok:
                        p.write(build_frame("NAK,CRC"))
                    elif fr.fields[:1] == ["LIST"]:
                        p.write(build_frame("ACK,LIST,2,U03,U07"))
                    elif fr.fields[:1] in (["ADD"], ["DEL"]):
                        p.write(build_frame(f"ACK,{fr.fields[0]}"))
                    else:
                        p.write(build_frame("NAK,SYNTAX"))
                time.sleep(0.005)
    except KeyboardInterrupt:
        pass
    print(f"sent {sent} events", file=sys.stderr)
    time.sleep(0.5)  # let the reader drain the pty
    return 0


if __name__ == "__main__":
    sys.exit(main())
