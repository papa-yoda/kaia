# bloke

A pocket voice assistant. For v0.0.4b, the ESP32 records a spoken question from an I2S microphone, streams it to the homelab Whisper service, asks the agent and shows the reply on the 1.3-inch OLED and serial. The bench build uses the owned Waveshare WM8960 Audio HAT's onboard mics; the finished device uses an SPH0645. The computer supplies USB power and a serial console. A typed question over serial still works as a bench fallback. The battery and enclosure come later.

## Build without a board

From this directory on x86-64 Linux, with Bash, curl, tar, sha256sum and a C++ compiler:

```sh
bash scripts/setup-toolchain.sh  # first run: downloads tools into .local/
bash scripts/test.sh             # offline tests: chat, audio, Wyoming framing and Nebula/Vapor UI
bash scripts/build.sh            # compile only, no upload
bash scripts/ui-preview.sh       # host-rendered Nebula/Vapor screens -> design/ui/shots/firmware-*.png
```

`ui-preview.sh` needs Python 3 with Pillow. The screen previews come from the same `ui.cpp` renderer the firmware uses; they are not physical OLED validation.

The default build uses Arduino CLI 1.6.1, ESP32 core 3.3.4, ArduinoJson 7.4.2, U8g2 2.36.19 and SparkFun WM8960 Arduino Library 1.0.6. Output: `.local/build/bloke.ino.bin`.

## Configure a bench build

Copy `firmware/bloke/secrets.example.h` to `firmware/bloke/secrets.h` if it does not already exist. Set the Wi-Fi credentials, the chat endpoint (hostname, port, path, model, token if required and trusted root CA) and the Wyoming speech-to-text endpoint (`wyomingHost`, `wyomingPort`, default 10300; optional `wyomingModel` and `wyomingLanguage`). Leave `wyomingHost` empty to disable voice and use the typed line only. Wyoming is plain TCP without TLS or a token, so keep it on your LAN. `uiTheme` selects the animated object screen: `"nebula"` (default) or `"vapor"`; text screens and behaviour are the same in both.

If the ESP32 cannot resolve a `.local` hostname, set `hostIp` to the server's LAN address: TCP uses that address while TLS still verifies `host`. An optional `dns1` sets a static DNS server. Rebuild. Keep the local header and compiled files private: credentials are embedded in the firmware.

## Bench check

Only after hardware review and approval, identify the ESP32 by comparing USB devices before and after connection. Never guess the port. If the upload drops at 921600 baud, retry with `--upload-property upload.speed=115200`. Once uploaded, open a 115200-baud serial monitor and wait for `NTP: time synchronized. Ready.` Startup shows a small pulsing ball, which fades into the selected theme's idle animation when ready. After a result message, the animation returns after 15 seconds or when **Previous** is pressed.

**Wiring (v0.0.4b).** With the ESP32 unpowered, wire the bench microphone from `design/wiring/bench.yml` and check the rendered `design/wiring/build/bench.png` first. The WM8960 HAT takes 5 V from VIN and GND from the ESP32; it needs the two external 2.2–4.7 kΩ I²C pull-ups to **3V3** (one each on SDA/SCL), which the HAT does not include. Leave the speaker disconnected for v0.0.4b. Do not connect the SPH0645 and the HAT at the same time; the final SPH0645 variant is `design/wiring/sph0645.yml` (3.3 V only, SEL to GND).

**Voice (v0.0.4b).** On the first Talk press after boot, serial prints `Audio: WM8960 codec configured (16 kHz I2S).` when the HAT answers at `0x1A`, or `Audio: no WM8960 codec; using direct I2S microphone.` when it assumes a SPH0645. If the HAT is wired and the second line appears, check its I²C pull-ups and address. Hold **Talk**, speak one short question, and release. Serial shows `Recording...`, then `Audio sent. Waiting for transcript.`, then `Transcript: <what you said>` and the agent's reply. Press **Previous** while holding Talk to stop and discard (`Cancelled.`). A connection failure before release shows `Not sent.`; after release it shows `Delivery unknown.` Never resend automatically. Physical 16 kHz capture and mic level are still to be measured on the board; tune in `mic.cpp` only if Whisper rejects the level. The built-in audio stub is now used only by the offline tests.

**Typed line.** Type one short question ending in LF or CRLF. It is **staged**, not sent. Hold **Talk** and release to send once; the reply appears on the OLED and serial. While holding Talk, press **Previous** to cancel—the later Talk release sends nothing. Previous alone leaves a staged question untouched. With Wi-Fi disconnected, sending reports `Not sent.` and the staged question is discarded. If delivery is uncertain, check the agent before repeating the request. A TLS failure line includes the mbedTLS error text and numeric code (for example `Not sent. TLS connect failed: ... (mbedTLS -26624)`); look up the code to identify the cause.

## Plan wiring

Bench wiring is written as WireViz YAML in `design/wiring/` and rendered to `design/wiring/build/` (not tracked). Install `wireviz` (0.4.1) and Graphviz, then:

```sh
bash scripts/wiring.sh              # every source
bash scripts/wiring.sh bench        # v0.0.4b WM8960 bench HAT
bash scripts/wiring.sh sph0645      # final SPH0645 mic (choose one)
```

Edit connections in the YAML, re-render and check the diagram against the hardware. Pin and power evidence lives in `design/SOURCES.md`; plan changes go in `design/HARDWARE.md`. KiCad is not in scope yet.

[Product](PRODUCT.md) · [Firmware plan](SOFTWARE.md) · [Hardware and safety](design/HARDWARE.md) · [Sources](design/SOURCES.md)
