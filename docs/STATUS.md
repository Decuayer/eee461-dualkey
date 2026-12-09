# DualKey – project status

Last update: **09.12.2026** (session 1, Step C code done). Demo window from **21.12** (12 days), final
report + code **31.12** (22 days). Spec: `docs/proposal/EEE461_Proposal_Cucu.pdf`.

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
CI uses Arm GNU 14.2.Rel1 via `carlosperate/arm-none-eabi-gcc-action`. Not installed: st-flash / STM32CubeProgrammer, wokwi-cli (needs `WOKWI_CLI_TOKEN`).

## 2. Requirement coverage (what exists in code today)
| Req | Module(s) | State |
|---|---|---|
| FR-1 card UID | app/iso14443a, devices/mfrc522 | **done in code**: 4/7/10-byte UID, BCC + CRC_A, HLTA, 2 s filter; host-tested; range/time on bench |
| FR-2 keypad 10 ms scan, debounce | bsp tick_tim3, devices/keypad, app/key_debounce | **done in code**: scan in tick, 2-sample debounce host-tested (T-2 model 160/160) |
| FR-3 card + PIN | app/access_fsm, app/auth | not started (D) |
| FR-4 servo + relock | bsp pwm_tim1, devices/servo | **TIM1 PWM done**; relock rule in FSM (D) |
| FR-5 lockout | app/access_fsm | not started (D); constants in config.h |
| FR-6 OLED, masked PIN | devices/ssd1306, oled_fb, font5x7, app/ui_text | **done in code**: masked field built from the digit count only; screens per state in D |
| FR-7 beeps, LEDs | bsp pwm_tim2, devices/buzzer, leds | **done**, burst lengths host-tested |
| FR-8 flash users, CRC-32 | bsp flash_hw, crc_hw, app/user_store | **CRC unit + host reference done**; flash + store in D |
| FR-9 enrolment | app/uart_cmd, access_fsm | not started (D); commands defined in protocol.md |
| FR-10 UART log, CRC-8 | app/protocol, Core/usart1 | **frame layer done + host-tested**, BOOT frame sent; DMA TX queue in D/E |
| FR-11 exit button | bsp exti | **EXTI0 + 30 ms lock-out done**; every-state rule in FSM (D) |
| FR-12 door alarm | access_fsm, buzzer, bsp exti | EXTI1 door + 4 kHz alarm pattern done; FSM in D |
| FR-13 5 V monitor | bsp adc1, app/supply_mon | **ADC1 + mV conversion done**; hysteresis/VLOW in D |
| NFR-1/2 latency | whole chain, PB3 test pin | not started |
| NFR-6 watchdog | bsp iwdg, reset_cause | **done** (IWDG 1.0 s + BOOT cause); hang command in D |
| NFR-7 locked after reset | servo first after clock | **done**: first peripheral action, full first pulse |
| NFR-8 no PIN leak | protocol guard | **`proto_build_evt` refuses 4-digit id/result, tested** |
| NFR-9 48 KB / 16 KB | CMake size check | **enforced at every build** |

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

## 3c. Done this session (Step C, local branches, not pushed / not merged)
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

## 4. Next (in order)
1. User: Step B + C bench checklists (`docs/bringup/step-b-checklist.md`, `step-c-checklist.md`).
2. Push + merge `feature/keypad`, `feature/oled`, `feature/rfid` into `develop` (user's OK).
3. Decide T-2 key logging (see blocked).
4. Step D (18.12) FSM/auth/user_store/uart_cmd/supply_mon/logger, Step E (20.12) integration.

## 5. Blocked / needs the user
- **Hardware bring-up of Steps A+B**: `docs/bringup/step-b-checklist.md` (B1–B16). Not done by Claude.
- **Push + merge approval** for `feature/keypad`, `feature/oled`, `feature/rfid`.
- **T-2 needs key values in a log**, but NFR-8 forbids PIN digits on UART. Recommendation:
  a separate test build (`-DDUALKEY_KEYLOG=ON`, never in release/demo) that logs
  `$EVT,t,KEY,-,K<c>` and prints a `KEYLOG TEST BUILD` banner; T-2 evidence from that build.
- First Wokwi run: `wokwi-cli` is not installed and `WOKWI_CLI_TOKEN` is not set here
  (unverified: HSE/PLL model, I2C/SPI on the Blue Pill model, logic-analyzer pins,
  scenario controls). Run `sim-demo` in the VS Code Wokwi extension or install the CLI.
- Wokwi CLI token if automated simulation runs are wanted (VS Code extension works without).
- st-flash or STM32CubeProgrammer CLI on the Mac (or flash from CubeIDE).

## 6. Risks (dates against 21.12 demo / 31.12 deadline)
| Risk | Impact | Mitigation |
|---|---|---|
| Schedule: v0.1 missed, firmware started 09.12 | H | Must-first order, drop list §12; Steps B+C compressed to 09–14.12 |
| Wokwi Blue Pill HSE/PLL modelling unknown (docs say "72 MHz", RCC ✔) | M | if `clock_verify()` fails in sim, add a SIM-only HSI path, document |
| I2C1 + DMA1 Ch6 with HAL I2C (errata ES096) | M | USART DMA first; OLED keeps blocking fallback, decision in architecture.md |
| Hardware tests only by the user | M | precise checklists, early bench sessions (from 12.12) |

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
6. **Exit-button lock-out**: proposal says "30 ms software lock-out"; implemented as
   "first edge accepted at once, further edges ignored for 30 ms" (lowest NFR-2 latency).
7. **ADC averaging**: "8-sample average" implemented as an 8-conversion burst every second.
8. **Keypad scan wording**: §7.4 "one row driven low per scan" implemented as all 4 rows per
   10 ms scan, one at a time (otherwise a full scan takes 40 ms and FR-2's 20 ms debounce
   is impossible).
9. **OLED DMA** (§7.3 "on hardware it runs by DMA"): blocking transfer of changed pages
   only (D12); timing budget unchanged (≤ 24 ms, typical 3 ms). DMA is on the §12 drop list.
