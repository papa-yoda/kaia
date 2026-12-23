# kaia

A pocket voice assistant. Hold a button, ask a question, and read the answer on a 1.3-inch OLED. The ESP32 records your voice, sends it to your agent over Wi-Fi and shows the reply; the same text appears on a USB serial console.

This bench build uses the Waveshare WM8960 Audio HAT's onboard microphone. The finished device will use a SPH0645 mic with its own battery and enclosure.

## Build without a board

x86-64 Linux with Bash, curl, tar, sha256sum and a C++ compiler:
```sh
bash scripts/setup-toolchain.sh  # first run: downloads tools into .local/
bash scripts/test.sh             # offline tests: chat, audio, Wyoming framing, Nebula/Vapor UI
bash scripts/build.sh            # compile only, no upload; output: .local/build/kaia.ino.bin
bash scripts/ui-preview.sh       # host-rendered previews (Python 3 + Pillow) -> design/ui/shots/firmware-*.png
```

## Configure a bench build

Copy `firmware/kaia/secrets.example.h` to `firmware/kaia/secrets.h` (keep it private: it and the compiled firmware contain credentials) and set:

- Wi-Fi name and password; chat endpoint `host` (hostname only), `port`, `path`, `model`, token if required and trusted root CA (`rootCa`).
- Wyoming speech-to-text (optional): `wyomingHost`, `wyomingPort` (default 10300), optional `wyomingModel` and `wyomingLanguage`. Empty `wyomingHost` disables voice and leaves the typed line. Wyoming is plain LAN TCP with no TLS or token.
- `uiTheme`: `"nebula"` (default) or `"vapor"`.
- If a `.local` hostname does not resolve, set `hostIp` to the server's LAN address; TCP uses it while TLS still verifies `host`. `dns1` optionally sets a static DNS server. Rebuild after changes.

## Using the bench build

At 115200 baud, wait for `NTP: time synchronized. Ready.`.

- Hold **Talk** to record, release to send. Press **Previous** while holding Talk to cancel and discard; after a reply, **Previous** (or 15 seconds idle) returns to the theme animation.
- A typed serial line (LF or CRLF) is staged, not sent; hold **Talk** and release to send it.
- `Not sent.` means the request never left; `Delivery unknown.` means it may have reached the agent. Never resend automatically; check the agent before repeating.

## Wiring

Wire from `design/wiring/bench.yml` with the ESP32 unpowered, and check the rendered `design/wiring/build/bench.png` first. Re-render with `bash scripts/wiring.sh bench` (needs `wireviz` and Graphviz).

- WM8960 HAT: 5 V from ESP32 VIN and GND from the ESP32. Fit external 2.2–4.7 kΩ I²C pull-ups, one each on SDA and SCL, to **3V3**; the HAT does not include them. Leave the speaker disconnected.
- Never connect the HAT and the SPH0645 at the same time. The final SPH0645 variant (`design/wiring/sph0645.yml`) is 3.3 V only, with SEL to GND.

[Product](PRODUCT.md) · [Firmware plan](SOFTWARE.md) · [Hardware and safety](design/HARDWARE.md) · [Sources](design/SOURCES.md)
