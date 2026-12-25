# kaia — hardware roadmap

## Development phases

These bench steps are all done and together make up the locked v0.1 prototype. Start with USB power and a computer; no battery or case is needed until v1.0. Each step builds on the one before it and gets you closer to the [product releases](../PRODUCT.md).

- **v0.0.1 — Ask by typing.** Type a question over USB. The ESP32 sends it to an agent over Wi-Fi and returns the reply to your computer. With Wi-Fi off, expect "Not sent."
- **v0.0.2 — Read on screen.** Confirm the OLED shows the same short reply without cutting off text.
- **v0.0.3 — Try the buttons.** Hold Talk and release to send a typed question once. Press Previous while holding Talk to cancel.
- **v0.0.4a — Speak, stubbed.** Hold Talk to stream a built-in spoken question to Whisper, send the transcript and read the reply. Implemented and bench-verified; needs no microphone, pins or new parts. Verify that cancelling discards the stream.
- **v0.0.4b — Real microphone.** I²S0: BCLK GPIO26, LRCLK GPIO25, microphone data GPIO27; the amp's data output GPIO13 shares those two clocks in v0.1 (full-duplex). Microphone: SPH0645LM4H (owned, user-reported purchase; 3.3 V only, SEL low = left channel). Capture contract: 16 kHz mono 16-bit PCM. Capture firmware is implemented; physical capture and level validation are pending.
- **v0.1 — Talk, follow up and listen (locked).** The bench prototype: status tones and result screens, Delivery unknown without resend, follow-up conversations, Talk lock and the menu, plus on-request TTS playback. Audio path: MAX98357A amp (LRC GPIO25, BCLK GPIO26, DIN GPIO13, Vin to ESP32 VIN 5 V, GND to GND; GAIN and SD left open = 9 dB, stereo average) driving the 1 W 8 Ω speaker through the bridge-tied SPK+ / SPK− screw terminal (never ground either terminal). **Open risk:** the amp is rated 1.8 W into 8 Ω at 5 V, above the reported 1 W speaker rating — a qualified reviewer must set a safe output limit before connection. Controls: Next button GPIO32 (active LOW to GND, internal pull-up); Talk-lock SPDT slide switch GPIO33 (common to GND, one throw to GPIO33, internal pull-up; locked = LOW). Both are free RTC GPIOs for future v1.0 wake. Playback uses the same amp and speaker on I²S0.
- **v0.2 — Pair and switch agents.** Pair in a phone browser using the QR or pairing code. Switch agents, reconnect and get a reply without the phone.
- **v1.0 — Go portable.** Work through these steps in order:
  1. **Power use.** Measure sleep and peak power over USB. Confirm the screen and mic sleep, a button wakes the device, and airplane mode disables wireless and Talk.
  2. **USB-C power.** Without a battery, verify supply voltage stays within limits during Wi-Fi use and playback.
  3. **Battery.** Unplug and send a request. Use the smallest cell that passes the peak rule: 600 mAh 2C protected 1S LiPo (THOR-503040 class) in Architecture A only (low-Iq 3.3 V buck-boost; DevKit 5 V/USB bridge out of the sleep path); fallback 800 mAh 2C (KBT-702250PL) for either architecture. Check the battery reading and low warning against measured voltage. Verify charging current and temperature stay within reviewed limits.
  4. **Fit.** Use an unpowered sample to check button and slider travel, screen visibility and USB-C plug clearance.
  5. **Case.** Make sure closing the case doesn't pinch wires or compress the battery. Retest Wi-Fi, recording and playback.
  6. **Daily use.** Check battery and connection status. Measure runtime against the 3–5 day target with 20 short commands and 5 minutes of playback per day.

## Bench pin map (v0.1)

USB-powered bench build; no battery hardware is planned here. GPIO numbers follow the measured 30-pin DevKit V1 map in [SOURCES.md](SOURCES.md).

| GPIO | Silkscreen (header pin) | Function | Logic level | Notes |
|---|---|---|---|---|
| 26 | D26 (17) | I²S0 BCLK | — | Shared mic RX and amp TX |
| 25 | D25 (15) | I²S0 LRCLK / WS | — | Shared mic RX and amp TX |
| 27 | D27 (19) | SPH0645 DOUT (mic RX) | — | Input |
| 13 | D13 (25) | MAX98357A DIN (amp TX) | — | GPIO13 is also JTAG MTCK; JTAG unused |
| 18 / 23 / 22 / 21 / 4 | D18 / D23 / D22 / D21 / D4 | OLED SCL / SDA / RES / DC / CS | — | Software SPI |
| 19 | D19 (12) | Talk button | Active LOW | Internal pull-up; not RTC |
| 17 | TX2 (18) | Previous button | Active LOW | Internal pull-up; not RTC |
| 32 | D32 (11) | Next button | Active LOW | Internal pull-up; RTC-capable; free |
| 33 | D33 (13) | Talk-lock switch | Locked = LOW | Internal pull-up; RTC-capable; free |
| 29 / 30 / 28 | VIN / 3V3 / GND | Amp 5 V / 3.3 V rail / ground | — | Amp Vin on ESP32 VIN (USB 5 V) |

Evidence: pin map **Measured** from photo (SOURCES.md); free-pin, strapping and RTC status **Sourced** (Espressif ESP32 datasheet); I²S0 full-duplex sharing **Sourced** (ESP-IDF I²S guide). ESP32 strapping pins GPIO0, 2, 5, 12 and 15 are unused; GPIO4 (OLED CS) is not a strapping pin. GPIO32/33 are the optional 32 kHz crystal pins on ESP32-WROOM-32; this DevKit does not fit that crystal (**Assumed** — confirm on the board). Input-only GPIO34–39 have no internal pull-ups and are not used for buttons. Firmware drives the shared I²S bus, Next and the lock. The carrier PCB has no Next (GPIO32) or lock (GPIO33) pads or routes yet — **pending**, not redrawn.

## Parts list

**v0.1 is locked.** Quantities are for one device. Every v0.1 part is owned (user-reported) and in use on the working bench prototype; electrical limits still need qualified review where flagged. Parts marked **Needed** are candidates and none are approved for purchase. **v0.2 needs no new parts.**

| First needed | Qty | Part | Status |
|---|---:|---|---|
| v0.0.1 | 1 | ESP32 board with Wi-Fi | Owned — confirm model and USB serial support |
| v0.0.1 | 1 | USB data and power cable | Owned — check connector |
| v0.0.2 | 1 | 2.42-inch 128×64 OLED, SSD1309, 7-pin SPI (LCDWiki MSP242X or equivalent) | Owned — in use on the bench prototype (user-reported). Larger 55.01 × 27.49 mm active area than the 1.3-inch Inland spare, same 128×64 resolution and 7-pin order. Pin order, 3.3 V supply and mounting holes still unchecked on the physical board. |
| v0.0.2 | 1 | Breadboard | Owned — check board width and header clearance |
| v0.0.2 | 1 set | Male-to-male jumper wires | Owned — need accessible breadboard holes beside the headers |
| v0.0.3 | 2 | Talk and Previous buttons | Owned — uxcell right-angle 6×6×5 mm momentary tactile, 4-pin THT (B008420Z9W) |
| v0.0.4b | 1 | [Adafruit #3421](https://www.adafruit.com/product/3421) SPH0645LM4H I²S microphone | Owned — user-reported purchase; bench and final microphone. Verify board support and pin order; physical capture unverified. |
| v0.1 | 1 | 1 W, 8 Ω magnetic speaker, 15 × 24 mm | Owned — user-reported; use one of two for tones and speech; 1 W rating reported |
| v0.1 | 1 | [Adafruit #3006](https://www.adafruit.com/product/3006) MAX98357A mono I²S amplifier | Owned — user-reported purchase, not tested. **Open risk:** rated 1.8 W into 8 Ω at 5 V, above the 1 W speaker rating; qualified review of the output limit before connection |
| v0.1 | 1 | Next button | Owned — third uxcell right-angle 6×6×5 mm tactile switch (B008420Z9W); GPIO32, active LOW |
| v0.1 | 1 | [Adafruit #805](https://www.adafruit.com/product/805) SPDT slide switch | Owned — user-reported purchase; Talk lock on GPIO33, active LOW (locked = LOW) |
| v1.0 · USB-C input | 1 set | Device USB-C socket for charging and running on USB: sink receptacle with 5.1 kΩ Rd on CC1/CC2; power-path charger (MCP73871-class or [TI BQ24074](https://www.ti.com/lit/ds/symlink/bq24074.pdf)/Adafruit BQ24074 USB-C breakout class); 3.3 V low-Iq buck-boost (≥500 mA, low Iq); EN-gated 5 V boost (≥250 mA) for the amp only; USB-C receptacle, ESD and ≥10 µF input | Needed — candidate, not approved. Charge to 0.5 C ≈ 300 mA for the 600 mAh cell; the BQ24074 breakout default 1.0 A needs an ISET change. Regulator ICs not yet selected. See [BATTERY.md](BATTERY.md) §5. |
| v1.0 · Battery | 1 | 1S protected LiPo: **600 mAh 2C class** ([THOR-503040](https://thorbattery.com/product/thor-503040/): 1200 mA continuous per datasheet, 5×30×40 mm bare cell / ≈42 mm with PCM, ~13 g, PCM standard, NTC optional, MOQ 10) in Architecture A; **fallback KBT-702250PL 800 mAh 2C** (1600 mA, 22×50×7 mm, 15 g, protected, 2-pin 2.54 mm JST, single-unit retail; listing URL pending). Order the pack with a matching 2-pin lead (JST PH 2.0 mm for the recommended connector row). | Needed — candidate, not approved. 600 mAh passes only in Architecture A (805 mA = 67 % of 2 C); 800 mAh fallback passes both architectures. THOR datasheet (2 C) vs product-page table (1 C, model-specific) rate conflict and final pack dimensions are pending vendor confirmation; enclosure/Z-stack fit unverified. |
| v1.0 · Battery | 1 | PCB-side 2-pin battery connector: [JST S2B-PH-SM4-TB](https://www.digikey.com/en/products/detail/jst-sales-america-inc/S2B-PH-SM4-TB/926655) (DigiKey 455-S2B-PH-SM4-TBCT-ND), JST PH 2.0 mm side-entry SMD right-angle, shrouded/keyed, 2 A rated; stock footprint `Connector_JST:JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal`. Mating pack lead: JST PHR-2 housing + SPH-002T-P0.5S crimps or a pre-made PH lead | Needed — candidate, not approved. Keyed housing fixes polarity; order the cell with a matching PH lead (a bare THOR cell has no connector). Fallback: JST-XH 2.54 mm header if the pack ships a 2.54 mm lead (KBT-702250PL). |
| v1.0 · Battery | 1 | Battery monitor: 1 MΩ/1 MΩ divider from VBAT to an ESP32 ADC pin with 100 nF at the tap (4.2 V → 2.1 V, ≈2 µA), or a low-power fuel gauge | Needed — candidate, not approved. ADC pin and calibration pending. Avoid 100 kΩ-class dividers. |
| v1.0 · Battery | 1 | Battery 3D body and footprint: `kaia.pretty/Battery_503040` + `kaia.3dshapes/battery_503040.step` (44.5 × 30 × 5.2 mm with PCM and lead stub, **Assumed** envelope from the 5×30×40 mm bare cell) | For 3D/mechanical checks only; not placed on the bench carrier PCB. Verify the finished pack with calipers. |
| v1.0 · Fit | 1 | Sample panel for controls, screen and USB-C port | Deferred |
| v1.0 · Case | 1 set | Enclosure, mounts and fasteners | Deferred |

Bench wiring plans live in `design/wiring/` as WireViz YAML and render with `bash scripts/wiring.sh`; pin evidence stays in [source records](SOURCES.md). `design/wiring/bench.yml` now includes the MAX98357A amp, 1 W speaker, Next button (GPIO32) and Talk-lock switch (GPIO33) alongside the earlier OLED, Talk/Previous and SPH0645 wiring. The v1.0 power tree (not bench wiring) is `design/wiring/power.yml`; render with `bash scripts/wiring.sh power` → `design/wiring/build/power.png` and `.svg`. GPIO names in it are placeholders pending pin assignment. The KiCad 10 bench project at `design/schematic/kaia.kicad_sch` (ERC clean, 0 violations) still mirrors the earlier bench connections only — it has no amp, speaker, Next or lock switch entries, and the carrier PCB has no Next/lock pads yet (**pending**, not redrawn); the YAML remains the wiring source of truth. The v1.0 power tree has its own KiCad project at `design/schematic/v1-power/power.kicad_sch` (`power.pdf`, ERC 0 violations, all parts marked CANDIDATE); it is separate from the bench schematic. The battery body/footprint is `Battery_503040` (3D: `kaia.3dshapes/battery_503040.step`).

**Before building:** This is a plan, not a tested parts list. Confirm the exact board and display, available pins, connections and power limits against [source records](SOURCES.md). Get approval before purchases or physical work, including printing and powering up. Have a qualified reviewer check each setup's power limits, protection, charging, load sharing and heat before powering it.