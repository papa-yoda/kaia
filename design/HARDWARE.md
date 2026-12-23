# bloke — hardware roadmap

## Development phases

Start with USB power and a computer. No battery or case is needed through v0.4. Each step builds on the last and leads toward the [product releases](../PRODUCT.md).

- **v0.0.1 — Ask by typing.** Type a question over USB. The ESP32 sends it to an agent over Wi-Fi and returns the reply to your computer. With Wi-Fi off, expect “Not sent.”
- **v0.0.2 — Read on screen.** Check that the OLED shows the same short reply without cutting off text.
- **v0.0.3 — Try the buttons.** Hold Talk and release to send a typed question once. Press Previous while holding Talk to cancel.
- **v0.0.4a — Speak, stubbed.** Hold Talk to stream a built-in spoken question to Whisper, send the transcript and read the reply. Implemented and bench-verified; needs no microphone, pins or new parts. Check that cancelling discards the stream.
- **v0.0.4b — Real microphone.** I²S: BCLK GPIO26, LRCLK GPIO25, DIN GPIO27; DAC data GPIO13 reserved for v0.1 playback. I²C (WM8960): SDA GPIO32, SCL GPIO33, codec address `0x1A`. Use the owned WM8960 HAT (onboard MEMS mics and 24 MHz oscillator; bench-only) or the final SPH0645 (3.3 V, SEL low = left channel), never both at once. Capture contract: 16 kHz mono 16-bit PCM. Firmware capture is implemented; physical capture and level validation are pending.
- **v0.1 — Run a command.** Hear a tone and see Hermes’s status and result. If Wi-Fi drops before confirmation, show “Delivery unknown” without resending.
- **v0.2 — Follow up and lock Talk.** Browse and reopen conversations. Locking mid-recording discards the clip. Unlocking never starts a recording.
- **v0.3 — Listen.** Hold Next to play or pause a detailed reply. Check volume control and confirm recording pauses playback. Never autoplay.
- **v0.4 — Pair and switch agents.** Pair in a phone browser using the QR or pairing code. Switch agents, reconnect and get a reply without the phone.
- **v1.0 — Go portable.** Work through these steps in order:
  1. **Power use.** Measure sleep and peak power over USB. Check that the screen and mic sleep, a button wakes the device, and airplane mode disables wireless and Talk.
  2. **USB-C power.** Without a battery, verify supply voltage stays within limits during Wi-Fi use and playback.
  3. **Battery.** Unplug and send a request. Check the battery reading and low warning against measured voltage. Verify charging current and temperature stay within reviewed limits.
  4. **Fit.** Use an unpowered sample to check button and slider travel, screen visibility and USB-C plug clearance.
  5. **Case.** Check that closing the case doesn’t pinch wires or compress the battery. Retest Wi-Fi, recording and playback.
  6. **Daily use.** Check battery and connection status. Measure runtime against the 3–5 day target with 20 short commands and 5 minutes of playback per day.

## Parts list

**Hardware baseline locked for now.** Quantities are for one device. Owned parts are reported, not tested. Parts marked **Needed** are candidates, not approved purchases. **v0.3 and v0.4 need no new parts.**

| First needed | Qty | Part | Status |
|---|---:|---|---|
| v0.0.1 | 1 | ESP32 board with Wi-Fi | Owned — confirm model and USB serial support |
| v0.0.1 | 1 | USB data and power cable | Owned — check connector |
| v0.0.2 | 1 | 1.3-inch graphic OLED | Owned — confirm controller, interface and voltage |
| v0.0.2 | 1 | Breadboard | Owned — check board width and header clearance |
| v0.0.2 | 1 set | Male-to-male jumper wires | Owned — need accessible breadboard holes beside the headers |
| v0.0.3 | 2 | Talk and Previous buttons | Owned — confirm momentary action |
| v0.0.4b | 1 | [Adafruit #3421](https://www.adafruit.com/product/3421) SPH0645LM4H I²S microphone | Needed — final microphone; verify board support. Not required to start v0.0.4a. |
| v0.0.4b · bench | 1 | Waveshare WM8960 Audio HAT | Owned — optional bench audio only (mic in, speaker out); not in the finished device. Power check pending. |
| v0.1 | 1 | 1 W, 8 Ω magnetic speaker, 15 × 24 mm | Owned — use one of two for tones and speech |
| v0.1 | 1 | [Adafruit #3006](https://www.adafruit.com/product/3006) MAX98357A mono I²S amplifier | Needed — qualified review of the 1 W output limit before connection |
| v0.2 | 1 | Next button | Owned — use a third momentary switch if suitable |
| v0.2 | 1 | [Adafruit #805](https://www.adafruit.com/product/805) SPDT slide switch | Needed — Talk lock |
| v1.0 · USB-C power | 1 set | USB-C charging, power switching and regulation, if not built in | Deferred |
| v1.0 · Battery | 1 | Protected rechargeable battery pack | Deferred |
| v1.0 · Battery | 1 | Battery monitor, if not built in | Deferred |
| v1.0 · Fit | 1 | Sample panel for controls, screen and USB-C port | Deferred |
| v1.0 · Case | 1 set | Enclosure, mounts and fasteners | Deferred |

Bench wiring plans live in `design/wiring/` as WireViz YAML and render with `bash scripts/wiring.sh`; pin evidence stays in [source records](SOURCES.md).

**Before building:** This is a plan, not a tested parts list. Confirm the exact board and display, available pins, connections and power limits against [source records](SOURCES.md). Get approval before purchases or physical work, including printing and powering up. Have a qualified reviewer check each setup’s power limits, protection, charging, load sharing and heat before powering it.
