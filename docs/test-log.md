# DualKey – test log

Proposal §9 tests T-1..T-22, plus added tests (T-23..). Env: S = Wokwi, H = hardware,
U = host unit test (PC). **Actual / Pass are filled from the user's measurements only**;
Claude never marks a hardware or simulation test as passed. Evidence lives in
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
| T-18 | NFR-5 | – | < 1500 TL | | | |
| T-19 | NFR-6 | H | 100 cycles 0 failures; hang → reset 0.8–1.7 s, cause IWDG logged | | | |
| T-20 | NFR-7 | S, H | LOCKED pulse within 1 s after power-on | | | |
| T-21 | NFR-8 | S, H | no PIN digit in any frame or screen | | | |
| T-22 | NFR-9 | S | flash < 48 KB, RAM < 16 KB (map + 0xA5 stack watermark) | | | |
| **T-23** (added) | FR-10, proposal §5.2 (DMA register-level) | H (+U) | USART1 TX by DMA1 Ch4: PB3 (T23 probe) high for exactly the frame time (48 B → 4.17 ms ±2 %); main loop keeps running during the transfer (PB3 T3 tick and keypad unaffected); 16-frame burst sent complete and in order; 17th+ frames counted in `TXOVF,DROP:<n>`; registers read back as configured | | | |

## Host unit tests (U) – run by CI on every push
| Test binary | Covers |
|---|---|
| test_uart_queues | T-23 queue logic: FIFO order, full queue drop counter, counter wrap; RX line assembly, TOO_LONG |
| (all others) | see `tests/host/` headers |
