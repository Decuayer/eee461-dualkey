# DualKey – firmware architecture notes and design decisions

Complements proposal §7. Updated as modules land; every decision has a reason.

## 1. Layers
| Layer | Folder | May touch registers? | Built on the PC? |
|---|---|---|---|
| Start-up, HAL clock + bus init | `Core/` | HAL (RCC, SPI1/I2C1/USART1 only) | no |
| Register-level peripherals | `bsp/` | yes (CMSIS) | pure helpers only (`ts_compose.h`) |
| Device drivers | `devices/` | through `bsp/` | pure logic (e.g. `buzzer.c`) |
| Application | `app/` | **never** | yes, `-Werror -Wpedantic -Wconversion`, ASan/UBSan |
| Interfaces app ↔ hardware | `ports/` | – | fakes in `tests/host/fakes`, models in `tests/host/ref` |

## 2. Start-up order (`Core/Src/main.c`)
1. Read and clear `RCC_CSR` reset flags (BOOT frame).
2. `HAL_Init` (SysTick 1 kHz prio 0, NVIC group 4), `SystemClock_Config` (HSE×9 = 72 MHz).
3. `clock_verify()`: HCLK and both timer kernel clocks read back = 72 MHz, else halt.
4. **`servo_init_locked()`** – first peripheral action (NFR-7). PA8 is connected only at a
   TIM1 update event, so the first pulse the servo sees is a full 600 µs pulse; before
   that PA8 is a floating input and the 4.7 k pull-up gives a constant level (no pulse).
   Worst case: clock start (~2 ms) + one PWM period (20 ms) ≪ 1 s.
5. `iwdg_init()` – from here any hang resets the MCU, also during the rest of init.
6. TIM4 time base, AFIO remap (before PB3/PB4), GPIO/test pin/LEDs, ADC calibration,
   TIM2 buzzer, event queue, EXTI0/1, TIM3 tick, USART1, banner + BOOT frame.

## 3. Interrupts (proposal §6.2.1 priorities)
| IRQ | prio | does | never |
|---|---|---|---|
| SysTick | 0 | HAL tick | – |
| EXTI0 exit | 1 | press filter (armed by the tick, D16), push `EV_EXIT` | block, touch the servo |
| TIM3 tick | 2 | PB3 probe, keypad scan (~22 µs), exit-button arm sample, buzzer sequencer, heartbeat | long work |
| EXTI1 door | 3 | push `EV_DOOR` on level change | – |
| USART1 | 4 | RX bytes into line buffer (Step D) | parse |
| DMA1 Ch4/Ch6 | 5/6 | TX complete (Step D/E) | – |
| TIM4 | 7 | count overflows | – |

The event queue is pushed by several ISRs of different priority, so it is MPSC: push/pop run
in a short critical section that **restores** PRIMASK (`port_irq_save/restore`).

## 4. Decisions
| # | Decision | Reason |
|---|---|---|
| D1 | `SIM_BUILD` is the only sim switch. Differences: IWDG compiled out; PA8 AF push-pull instead of open-drain; **PA6 (SPI1 MISO) AF push-pull instead of input pull-up**; UART TX by TXE IRQ instead of DMA, OLED blocking, RAM user store | Wokwi has no DMA/IWDG/PWR/DBGMCU, flash programming undocumented, no pull-up model on PA8. PA6: Wokwi feeds SPI1's receiver only when the pin is in AF mode – its VCD showed the MFRC522 driving `0x92` on MISO while DR read `0x00` with PA6 as input (pull-up or floating). On hardware PA6 stays an input (RM0008 table 25, master MISO = input floating/pull-up); AF push-pull there could drive against the reader's MISO, so it is SIM-only |
| D2 | TIM4 time = 16-bit counter + SW overflow count, read with IRQs off; `ts_compose()` resolves the wrap/UIF race; UIF clear + count are atomic in the ISR, and the read repeats if the count changed (needed in Wokwi, where an ISR can run inside a PRIMASK section) | time stamps must never go backwards (NFR-1/2 measurements); host-tested over every ordering |
| D3 | `t_ms` = TIM4 µs / 1000 (64-bit) | 32-bit µs wraps after 71 min; ms wraps after 49.7 days |
| D4 | Buzzer requests start at the next TIM3 tick; all sequencer state lives in the ISR | burst length is then exactly N × 10 ms (FR-7 ±5 ms); no shared state → no lock |
| D5 | ~~Exit button: first edge accepted at once, 30 ms lock-out after it~~ – superseded by D16 | – |
| D6 | Door: post only level changes, level read in the ISR | final event always equals the final contact state |
| D7 | ADC: 8 conversions averaged once per second (168 µs burst) | proposal "1 Hz, 8-sample average"; burst gives a fresh value every second |
| D8 | Linked with `-nostartfiles`, no `nosys.specs`, empty `_init/_fini` | newlib crt0 pulled in exit() + file-I/O stubs; now printf/file I/O cannot link |
| D9 | HAL sources for forbidden modules (TIM, ADC, IWDG, CRC, FLASH, EXTI, PWR) not vendored; `tools/check_rules.sh` greps for calls | proposal §5.2 register-level rule enforced by the build and CI |
| D10 | One PB3 probe, use selected at build time (`-DDUALKEY_TESTPIN=T3\|T7\|T15\|NONE`) | T-3, T-7 and T-15 need the same pin; unused probes cost nothing |
| D11 | IWDG started before the rest of init | an init hang (e.g. I2C, RFID) also recovers |
| D14 | Font: own 5×7 glyph art in `tools/font/font5x7.txt`, converted by `gen_font5x7.py`; `check_rules.sh` fails if the C table is stale | font must be own work (proposal 5.2); readable art is reviewable, the table is not |
| D15 | RFID: ISO 14443A sequence in pure C (`app/iso14443a`) over `port_pcd.h`, CRC_A and BCC in software, host-tested with a simulated card; MFRC522 only moves frames; HLTA after each read + 2 s sliding same-UID filter; collisions reported, not resolved | the protocol is the part that can be wrong in subtle ways; testing it on the PC covers 4/7/10-byte UIDs and every error path without hardware |
| D13 | Keypad: all 4 rows scanned every 10 ms tick (one row low at a time, 5 µs settle); press accepted after 2 equal scans, release after 2 empty scans; no roll-over; multi-key ignored | proposal 7.4 "one row driven low per scan" read as "per row step": scanning one row per tick would make a full scan 40 ms and contradict the 20 ms debounce of FR-2 |
| D16 | Exit button: **release-armed press filter** (`app/lockout.h` `press_arm_*`). The TIM3 tick samples PA0; after 3 high samples (30 ms released) the button is *armed*. The first falling edge while armed is accepted at once in EXTI0 and disarms. Bounce at the press and all release bounce fall into the disarmed time | the D5 lock-out counted 30 ms from the press, so release bounce (which comes 100+ ms later, when the finger lets go) passed as a second press. Seen in Wokwi (bounce on): 2 `EXIT` frames per press. Latency unchanged (accepted on the first edge, NFR-2); the 30 ms is still there, measured as "released for 30 ms". Host test replays the Wokwi PA0 capture; sim B9: 11 presses → 11 `EXIT` |
| D17 | MFRC522 FIFO read as one burst (`addr, addr, …, 0x00`, datasheet 8.1.2.1) | one NSS frame per response instead of one per byte; the Wokwi model also pops two FIFO bytes per 2-byte frame (UID came back as bytes 0, 2, 4) |
| D18 | I2C1 write timeout 25 ms (was 10 ms) | 128 data bytes take 2.9 ms at 400 kHz; Wokwi clocks I2C at ~96 kHz whatever CCR says (11.6 ms per page). A missing display NACKs the address at once, so the timeout only bounds a stuck bus |
| D12 | OLED: blocking HAL I2C transfer on hardware **and** sim, only pages whose bytes changed (frame buffer diff), flushed from the main loop after the events are handled | a key press changes 1 page (3 ms), worst case full frame 24 ms = proposal 7.3 budget; keeps the I2C1 BUSY errata (ES096 2.13.7) away from a DMA state machine. DMA (proposal "on hardware by DMA") is first on the drop list (§12) and would only shorten a loop pass that already meets NFR-1 |
| D19 | `runner.h` splits behaviour from main.c: `app_run.c` (application) or `demo_bsp.c` (B/C demo), chosen by CMake | the demo build cannot contain access logic and the application runs unchanged in a host test |
| D20 | First master: only while the user table is empty, the first card + PIN twice becomes U00 | no default PIN in the code; the board must be set up before it is installed |
| D21 | FSM rules where the proposal is silent: PIN timeout counts from the last key; `#` with < 4 digits is a wrong PIN; one global fail counter, unknown cards do not count; door never opened → relock 5 s after unlock; alarm + door closed → relock at once; exit button ends LOCKOUT and clears the counter | one documented answer per case, all host-tested |
| D22 | OLED: 3 failed flushes → bus recovery + re-init, retry every 5 s; blank after 30 s idle. RFID: 3 tries on a read error | proposal §7.5 error handling |
| D23 | `DUALKEY_KEYLOG` sends key values for T-2; own preset, banner, OLED title; CMake error with demo/release | T-2 needs key values, NFR-8 forbids them in every other image |

## 5. Worst-case latency (calculated)
Calculated from the code and settings of the final firmware. **Not measured on hardware.**

| Part of one main-loop pass | Worst case | Basis |
|---|---|---|
| Card reader | 24.5 ms | 3 tries (`RFID_TRIES`) × 6.4 ms for a 7-byte UID, scaled from the measured 3.85 ms for 4 bytes, + 5.3 ms HLTA, which always ends by the 5 ms reader timeout |
| OLED | 9.2 ms | 3 changed pages (state, PIN field, supply) × 3.05 ms at 400 kHz |
| Rest | 1.3 ms | FSM, drawing, ADC (8 × 21 µs), interrupts |
| **Loop pass** | **35 ms** | proposal §7.3: 30 ms |

| Path | Sum | Total | Limit |
|---|---|---|---|
| `#` → unlock pulse (NFR-1) | debounce 30 + loop 35 + FSM 1 + PWM period 20 | **86 ms** | 100 ms |
| Exit button → unlock pulse (NFR-2) | loop 35 + FSM 1 + PWM period 20 | **56 ms** | 60 ms |
| `#` → bolt fully open (O3) | 86 + 150 (typical SG90 travel for 90°, no load) | **236 ms** | 300 ms |

- Debounce: two equal 10 ms samples need at most 20 ms; 10 ms more is allowed for one sample lost to contact bounce.
- **Exception:** `save()` blocks the loop while a user is added or deleted: page erase ≤ 40 ms + 168 half-words × 70 µs ≈ 52 ms.
  An exit press at that moment can take about 108 ms, which is over the NFR-2 limit.
- Not covered: faults, such as an OLED that is plugged in again (full re-initialisation) or a reader that stops answering.

## 6. Known limitations / to verify
- Wokwi (checked 09.12 with wokwi-cli 0.29.1): HSE/PLL works (`clock_verify()` passes);
  reset cause reads `UNK`; I2C runs at ~96 kHz; SPI1 MISO needs AF mode (D1); the MFRC522
  model needs FIFO burst reads (D17) and answers a 7-byte NFC tag at CL1 without the cascade
  tag (reads as a 4-byte UID – model bug, firmware follows ISO 14443-3).
- Wokwi controls: pushbutton `pressed`, potentiometer `position` (0..1), MFRC522 `card` /
  `tagPresent` (documented); slide switch `value` (undocumented, found by probing); the
  membrane keypad has **no** automation control → scenarios use `sim/diagram-keys.json`, the
  same 4×4 matrix built from 16 pushbuttons (`sim/tools/make_keys_diagram.py`).
- Buzzer: bare passive buzzer instead of the module (out of stock). 5 V – buzzer – BC337 collector, emitter to
  GND, base from PA2 through 1 k. PA2 idles low = transistor off, so the firmware is unchanged. A 1N4148
  flyback diode across the buzzer clamps the switch-off voltage.
- If `clock_verify()` fails, `Error_Handler` runs before the servo is initialised → bolt not
  driven (servo holds position, unpowered SG90 can be moved by hand). Only possible with a
  broken crystal; the BOOT frame would be missing as a symptom.
