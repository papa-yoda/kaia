#include "display.h"

#include <Arduino.h>

#include <cstring>

namespace kaia {
namespace {

// Board wiring for the 2.42" SSD1309 OLED (same 7-pin SPI header order as the
// earlier Inland 1.3" SH1106). MISO is unused by the panel and GPIO19 stays
// with the Talk button, hence the software SPI constructor.
constexpr uint8_t kPinClock = 18;  // SCK / CLK
constexpr uint8_t kPinData = 23;   // MOSI / Data
constexpr uint8_t kPinCs = 4;
constexpr uint8_t kPinDc = 21;
constexpr uint8_t kPinReset = 22;

constexpr unsigned long kFrameIntervalMs = 100;  // Design motion runs at 10 Hz.
constexpr unsigned long kStartupFadeMs = 2000;   // Ball fades slowly.

float smoothStep(float t) { return t * t * (3.0f - 2.0f * t); }

}  // namespace

OledDisplay::OledDisplay()
    : u8g2_(U8G2_R0, kPinClock, kPinData, kPinCs, kPinDc, kPinReset) {}

void OledDisplay::setTheme(UiTheme theme) {
  theme_ = theme;
  if (anim_ == Anim::Object) {
    ui_.drawObject(theme_, mode_, tick_, amp_, reveal_);
    pushFrame();
  }
}

bool OledDisplay::begin() { return u8g2_.begin(); }

void OledDisplay::pushFrame() {
  std::memcpy(u8g2_.getBufferPtr(), ui_.buffer(), kUiBufferBytes);
  u8g2_.sendBuffer();
  lastFrameMs_ = millis();
}

// Object <-> text transitions pass through one empty black frame, matching
// design/ui/EXPLORE.md. Text-to-text and object-to-object updates stay direct.
void OledDisplay::beginTextScreen() {
  if (anim_ != Anim::None) {
    ui_.clear();
    pushFrame();
  }
  anim_ = Anim::None;
  objectActive_ = false;
  frozen_ = false;
  textVisible_ = true;
}

void OledDisplay::beginObjectScreen() {
  if (textVisible_) {
    ui_.clear();
    pushFrame();
    textVisible_ = false;
  }
}

void OledDisplay::showObject(UiMode mode, float amp, float reveal) {
  beginObjectScreen();
  anim_ = Anim::Object;
  objectActive_ = true;
  frozen_ = false;
  mode_ = mode;
  amp_ = amp;
  reveal_ = reveal;
  tick_ = 0;
  ui_.drawObject(theme_, mode_, tick_, amp_, reveal_);
  pushFrame();
}

void OledDisplay::showStartup() {
  // Keep the visible pulse phase when Wi-Fi reconnects during startup.
  if (anim_ == Anim::Startup) return;
  beginObjectScreen();  // Text -> startup still emits one empty frame.
  anim_ = Anim::Startup;
  objectActive_ = false;
  frozen_ = false;
  textVisible_ = false;
  tick_ = 0;
  ui_.clear();
  ui_.drawStartupBall(0, 1.0f);
  pushFrame();
}

void OledDisplay::drawFadeIn(unsigned long now) {
  const unsigned long elapsed = now - fadeStartedMs_;  // Wrap-safe.
  float progress = elapsed >= kStartupFadeMs
                       ? 1.0f
                       : static_cast<float>(elapsed) / kStartupFadeMs;
  const float blend = smoothStep(progress);
  // Theme fades in from reveal 0 while the ball shrinks and dithers away.
  ui_.drawObject(theme_, UiMode::Idle, tick_, 0.0f, blend);
  ui_.drawStartupBall(tick_, 1.0f - blend);
  pushFrame();
  if (progress >= 1.0f) {
    anim_ = Anim::Object;
    objectActive_ = true;
    frozen_ = false;
    mode_ = UiMode::Idle;
    amp_ = 0.0f;
    reveal_ = 1.0f;
  }
}

void OledDisplay::finishStartup() {
  if (anim_ == Anim::FadeIn || anim_ == Anim::Object) return;
  beginObjectScreen();  // Text -> fade-in still emits one empty frame.
  anim_ = Anim::FadeIn;
  objectActive_ = false;
  frozen_ = false;
  textVisible_ = false;
  mode_ = UiMode::Idle;
  amp_ = 0.0f;
  reveal_ = 1.0f;
  // Keep tick_ so the ball's pulse continues from the same phase as the
  // last startup frame; only the cross-fade clock starts now.
  fadeStartedMs_ = millis();
  ui_.clear();
  ui_.drawStartupBall(tick_, 1.0f);
  pushFrame();
}

void OledDisplay::showThinking() { showObject(UiMode::Think, 0.0f, 1.0f); }

void OledDisplay::showIdle() { showObject(UiMode::Idle, 0.0f, 1.0f); }

void OledDisplay::showListening(float amp) { showObject(UiMode::Listen, amp, 1.0f); }

void OledDisplay::setListenAmp(float amp) { amp_ = amp; }

void OledDisplay::showPlayback(float amp) {
  showObject(UiMode::Play, amp, 1.0f);
}

void OledDisplay::setPlaybackAmp(float amp) {
  if (mode_ == UiMode::Play && anim_ == Anim::Object) amp_ = amp;
}

void OledDisplay::showPaused() {
  beginObjectScreen();
  anim_ = Anim::Object;
  objectActive_ = true;
  frozen_ = true;
  mode_ = UiMode::Play;
  amp_ = 0.0f;
  reveal_ = 1.0f;
  ui_.drawObject(theme_, mode_, tick_, 0.0f, 1.0f);
  pushFrame();
}

void OledDisplay::showMessage(const std::vector<std::string>& lines,
                              const char* page) {
  beginTextScreen();
  ui_.drawMessage(lines, page);
  pushFrame();
}

void OledDisplay::showList(const std::string& header,
                           const std::vector<std::string>& rows,
                           std::size_t selected, std::size_t scroll) {
  beginTextScreen();
  ui_.drawList(header, rows, selected, scroll);
  pushFrame();
}

void OledDisplay::showText(const std::string& text) {
  beginTextScreen();
  ui_.drawText(text);
  pushFrame();
}

void OledDisplay::showResult(const std::string& output) {
  const UiMessage message = classifyOutput(output);
  if (message.wrap) {
    showText(message.text);
  } else {
    showMessage(message.lines);
  }
}

void OledDisplay::off() {
  anim_ = Anim::None;
  objectActive_ = false;
  frozen_ = false;
  textVisible_ = false;
  ui_.clear();
  pushFrame();
}

void OledDisplay::tick() {
  if (anim_ == Anim::None || frozen_) return;
  const unsigned long now = millis();
  const unsigned long elapsed = now - lastFrameMs_;  // Wrap-safe.
  if (elapsed < kFrameIntervalMs) return;
  // Advance by elapsed 10 Hz frames so a stalled loop slows drawing, not time.
  tick_ += static_cast<uint32_t>(elapsed / kFrameIntervalMs);
  if (anim_ == Anim::Startup) {
    ui_.clear();
    ui_.drawStartupBall(tick_, 1.0f);
    pushFrame();
  } else if (anim_ == Anim::FadeIn) {
    drawFadeIn(now);
  } else {
    ui_.drawObject(theme_, mode_, tick_, amp_, reveal_);
    pushFrame();
  }
}

}  // namespace kaia
