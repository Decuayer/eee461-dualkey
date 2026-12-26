# DualKey – test log

Proposal §9 tests T-1..T-22, plus added tests (T-23..). Env: S = Wokwi, H = hardware,
U = host unit test (PC). Results: bench runs of 17, 23 and 26.12.2026, raw logs in `docs/evidence/bench-logs/`.

- **Pass**: measured on the real board (or by the build for T-22) and target met.
- **Partial**: works on the board, but part of the target was not tested.
- **Met by analysis**: a worst-case calculation meets the target; not measured on hardware.
- **Not verified**: no hardware measurement, because no multimeter or logic analyzer was available.
- **Fail**: target missed.

| ID | Requirement | Env | Expected (pass criterion) | Actual | Pass | Evidence |
|---|---|---|---|---|---|---|
| T-1 | FR-1, O1 | S, H | 20/20 reads at 3 cm; REQA → UID < 200 ms | 2.91 and 3.85 ms, 2 reads of one 4-byte card. Range not tested | Partial | `20261223-032439` |
| T-2 | FR-2 | S, H (KEYLOG build) | 160/160 correct, 0 double keys | 160/160, 0 double, 0 missed, about 2.3 keys/s | Partial (rate below 5/s) | `20261226-024638_T-2` |
| T-3 | FR-2 | S, H | PB3 toggle 10.0 ms ±1 % | – | Not verified | sim only |
| T-4 | FR-3, NFR-8, O2 | S, H | only valid card + right PIN grants; 0 false accepts in 50 | 7 grants; 11 wrong PINs and 7 unknown cards denied; 0 false accepts | Partial (18 of 50 attempts) | application runs |
| T-5 | FR-4 | S, H | 1500/600 µs ±10 µs; relock 5.0 s ±0.1 s after door closed | relock 5.000 s, 4 of 4. Pulse width not measured | Partial | `20261226-021149`, `-022643` |
| T-6 | FR-5 | S, H | keys ignored for 30 s ±0.5 s after 3rd wrong PIN | 30.000 s | Pass | `20261226-022643` |
| T-7 | FR-6 | S, H | key → '*' < 100 ms; no PIN digit visible | only `*` visible. Latency not measured | Partial | by eye |
| T-8 | FR-7 | S, H | 2 kHz / 1 kHz ±2 %; 100 ms / 1 s ±5 ms | tones and LEDs correct by ear and eye | Partial | by ear |
| T-9 | FR-8, O5 | H | 20/20 users after 20 power cycles; page B used when A corrupt | 2 users kept after a power cut and an IWDG reset | Partial (2 of 20 users) | `20261226-022643` |
| T-10 | FR-9 | S, H | enrolment < 30 s; deleted card denied | 14.4 s and 21.9 s; 2 users deleted | Pass | `20261223-034944` to `20261226-021149` |
| T-11 | FR-10 | S, H | 50/50 frames, all CRC-8 valid | 787/787 frames valid | Pass | `docs/evidence/bench-logs/` |
| T-12 | FR-11, NFR-2 | S, H | unlock in every state; PA0 → PA8 < 60 ms | opened from idle and from LOCKOUT. Latency not measured; calculated worst case 56 ms, except while a user is saved | Partial, latency met by analysis | `20261226-022643` |
| T-13 | FR-12 | S, H | alarm 15.0–15.5 s after opening | 15.000 s, 2 of 2 | Pass | `20261223-035957`, `20261226-021149` |
| T-14 | FR-13 | S, H | warning at 4.5 V ±0.1 V | `VLOW` at 3.60 V and 3.53 V during power-off | Partial (threshold not measured) | `20261223-035957`, `20261226-022643` |
| T-15 | NFR-1, O3 | S, H | '#' → PA8 < 100 ms; bolt open < 300 ms | not measured; calculated worst case 86 ms, bolt open after 236 ms | Met by analysis | [architecture.md §5](architecture.md#5-worst-case-latency-calculated) |
| T-16 | NFR-3, O4 | H | average < 100 mA; peak < 700 mA | – | Not verified | calculated 70.5 / 675 mA (proposal §6.3) |
| T-17 | NFR-4 | H | ≤ 200×150×60 mm; < 500 g | enclosure not built | Fail | – |
| T-18 | NFR-5 | – | < 1500 TL | 1711.95 TL (sum of two orders, no spare MCU board) | Fail | `docs/evidence/cost.md` |
| T-19 | NFR-6 | H | 100 cycles 0 failures; hang → reset 0.8–1.7 s, cause IWDG logged | restart in 1.06 s, `IWDG` logged; 7 access cycles | Partial (7 of 100 cycles) | `20261226-022643` |
| T-20 | NFR-7 | S, H | LOCKED pulse within 1 s after power-on | servo locked at power-on, by eye | Partial | by eye |
| T-21 | NFR-8 | S, H | no PIN digit in any frame or screen | 0 PIN-like fields in 787 frames; none on the OLED | Pass | `docs/evidence/bench-logs/` |
| T-22 | NFR-9 | S | flash < 48 KB, RAM < 16 KB (map + 0xA5 stack watermark) | 26,176 B flash, 7,824 B RAM (hw-debug) | Pass (stack use at run time not read) | build size check |
| **T-23** (added) | FR-10, proposal §5.2 (DMA register-level) | H (+U) | USART1 TX by DMA1 Ch4: PB3 (T23 probe) high for exactly the frame time (48 B → 4.17 ms ±2 %); main loop keeps running during the transfer (PB3 T3 tick and keypad unaffected); 16-frame burst sent complete and in order; 17th+ frames counted in `TXOVF,DROP:<n>`; registers read back as configured | 787 valid frames, no `TXOVF`. PB3 timing not measured | Partial | `docs/evidence/bench-logs/` |

## Host and simulation evidence (state of 10.12.2026, `develop` 656b358)
**host** = PC test with faked drivers, run by CI. **sim** = Wokwi. **pending-sim** = scenario written but not run to that point.
(*) taken before the TIM4 time fix 648b46f and not repeated. T-15 to T-18 have no host or simulation evidence.

| ID | Host evidence | Sim evidence |
|---|---|---|
| T-1 | `test_iso14443a`: 4/7/10-byte UID, BCC, CRC_A, collision | 4-byte card read in about 4 ms (*) |
| T-2 | `test_key_debounce`: model 160/160, no doubles | 37 presses → 37 keys (*) |
| T-3 | timer constants checked at compile time | PB3 level 9.980–10.020 ms, n = 1256 (*) |
| T-4 | `test_access_fsm`, `test_app_run`: only card + right PIN grants | `GRANT,U01,OK` once; deny cases pending-sim |
| T-5 | relock exactly 5000 ms after door closed | 600.0 / 1500.0 µs, first pulse 593.5 µs (*); relock after door closed pending-sim |
| T-6 | 30 s lockout, right PIN ignored | pending-sim |
| T-7 | masked field built from the digit count (`test_oled`) | OLED shows `* * * _`, no digit |
| T-8 | burst lengths 100 ms / 1 s (`test_buzzer`) | 2.004 kHz, 100.0 ms (*); 1 kHz deny tone not measured |
| T-9 | `test_user_store`: 20 users, corrupt page → other page, power cut at every half-word | not possible (no flash model) |
| T-10 | add/delete by keypad and UART, deleted card denied | keypad add seen; delete and UART pending-sim |
| T-11 | frames bit-identical to the Python logger | frames with CRC seen, 50 not counted |
| T-12 | exit from every FSM state | PA0 → new pulse 10.8 ms, demo image (*); from LOCKOUT pending-sim |
| T-13 | alarm exactly 15.000 s after opening | 15.0 s with the door already open at the grant |
| T-14 | warn < 4.5 V, clear > 4.6 V | ADC reads 4.5 V and 5.0 V steps (*); `VLOW` frame not simulated |
| T-19 | `HANG` command reply | not possible (no IWDG) |
| T-20 | – | first LOCKED pulse 20.6 ms after reset (*) |
| T-21 | PIN scan over the complete `test_app_run` log; RX, event and PIN buffers wiped | OLED screenshots show no digit |
| T-22 | build gate: 26176 B flash, 7824 B RAM incl. 2 KB stack reserve (hw-debug) | – |
| T-23 | `test_uart_queues`: order, overflow counter, wrap | not possible (no DMA) |

## Host unit tests (U) – run by CI on every push
| Test binary | Covers |
|---|---|
| test_uart_queues | T-23 queue logic: FIFO order, full queue drop counter, counter wrap; RX line assembly, TOO_LONG |
| test_app_run | T-4..T-6, T-10, T-12, T-13, T-21 flows on the real application code, drivers faked |
| (all others) | see `tests/host/` headers |
