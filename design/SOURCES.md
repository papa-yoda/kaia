# bloke — component and model sources

## Owned inventory

Reported by the owner. Exact models and revisions are unverified; start with photos of both sides of the board and display, including markings and pin labels.

| Reported item | What to check |
|---|---|
| “Elagoo ESP-32 board with Wifi and bluetooth” | ELEGOO ESP-32 DevKit V1: ESP32-WROOM-32 module, CP2102 USB serial, 30-pin layout. Wi-Fi, NTP, OLED, buttons and Wyoming speech to text verified on the board. |
| USB cable with data and power | Confirm it fits the board and supports serial data. |
| “Inlane 1.3" OLED Graphic Display” | The brief says “Inland.” Works on the board as a 128×64 SH1106 over software SPI (U8g2). |
| 2 magnetic 1W 8Ohm 15x24mm speakers | Use one; keep one spare. Confirm the continuous power rating from the part marking and datasheet. |
| 4 button switches | Check that three are momentary and release reliably for Talk, Previous and Next. |
| One breadboard and male-to-male jumper wires only | Owned. Check header spacing and accessible rows; wires cannot plug directly onto male pins. |
| LEDs, resistors and other supplies | Owned. No specific use yet. |
| Waveshare WM8960 Audio HAT | Owned. Optional bench audio only (microphone and speaker), not in the finished device. 24 MHz oscillator, 3.3 V regulator from 5 V, 1 W per channel into 8 Ω. See bench wiring below. |

## Optional bench audio — Waveshare WM8960 HAT

**Sourced: Waveshare WM8960 Audio HAT schematic.** The table uses physical 40-pin header numbers; locate pin 1 first. Wiring source: `design/wiring/bench.yml` (render with `bash scripts/wiring.sh bench`). ESP32 silkscreen: Dnn = GPIOnn; GPIO17 (Previous) is TX2, GPIO16 is RX2.

| HAT pin | Signal | ESP32 connection |
|---:|---|---|
| 3 | I²C SDA | GPIO32 |
| 5 | I²C SCL | GPIO33 |
| 12 | I²S BCLK | GPIO26 |
| 35 | I²S LRCLK | GPIO25 |
| 38 | Codec ADC data | GPIO27 (ESP32 DIN) |
| 40 | Codec DAC data | GPIO13 (reserved for v0.1 playback; unused by v0.0.4b firmware) |
| 2 and 4 | 5 V | ESP32 VIN (5 V) pin, from the ESP32 USB supply |
| 6 | Ground | ESP32 GND |
| LP / LN | Left speaker ± | Leave open for v0.0.4b; v0.1 bench option only. Never ground a BTL lead. |
| 1 / 17 | 3.3 V | Leave open — the HAT's RT9193-33 regulator makes 3.3 V from 5 V |

The codec is at I²C address `0x1A`. The ESP32 supplies BCLK/LRCLK; the HAT’s onboard 24 MHz oscillator supplies codec MCLK, not the ESP32. The dual AOS3729A-T42 analog MEMS mics use LINPUT1/RINPUT1 with MICBIAS. The 3.5 mm jack is headphone-out only, not a mic input. The assigned pins do not conflict with the OLED, Talk (19), Previous (17) or USB serial.

**I²C pull-ups required (Sourced + Calculated):** **Sourced:** the Waveshare schematic shows no I²C pull-ups; its only 4.7 kΩ resistor (R1) pulls up the P17/K1 button. **Calculated/Assumed:** the ESP32’s internal pull-ups alone are marginal at 100 kHz. Fit one external 2.2–4.7 kΩ resistor from SDA (GPIO32) to ESP32 3V3 and a second from SCL (GPIO33) to ESP32 3V3, never to 5 V. Resistors are owned; **validation pending:** confirm values, check bus rise times and codec ACK at 100 kHz on the assembled bench wiring.

**Sourced clock setup — WM8960 datasheet:** Table 45 (p. 60): 24 MHz MCLK → PLL → 12.288 MHz SYSCLK with `PLLPRESCALE` set (÷2), `SYSCLKDIV=10b` (÷2), `N=8`, `K=3126E8h`. Table 40 (p. 57): `ADCDIV/DACDIV=011` (÷3) → 16 kHz sample rate.

**Power gate (validation pending):** No speaker in v0.0.4b. The HAT plus a 1 W speaker on the ESP32 USB 5 V rail via VIN is a bench-only, unreviewed power path. Obtain power review and verify the 5 V rail under load before enabling speaker playback; never ground a BTL lead.

## v0.0.4b — I²S microphone pins

**Sourced: [Adafruit #3421 microphone guide](https://learn.adafruit.com/adafruit-i2s-mems-microphone-breakout/overview).** The SPH0645 breakout power pin is `3V` (not VIN; 1.6–3.6 V, not 5 V tolerant). SEL low selects the left channel; the board has a pull-down.

**Wiring plan:** `3V` → ESP32 `3V3` (3.3 V only), `GND` → `GND`, `BCLK` → `D26`, `LRCLK` (WS) → `D25`, `DOUT` → `D27`, `SEL` → `GND` (left). These I²S pins are shared with the WM8960 HAT; never connect both at once. See `design/wiring/sph0645.yml` (render with `bash scripts/wiring.sh sph0645`).

**Calculated / validation pending:** 16 kHz × 2 × 32-bit slots = 1.024 MHz BCLK, below Adafruit’s 2–4 MHz guidance. Reliable SPH0645 capture at this clock is unverified; check BCLK and confirm usable 16 kHz mono 16-bit PCM and signal levels on the board. Physical capture and levels also remain unverified for the WM8960 HAT.

## Candidates through v0.2

Official product references only. No part is approved or tested with the owned board.

| Candidate | Evidence and limits |
|---|---|
| [Adafruit #3421 — SPH0645LM4H](https://www.adafruit.com/product/3421) | Final I²S microphone; see the pin plan and clock validation above. |
| [Adafruit #3006 — MAX98357A mono](https://www.adafruit.com/product/3006) | Rated 1.8 W into 8 Ω at 5 V and 10% distortion, above the reported 1 W speaker rating. Before connection, a qualified reviewer must verify a reliable output limit at the actual supply and gain, including full-scale input. Software volume alone is insufficient. |
| [Adafruit #805 — SPDT slide switch](https://www.adafruit.com/product/805) | Two positions, 0.1-inch pin spacing. Check fit and a free input for Talk lock. |

No models on file. Record revision, license and limitations under `models/<component>/` when adding assets. Label provisional envelopes separately from exact models.
