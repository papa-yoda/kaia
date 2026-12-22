# bloke

A pocket voice assistant. For v0.0.3, the computer supplies the keyboard over USB serial. The ESP32 shows status and replies on the 1.3-inch OLED, and the Talk and Previous buttons control sending. Audio, battery and enclosure come later.

## Build without a board

From this directory on x86-64 Linux, with Bash, curl, tar, sha256sum and a C++ compiler:

```sh
bash scripts/setup-toolchain.sh  # first run: downloads tools into .local/
bash scripts/test.sh             # offline tests with a simulated endpoint
bash scripts/build.sh            # compile only, no upload
```

The default build uses Arduino CLI 1.6.1, ESP32 core 3.3.4, ArduinoJson 7.4.2 and U8g2 2.36.19. Output: `.local/build/bloke.ino.bin`.

## Configure a bench build

Copy `firmware/bloke/secrets.example.h` to `firmware/bloke/secrets.h` if it does not already exist. Set the Wi-Fi credentials, HTTPS hostname, port, chat completions path, model, service token if required and trusted root CA certificate. If the ESP32 cannot resolve a `.local` hostname, set `hostIp` to the server's LAN address: TCP uses that address while TLS still verifies `host`. An optional `dns1` sets a static DNS server. Rebuild. Keep the local header and compiled files private: credentials are embedded in the firmware.

## Bench check

Only after hardware review and approval, identify the ESP32 by comparing USB devices before and after connection. Never guess the port. Once the firmware is uploaded, open a 115200-baud serial monitor and wait for `NTP: time synchronized. Ready.` Type one short question ending in LF or CRLF. It is **staged**, not sent. Hold **Talk** and release it to send once; the reply appears on the OLED and serial. While holding Talk, press **Previous** to cancel—the later Talk release sends nothing. Previous alone leaves a staged question untouched. With Wi-Fi disconnected, sending reports `Not sent.` and the staged question is discarded. If delivery is uncertain, check the agent before repeating the request. A TLS failure line includes the mbedTLS error text and numeric code (for example `Not sent. TLS connect failed: ... (mbedTLS -26624)`); look up the code to identify the cause.

[Product](PRODUCT.md) · [Firmware plan](SOFTWARE.md) · [Hardware and safety](design/HARDWARE.md) · [Sources](design/SOURCES.md)
