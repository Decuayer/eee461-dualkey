# DualKey – project status

Last update: **09.12.2026** (session 1). Demo window from **21.12** (12 days), final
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
| FR-1 card UID | devices/mfrc522 | not started (Step C) |
| FR-2 keypad 10 ms scan, debounce | bsp tick_tim3, devices/keypad | not started (B/C); event queue ready |
| FR-3 card + PIN | app/access_fsm, app/auth | not started (D) |
| FR-4 servo + relock | bsp pwm_tim1, devices/servo | not started (B) |
| FR-5 lockout | app/access_fsm | not started (D); constants in config.h |
| FR-6 OLED, masked PIN | devices/ssd1306, font5x7, app/ui_display | not started (C) |
| FR-7 beeps, LEDs | bsp pwm_tim2, devices/buzzer, leds | not started (B); timer values static-asserted |
| FR-8 flash users, CRC-32 | bsp flash_hw, crc_hw, app/user_store | not started (D); linker reserves pages 62/63 |
| FR-9 enrolment | app/uart_cmd, access_fsm | not started (D); commands defined in protocol.md |
| FR-10 UART log, CRC-8 | app/protocol, Core/usart1 | **frame layer done + host-tested**, BOOT frame sent; DMA TX queue in D/E |
| FR-11 exit button | bsp exti | not started (B) |
| FR-12 door alarm | access_fsm, buzzer | not started (D) |
| FR-13 5 V monitor | bsp adc1, app/supply_mon | not started (B/D) |
| NFR-1/2 latency | whole chain, PB3 test pin | not started |
| NFR-6 watchdog | bsp iwdg, reset_cause | reset cause **done** (BOOT frame); IWDG in B |
| NFR-7 locked after reset | servo first after clock | order reserved in main.c (TODO step B) |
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

## 4. Next (in order)
1. Step B – register-level BSP (target was 11.12): AFIO remap, GPIO (LEDs, PB3 test pin),
   TIM3 tick, TIM4 32-bit µs time (overflow race), TIM1 servo locked at boot, TIM2 buzzer,
   EXTI0/1, ADC1, CRC unit, IWDG; each with a demo flag + Wokwi diagram. Tag v0.1 (ask first).
2. `feature/logger-pin-mask`: mask the PIN of `$CMD,ADD` in raw.log/frames.csv + pytest.
3. Step C drivers (14.12), Step D application (18.12), Step E hardware integration (20.12).

## 5. Blocked / needs the user
- **Hardware bring-up of Step A**: flash `firmware/build/hw-debug/dualkey.elf`, check banner + BOOT
  frame in the logger (checklist in the session summary). Not done by Claude.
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
