# DualKey — Hardware Bring-Up & Bench Test Handoff (for Final Report)

**Prepared:** 26.12.2026  
**Author / Bench Operator:** Demir Cucu (individual project, 100% contribution)  
**Target Branch / Repo:** `develop` — `https://github.com/Decuayer/eee461-dualkey`  
**Raw Bench Evidence:** `docs/evidence/bench-logs/` (17 non-empty UART capture sessions; **787 / 787 frames CRC-8 valid, 0 CRC errors, 0 malformed lines, 0 PIN-like fields**)

> **Note for Claude (Report & Slides Authoring):**  
> This document records every physical assembly step, troubleshooting event, actual bench measurement, and exact log pointer from our hardware bring-up sessions (17.12, 23.12, and 26.12.2026).  
> **Strict honesty rule:** Only items marked **Bench-Verified** below were physically measured on the real STM32 Blue Pill prototype. Items requiring a multimeter (current draw) or a logic analyzer (sub-ms pulse widths / ISR timing) were **not** measured on the bench because neither instrument was available; report them honestly (or clearly distinguish bench vs. Wokwi sim / host-test evidence).

---

## 1. Instructor Final Submission Requirements (Sertaç — IEULearn)

- **Presentation & Demo Date:** **30.12.2026** (during class and lab hours; slides + live demo or demo video)
- **Final Upload Deadline:** **03.01.2027** (through IEULearn)
- **Report Length:** **5–8 pages**, including figures and tables (follow-up to proposal submitted 22.11.2026; do not repeat unchanged proposal sections, refer to them; remove all italic guidance text).
- **Required Deliverables & Exact File Names (solo student → `Cucu`):**
  - Final Report (PDF): `EEE461_Report_Cucu.pdf`
  - Presentation Slides (PDF): `EEE461_Slides_Cucu.pdf`
  - Demo Video (2–3 min, MP4 or link in report): `EEE461_Video_Cucu.mp4`
  - Source Code (ZIP or repo link in report): `EEE461_Code_Cucu.zip`
- **Required Report Sections (per Template):**
  1. Document Control & Project Information (title, MCU/board, repo link, demo video link, student table)
  2. Summary (100–150 words: what was built, key measured results, whether proposal objectives were met)
  3. Changes since the proposal (table: Proposal item/section | Change made | Reason)
  4. Final system design:
     - 4.1 Block diagram (part numbers + interface on each connection)
     - 4.2 Hardware (component table + **prototype photo** + schematic in appendix)
     - 4.3 Firmware (1 short paragraph + flowchart / state machine diagram)
     - 4.4 Power (estimated vs. measured current table + measurement method)
  5. Test results (table mapping every proposal requirement `FR-1..13`, `NFR-1..9` with Target, Measured result, Pass/Fail + supporting log/plot/figure + brief Demo description)
  6. Discussion and conclusion (objectives met/not met, limitations, lessons learned, 1–2 improvements for v2)
  7. Cost and work division (Proposal vs. Final cost in TL + work package table)
  8. References (IEEE format)
- **Grading Rubric:**
  - Working prototype and demonstration (live or video): **30%**
  - Test results against proposal requirements: **20%**
  - Final hardware and firmware design: **20%**
  - Presentation: **15%**
  - Report quality (changes, discussion, writing): **15%**

---

## 2. Bench Environment & Tooling Used

- **Development & Build Host:** macOS (pre-built firmware images from `firmware/build/{hw-demo,hw-keylog,hw-debug}/dualkey.bin`, GCC xPack 15.2.1).
- **Flashing & Logging Host:** Windows laptop (USB-A ports for ST-LINK V2 and CP2102).
- **Programmer:** Clone ST-LINK V2 (`version: V2J48S7`, `serial: 000000000000000000000001`).
  - *Tooling note:* STM32CubeProgrammer Windows installer hung on IzPack Step 8 and later failed to connect to the clone ST-LINK V2 serial (`0000000001`). Switched to open-source **`st-flash 1.9.0` / `st-info`** (`stlink-org/stlink`), which connected immediately and flashed reliably via SWD (`SWCLK`, `SWDIO`, `GND`; ST-LINK `3.3V` left unconnected while USB 5V adapter powered the board).
- **MCU Silicon Verification (`st-info --probe`):**
  - `core_id = 0x1ba01477` (ARM Cortex-M3)
  - `chip_id = 0x410` (`STM32F1xx_MD`, genuine/compatible STM32F103C8T6 core)
  - `flash = 131072 B` (128 KiB physical, 1 KiB page size; linker uses 62 KiB + pages 62/63 for user store)
  - `sram = 20480 B` (20 KiB)
  - `target voltage = 3240 mV`
- **Serial Interface:** Silicon Labs CP2102 USB-UART bridge (`COM3`, 115200 8N1, crossed `PA9 TX → RXD`, `PA10 RX → TXD`, common `GND`, `5V/3V3` unconnected) with `tools/logger/dualkey_logger.py`.
- **Power Supply:** 5V USB wall adapter into Blue Pill micro-USB (`+5V` rail measured **5.16–5.17 V** via calibrated ADC divider; `+3V3_P` dedicated peripheral rail from AMS1117-3.3 module measured **3.33 V** steady).
- **Test Instruments Available / Unavailable:**
  - Available: On-board ADC voltage divider (`PB1`, 10 kΩ + 10 kΩ), PC UART logger (`dualkey_logger.py` with CRC-8 verification and 1 ms MCU timestamps), 2 MIFARE Classic 4-byte cards (Master `U00`, User `U01`) + 1 unregistered card (`UID:53BD`), door magnet.
  - **Not available:** Digital multimeter (DMM), USB logic analyzer (LA).

---

## 3. 12-Step Multimeter-Free Hardware Bring-Up Log

All 12 assembly steps were completed incrementally with power disconnected during every wiring change. **Zero components were damaged.**

1. **Step 1 — Preparation:** Soldered 40-pin headers and 4-pin SWD header on STM32F103C8T6 Blue Pill (verified visually: no bridges). Set both `BOOT0` and `BOOT1` yellow jumpers to `0`.
2. **Step 2 — Board & 5V Rail:** Mounted Blue Pill on Breadboard A; wired `5V` to `+5V` rail and both `GND` pins to top/bottom `GND` rails. Powered with 5V USB adapter: red `PWR` LED lit, on-board 3.3V regulator remained cool after 30 s.
3. **Step 3 — ST-LINK & CP2102:** Wired ST-LINK (`SWCLK`, `SWDIO`, `GND` only). Probed chip (`0x410`) and flashed `hw-demo.bin` (18 pages, sector erase, verified). `PC13` green heartbeat LED blinked at 0.5 s. Installed Silicon Labs CP210x driver on Windows, wired CP2102 (`PA9 → RXD`, `PA10 → TXD`, `GND`), opened `dualkey_logger.py -p COM3`. Observed clean `DualKey fw 0.1.0 (hw)`, `$EVT,0,BOOT,-,PIN*4E`, `CRC unit OK`, zero garbled characters (`20261217-022316`).
4. **Step 4 — LEDs, Exit Button, Door Reed:** Wired red LED (`PB4`, 330 Ω), green LED (`PB5`, 330 Ω), tactile exit button (`PA0`, diagonal pins to `GND`), and MC-38 magnetic door reed (`PA1` to `GND`). Verified red LED on boot, exit button `EXIT → RELOCK` exactly **5000 ms** later (`30877 → 35877 ms`) with green/red LED swap, and magnet `DOOR,-,OPEN` / `DOOR,-,CLOSED` polarity (`20261217-024703`, 62/62 CRC OK, 0 resets over 153 s).
5. **Step 5 — 5V Voltage Divider (On-Board Voltmeter):** Wired two `10 kΩ` resistors in series (`+5V → 10 kΩ → PB1 → 10 kΩ → GND`). Logger stabilized at **`5V 5.16V`** (`20261217-030447`).
6. **Step 6 — Buzzer Driver:** Wired BC337 NPN transistor (`C-B-E`), `1 kΩ` base resistor from `PA2`, passive buzzer (`+` to `+5V`, `-` to `C`), and `1N4148` flyback diode (cathode/black band to `+5V`, anode to `C`). Verified silent at idle, no heating, and clean double-beep on exit button press (`20261217-034619`).
7. **Step 7 — Servo Motor (SG90):** Wired `4.7 kΩ` pull-up (`+5V` to `PA8`), `470 µF` decoupling capacitor (`+5V` to `GND` near servo), and SG90 servo (`PA8` signal, `+5V`, `GND`). Verified servo moves to lock position on boot, unlocks on exit button, relocks after 5.0 s, with 5 consecutive `EXIT → RELOCK` cycles and zero brownout resets (`20261217-035820`, rail stayed `5.16–5.17 V`).
8. **Step 8 — Dedicated 3.3V Regulator (AMS1117-3.3):** Wired AMS1117 (`IN ← +5V`, `GND`, `OUT → +3V3_P` rail on Breadboard B) with **no 3.3V modules attached**. Temporarily moved the upper `10 kΩ` divider lead from `+5V` to `+3V3_P` and read **`3.33V` steady** on the logger (`20261217-042926`), confirming safe 3.3V regulation without a multimeter. Restored divider to `+5V`.
9. **Step 9 — OLED Display (SSD1306, I2C1):** Powered from `+3V3_P` (`PB6` SCL, `PB7` SDA). Verified `DUALKEY / READY / 5V 5.15V` displayed cleanly and `OLED not found` disappeared from boot log.
10. **Step 10 — 4×4 Matrix Keypad:** Wired rows `PB12–PB15` and columns `PB8–PB11`. Verified digits produce key beep and masked `*` on OLED (never plaintext digits), `*` clears field, and `A–D` beep without altering PIN field.
11. **Step 11 — RFID Reader (MFRC522, SPI1):** Powered from `+3V3_P` (`PA4` NSS, `PA5` SCK, `PA6` MISO, `PA7` MOSI, `PB0` RST, `IRQ` unconnected). Observed **`RC522 version 0x82`** and clean 4-byte MIFARE reads: `CARD UID:BAD2 len=4 read_us=3846` and `read_us=2909` (**2.91–3.85 ms**, well below 200 ms target; `20261223-032439`).
12. **Step 12 — Full Application (`hw-debug`) & Keylog (`hw-keylog`) Verification:**
    - Performed one-time full chip erase (`st-flash erase`) and flashed `hw-debug.bin` (26 pages).
    - Verified empty store (`STORE,-,EMPTY`), first-boot master enrolment (`ENROL,U00,OK`), keypad admin enrolment (`ENROL,U01,OK`), user deletion (`DELETE`), power-cycle persistence (`STORE,-,PAGE_B`), grant/deny/unknown card, 5.0 s relock, 15.0 s door-open alarm + clear on close, 30.0 s lockout + exit-button override during lockout, 30 s OLED idle blanking + wake, UART `CMD,LIST` (both `NAK,NOT_ADMIN` and `ACK,LIST,2,U00,U01`), and `CMD,HANG` → IWDG watchdog reset in **1.06 s** (`BOOT,-,IWDG`).
    - Flashed `hw-keylog.bin` (sector erase, preserving user flash pages) and executed **T-2 / D16**: 16 keys × 10 presses = **160 / 160 `KEY` frames**, 0 doubles, 0 misses, 0 CRC errors (`20261226-024638_T-2`).
    - Re-flashed `hw-debug.bin` (sector erase); confirmed OLED displays `DUALKEY` and users remain intact.

---

## 4. Final Hardware Built (for Report §4.2)

| Component | Part Number | Interface to MCU | MCU Pins | Power Rail |
|---|---|---|---|---|
| Microcontroller | STM32F103C8T6 (Blue Pill) | Core (72 MHz HSE/PLL) | — | 5V USB → on-board 3.3V LDO |
| 3.3V Peripheral Regulator | AMS1117-3.3 module | Power only | — | `+5V` → `+3V3_P` (3.33 V measured) |
| RFID Reader | MFRC522 module (`ver 0x82`) | SPI1 (4.5 Mbit/s, SW NSS) | `PA4` NSS, `PA5` SCK, `PA6` MISO, `PA7` MOSI, `PB0` RST | `+3V3_P` (3.3V) |
| OLED Display | SSD1306 0.96" 128×64 | I2C1 (400 kHz, addr `0x3C`) | `PB6` SCL, `PB7` SDA | `+3V3_P` (3.3V) |
| 4×4 Keypad | Membrane 4×4 matrix | GPIO (OD rows, PU cols) | `PB12–PB15` (R1–R4), `PB8–PB11` (C1–C4) | None |
| Lock Actuator | SG90 micro servo | TIM1_CH1 PWM (50 Hz, OD + 4.7 kΩ pull-up) | `PA8` | `+5V` (+ 470 µF cap) |
| Audio Feedback | Passive buzzer + BC337 + 1 kΩ + 1N4148 | TIM2_CH3 PWM (1/2/4 kHz) | `PA2` | `+5V` |
| Status LEDs | Red + Green 5 mm LEDs (330 Ω each) | GPIO push-pull | `PB4` (red), `PB5` (green), `PC13` (heartbeat) | MCU 3.3V GPIO |
| Exit Button | 6×6 tactile switch | EXTI0 (falling, pull-up) | `PA0` | GND |
| Door Sensor | MC-38 magnetic reed switch | EXTI1 (both edges, pull-up) | `PA1` | GND |
| 5V Supply Monitor | 10 kΩ + 10 kΩ voltage divider | ADC1_IN9 (1 Hz, 8-avg) | `PB1` | `+5V` / GND |
| PC Logger Link | CP2102 USB-UART bridge | USART1 (115200 8N1, TX DMA) | `PA9` TX, `PA10` RX | USB host (GND shared) |
| Debug/Flash Probe | ST-LINK V2 | SWD | `PA13` SWDIO, `PA14` SWCLK | USB host (GND shared) |

---

## 5. Changes / Deviations Since Proposal (for Report §3 & §6)

In addition to the software deviations already documented in `docs/STATUS.md` (§7), hardware bring-up confirmed the following physical/operational items:

1. **Buzzer Driver (§6.2 / BOM):** Planned pre-built buzzer module was out of stock; replaced with a bare passive buzzer driven by a **BC337 NPN transistor**, **1 kΩ base resistor**, and **1N4148 flyback diode** on `PA2` (TIM2_CH3, no firmware change).
2. **Optional Filtering & Protection Components (§6.4):** The `100 nF` ceramic capacitors (`C1–C3` on `PB1`, `PA0`, `PA1`) and `1 A` PTC fuse were not included in the component order and were omitted from the breadboard prototype.
   - *Observed impact:* The MC-38 mechanical reed switch (`PA1`) produces **3–5 contact-bounce edges within ~1 ms** on door closure (e.g., `333087–333088 ms` in `20261226-021149`). The final state is always accurate, `RELOCK` (5.000 s) and `ALARM` (15.000 s) behave correctly, and zero UART queue overflows (`TXOVF`) occurred. Adding a `100 nF` capacitor on `PA1` or a 30 ms software debounce is noted as a straightforward v2 improvement.
3. **RC522 Silicon Version Byte:** The purchased RC522 module reports version register **`0x82`** (FM17522-compatible clone) rather than NXP `0x91`/`0x92`. All ISO14443A operations work identically (`2.91–3.85 ms` read time).
4. **Flashing Toolchain:** Used `st-flash 1.9.0` on Windows instead of STM32CubeProgrammer due to installer UI freeze and clone ST-LINK V2 serial (`0000000001`).
5. **Measurement Scope (No DMM / No Logic Analyzer):** Voltage rails (`5.16 V`, `3.33 V`) were verified via the on-board calibrated ADC divider; macro-timings (`5.000 s` relock, `15.000 s` alarm, `30.000 s` lockout, `1.06 s` IWDG reset, `2.91–3.85 ms` RFID read) were verified via MCU 1 MHz TIM4 timestamps in UART logs. Current consumption (`T-16`), sub-ms PWM/ISR/latency widths (`T-3`, `T-5`, `T-7`, `T-12`, `T-15`), and debugger stack watermark (`T-22` / `D15`) were **not measured on the physical bench** (Wokwi simulation and host unit tests remain the only evidence for those specific sub-ms metrics).

---

## 6. Complete Bench Test Results (for Report §5 & Checklists B/C/D)

### 6.1 Summary of Key Bench Log Evidence (`docs/evidence/bench-logs/`)

| Log Folder | Build | Duration | Frames (CRC OK / Bad) | Proves |
|---|---|---|---|---|
| `20261217-022316` | `hw-demo` | 89.2 s | 1 / 0 | B1 (`DualKey fw 0.1.0 (hw)`, `BOOT,-,PIN`), B2 (`CRC unit OK`), B3 (clean 115200 UART) |
| `20261217-024703` | `hw-demo` | 153.3 s | 62 / 0 | B7/B8 (`EXIT` → `RELOCK` exactly 5000 ms), B10 (`DOOR` open/closed), B14 (2.5 min, 0 IWDG resets) |
| `20261217-030447` | `hw-demo` | 241.0 s | 42 / 0 | B13 (`5V 5.16V` steady via 10k/10k ADC divider) |
| `20261217-034619` | `hw-demo` | 102.4 s | 59 / 0 | Step 6 buzzer double-beep on exit press, silent idle |
| `20261217-035820` | `hw-demo` | 565.2 s | 28 / 0 | Step 7 SG90 servo: 5 consecutive `EXIT → RELOCK` cycles with 0 brownout resets (`5.16–5.17 V`) |
| `20261217-042926` | `hw-demo` | 1714.1 s | 91 / 0 | Step 8 AMS1117 `+3V3_P` measured **`3.33V`** steady (74 readings) |
| `20261223-032439` | `hw-demo` | 1025.9 s | 8 / 0 | C1 (`RC522 version 0x82`), C10 (`CARD UID:BAD2 len=4 read_us=3846` & `2909`) |
| `20261223-034944` | `hw-debug` | 487.1 s | 71 / 0 | Early `hw-debug` full flow incl. `ENROL`, `GRANT`, `DELETE`, `ADMIN` |
| `20261226-021149` | `hw-debug` | 385.0 s | 46 / 0 | D1 (`STORE,-,EMPTY`), D2 (`ENROL,U00,OK`), D4 (`ENROL,U01,OK`), D5 (`GRANT,U01,OK`, `RELOCK` 5000 ms), D6 (`BAD_PIN`), unknown card (`UID:53BD`), D9 (`ALARM` exactly **15000 ms** after open), D10 (`ALARM,-,CLEAR` + `RELOCK`) |
| `20261226-022643` | `hw-debug` | 434.8 s | 30 / 0 | D3 (`BOOT,-,POR` → `STORE,-,PAGE_B`), FR-13 (`VLOW,-,3.53V` on power cut), D7 (`LOCKOUT` `82120→112120 ms` = **30000 ms**), D8 (exit breaks lockout), D11 (`NAK,NOT_ADMIN` & `ACK,LIST,2,U00,U01`), D12 (`CMD,HANG` → `ACK,HANG` → `BOOT,-,IWDG` in **1.06 s** + `STORE,-,PAGE_B`) |
| `20261226-024638_T-2` | `hw-keylog` | 603.2 s | 160 / 0 | **D16 / T-2:** 16 keys × 10 presses = **160 / 160** exact `KEY` frames, 0 doubles, 0 misses |
| **Aggregate (17 runs)** | All | — | **787 / 0** | **100% CRC-8 pass rate, 0 malformed lines, 0 PIN-like fields (NFR-8 / T-21)** |

### 6.2 Requirement-by-Requirement Bench Status (Proposal `FR-1..13`, `NFR-1..9`)

| Req | Description | Proposal Target | Bench Measured Result | Status |
|---|---|---|---|---|
| **FR-1** | MIFARE card UID read | < 200 ms, 4/7-byte UID | 4-byte UID read in **2.91–3.85 ms** (`read_us=2909, 3846`, `ver 0x82`); 7-byte & range series (C11/C13) not tested on bench | **Pass (4-byte bench)** |
| **FR-2** | 4×4 keypad scan & debounce | 10 ms scan, 0 doubles | **160 / 160** keys (`16 × 10`), 0 doubles, 0 misses (`20261226-024638_T-2`) | **Pass (Bench)** |
| **FR-3** | Two-factor card + 4-digit PIN | Reject wrong PIN / unknown card | `GRANT,U01,OK`, `DENY,U01,BAD_PIN`, `DENY,UID:53BD,UNKNOWN_CARD` verified (`20261226-021149`) | **Pass (Bench)** |
| **FR-4** | Servo lock + auto-relock | Relock 5 s after door closed; never while open | Exact **5000 ms** relock (`333088→338088 ms`); stayed open while door open (`20261226-021149`) | **Pass (Bench)** |
| **FR-5** | 3-attempt lockout | 30 s ±0.5 s lockout | `82120→112120 ms` = **30.000 s** exact (`20261226-022643`) | **Pass (Bench)** |
| **FR-6** | OLED UI & masked PIN | `*` only, blank after 30 s idle | `DUALKEY / READY / 5V 5.15V`, `*` only (never digits), blanks at 30 s and wakes on key | **Pass (Bench)** |
| **FR-7** | Audio & LED feedback | 2 kHz grant, 1 kHz deny, 4 kHz alarm, red/green LEDs | Distinct tones + red/green LEDs verified by ear/eye; exact Hz not measured (no LA) | **Pass (Functional)** |
| **FR-8** | Persistent flash user store (CRC-32) | Survives power cycle | `BOOT,-,POR` → `STORE,-,PAGE_B`, `U00` & `U01` retained across power cuts (`20261226-022643`) | **Pass (Bench)** |
| **FR-9** | Admin enrolment (keypad + UART) | Add/delete users, `U00` master | Keypad `ENROL,U00/U01`, `DELETE`, UART `CMD,LIST` (`ACK,LIST,2,U00,U01`) & `NAK,NOT_ADMIN` verified | **Pass (Bench)** |
| **FR-10** | UART logging + CRC-8 | 115200 8N1, valid CRC-8 | **787 / 787 frames CRC-8 valid**, 0 bad CRC, 0 malformed lines across 17 runs | **Pass (Bench)** |
| **FR-11** | Exit button override | Unlocks from any state incl. LOCKOUT | `LOCKOUT,U01,END` + `EXIT,-,OK` + servo unlock during active lockout (`20261226-022643`) | **Pass (Bench)** |
| **FR-12** | Door-held-open alarm | Alarm after 15 s, clears on close | Exact **15.000 s** (`204950→219950 ms` and `347458→362458 ms`), `ALARM,-,CLEAR` on close (`20261226-021149`) | **Pass (Bench)** |
| **FR-13** | 5V supply monitor | Warn < 4.5 V | Measured `5.16 V` normal, `3.33 V` on AMS1117 test; `VLOW,-,3.53V` triggered on power drop (`20261226-022643`) | **Pass (Bench)** |
| **NFR-1/2** | End-to-end / exit latency | < 100 ms / < 60 ms | Perceptually instant on bench; exact sub-ms latency not measured (no LA; Wokwi sim: 10.8 ms) | **Not measured (no LA)** |
| **NFR-6** | Hardware IWDG watchdog | Reset in ~1.0 s on hang | `CMD,HANG` → `BOOT,-,IWDG` in **1.06 s** (`310.969→312.028 s`, `20261226-022643`); 0 spurious resets | **Pass (Bench)** |
| **NFR-7** | Locked after any reset | Locked within 1 s | Servo visibly moves to lock position immediately on power-on and reset; first pulse width not LA-measured | **Pass (Visual)** |
| **NFR-8** | No plaintext PIN leak | 0 PINs on OLED or UART | **0 PIN-like fields** across all 787 logged frames (`T-21`); OLED shows `*` only | **Pass (Bench)** |
| **NFR-9** | Memory budget | ≤ 48 KB flash, ≤ 16 KB RAM | `hw-debug`: **26,176 B** flash, **7,824 B** RAM (incl. 2 KB stack); `hw-release`: **22,432 B** flash (build-enforced); runtime `g_stack_used` not read via debugger | **Pass (Static build)** |
| **T-16** | Current consumption (§4.4) | Avg ~70 mA, peak ~675 mA | **Not measured** (no multimeter); supply stayed stable at `5.16–5.17 V` during servo motion | **Not measured (no DMM)** |

---

## 7. Action Items Remaining for Final Report & Demo (Demir + Claude)

1. **Prototype Photo (§4.2):** Copy the working breadboard photo (`IMG_0789` showing `DUALKEY / READY / 5V 5.15V`, red LED, RC522, servo, keypad) into `docs/figures/` as JPG/PNG for `DualKey_Report.tex`.
2. **Final Cost Table (§7):** Provide actual TL purchase totals for the components so Claude can fill Template §7.
3. **Checklists & `STATUS.md`:** Use Section 6 above to populate the `Measured` / `Result` columns of `docs/bringup/step-b-checklist.md`, `step-c-checklist.md`, and `step-d-checklist.md` (keeping DMM/LA rows explicitly marked *N/A — no instrument*).
4. **Demo Video (2–3 min, due 03.01.2027):** Film a 2–3 min walkthrough showing: boot (`DUALKEY`), valid card+PIN (`GRANT` + servo + 5 s `RELOCK`), wrong PIN ×3 (`LOCKOUT`), exit button breaking lockout, door-open 15 s `ALARM` + close clear, and live PC logger screen.
5. **Presentation (30.12.2026) & Upload (03.01.2027):** Export `EEE461_Report_Cucu.pdf` (5–8 pages, IEEE refs) and `EEE461_Slides_Cucu.pdf`.
