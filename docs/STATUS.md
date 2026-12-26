# DualKey – project status

Last update: **26.12.2026** (prototype built, Steps B–D run on the bench, report and slides written).
Presentation and demo **30.12.2026**; report, slides, demo video and code due **03.01.2027** (IEULearn).
Spec: `docs/proposal/EEE461_Proposal_Cucu.pdf`. Current state: section 3g. Sections 1–3f are the history up to 10.12.

## 1. Audit at session start (09.12, `main` @ cf3c848)
| Area | State found |
|---|---|
| Repo | `main` only, 3 commits; no `develop` / `feature/*` |
| README | planned layout + milestones (v0.1 06.12 already missed) |
| PC logger `tools/logger/` | done, merged: CRC-8/SMBUS, CSV, per-test folders, fake board, 8 pytest pass |
| Firmware, build system, linker | **none** |
| Wokwi `sim/` | **none** |
| Host unit tests, CI | **none** |
| Proposal PDF in repo | no → copied to `docs/proposal/` (identical to the submitted PDF) |

Toolchain on the dev Mac at start: only Apple clang, make 3.81, python 3.14, gh.
Installed this session (with the user's OK): cmake, ninja, cppcheck (Homebrew),
pytest + pyserial (pip --user), Arm GNU toolchain **xPack 15.2.1-1.1** in
`~/.local/xpack/xpack-arm-none-eabi-gcc-15.2.1-1.1/bin` (SHA-256 verified, extracted by the
user; add it to PATH). The Homebrew `gcc-arm-embedded` cask was abandoned (slow, .pkg needs sudo).
CI uses Arm GNU 14.2.Rel1 via `carlosperate/arm-none-eabi-gcc-action`. Later added (user's go): **wokwi-cli 0.29.1** in `~/.local/bin` (user's `WOKWI_CLI_TOKEN`). Not installed: st-flash / STM32CubeProgrammer.

## 2. Requirement coverage (what exists in code today)
| Req | Module(s) | State |
|---|---|---|
| FR-1 card UID | app/iso14443a, devices/mfrc522 | **done in code**: 4/7/10-byte UID, BCC + CRC_A, HLTA, 2 s filter; host-tested; range/time on bench |
| FR-2 keypad 10 ms scan, debounce | bsp tick_tim3, devices/keypad, app/key_debounce | **done in code**: scan in tick, 2-sample debounce host-tested (T-2 model 160/160) |
| FR-3 card + PIN | app/access_fsm, app/auth | **done in code**, host-tested; T-4 on bench |
| FR-4 servo + relock | bsp pwm_tim1, devices/servo, access_fsm | **done in code**: relock 5 s after door closed, never with an open door; T-5 on bench |
| FR-5 lockout | app/access_fsm | **done in code**, host-tested (30 s, counter reset); T-6 on bench |
| FR-6 OLED, masked PIN | devices/ssd1306, oled_fb, font5x7, app/ui_text | **done in code**: one screen line per state, masked field from the digit count only |
| FR-7 beeps, LEDs | bsp pwm_tim2, devices/buzzer, leds | **done**, burst lengths host-tested |
| FR-8 flash users, CRC-32 | bsp flash_hw, crc_hw, app/user_store | **done in code**: pages A/B, power-cut cases host-tested on a flash model; real flash (T-9) hw-only |
| FR-9 enrolment | app/uart_cmd, access_fsm | **done in code**: keypad (A add / B delete) and UART; T-10 on bench |
| FR-10 UART log, CRC-8 | app/protocol, tx_queue, bsp usart1_io | **done in code**: DMA1 Ch4 TX queue, TXOVF; T-11, T-23 on bench |
| FR-11 exit button | bsp exti, app/lockout, access_fsm | **done in code**: every state incl. LOCKOUT and ADMIN (host-tested) |
| FR-12 door alarm | access_fsm, buzzer, bsp exti | **done in code**, host-tested; 15.0 s seen in sim |
| FR-13 5 V monitor | bsp adc1, app/supply_mon | **done in code**: VLOW < 4.5 V, VOK > 4.6 V, host-tested |
| NFR-1/2 latency | whole chain, PB3 test pin | probes T-7/T-15 in place; measure on bench |
| NFR-6 watchdog | bsp iwdg, reset_cause, `$CMD,HANG` | **done in code**; T-19 on bench |
| NFR-7 locked after reset | servo first after clock | **done**: first peripheral action, full first pulse |
| NFR-8 no PIN leak | protocol guard, buffer wiping, auth | **done in code**: line, event and PIN buffers wiped; whole-log PIN scan in test_app_run |
| NFR-9 48 KB / 16 KB | CMake size check, bsp stack_mark | **enforced at every build**; 0xA5 stack watermark in `g_stack_used` (T-22) |

## 3. Done this session (Step A, branch `feature/skeleton` → `develop`)
- Layout, CMake + toolchain file + presets (hw-debug, hw-release, sim), `-Werror` for own code.
- Vendored ST code (only what is used), pinned: cmsis_device_f1 **v4.3.5**,
  stm32f1xx_hal_driver **v1.1.9**, cmsis_core **v5.9.0_20250520**.
  HAL conf enables RCC/CORTEX/GPIO/SPI/I2C/UART (+DMA/FLASH/PWR headers only).
- Linker script: FLASH = 62K, pages 62/63 exported as `_user_page_a/_b`, 2 KB stack reserve.
- `main.c`: 72 MHz clock via HAL, **runtime clock check** (`bsp/clock.c`, RM0008 §7.2 ×2 rule)
  + compile-time checks of every timer rate (`app/config.h`), PC13 heartbeat (register-level),
  USART1 banner + `$EVT,<t>,BOOT,-,<cause>` with reset cause from RCC_CSR.
- `app/protocol` (CRC-8, build/parse, NFR-8 guard), `app/event_queue` (32 entries,
  PRIMASK-restoring critical sections, drop counter), `app/protocol_codes.h`, `docs/protocol.md`.
- Host tests (ASan + UBSan): protocol 76 checks, event queue 20145 checks, all pass;
  vectors generated from the merged Python logger (bit-compatibility proven).
- `tools/check_rules.sh`: forbidden HAL calls, Origin headers, no malloc/printf.
- CI `.github/workflows/ci.yml`: arm build ×3 presets, host tests, rules, cppcheck, logger pytest.
- Logger: `fake_dualkey.py` + README assumption A3 updated to the real event code set.
- Wokwi: `sim/diagram.json` (Blue Pill + serial monitor on A9/A10), `wokwi.toml`, Step A scenario.

Build results (GCC 15.2.1, zero warnings, all three presets):
| preset | flash (.text+.data) | RAM (.data+.bss+2 KB stack) |
|---|---|---|
| hw-debug (-Og) | 5308 B | 2136 B |
| hw-release (-Os) | 4708 B | 2136 B |
| sim (-Og) | 5312 B | 2136 B |
Verified: vector table at 0x08000000, image ends at 0x080014B0 (pages 62/63 untouched),
only RCC/CORTEX/GPIO-init/UART HAL symbols in the image, `-Werror` and the size gate
both fail the build when violated (mutation-tested). Linked with `-nostartfiles` and
without `nosys.specs`: newlib's crt0 pulled in exit() and file-I/O stubs; entry is
Reset_Handler, `_init/_fini` are empty (`Core/Src/crt_min.c`), so any printf/file I/O
now fails to link.

## 3b. Done this session (Step B, branch `feature/bsp`, not merged yet)
After the user's go: pushed `develop` + `feature/skeleton`, tag **v0.1** on develop (Step A
skeleton; proposal's v0.1 "bring-up" scope is completed by Step B below).
- `feature/logger-pin-mask` (1 commit, not merged): `$CMD,ADD` PIN masked as `****` in
  raw.log / frames.csv / console, both directions; 2 new pytests (fail without the fix).
- `feature/bsp`, one commit per module, all register-level with RM0008 references:
  AFIO + GPIO helper + LEDs + PB3 probe, TIM4 time base (race-free, host-tested), TIM3 tick,
  TIM1 servo (LOCKED first), TIM2 buzzer + pattern sequencer (host-tested), EXTI0/1,
  ADC1 (+ mV conversion, host-tested), CRC unit (+ host reference, 2 independent vectors),
  IWDG. Bring-up behaviour in main (exit → unlock, relock 5 s, door logged) until the FSM.
- Presets `hw-demo` / `sim-demo` (`DUALKEY_DEMO_BSP`), Wokwi diagram with servo, buzzer,
  exit button, door switch, potentiometer, LEDs, logic analyzer; scenario `step-b-bsp.yaml`.
- `docs/architecture.md` (decisions D1–D12), `docs/bringup/step-b-checklist.md` (B1–B16).
- Sizes: hw-debug 8848 B flash, hw-release 8032 B, sim 8760 B; RAM 2464 B (incl. 2 KB stack).
- Host tests: 7 binaries, all pass under ASan/UBSan; cppcheck clean; rules check OK.
- CI on `develop` was red after the Step A merge (GCC 13 `-Wconversion` in protocol.c CRC-8).
  Fixed by computing in `uint32_t` (f304b91, both branches); CI green on both branches.
- **Merged** `feature/bsp` and `feature/logger-pin-mask` into `develop` (user's go,
  CI green first), pushed; `develop` CI green (c2704af).

## 3c. Done this session (Step C, merged into `develop` c8a799b with the user's go)
Stacked branches (each starts from the previous): `feature/keypad` → `feature/oled` → `feature/rfid`.
- keypad: register-level 4×4 scan in the TIM3 tick (~22 µs), `app/key_debounce` (2 equal
  scans accept, 2 empty release, no roll-over), host test incl. T-2 model; mutation-checked.
- oled: Core/i2c1 (HAL 400 kHz + register-level bus recovery), SSD1306 page flush of changed
  pages only (D12 blocking), own 5×7 font generated from glyph art (stale check in
  check_rules), masked PIN field from the digit count only; host-tested.
- rfid: Core/spi1 (HAL, SW NSS), MFRC522 register driver behind `port_pcd.h`,
  `app/iso14443a` (REQA/anticoll/SELECT/cascade/HLTA, CRC_A, BCC) host-tested against a
  simulated card (4/7/10-byte, BCC/CRC/collision/no-card errors), 2 s sliding UID filter.
- Bring-up main: keys beep + masked field, card → beep + `CARD UID:xxxx` on OLED,
  demo build prints `read_us` for T-1. Wokwi diagram: keypad, SSD1306, MFRC522 added.
- `docs/bringup/step-c-checklist.md` (C1–C15). Decisions D13–D15 in architecture.md.
- Sizes: hw-debug 16772 B flash, hw-release 14544 B; RAM 3712 B. Host tests 10/10.

## 3d. Wokwi simulation of the Step B/C checklists (branch `feature/sim-bringup`)
Everything in this section is a **sim** result (Wokwi models, simulated time), **not** a
bench result; the bench checklists stay open for the user. Run: `scripts/run_all_sim.sh`.

> **Not rerun after the TIM4 time fix (648b46f).** Every B/C value below was measured before
> that fix, the last time on 10.12 just before it. The fix changes how all time stamps are read, so
> these rows count as *sim, rerun pending* until `scripts/run_all_sim.sh` has passed once.

Fixes found by the sim:
- Diagram: `board-ssd1306` pin names, 4.7 k I2C pull-ups, pot value, analyzer on SCK/MOSI/SCL;
  layout tidied (positions/wires only).
- Exit button: release bounce gave a second `EXIT` per press → release-armed filter (D16,
  deviation 6), host test replays the Wokwi PA0 capture.
- SPI1 MISO in SIM_BUILD as AF (D1), MFRC522 FIFO burst read (D17), I2C timeout 25 ms (D18).
- Keypad has no Wokwi automation control → `sim/diagram-keys.json` (same matrix from 16
  pushbuttons, generated by `sim/tools/make_keys_diagram.py`).
- Root `wokwi.toml` runs the application build (`sim` preset); `sim/wokwi.toml` the sim-demo build.

| Test | Sim result | How / value |
|---|---|---|
| B1 boot text + frame | **sim pass** (partial) | `DualKey fw 0.1.0 (sim)`, `$EVT,2,BOOT,-,UNK*44`; reset cause is `UNK` in Wokwi (POR/PIN part hw-only) |
| B2 CRC unit | **sim pass** | `CRC unit OK` |
| B3 clock / UART | **sim pass** | `clock_verify()` passes, clean 115200 text |
| B4 heartbeat | **sim pass** | PC13 0 → 1 → 0 at 500 ms steps (`expect-pin`) |
| B5 T-3 tick | **sim pass** | PB3 level 9.980–10.020 ms, n = 1256 |
| B6 servo locked at boot | **sim pass** | first pulse at 20.6 ms, 593.5 µs (first, within ±10), then 600.0 µs, period 19.993–20.000 ms; 5 V level hw-only |
| B7 exit → unlock | **sim pass** | PA0 edge → first 1500 µs pulse 10.8 ms (< 60 ms), widths 1500.0 µs, green on / red off, grant beep |
| B8 relock | **sim pass** | first 600 µs pulse 5.011 s after the press, red on / green off |
| B9 exit bounce | **sim pass** | 11 presses with Wokwi bounce (≈1100–1300 PA0 edges) → 11 `EXIT` |
| B10 door reed | **sim pass** | `DOOR,-,CLOSED` / `OPEN` / `CLOSED` follow the switch |
| B11 buzzer frequency | **sim pass** | 2.000–2.005 kHz, bursts 100.0 ms, gap 50.0 ms |
| B12 buzzer idle current | hw-only | current is not simulated |
| B13 ADC | **sim pass** | `5V 5.01V` (pot 776), 4.5 V and 5.0 V steps via pot `position` |
| B14 IWDG not tripping | hw-only | IWDG not simulated (stub in SIM_BUILD) |
| B15 debugger halt | hw-only | DBGMCU / IWDG not simulated |
| B16 reset cause | hw-only | Wokwi reports no RCC_CSR flags (`UNK`) |
| C1 boot lines | **sim pass** | `RC522 version 0x92`, no `OLED not found` |
| C2 OLED boot screen | **sim pass** | screenshot: `DUALKEY` / `READY` / `_ _ _ _` / `5V 5.01V` |
| C3 key beep | **sim pass** | 37 presses → 37 beeps, 100.0 ms, 2.004 kHz, none on release |
| C4 masked PIN field | **sim pass** | screenshots `* * * *`, 5th digit `* _ _ _`, `*` → `_ _ _ _`; no digit shown |
| C5 all 16 keys | **sim pass** | 16 `KEY` lines; `A` did not change the field |
| C6 no double keys | **sim pass** | 20 presses at 5/s → 20 `KEY` (pushbutton bounce on) |
| C7 hold 3 s | **sim pass** | one `KEY` |
| C8 scan ISR time | **sim pass** (period only) | PB3 10.0 ms ±0.02 with scanning; ISR duration in sim is not real CPU time |
| C9 T-7 latency | hw-only | Wokwi I2C runs at ~96 kHz instead of 400 kHz: timing not representative |
| C10 card 4-byte | **sim pass** | `CARD UID:9A3F len=4 read_us=≈4000`, OLED `CARD UID:9A3F` |
| C11 card 7-byte | sim n/a (model bug) | Wokwi NFC tag answers CL1 without cascade tag → read as `0411 len=4`; 7-byte path host-tested |
| C12 same card held | **sim pass** | held 10 s → 1 read; away 2.5 s and back → read again |
| C13 range | hw-only | RF not simulated |
| C14 without reader / OLED | **sim pass** (partial) | `RC522 not found` / `OLED not found`, boot continues, one banner; IWDG part hw-only |
| C15 loop health 5 min | hw-only | needs IWDG + real time; longest sim run 30 s without a second BOOT |

## 3e. Step D (10.12, merged into `develop` 656b358 with the user's go, CI 8/8 green)
Branches `feature/uart-dma` → `auth` → `user-store` → `uart-cmd` → `access-fsm` →
`supply-mon` → `app-integration` → `keylog`; only `feature/keylog` (all of them) was pushed.
- Application in `Core/Src/app_run.c`, bring-up demo in `Core/Src/demo_bsp.c`, both behind
  `Core/Inc/runner.h`; main.c keeps drivers and the super-loop.
- User decisions: **first master** = first card tapped while the table is empty, PIN twice →
  `U00`. **Admin keys**: `A` + card + PIN twice = add, `B` + index + `#` = delete, `*` or 30 s = leave;
  U00 cannot be deleted.
- **Time base bug fixed**: a higher-priority ISR could read the time inside the TIM4 ISR
  between UIF clear and count and be 65.5 ms early. Found by review, never observed on hardware,
  and latent there: only the ISR event stamps `ev.t_ms` could be wrong and no code reads them yet.
  In Wokwi the same jump also hit the main loop and caused a false PIN `TIMEOUT`, because an
  ISR can run inside a PRIMASK section there (279 of 1.23 M sections measured; a simulator
  defect). After the fix: 0 jumps in 1.43 M main-loop reads over 20 simulated seconds.
- T-2 build: preset `hw-keylog`; CMake refuses it together with demo or release.
- Host tests: 16 binaries, all pass (ASan/UBSan), `test_app_run` runs the real application end to end.

Sizes (GCC 15.2.1, zero warnings): hw-debug 26176 B, hw-release 22432 B flash; RAM 7824 B incl. 2 KB stack.

**Wokwi runs of Step D are incomplete:** the free plan's monthly CI quota ran out on 10.12
after one partial run of `step-d-access` (with the time fix in place).

Classes: **sim** = seen in Wokwi; **pending-sim** = scenario written but not run to that point,
host test passes; **host-only** = passes on the PC with faked drivers, no Wokwi scenario;
**hw-only** = neither Wokwi nor the PC can show it. No class replaces the bench check.

| Step D test | Class | Evidence today |
|---|---|---|
| D1 boot with empty table | **sim** | `STORE,-,EMPTY`, PB4 on / PB5 off; reset cause `POR` is hw-only |
| D2 first master, PIN masked | **sim** | `ENROL,U00,OK`; OLED `ENTER PIN * * * _` (taken at a later PIN entry) |
| D3 users kept after a power cycle | **host-only** | `test_app_run` reboot + `test_user_store` (power cut at every half-word, flash model) |
| D4 keypad enrolment | **sim** | `ADMIN,U00,ENTER`, `ENROL,U01,OK`, `ADMIN,U00,EXIT` |
| D5 grant, then relock after 5 s | **sim** grant / **pending-sim** relock | `GRANT,U01,OK`, OLED `OPEN`; host: relock exactly 5000 ms |
| D6 wrong PIN | **pending-sim** | host pass |
| D7 lockout 30 s | **pending-sim** | host pass; an earlier sim run stopped at the time base bug |
| D8 exit during lockout | **pending-sim** | host pass, every FSM state |
| D9 door alarm after 15 s | **sim** (partial) | door already open at the grant: `GRANT` 10.050 s → `ALARM` 25.050 s; opening edge pending-sim |
| D10 door closed clears the alarm | **pending-sim** | host pass |
| D11 UART `LIST`/`ADD`/`DEL`/NAK | **pending-sim** | host pass |
| D12 `HANG` → IWDG reset | **hw-only** | only the `ACK,HANG` reply is host-tested; Wokwi has no IWDG |
| D13 OLED unplugged and back | **hw-only** | no test of the recovery code so far |
| D14 OLED blank after 30 s idle | **host-only** | on/off decision tested; the display command itself is not |
| D15 stack watermark | **hw-only** | – |
| D16 KEYLOG 160 keys (T-2) | **hw-only** | debounce model 160/160 on the host |
| unknown card, cancel, delete by keypad | **pending-sim** | host pass |
| VLOW / VOK, TXOVF | **host-only** | `TXOVF,-,DROP:6` also appeared once in the sim (door bounce) |

Known limit: door edges are logged without debounce. Wokwi's switch bounce (about 30 edges in
25 ms) overflowed the 16-frame TX queue once (`TXOVF,-,DROP:6`). The 100 nF on PA1 was
not fitted: the bench logs show 3–5 `DOOR` edges within about 1 ms per closing and no `TXOVF`.

## 3f. Report and slides
Main source: `docs/report/DualKey_Report.tex`, `docs/slides/DualKey_Slides.tex`, figures in `docs/figures/`.
Rewritten on 26.12 for the final report template; the build commands are in the file headers.

## 3g. Bench results (17.12, 23.12, 26.12)
Sources: `docs/bringup/bench-bringup-handoff.md`, `docs/evidence/bench-logs/` (17 non-empty runs), filled checklists
B, C, D. Instruments: UART logger and the on-board ADC divider. **No multimeter and no logic analyzer.**
Every number below was recomputed from `raw.log`.

**Measured on the bench**
| What | Result | Log |
|---|---|---|
| UART frames, CRC-8 | 787/787 valid, 0 malformed, no `TXOVF` | all runs |
| T-2 keypad | 160/160, 0 doubles, 0 misses; about 2.3 presses/s (T-2 asks for about 5/s) | `20261226-024638_T-2` |
| Card read time | 2.91 ms and 3.85 ms (2 reads, one 4-byte card) | `20261223-032439` |
| Relock after door closed | 5000 ms (4 of 4) | `20261223-034944`, `-035957`, `20261226-021149`, `-022643` |
| Door alarm | 15000 ms after opening (2 of 2), 15000 ms after the grant with the door already open (1) | `20261223-035957`, `20261226-021149` |
| Lockout | 30000 ms; ended early by the exit button | `20261226-022643` |
| Watchdog | `HANG` → `BOOT,-,IWDG` in 1.06 s | `20261226-022643` |
| User table | 2 users kept over a power cut and an IWDG reset | `20261226-022643` |
| Wrong attempts | 11 wrong PINs and 7 unknown cards denied, 7 grants | application runs |
| PIN-like fields | 0 in 787 frames (186 of them from the application build) | all runs |
| 5 V rail / 3.3 V rail (ADC, not calibrated) | 5.15–5.17 V / 3.33 V | `20261217-030447`, `-042926` |
| 5 V rail while the servo starts | dips to 4.88 V, 0.15 s after `EXIT` (1 Hz samples, so the real minimum can be lower); no reset | `20261217-035820` |
| Low-supply warning | `VLOW` at 3.60 V and 3.53 V while power was removed | `20261223-035957`, `20261226-022643` |

**Not measured on the bench**
| What | Other evidence |
|---|---|
| T-3 tick, T-5 pulse widths, T-8 tones, T-12 exit latency (no LA) | Wokwi values of section 3d, taken before the TIM4 time fix; no rerun |
| T-7 OLED latency, T-15 PIN-to-unlock latency (no LA) | **none**; T-15 calculated worst case 86 ms (`docs/architecture.md` section 5) |
| T-16 / B12 current (no DMM) | **none**; only the proposal budget |
| D15 `g_stack_used` (no debugger session) | **none**; static RAM 7824 B incl. 2 KB stack reserve |
| T-1 range series and 7-byte card | 7-byte path host-tested |
| T-4 full 50 attempts, T-9 20 users × 20 cycles, T-19 100 cycles | host tests cover the logic |
| T-14 threshold at 4.5 V ±0.1 V (no bench supply) | host-tested |
| UART `ADD` / `DEL`, OLED hot unplug (D13), right PIN with another user's card | `ADD`/`DEL` host-tested; the other two: **none** |

Note on resets: `20261217-035820` contains two `BOOT,-,POR` frames, each after a gap of 2 to 7 s in the log. A brown-out
would restart at once, so this fits the supply being unplugged; the exact cause is not recorded.

## 4. Next (in order)
**Feature freeze** still holds: fixes only, ask before merging. Tag **v0.5** = 87f9ab0.

1. User: the demo video is linked in report §1 and the README. It runs 3:35, the template asks for 2–3 min; replace the file on Drive under the same link if it is cut.
2. User: decide on tag v1.0.
3. The latencies (NFR-1, NFR-2, O3) were not measured (user, 26.12); they are met by a worst-case calculation, `docs/architecture.md` section 5. T-16 (current) has no measurement.

## 5. Blocked / needs the user
- Nothing.
- **Wokwi rerun** after the TIM4 fix (`scripts/run_all_sim.sh`) needs CI quota.

## 6. Risks
| Risk | Impact | Mitigation |
|---|---|---|
| NFR-1, NFR-2, NFR-3 are Must but unmeasured | H | stated in one paragraph of report §5, with calculated or simulated values labelled as such |
| NFR-5 missed: 1711.95 TL against 1500 TL (`docs/evidence/cost.md`) | M | reported as Fail with the reason (breadboards and wires 578.09 TL) |
| Loose breadboard wire during the live demo | M | record the demo video beforehand, bring it on 30.12 |
| Reed bounce on closing (no 100 nF on PA1) | L | final state is always right; 30 ms software debounce proposed for v2 |

## 7. Deviations from proposal (must be listed in the report)
1. **§7.5 example CRC**: `$EVT,123456,GRANT,U03,OK*5A` is wrong; the CRC-8/SMBUS of that body is
   `05` (host test + logger test).
2. **Event code set** was not defined in the proposal; defined in `app/protocol_codes.h` /
   `docs/protocol.md` (adds `RELOCK`, `VOK`, `STORE`, `TXOVF`, results `CANCEL`, `START/END`).
3. **IWDG reload**: §6.2.1 says "reload 1250 → 1.0 s"; the register value is `RLR = 1249`
   (1250 counts of 1.25 kHz = 1.0 s). Same timing, notation only.
4. **Directory name** `firmware/devices/` instead of `firmware/drivers/` for own device drivers:
   on the case-insensitive macOS file system `drivers/` and the vendored `Drivers/` are the same folder.
5. **Max frame length** 128 B (the `ACK,LIST` reply with 20 users is 97 B; proposal only sized 48 B event frames).
6. **Exit-button lock-out** (§6.2.1/§7, "30 ms software lock-out"): implemented as a
   *release-armed* filter (D16): the first falling edge is accepted at once (NFR-2 latency
   unchanged), then the button must be seen **released for 30 ms** (3 tick samples) before
   the next press counts. Reason: a lock-out counted from the press lets release bounce,
   which comes when the finger lets go (100 ms or more later), through as a second press;
   Wokwi showed 2 `EXIT` per press. The 30 ms window is kept, it only starts at release.
7. **ADC averaging**: "8-sample average" implemented as an 8-conversion burst every second.
8. **Keypad scan wording**: §7.4 "one row driven low per scan" implemented as all 4 rows per
   10 ms scan, one at a time (otherwise a full scan takes 40 ms and FR-2's 20 ms debounce
   is impossible).
9. **OLED DMA** (§7.3 "on hardware it runs by DMA"): blocking transfer of changed pages
   only (D12); timing budget unchanged (≤ 24 ms, typical 3 ms). DMA is on the §12 drop list.
10. **SPI1 MISO (PA6)**: alternate-function mode only in `SIM_BUILD`, because Wokwi feeds the SPI receiver only
   then (D1). On hardware PA6 is an input with pull-up, as RM0008 asks for a master.
11. **Buzzer**: bare passive buzzer driven by a BC337 (1 k base resistor from PA2, 1N4148 flyback diode); the planned
   module was out of stock. Same pin, timer and polarity (PA2 low = off), no firmware change.
12. **T-23 added**: the proposal had no test for the register-level DMA transmit.
13. **`hw-keylog` build for T-2**: the normal firmware never sends key values (NFR-8), so T-2 needs its own
   image. CMake refuses it together with the demo and release builds.

14. **Relock after an alarm**: when the door closes in `DOOR_ALARM`, the bolt relocks at once, not after 5 s (D21).
15. **100 nF capacitors** (PB1, PA0, PA1) not fitted, not in the order. Effect: 3–5 reed edges within about 1 ms on closing.
16. **1 A PTC fuse** (§6.3, §6.4, §13) not fitted, not in the order: the 5 V adapter is the only overcurrent protection.
17. **RC522 version byte `0x82`**, not one of the NXP values `0x91`/`0x92`: probably a compatible clone. 4-byte reads work.
18. **Tools**: CMake + Arm GNU toolchain instead of CubeIDE, `st-flash 1.9.0` instead of STM32CubeProgrammer (the
   installer froze and the clone ST-LINK did not connect).
19. **Breadboard**: the bench tests ran on breadboards, not on the perfboard of §6.4. The door model of §6.5 was not built (user, 26.12), so NFR-4 is a Fail.
20. **Measurement scope**: no DMM, logic analyzer or bench supply, so the tests listed in section 3g stay open.
21. **Cost** 1711.95 TL instead of 1294.79 TL, above the NFR-5 limit; the planned spare MCU board was not bought (`docs/evidence/cost.md`).
22. **Worst-case latency** (§7.3): 86 / 56 / 236 ms from the final firmware instead of 81 / 51 / 231 ms. The proposal left out the RFID read retries and the HLTA timeout. An exit press during a user save can take about 108 ms, above the 60 ms of NFR-2.

Features are unchanged (user, 10.12).
