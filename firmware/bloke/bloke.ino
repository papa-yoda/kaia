#include <Arduino.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>
#include <ctime>
#include <esp_sntp.h>

#include "audio.h"
#include "chat.h"
#include "display.h"
#include "stt.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
static bloke::Settings configuredSettings() { return {}; }
#endif

namespace {
constexpr size_t kMaxResponseBytes = 16384;
constexpr uint16_t kHttpTimeoutMs = 10000;
constexpr unsigned long kBodyDeadlineMs = 20000;
constexpr time_t kEarliestValidTime = 1735689600;  // 2025-01-01 UTC.

const bloke::Settings settings = configuredSettings();
bool timeSyncStarted = false;
bool timeSynchronized = false;
bool timeSyncReported = false;

// Set by the Wi-Fi event task; read and cleared by loop() only. No credentials.
volatile uint8_t lastDisconnectReason = 0;

// Static DNS override. Parsed once in setup(); applied by loop() only after
// Wi-Fi connects, because WiFi.setDNS is rejected while STA is not started.
// Reapplied after every reconnect; DHCP-provided DNS remains the fallback.
IPAddress staticDns;
bool staticDnsWanted = false;
bool staticDnsApplied = false;

// Talk sends the staged line on release; Previous cancels it. Both are
// INPUT_PULLUP and active LOW. GPIO19 doubles as hardware SPI MISO, which is
// why the OLED uses the software SPI constructor in display.cpp.
constexpr uint8_t kPinTalk = 19;
constexpr uint8_t kPinPrevious = 17;
constexpr unsigned long kDebounceMs = 40;

// Nonblocking debouncer: loop() polls every pass; a new raw level must hold
// for kDebounceMs before it becomes a stable edge. millis() subtraction is
// wrap-safe.
class DebouncedButton {
 public:
  explicit DebouncedButton(uint8_t pin) : pin_(pin) {}

  void begin() {
    pinMode(pin_, INPUT_PULLUP);
    stable_ = digitalRead(pin_);
    lastRaw_ = stable_;
    rawChangedAt_ = millis();
  }

  // Returns true exactly once per stable edge; pressed gets the new state.
  bool poll(bool& pressed) {
    const bool raw = digitalRead(pin_);
    const unsigned long now = millis();
    if (raw != lastRaw_) {
      lastRaw_ = raw;
      rawChangedAt_ = now;
    }
    if (raw != stable_ && now - rawChangedAt_ >= kDebounceMs) {
      stable_ = raw;
      pressed = (stable_ == LOW);
      return true;
    }
    return false;
  }

 private:
  uint8_t pin_;
  int stable_ = HIGH;
  int lastRaw_ = HIGH;
  unsigned long rawChangedAt_ = 0;
};

bloke::OledDisplay display;
bloke::TalkController talkController;
DebouncedButton talkButton(kPinTalk);
DebouncedButton previousButton(kPinPrevious);

// Serial and OLED mirror each other. A reply gets the status layout so the
// header bar distinguishes it from prompts and error lines.
void printAndShow(const std::string& output) {
  if (output.empty()) return;
  Serial.write(reinterpret_cast<const uint8_t*>(output.data()), output.size());
  constexpr char kReplyPrefix[] = "Reply:\n";
  constexpr size_t kReplyPrefixLen = sizeof(kReplyPrefix) - 1;
  if (output.compare(0, kReplyPrefixLen, kReplyPrefix) == 0) {
    display.showStatus("Reply", output.substr(kReplyPrefixLen));
  } else {
    display.show(output);
  }
}

void applyStaticDns() {
  if (!staticDnsWanted || staticDnsApplied ||
      WiFi.status() != WL_CONNECTED) {
    return;
  }
  if (WiFi.setDNS(staticDns)) {
    staticDnsApplied = true;
    Serial.printf("DNS: using static server %s.\n", staticDns.toString().c_str());
  }
}

void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  // Runs on the Wi-Fi event task; only records the reason for loop() to print.
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    lastDisconnectReason = info.wifi_sta_disconnected.reason;
  }
}

const char* wifiStatusName(wl_status_t status) {
  switch (status) {
    case WL_IDLE_STATUS: return "idle";
    case WL_NO_SSID_AVAIL: return "network not found";
    case WL_CONNECTED: return "connected";
    case WL_CONNECT_FAILED: return "connect failed";
    case WL_CONNECTION_LOST: return "connection lost";
    case WL_DISCONNECTED: return "disconnected";
    default: return "unknown";
  }
}

// One concise line per Wi-Fi state change; the IP is the only network detail.
// The OLED mirrors the same transition.
void reportWiFi() {
  static wl_status_t lastStatus = static_cast<wl_status_t>(-1);
  const wl_status_t status = WiFi.status();
  if (status == lastStatus) return;
  lastStatus = status;
  if (status == WL_CONNECTED) {
    lastDisconnectReason = 0;
    applyStaticDns();
    Serial.print("Wi-Fi connected. IP: ");
    Serial.println(WiFi.localIP());
    Serial.printf("DNS: current server %s.\n", WiFi.dnsIP().toString().c_str());
    display.showStatus("Wi-Fi", std::string("connected\n") +
                                WiFi.localIP().toString().c_str());
    return;
  }
  staticDnsApplied = false;  // Reapply after the next connection.
  display.showStatus("Wi-Fi", wifiStatusName(status));
  Serial.print("Wi-Fi ");
  Serial.print(wifiStatusName(status));
  if (lastDisconnectReason) {
    Serial.print(" (reason: ");
    Serial.print(WiFi.STA.disconnectReasonName(
        static_cast<wifi_err_reason_t>(lastDisconnectReason)));
    Serial.print(')');
    lastDisconnectReason = 0;
  }
  Serial.println('.');
}

bool clockReady() {
  if (timeSyncStarted && !timeSynchronized &&
      sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
    timeSynchronized = true;
  }
  return timeSynchronized && std::time(nullptr) >= kEarliestValidTime;
}

// Decode the response ourselves: HTTPClient's chunk header String is unbounded,
// and its unknown-length body reader can wait forever on an idle connection.
// Both payload and chunk framing have explicit bounds here.
class ResponseBody {
 public:
  explicit ResponseBody(NetworkClientSecure& client)
      : client_(client), started_(millis()) {}

  bool read(HTTPClient& http, std::string& body) {
    const String encoding = http.header("Content-Encoding");
    if (encoding.length() && !encoding.equalsIgnoreCase("identity")) return false;
    const String transfer = http.header("Transfer-Encoding");
    if (transfer.equalsIgnoreCase("chunked")) {
      for (;;) {
        std::string line;
        if (!readLine(line)) return false;
        size_t count = 0;
        size_t digits = 0;
        for (char byte : line) {
          if (byte == ';') break;  // Bounded chunk extensions are ignored.
          int value = byte >= '0' && byte <= '9' ? byte - '0' :
                      byte >= 'a' && byte <= 'f' ? byte - 'a' + 10 :
                      byte >= 'A' && byte <= 'F' ? byte - 'A' + 10 : -1;
          if (value < 0 || count > kMaxResponseBytes / 16) return false;
          count = count * 16 + static_cast<size_t>(value);
          if (count > kMaxResponseBytes - body.size()) return false;
          ++digits;
        }
        if (!digits) return false;
        if (!count) {
          do {
            if (!readLine(line)) return false;
          } while (!line.empty());  // Consume bounded trailers before success.
          return true;
        }
        if (!readExact(count, body) || next() != '\r' || next() != '\n') {
          return false;
        }
      }
    }
    if (transfer.length() && !transfer.equalsIgnoreCase("identity")) return false;
    const int length = http.getSize();
    if (length >= 0) return readExact(static_cast<size_t>(length), body);
    for (;;) {
      const int byte = next();
      if (byte < 0) {
        return !expired() && !client_.connected() && client_.available() == 0;
      }
      if (body.size() == kMaxResponseBytes) return false;
      body += static_cast<char>(byte);
    }
  }

 private:
  bool expired() const { return millis() - started_ >= kBodyDeadlineMs; }
  int next() {
    while (!expired()) {
      if (client_.available() > 0) return client_.read();
      if (!client_.connected()) return -1;
      delay(1);
    }
    return -1;
  }
  bool readExact(size_t count, std::string& body) {
    if (count > kMaxResponseBytes - body.size()) return false;
    while (count--) {
      const int byte = next();
      if (byte < 0) return false;
      body += static_cast<char>(byte);
    }
    return true;
  }
  bool readLine(std::string& line) {
    line.clear();
    while (line.size() < 128 && framingBytes_ < 4096) {
      const int byte = next();
      if (byte < 0) return false;
      ++framingBytes_;
      if (byte == '\n') {
        if (line.empty() || line.back() != '\r') return false;
        line.pop_back();
        return true;
      }
      line += static_cast<char>(byte);
    }
    return false;
  }
  NetworkClientSecure& client_;
  unsigned long started_;
  size_t framingBytes_ = 0;
};

// Runs once per failed TLS connect. Prints only safe network facts — resolved
// IP, UTC clock state, plain TCP reachability — never credentials or request
// data. Distinguishes a network/TCP failure from a TLS-handshake failure.
void reportTlsDiagnostics(const bloke::Settings& config) {
  IPAddress ip;
  if (WiFi.hostByName(config.host, ip)) {
    Serial.printf("Diag: DNS %s -> %s\n", config.host, ip.toString().c_str());
  } else {
    Serial.printf("Diag: DNS lookup failed for %s\n", config.host);
  }

  if (clockReady()) {
    const time_t now = std::time(nullptr);
    struct tm utc {};
    gmtime_r(&now, &utc);
    char stamp[24] = {0};
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &utc);
    Serial.printf("Diag: UTC %s\n", stamp);
  } else {
    Serial.println("Diag: UTC time not synchronized.");
  }

  WiFiClient plain;
  if (plain.connect(config.host, config.port, 3000)) {
    Serial.printf("Diag: plain TCP %s:%u connected (no data sent).\n",
                  config.host, config.port);
    plain.stop();
  } else {
    Serial.printf("Diag: plain TCP %s:%u failed (3000 ms timeout).\n",
                  config.host, config.port);
  }
}

// DNS bypass: when hostIp is a valid IPv4 literal, the TCP connection goes
// straight to that address; TLS still uses host for SNI and certificate
// verification. An empty or invalid hostIp falls back to a normal connect.
class HostIpSecureClient : public NetworkClientSecure {
 public:
  using NetworkClientSecure::connect;  // Keep the other overloads visible.

  void setHostIp(const char* hostIp) { hostIp_ = hostIp; }

  int connect(const char* host, uint16_t port, int32_t timeout) override {
    _timeout = timeout;
    IPAddress ip;
    if (hostIp_ && *hostIp_ && ip.fromString(hostIp_)) {
      return NetworkClientSecure::connect(ip, port, host, _CA_cert, _cert,
                                          _private_key);
    }
    return NetworkClientSecure::connect(host, port, timeout);
  }

 private:
  const char* hostIp_ = nullptr;
};

class HttpsTransport final : public bloke::Transport {
 public:
  bool online() override {
    return WiFi.status() == WL_CONNECTED && clockReady();
  }

  bloke::HttpResult post(const bloke::Settings& config,
                         const std::string& body) override {
    bloke::HttpResult result;
    if (!bloke::validSettings(config) || !online()) return result;

    HostIpSecureClient client;
    client.setHostIp(config.hostIp);
    client.setCACert(config.rootCa);
    client.setHandshakeTimeout(10);  // Seconds, unlike HTTPClient's timeout.
    HTTPClient http;
    http.setConnectTimeout(kHttpTimeoutMs);
    http.setTimeout(kHttpTimeoutMs);
    http.setReuse(false);
    http.setAcceptEncoding("identity");
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    if (!http.begin(client, config.host, config.port, config.path, true)) {
      Serial.println("Not sent. HTTP begin failed (invalid URL or port).");
      return result;
    }

    // Complete TLS verification before POST: failure here is definitely unsent.
    // HTTPClient reuses this verified connection for the one explicit POST.
    if (!client.connect(config.host, config.port, kHttpTimeoutMs)) {
      // mbedTLS error text and numeric code only; no credentials or request data.
      char error[100] = "unavailable";
      const int code = client.lastError(error, sizeof(error));
      Serial.printf("Not sent. TLS connect failed: %s (mbedTLS %d)\n", error, code);
      reportTlsDiagnostics(config);
      http.end();
      return result;
    }
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Accept", "application/json");
    const char* responseHeaders[] = {"Transfer-Encoding", "Content-Encoding"};
    http.collectHeaders(responseHeaders, 2);
    if (config.apiKey && *config.apiKey) {
      http.addHeader("Authorization", String("Bearer ") + config.apiKey);
    }

    // From this point onward a failure can no longer prove non-delivery.
    // No redirects, automatic retries, retained questions, or resends.
    const int status = http.POST(String(body.c_str()));
    result.status = status > 0 ? status : (status < 0 ? status : -1);
    if (status > 0) {
      ResponseBody response(client);
      if (!response.read(http, result.body)) {
        result.body.clear();  // Never parse or expose a partial response.
      }
    }
    http.end();
    return result;
  }
};

HttpsTransport transport;
bloke::Session session(settings, transport);

// Voice path (v0.0.4a): holding Talk with nothing staged records from the
// audio stub and streams PCM straight to a Wyoming speech-to-text server over
// plain LAN TCP. The typed hold-to-send path above is unchanged.
bloke::StubAudioSource audioSource;
bloke::Recorder recorder(audioSource);
WiFiClient wyomingClient;
enum class VoiceState { Idle, Recording };
VoiceState voiceState = VoiceState::Idle;
unsigned long recordStartedMs = 0;

constexpr std::size_t kAudioChunkBytes = 1024;  // 512 samples = 32 ms.
constexpr int kWyomingConnectTimeoutMs = 3000;
constexpr unsigned long kTranscriptDeadlineMs = 30000;

bool voiceEnabled() {
  return bloke::validSettings(settings) && settings.wyomingHost &&
         *settings.wyomingHost;
}

bool writeAll(const uint8_t* data, std::size_t size) {
  std::size_t sent = 0;
  while (sent < size) {
    if (!wyomingClient.connected()) return false;
    const std::size_t n = wyomingClient.write(data + sent, size - sent);
    if (!n) return false;
    sent += n;
  }
  return true;
}

bool writeAll(const std::string& frame) {
  return writeAll(reinterpret_cast<const uint8_t*>(frame.data()),
                  frame.size());
}

// A failure while recording happens before audio-stop: the server cannot
// have a complete stream, so the clip is provably Not sent.
void failVoice() {
  voiceState = VoiceState::Idle;
  recorder.previousPressed();
  wyomingClient.stop();
  printAndShow(bloke::failedTranscription(false).message);
}

// Press: start capture, connect, send transcribe + audio-start.
void startVoice() {
  if (recorder.talkChanged(true) != bloke::RecordAction::Start) {
    display.show("Audio source\nunavailable.");
    return;
  }
  if (!wyomingClient.connect(settings.wyomingHost, settings.wyomingPort,
                             kWyomingConnectTimeoutMs)) {
    failVoice();
    return;
  }
  if (!writeAll(bloke::wyomingTranscribe(settings.wyomingModel,
                                         settings.wyomingLanguage)) ||
      !writeAll(bloke::wyomingAudioStart())) {
    failVoice();
    return;
  }
  voiceState = VoiceState::Recording;
  recordStartedMs = millis();
  Serial.println("Recording. Release Talk to transcribe; Previous cancels.");
  display.show("Recording...\nRelease to send\nPrevious cancels");
}

// While holding: stream PCM chunks as audio-chunk events, paced in real time.
void pumpVoice() {
  if (!wyomingClient.connected()) {
    failVoice();
    return;
  }
  const unsigned long elapsedMs = millis() - recordStartedMs;  // Wrap-safe.
  const uint64_t dueBytes =
      static_cast<uint64_t>(elapsedMs) * bloke::kAudioBytesPerSecond / 1000;
  uint8_t pcm[kAudioChunkBytes];
  while (recorder.streamed() < dueBytes) {
    const std::size_t bytes = recorder.read(pcm, sizeof(pcm));
    if (!bytes) break;
    if (!writeAll(bloke::wyomingAudioChunk(pcm, bytes))) {
      failVoice();
      return;
    }
  }
}

// Release: end the stream with audio-stop, read events until the transcript,
// stage it through the same Session path as a typed line and send it once.
void finishVoice() {
  voiceState = VoiceState::Idle;
  recorder.talkChanged(false);  // Finish: capture stops exactly once.
  display.show("Sending...");
  // Once audio-stop has left, every further failure is Delivery unknown.
  if (!writeAll(bloke::wyomingAudioStop())) {
    wyomingClient.stop();
    printAndShow(bloke::failedTranscription(false).message);
    return;
  }
  Serial.println("Audio sent. Waiting for transcript.");
  bloke::WyomingParser parser;
  std::string transcriptData;
  bool transportFailed = false;
  const unsigned long deadline = millis() + kTranscriptDeadlineMs;
  char received[512];
  while (transcriptData.empty() && !transportFailed &&
         static_cast<long>(millis() - deadline) < 0) {
    const int n =
        wyomingClient.read(reinterpret_cast<uint8_t*>(received),
                           sizeof(received));
    if (n > 0) {
      parser.feed(received, static_cast<std::size_t>(n));
      bloke::WyomingEvent event;
      while (parser.next(event)) {
        // transcript-start/chunk/stop and unknown events are ignored.
        if (event.type == "transcript") transcriptData = event.data;
      }
      transportFailed = parser.failed();
    } else if (!wyomingClient.connected()) {
      transportFailed = true;
    } else {
      delay(1);
    }
  }
  wyomingClient.stop();
  if (transcriptData.empty()) {
    // Includes a clean stream with no transcript: the audio left the device,
    // so the outcome is unknowable either way.
    printAndShow(bloke::failedTranscription(true).message);
    return;
  }
  const bloke::Transcription transcription =
      bloke::transcriptFromData(transcriptData);
  if (!transcription.ok) {
    printAndShow(transcription.message);
    return;
  }
  Serial.print("Transcript: ");
  Serial.println(transcription.transcript.c_str());
  for (char byte : transcription.transcript) session.receive(byte);
  session.receive('\n');
  if (!session.hasStaged()) {  // Rejected by input validation.
    printAndShow("Invalid reply. No automatic resend.\n");
    return;
  }
  printAndShow(session.sendStaged());
}

// Previous while recording: close without audio-stop; the server discards
// the unfinished stream. Nothing counts as sent.
void cancelVoice() {
  voiceState = VoiceState::Idle;
  recorder.previousPressed();
  wyomingClient.stop();
  printAndShow("Cancelled.\n");
}
}  // namespace

void setup() {
  Serial.begin(115200);
  display.begin();
  display.show("bloke\nbooting...");
  talkButton.begin();
  previousButton.begin();
  if (!bloke::validSettings(settings)) {
    Serial.println("Not sent. Configure secrets.h; Wi-Fi is disabled.");
    display.show("Configure secrets.h\nWi-Fi disabled.");
    return;
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  if (settings.dns1 && *settings.dns1) {
    // Static DNS override for networks whose DHCP DNS cannot resolve the host.
    // WiFi.setDNS needs a running STA, so it is applied after the first
    // connection in reportWiFi()/loop(), not here.
    if (staticDns.fromString(settings.dns1)) {
      staticDnsWanted = true;
    } else {
      Serial.printf("DNS: invalid dns1 '%s'; using DHCP-provided DNS.\n",
                    settings.dns1);
    }
  }
  WiFi.onEvent(onWiFiEvent, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.setAutoReconnect(true);  // Reconnect Wi-Fi only; never resend a question.
  WiFi.begin(settings.ssid, settings.wifiPassword);
  Serial.println("Waiting for Wi-Fi and NTP time. Input uses LF or CRLF.");
  display.showStatus("Wi-Fi", "connecting...");
}

void loop() {
  if (bloke::validSettings(settings)) {
    reportWiFi();
    applyStaticDns();  // Retries until WiFi.setDNS accepts the static server.
    if (WiFi.status() == WL_CONNECTED && !timeSyncStarted) {
      configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
      timeSyncStarted = true;
      Serial.println("NTP: waiting for time sync.");
      display.showStatus("NTP", "syncing time...");
    }
  }
  clockReady();
  if (clockReady() && !timeSyncReported) {
    timeSyncReported = true;
    Serial.println("NTP: time synchronized. Ready.");
    display.showStatus("Ready", "Type a question\non Serial, then\nhold Talk to send.");
  }

  // Talk/Previous edges. A staged line keeps the typed hold-to-send flow;
  // with nothing staged, Talk records and streams to the Wyoming server.
  bool pressed = false;
  if (talkButton.poll(pressed)) {
    if (pressed) {
      talkController.talkChanged(true, session.hasStaged());
      if (session.hasStaged()) {
        display.show("Hold Talk\nRelease to send\nPrevious cancels");
      } else if (voiceEnabled()) {
        startVoice();
      } else {
        display.show("Type a question first.");
      }
    } else if (voiceState == VoiceState::Recording) {
      finishVoice();
    } else if (talkController.talkChanged(false, session.hasStaged()) ==
               bloke::TalkAction::Send) {
      display.show("Sending...");
      printAndShow(session.sendStaged());
    }
  }
  if (previousButton.poll(pressed) && pressed) {
    if (voiceState == VoiceState::Recording) {
      cancelVoice();
    } else if (talkController.previousPressed(session.hasStaged()) ==
               bloke::TalkAction::Cancel) {
      printAndShow(session.cancelStaged());
    }
  }
  if (voiceState == VoiceState::Recording) pumpVoice();

  while (Serial.available() > 0) {
    printAndShow(session.receive(static_cast<char>(Serial.read())));
  }
  delay(1);
}
