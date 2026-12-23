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

Physical 40-pin header numbers on the HAT; locate pin 1 first. Wiring source: `design/wiring/bench.yml` (render with `bash scripts/wiring.sh bench`); the full bench layout, powered from the ESP32 USB cable. ESP32 silkscreen names: Dnn = GPIOnn; GPIO17 (Previous) is TX2, GPIO16 is RX2.

| HAT pin | Signal | ESP32 connection |
|---:|---|---|
| 3 | I²C SDA | GPIO32 |
| 5 | I²C SCL | GPIO33 |
| 12 | I²S BCLK | GPIO26 |
| 35 | I²S LRCLK | GPIO25 |
| 38 | Codec ADC data | GPIO27 (capture) |
| 40 | Codec DAC data | GPIO13 (playback) |
| 2 or 4 | 5 V | ESP32 VIN (5 V) pin, from the ESP32 USB supply |
| 6 | Ground | ESP32 GND |
| LP / LN | Left speaker ± | One 1 W 8 Ω speaker across LP/LN; never ground a BTL lead |
| 1 / 17 | 3.3 V | Leave open — the HAT regulates its own 3.3 V |

The codec is at I²C address `0x1A`; the ESP32 is I²S clock master and the HAT’s oscillator drives codec MCLK. Pins do not conflict with the OLED, Talk (19), Previous (17) or USB serial. **Power gate:** the HAT and one 1 W speaker share the ESP32's USB 5 V through VIN (bench-only, not a reviewed power path); verify the 5 V rail under load at low volume before speaker playback; never ground a BTL speaker lead. Nothing here is approved for the final device.

## Candidates through v0.2

Official product references only. No part is approved or tested with the owned board.

| Candidate | Evidence and limits |
|---|---|
| [Adafruit #3421 — SPH0645LM4H](https://www.adafruit.com/product/3421) | [Microphone guide](https://learn.adafruit.com/adafruit-i2s-mems-microphone-breakout/overview): mono I²S, 1.6–3.3 V, not 5 V tolerant. Verify clock and capture support. |
| [Adafruit #3006 — MAX98357A mono](https://www.adafruit.com/product/3006) | Rated 1.8 W into 8 Ω at 5 V and 10% distortion, above the reported 1 W speaker rating. Before connection, a qualified reviewer must verify a reliable output limit at the actual supply and gain, including full-scale input. Software volume alone is insufficient. |
| [Adafruit #805 — SPDT slide switch](https://www.adafruit.com/product/805) | Two positions, 0.1-inch pin spacing. Check fit and a free input for Talk lock. |

No models on file. Record revision, license and limitations under `models/<component>/` when adding assets. Label provisional envelopes separately from exact models.
