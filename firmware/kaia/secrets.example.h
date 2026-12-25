#pragma once

#include "chat.h"

// Copy this file to secrets.h (Git-ignored), then rebuild locally.
// Never commit secrets.h or share compiled firmware: both contain credentials.
// With no secrets.h, the sketch stays unconfigured and does not enable Wi-Fi.
// Keep rootCa empty until you install the endpoint's real trusted root CA.
// Do not use setInsecure(), a server leaf certificate, or a placeholder CA.
static kaia::Settings configuredSettings() {
  kaia::Settings settings;
  settings.ssid = "";          // Wi-Fi network name.
  settings.wifiPassword = "";  // Empty only for an intentionally open network.
  settings.host = "";          // DNS hostname only, without https:// or a path.
  settings.port = 443;
  settings.path = "/v1/chat/completions";  // Leading slash; no redirects followed.
  settings.model = "";         // Exact model identifier accepted by your service.
  settings.apiKey = "";        // Empty explicitly selects no authentication.
                               // Non-empty also enables X-Hermes-Session-Id
                               // conversation continuity on the gateway.
  settings.rootCa = "";        // Replace with the full PEM trusted root CA below.
  settings.dns1 = "";          // Optional static DNS IPv4 (e.g. "192.168.86.229");
                               // empty keeps the DHCP-provided DNS server.
  settings.hostIp = "";        // Optional IPv4 literal for host (e.g. "192.168.86.10");
                               // bypasses DNS; TLS still verifies host's certificate.
  settings.uiTheme = "nebula";  // "nebula" (default) or "vapor" object screen.
  // Wyoming speech-to-text: plain LAN TCP, no TLS or authentication.
  // Empty wyomingHost disables voice; the typed flow still works.
  settings.wyomingHost = "";      // DNS hostname or IPv4 of a Wyoming server.
  settings.wyomingPort = 10300;   // wyoming-whisper's default port.
  settings.wyomingModel = "";     // Optional; empty lets the server choose.
  settings.wyomingLanguage = "";  // Optional (e.g. "en"); empty: server default.
  // Wyoming text-to-speech (homelab Kokoro TTS, 24 kHz PCM): plain LAN TCP,
  // no TLS or authentication. Empty ttsHost disables playback and status
  // tones gracefully; longer replies stay readable on screen and the typed
  // flow still works.
  settings.ttsHost = "";          // DNS hostname or IPv4 of a Wyoming TTS server.
  settings.ttsPort = 10200;       // Homelab TTS port (Kokoro on Wyoming).
  settings.ttsVoice = "";         // Empty: server default. Set voice server-side.
  // Inactivity minutes before the next request starts a new conversation.
  // 5, 15 or 60 are offered in Settings; values <= 0 fall back to 15.
  settings.followupTimeoutMinutes = 15;
  // settings.rootCa = R"PEM(-----BEGIN CERTIFICATE-----
  // ... complete trusted root CA, obtained securely from its issuer ...
  // -----END CERTIFICATE-----
  // )PEM";
  return settings;
}

// Bench operation (only after hardware approval and upload):
// - Open serial at 115200 baud; choose newline (LF) or CRLF.
// - Wi-Fi and NTP must be available before a question can be sent over HTTPS.
// - Each newline stages one independent question; nothing is queued or retried.
// - Before Wi-Fi/time readiness the question is discarded as "Not sent."
// - For "Delivery unknown" or "Request timed out", check the agent before
//   manually repeating a question. Never resent automatically.
// - Responses are capped at 16 KiB, including chunked responses. Oversize or
//   incomplete response bodies are discarded, never printed as a valid reply.
// - Speak full replies only on request: hold Next on a long reply. Speech
//   never plays automatically.
// - Volume (0..5) is saved in NVS; recent conversations are RAM-only and
//   reset when the device reboots.
