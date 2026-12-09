# DualKey UART logger

PC-side logger for the DualKey event stream (USART1 → CP2102, 115200 8N1).
It timestamps every line on the PC, checks the CRC-8 of every frame, and
saves one folder per run, named after the verification test (T-1 … T-22).

## Setup

```
cd tools/logger
python -m pip install -r requirements.txt     # pyserial
python dualkey_logger.py --list-ports         # find the CP2102
```

## Typical runs

| Test | Command |
|------|---------|
| T-11 (50 events, all CRC valid) | `python dualkey_logger.py -p PORT -t T-11 -c 50` |
| T-21 (no PIN in frames) | same capture; check `PIN-like fields` = 0 in `summary.txt` |
| T-10 (UART enrolment) | `python dualkey_logger.py -p PORT -t T-10 -i` then type `CMD,ADD,04A1B2C3,1234` |
| T-9 (users kept) | `python dualkey_logger.py -p PORT -t T-9 -s CMD,LIST -d 5` |
| T-6 / T-13 / T-19 (timing from log) | `python dualkey_logger.py -p PORT -t T-6 -n "3 wrong PINs"` |
| Re-check an old capture | `python dualkey_logger.py --replay capture.txt -t T-11` |

`PORT` is e.g. `/dev/tty.usbserial-0001` (macOS), `/dev/ttyUSB0` (Linux) or `COM5`
(Windows). Any pyserial URL also works, e.g. `socket://localhost:4000`.

Options: `-d SEC` stop after a time, `-c N` stop after N valid `$EVT` frames,
`-n "note"` saved with the run, `-s BODY` send a command at start (CRC is added
for you, repeatable), `-i` type commands while logging, `-o DIR` output folder
(default `./logs`), `-q` no console echo. Stop any time with Ctrl+C.

The exit code is 0 when every frame had a valid CRC and no line was malformed, so
it can be used in scripts.

## Output (`logs/<YYYYmmdd-HHMMSS>_<test>/`)

- `raw.log`: every line as received (`rx`) or sent (`tx`), tab-separated with the PC
  wall-clock time and ms since start. Can be fed back with `--replay`.
- `frames.csv`: one row per line: `host_time, host_ms, dir, type, t_ms, mcu_dt_ms,
  code, id, result, fields, crc_rx, crc_calc, crc_ok, error, raw`.
  `mcu_dt_ms` is the MCU-side time since the previous event, useful for the
  30 s lockout (T-6) and 15 s alarm (T-13) checks.
- `summary.txt` / `summary.json`: counts, CRC ok/bad, event codes and results,
  MCU resets (t_ms going backwards, T-19/T-20), 4-digit fields that could be a
  leaked PIN (NFR-8, T-21), list of bad lines.

## Trying it without the board

```
python fake_dualkey.py                     # prints a port such as /dev/ttys004
python dualkey_logger.py -p /dev/ttys004 -t T-11 -c 50
python fake_dualkey.py --bad-crc 0.1       # inject CRC errors
```

On Windows, use a virtual COM pair (com0com) and `fake_dualkey.py --port COM10`.

## Tests

```
python -m pip install pytest
python -m pytest tools/logger/tests
```

## Protocol and assumptions

Frame: `$<TYPE>,<fields...>*<CC>\r\n`, CRC-8 poly 0x07, init 0x00 (CRC-8/SMBUS),
over the characters between `$` and `*`, sent as two hex digits.
Firmware reference (must give `crc8("123456789") == 0xF4`):

```c
uint8_t crc8(const char *s, size_t n) {
    uint8_t c = 0;
    while (n--) { c ^= (uint8_t)*s++;
        for (int i = 0; i < 8; i++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1); }
    return c;
}
```

- **A1** CRC hex digits are accepted in upper or lower case; the logger sends upper case.
- **A2** Lines not starting with `$` (boot banner, debug printf) are kept as `TEXT`, not errors.
- **A3** Event codes and results are defined by the firmware in
  `firmware/app/protocol_codes.h` and documented in `docs/protocol.md`
  (`BOOT, GRANT, DENY, LOCKOUT, EXIT, DOOR, RELOCK, ALARM, VLOW, VOK, ADMIN, ENROL,
  DELETE, STORE, TXOVF`); `fake_dualkey.py` uses the same set. The logger itself
  still accepts any text, so it does not need changing when a code is added.
- **A4** `$EVT` has exactly 4 fields (`t_ms,code,id,result`); anything else is flagged.
- **A5** The proposal's example `$EVT,123456,GRANT,U03,OK*5A` is illustrative: the
  real CRC of that body is `05`.
- **A6** The PIN-leak check flags any field (other than `t_ms`) that is exactly 4 digits.
- **A7** The PIN in `CMD,ADD,<uid>,<pin>` (typed with `-i` or `-s`) is replaced by `****`
  in `raw.log`, `frames.csv` and on the console, in both directions (NFR-8). The CRC
  columns still describe the real frame on the wire.
