# Step D bench checklist (application build)

Build: `cd firmware && cmake --preset hw-debug && cmake --build --preset hw-debug`, flash
`firmware/build/hw-debug/dualkey.elf`. Start the logger as in step-c-checklist.md.
Two MIFARE cards are needed (M = master, U = user). Use dummy PINs. **Result** is filled in by the
person at the bench; sim and host results do not count here.

| # | Do | Expected | Result |
|---|---|---|---|
| D1 | Power on, empty table | `BOOT,-,POR`, `STORE,-,EMPTY`, red LED, bolt locked | |
| D2 | Tap M, PIN + `#`, same PIN + `#` | `ENROL,U00,OK`; OLED shows only `*` | |
| D3 | Unplug 10 s, plug in (USB **and** 5 V) | `STORE,-,PAGE_A` or `PAGE_B` (T-9) | |
| D4 | Tap M, PIN + `#`; `A`; tap U; PIN + `#` twice | `ADMIN,U00,ENTER`, `ENROL,U01,OK`, `ADMIN,U00,EXIT` | |
| D5 | Tap U, right PIN + `#`, door closed | `GRANT,U01,OK`, green LED, bolt opens; `RELOCK` 5.0 s ±0.1 s later | |
| D6 | Tap U, wrong PIN + `#` | `DENY,U01,BAD_PIN`, 1 s low tone, bolt does not move | |
| D7 | 3 wrong PINs, then the right one | `LOCKOUT,U01,START`; keys ignored; `END` after 30 s ±0.5 s (T-6) | |
| D8 | During a lockout press exit | `LOCKOUT,U01,END`, `EXIT,-,OK`, bolt opens | |
| D9 | Grant, open the door, wait | one `DOOR,-,OPEN` per movement; `ALARM,-,DOOR_OPEN` 15 s later, 4 kHz tone | |
| D10 | Close the door | `DOOR,-,CLOSED`, `ALARM,-,CLEAR`, `RELOCK,-,OK`, tone stops | |
| D11 | In ADMIN send `LIST`, `ADD`, `DEL` from the logger | `ACK` as in docs/protocol.md; outside ADMIN `NAK,NOT_ADMIN` | |
| D12 | In ADMIN send `HANG` | `ACK,HANG`, `BOOT,-,IWDG` after 0.8–1.7 s, bolt locked (T-19) | |
| D13 | Unplug the OLED, plug it in again | system keeps working; picture returns within about 5 s | |
| D14 | Leave idle 30 s, press a key | OLED goes dark, then comes back | |
| D15 | After all of the above read `g_stack_used` in the debugger | < 2048 B (T-22) | |
| D16 | Flash `hw-keylog`, press each key 10 times at 5/s | 160 `KEY` frames, right values, no doubles (T-2). **Flash a normal build afterwards** | |
