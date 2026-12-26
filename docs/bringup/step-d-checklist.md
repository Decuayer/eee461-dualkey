# Step D bench checklist (application build)

Build: `cd firmware && cmake --preset hw-debug && cmake --build --preset hw-debug`, flash
`firmware/build/hw-debug/dualkey.elf`. Start the logger as in step-c-checklist.md.
Two MIFARE cards are needed (M = master, U = user). Use dummy PINs. **Result** is filled in by the
person at the bench; sim and host results do not count here.

Filled in on 26.12.2026 from [bench-bringup-handoff.md](bench-bringup-handoff.md) and the logs in
`docs/evidence/bench-logs/` (folder names in backticks). No multimeter (DMM) and no logic analyzer (LA) was
available. Sim and host values are quoted only as such; they are not bench results.

| # | Do | Expected | Result |
|---|---|---|---|
| D1 | Power on, empty table | `BOOT,-,POR`, `STORE,-,EMPTY`, red LED, bolt locked | `BOOT,-,PIN` (pin reset), `STORE,-,EMPTY` (`20261226-021149`); `BOOT,-,POR` + `EMPTY` in `20261223-034944` |
| D2 | Tap M, PIN + `#`, same PIN + `#` | `ENROL,U00,OK`; OLED shows only `*` | `ENROL,U00,OK` (`20261226-021149`); OLED shows only `*` |
| D3 | Unplug 10 s, plug in (USB **and** 5 V) | `STORE,-,PAGE_A` or `PAGE_B` (T-9) | `BOOT,-,POR`, `STORE,-,PAGE_B`, U00 and U01 still known (`20261226-022643`). 2 users, 2 logged power cuts; not the 20 × 20 of T-9 |
| D4 | Tap M, PIN + `#`; `A`; tap U; PIN + `#` twice | `ADMIN,U00,ENTER`, `ENROL,U01,OK`, `ADMIN,U00,EXIT` | `ADMIN,U00,ENTER` → `ENROL,U01,OK` → `ADMIN,U00,EXIT`, 14.4 s (`20261226-021149`) |
| D5 | Tap U, right PIN + `#`, door closed | `GRANT,U01,OK`, green LED, bolt opens; `RELOCK` 5.0 s ±0.1 s later | `GRANT,U01,OK`; `RELOCK` 5000 ms after the door closed (333088 → 338088 ms, `20261226-021149`) |
| D6 | Tap U, wrong PIN + `#` | `DENY,U01,BAD_PIN`, 1 s low tone, bolt does not move | `DENY,U01,BAD_PIN`, low tone, bolt stays locked. Tone length not measured (no LA) |
| D7 | 3 wrong PINs, then the right one | `LOCKOUT,U01,START`; keys ignored; `END` after 30 s ±0.5 s (T-6) | `LOCKOUT` 82120 → 112120 ms = 30000 ms (`20261226-022643`). The log does not show which keys were pressed during it |
| D8 | During a lockout press exit | `LOCKOUT,U01,END`, `EXIT,-,OK`, bolt opens | `LOCKOUT,U01,END` and `EXIT,-,OK` in the same ms (161414), 3.1 s into the lockout; bolt opens (`20261226-022643`) |
| D9 | Grant, open the door, wait | one `DOOR,-,OPEN` per movement; `ALARM,-,DOOR_OPEN` 15 s later, 4 kHz tone | `ALARM,-,DOOR_OPEN` 15000 ms after opening (347458 → 362458, `20261226-021149`); one `OPEN` frame per opening. 4 kHz not measured (no LA) |
| D10 | Close the door | `DOOR,-,CLOSED`, `ALARM,-,CLEAR`, `RELOCK,-,OK`, tone stops | `DOOR,-,CLOSED`, `ALARM,-,CLEAR`, `RELOCK,-,OK` in the same ms (365321), then 4 bounce edges within 1 ms |
| D11 | In ADMIN send `LIST`, `ADD`, `DEL` from the logger | `ACK` as in docs/protocol.md; outside ADMIN `NAK,NOT_ADMIN` | `LIST` → `NAK,NOT_ADMIN` outside ADMIN, `ACK,LIST,2,U00,U01` inside (`20261226-022643`). `ADD` / `DEL` by UART not tested on bench; host tests pass |
| D12 | In ADMIN send `HANG` | `ACK,HANG`, `BOOT,-,IWDG` after 0.8–1.7 s, bolt locked (T-19) | `ACK,HANG` → `BOOT,-,IWDG` in 1.06 s (PC time stamps), then `STORE,-,PAGE_B` (`20261226-022643`) |
| D13 | Unplug the OLED, plug it in again | system keeps working; picture returns within about 5 s | Not recorded on bench; not covered by sim or host tests |
| D14 | Leave idle 30 s, press a key | OLED goes dark, then comes back | OLED goes dark after 30 s idle and returns on a key (by eye) |
| D15 | After all of the above read `g_stack_used` in the debugger | < 2048 B (T-22) | Not measured on bench (no debugger session); no sim or host value. Static RAM 7824 B incl. 2 KB stack reserve |
| D16 | Flash `hw-keylog`, press each key 10 times at 5/s | 160 `KEY` frames, right values, no doubles (T-2). **Flash a normal build afterwards** | 160/160 `KEY` frames, 16 keys × 10 in order, 0 doubles, 0 misses (`20261226-024638_T-2`), at about 2.3 presses/s, not 5/s. hw-debug flashed again afterwards |
