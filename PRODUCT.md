# kaia

A pocket-sized walkie-talkie for your AI agent. Read quick results or listen to detailed answers.

**v0.1 is locked: the bench prototype.** It lives on a breadboard, runs from USB power and has a working microphone, speaker, 2.42-inch screen, three buttons and a lock switch. There is no battery or case yet.

## v0.1 — Talk, follow up and listen (locked)

- Hold Talk to record and release to send over Wi-Fi. Press Previous to discard before sending.
- Hear a tone and read the reply on the 2.42-inch screen. Longer replies start with a headline; tap Next to page through, or hold Next to hear the whole answer. Nothing plays aloud on its own.
- If Wi-Fi drops, distinguish “Not sent” from “Delivery unknown.” Never resend automatically.
- Follow-ups stay in the same conversation until a timeout you pick in Settings. Recent chats can be reopened from the menu, and the lock switch disables Talk and discards any recording in progress.
- Adjust the volume in Settings. It is the only setting kept across a reboot.

Still bench-only: USB power, no battery, no enclosure, and setup means rebuilding the firmware with your own secrets file.

## v0.2 — Set up and switch agents

- Scan a QR code or enter a pairing code in your phone’s browser. Set up Wi-Fi and verify the agent connection. No app required.
- Save Wi-Fi networks and reconnect automatically. Use kaia without a phone anywhere Wi-Fi reaches your agent.
- Save and switch between OpenAI-compatible chat providers, including Ollama. Available actions depend on the agent.
- Update settings without resetting kaia. Revoke access if it’s lost.

## v1.0 — Carry it every day

- Check battery and connection status on the home screen. Get a low-battery warning and recharge over USB-C.
- Sleep with the screen and microphone off. Wake with a button press. Airplane mode disables wireless connections and Talk.
- Target 3–5 days per charge with light use: 20 short commands and 5 minutes of playback per day.

**Outside v1:** cellular service, always-on listening, offline AI, a touchscreen, a camera, music playback, phone notifications and conversation folders or search.
