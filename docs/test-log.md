# DualKey – test log

Proposal §9 tests T-1..T-22, plus added tests (T-23..). Env: S = Wokwi, H = hardware,
U = host unit test (PC). **Actual / Pass are filled from the user's measurements only**;
Claude never marks a hardware or simulation test as passed. What already exists is in
"Evidence so far" below; it does not fill the Pass column. Evidence lives in
`docs/evidence/T-xx/`. Procedures: `docs/test-procedures/T-xx.md`.

| ID | Requirement | Env | Expected (pass criterion) | Actual | Pass | Evidence |
|---|---|---|---|---|---|---|
| T-1 | FR-1, O1 | S, H | 20/20 reads at 3 cm; REQA → UID < 200 ms | | | |
| T-2 | FR-2 | S, H (KEYLOG build) | 160/160 correct, 0 double keys | | | |
| T-3 | FR-2 | S, H | PB3 toggle 10.0 ms ±1 % | | | |
| T-4 | FR-3, NFR-8, O2 | S, H | only valid card + right PIN grants; 0 false accepts in 50 | | | |
| T-5 | FR-4 | S, H | 1500/600 µs ±10 µs; relock 5.0 s ±0.1 s after door closed | | | |
| T-6 | FR-5 | S, H | keys ignored for 30 s ±0.5 s after 3rd wrong PIN | | | |
| T-7 | FR-6 | S, H | key → '*' < 100 ms; no PIN digit visible | | | |
| T-8 | FR-7 | S, H | 2 kHz / 1 kHz ±2 %; 100 ms / 1 s ±5 ms | | | |
| T-9 | FR-8, O5 | H | 20/20 users after 20 power cycles; page B used when A corrupt | | | |
| T-10 | FR-9 | S, H | enrolment < 30 s; deleted card denied | | | |
| T-11 | FR-10 | S, H | 50/50 frames, all CRC-8 valid | | | |
| T-12 | FR-11, NFR-2 | S, H | unlock in every state; PA0 → PA8 < 60 ms | | | |
| T-13 | FR-12 | S, H | alarm 15.0–15.5 s after opening | | | |
| T-14 | FR-13 | S, H | warning at 4.5 V ±0.1 V | | | |
| T-15 | NFR-1, O3 | S, H | '#' → PA8 < 100 ms; bolt open < 300 ms | | | |
| T-16 | NFR-3, O4 | H | average < 100 mA; peak < 700 mA | | | |
| T-17 | NFR-4 | H | ≤ 200×150×60 mm; < 500 g | | | |
| T-18 | NFR-5 | – | < 1500 TL | 1711.95 TL (sum of two orders, no spare MCU board) | Fail | `docs/evidence/cost.md` |
| T-19 | NFR-6 | H | 100 cycles 0 failures; hang → reset 0.8–1.7 s, cause IWDG logged | | | |
| T-20 | NFR-7 | S, H | LOCKED pulse within 1 s after power-on | | | |
| T-21 | NFR-8 | S, H | no PIN digit in any frame or screen | | | |
| T-22 | NFR-9 | S | flash < 48 KB, RAM < 16 KB (map + 0xA5 stack watermark) | | | |
| **T-23** (added) | FR-10, proposal §5.2 (DMA register-level) | H (+U) | USART1 TX by DMA1 Ch4: PB3 (T23 probe) high for exactly the frame time (48 B → 4.17 ms ±2 %); main loop keeps running during the transfer (PB3 T3 tick and keypad unaffected); 16-frame burst sent complete and in order; 17th+ frames counted in `TXOVF,DROP:<n>`; registers read back as configured | | | |

## Evidence so far (10.12.2026, firmware = `develop` 656b358)
**host** = PC test with faked drivers (CI). **sim** = Wokwi. **pending-sim** = scenario written,
not run to that point. **pending-hw** = bench measurement missing; that is every test except T-18 and
the size part of T-22.
Analyzer steps and the serial fallback: `docs/test-procedures/T-03-05-12-15-analyzer.md`.
(*) sim value measured **before** the TIM4 time fix 648b46f; rerun with `scripts/run_all_sim.sh`.

| ID | Host evidence | Sim evidence | Still missing |
|---|---|---|---|
| T-1 | `test_iso14443a`: 4/7/10-byte UID, BCC, CRC_A, collision | 4-byte card read in about 4 ms (*) | pending-hw: 20/20 at 0–3 cm |
| T-2 | `test_key_debounce`: model 160/160, no doubles | 37 presses → 37 keys (*) | pending-hw: KEYLOG run (D16) |
| T-3 | timer constants checked at compile time | PB3 level 9.980–10.020 ms, n = 1256 (*) | pending-hw (USB analyzer) |
| T-4 | `test_access_fsm`, `test_app_run`: only card + right PIN grants | `GRANT,U01,OK` once; deny cases pending-sim | pending-hw: 4 × 10 + 10 attempts |
| T-5 | relock exactly 5000 ms after door closed | 600.0 / 1500.0 µs, first pulse 593.5 µs (*); relock after door closed pending-sim | pending-hw (USB analyzer) |
| T-6 | 30 s lockout, right PIN ignored | pending-sim | pending-hw |
| T-7 | masked field built from the digit count (`test_oled`) | OLED shows `* * * _`, no digit | pending-hw: latency (I2C speed is wrong in Wokwi) |
| T-8 | burst lengths 100 ms / 1 s (`test_buzzer`) | 2.004 kHz, 100.0 ms (*); 1 kHz deny tone not measured | pending-hw |
| T-9 | `test_user_store`: 20 users, corrupt page → other page, power cut at every half-word | not possible (no flash model) | pending-hw |
| T-10 | add/delete by keypad and UART, deleted card denied | keypad add seen; delete and UART pending-sim | pending-hw: time < 30 s |
| T-11 | frames bit-identical to the Python logger | frames with CRC seen, 50 not counted | pending-hw |
| T-12 | exit from every FSM state | PA0 → new pulse 10.8 ms, demo image (*); from LOCKOUT pending-sim | pending-hw (USB analyzer) |
| T-13 | alarm exactly 15.000 s after opening | 15.0 s with the door already open at the grant | pending-hw |
| T-14 | warn < 4.5 V, clear > 4.6 V | ADC reads 4.5 V and 5.0 V steps (*); `VLOW` frame not simulated | pending-hw |
| T-15 | – | – | pending-hw (USB analyzer, PB3 probe `T15`) |
| T-16 | – | – | pending-hw |
| T-17 | – | – | pending-hw |
| T-18 | – | – | invoices (planned 1294.79 TL) |
| T-19 | `HANG` command reply | not possible (no IWDG) | pending-hw |
| T-20 | – | first LOCKED pulse 20.6 ms after reset (*) | pending-hw: power cut while unlocked |
| T-21 | PIN scan over the complete `test_app_run` log; RX, event and PIN buffers wiped | OLED screenshots show no digit | pending-hw: the 50 frames of T-11 |
| T-22 | build gate: 26176 B flash, 7824 B RAM incl. 2 KB stack reserve (hw-debug) | – | pending-hw: `g_stack_used` (D15) |
| T-23 | `test_uart_queues`: order, overflow counter, wrap | not possible (no DMA) | pending-hw |

## Host unit tests (U) – run by CI on every push
| Test binary | Covers |
|---|---|
| test_uart_queues | T-23 queue logic: FIFO order, full queue drop counter, counter wrap; RX line assembly, TOO_LONG |
| test_app_run | T-4..T-6, T-10, T-12, T-13, T-21 flows on the real application code, drivers faked |
| (all others) | see `tests/host/` headers |
