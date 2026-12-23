#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace bloke {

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
};

bool validSettings(const Settings& settings);

struct HttpResult {
  // 0: no HTTP request sent; negative: delivery uncertain; positive: HTTP status.
  int status = 0;
  std::string body;
};

class Transport {
 public:
  virtual ~Transport() = default;
  virtual bool online() = 0;
  virtual HttpResult post(const Settings& settings, const std::string& body) = 0;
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
  std::string cancelStaged();
  bool hasStaged() const { return !staged_.empty(); }
  const std::string& staged() const { return staged_; }

 private:
  std::string post(const std::string& text);

  const Settings& settings_;
  Transport& transport_;
  LineInput input_;
  std::string staged_;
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

}  // namespace bloke
