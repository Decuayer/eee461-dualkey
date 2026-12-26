# Step C – device bring-up checklist (run by Demir on the bench)

Build: `cd firmware && cmake --preset hw-demo && cmake --build --preset hw-demo`, flash
`firmware/build/hw-demo/dualkey.elf`. Logger: `cd tools/logger && python3 dualkey_logger.py -p PORT -t T-1 -n "step C bring-up" -d 300`.
For T-3/T-7/T-15 probes rebuild with `cmake --preset hw-demo -DDUALKEY_TESTPIN=T7` (or T15).
Fill in "Measured"; Claude does not mark PASS.

Filled in on 26.12.2026 from [bench-bringup-handoff.md](bench-bringup-handoff.md) and the logs in
`docs/evidence/bench-logs/` (folder names in backticks). No multimeter (DMM) and no logic analyzer (LA) was
available. Sim and host values are quoted only as such; they are not bench results.

| # | Check | How | Expected | Measured |
|---|---|---|---|---|
| C1 | Boot lines | logger | `RC522 version 0x91` or `0x92` (clone: `0x88`/`0xB2`/`0x12` – tell Claude), no `OLED not found` | `RC522 version 0x82` (not in the expected list; reader works), no `OLED not found` (`20261223-032439`) |
| C2 | OLED boot screen | eye | `DUALKEY` (large), `READY`, `_ _ _ _`, after ≤ 1 s `5V x.xxV` at the bottom; no garbage, not mirrored/upside down | `DUALKEY` / `READY` / `5V 5.15V`, clean (photo `docs/figures/prototype.jpg`) |
| C3 | Key beep | press any key | one 2 kHz 100 ms beep per press, none on release | Beep on key press, by ear. Tone and length not measured (no LA) |
| C4 | Masked PIN field | press 1, 2, 3, 4, 5 | `* _ _ _` … `* * * *`, then `* _ _ _`; `*` or `#` → `_ _ _ _`; **no digit ever visible** | Only `*` shown, never a digit; `*` clears the field (by eye) |
| C5 | All 16 keys alive | press each key once, watch beep | 16 beeps; A–D beep but do not change the field | All 16 keys work (see D16); `A`–`D` beep and do not change the field |
| C6 | No double keys (T-2 partial) | press one key 20× at ~5/s | 20 beeps, field steps exactly once per press | Covered by D16: 160/160 `KEY`, 0 doubles, at about 2.3 presses/s, not 5/s |
| C7 | Hold | hold a key 3 s | exactly one beep | Not recorded on bench. Sim: one `KEY` for a 3 s hold (before the time fix) |
| C8 | Scan ISR time | LA on PB3 with `-DDUALKEY_TESTPIN=T3` | toggle every 10.0 ms ±0.1 ms (scan must not disturb it) | Not measured on bench (no LA). Sim: 10.0 ms ±0.02 with scanning (before the time fix) |
| C9 | T-7 latency | `-DDUALKEY_TESTPIN=T7`, LA on PB3 | high pulse from key accept to last OLED byte: < 100 ms (expect ~3–6 ms); write down min/max over 10 presses | Not measured on bench (no LA). No valid sim value either: Wokwi clocks I2C at about 96 kHz |
| C10 | Card read, 4-byte | tap a MIFARE Classic card | beep, OLED `CARD UID:xxxx`, logger `CARD UID:xxxx len=4 read_us=N` with N < 200000 | `CARD UID:BAD2 len=4 read_us=3846` and `read_us=2909` (`20261223-032439`), 2 reads of one card |
| C11 | Card read, 7-byte | tap an Ultralight/NTAG if available | `len=7` | Not tested on bench (no 7-byte card). Host test passes |
| C12 | Same card held | leave card on reader 10 s | exactly one read; taking it away and back after > 2 s reads again | Not recorded on bench. Sim: held 10 s → 1 read; read again after 2.5 s away (before the time fix) |
| C13 | Range (T-1 partial) | card at 0, 1, 2, 3 cm, 5 taps each | reads at every distance up to 3 cm; note the max distance | Not measured on bench; RF is not simulated |
| C14 | Without reader / OLED | unplug the module, reset | boot continues (`RC522 not found` / `OLED not found`), no IWDG reset loop | `RC522 not found` / `OLED not found` logged with the modules not yet wired, boot continues, no IWDG reset (`20261217-035820`) |
| C15 | Loop health | run 5 min with taps and keys | no second BOOT frame, heartbeat steady | hw-debug ran 385 s with taps and keys, one BOOT frame only, no reset (`20261226-021149`) |
