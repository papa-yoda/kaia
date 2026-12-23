#include <Arduino.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>
#include <ctime>
#include <esp_sntp.h>

#include "audio.h"
#include "chat.h"
#include "display.h"
#include "mic.h"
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

// Messages stay on screen until Previous is pressed or this timeout expires.
constexpr unsigned long kMessageHoldMs = 15000;
bool hadConnection = false;
float listenLevel = 0.0f;
bool messageVisible = false;
unsigned long messageShownMs = 0;

// Serial and OLED mirror each other: the serial text is byte-identical to
// earlier revisions, while the OLED renders the matching text screen.
void printAndShow(const std::string& output) {
  if (output.empty()) return;
  Serial.write(reinterpret_cast<const uint8_t*>(output.data()), output.size());
  display.showResult(output);
  messageVisible = true;
  messageShownMs = millis();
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
    hadConnection = true;
    applyStaticDns();
    Serial.print("Wi-Fi connected. IP: ");
    Serial.println(WiFi.localIP());
    Serial.printf("DNS: current server %s.\n", WiFi.dnsIP().toString().c_str());
    messageVisible = false;
    if (timeSyncReported) {
      // Reconnecting after time sync is already home.
      display.showIdle();
    } else {
      // First connection keeps the startup ball until NTP completes.
      display.showStartup();
    }
    return;
  }
  staticDnsApplied = false;  // Reapply after the next connection.
  if (hadConnection && (status == WL_CONNECTION_LOST ||
                        status == WL_DISCONNECTED)) {
    messageVisible = false;
    display.showMessage({"Wi-Fi lost", "Check status"});
  } else if (status == WL_CONNECT_FAILED || status == WL_NO_SSID_AVAIL) {
    messageVisible = false;
    display.showMessage({"Wi-Fi failed", "Check network"});
  }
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

// Returns to the animated object: home when ready, startup otherwise.
void showHomeAnimation() {
  messageVisible = false;
  if (clockReady()) {
    display.showIdle();
  } else {
    display.showStartup();
  }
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
      display.tick();  // Keep the thinking plume moving while waiting.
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

// Voice path (v0.0.4b): holding Talk with nothing staged records from the
// real I2S microphone and streams PCM straight to a Wyoming speech-to-text
// server over plain LAN TCP. The typed hold-to-send path above is unchanged.
bloke::I2sAudioSource audioSource;
bloke::Recorder recorder(audioSource);
WiFiClient wyomingClient;
enum class VoiceState { Idle, Recording };
VoiceState voiceState = VoiceState::Idle;
unsigned long recordStartedMs = 0;
uint32_t voicePeak = 0;  // Diagnostic peak of the current recording.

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
    messageVisible = false;
    display.showMessage({"Audio source", "unavailable."});
    return;
  }
  messageVisible = false;
  display.showListening(0.0f);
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
  voicePeak = 0;
  listenLevel = 0.0f;
  Serial.println("Recording. Release Talk to transcribe; Previous cancels.");
  display.showListening(0.0f);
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
  uint32_t chunkPeak = 0;
  while (recorder.streamed() < dueBytes) {
    const std::size_t bytes = recorder.read(pcm, sizeof(pcm));
    if (!bytes) break;
    for (std::size_t i = 0; i + 1 < bytes; i += 2) {
      const int16_t sample =
          static_cast<int16_t>(pcm[i] | (static_cast<uint16_t>(pcm[i + 1]) << 8));
      const uint32_t magnitude = sample < 0
                                     ? static_cast<uint32_t>(-static_cast<int32_t>(sample))
                                     : static_cast<uint32_t>(sample);
      if (magnitude > voicePeak) voicePeak = magnitude;
      if (magnitude > chunkPeak) chunkPeak = magnitude;
    }
    if (!writeAll(bloke::wyomingAudioChunk(pcm, bytes))) {
      failVoice();
      return;
    }
  }
  // Drive the listening pose from mic level: fast attack, short decay.
  float target = static_cast<float>(chunkPeak) / 10000.0f;
  if (target > 1.0f) target = 1.0f;
  listenLevel = target > listenLevel * 0.96f ? target : listenLevel * 0.96f;
  display.setListenAmp(listenLevel);
  display.tick();
}

// Release: end the stream with audio-stop, read events until the transcript,
// stage it through the same Session path as a typed line and send it once.
void finishVoice() {
  voiceState = VoiceState::Idle;
  recorder.talkChanged(false);  // Finish: capture stops exactly once.
  messageVisible = false;
  display.showThinking();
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
    display.tick();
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
  messageVisible = false;
  display.showThinking();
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
  display.setTheme(bloke::parseUiTheme(settings.uiTheme));
  display.begin();
  display.showStartup();
  talkButton.begin();
  previousButton.begin();
  if (!bloke::validSettings(settings)) {
    Serial.println("Not sent. Configure secrets.h; Wi-Fi is disabled.");
    display.showMessage({"Configure secrets.h", "Wi-Fi disabled."});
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
}

void loop() {
  if (bloke::validSettings(settings)) {
    reportWiFi();
    applyStaticDns();  // Retries until WiFi.setDNS accepts the static server.
    if (WiFi.status() == WL_CONNECTED && !timeSyncStarted) {
      configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
      timeSyncStarted = true;
      Serial.println("NTP: waiting for time sync.");
    }
  }
  clockReady();
  if (clockReady() && !timeSyncReported) {
    timeSyncReported = true;
    Serial.println("NTP: time synchronized. Ready.");
    messageVisible = false;
    display.finishStartup();
  }

  // Talk/Previous edges. A staged line keeps the typed hold-to-send flow;
  // with nothing staged, Talk records and streams to the Wyoming server.
  bool pressed = false;
  if (talkButton.poll(pressed)) {
    if (pressed) {
      talkController.talkChanged(true, session.hasStaged());
      if (session.hasStaged()) {
        messageVisible = false;
        display.showMessage(
            {"Hold Talk", "Release to send", "Previous cancels"});
      } else if (voiceEnabled()) {
        startVoice();
      } else {
        messageVisible = false;
        display.showText("Type a question first.");
      }
    } else if (voiceState == VoiceState::Recording) {
      finishVoice();
    } else if (talkController.talkChanged(false, session.hasStaged()) ==
               bloke::TalkAction::Send) {
      messageVisible = false;
      display.showThinking();
      printAndShow(session.sendStaged());
    }
  }
  if (previousButton.poll(pressed) && pressed) {
    if (voiceState == VoiceState::Recording) {
      cancelVoice();
    } else if (talkController.previousPressed(session.hasStaged()) ==
               bloke::TalkAction::Cancel) {
      printAndShow(session.cancelStaged());
    } else if (messageVisible) {
      showHomeAnimation();  // Previous dismisses a result early.
    }
  }
  if (voiceState == VoiceState::Recording) pumpVoice();

  while (Serial.available() > 0) {
    printAndShow(session.receive(static_cast<char>(Serial.read())));
  }
  if (messageVisible && millis() - messageShownMs >= kMessageHoldMs) {
    showHomeAnimation();
  }
  display.tick();
  delay(1);
}
