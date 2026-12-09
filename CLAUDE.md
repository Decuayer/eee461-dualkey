# DualKey – rules for Claude Code sessions

EEE 461 individual project: two-factor (MIFARE card + 4-digit PIN) door controller on an
STM32F103C8T6 Blue Pill. **Spec = proposal** `docs/proposal/EEE461_Proposal_Cucu.pdf`
(FR-1..13, NFR-1..9, O1..O5, tests T-1..T-22; § numbers below refer to it).
Deadlines: demo window 21.12–31.12.2026 (assume 21.12), report + code 31.12.2026.
Start every session by reading `docs/STATUS.md` (done / next / blocked / risks).

## Working with the user
- Explanations to the user: short **Turkish**. Code, comments, commits, docs, report: **English**.
- The user has the hardware, Claude does not. For flashing/measurements give an exact
  checklist with expected values and wait for numbers. **Never mark a hardware test PASS.**
- Ask before: push, merge into `main`, tags, deleting files, rewriting history.
- Spec ambiguous or datasheet contradicts proposal → stop, ask with a recommendation.
  Proposal wrong → record under "Deviations from proposal" in `docs/STATUS.md`.
- End of session: update `docs/STATUS.md`, give a 5-line summary.

## Git
`main` always demo-ready; `develop` integration; one `feature/<module>` per module, merged
into `develop` only with zero warnings + passing tests. Conventional Commits
(`feat(keypad): ...`, `test(fsm): ...`). At least one commit per working day.

## Hard constraints (graded)
- C11, arm-none-eabi-gcc, no Arduino, no RTOS, no malloc, no printf in firmware.
- HAL **only** for RCC clock tree and init + byte transfer of SPI1, I2C1, USART1.
  `HAL_GPIO_Init` only in `Core/Src/stm32f1xx_hal_msp.c`.
- Register-level own code (CMSIS `stm32f103xb.h`): TIM1–4 + ISRs, keypad GPIO (BSRR/IDR),
  EXTI0/1, AFIO remap (SWJ_CFG=010), ADC1, IWDG, CRC unit, flash (KEYR/CR/AR), DMA1.
  `tools/check_rules.sh` fails on any HAL_TIM/ADC/FLASH/IWDG/CRC/DMA/EXTI/PWR call.
  HAL sources for those modules are deliberately not vendored (link fails if called).
- Every own file starts with a header: `Origin: own` (or generated / third-party + license),
  one-line purpose, requirement IDs.
- ISRs only capture + push to the 32-entry event queue (`app/event_queue`). Shared
  variables `volatile`; critical sections restore PRIMASK (`port_irq_save/restore`).
- After ANY reset the bolt is LOCKED within 1 s: TIM1 CCR1=600 is the first peripheral
  action after clock init (NFR-7). Exit button unlocks from every state incl. LOCKOUT.
- PIN never in plain text anywhere (OLED shows `*`, UART never; salted FNV-1a, constant-time compare).

## Pin / resource map (§6.2.1, fixed)
| Function | Resource | Pins / config | NVIC |
|---|---|---|---|
| MFRC522 | SPI1 mode 0, /16 = 4.5 Mbit/s, SW NSS | PA4 NSS, PA5 SCK, PA6 MISO, PA7 MOSI, PB0 RST | – |
| SSD1306 | I2C1 400 kHz, 0x3C | PB6 SCL, PB7 SDA | 6 (DMA1 Ch6) |
| Keypad | GPIO | rows PB12–15 OD idle high; cols PB8–11 in pull-up | – |
| Servo | TIM1_CH1 PSC 71 ARR 19999, CCR1 600 lock / 1500 open, BDTR.MOE=1 | PA8 AF open-drain, 4.7k to 5 V | – |
| Buzzer | TIM2_CH3 1 MHz, ARR 499/999/249 = 2/1/4 kHz, CCR=(ARR+1)/2 | PA2 | – |
| Tick | TIM3 PSC 7199 ARR 99 = 100 Hz | – | 2 |
| Timestamp | TIM4 1 MHz free-running, SW overflow → 32 bit | – | 7 |
| HAL tick | SysTick 1 kHz | – | 0 |
| Exit button | EXTI0 falling, 30 ms lock-out | PA0 pull-up | 1 |
| Door reed | EXTI1 both edges | PA1 pull-up | 3 |
| 5 V monitor | ADC1_IN9, /6 = 12 MHz, 239.5 cyc, 1 Hz, 8-avg, warn <4.5 V, 0.1 V hyst | PB1 (10k/10k) | – |
| PC link | USART1 115200 8N1, RXNE IRQ, TX DMA1 Ch4 | PA9 TX, PA10 RX | 4 / 5 |
| LEDs | GPIO PP 2 MHz | PB4 red, PB5 green, PC13 heartbeat, PB3 test pin | – |
| User table | flash pages 62/63 A/B | 0x0800F800 / 0x0800FC00 (linker FLASH = 62K) | – |
| CRC / IWDG | CRC-32 0x04C11DB7 words; IWDG /32 RLR 1249 = 1.0 s | – | – |
NVIC priority group 4. Nothing shared. APB1 = /2 → TIM2/3/4 clock is 72 MHz (RM0008 §7.2).

## Layout
```
firmware/  CMakeLists.txt, CMakePresets.json (hw-debug, hw-release, sim), cmake/, linker/, startup/
  Drivers/   vendored ST CMSIS + HAL (pinned: cmsis_device_f1 v4.3.5, stm32f1xx_hal_driver v1.1.9,
             cmsis_core v5.9.0_20250520) – never edit
  Core/      main.c, HAL clock + USART1/SPI1/I2C1 init, MSP, exception handlers
  bsp/       register-level peripherals (clock check, gpio, irq, reset_cause, tim*, exti, adc, ...)
  devices/   own device drivers (keypad, mfrc522, ssd1306, font5x7, servo, buzzer, leds)
             (NOT drivers/: on macOS it collides with Drivers/)
  app/       pure C, compiles on the PC: protocol, event_queue, fsm, auth, user_store, ...
  ports/     interfaces app/ uses for hardware (irq, uart, time, reset, flash, crc32, ...)
tests/host/  assert-style C tests + fakes (ASan/UBSan)
sim/         Wokwi diagram.json, wokwi.toml, scenarios/
tools/logger PC logger (already merged; firmware must match it)
docs/        STATUS.md, protocol.md, architecture.md, test-procedures/, evidence/, report/
```
`app/` never includes `stm32f1xx.h`. `SIM_BUILD` is the single compile-time switch for Wokwi
(no DMA/IWDG/PWR, flash not supported): UART TX by TXE IRQ, OLED blocking, IWDG stub,
RAM-backed user store. Everything else is the same code path.

## Commands
```
# firmware (Arm GNU toolchain on PATH: export PATH="$HOME/.local/xpack/xpack-arm-none-eabi-gcc-15.2.1-1.1/bin:$PATH")
cd firmware && cmake --preset hw-debug && cmake --build --preset hw-debug   # also hw-release, sim
# host tests
cmake -S tests/host -B build/host -G Ninja && cmake --build build/host && ctest --test-dir build/host --output-on-failure
# rules + static analysis
bash tools/check_rules.sh
cppcheck --enable=warning,style,performance --std=c11 --inline-suppr -I firmware/app -I firmware/ports firmware/app firmware/bsp firmware/devices
# logger
python3 -m pytest tools/logger/tests -q
```
Build fails on any warning in own code (`-Werror`) and if flash (.text+.data) > 48 KB or
RAM (.data+.bss incl. 2 KB stack reserve) > 16 KB (NFR-9).

## Protocol (§7.5, details in docs/protocol.md)
`$EVT,<t_ms>,<code>,<id>,<result>*CC\r\n`, CRC-8/SMBUS (poly 0x07, init 0, upper-case hex).
Codes live ONLY in `firmware/app/protocol_codes.h`; keep `docs/protocol.md` and
`tools/logger/fake_dualkey.py` in sync. Users `U00..U19`, unknown cards `UID:XXXX`.
No field except t_ms may be a bare 4-digit number. Proposal's `*5A` example is wrong (real `05`).

## Drop order if late (§12)
FR-13 → FR-12 → battery test → OLED DMA → FR-9 master-card enrolment (keep UART) → FR-7 polish.
Never drop FR-1..6, FR-8, FR-11, NFR-1..3, NFR-7.
