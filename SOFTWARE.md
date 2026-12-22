# bloke — firmware through v0.0.3

The computer supplies the keyboard, USB power and a place to read logs. The ESP32 talks directly to one agent over Wi-Fi. No phone app or new server is planned.

For the first test, use the existing Hermes gateway’s built-in API through Traefik. Target only `POST /v1/chat/completions` on `hermes.home.local` over LAN HTTPS. Keep the dashboard separate and the API key out of Git. No custom backend.

## Architecture

```mermaid
flowchart LR
    PC[Computer] <-->|USB serial| ESP[ESP32]
    ESP <-->|HTTPS over Wi-Fi| Agent[AI agent]
    ESP -->|SPI from v0.0.2| OLED[Inland OLED]
    Keys[Talk and Previous] -->|From v0.0.3| ESP
```

## Tools

- **Computer:** Arduino CLI to build, upload and monitor serial at 115200 baud. Select the ESP32 port explicitly.
- **ESP32:** C++ with the Arduino-ESP32 core. Use WiFi, NetworkClientSecure and HTTPClient for verified HTTPS, and ArduinoJson for requests and replies.
- **Display and buttons:** U8g2 for the seven-pin SPI screen. Use internal pull-ups and ignore switch bounce so a single press counts once.

Before the first exchange, confirm the agent address, model, authentication and trusted certificate. Keep credentials out of Git and logs. Pin the tested board profile and library versions once verified.

## Build in steps

- **v0.0.1 — Type and send.** Enter sends a question. Print the real reply over USB. With Wi-Fi off, show “Not sent.”
- **v0.0.2 — Mirror the reply.** Show the same short answer on the OLED. Check wrapping and the first and last characters.
- **v0.0.3 — Let the buttons decide.** Enter now stages the question without sending it. Release Talk to send once, or press Previous while holding Talk to discard it.

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Ready: Type question and press Enter
    Ready --> Holding: Press Talk
    Holding --> Cancelled: Press Previous
    Cancelled --> Idle: Release Talk without sending
    Holding --> Sending: Release Talk once
    Sending --> Idle: Show reply or delivery status
```

If the connection drops after a request may have left the device, show “Delivery unknown.” Never resend automatically.

See [hardware phases and parts](design/HARDWARE.md). v0.0.1–v0.0.3 are implemented; see [README](README.md) for the bench procedure. Physical OLED and button checks remain separate from host tests and compilation.
