# kaia

A pocket voice assistant. Hold a button, ask a question, and read or hear the answer on a 2.42-inch OLED. The ESP32 records your voice, sends it to your agent over Wi-Fi and shows the reply; the same text appears on a USB serial console.

**v0.1 is locked.** That is this bench prototype: ESP32, SPH0645LM4H microphone, MAX98357A amplifier and speaker, screen and buttons, with speech-to-text and text-to-speech. It runs on USB power. There is no battery or enclosure yet.

## Build without a board

x86-64 Linux with Bash, curl, tar, sha256sum and a C++ compiler:
```sh
bash scripts/setup-toolchain.sh  # first run: downloads tools into .local/
bash scripts/test.sh             # offline tests: chat, audio, TTS, conversation, controls, menu, UI
bash scripts/build.sh            # compile only, no upload; output: .local/build/kaia.ino.bin
bash scripts/ui-preview.sh       # host-rendered previews (Python 3 + Pillow) -> design/ui/shots/firmware-*.png
```

## Configure a bench build

Copy `firmware/kaia/secrets.example.h` to `firmware/kaia/secrets.h` (keep it private: it and the compiled firmware contain credentials) and set:

- Wi-Fi name and password; chat endpoint `host` (hostname only), `port`, `path`, `model`, token if required and trusted root CA (`rootCa`). A non-empty `apiKey` also lets the Hermes gateway continue a conversation with `X-Hermes-Session-Id`.
- Wyoming speech-to-text (optional): `wyomingHost`, `wyomingPort` (default 10300), optional `wyomingModel` and `wyomingLanguage`. Empty `wyomingHost` disables voice and leaves the typed line. Wyoming is plain LAN TCP with no TLS or token.
- Wyoming text-to-speech (optional): `ttsHost`, `ttsPort` (default 10200), optional `ttsVoice`. Empty `ttsHost` disables playback and status tones gracefully; replies remain readable and the typed flow works.
- `followupTimeoutMinutes`: inactivity before the next request starts a new conversation (default 15; Settings offers 5, 15 or 60 minutes).
- `uiTheme`: `"nebula"` (default) or `"vapor"`.
- If a `.local` hostname does not resolve, set `hostIp` to the server's LAN address; TCP uses it while TLS still verifies `host`. `dns1` optionally sets a static DNS server. Rebuild after changes.

## Using the bench build

At 115200 baud, wait for `NTP: time synchronized. Ready.`.

### Controls

- **Talk (GPIO19):** Hold with nothing staged to record, release to send. Press Previous while holding to cancel and discard. In a menu, tap Talk to select without recording. While locked, Talk is disabled.
- **Previous (GPIO17):** Press during recording to cancel/discard; while holding a staged line, cancel; on a result screen, dismiss; while reading a paged reply, go back a page then to the headline, then dismiss. Hold Previous from the home screen to open the Menu. In a menu it moves the highlight up (or Volume −).
- **Next (GPIO32):** Tap on a longer reply to page through it one screen at a time (`1/2`, `2/2`, …). Hold Next to play or pause the full TTS reply (never automatic). In a menu it moves the highlight down (or Volume +).
- **Talk lock (GPIO33, active LOW):** Slide to GND to lock. Locking immediately cancels/discards any recording, stops playback/tones, disables Talk and shows the Locked screen. Unlocking returns to the home screen and never starts a recording; a Talk button held across unlock is ignored until released.
- **Messages:** Messages/replies return to the theme animation after 15 seconds idle or when Previous dismisses them. A short single-line reply keeps the existing double-size screen.
- **Tones:** A quiet send tone plays when a request starts, a receive tone when a reply finishes, and an error tone for Not sent, Delivery unknown, timed out, HTTP/invalid failures or approval. Staging/cancel stay silent. Tones and playback are disabled when `ttsHost` is empty.
- **Menu:** Hold Previous from home. Rows: Conversations, Settings, Status, Back. Settings: Volume (0..5; Previous −/Next +/Talk confirm; saved in NVS), Conversation timeout (5/15/60 min), Talk Lock status, About, Back. Conversations lists recent chats (RAM-only, newest first, active preselected), New chat and Back; selecting an old chat reopens it and shows its last reply.
- **Reading and playback:** Longer replies show a derived headline on pure black. Tap Next for page 1 then further pages; Previous pages back. Hold Next starts TTS for the full reply (Play object pose with audio level, no text over the animation); hold Next again pauses (pose held at zero level) / resumes. Starting a recording pauses playback. Playback ending returns to the headline. Starting a new request discards old playback. Homelab TTS sample rates 8–48 kHz (Kokoro serves 24 kHz), 16-bit mono/stereo are resampled to 16 kHz mono and sent to the amp's shared full-duplex I²S bus (mono duplicated to L/R for stereo-average default).
- A typed serial line (LF or CRLF) is staged, not sent; hold **Talk** and release to send it.
- `Not sent.` means the request never left; `Delivery unknown.` means it may have reached the agent. A timeout is also delivery unknown; never resend automatically; check the agent before repeating.
- Conversations are kept in RAM (bounded: 5 chats × 6 turns, 1024 chars/turn) and reset on reboot; the Hermes `X-Hermes-Session-Id` continues server-side history when `apiKey` is set, otherwise bounded prior turns are sent. Only the volume setting is saved in NVS.

## Wiring

Wire from `design/wiring/bench.yml` with the ESP32 unpowered, and check the rendered `design/wiring/build/bench.png` first. Re-render with `bash scripts/wiring.sh bench` (needs `wireviz` and Graphviz). A KiCad 10 copy of the same connections is in `design/schematic/` (`kaia.kicad_sch`, `kaia.pdf`); open it in KiCad to view or extend it.

- SPH0645LM4H: `3V` from ESP32 **3V3** (3.3 V only, never 5 V); `GND` to ESP32 GND; `BCLK` to D26, `LRCLK` to D25, `DOUT` to D27; `SEL` to GND (left channel).
- MAX98357A amp (#3006): `LRC` to D25, `BCLK` to D26, `DIN` to D13, `Vin` to ESP32 **VIN** (5 V), `GND` to GND; leave `GAIN` and `SD` open (board defaults: 9 dB, stereo average). Speaker + and − to the amp's SPK+ / SPK− screw terminal; the outputs are bridge-tied, so never ground either terminal. BCLK/LRCLK are shared with the microphone on I²S0 full-duplex.
- Next button: D32 to GND (internal pull-up, active LOW).
- Talk-lock slide switch: common to GND, switched throw to D33 (internal pull-up; locked = LOW).

[Product](PRODUCT.md) · [Firmware plan](SOFTWARE.md) · [Hardware and safety](design/HARDWARE.md) · [Sources](design/SOURCES.md)
