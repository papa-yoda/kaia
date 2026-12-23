#pragma once

#include "chat.h"

// Copy this file to secrets.h (Git-ignored), then rebuild locally.
// Never commit secrets.h or share compiled firmware: both contain credentials.
// With no secrets.h, the sketch stays unconfigured and does not enable Wi-Fi.
// Keep rootCa empty until you install the endpoint's real trusted root CA.
// Do not use setInsecure(), a server leaf certificate, or a placeholder CA.
static bloke::Settings configuredSettings() {
  bloke::Settings settings;
  settings.ssid = "";          // Wi-Fi network name.
  settings.wifiPassword = "";  // Empty only for an intentionally open network.
  settings.host = "";          // DNS hostname only, without https:// or a path.
  settings.port = 443;
  settings.path = "/v1/chat/completions";  // Leading slash; no redirects followed.
  settings.model = "";         // Exact model identifier accepted by your service.
  settings.apiKey = "";        // Empty explicitly selects no authentication.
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
  // settings.rootCa = R"PEM(-----BEGIN CERTIFICATE-----
  // ... complete trusted root CA, obtained securely from its issuer ...
  // -----END CERTIFICATE-----
  // )PEM";
  return settings;
}

// Bench operation (only after hardware approval and upload):
// - Open serial at 115200 baud; choose newline (LF) or CRLF.
// - Wi-Fi and NTP must be available before a question can be sent over HTTPS.
// - Each newline submits one independent question; nothing is queued or retried.
// - Before Wi-Fi/time readiness the question is discarded as "Not sent."
// - For "Delivery unknown", check the agent before manually repeating a question.
// - Responses are capped at 16 KiB, including chunked responses. Oversize or
//   incomplete response bodies are discarded, never printed as a valid reply.
