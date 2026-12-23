# bloke

A pocket voice assistant. For v0.0.4a, the ESP32 plays a built-in spoken test question from an audio stub, streams it to the homelab Whisper service, asks the agent and shows the reply on the 1.3-inch OLED and serial. The computer supplies USB power and a serial console. A typed question over serial still works as a bench fallback. The real microphone, battery and enclosure come later.

## Build without a board

From this directory on x86-64 Linux, with Bash, curl, tar, sha256sum and a C++ compiler:

```sh
bash scripts/setup-toolchain.sh  # first run: downloads tools into .local/
bash scripts/test.sh             # offline tests: chat, audio stub and Wyoming framing
bash scripts/build.sh            # compile only, no upload
```

The default build uses Arduino CLI 1.6.1, ESP32 core 3.3.4, ArduinoJson 7.4.2 and U8g2 2.36.19. Output: `.local/build/bloke.ino.bin`.

## Configure a bench build

Copy `firmware/bloke/secrets.example.h` to `firmware/bloke/secrets.h` if it does not already exist. Set the Wi-Fi credentials, the chat endpoint (hostname, port, path, model, token if required and trusted root CA) and the Wyoming speech-to-text endpoint (`wyomingHost`, `wyomingPort`, default 10300; optional `wyomingModel` and `wyomingLanguage`). Leave `wyomingHost` empty to disable voice and use the typed line only. Wyoming is plain TCP without TLS or a token, so keep it on your LAN.

If the ESP32 cannot resolve a `.local` hostname, set `hostIp` to the server's LAN address: TCP uses that address while TLS still verifies `host`. An optional `dns1` sets a static DNS server. Rebuild. Keep the local header and compiled files private: credentials are embedded in the firmware.

## Bench check

Only after hardware review and approval, identify the ESP32 by comparing USB devices before and after connection. Never guess the port. If the upload drops at 921600 baud, retry with `--upload-property upload.speed=115200`. Once uploaded, open a 115200-baud serial monitor and wait for `NTP: time synchronized. Ready.`

**Voice (v0.0.4a).** Hold **Talk** for about 2 seconds and release. The stub sends the embedded spoken question; serial shows `Recording...`, then `Audio sent. Waiting for transcript.`, then `Transcript: What is the capital of France?` and the agent's reply. Press **Previous** while holding Talk to stop and discard (`Cancelled.`). A connection failure before release shows `Not sent.`; after release it shows `Delivery unknown.` Never resend automatically.

**Typed line.** Type one short question ending in LF or CRLF. It is **staged**, not sent. Hold **Talk** and release to send once; the reply appears on the OLED and serial. While holding Talk, press **Previous** to cancel—the later Talk release sends nothing. Previous alone leaves a staged question untouched. With Wi-Fi disconnected, sending reports `Not sent.` and the staged question is discarded. If delivery is uncertain, check the agent before repeating the request. A TLS failure line includes the mbedTLS error text and numeric code (for example `Not sent. TLS connect failed: ... (mbedTLS -26624)`); look up the code to identify the cause.

## Plan wiring

Bench wiring is written as WireViz YAML in `design/wiring/` and rendered to `design/wiring/build/` (not tracked). Install `wireviz` (0.4.1) and Graphviz, then:

```sh
bash scripts/wiring.sh              # every source
bash scripts/wiring.sh bench        # full bench layout
```

Edit connections in the YAML, re-render and check the diagram against the hardware. Pin and power evidence lives in `design/SOURCES.md`; plan changes go in `design/HARDWARE.md`. KiCad is not in scope yet.

[Product](PRODUCT.md) · [Firmware plan](SOFTWARE.md) · [Hardware and safety](design/HARDWARE.md) · [Sources](design/SOURCES.md)
