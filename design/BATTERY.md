# kaia — power budget and battery life (v1.0 study)

**Status:** design study for lead review, 23 December 2026. No battery, charger, sleep mode or playback hardware exists yet; none of the numbers below are measured on kaia. This document does not approve a battery, charger, protection circuit or energising any build. Electrical, charging, protection and thermal items need qualified review. The recommended cell is a class, not an approved purchase.

**Evidence labels:** `[S]` Sourced (datasheet/manufacturer reference at end), `[A]` Assumed (consequence and next check given), `[C]` Calculated from labelled inputs, `[M]` Measured. Repository check: `design/HARDWARE.md`, `design/SOURCES.md` and `firmware/kaia/` contain **no measured current, power or runtime numbers** [M: absence of data]. The only measurements in `SOURCES.md` are pin orders read from photos. Firmware has no deep sleep, display power-save, battery monitor or playback code yet (grep of `firmware/kaia`).

**Headline:** Under the target workload (20 commands + 5 min playback/day) and clean deep sleep, the daily energy is only **≈27 mAh/day** (average 1.1 mA from the cell), so energy is not the limit: 3–5 days needs only ≈127–169 mAh nameplate (§4). **Peak current sets the minimum cell.** Under the strict acceptance rule (worst-case peak ≤80 % of the cell's continuous discharge rating), the smallest cell that passes is a **600 mAh 2C protected pouch (THOR-503040 class, 1200 mA continuous)** — and it passes **only in Architecture A** (805 mA = 67 % of rating; Architecture B 1010 mA = 84 % fails). Fallback that passes both architectures: **800 mAh 2C (KBT-702250PL, 1600 mA)**. At 600 mAh the target day lasts **≈17.8 days** and a heavy day **≈5.5 days** — well beyond the 3–5 day target. The target is easy on energy but **fails on peak current with 300–500 mAh 1C cells** and **fails on standby overhead if the DevKit's regulator/USB bridge/LED stay powered**.

---

## 0. Smallest battery that works (decision to review)

**Acceptance rule [C]:** worst-case cell-side peak at 3.0 V ≤ **80 %** of the cell's rated continuous discharge current. Peaks from §1.5: **805 mA (Architecture A)**, **1010 mA (Architecture B)**. Required continuous rating = peak ÷ 0.8 = **≥1006 mA (A)** / **≥1263 mA (B)**.

| Cell (all fit the 80×62 mm board; enclosure/Z-stack fit unverified [A]) | Rated cont. [S] | 80 % limit | Size / mass | Protection, NTC | A: 805 mA | B: 1010 mA | Target / heavy days [C] |
|---|---:|---:|---|---|---|---|---:|
| 350 mAh 1.5C | 525 mA | 420 mA | — | — | Fail (153 %) | Fail (192 %) | 10.4 / 3.2 |
| 400 mAh 1.5C — Adafruit #3898 / PKCELL LP801735 | 600 mA | 480 mA | 36×17×7.8 mm, 8.2 g | PCM, **no NTC** | Fail (134 %) | Fail (168 %) | 11.9 / 3.7 |
| 500 mAh 1C — PKCELL LP503035 / Adafruit #1578 | 500 mA | 400 mA | — | PCM | Fail (161 %) | Fail (202 %) | 14.8 / 4.6 |
| 600 mAh 1C — Jauch LP503040JH+PCM | 600 mA | 480 mA | — | PCM | Fail (134 %) | Fail (168 %) | 17.8 / 5.5 |
| **600 mAh 2C — THOR-503040** (recommended, A only) | **1200 mA** \* | **960 mA** | 5×30×40 mm bare, ≈42 mm with PCM, ~13 g | PCM std, NTC optional, MOQ 10 | **Pass (67 %, 155 mA under limit)** | **Fail (84 %)** | **17.8 / 5.5** |
| **800 mAh 2C — KBT-702250PL** (fallback) | **1600 mA** | **1280 mA** | 22×50×7 mm, 15 g | Protected, 2-pin 2.54 JST | **Pass (50 %, 475 mA under limit)** | **Pass (63 %, 270 mA under limit)** | **23.7 / 7.3** |
| 1000 mAh 1C — TinyCircuits ASR00012 | 1000 mA | 800 mA | — | — | Fail (80.5 %, 5 mA over) | Fail (101 %) | 29.6 / 9.1 |
| 2000 mAh 1C — PKCELL LP-803860 | 2000 mA | 1600 mA | — | PCM | Pass (40 %) | Pass (51 %) | 59.3 / 18.3 |

\* **Unresolved rate conflict:** the THOR datasheet lists **2 C (1200 mA)** max continuous discharge, while the THOR product-page table lists **600 mA (1 C), "model-specific"**. With 600 mA the pack **fails** (805 mA = 134 %). Get the vendor's written rating for the ordered PCM before approving [S conflict].

- **Recommendation (minimum):** **600 mAh 2C protected 1S LiPo in Architecture A** — 1S → low-Iq 3.3 V buck-boost → ESP32/OLED/mic; EN-gated 5 V boost → MAX98357A only; DevKit 5 V/USB bridge out of the sleep path. Pragmatic same-footprint option if the 2 C rating is not confirmed: **800 mAh 2C (KBT-702250PL)**, which passes both architectures and is single-unit retail, at the cost of 22×50×7 mm and 15 g.
- **Why smaller fails:** 350/400/500/600 mAh at 1 C and 400 mAh at 1.5 C cannot supply the 805 mA simultaneous peak (Wi-Fi TX + OLED max + 1 W audio) inside the 80 % rule. 300 mAh fails even the Wi-Fi-only peak (379 mA A / 584 mA B). A 500 mAh **2C** cell would be 805/1000 = **80.5 %** — just outside the rule — and common 500 mAh packs are 1 C. A 1000 mAh 1 C cell is also 80.5 % in Architecture A, so it does not pass either.
- **Architecture dependency [C]:** the 600 mAh recommendation assumes Architecture A. In Architecture B the 5 V boost feeds the DevKit VIN and the peak is 1010 mA; 600 mAh 2C is 84 % and fails, so use the 800 mAh 2C fallback there. The other v1.0 items — DevKit sleep overhead, MAX98357A SD shutdown, OLED sleep, mic BCLK pull-down and Talk/Previous on non-RTC pins (§4) — are **still required and unsolved**; this cell choice does not fix them.
- Charger class: power-path charger (MCP73871 or BQ24074 class; an Adafruit BQ24074 USB-C breakout was located, product ID pending) with USB-C 5.1 kΩ Rd, single PCM, 0.5 C ≈ 300 mA charge for 600 mAh. Discrete alternative: TP4056 + load-share. All **candidate, not approved** (§5).

---

## 1. Load and current-draw table

Two supply architectures are compared, because the baseline ESP32 DevKit V1 cannot deep-sleep at microamp level as shipped:

- **Architecture A — proposed low-power supply.** 1S LiPo → 3.3 V buck-boost (η = 0.85) → ESP32 `3V3`, OLED, mic; dev-board 5 V/AMS1117 and USB bridge not in the sleep path (bare ESP32-WROOM-32 module preferred, or verified 3V3 feed with 5 V removed). 1S LiPo → EN-gated 5 V boost (η = 0.85) → MAX98357A only.
- **Architecture B — minimal change from today.** 1S LiPo → 5 V boost (η = 0.85) → DevKit `VIN` → AMS1117 (3.3 V, Iq 5 mA) and MAX98357A `Vin`. Sleep overhead includes the board's LDO, power LED and CP2102 leakage.

Nominal cell voltage 3.7 V; worst-case end-of-discharge 3.0 V for peak calculations.

### 1.1 Sourced component currents

| Block | Rail | Condition | Value | Evidence |
|---|---|---|---|---|
| ESP32 Wi-Fi TX, 802.11b, 1 Mbps, +19.5 dBm | 3.3 V | 50 % duty; chip only | **240 mA typ** | [S] Espressif *ESP32 Series Datasheet* v4.7, Table 5-4 |
| ESP32 Wi-Fi TX, 802.11g 54 Mbps (+16 dBm) / 11n MCS7 (+14 dBm) | 3.3 V | 50 % duty | 190 / 180 mA typ | [S] same, Table 5-4 |
| ESP32 Wi-Fi RX | 3.3 V | — | **95–100 mA typ** | [S] same, Table 5-4 |
| ESP32 modem-sleep, CPU on, radio off | 3.3 V | 240 / 160 / 80 MHz | 30–68 / 27–44 / **20–31 mA** | [S] same, Table 4-2 |
| ESP32 light-sleep | 3.3 V | CPU paused | 0.8 mA | [S] same, Table 4-2 |
| ESP32 deep-sleep | 3.3 V | RTC timer + RTC memory; ULP off | **10 µA** | [S] same, Table 4-2 |
| ESP32 supply requirement | 3.3 V | single supply recommendation | **≥500 mA** | [S] Espressif *ESP32 Hardware Design Guidelines*, Schematic Checklist → Power Supply |
| SSD1309 2.42" module (MSP242X) | 3.3/5 V | working; max | **52 mA max, 0.26 W max** | [S] LCDWiki MSP242X product page (Electrical Parameters) |
| SSD1309 display sleep | logic + panel | display off, no panel load | IDD,SLEEP 5 µA max; ICC,SLEEP 10 µA max | [S] Solomon Systech *SSD1309* datasheet, DC characteristics |
| SPH0645LM4H microphone | 3.3 V | normal, clock >1 MHz | **600 µA typ** | [S] Knowles SPH0645LM4H-1 Rev A / SPH0645LM4H-B Rev B datasheet |
| SPH0645LM4H sleep | 3.3 V | clock <1 kHz or stopped | **3 µA typ / 10 µA max** (Rev A); 10 µA typ (Rev B) | [S] same |
| MAX98357A quiescent | 2.5–5.5 V | no signal; VDD = 3.7 V | **2.4 mA typ** (2.75–3.35 mA at 25 °C, 5 V conditions) | [S] Analog Devices MAX98357A/B datasheet Rev 16, Electrical Characteristics |
| MAX98357A shutdown / standby | — | SD_MODE = 0 V / 1.8 V, no BCLK | **0.6 µA typ** / 340 µA typ | [S] same |
| MAX98357A efficiency | 5 V | 8 Ω, 1 W, THD+N 10 %, 1 kHz | **92 %** | [S] same |
| MAX98357A output cap. | 5 V | 8 Ω, 10 % distortion | 1.8 W (above the 1 W speaker rating — review open) | [S] Adafruit #3006 page; `design/SOURCES.md` |
| AMS1117-3.3 | 5 V in | Iq; dropout at 800 mA | **5 mA typ / 10–11 mA max**; 1.1 V typ / 1.3 V max | [S] AMS1117 datasheet, Electrical Characteristics |
| CP2102 USB-UART | 5 V/3.3 V | normal; suspended | 20 mA typ / 26 mA max; 80 µA typ / 100 µA max | [S] Silicon Labs CP2102 datasheet, Global DC Electrical Characteristics |
| THOR-503040 600 mAh 1S LiPo | — | 25 °C | max continuous **2 C (1200 mA)** per datasheet (product page says 1 C / 600 mA — conflict); std charge 0.2 C (120 mA), max charge 1 C (600 mA), cutoff 3.0 V | [S] THOR datasheet/product page |
| KBT-702250PL 800 mAh 1S LiPo, protected | — | — | **2 C (1600 mA)** | [S] prior study; listing URL pending |
| Rejected cells: LP801735 400 mAh / LP503035 500 mAh / ASR00012 1000 mAh | — | — | 1.5 C (600 mA) / 1 C (500 mA) / 1 C (1000 mA) | [S] Adafruit/TinyCircuits listings |
| 1S LiPo max continuous discharge (example 2000 mAh pack) | — | 25 °C | **1 C (2000 mA)**; 18650 2200 mAh example 2 C | [S] PKCELL LP-803860 2000 mAh PCM specification (Adafruit 2011 datasheet); PKCELL 2200 mAh ICR18650 spec |
| TP4056 linear charger | 5 V in | 1 A CC/CV, 4.2 V ±1 %; battery drain with input absent | up to 1 A; <2 µA | [S] TP4056 datasheet; no system load-sharing/power-path function |

### 1.2 Assumed loads and timings (all need measurement)

| Item | Value | Label | If wrong | Next check |
|---|---:|---|---|---|
| ESP32 active, radio off, CPU 240 MHz + peripherals | 45 mA @ 3.3 V | [A] | ±20 mA shifts command energy <15 %; negligible against sleep overhead | Current probe during record/display |
| OLED typical content (mostly black UI) | 25 mA @ 3.3 V | [A] | Module max is 52 mA; each +25 mA adds ≈26 mA cell-side while lit | Measure panel at 3.3 V with reply/listening screens |
| Wi-Fi connect + DHCP per command wake | 2 s @ 150 mA avg @ 3.3 V | [A] | 2× longer → +0.13 mAh/command (negligible) | Time and average current from wake to `WL_CONNECTED` |
| Command timeline (next table) | 26 s total | [A] | 2× longer → target day still <40 mAh | Log firmware timestamps over 20 commands |
| Playback electrical average into 8 Ω speaker | 0.15 W | [A] | 2× louder → playback 20 → 34 mAh/day; still not limiting | Measure 5 V rail current over a typical TTS reply |
| Conversion η: buck-boost and 5 V boost | 0.85 | [A] | 0.75 raises all cell-side currents 13 % | Measure input/output power at 3.0–4.2 V |
| Deep-sleep battery-side load (Arch. A): 10 µA ESP32 + 5 µA OLED + 10 µA mic + 25 µA buck Iq + 4 µA monitor divider | 0.056 mA | [A] | Each 1 mA sleep adds 24 mAh/day → on 600 mAh (480 usable), target-day life drops from ~18 to ~10 | µA-capable meter in deep sleep |
| Cell self-discharge + PCM quiescent | 1 mAh/day (≈3 %/month at 1000 mAh) | [A] | 2× → +1 mAh/day (4 % of target day) | 30-day open-circuit voltage log |
| Idle connected, screen off, sleep disabled: ESP32 with Wi-Fi modem-sleep, CPU 80 MHz idle | 30 mA @ 3.3 V | [A] | Datasheet band 20–68 mA; power-save off can reach ~70–100 mA, shortening case (c) by 1.6–2.2× | Measure average over 10 min connected |
| Wi-Fi streaming audio (ESP32 RX + I2S TX), OLED off | 80 mA @ 3.3 V | [A] | RX datasheet 95–100 mA; +20 mA is +5 % playback | Measure during TTS stream |

### 1.3 Command timeline assumed for the v1.0 model

| Phase | Time | 3.3 V rail current | Charge @ 3.3 V |
|---|---:|---:|---:|
| Wake + Wi-Fi connect (per-command reconnect) | 2 s | 175 mA (150 + OLED 25) | 0.097 mAh |
| Listen/record, OLED UI, mic active | 3 s | 70.6 mA (45 + 25 + 0.6) | 0.059 mAh |
| Upload PCM to Whisper + transcript | 3 s | 155 mA (130 + 25) | 0.129 mAh |
| Agent HTTP request / reply wait | 3 s | 145 mA (120 + 25) | 0.121 mAh |
| Reply held on screen (firmware `kMessageHoldMs` = 15 s) | 15 s | 55 mA (30 + 25) | 0.229 mAh |
| **Total per command** | **26 s** | — | **0.635 mAh @ 3.3 V → 0.667 mAh at cell** [C; η 0.85, 3.7 V] |

### 1.4 Operating-mode table (Architecture A, cell-side)

| Mode | 3.3 V rail | 5 V rail | Cell current @ 3.7 V | Cell mAh/day | Evidence |
|---|---:|---:|---:|---:|---|
| Deep sleep, Wi-Fi off, OLED/mic asleep, buck Iq | 0.025 mA | 0 | **0.056 mA** | 1.3 | [C] from 1.1–1.2 |
| Light sleep, Wi-Fi off (reference only) | 0.8 mA + 0.015 | 0 | 0.88 mA | 21.2 | [C] |
| Idle connected, screen off, sleep disabled | 30 mA | 0 | **31.5 mA** | **756** | [C] from 1.2 |
| Idle connected, OLED animation on (10 Hz redraw) | 55 mA | 0 | 57.7 mA | 1386 | [C] |
| Command average (26 s window) | — | — | 92 mA avg | — | [C] |
| Playback average (stream + amp, 0.15 W audio) | 80 mA | 32.6 mA | **136 mA** | 11.3 per 5 min | [C] |
| Button pressed (internal pull-up, Talk/Prev) | 73 µA | — | — | negligible | [C] 3.3 V / 45 kΩ |
| MAX98357A left in quiescent (SD open, no audio) | — | 2.4 mA | 3.8 mA | **91.6** | [C] — larger than the entire target workload |
| OLED lit, typical / max (cell-side equivalent) | 25 / 52 mA | — | 26 / 55 mA | — | [C] |

### 1.5 Peak-current allocation (worst case)

| Event | 3.3 V rail / 5 V rail | Arch. A cell @ 3.7 V | Arch. A cell @ 3.0 V | Arch. B cell @ 3.7 V | Arch. B cell @ 3.0 V |
|---|---|---:|---:|---:|---:|
| Wi-Fi TX 240 mA + OLED max 52 mA + mic | 293 mA @ 3.3 V | 307 mA | **379 mA** | 473 mA | **584 mA** |
| Same, OLED typical 25 mA | 266 mA @ 3.3 V | 279 mA | 344 mA | 429 mA | 529 mA |
| Amp 1 W audio peak (92 % eff.) | 217 mA @ 5 V | 346 mA | **426 mA** | 346 mA | 426 mA |
| **Simultaneous max: Wi-Fi TX + OLED max + 1 W audio** | 293 mA @ 3.3 V + 217 mA @ 5 V | **653 mA** | **805 mA** | **819 mA** | **1010 mA** |
| Espressif 500 mA @ 3.3 V supply guideline (no amp) | 500 mA @ 3.3 V | 536 mA | 661 mA | 803 mA | 991 mA |

Architecture B's 5 V boost must supply 515 mA at 5 V in the simultaneous case, i.e. ≈1.0 A from the cell at 3.0 V. Architecture A needs ≈0.81 A. These are [C] from the sourced currents and assumed η; transient peaks above the 240 mA datasheet figure are possible and the converter/cell must be verified on a scope.

---

## 2. Duty-cycle model for the v1.0 target

Target: **20 short commands + 5 minutes of playback per day, rest asleep** (PRODUCT.md v1.0). Assumes Architecture A, Wi-Fi **off** in deep sleep and reconnected per command, OLED off after the reply, amp shut down, mic clock stopped.

| Daily component | Arithmetic | Cell mAh/day | Avg mA |
|---|---:|---:|---:|
| 20 commands | 20 × 0.667 mAh | 13.3 | 0.56 |
| 5 min playback | 135.8 mA × (5/60) h | 11.3 | 0.47 |
| Deep sleep | 0.056 mA × 23.6 h | 1.3 | 0.06 |
| Self-discharge + PCM quiescent | 1.0 mAh/day | 1.0 | 0.04 |
| **Total (a) target day** | 0.8 × C ÷ 27.0 | **27.0** | **1.12** |
| **Total (b) heavy day: 60 commands + 20 min playback** | 60 × 0.667 + 135.8 × 20/60 + 1.3 + 1.0 | **87.6** | **3.65** |
| **Total (c) always-on connected idle, screen off, sleep disabled** | 31.5 mA × 24 h + 1.0 | **757** | **31.5** |

Target-day energy is 27 mAh × 3.7 V ≈ **0.10 Wh/day**. The 15 s reply hold alone is 36 % of command energy; the 5 min playback is 42 % of the day. Command count and playback duration are second-order compared with standby.

**Usable capacity = 80 % of nameplate, days = 0.8 × C ÷ daily mAh [C]:**
- **600 mAh (480 usable):** (a) **17.8 days**, (b) **5.5 days**, (c) 0.6 days.
- **800 mAh (640 usable):** (a) **23.7 days**, (b) **7.3 days**, (c) 0.9 days.
- Reference: 2000 mAh (1600 usable): (a) 59.3 days, (b) 18.3 days, (c) 2.1 days.

The 600 mAh cell exceeds the 3–5 day target by roughly 3.5× on the target day and still covers it on the heavy day.

**Sleep-current sensitivity (target workload, excluding sleep): 25.7 mAh/day**

| Sleep current (cell-side) | 500 mAh days | 600 mAh days | 800 mAh days | 1000 mAh days | 2000 mAh days |
|---:|---:|---:|---:|---:|---:|
| 0.05 mA | 15.5 | 18.6 | 24.9 | 31.1 | 62.1 |
| 1 mA | 15.0 | 18.0 | 24.0 | 30.0 | 59.9 |
| 3 mA | 13.9 | 16.7 | 22.3 | 27.9 | 55.7 |
| 5 mA | 13.0 | 15.6 | 20.8 | 26.1 | 52.1 |
| 10 mA | 11.2 | 13.4 | 17.9 | 22.4 | 44.8 |
| 15 mA | 9.8 | 11.8 | 15.7 | 19.7 | 39.3 |
| 20 mA | 8.8 | 10.5 | 14.0 | 17.5 | 35.0 |
| 30 mA | 7.2 | 8.6 | 11.5 | 14.4 | 28.7 |

**DevKit-as-is deep sleep (Architecture B, target workload with 25.6 mAh/day active + self-discharge).** The board adds AMS1117 Iq 5 mA at 5 V, the power LED (~0.7 mA) and an unknown CP2102 3.3 V-rail drain (board schematic ties CP2102 VDD to the 3.3 V rail; USB VBUS absent). LDO input current equals its output current, so 3.3 V loads are charged at 5 V. Assumed cell-side sleep overhead 9.3–40.9 mA depending on CP2102 behaviour (add 3.8 mA if the amp's SD is left open):

| CP2102 current assumption | Cell-side sleep | Daily total | 500 mAh | 600 mAh | 800 mAh | 1000 mAh | 1500 mAh | 2000 mAh | 3000 mAh |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 0.1 mA (near suspended) | 9.3 mA | 248 mAh | 1.6 d | 1.9 d | 2.6 d | 3.2 d | 4.8 d | 6.5 d | 9.7 d |
| 0.8 mA (forum leakage estimate) | 10.4 mA | 275 mAh | 1.5 d | 1.7 d | 2.3 d | 2.9 d | 4.4 d | 5.8 d | 8.7 d |
| 2 mA | 12.3 mA | 320 mAh | 1.2 d | 1.5 d | 2.0 d | 2.5 d | 3.8 d | 5.0 d | 7.5 d |
| 20 mA (CP2102 fully awake) | 40.9 mA | 1007 mAh | 0.4 d | 0.5 d | 0.6 d | 0.8 d | 1.2 d | 1.6 d | 2.4 d |

This range is the single largest uncertainty. It decides whether the baseline board can hit 3–5 days at all, or must be modified.

---

## 3. Battery-life table across realistic cells

Single-cell Li-ion/LiPo, 3.7 V nominal, 4.2 V charge, 3.0 V cutoff; **usable capacity = 80 % of nameplate** (aging, temperature, cutoff, converter losses already in the daily model). Days = 0.8 × C ÷ daily mAh [C].

| Cell | Usable 80 % | Cont. rating | (a) Target: 27.0 mAh/day | (b) Heavy: 87.6 mAh/day | (c) Always-on idle: 757 mAh/day | Peak 805 mA (A) / 1010 mA (B) vs 80 % rule |
|---|---:|---:|---:|---:|---:|---|
| 300 mAh 1C | 240 mAh | 300 mA | **8.9 d** | 2.7 d | 0.3 d | **Fails** — below Wi-Fi-only peak too (379 mA A / 584 mA B) |
| 350 mAh 1.5C | 280 mAh | 525 mA | 10.4 d | 3.2 d | 0.4 d | **Fails** — 80 % limit 420 mA < 805/1010 mA |
| 400 mAh 1.5C | 320 mAh | 600 mA | 11.9 d | 3.7 d | 0.4 d | **Fails** — 80 % limit 480 mA < 805/1010 mA |
| 500 mAh 1C | 400 mAh | 500 mA | **14.8 d** | 4.6 d | 0.5 d | **Fails** — 80 % limit 400 mA. Even a 2 C 500 mAh (limit 800 mA) fails A by 5 mA (80.5 %) |
| 600 mAh 1C | 480 mAh | 600 mA | 17.8 d | 5.5 d | 0.6 d | **Fails** — 80 % limit 480 mA |
| **600 mAh 2C** | 480 mAh | 1200 mA | **17.8 d** | **5.5 d** | 0.6 d | **A: 805 mA = 67 % → passes** (limit 960 mA, 155 mA headroom); **B: 84 % → fails** |
| **800 mAh 2C** | 640 mAh | 1600 mA | **23.7 d** | **7.3 d** | 0.9 d | **Passes both** — A 50 %, B 63 % of rating |
| 1000 mAh 1C | 800 mAh | 1000 mA | 29.6 d | 9.1 d | 1.1 d | **Fails strict 80 % rule in A:** 805 mA = 80.5 % (limit 800 mA); B 1.01 C fails |
| 1500 mAh 1C | 1200 mAh | 1500 mA | 44.4 d | 13.7 d | 1.6 d | Passes both (A 54 %, B 67 %) |
| 2000 mAh 1C | 1600 mAh | 2000 mA | 59.3 d | 18.3 d | 2.1 d | Passes both (A 40 %, B 51 %) |
| 2500 mAh 1C | 2000 mAh | 2500 mA | 74.1 d | 22.8 d | 2.6 d | Passes both |
| 3000 mAh 1C | 2400 mAh | 3000 mA | 88.9 d | 27.4 d | 3.2 d | Passes both |

Notes:
- Case (c) has the screen off after 15 s; if the OLED animation stays on, daily drain is 1387 mAh → days: 0.2 / 0.3 / 0.5 / 0.8 / 1.1 / 1.4 / 1.7 for 300–3000 mAh. With Wi-Fi power-save disabled (≈70–100 mA at 3.3 V) case (c) is roughly another 2× shorter.
- Case (c) is not a "sleep" mode; it is the "sleep disabled, stay associated" failure case. It cannot reach 3–5 days until ≥3000 mAh and then only barely.
- **Can a 300–500 mAh cell supply Wi-Fi TX bursts?** Under the 80 % rule, no small 1 C cell does: 300 mAh (1 C = 300 mA) fails even Wi-Fi-only in A; 400 mAh 1.5 C and 500 mAh 1 C fail the combined peak. A 500 mAh **2C** cell (1000 mA continuous) would put 805 mA at 80.5 % — 5 mA outside the rule — and common 500 mAh packs are 1 C. A 1000 mAh 1 C cell is likewise 80.5 % in A. Any chosen pack also needs its PCM trip above the peak and a pulse test: small pouch cells have high internal resistance, so voltage sag under a 0.8 A pulse can cross 3.0 V early. The 600 mAh 2C THOR-503040's 2 C/1200 mA rating satisfies the rule in A only, subject to the datasheet-vs-product-page conflict noted in §0.
- Example pack evidence: PKCELL LP-803860 2000 mAh with PCM is rated 1 C5A maximum continuous discharge (2000 mA), standard charge 0.2 C, quick charge 1 C, cutoff 3.0 V [S]. PKCELL ICR18650 2200 mAh is rated 2 C (4400 mA) [S]. THOR-503040 is 600 mAh, bare cell 5×30×40 mm, ~13 g, PCM standard, NTC optional, MOQ 10 pcs samples; datasheet 2 C continuous / product page 1 C [S, conflict]. KBT-702250PL is 800 mAh 2C protected, 22×50×7 mm, 15 g, 2-pin 2.54 mm JST [S; URL pending].
- Temperature derating, cycle aging and protection-FET resistance are not modelled; they are covered by the 80 % usable allowance and the 80 % peak-rule margin checks.

---

## 4. What it takes to hit 3–5 days

**Energy-only minimum (Architecture A, clean deep sleep):** 5 days × 27 mAh = 135 mAh usable → **169 mAh nameplate** at 80 % (3 days → 127 mAh). This is far below any practical cell, so energy does not set the battery size.

**Peak-limited minimum with the 80 % rule [C]:**
- **Architecture A:** combined peak 805 mA at 3.0 V → continuous rating **≥1006 mA** needed. The smallest sourced cell that meets it is **600 mAh 2C (THOR-503040 class, 1200 mA)**: 805 mA is 67 % of rating, 155 mA under the 960 mA limit. Caveats: listing rate conflict (1200 mA datasheet vs 600 mA product page), MOQ 10 samples, NTC optional, finished pack dimensions pending.
- **Architecture B:** combined peak 1010 mA at 3.0 V → **≥1263 mA** needed. 600 mAh 2C fails (84 %); the smallest passing source found is **800 mAh 2C (KBT-702250PL, 1600 mA)** — 1010 mA is 63 % of rating, 270 mA under the 1280 mA limit. Single-unit retail.
- **Recommended design point: 600 mAh 2C protected 1S LiPo in Architecture A** — target day ≈17.8 d, heavy day ≈5.5 d. This absorbs large modelling error and still exceeds the 3–5 day target. **Fallback: 800 mAh 2C (KBT-702250PL)**, which does not depend on Architecture A, at ≈23.7 / 7.3 days.
- Either cell fails if sleep is disabled and Wi-Fi stays associated (case (c): 0.6–0.9 days). The cell choice **assumes Architecture A**, i.e. a clean 3.3 V low-Iq buck-boost with the DevKit 5 V/USB bridge out of the sleep path.

**Design levers in order of impact (all still required and unsolved, independent of cell choice):**
1. **Sleep supply overhead (largest).** The ESP32 chip deep-sleeps at 10 µA, but the DevKit's AMS1117 (5 mA Iq), LED and CP2102 keep drawing. Cell-side sleep of 0.056 mA (clean 3.3 V rail) vs 10 mA (DevKit best case) vs 30 mA (CP2102 awake) changes 2000 mAh target-day life from **59 d → 6.0 d → 2.1 d**. Either power the module's 3.3 V rail from a low-Iq buck-boost with the DevKit 5 V/USB bridge out of the sleep path, or cut the 5 V feed in sleep with a button-latched load switch (cold boot on wake). Verify no back-feed through the DevKit's AMS1117/CP2102 before using the 3V3 pin. **This is the Architecture A dependency of the 600 mAh cell.**
2. **Wi-Fi radio duty.** Radio off in deep sleep and reconnect per command costs 2 s/command; staying associated while idle costs 31.5 mA cell-side (756 mAh/day), ~28× the target workload. If instant-on is required, automatic modem-sleep/light-sleep with Wi-Fi power save (DTIM) is the intermediate option; it still adds ~20 mAh/day at 0.8 mA chip sleep plus beacon wake-ups and must be measured.
3. **OLED power.** Lit panel is ~25 mA typical / 52 mA max at 3.3 V (26–55 mA cell-side); display sleep is 5–10 µA. Firmware currently pushes full frames at 10 Hz when animating and `display.off()` only clears the frame buffer — it does not put SSD1309 into sleep. Send display-off/sleep and stop redraws before deep sleep; ensure the panel stays reset/off while ESP32 pins are high-Z.
4. **Amplifier shutdown.** With `SD` left open (as `SOURCES.md` plans), MAX98357A sits at 2.4 mA quiescent = 91.6 mAh/day cell-side, **3.4× the target workload**. Drive `SD_MODE` low from a GPIO (level/shift check against the 1 MΩ pull-up to Vin) or switch its supply; alternatively power the amp directly from the 1S cell (MAX98357A accepts 2.5–5.5 V), which removes the 5 V boost but reduces maximum output to ≈0.86 W at 3.7 V and ≈0.56 W at 3.0 V into 8 Ω (ideal bound at 10 % THD; the 1 W speaker output limit still needs review). This is a proposal for review, not the current wiring.
5. **Microphone clock stop.** SPH0645 sleeps (3–10 µA) only when BCLK is <1 kHz or stopped; add a pull-down on BCLK so it does not float when the ESP32 is in deep sleep. Active cost is only 0.6 mA while recording.
6. **Wake path (functional requirement, not an energy lever).** Deep-sleep wake needs an RTC GPIO. Current Talk/Previous pins are GPIO19 and GPIO17, which are **not RTC GPIOs**. Free RTC-capable pins on this pin map include GPIO32 and GPIO33 (internal pull-ups; GPIO34–39 are input-only without internal pull-ups). Moving the wake button to GPIO32/33 requires wiring, firmware and `bench.yml`/schematic changes through the lead; do not edit here. Verify against the final Next/lock pin assignment.

---

## 5. Minimum battery + charging/protection architecture

**Recommended minimum (to be reviewed by a qualified electrical reviewer):**
- **Battery connector:** PCB-side keyed 2-pin **JST PH 2.0 mm side-entry header (JST S2B-PH-SM4-TB**, DigiKey 455-S2B-PH-SM4-TBCT-ND, 2 A) with a matching **JST PHR-2 / SPH-002T-P0.5S** pack lead (or pre-made PH lead); a bare THOR cell has no connector, so order leads to match. Fallback for the KBT 800 mAh pack's 2.54 mm lead: JST-XH 2.54 mm header. Pin evidence and the schematic project: `design/SOURCES.md` and `design/schematic/v1-power/`.
- **Cell:** 1S protected LiPo, **600 mAh, 2C continuous (≥1200 mA) — THOR-503040 class**, 3.7 V nominal, 4.2 V max, 3.0 V cutoff, PCM with over-charge, over-discharge and over-current protection (verify trip current is above the 805 mA peak); integral or wired **NTC** (10 kΩ typical; optional on THOR — request it). Fallback if the 2 C rating or single-unit supply blocks: **KBT-702250PL 800 mAh 2C** (1600 mA, 22×50×7 mm, 15 g, protected, 2-pin 2.54 mm JST). Protected pack preferred; if the charger board also carries DW01/dual-MOSFET protection, choose one protection stage or get the series combination reviewed (double protection can cause nuisance trips and masks which threshold applies).
- **USB-C input:** USB-C receptacle with **5.1 kΩ Rd** on CC1 and CC2 (sink; no USB-PD), ESD protection and at least 10 µF at the input. Default USB 2.0 current is **500 mA**; set charge current to **0.5 C ≈ 300 mA for 600 mAh** (0.4 A for 800 mAh) unless a reviewed USB-C source/charger detects more.
- **Charger with power path (candidate, not approved):** recommended class = integrated power-path linear charger (**MCP73871-class or BQ24074-class**) with thermistor input and input current limit; it powers the system from USB when present and charges the cell independently, with system priority. A concrete candidate breakout was located: **Adafruit BQ24074 USB/DC/Solar charger (USB-C, LOAD output ≤4.4 V, up to 1.5 A)** — product ID pending; its default 1.0 A charge-current setting must be reprogrammed to ~300 mA via the ISET resistor for the 600 mAh cell. Minimum discrete alternative = **TP4056-class CC/CV charger plus external load sharing** (P-MOSFET + Schottky/ideal diode) so the system does not load the BAT pin during charge. **Do not use a bare TP4056 with the system permanently on BAT**: the load prevents the 1/10-current termination from being reached and can cycle the charger; it has no NTC input [S: TP4056 datasheet; Microchip AN1260]. TP4056 is linear: at 0.5 A and 5 V in into 3.7 V, dissipation is ≈0.65 W; at 0.3 A ≈0.39 W — thermal/copper review required [C].
- **Cell rail distribution (Architecture A):** 3.3 V buck-boost (low Iq, ≥500 mA, 3.0–4.2 V in) for ESP32 + OLED + mic; EN-gated 5 V boost (≥250 mA) for MAX98357A only; boost enable defaults off when the ESP32 sleeps. Alternatively amp direct from the cell, subject to the output-limit review. Specific regulator ICs not selected yet — candidate class only.
- **Battery monitor (candidate):** high-value divider from VBAT to an ADC pin (e.g. 1 MΩ/1 MΩ, 4.2 V → 2.1 V, ≈2 µA) with 100 nF at the tap, calibrated in firmware [A]; a low-power fuel gauge is optional. Avoid 100 kΩ-class dividers (≈21 µA = 0.5 mAh/day). The 2.42" display already exposes battery state in the UI; the ADC pin is free but must be assigned.
- **Connector and mechanical:** keyed 2-pin JST-PH/connector (PH2.0 per THOR) with polarity marked, strain relief, no hot-plug contacts exposed; cell protected from puncture and swelling; tool-only access for a child-use product. THOR pack envelope: bare cell 5×30×40 mm, PCM adds ≈2 mm length, plus connector body/lead exit/insulation; final pack dimensions are **Assumed/pending** and belong to the mechanical/visual review. KBT fallback: 22×50×7 mm, 15 g. Enclosure/Z-stack fit is unverified for every candidate.

**Options compared:**

| Option | Power path / use while charging | Extra parts | Key issues | Verdict |
|---|---|---|---|---|
| TP4056 module (with DW01 + 8205) + protected cell | None; load on BAT | cheapest | Termination false; no NTC; linear heat; double protection if cell protected | Only acceptable with hard-off charging policy and review |
| TP4056/CC-CV charger + discrete load-share MOSFET/diode | Yes (system from VBUS, battery isolated while USB present) | 3–5 passives/MOSFET | Gate drive, reverse leakage, diode drop, must verify with battery removed/inserted | Minimum if BOM must stay small |
| Power-path charger IC (MCP73871 / BQ24074 class) | Integrated, system priority, input current limit, thermistor | IC + passives | Cost/size, QFN soldering/thermal; BQ24074 breakout default 1 A needs ISET change | **Recommended class** for v1.0; candidate, not approved |

**Charging time and USB behaviour [C/A]:** 600 mAh at 0.3 A ≈ 2 h + taper; 800 mAh at 0.4 A ≈ 2 h + taper (taper ~0.5–1 h assumed); 800 mAh at 0.5 A ≈ 1.6 h + taper. A 500 mA USB port cannot both charge and support simultaneous peak playback (Architecture B peak alone is ≈515 mA at 5 V; Architecture A peak ≈0.44 A at 3.3 V equivalent plus 0.22 A at 5 V). The power-path controller must limit input current and let the battery supplement peaks, or firmware must cap volume/disable playback while charging [A; needs review].

**Do not treat this section as sign-off.** Items requiring qualified electrical/charging/safety review before any build or energising:
- charger IC selection, input current limit, termination, NTC thresholds and battery temperature range (0–45 °C charge, −20–60 °C discharge per example cell);
- protection topology (single vs double PCM), over-current trip vs measured peak, short-circuit behaviour, connector/fuse/PTC, reverse-polarity and hot-plug protection;
- cell vendor confirmation of the THOR-503040 continuous discharge rating (2 C datasheet vs 1 C product page) and finished pack dimensions with PCM/NTC/connector;
- linear charger thermal dissipation and battery swelling/mechanical retention;
- buck-boost/boost inrush, UVLO, startup into a 500 mA-class load, output ripple on the 3.3 V rail during Wi-Fi TX, and audio pop/EMI coupling from the boost;
- USB-C CC resistors, VBUS ESD/surge and whether 500 mA is guaranteed by the chosen source;
- MAX98357A output limit into the 1 W 8 Ω speaker at full charge (4.2 V direct or 5 V boost), gain setting and SD logic-level interface;
- ADC divider loading/calibration and low-battery warning thresholds;
- child-safety: tool-only battery access, no loose cells, captive connector, drop/abuse retention.

---

## 6. Next checks (in order; update this file with [M]/[V] results)

1. **Bench current survey at 5 V USB**, with firmware in each state: deep sleep (Wi-Fi off), idle connected, one command, playback. Use a µA-capable meter or INA219-class monitor with peak capture. Acceptance: Arch. A sleep ≤0.5 mA cell-side; record actual.
2. **DevKit VIN-only quiescent test**: USB unplugged, 5 V only on VIN, firmware in deep sleep. Record total and whether CP2102, power LED and AMS1117 dominate. Acceptance: choose Architecture A (3V3 feed/module) vs B; verify no back-feed into AMS1117/CP2102 if feeding 3V3.
3. **Peak-current test**: scope 3.3 V rail and 5 V rail with a shunt during Wi-Fi TX and 1 W playback (simultaneous). Compare against 379 mA/426 mA rails and 805 mA (A) / 1010 mA (B) cell-side. Acceptance: peak ≤80 % of chosen cell's continuous rating at 3.0 V — ≤960 mA for the 600 mAh 2C cell (A only), ≤1280 mA for the 800 mAh 2C fallback.
4. **Wake-path check**: confirm deep-sleep wake on an RTC GPIO (candidate GPIO32/33) and plan the Talk pin move through the lead; verify buttons released/floating do not wake.
5. **Peripheral sleep check**: OLED sleep command (SSD1309 display off/sleep) current with 3.3 V still present; SPH0645 sleep with BCLK pulled low; MAX98357A shutdown with SD low; confirm totals match the 0.056 mA model.
6. **Battery run-down test**: charge to 4.2 V, run 20 commands + 5 min playback per day for 5 days, log cell voltage and command count. Acceptance: ≥5 days with ≥20 % remaining. Repeat with sleep disabled to characterise case (c). (Model predicts ≈17.8 days on the 600 mAh cell; stop at 5 days for the gate.)
7. **Charger/protection thermal test (qualified reviewer)**: 300 mA charge from depleted to termination, temperature rise, NTC trip, use-while-charging behaviour, protection trip at the planned peak.
8. **Cell vendor confirmation**: THOR-503040 continuous discharge rating (datasheet 1200 mA vs product page 600 mA), finished pack dimensions with PCM/NTC/connector, NTC resistance, PCM trip current, MOQ and lead time. If 2 C cannot be confirmed, switch to the KBT-702250PL fallback.
9. **Mechanical fit and retention** after the cell and charger are chosen (separate from this study): pack envelope, connector and lead bend radius in the 80×62 mm board stack.

---

## Sources

- Espressif, *ESP32 Series Datasheet*, v4.7: https://www.espressif.com.cn/sites/default/files/documentation/esp32_datasheet_en.pdf (Table 4-2 power modes; Table 5-4 RF current consumption).
- Espressif, *ESP32 Hardware Design Guidelines*, Schematic Checklist → Power Supply: https://documentation.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32/schematic-checklist.html
- Solomon Systech, *SSD1309* datasheet: https://www.lcd-module.com/fileadmin/eng/pdf/zubehoer/ssd1309.pdf
- LCDWiki, *2.42inch SPI OLED Module SKU:MSP242X*: https://lcdwiki.com/2.42inch_SPI_OLED_Module_SKU:MSP242X
- Knowles, *SPH0645LM4H-1 Rev A*: https://www.laskakit.cz/user/related_files/sph0645lm4h-1-datasheet.pdf ; *SPH0645LM4H-B Rev B*: https://devzone.nordicsemi.com/cfs-file/__key/communityserver-discussions-components-files/4/SPH0645LM4H_2D00_BRevB.PDF
- Analog Devices, *MAX98357A/MAX98357B* datasheet Rev 16: https://www.analog.com/media/en/technical-documentation/data-sheets/MAX98357A-MAX98357B.pdf
- Adafruit #3006 MAX98357A product page (1.8 W into 8 Ω at 5 V, 10 % distortion): https://www.adafruit.com/product/3006 (also recorded in `design/SOURCES.md`)
- AMS1117 datasheet: https://files.waveshare.com/upload/b/b8/AMS1117-datasheet.pdf
- Silicon Labs, *CP2102* datasheet: https://www.silabs.com/documents/public/data-sheets/CP2102-9.pdf
- DOIT *ESP32 DevKit V1* schematic (ESP12E V0, 2014-04-13; community copy): http://esp32.net/images/DOIT/ESP32-DevKit-V1/DOIT_ESP32-DevKit_Schematic.pdf — CP2102 VDD tied to 3.3 V rail; AMS1117/NCP1117; power LED.
- PKCELL *LP-803860 2000 mAh 3.7 V with PCM* specification: https://cdn-shop.adafruit.com/datasheets/LiIon2000mAh37V.pdf ; Adafruit product 2011: https://www.adafruit.com/product/2011
- PKCELL *ICR18650 2200 mAh* specification (2 C max continuous): https://www.mouser.com/datasheet/2/737/Adafruit%20Industries_03062018_1781-1310785.pdf
- THOR Power, *THOR-503040 3.7 V 600 mAh LiPo* product page: https://thorbattery.com/product/thor-503040/ ; datasheet: https://thorbattery.com/?tp_datasheet=5103 — bare cell 5×30×40 mm, ~13 g, PCM standard, NTC optional, charge 0.2 C (120 mA) standard / 1 C (600 mA) max, discharge cutoff 3.0 V, MOQ from 10 pcs samples; datasheet max continuous discharge **2 C (1200 mA)**, product-page table **600 mA (1 C), model-specific** — conflict unresolved.
- KBT-702250PL 800 mAh 2C protected pouch (22×50×7 mm, 15 g, 2-pin 2.54 mm JST): vendor URL/datasheet **pending**.
- Adafruit #3898 / PKCELL LP801735 400 mAh 1.5 C (36×17×7.8 mm, 8.2 g, PCM, no NTC): https://www.adafruit.com/product/3898
- Adafruit #1578 / PKCELL LP503035 500 mAh 1 C: https://www.adafruit.com/product/1578
- TinyCircuits ASR00012 1000 mAh 1 C: URL **pending**.
- Jauch LP503040JH+PCM 600 mAh 1 C: URL **pending**.
- YDL Battery, *YDL503040 600 mAh* (PCM standard, 10 kΩ NTC default, 2P PH2.0, single-unit retail, max discharge 0.5 C = 300 mA → rejected on rate): https://ydlbattery.com/products/3-7v-600mah-503040-lithium-polymer-ion-battery
- Texas Instruments, *BQ2407x* datasheet (power path, 1.5 A linear charger): https://www.ti.com/lit/ds/symlink/bq24074.pdf ; Adafruit BQ24074 USB-C breakout guide (LOAD output ≤4.4 V, USB-C, programmable charge current; product number **pending**): https://learn.adafruit.com/adafruit-bq24074-universal-usb-dc-solar-charger-breakout
- Microchip, *MCP73871* datasheet (system load sharing, 1.8 A input): https://www.microchip.com/content/dam/mchp/documents/OTH/ProductDocuments/DataSheets/MCP73871-Data-Sheet-20002090E.pdf
- TP4056 datasheet (Top Power ASIC, 1 A standalone linear charger): https://www.toppwr.com/uploadfile/file/20260702/6a45ff9f6dfe2.pdf
- Microchip, *AN1260: Li-Ion/Li-Poly Battery Charge and System Load Sharing Management Design Guide with MCP73871*: https://www.microchip.com/content/dam/mchp/documents/OTH/ApplicationNotes/ApplicationNotes/01260B.pdf
- 3.3 V low-Iq buck-boost and 5 V boost: no specific IC selected — candidate class only (**pending**).
- USB Type-C sink termination (5.1 kΩ Rd on CC1/CC2): USB Type-C Cable and Connector Specification.
