#include <Arduino.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <WiFi.h>
#include <ctime>
#include <esp_sntp.h>

#include "amp.h"
#include "audio.h"
#include "audio_out.h"
#include "chat.h"
#include "conversation.h"
#include "controls.h"
#include "display.h"
#include "menu.h"
#include "mic.h"
#include "playback.h"
#include "reply.h"
#include "stt.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
static kaia::Settings configuredSettings() { return {}; }
#endif

namespace {
constexpr size_t kMaxResponseBytes = 16384;
constexpr uint16_t kHttpTimeoutMs = 10000;
constexpr unsigned long kBodyDeadlineMs = 20000;
constexpr time_t kEarliestValidTime = 1735689600;  // 2025-01-01 UTC.

const kaia::Settings settings = configuredSettings();
bool timeSyncStarted = false;
bool timeSynchronized = false;
bool timeSyncReported = false;

// Set by the Wi-Fi event task; read and cleared by loop() only. No credentials.
volatile uint8_t lastDisconnectReason = 0;

// Static DNS override, applied after Wi-Fi connects because WiFi.setDNS is
// rejected while STA is not started.
IPAddress staticDns;
bool staticDnsWanted = false;
bool staticDnsApplied = false;

// Buttons and lock are INPUT_PULLUP, active LOW. GPIO19 doubles as hardware
// SPI MISO, which is why the OLED uses the software SPI constructor.
constexpr uint8_t kPinTalk = 19;
constexpr uint8_t kPinPrevious = 17;
constexpr uint8_t kPinNext = 32;
constexpr uint8_t kPinLock = 33;  // Slide switch: common GND, locked = LOW.
constexpr unsigned long kDebounceMs = 40;
constexpr unsigned long kPrevHoldMs = 600;
constexpr unsigned long kNextHoldMs = 500;
constexpr unsigned long kMessageHoldMs = 15000;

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

  bool isPressed() const { return stable_ == LOW; }

 private:
  uint8_t pin_;
  int stable_ = HIGH;
  int lastRaw_ = HIGH;
  unsigned long rawChangedAt_ = 0;
};

uint32_t timeoutMsFromSettings() {
  int minutes = settings.followupTimeoutMinutes;
  if (minutes <= 0) minutes = 15;
  if (minutes > 1440) minutes = 1440;
  return static_cast<uint32_t>(minutes) * 60000UL;
}

kaia::OledDisplay display;
kaia::I2sAudioOutput audioOutput;
kaia::AudioPlayer player(settings, audioOutput);
kaia::ConversationStore conversations(timeoutMsFromSettings());
kaia::MenuState menu;
kaia::LockController lockController;
kaia::TalkController talkController;
DebouncedButton talkButton(kPinTalk);
DebouncedButton previousButton(kPinPrevious);
DebouncedButton nextButton(kPinNext);
DebouncedButton lockButton(kPinLock);

kaia::I2sAudioSource audioSource;
kaia::Recorder recorder(audioSource);

enum class UiState { Home, Recording, Busy, Message, Reply, Playback, Menu, Locked };
UiState uiState = UiState::Home;

bool hadConnection = false;
float listenLevel = 0.0f;
bool messageVisible = false;
unsigned long messageShownMs = 0;
int volumeLevel = 3;

kaia::ReplyView currentReply;
kaia::Pager replyPager;
bool replyReading = false;

bool prevHoldActive = false;
bool prevHoldFired = false;
unsigned long prevHoldAt = 0;
bool nextHoldActive = false;
bool nextHoldFired = false;
unsigned long nextHoldAt = 0;
bool talkAccepted = false;

bool clockReady();
void showBaseScreen();
void showLockedScreen();

void pumpWhileWaiting() {
  display.tick();
  player.pump(millis());
}

void printAndShow(const std::string& output, bool withTone = true) {
  if (output.empty()) return;
  Serial.write(reinterpret_cast<const uint8_t*>(output.data()), output.size());
  if (withTone) {
    const kaia::ToneKind tone = kaia::toneForResult(output);
    if (tone != kaia::ToneKind::None) player.playTone(tone);
  }
  display.showResult(output);
  uiState = UiState::Message;
  messageVisible = true;
  messageShownMs = millis();
  replyReading = false;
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
    if (!lockController.locked() &&
        (uiState == UiState::Home ||
         (uiState == UiState::Message && !messageVisible))) {
      messageVisible = false;
      replyReading = false;
      currentReply = kaia::ReplyView();
      uiState = UiState::Home;
      if (timeSyncReported) {
        display.showIdle();
      } else {
        display.showStartup();
      }
    }
    return;
  }
  staticDnsApplied = false;
  if (hadConnection && (status == WL_CONNECTION_LOST ||
                        status == WL_DISCONNECTED)) {
    if (!lockController.locked() && uiState != UiState::Recording &&
        uiState != UiState::Busy && uiState != UiState::Playback &&
        uiState != UiState::Menu && uiState != UiState::Reply) {
      messageVisible = false;
      display.showMessage({"Wi-Fi lost", "Check status"});
      uiState = UiState::Message;
    }
  } else if (status == WL_CONNECT_FAILED || status == WL_NO_SSID_AVAIL) {
    if (!lockController.locked() && uiState != UiState::Recording &&
        uiState != UiState::Busy && uiState != UiState::Playback &&
        uiState != UiState::Menu && uiState != UiState::Reply) {
      messageVisible = false;
      display.showMessage({"Wi-Fi failed", "Check network"});
      uiState = UiState::Message;
    }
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

void showLockedScreen() {
  messageVisible = false;
  replyReading = false;
  uiState = UiState::Locked;
  display.showMessage({"Locked", "Unlock to talk"});
}

void showBaseScreen() {
  messageVisible = false;
  replyReading = false;
  currentReply = kaia::ReplyView();
  if (lockController.locked()) {
    showLockedScreen();
    return;
  }
  if (!kaia::validSettings(settings)) {
    uiState = UiState::Message;
    display.showMessage({"Configure secrets.h", "Wi-Fi disabled."});
    return;
  }
  if (clockReady()) {
    uiState = UiState::Home;
    display.showIdle();
  } else {
    uiState = UiState::Home;
    display.showStartup();
  }
}

void showReplyHeadline() {
  replyReading = false;
  uiState = UiState::Reply;
  messageVisible = true;
  messageShownMs = millis();
  display.showMessage({currentReply.headline});
}

void showReplyPage() {
  if (currentReply.pages.empty()) return;
  replyReading = true;
  const std::size_t page = replyPager.page();
  const std::string indicator = std::to_string(page + 1) + "/" +
                                std::to_string(replyPager.pageCount());
  display.showMessage(currentReply.pages[page].lines, indicator.c_str());
  uiState = UiState::Reply;
  messageVisible = true;
  messageShownMs = millis();
}

// Decode the response ourselves: HTTPClient's chunk header String is unbounded,
// and its unknown-length body reader can wait forever on an idle connection.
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

  bool timedOut() const { return timedOut_; }

 private:
  bool expired() const { return millis() - started_ >= kBodyDeadlineMs; }
  int next() {
    while (!expired()) {
      if (client_.available() > 0) return client_.read();
      if (!client_.connected()) return -1;
      pumpWhileWaiting();  // Keep animation/tones moving while waiting.
      delay(1);
    }
    timedOut_ = true;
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
  bool timedOut_ = false;
};

void reportTlsDiagnostics(const kaia::Settings& config) {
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

class HostIpSecureClient : public NetworkClientSecure {
 public:
  using NetworkClientSecure::connect;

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

class HttpsTransport final : public kaia::Transport {
 public:
  bool online() override {
    return WiFi.status() == WL_CONNECTED && clockReady();
  }

  kaia::HttpResult post(const kaia::Settings& config,
                        const std::string& body) override {
    return post(config, body, "");
  }

  kaia::HttpResult post(const kaia::Settings& config, const std::string& body,
                        const std::string& sessionId) override {
    kaia::HttpResult result;
    if (!kaia::validSettings(config) || !online()) return result;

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

    if (!client.connect(config.host, config.port, kHttpTimeoutMs)) {
      char error[100] = "unavailable";
      const int code = client.lastError(error, sizeof(error));
      Serial.printf("Not sent. TLS connect failed: %s (mbedTLS %d)\n", error, code);
      reportTlsDiagnostics(config);
      http.end();
      return result;
    }
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Accept", "application/json");
    const char* responseHeaders[] = {
        "Transfer-Encoding", "Content-Encoding", "X-Hermes-Session-Id",
        "X-Hermes-Completed", "X-Hermes-Partial", "X-Hermes-Error"};
    http.collectHeaders(responseHeaders, 6);
    if (config.apiKey && *config.apiKey) {
      http.addHeader("Authorization", String("Bearer ") + config.apiKey);
      if (!sessionId.empty()) {
        http.addHeader("X-Hermes-Session-Id", String(sessionId.c_str()));
      }
    }

    const int status = http.POST(String(body.c_str()));
    result.status = status > 0 ? status : (status < 0 ? status : -1);
    if (status > 0) {
      const String sessionHeader = http.header("X-Hermes-Session-Id");
      if (sessionHeader.length() && sessionHeader.length() <= 256) {
        result.sessionId = sessionHeader.c_str();
      }
      const String completed = http.header("X-Hermes-Completed");
      if (completed.length() && completed.equalsIgnoreCase("false")) {
        result.hermesCompleted = false;
      }
      const String partial = http.header("X-Hermes-Partial");
      if (partial.length() && partial.equalsIgnoreCase("true")) {
        result.hermesPartial = true;
      }
      const String hermesError = http.header("X-Hermes-Error");
      if (hermesError.length()) result.hermesError = hermesError.c_str();
      ResponseBody response(client);
      if (!response.read(http, result.body)) {
        result.body.clear();
        result.timedOut = response.timedOut();
      }
    }
    http.end();
    return result;
  }
};

HttpsTransport transport;
kaia::Session session(settings, transport);

// Voice path: holding Talk with nothing staged records from the
// shared I2S microphone and streams PCM to Wyoming speech-to-text.
WiFiClient wyomingClient;
enum class VoiceState { Idle, Recording };
VoiceState voiceState = VoiceState::Idle;
unsigned long recordStartedMs = 0;
uint32_t voicePeak = 0;

constexpr std::size_t kAudioChunkBytes = 1024;  // 512 samples = 32 ms.
constexpr int kWyomingConnectTimeoutMs = 3000;
constexpr unsigned long kTranscriptDeadlineMs = 30000;

bool voiceEnabled() { return kaia::wyomingEnabled(settings); }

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

void showConversationReply(std::size_t index) {
  const std::string last = conversations.lastReply(index);
  if (last.empty()) {
    showBaseScreen();
    return;
  }
  currentReply = kaia::buildReplyView(last);
  if (!currentReply.available) {
    showBaseScreen();
    return;
  }
  if (currentReply.shortReply) {
    replyReading = false;
    uiState = UiState::Message;
    messageVisible = true;
    messageShownMs = millis();
    display.showMessage({currentReply.text});
    return;
  }
  replyPager.reset(currentReply.pages.size());
  showReplyHeadline();
}

void handleSendOutput(const std::string& userText, std::size_t index,
                      const std::string& output) {
  if (output.empty()) {
    showBaseScreen();
    return;
  }
  std::string reply;
  if (kaia::parseReplyOutput(output, reply)) {
    conversations.recordReply(index, userText, reply,
                              session.responseSessionId(), millis());
    player.playTone(kaia::ToneKind::Receive);
    Serial.write(reinterpret_cast<const uint8_t*>(output.data()), output.size());
    currentReply = kaia::buildReplyView(reply);
    if (!currentReply.available) {
      printAndShow("Invalid reply. No automatic resend.\n");
      return;
    }
    if (currentReply.shortReply) {
      replyReading = false;
      uiState = UiState::Message;
      messageVisible = true;
      messageShownMs = millis();
      display.showMessage({currentReply.text});
      return;
    }
    if (!currentReply.pages.empty()) {
      replyPager.reset(currentReply.pages.size());
      showReplyHeadline();
      return;
    }
  }
  printAndShow(output, true);
}

void beginSend(const std::string& userText) {
  player.stop();
  currentReply = kaia::ReplyView();
  replyReading = false;
  const uint32_t now = static_cast<uint32_t>(millis());
  const std::size_t index = conversations.prepareRequest(now, userText);
  const std::vector<kaia::ChatMessage> history =
      conversations.followupHistory(index);
  const std::string sessionId = conversations.sessionId(index);
  messageVisible = false;
  uiState = UiState::Busy;
  display.showThinking();
  player.playTone(kaia::ToneKind::Send);
  const std::string output = session.sendStaged(history, sessionId);
  handleSendOutput(userText, index, output);
}

void failVoice() {
  voiceState = VoiceState::Idle;
  recorder.previousPressed();
  wyomingClient.stop();
  player.stop();
  printAndShow(kaia::failedTranscription(false).message);
}

bool startVoice() {
  if (recorder.talkChanged(true) != kaia::RecordAction::Start) {
    messageVisible = false;
    display.showMessage({"Audio source", "unavailable."});
    uiState = UiState::Message;
    messageVisible = true;
    messageShownMs = millis();
    return false;
  }
  messageVisible = false;
  display.showListening(0.0f);
  if (!wyomingClient.connect(settings.wyomingHost, settings.wyomingPort,
                             kWyomingConnectTimeoutMs)) {
    failVoice();
    return false;
  }
  if (!writeAll(kaia::wyomingTranscribe(settings.wyomingModel,
                                        settings.wyomingLanguage)) ||
      !writeAll(kaia::wyomingAudioStart())) {
    failVoice();
    return false;
  }
  voiceState = VoiceState::Recording;
  recordStartedMs = millis();
  voicePeak = 0;
  listenLevel = 0.0f;
  uiState = UiState::Recording;
  Serial.println("Recording. Release Talk to transcribe; Previous cancels.");
  display.showListening(0.0f);
  return true;
}

void pumpVoice() {
  if (!wyomingClient.connected()) {
    failVoice();
    return;
  }
  const unsigned long elapsedMs = millis() - recordStartedMs;
  const uint64_t dueBytes =
      static_cast<uint64_t>(elapsedMs) * kaia::kAudioBytesPerSecond / 1000;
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
    if (!writeAll(kaia::wyomingAudioChunk(pcm, bytes))) {
      failVoice();
      return;
    }
  }
  float target = static_cast<float>(chunkPeak) / 10000.0f;
  if (target > 1.0f) target = 1.0f;
  listenLevel = target > listenLevel * 0.96f ? target : listenLevel * 0.96f;
  display.setListenAmp(listenLevel);
  display.tick();
}

void finishVoice() {
  voiceState = VoiceState::Idle;
  recorder.talkChanged(false);  // Finish: capture stops exactly once.
  player.stop();
  messageVisible = false;
  uiState = UiState::Busy;
  display.showThinking();
  // Capture stopped after the last pump, so the ring can still hold up to
  // ~256 ms of tail; flush it before audio-stop so the server gets it.
  uint8_t pcm[kAudioChunkBytes];
  bool tailSent = true;
  for (;;) {
    const std::size_t bytes = audioSource.read(pcm, sizeof(pcm));
    if (!bytes) break;
    if (!writeAll(kaia::wyomingAudioChunk(pcm, bytes))) {
      tailSent = false;
      break;
    }
  }
  if (!tailSent || !writeAll(kaia::wyomingAudioStop())) {
    wyomingClient.stop();
    printAndShow(kaia::failedTranscription(false).message);
    return;
  }
  Serial.println("Audio sent. Waiting for transcript.");
  kaia::WyomingParser parser;
  std::string transcriptData;
  bool transportFailed = false;
  const unsigned long deadline = millis() + kTranscriptDeadlineMs;
  char received[512];
  while (transcriptData.empty() && !transportFailed &&
         static_cast<long>(millis() - deadline) < 0) {
    pumpWhileWaiting();
    const int n =
        wyomingClient.read(reinterpret_cast<uint8_t*>(received),
                           sizeof(received));
    if (n > 0) {
      parser.feed(received, static_cast<std::size_t>(n));
      kaia::WyomingEvent event;
      while (parser.next(event)) {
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
    printAndShow(kaia::failedTranscription(true).message);
    return;
  }
  const kaia::Transcription transcription =
      kaia::transcriptFromData(transcriptData);
  if (!transcription.ok) {
    printAndShow(transcription.message);
    return;
  }
  Serial.print("Transcript: ");
  Serial.println(transcription.transcript.c_str());
  for (char byte : transcription.transcript) session.receive(byte);
  session.receive('\n');
  if (!session.hasStaged()) {
    printAndShow("Invalid reply. No automatic resend.\n");
    return;
  }
  const std::string text = session.staged();
  beginSend(text);
}

void cancelVoice() {
  voiceState = VoiceState::Idle;
  recorder.previousPressed();
  wyomingClient.stop();
  player.stop();
  printAndShow("Cancelled.\n");
}

void discardVoice() {
  if (voiceState != VoiceState::Recording) return;
  voiceState = VoiceState::Idle;
  recorder.previousPressed();
  wyomingClient.stop();
  Serial.println("Recording discarded.");
}

int loadVolume() {
  Preferences prefs;
  if (prefs.begin("kaia", true)) {
    const uint8_t value = prefs.getUChar("volume", 3);
    prefs.end();
    if (value <= 5) return static_cast<int>(value);
  }
  return 3;
}

void saveVolume(int level) {
  Preferences prefs;
  if (prefs.begin("kaia", false)) {
    prefs.putUChar("volume", static_cast<uint8_t>(level));
    prefs.end();
    Serial.println("Volume saved.");
    return;
  }
  Serial.println("Volume save failed.");
}

kaia::MenuContext makeMenuContext() {
  kaia::MenuContext ctx;
  ctx.conversations = conversations.names();
  ctx.activeConversation = conversations.activeValid()
                               ? conversations.activeIndex()
                               : kaia::kNoConversation;
  ctx.activeName = conversations.activeName();
  ctx.volume = volumeLevel;
  const uint32_t timeoutMinutes = conversations.timeoutMs() / 60000UL;
  ctx.timeoutMinutes = timeoutMinutes > 0 ? static_cast<int>(timeoutMinutes) : 15;
  ctx.locked = lockController.locked();
  ctx.wifiConnected = WiFi.status() == WL_CONNECTED;
  ctx.agentReady = kaia::validSettings(settings) &&
                   WiFi.status() == WL_CONNECTED && clockReady();
  return ctx;
}

void renderMenu() {
  if (!menu.active()) return;
  const kaia::MenuContext ctx = makeMenuContext();
  const kaia::MenuView view = menu.view(ctx);
  if (view.textScreen) {
    display.showMessage(view.messageLines);
  } else {
    display.showList(view.header, view.rows, view.selected, view.scroll);
  }
}

void openMenu() {
  kaia::MenuContext ctx = makeMenuContext();
  menu.open(ctx);
  uiState = UiState::Menu;
  messageVisible = false;
  renderMenu();
}

void applyMenuAction(const kaia::MenuAction& action,
                     const kaia::MenuContext& ctx) {
  switch (action.command) {
    case kaia::MenuCommand::VolumeChanged:
      volumeLevel = ctx.volume;
      player.setVolumeLevel(volumeLevel);
      renderMenu();
      break;
    case kaia::MenuCommand::VolumeConfirmed:
      saveVolume(volumeLevel);
      renderMenu();
      break;
    case kaia::MenuCommand::TimeoutChanged:
      conversations.setTimeoutMs(
          static_cast<uint32_t>(ctx.timeoutMinutes > 0 ? ctx.timeoutMinutes : 15) *
          60000UL);
      Serial.printf("Conversation timeout: %d minutes.\n", ctx.timeoutMinutes);
      renderMenu();
      break;
    case kaia::MenuCommand::ReopenConversation:
      menu.close();
      player.stop();
      if (conversations.setActive(action.index, static_cast<uint32_t>(millis()))) {
        showConversationReply(action.index);
      } else {
        showBaseScreen();
      }
      break;
    case kaia::MenuCommand::NewConversation:
      menu.close();
      player.stop();
      conversations.startNew();
      Serial.println("New conversation.");
      showBaseScreen();
      break;
    case kaia::MenuCommand::Close:
      menu.close();
      showBaseScreen();
      break;
    case kaia::MenuCommand::None:
      if (menu.active()) renderMenu();
      break;
  }
}

void togglePlayback() {
  if (player.playing()) {
    player.pause();
    uiState = UiState::Playback;
    display.showPaused();
    return;
  }
  if (player.paused()) {
    player.resume();
    uiState = UiState::Playback;
    display.showPlayback(player.level());
    return;
  }
  if (!currentReply.available || currentReply.shortReply ||
      currentReply.text.empty()) {
    return;
  }
  if (!kaia::ttsEnabled(settings)) {
    messageVisible = true;
    messageShownMs = millis();
    uiState = UiState::Message;
    display.showMessage({"Audio off", "Set ttsHost"});
    return;
  }
  if (!audioOutput.available()) {
    messageVisible = true;
    messageShownMs = millis();
    uiState = UiState::Message;
    display.showMessage({"Audio failed", "Amp unavailable"});
    return;
  }
  if (!player.startTts(currentReply.text)) {
    player.playTone(kaia::ToneKind::Error);
    messageVisible = true;
    messageShownMs = millis();
    uiState = UiState::Message;
    display.showMessage({"Audio failed", "Check TTS"});
    return;
  }
  messageVisible = false;
  uiState = UiState::Playback;
  display.showPlayback(0.0f);
  Serial.println("Playing reply.");
}

void handleNextTap() {
  if (uiState != UiState::Reply) return;
  if (!currentReply.available || currentReply.shortReply ||
      currentReply.pages.empty()) {
    return;
  }
  if (!replyReading) {
    replyPager.reset(currentReply.pages.size());
    showReplyPage();
    return;
  }
  if (replyPager.next()) showReplyPage();
}

void handlePreviousPress() {
  if (lockController.locked()) return;
  const unsigned long now = millis();
  if (menu.active()) {
    kaia::MenuContext ctx = makeMenuContext();
    const kaia::MenuAction action = menu.previous(ctx);
    applyMenuAction(action, ctx);
    return;
  }
  if (voiceState == VoiceState::Recording) {
    cancelVoice();
    return;
  }
  if (uiState == UiState::Playback) {
    player.stop();
    showBaseScreen();
    return;
  }
  if (uiState == UiState::Reply) {
    if (replyReading && replyPager.page() > 0) {
      replyPager.previous();
      showReplyPage();
      return;
    }
    if (replyReading && replyPager.page() == 0) {
      showReplyHeadline();
      return;
    }
    showBaseScreen();
    return;
  }
  if (uiState == UiState::Message) {
    if (talkController.previousPressed(session.hasStaged()) ==
        kaia::TalkAction::Cancel) {
      printAndShow(session.cancelStaged());
      return;
    }
    showBaseScreen();
    return;
  }
  if (uiState == UiState::Home) {
    prevHoldActive = true;
    prevHoldFired = false;
    prevHoldAt = now;
  }
}

void handleNextPress() {
  if (lockController.locked()) return;
  if (menu.active()) {
    kaia::MenuContext ctx = makeMenuContext();
    const kaia::MenuAction action = menu.next(ctx);
    applyMenuAction(action, ctx);
    return;
  }
  if (uiState == UiState::Reply || uiState == UiState::Playback) {
    nextHoldActive = true;
    nextHoldFired = false;
    nextHoldAt = millis();
  }
}

void handleNextRelease() {
  if (!nextHoldActive) return;
  const bool fired = nextHoldFired;
  nextHoldActive = false;
  nextHoldFired = false;
  if (!fired && !lockController.locked() && uiState == UiState::Reply) {
    handleNextTap();
  }
}

void handleTalk(bool pressed) {
  if (!pressed) {
    const bool wasAccepted = talkAccepted;
    talkAccepted = false;
    lockController.talkReleased();
    if (!wasAccepted) return;
    if (voiceState == VoiceState::Recording) {
      finishVoice();
      return;
    }
    if (talkController.talkChanged(false, session.hasStaged()) ==
        kaia::TalkAction::Send) {
      const std::string text = session.staged();
      if (!text.empty()) beginSend(text);
    }
    return;
  }
  if (!lockController.talkPressed()) return;
  if (uiState == UiState::Menu) {
    talkAccepted = false;
    kaia::MenuContext ctx = makeMenuContext();
    const kaia::MenuAction action = menu.select(ctx);
    applyMenuAction(action, ctx);
    return;
  }
  talkAccepted = true;
  if (session.hasStaged()) {
    talkController.talkChanged(true, true);
    messageVisible = false;
    if (player.playing() || player.paused()) player.stop();
    display.showMessage({"Hold Talk", "Release to send", "Previous cancels"});
    uiState = UiState::Message;
    return;
  }
  if (voiceEnabled()) {
    if (player.playing()) player.pause();
    startVoice();
    if (voiceState != VoiceState::Recording) player.stop();
    return;
  }
  if (player.playing() || player.paused()) player.stop();
  messageVisible = false;
  display.showText("Type a question first.");
  uiState = UiState::Message;
}

void updatePlayback(unsigned long now) {
  if (uiState == UiState::Playback) {
    player.pump(now);
    if (player.takeFinished()) {
      if (player.failed()) {
        player.playTone(kaia::ToneKind::Error);
        Serial.println("TTS: playback failed.");
        messageVisible = true;
        messageShownMs = now;
        uiState = UiState::Message;
        display.showMessage({"Audio failed", "Check TTS"});
      } else {
        Serial.println("TTS: playback ended.");
        showReplyHeadline();
      }
    } else if (player.playing()) {
      display.setPlaybackAmp(player.level());
    }
  } else {
    player.pump(now);
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  display.setTheme(kaia::parseUiTheme(settings.uiTheme));
  display.begin();
  display.showStartup();
  talkButton.begin();
  previousButton.begin();
  nextButton.begin();
  lockButton.begin();
  lockController.updateLock(lockButton.isPressed());
  if (!audioOutput.begin()) {
    Serial.println("Audio: output unavailable; tones and playback disabled.");
  }
  volumeLevel = loadVolume();
  player.setVolumeLevel(volumeLevel);
  if (!kaia::validSettings(settings)) {
    Serial.println("Not sent. Configure secrets.h; Wi-Fi is disabled.");
    display.showMessage({"Configure secrets.h", "Wi-Fi disabled."});
    uiState = UiState::Message;
    return;
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  if (settings.dns1 && *settings.dns1) {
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
  if (lockController.locked()) showLockedScreen();
}

void loop() {
  if (kaia::validSettings(settings)) {
    reportWiFi();
    applyStaticDns();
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
    if (!lockController.locked() && uiState == UiState::Home) {
      display.finishStartup();
    }
  }

  // Slide lock edge: locking cancels any recording, stops audio, and shows
  // the Locked screen. Unlocking only restores the base screen; Talk must be
  // freshly pressed (handled by LockController's hold latch).
  bool dummyPressed = false;
  lockButton.poll(dummyPressed);
  const kaia::LockEvent lockEvent = lockController.updateLock(lockButton.isPressed());
  if (lockEvent == kaia::LockEvent::Locked) {
    discardVoice();
    talkAccepted = false;
    talkController.previousPressed(session.hasStaged());
    player.stop();
    menu.close();
    currentReply = kaia::ReplyView();
    replyReading = false;
    showLockedScreen();
    Serial.println("Talk locked.");
  } else if (lockEvent == kaia::LockEvent::Unlocked) {
    Serial.println("Talk unlocked.");
    showBaseScreen();
  }

  bool pressed = false;
  if (talkButton.poll(pressed)) handleTalk(pressed);
  if (previousButton.poll(pressed)) {
    if (pressed) {
      handlePreviousPress();
    } else {
      prevHoldActive = false;
      prevHoldFired = false;
    }
  }
  if (nextButton.poll(pressed)) {
    if (pressed) {
      handleNextPress();
    } else {
      handleNextRelease();
    }
  }

  const unsigned long now = millis();
  if (prevHoldActive && !prevHoldFired && previousButton.isPressed() &&
      now - prevHoldAt >= kPrevHoldMs) {
    prevHoldFired = true;
    if (!lockController.locked() && uiState == UiState::Home) openMenu();
  }
  if (nextHoldActive && !nextHoldFired && nextButton.isPressed() &&
      now - nextHoldAt >= kNextHoldMs) {
    nextHoldFired = true;
    if (!lockController.locked() &&
        (uiState == UiState::Reply || uiState == UiState::Playback)) {
      togglePlayback();
    }
  }

  if (voiceState == VoiceState::Recording) pumpVoice();

  while (Serial.available() > 0) {
    const std::string output = session.receive(static_cast<char>(Serial.read()));
    if (!output.empty()) printAndShow(output, true);
  }
  // Only headline/short-message screens auto-return. Paged reply reading
  // waits for Previous/Next dismissal or a new request, and active playback
  // (playing or paused) is never auto-dismissed by the message timer.
  if (messageVisible && !player.playing() && !player.paused() &&
      (uiState == UiState::Message ||
       (uiState == UiState::Reply && !replyReading)) &&
      millis() - messageShownMs >= kMessageHoldMs) {
    showBaseScreen();
  }
  updatePlayback(now);
  display.tick();
  delay(1);
}
