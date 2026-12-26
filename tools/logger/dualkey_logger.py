#!/usr/bin/env python3
"""DualKey PC UART logger.

Reads the DualKey event stream (USART1, 115200 8N1 via CP2102), timestamps
every line on the PC, checks the CRC-8 of every frame, and saves one folder
per run:

    logs/<YYYYmmdd-HHMMSS>_<test>/
        raw.log       every line exactly as received/sent, with PC timestamp
        frames.csv    one row per line, parsed fields + CRC result
        summary.txt   counts, CRC errors, event codes, resets, PIN-leak check
        summary.json  the same, machine-readable (for the test log/report)

Examples:
    python dualkey_logger.py --list-ports
    python dualkey_logger.py -p /dev/tty.usbserial-0001 --test T-11 --count 50
    python dualkey_logger.py -p COM5 --test T-10 --interactive
    python dualkey_logger.py -p COM5 --send "CMD,LIST"
    python dualkey_logger.py --replay old_capture.txt --test T-11

Stop with Ctrl+C at any time; files are flushed after every line.
"""

from __future__ import annotations

import argparse
import csv
import json
import re
import sys
import threading
import time
from collections import Counter
from datetime import datetime
from pathlib import Path

from dualkey_protocol import Frame, build_frame, mask_secrets, parse_line

TEST_IDS = [f"T-{i}" for i in range(1, 23)]

CSV_COLUMNS = [
    "host_time",      # PC wall clock, ISO 8601 with ms
    "host_ms",        # ms since the run started (PC monotonic clock)
    "dir",            # rx (MCU->PC) or tx (PC->MCU)
    "type",           # EVT / ACK / NAK / CMD / TEXT / BAD / ...
    "t_ms",           # MCU timestamp from $EVT
    "mcu_dt_ms",      # t_ms minus previous EVT's t_ms
    "code",
    "id",             # user index Uxx or partial UID
    "result",
    "fields",         # all fields after the type, '|' separated
    "crc_rx",
    "crc_calc",
    "crc_ok",         # 1 / 0 / empty for TEXT
    "error",
    "raw",
]


def normalise_test_id(s: str | None) -> str | None:
    if not s:
        return None
    m = re.fullmatch(r"(?:[Tt]-?)?(\d{1,2})", s.strip())
    if not m or not 1 <= int(m.group(1)) <= 22:
        raise argparse.ArgumentTypeError(f"test id must be T-1 .. T-22, got {s!r}")
    return f"T-{int(m.group(1))}"


class RunLog:
    """Writes raw.log / frames.csv and keeps the statistics for one run."""

    def __init__(self, out_dir: Path, test: str | None, meta: dict, echo: bool = True):
        stamp = datetime.now().strftime("%Y%m%d-%H%M%S")
        name = f"{stamp}_{test}" if test else stamp
        self.dir = out_dir / name
        n = 1
        while self.dir.exists():
            n += 1
            self.dir = out_dir / f"{name}_{n}"
        self.dir.mkdir(parents=True)

        self.meta = dict(meta, test=test, run_dir=str(self.dir))
        self.echo = echo
        self.t0 = time.perf_counter()
        self.start_time = datetime.now()

        self._raw = open(self.dir / "raw.log", "w", encoding="utf-8", newline="\n")
        self._csv_f = open(self.dir / "frames.csv", "w", encoding="utf-8", newline="")
        self._csv = csv.DictWriter(self._csv_f, fieldnames=CSV_COLUMNS)
        self._csv.writeheader()
        self._raw.write(f"# DualKey UART log  {json.dumps(self.meta, ensure_ascii=False)}\n")
        self._raw.write("# host_time\thost_ms\tdir\tline\n")
        self._lock = threading.Lock()

        # statistics
        self.types: Counter[str] = Counter()
        self.codes: Counter[str] = Counter()
        self.results: Counter[str] = Counter()
        self.crc_ok = 0
        self.crc_bad = 0
        self.malformed: list[str] = []
        self.pin_like: list[str] = []
        self.resets: list[str] = []
        self.evt_count = 0
        self._last_t_ms: int | None = None
        self.rx_lines = 0
        self.tx_lines = 0

    # ------------------------------------------------------------------
    def record(self, line: str, direction: str = "rx",
               host_time: datetime | None = None, host_ms: float | None = None) -> Frame:
        host_time = host_time or datetime.now()
        if host_ms is None:
            host_ms = (time.perf_counter() - self.t0) * 1000.0
        fr = mask_secrets(parse_line(line))   # NFR-8: never log a PIN

        with self._lock:
            mcu_dt = ""
            if direction == "rx":
                self.rx_lines += 1
                self.types[fr.kind] += 1
                if fr.crc_ok is True:
                    self.crc_ok += 1
                elif fr.crc_ok is False:
                    self.crc_bad += 1
                if fr.error:
                    self.malformed.append(f"{host_ms:.0f} ms: {fr.error}: {fr.raw}")
                if fr.kind == "EVT" and fr.crc_ok:
                    self.evt_count += 1
                    self.codes[fr.evt("code")] += 1
                    self.results[fr.evt("result")] += 1
                    t = fr.t_ms
                    if t is not None:
                        if self._last_t_ms is not None:
                            if t < self._last_t_ms:
                                self.resets.append(
                                    f"{host_ms:.0f} ms: t_ms went back {self._last_t_ms} -> {t} (MCU reset?)")
                            mcu_dt = t - self._last_t_ms
                        self._last_t_ms = t
                if fr.kind != "TEXT":
                    leaks = fr.pin_like_fields()
                    if leaks:
                        self.pin_like.append(f"{host_ms:.0f} ms: {fr.raw}")
            else:
                self.tx_lines += 1

            iso = host_time.isoformat(timespec="milliseconds")
            self._raw.write(f"{iso}\t{host_ms:.1f}\t{direction}\t{fr.raw}\n")
            self._raw.flush()
            self._csv.writerow({
                "host_time": iso,
                "host_ms": f"{host_ms:.1f}",
                "dir": direction,
                "type": fr.kind,
                "t_ms": fr.evt("t_ms"),
                "mcu_dt_ms": mcu_dt,
                "code": fr.evt("code"),
                "id": fr.evt("id"),
                "result": fr.evt("result"),
                "fields": "|".join(fr.fields),
                "crc_rx": "" if fr.crc_rx is None else f"{fr.crc_rx:02X}",
                "crc_calc": "" if fr.crc_calc is None else f"{fr.crc_calc:02X}",
                "crc_ok": "" if fr.crc_ok is None else int(fr.crc_ok),
                "error": fr.error,
                "raw": fr.raw,
            })
            self._csv_f.flush()

        if self.echo:
            self._print(fr, direction, host_ms)
        return fr

    def _print(self, fr: Frame, direction: str, host_ms: float) -> None:
        arrow = "<-" if direction == "rx" else "->"
        if direction == "tx":
            flag = "  "
        elif fr.crc_ok is False or fr.kind == "BAD" or fr.error:
            flag = "!!"
        elif fr.kind == "TEXT":
            flag = "  "
        else:
            flag = "ok"
        msg = f"[{host_ms / 1000:9.3f}s] {arrow} {flag} {fr.raw}"
        if fr.error and direction == "rx":
            msg += f"    <-- {fr.error}"
        print(msg, flush=True)

    # ------------------------------------------------------------------
    def summary(self) -> dict:
        frames = self.crc_ok + self.crc_bad
        return {
            **self.meta,
            "started": self.start_time.isoformat(timespec="seconds"),
            "duration_s": round(time.perf_counter() - self.t0, 3),
            "rx_lines": self.rx_lines,
            "tx_lines": self.tx_lines,
            "frames": frames,
            "crc_ok": self.crc_ok,
            "crc_bad": self.crc_bad,
            "crc_ok_ratio": f"{self.crc_ok}/{frames}",
            "evt_valid": self.evt_count,
            "types": dict(self.types),
            "evt_codes": dict(self.codes),
            "evt_results": dict(self.results),
            "malformed": self.malformed,
            "mcu_resets": self.resets,
            "pin_like_fields": self.pin_like,
        }

    def close(self) -> dict:
        s = self.summary()
        with self._lock:
            self._raw.close()
            self._csv_f.close()
        (self.dir / "summary.json").write_text(json.dumps(s, indent=2, ensure_ascii=False), encoding="utf-8")
        lines = [
            f"DualKey UART log summary",
            f"test        : {s['test'] or '-'}",
            f"note        : {s.get('note') or '-'}",
            f"source      : {s.get('source')}",
            f"started     : {s['started']}   duration {s['duration_s']} s",
            f"lines rx/tx : {s['rx_lines']} / {s['tx_lines']}",
            f"frames      : {s['frames']}   CRC ok {s['crc_ok']}, CRC bad {s['crc_bad']}",
            f"valid EVT   : {s['evt_valid']}",
            f"types       : {s['types']}",
            f"EVT codes   : {s['evt_codes']}",
            f"EVT results : {s['evt_results']}",
            f"MCU resets  : {len(s['mcu_resets'])}",
            *[f"   {r}" for r in s["mcu_resets"]],
            f"PIN-like fields (NFR-8/T-21, want 0): {len(s['pin_like_fields'])}",
            *[f"   {r}" for r in s["pin_like_fields"]],
            f"bad / malformed lines: {len(s['malformed'])}",
            *[f"   {r}" for r in s["malformed"][:50]],
        ]
        text = "\n".join(lines) + "\n"
        (self.dir / "summary.txt").write_text(text, encoding="utf-8")
        return s


# ----------------------------------------------------------------------
def list_ports() -> None:
    from serial.tools import list_ports as lp
    ports = list(lp.comports())
    if not ports:
        print("No serial ports found.")
    for p in ports:
        print(f"{p.device:30s} {p.description}  [{p.hwid}]")
    print("\nThe CP2102 usually shows as 'CP2102 ...' / 'Silicon Labs', "
          "/dev/tty.usbserial-* (macOS), /dev/ttyUSB* (Linux) or COMx (Windows).")


def run_serial(args, log: RunLog) -> None:
    import serial

    ser = serial.serial_for_url(args.port, baudrate=args.baud, bytesize=8,
                                parity="N", stopbits=1, timeout=0.1)
    if args.reset_buffer:
        ser.reset_input_buffer()
    stop = threading.Event()
    tx_lock = threading.Lock()

    def send(body: str) -> None:
        frame = build_frame(body)
        with tx_lock:
            ser.write(frame.encode("ascii"))
            ser.flush()
        log.record(frame, "tx")

    if args.interactive:
        def stdin_loop():
            print("Interactive: type a frame body such as CMD,LIST and press Enter "
                  "(CRC is added). Ctrl+C to stop.", flush=True)
            for line in sys.stdin:
                line = line.strip()
                if line:
                    try:
                        send(line)
                    except Exception as e:  # noqa: BLE001
                        print(f"send failed: {e}", file=sys.stderr)
                if stop.is_set():
                    break
        threading.Thread(target=stdin_loop, daemon=True).start()

    for body in args.send or []:
        send(body)

    deadline = time.monotonic() + args.duration if args.duration else None
    buf = b""
    try:
        while True:
            if deadline and time.monotonic() >= deadline:
                print(f"Duration {args.duration} s reached.")
                break
            if args.count and log.evt_count >= args.count:
                print(f"{args.count} valid EVT frames received.")
                break
            chunk = ser.read(ser.in_waiting or 1)
            if not chunk:
                continue
            buf += chunk
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                text = line.decode("ascii", errors="replace").rstrip("\r")
                if text.strip():
                    log.record(text, "rx")
            if len(buf) > 4096:  # no newline for a long time: flush as one line
                log.record(buf.decode("ascii", errors="replace"), "rx")
                buf = b""
    except KeyboardInterrupt:
        print("\nStopped by user.")
    except serial.SerialException as e:
        print(f"\nSerial error: {e}", file=sys.stderr)
    finally:
        stop.set()
        if buf.strip():
            log.record(buf.decode("ascii", errors="replace"), "rx")
        ser.close()


_RAW_LINE = re.compile(r"^(?P<iso>\d{4}-\d\d-\d\dT[\d:.]+)\t(?P<ms>[\d.]+)\t(?P<dir>rx|tx)\t(?P<line>.*)$")


def run_replay(path: Path, log: RunLog) -> None:
    """Re-parse a saved capture: our raw.log, or any plain text dump."""
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if not line.strip() or line.startswith("# "):
                continue
            m = _RAW_LINE.match(line)
            if m:
                log.record(m.group("line"), m.group("dir"),
                           datetime.fromisoformat(m.group("iso")), float(m.group("ms")))
            else:
                log.record(line, "rx")


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="DualKey UART logger (EEE 461).",
                                 formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("Examples:")[1])
    ap.add_argument("-p", "--port", help="serial port, e.g. COM5, /dev/ttyUSB0, "
                    "/dev/tty.usbserial-0001, or a pyserial URL such as socket://localhost:4000")
    ap.add_argument("-b", "--baud", type=int, default=115200, help="baud rate (default 115200)")
    ap.add_argument("-t", "--test", type=normalise_test_id, help="test id T-1 .. T-22 (names the run folder)")
    ap.add_argument("-n", "--note", default="", help="free text saved with the run, e.g. 'card at 3 cm'")
    ap.add_argument("-o", "--out", type=Path, default=Path("logs"), help="output folder (default ./logs)")
    ap.add_argument("-d", "--duration", type=float, help="stop after this many seconds")
    ap.add_argument("-c", "--count", type=int, help="stop after this many valid $EVT frames (e.g. 50 for T-11)")
    ap.add_argument("-s", "--send", action="append", metavar="BODY",
                    help="send a frame at start, CRC added, e.g. --send CMD,LIST (repeatable)")
    ap.add_argument("-i", "--interactive", action="store_true",
                    help="read frame bodies from the keyboard and send them (CRC added)")
    ap.add_argument("--reset-buffer", action="store_true", help="drop bytes already waiting in the port")
    ap.add_argument("-q", "--quiet", action="store_true", help="do not print lines to the console")
    ap.add_argument("--replay", type=Path, help="parse a saved capture instead of a serial port")
    ap.add_argument("--list-ports", action="store_true", help="list serial ports and exit")
    args = ap.parse_args(argv)

    if args.list_ports:
        list_ports()
        return 0
    if not args.port and not args.replay:
        ap.error("give --port (or --replay FILE, or --list-ports)")

    source = f"replay:{args.replay}" if args.replay else f"{args.port}@{args.baud} 8N1"
    log = RunLog(args.out, args.test, {"source": source, "note": args.note}, echo=not args.quiet)
    print(f"Logging to {log.dir}", flush=True)
    try:
        if args.replay:
            run_replay(args.replay, log)
        else:
            run_serial(args, log)
    finally:
        s = log.close()
        print((log.dir / "summary.txt").read_text(encoding="utf-8"))
    return 0 if s["crc_bad"] == 0 and not s["malformed"] else 1


if __name__ == "__main__":
    sys.exit(main())
