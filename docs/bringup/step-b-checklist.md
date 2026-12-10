# Step B – hardware bring-up checklist (run by Demir on the bench)

Build: `cd firmware && cmake --preset hw-demo && cmake --build --preset hw-demo`
Flash `firmware/build/hw-demo/dualkey.elf` with ST-LINK (CubeIDE / CubeProgrammer).
Logger: `cd tools/logger && python3 dualkey_logger.py -p PORT -t T-3 -n "step B bring-up" -d 120`
Write every measured value into the "Measured" column and send it back; Claude does not mark PASS.

| # | Check | How | Expected | Measured |
|---|---|---|---|---|
| B1 | Boot text + frame | logger | `DualKey fw 0.1.0 (hw)`, `$EVT,<t>,BOOT,-,POR*CC` after power-on, `PIN` after reset button; CRC ok | |
| B2 | CRC unit self-test | logger | `CRC unit OK` | |
| B3 | Clock / UART | logger | no garbage characters (a wrong clock garbles 115200 baud) | |
| B4 | Heartbeat | eye | PC13 LED toggles every 0.5 s | |
| B5 | T-3 tick | LA on PB3 | square wave, each level 10.0 ms ±0.1 ms (period 20.0 ms) | |
| B6 | Servo locked at boot (NFR-7, T-20) | LA on PA8, trigger on power-on | first pulse within 1 s of power, width 600 µs ±10 µs, period 20.0 ms, no shorter pulse before it; 5 V level (pull-up) | |
| B7 | Exit → unlock (T-12 path) | press exit button; LA on PA0 + PA8 | `$EVT,..,EXIT,-,OK`, pulse becomes 1500 µs ±10 µs, PA0 edge → first 1500 µs pulse < 60 ms; green LED on, red off; 2 short 2 kHz beeps | |
| B8 | Relock | wait | `RELOCK,-,OK` 5.0 s after the press (bring-up rule), pulse back to 600 µs, red LED on | |
| B9 | Exit bounce | press 10× quickly | one EXIT per press (no doubles closer than 30 ms) | |
| B10 | Door reed | move magnet away / back | `DOOR,-,OPEN` / `DOOR,-,CLOSED`, last frame matches the real state | |
| B11 | Buzzer frequency (T-8 partial) | LA on PA2 during the grant beep | 2.000 kHz ±2 %, each burst 100 ms ±5 ms, 50 ms gap | |
| B12 | Buzzer idle current | DMM in series with the 5 V buzzer supply, idle | ≈ 0 mA (bare buzzer on a BC547, PA2 low = off). If tens of mA: transistor wired wrong or PA2 not low → unplug and check. Also write down the current during a tone: must stay < 100 mA (BC547 limit) | |
| B13 | ADC (T-14 path) | bench supply 5.0 V then 4.5 V; logger | `5V 5.00V` ±0.05 V, `5V 4.50V` ±0.1 V; compare with DMM on the 5 V rail | |
| B14 | IWDG not tripping | leave running 2 min | no second BOOT frame | |
| B15 | Debugger halt | pause in CubeIDE for 5 s, resume | no IWDG reset (DBG_IWDG_STOP) | |
| B16 | Reset cause | press NRST / power-cycle | BOOT result `PIN` / `POR` | |
