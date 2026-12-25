# kaia — firmware v0.1

The computer supplies USB power and a place to read logs. The ESP32 records a request, sends it over Wi-Fi to the homelab and shows or speaks the reply. No phone app is planned. This is the firmware in the locked v0.1 bench prototype. Battery, charging, sleep, airplane mode and the v0.2 phone pairing are intentionally out of scope.

For text, use the existing Hermes gateway’s built-in API through Traefik: `POST /v1/chat/completions` on `hermes.home.local` over LAN HTTPS. Speech to text goes to `wyoming-whisper` on TCP 10300 and text to speech to the homelab TTS service (Kokoro on Wyoming) on TCP 10200, both plain LAN TCP with no TLS or authentication. Keep credentials out of Git and logs.

## Architecture (v0.1)

```mermaid
flowchart LR
    subgraph ESP32["ESP32 (device)"]
        Mic["SPH0645 I2S mic<br/>RX DIN27"]
        Bus["I2S0 full-duplex<br/>BCLK26/LRCLK25"]
        Amp["MAX98357A amp<br/>TX DIN13 + speaker"]
        Rec["Recorder<br/>hold Talk, stream while held"]
        UI["2.42-inch SSD1309 OLED + serial"]
        Store["ConversationStore<br/>bounded RAM"]
        Menu["Menu + Lock + Controls"]
        Player["AudioPlayer<br/>tones + TTS stream"]
    end
    subgraph Homelab["Homelab server"]
        STT["Whisper<br/>Wyoming :10300"]
        Agent["Hermes agent<br/>/v1/chat/completions"]
        TTS["Homelab TTS (Kokoro)<br/>Wyoming :10200"]
    end
    Mic --> Bus --> Rec
    Rec -->|"LAN TCP PCM chunks"| STT
    STT -->|"transcript"| Agent
    Store -->|"X-Hermes-Session-Id or prior turns"| Agent
    Agent -->|"reply text"| UI
    Agent -->|"reply text (on request)"| Player
    TTS -->|"audio-start/chunks/stop"| Player
    Player --> Bus --> Amp
    Menu --> UI
    Menu --> Store
```

Only capture, button/lock handling, display, tiny TTS/audio streaming and bounded conversation metadata run on the ESP32; no model fits on the device. The agent call uses verified HTTPS; Wyoming is plain TCP on the LAN.

**Server side.** `wyoming-whisper` (tiny-int8) and the homelab TTS service (Kokoro on Wyoming, 24 kHz 16-bit mono PCM) are spoken to directly with Wyoming events. `ttsHost`/`ttsPort`/`ttsVoice` configure the TTS service; empty `ttsHost` disables playback and tones. The firmware sends `ttsVoice` as a plain string, which the Kokoro Wyoming server ignores; select the voice server-side (e.g. `--voice`, default `af_heart`). Session continuation uses the gateway’s `X-Hermes-Session-Id` response header, sent back on later requests. That header is only used when `apiKey` is non-empty because the gateway rejects continuation without API-key auth; otherwise the firmware falls back to sending bounded prior turns in the request body.

**Audio boundary.** One pure `AudioSink` interface (`audio_out.h`) reaches tones and TTS playback; the device implementation is `I2sAudioOutput` (`amp.cpp`). `i2s_bus.cpp` owns the single I2S0 full-duplex setup (16 kHz, 32-bit stereo slots): mic RX DIN GPIO27 and amp TX DIN GPIO13 share BCLK GPIO26 and LRCLK GPIO25. Mono output samples are duplicated into both L/R slots because the amp’s GAIN/SD are open (stereo average). The microphone capture task only stops its task; the shared bus stays running for playback. `AudioPlayer` streams tones and TTS audio in non-blocking slices with a bounded 4096-sample pending ring; I2S writes use timeout 0 so button/lock polling is not blocked by audio.

**Status and tones.** Send tone on request start, receive tone on a finished reply, error tone for failures/Not sent/Delivery unknown/timeout/approval; staging and cancel are silent. On-screen results are concise pure-black text screens; short single-line replies keep the double-size layout. `Not sent` and `Delivery unknown` stay distinct, nothing is auto-retried, and a timed-out POST is reported as delivery unknown/check agent.

**Approval gap (documented, not faked).** The verified non-streaming `POST /v1/chat/completions` response carries only the final reply (plus `X-Hermes-Session-Id` and optional completed/partial/error headers). Gateway approval events (`approval.request`) exist only on streaming SSE (`stream: true`) or `/v1/runs`, where the run waits for approval and disconnect cancels it. This pass implements the achievable non-streaming mapping (HTTP errors, timeout, invalid reply, Not sent, Delivery unknown, incomplete Hermes flags) and the “Approval needed / Check agent” screen exists for a future signal, but no approval signal is synthesized from non-streaming HTTP failures. Likewise, because the endpoint is synchronous, “request received” is represented by the send tone and thinking pose rather than a separate server acknowledgement. Streaming/SSE and `/v1/runs` approval handling remain future work.

**Lock and conversations.** The slide switch on GPIO33 (active LOW = locked) is debounced like the buttons. Locking immediately cancels/discards any recording in progress without `audio-stop` (server discards the stream), stops playback and tones, closes the menu, disables Talk, and shows the Locked screen. Unlocking returns to home and never starts a recording; a Talk held across unlock is latched until released (`LockController`). Follow-ups keep the active conversation: `X-Hermes-Session-Id` when an API key is configured, otherwise up to 6 turns of prior user/assistant messages. After `followupTimeoutMinutes` of inactivity (default 15; Settings offers 5/15/60), the next request starts a new conversation while old ones remain in the recent list. Recent conversations are RAM-only (bounded 5 conversations, 6 turns each, 1024 chars per user/reply turn, 256-char session id) and reset on reboot; names are derived from the first request (up to 3 words, 16 ASCII chars). The active conversation name is preselected in Conversations and shown in Status.

**Menu and paging.** Hold Previous from home opens the Menu (Previous/Next move the highlight, Talk selects without recording). Main: Conversations, Settings, Status, Back. Settings: Volume, Conversation timeout, Talk Lock status, About, Back. Conversations browse and reopen recent chats, start a New chat, or go Back. Status shows Wi-Fi/agent readiness and the active chat name. Long replies get a derived headline (first sentence, max 21 chars); tapping Next enters page 1/N and advances, Previous pages back then to the headline then dismisses. Pages wrap text at 21 chars, two lines per screen, with `page/total` bottom-right.

**Playback and volume.** Speech never starts automatically. Holding Next on a long reply connects to the homelab TTS service, sends a standard `synthesize` event (`data_length` framing, optional voice), parses `audio-start`/`audio-chunk`/`audio-stop`, validates 8–48 kHz 16-bit mono/stereo, resamples streaming chunks to 16 kHz mono with a bounded linear resampler, and plays through the amp. Holding Next again toggles pause/resume; pause holds the Play object pose at zero level, audio drains briefly and network reading pauses. Playback runs at 10 Hz update with a smoothed level for the Play pose (no text over the animation); ending returns to the headline. Starting a recording pauses playback; starting a new request discards old playback. Volume 0–5 (Previous −, Next +, Talk confirm in Settings > Volume) scales tones/playback and is saved in NVS (`kaia`/`volume`). Empty `ttsHost` disables tones/playback gracefully and holding Next shows “Audio off / Set ttsHost”.

## Tools

- **Computer:** Arduino CLI builds/tests; host C++ tests run without hardware.
- **ESP32:** C++ with Arduino-ESP32 core, WiFi, NetworkClientSecure, HTTPClient, ArduinoJson, U8g2, Preferences (NVS), legacy I2S driver.
- **Pure testable modules:** `audio.*` (recorder/ring), `stt.*` (Wyoming STT), `tts.*` (synthesize framing, format parse, resampler/event stream), `chat.*` (Settings/Session/follow-ups), `conversation.*` (bounded store/naming/timeout), `reply.*` (headline/pages/pager), `menu.*` (menu state machine), `controls.*` (lock semantics), `audio_out.*` (tones/sink/volume), `ui.*` (Nebula/Vapor renderer).
- **Device-only modules:** `i2s_bus.*`, `mic.*`, `amp.*`, `playback.*`, `display.*`, `kaia.ino`.

## What is in v0.1

- **Typed path:** a serial line stages on the ESP32; hold Talk and release to send it. The same text is mirrored on screen, and Not sent vs Delivery unknown is preserved.
- **Voice in:** holding Talk with nothing staged records from the SPH0645 and streams to Whisper; silence detection, cancel and the shared full-duplex I²S bus are handled.
- **Status and tones:** send, receive and error tones, with concise screens for HTTP error, timeout, invalid reply, incomplete Hermes result, Not sent, Delivery unknown and the approval-needed state. Approval itself is not obtainable from the non-streaming endpoint (gap above), and nothing is resent automatically.
- **Lock and conversations:** the GPIO33 lock cancels any recording, stops audio, disables Talk and shows Locked; unlocking never records. Conversations keep a derived name, a timeout, a recent list with reopen and New chat, and a Settings menu.
- **Listen:** headline, Previous/Next paging with `1/2` indicators, hold Next for play/pause TTS on request only, Play pose with level, pause at zero, auto-return to the headline, starting a recording pauses playback, Volume 0–5 saved in NVS, and empty `ttsHost` disabling audio gracefully.

Earlier bench steps (v0.0.1–v0.0.4b) are folded into v0.1 and still behave as verified then.

## Persistence and safety

- **RAM:** recent conversations (bounded 5×6 turns, 1024 chars/turn) and current reply/view reset on reboot.
- **NVS:** only volume (`kaia`/`volume`); saving on Talk confirm.
- **Never automatic:** no automatic resend/retry, no automatic speech playback, no queue replay after reconnect, staged line cleared before the one POST.
- **Not sent vs Delivery unknown:** distinct screens/messages/tones; timeout and negative transport outcomes are delivery unknown; HTTP failures clear staged and never resend.

## Verification (v0.1 lock)

Ran on the bench host (no physical board attached):

- `bash scripts/test.sh` — passed all host suites: chat, audio, audio_out, tts, conversation, controls, menu, reply, UI.
- `bash scripts/build.sh` — compiled: **1,204,959 bytes (91%) flash** of 1,310,720; **118,976 bytes (36%) RAM** of 327,680; 208,704 bytes left for locals.
- `bash scripts/ui-preview.sh` — **66 state previews** written to `design/ui/shots/firmware-*.png` (including locked, menus, settings, conversations, reading 1/2 and 2/2, volume, approval, playing/paused).

## Remaining gaps / pending physical checks

- **Approval events:** not available on the non-streaming chat endpoint; requires streaming SSE (`approval.request`) or `/v1/runs` and approval-response UI/flow, deliberately deferred.
- **Request received:** no interim acknowledgement on the synchronous endpoint; represented by send tone + thinking pose.
- **Battery/charging/sleep/airplane/v0.2 pairing:** not implemented (no battery purchased; out of scope).
- **Physical validation pending:** real SPH0645 capture levels, MAX98357A output level/clarity and shared-bus behavior, OLED readability, button/lock ergonomics, TTS latency/pause behavior on hardware, and long-run stability have not been measured on the device.
- **Limitations:** TTS connect uses a 500 ms blocking LAN connect on the hold gesture before streaming (then non-blocking); pause keeps the TCP connection open and may lose audio if the server closes while paused; conversations are not persisted across reboot; session continuity header requires non-empty `apiKey`.
