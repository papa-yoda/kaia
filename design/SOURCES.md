# bloke — component and model sources

## Owned inventory

Reported by the owner. Exact models and revisions are unverified; start with photos of both sides of the board and display, including markings and pin labels.

| Reported item | What to check |
|---|---|
| “Elagoo ESP-32 board with Wifi and bluetooth” | Match the board and module markings to a schematic. Check USB serial, available pins, I²S input/output and power limits. |
| USB cable with data and power | Confirm it fits the board and supports serial data. |
| “Inlane 1.3" OLED Graphic Display” | The brief says “Inland.” Confirm the label, controller, resolution, bus and voltage before choosing a driver. |
| 2 magnetic 1W 8Ohm 15x24mm speakers | Use one; keep one spare. Confirm the continuous power rating from the part marking and datasheet. |
| 4 button switches | Check that three are momentary and release reliably for Talk, Previous and Next. |
| One breadboard and male-to-male jumper wires only | Owned. Check header spacing and accessible rows; wires cannot plug directly onto male pins. |
| LEDs, resistors and other supplies | Owned. No specific use yet. |
| “Waveshare WM8960 Audio HAT” | Owned. Bench-only audio for v0.0.4 and v0.1; not in the finished device. [Schematic](https://files.waveshare.com/upload/f/fa/WM8960_Audio_HAT_Schematic.pdf) confirms a 24 MHz MCLK oscillator, a local 3.3 V regulator (RT9193-33) from the 5 V header pin and 1 W per channel into 8 Ω BTL. PCB 65 × 30 mm. Leave the 3.3 V header pins unconnected. Exact revision unverified. |
| “Keyestudio ReSpeaker 2-Mic Pi HAT V1.0” (KS0314) | Owned reserve. [Manual](https://docs.keyestudio.com/projects/KS0314/en/latest/docs/KS0314.html) matches the interfaces, but the available schematic is Seeed’s: it powers the 24 MHz oscillator from the host 3.3 V digital rail and shares USB/header 5 V. Verify the owned board’s rails before wiring. |

## Bench audio — Waveshare WM8960 HAT (v0.0.4)

All pins below are **physical 40-pin header numbers** on the HAT; locate pin 1 on the board first.

| HAT pin | Signal | ESP32 connection |
|---:|---|---|
| 3 | I²C SDA | GPIO32 |
| 5 | I²C SCL | GPIO33 |
| 12 | I²S BCLK (to HAT) | GPIO26 |
| 35 | I²S LRCLK/WS (to HAT) | GPIO25 |
| 38 | Codec ADC data (to ESP32) | GPIO27 |
| 40 | Codec DAC data (from ESP32) | GPIO13 — leave open for v0.0.4 capture |
| 2 or 4 | 5 V | Bench 5 V supply; the ESP32 header 5 V is unverified |
| 6 | Ground | ESP32 GND and supply return |
| 1 / 17 | 3.3 V | Leave open — the HAT regulates its own 3.3 V |

The ESP32 is I²S clock master and the WM8960 is the I²S peripheral; the HAT’s 24 MHz oscillator drives codec MCLK, so no MCLK wire is needed. The codec is at I²C address `0x1A`; the SparkFun WM8960 Arduino library (v1.0.6) initialises it, with the PLL configured for 16 kHz capture. Pins do not conflict with the OLED (18/23/22/21/4), Talk (19), Previous (17) or USB serial (1/3). HAT buttons (pin 11), APA102 LEDs and Grove ports stay unused.

**Power (bench gate):** the ELEGOO board’s 5 V rail rating is unverified. For the first bench test, use a separate current-limited 5 V supply with a common ground and no 5 V tie to the USB-powered ESP32; do not connect the ESP32 3.3 V pin. A 1 W speaker needs at least 200 mA from 5 V at ideal efficiency, before codec and amplifier losses: measure rail voltage and current before connecting a speaker. Never ground a BTL speaker lead.

**Compile check (not flashed, no hardware tested):** a copy of the v0.0.3 sketch with a WM8960 init + legacy I²S RX module on this pin map built against ESP32 core 3.3.4 at 1,126,691 bytes (85% of 1,310,720) and 50,864 bytes RAM — **+23,012 B flash, +432 B RAM** over the 1,103,679 B baseline. Fits without a partition change; flash headroom is ~184 KB.

Open before v0.0.4 firmware: the speech-to-text endpoint (the current contract is text-only `/v1/chat/completions`), and a 4–6 s recording cap because there is no PSRAM and TLS leaves ~279 KB DRAM.

## Candidates through v0.2

Official product references only. No part is approved or tested with the owned board.

| Candidate | Evidence and limits |
|---|---|
| [Adafruit #3421 — SPH0645LM4H](https://www.adafruit.com/product/3421) | Final microphone. [Microphone guide](https://learn.adafruit.com/adafruit-i2s-mems-microphone-breakout/overview): mono I²S, 1.6–3.3 V, not 5 V tolerant. Verify clock and capture support. |
| [Adafruit #3006 — MAX98357A mono](https://www.adafruit.com/product/3006) | Final amplifier. Rated 1.8 W into 8 Ω at 5 V and 10% distortion, above the reported 1 W speaker rating. Before connection, a qualified reviewer must verify a reliable output limit at the actual supply and gain, including full-scale input. Software volume alone is insufficient. |
| [Adafruit #805 — SPDT slide switch](https://www.adafruit.com/product/805) | Two positions, 0.1-inch pin spacing. Check fit and a free input for Talk lock. |

No models on file. Record revision, license and limitations under `models/<component>/` when adding assets. Label provisional envelopes separately from exact models.
