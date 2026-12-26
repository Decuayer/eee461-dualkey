"""DualKey UART frame protocol (proposal Section 7.5).

Frames are ASCII lines:

    $<TYPE>,<field>,<field>,...*<CRC8>\r\n

* CRC-8, polynomial 0x07, initial value 0x00, no reflection, no final XOR
  (CRC-8/SMBUS). It covers the characters between '$' and '*' and is sent
  as two upper-case hex digits.
* MCU -> PC event:  $EVT,<t_ms>,<code>,<user|uid>,<result>*CC
* PC -> MCU admin:  $CMD,ADD,<uid_hex>,<pin>*CC / $CMD,DEL,<idx>*CC / $CMD,LIST*CC
* MCU replies:      $ACK,...*CC  or  $NAK,<err>*CC

ASSUMPTION A1: the receiver accepts the CRC hex digits in either case.
ASSUMPTION A2: anything that does not start with '$' (boot banners, printf
debugging) is kept in the raw log and the CSV as type "TEXT", not dropped.
"""

from __future__ import annotations

import re
from dataclasses import dataclass, field

CRC8_POLY = 0x07
CRC8_INIT = 0x00

# Pre-computed table: crc8 of one byte.
_TABLE = []
for _b in range(256):
    _c = _b
    for _ in range(8):
        _c = ((_c << 1) ^ CRC8_POLY) & 0xFF if _c & 0x80 else (_c << 1) & 0xFF
    _TABLE.append(_c)


def crc8(data: bytes | str, init: int = CRC8_INIT) -> int:
    """CRC-8 poly 0x07, init 0x00 (same as the firmware)."""
    if isinstance(data, str):
        data = data.encode("ascii", errors="replace")
    c = init
    for b in data:
        c = _TABLE[c ^ b]
    return c


def build_frame(body: str) -> str:
    """Wrap a frame body (e.g. 'CMD,LIST') as '$CMD,LIST*XX\\r\\n'.

    A leading '$' and a trailing '*..' on the input are stripped first, so
    'CMD,LIST', '$CMD,LIST' and '$CMD,LIST*00' all give the same frame.
    """
    body = body.strip()
    if body.startswith("$"):
        body = body[1:]
    if "*" in body:
        body = body.split("*", 1)[0]
    return f"${body}*{crc8(body):02X}\r\n"


_FRAME_RE = re.compile(r"^\$(?P<body>[^*]*)\*(?P<crc>[0-9A-Fa-f]{2})$")

# Event field names, in order after the type.
EVT_FIELDS = ("t_ms", "code", "id", "result")

# A field that is exactly 4 digits could be a leaked PIN (NFR-8 / T-21).
_PIN_LIKE = re.compile(r"^\d{4}$")


@dataclass
class Frame:
    raw: str                      # line without CR/LF
    kind: str                     # EVT, ACK, NAK, CMD, ..., TEXT or BAD
    fields: list[str] = field(default_factory=list)
    crc_rx: int | None = None
    crc_calc: int | None = None
    error: str = ""               # why a frame is BAD / not CRC-valid

    @property
    def crc_ok(self) -> bool | None:
        if self.crc_rx is None:
            return None
        return self.crc_rx == self.crc_calc

    # Convenience accessors for $EVT frames ---------------------------------
    def evt(self, name: str) -> str:
        if self.kind != "EVT":
            return ""
        i = EVT_FIELDS.index(name)
        return self.fields[i] if i < len(self.fields) else ""

    @property
    def t_ms(self) -> int | None:
        v = self.evt("t_ms")
        return int(v) if v.isdigit() else None

    def pin_like_fields(self) -> list[str]:
        """Fields (other than t_ms) that look like a 4-digit PIN."""
        skip = 1 if self.kind == "EVT" else 0
        return [f for f in self.fields[skip:] if _PIN_LIKE.match(f)]


def parse_line(line: str) -> Frame:
    """Parse one received line (CR/LF already removed or not)."""
    raw = line.rstrip("\r\n")
    s = raw.strip()
    if not s.startswith("$"):
        return Frame(raw=raw, kind="TEXT")
    m = _FRAME_RE.match(s)
    if not m:
        return Frame(raw=raw, kind="BAD", error="no *CC checksum or bad syntax")
    body = m.group("body")
    parts = body.split(",")
    kind = parts[0] or "?"
    fr = Frame(
        raw=raw,
        kind=kind,
        fields=parts[1:],
        crc_rx=int(m.group("crc"), 16),
        crc_calc=crc8(body),
    )
    if not fr.crc_ok:
        fr.error = f"CRC mismatch: got {fr.crc_rx:02X}, expected {fr.crc_calc:02X}"
    elif kind == "EVT" and len(fr.fields) != len(EVT_FIELDS):
        fr.error = f"EVT has {len(fr.fields)} fields, expected {len(EVT_FIELDS)}"
    elif kind == "EVT" and fr.t_ms is None:
        fr.error = "EVT t_ms is not a number"
    return fr


# NFR-8 / T-21: the operator types "$CMD,ADD,<uid>,<pin>" in interactive mode.
# The PIN must never reach raw.log, frames.csv or the console, in either
# direction (a loop-back port or a misbehaving board could echo it).
PIN_MASK = "****"
_ADD_PIN_RE = re.compile(r"^(\s*\$?CMD,ADD,[^,*]*,)[^,*\r\n]*")


def mask_secrets(fr: Frame) -> Frame:
    """Return a copy of fr with the PIN of a CMD,ADD frame replaced by ****.

    The CRC fields are kept from the original frame, so crc_ok still says
    whether the frame on the wire was valid. Other frames are returned as is.
    """
    raw = _ADD_PIN_RE.sub(lambda m: m.group(1) + PIN_MASK, fr.raw)
    if raw == fr.raw:
        return fr
    fields = list(fr.fields)
    if fr.kind == "CMD" and len(fields) >= 3 and fields[0] == "ADD":
        fields[2] = PIN_MASK
    return Frame(raw=raw, kind=fr.kind, fields=fields, crc_rx=fr.crc_rx,
                 crc_calc=fr.crc_calc, error=fr.error)
