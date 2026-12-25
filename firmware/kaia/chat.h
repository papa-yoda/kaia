#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kaia {

constexpr std::size_t kMaxInputBytes = 512;
enum class LineEvent { None, Ready, Rejected };

class LineInput {
 public:
  LineEvent push(char byte);
  const std::string& text() const { return text_; }

 private:
  std::string pending_;
  std::string text_;
  bool overflow_ = false;
};

struct ChatMessage {
  std::string role;     // "user" or "assistant"
  std::string content;
};

struct Settings {
  const char* ssid = "";
  const char* wifiPassword = "";
  const char* host = "";
  uint16_t port = 443;
  const char* path = "/v1/chat/completions";
  const char* model = "";
  const char* apiKey = "";  // Empty explicitly selects an unauthenticated endpoint.
  const char* rootCa = "";
  const char* dns1 = "";  // Optional static DNS server; empty keeps DHCP-provided DNS.
  const char* hostIp = "";  // Optional IPv4 literal for host; bypasses DNS lookup.
  // Object-screen atmosphere: "nebula" (default) or "vapor". Text screens
  // and all behaviour are identical; empty or unknown values use Nebula.
  const char* uiTheme = "nebula";
  // Wyoming speech-to-text endpoint: plain TCP on the LAN, no TLS or
  // authentication. Empty wyomingHost disables voice; the typed flow is
  // unaffected. wyomingModel and wyomingLanguage are optional hints in the
  // transcribe event; empty lets the server use its own defaults.
  const char* wyomingHost = "";
  uint16_t wyomingPort = 10300;
  const char* wyomingModel = "";
  const char* wyomingLanguage = "";
  // Wyoming text-to-speech (homelab Kokoro TTS, 24 kHz PCM): plain LAN TCP,
  // port 10200 by default. Empty ttsHost disables playback and tones
  // gracefully; replies remain readable and the typed flow still works.
  // ttsVoice is an optional hint, but the Kokoro server ignores a plain
  // string; select the voice server-side.
  const char* ttsHost = "";
  uint16_t ttsPort = 10200;
  const char* ttsVoice = "";
  // Inactivity minutes before the next request starts a new conversation.
  // Values <= 0 fall back to 15 minutes in the firmware.
  int followupTimeoutMinutes = 15;
};

bool validSettings(const Settings& settings);
bool wyomingEnabled(const Settings& settings);
bool ttsEnabled(const Settings& settings);

struct HttpResult {
  // 0: no HTTP request sent; negative: delivery uncertain; positive: HTTP status.
  int status = 0;
  std::string body;
  // Response X-Hermes-Session-Id, valid when non-empty (bounded to 256).
  std::string sessionId;
  bool timedOut = false;
  bool hermesCompleted = true;
  bool hermesPartial = false;
  std::string hermesError;

  HttpResult() = default;
  HttpResult(int statusCode, std::string responseBody)
      : status(statusCode), body(std::move(responseBody)) {}
  HttpResult(int statusCode, std::string responseBody,
             std::string responseSessionId)
      : status(statusCode),
        body(std::move(responseBody)),
        sessionId(std::move(responseSessionId)) {}
};

class Transport {
 public:
  virtual ~Transport() = default;
  virtual bool online() = 0;
  virtual HttpResult post(const Settings& settings, const std::string& body) = 0;
  // Optional session-aware overload. Simple test transports can keep
  // implementing post(settings, body); the default forwards there.
  virtual HttpResult post(const Settings& settings, const std::string& body,
                          const std::string& sessionId) {
    (void)sessionId;
    return post(settings, body);
  }
};

class Session {
 public:
  Session(const Settings& settings, Transport& transport)
      : settings_(settings), transport_(transport) {}
  // Completed valid lines are staged, not sent; staging works offline.
  std::string receive(char byte);
  // Sends the staged line once, then clears it whatever the outcome.
  // Never retries or replays. Empty when nothing is staged.
  std::string sendStaged();
  // Follow-up variant: history is sent as prior messages unless a usable
  // Hermes session id continues server-side history. The active line is
  // still cleared before the one explicit POST.
  std::string sendStaged(const std::vector<ChatMessage>& history,
                         const std::string& sessionId);
  std::string cancelStaged();
  bool hasStaged() const { return !staged_.empty(); }
  const std::string& staged() const { return staged_; }
  // Response session id captured from the last POST (empty if none).
  const std::string& responseSessionId() const { return responseSessionId_; }
  // Reply body from the last successful reply, valid after sendStaged().
  const std::string& lastReply() const { return lastReply_; }

 private:
  std::string post(const std::string& text,
                   const std::vector<ChatMessage>& history,
                   const std::string& sessionId);

  const Settings& settings_;
  Transport& transport_;
  LineInput input_;
  std::string staged_;
  std::string responseSessionId_;
  std::string lastReply_;
};

enum class TalkAction { None, Send, Cancel };

// Pure Talk/Previous edge logic; firmware feeds only debounced stable edges.
class TalkController {
 public:
  // A Talk press holds only when a line is staged; releasing a hold sends once.
  TalkAction talkChanged(bool pressed, bool hasStaged);
  // Previous cancels only while Talk is held and a line is staged.
  TalkAction previousPressed(bool hasStaged);

 private:
  bool holding_ = false;
};

}  // namespace kaia
