# bloke — firmware through v0.0.4

The computer supplies USB power and a place to read logs. The ESP32 records a request, sends it over Wi-Fi to the homelab and shows the reply. No phone app is planned.

For the first test, use the existing Hermes gateway’s built-in API through Traefik. Target `POST /v1/chat/completions` on `hermes.home.local` over LAN HTTPS for text. Speech to text goes straight to the existing `wyoming-whisper` service over the Wyoming protocol on TCP port 10300. Keep the dashboard separate and credentials out of Git; nothing new to run on the server.

## Architecture (v0.0.4)

```mermaid
flowchart LR
    subgraph ESP32["ESP32 (device)"]
        Mic["I2S microphone<br/>WM8960 bench / SPH0645"]
        Rec["Recorder<br/>hold Talk, stream while recording, discard"]
        UI["1.3-inch OLED + serial"]
        Spk["Speaker (v0.3)"]
    end
    subgraph Homelab["Homelab server"]
        STT["Speech to text<br/>Whisper"]
        Agent["Agent<br/>/v1/chat/completions"]
        TTS["Text to speech<br/>Piper (v0.3)"]
    end
    Mic -->|"16 kHz PCM"| Rec
    Rec -->|"LAN TCP: Wyoming PCM chunks"| STT
    STT -->|"transcript text"| Agent
    Agent -->|"reply text"| UI
    Agent -.->|"v0.3: reply text"| TTS
    TTS -.->|"v0.3: audio"| Spk
```

Only capture, button handling and display run on the ESP32. Speech to text, the agent and speech synthesis run on the homelab; no model fits on the device. The agent call uses verified HTTPS; Wyoming is plain TCP on the LAN.

**Server side.** The homelab already runs Whisper (`wyoming-whisper`, tiny-int8) and Piper (`wyoming-piper`) for Home Assistant over the Wyoming protocol on TCP ports 10300 and 10200. The ESP32 speaks Wyoming directly, so there is no adapter, plugin or new service to deploy: any Wyoming speech-to-text server works, including Home Assistant’s Whisper add-on. Wyoming is plain TCP with no TLS or authentication, so it stays on the LAN. Piper is used the same way in v0.3. Host, port and optional model or language are configuration in `secrets.h`; leave the host empty to disable voice and use the typed line.

**Streaming upload.** Holding Talk sends a `transcribe` request, then `audio-start` and 16 kHz mono 16-bit PCM `audio-chunk` events, so the full clip is never held in RAM and there is no recording-length cap. A FreeRTOS capture task reads I2S into a small ring buffer, keeping the newest audio if the main loop stalls; the main loop sends chunks at a real-time pace. The same audio interface accepts a direct SPH0645 or the bench WM8960 codec (auto-detected over I2C and configured for 16 kHz from the HAT's 24 MHz oscillator). The built-in stub remains only as the offline test double. Releasing Talk sends `audio-stop` and reads the `transcript` event. Previous closes the connection without `audio-stop`; the server discards the unfinished stream. If the connection drops before release, show “Not sent”; after release, show “Delivery unknown.” Never resend automatically.

## Tools

- **Computer:** Arduino CLI to build, upload and monitor serial at 115200 baud. Select the ESP32 port explicitly.
- **ESP32:** C++ with the Arduino-ESP32 core. Use WiFi, NetworkClientSecure and HTTPClient for verified HTTPS, ArduinoJson for requests and replies, and plain WiFiClient for Wyoming speech to text.
- **Display and buttons:** U8g2 for the seven-pin SPI screen. Use internal pull-ups and ignore switch bounce so a single press counts once.
- **Audio boundary:** one audio interface (`audio.h`) is the only code the pipeline sees. The I²S source (`mic.cpp`) owns the pins, the capture task and the WM8960 init; the stub and the real microphone are interchangeable behind the interface, so the pipeline is testable without hardware.

Before the first exchange, confirm the agent and transcription addresses, models, authentication and trusted certificates. Keep credentials out of Git and logs. Pin the tested board profile and library versions once verified.

## Build in steps

- **v0.0.1 — Type and send.** Enter sends a question. Print the real reply over USB. With Wi-Fi off, show “Not sent.”
- **v0.0.2 — Mirror the reply.** Show the same short answer on the OLED. Check wrapping and the first and last characters.
- **v0.0.3 — Let the buttons decide.** Enter now stages the question without sending it. Release Talk to send once, or press Previous while holding Talk to discard it.
- **v0.0.4 — Speak.** First the stub (v0.0.4a) streamed a built-in Piper question; v0.0.4b records from a real I²S microphone (the owned WM8960 bench HAT or the final SPH0645). Hold Talk to stream while speaking, release to end the stream, get the transcript and send once. Press Previous while holding to stop and discard. The typed line stays as a bench fallback.

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Recording: Hold Talk (stream while held)
    Recording --> Idle: Previous while holding (stop stream, discard)
    Recording --> Transcribing: Release Talk once (end stream)
    Transcribing --> Idle: Show reply or delivery status
```

If the connection drops after a request may have left the device, show “Delivery unknown.” Never resend automatically.

See [hardware phases and parts](design/HARDWARE.md). v0.0.1–v0.0.3 and the stubbed v0.0.4a are implemented and bench-verified; see [README](README.md) for the bench procedure. v0.0.4b swaps the stub for a real I²S microphone behind the same audio interface; its firmware is implemented, host-tested and compiled, while physical 16 kHz capture and levels on the WM8960 bench HAT and SPH0645 remain pending. Physical OLED and button checks remain separate from host tests and compilation.
