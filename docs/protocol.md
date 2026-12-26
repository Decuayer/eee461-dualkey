# DualKey UART protocol (FR-10, proposal §7.5)

Single source of truth in code: `firmware/app/protocol_codes.h`.
PC side: `tools/logger/dualkey_protocol.py` (merged first; the firmware matches it).
`tools/logger/fake_dualkey.py` uses exactly the codes below. Change all three together.

## Physical layer
USART1, PA9 TX / PA10 RX, 115200 bit/s, 8N1, via CP2102. TX by DMA1 Ch4 on
hardware, TXE interrupt in `SIM_BUILD` (Wokwi has no DMA). 16-frame TX queue;
when it is full new frames are dropped and counted (see `TXOVF`).

## Framing
```
$<TYPE>,<field>,...*<CC>\r\n
```
* `CC` = CRC-8, poly 0x07, init 0x00, no reflection, no xorout (**CRC-8/SMBUS**)
  over the bytes strictly between `$` and `*`, two **upper-case** hex digits
  (the firmware accepts either case on input, logger assumption A1).
* Check value: `crc8("123456789") = 0xF4`.
* Test vector: body `EVT,123456,GRANT,U03,OK` → `05`.
  **Deviation from proposal:** §7.5 shows `*5A` for this example; that value is wrong.
* Max frame 128 bytes including `$`, `*CC`, CR, LF (longest: `ACK,LIST` with 20 users = 97).
* Lines that do not start with `$` (boot banner `DualKey fw x.y.z (hw|sim)`) are
  plain text; the logger stores them as `TEXT`.

## Events (MCU → PC): `$EVT,<t_ms>,<code>,<id>,<result>*CC`
Exactly 4 fields. `t_ms` = ms since reset (32-bit, wraps after 49.7 days).

`id` is one of:
* `U00`..`U19` – enrolled user index (never a name),
* `UID:XXXX` – unknown card, only the first 2 UID bytes (privacy, proposal §13),
* `-` – not tied to a user.

**NFR-8 rule:** no field other than `t_ms` may ever be a bare 4-digit number
(the logger's T-21 PIN-leak check). `proto_build_evt()` refuses to build such a
frame. Voltages are therefore sent as `4.42V`, counters as `DROP:12`.

| code | id | result | when | requirement |
|------|----|--------|------|-------------|
| `BOOT` | `-` | `POR` / `PIN` / `SFT` / `IWDG` / `WWDG` / `LPWR` / `UNK` | first frame after every reset; cause from `RCC_CSR`, then `RMVF` | NFR-6, NFR-7 (T-19, T-20) |
| `GRANT` | `Uxx` | `OK` | card + PIN correct, bolt unlocked | FR-3, FR-4 |
| `DENY` | `Uxx` / `UID:XXXX` | `BAD_PIN` / `UNKNOWN_CARD` / `TIMEOUT` / `CANCEL` | wrong PIN, unknown card, 10 s PIN timeout, `*` pressed | FR-3 |
| `LOCKOUT` | `Uxx` | `START` / `END` | 3rd consecutive wrong PIN / 30 s later | FR-5 (T-6) |
| `EXIT` | `-` | `OK` | exit button, any state | FR-11 (T-12) |
| `DOOR` | `-` | `OPEN` / `CLOSED` | reed switch edge | FR-4, FR-12 |
| `RELOCK` | `-` | `OK` | 5 s after door closed | FR-4 (T-5) |
| `ALARM` | `-` | `DOOR_OPEN` / `CLEAR` | door open > 15 s / door closed | FR-12 (T-13) |
| `VLOW` | `-` | e.g. `4.42V` | 5 V rail < 4.5 V | FR-13 (T-14) |
| `VOK` | `-` | e.g. `4.61V` | back above 4.6 V (0.1 V hysteresis) | FR-13 |
| `ADMIN` | `Uxx` (master) | `ENTER` / `EXIT` / `TIMEOUT` | master card + master PIN; leave / 30 s idle | FR-9 |
| `ENROL` | `Uxx` (new) | `OK` | user added (keypad or UART) | FR-9 (T-10) |
| `DELETE` | `Uxx` | `OK` | user deleted | FR-9 (T-10) |
| `STORE` | `-` | `PAGE_A` / `PAGE_B` / `EMPTY` / `CRC_FAIL` | at boot: which flash copy was loaded | FR-8 (T-9) |
| `TXOVF` | `-` | `DROP:<n>` | TX queue overflowed; n = frames lost since boot | FR-10 |
| `KEY` | `-` | `K0`..`K9`, `KA`..`KD`, `KSTAR`, `KHASH` | accepted key, **only** in the T-2 bench build (`-DDUALKEY_KEYLOG=ON`) | FR-2 (T-2) |

The `KEY` frame exists only in the KEYLOG test build. That build prints
`KEYLOG TEST BUILD` at boot and shows `KEYLOG` on the OLED; CMake refuses to combine it with
the demo or release presets. Enrol only dummy PINs with it and reflash afterwards (NFR-8).

## Admin commands (PC → MCU), only in `ADMIN` state
`ADMIN` is entered with the master card + master PIN (FR-9). While in `ADMIN`, every
accepted command restarts the 30 s admin timeout; the board stays in `ADMIN` so a PC can
enrol several users in one session (keypad enrolment returns to `IDLE` after one user).

| command | reply |
|---------|-------|
| `$CMD,ADD,<uid_hex>,<pin>*CC` (UID 4 or 7 bytes = 8 or 14 hex digits, PIN 4 digits) | `$ACK,ADD,Uxx*CC` |
| `$CMD,DEL,<idx>*CC` (idx `0`..`19` or `U05`) | `$ACK,DEL,Uxx*CC` |
| `$CMD,LIST*CC` | `$ACK,LIST,<n>,Uxx,Uyy,...*CC` (indices only, no UIDs) |
| `$CMD,HANG*CC` | `$ACK,HANG*CC`, then the main loop stops feeding the IWDG → reset after ≈1 s, next frame `BOOT,-,IWDG` (T-19 / NFR-6 test hook) |

Errors: `$NAK,<err>*CC` with `err` ∈ `CRC`, `SYNTAX`, `NOT_ADMIN`, `FULL`, `DUP`,
`RANGE`, `MASTER`, `FLASH`, `TOO_LONG`. The PC waits up to 100 ms for the reply.
Checked in this order: line too long → `TOO_LONG`; frame or CRC → `SYNTAX` / `CRC`;
not in `ADMIN` → `NOT_ADMIN`; command fields → `SYNTAX`; user table → `FULL` / `DUP` /
`RANGE` (no such user) / `MASTER` (a master cannot be deleted, so admin access is never
lost) / `FLASH` (save failed, table unchanged).

The PIN inside `$CMD,ADD` is the only place a PIN crosses the link (PC → MCU,
never echoed). The logger masks it in `raw.log` / `frames.csv`
(branch `feature/logger-pin-mask`).
