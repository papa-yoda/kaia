#include "playback.h"

#include <algorithm>
#include <cstring>

#include <Arduino.h>

namespace kaia {
namespace {
constexpr int kTtsConnectTimeoutMs = 500;
constexpr std::size_t kNetworkReadBytes = 512;
constexpr std::size_t kInputSliceBytes = 512;
constexpr std::size_t kOutputBufferSamples = 1024;
constexpr std::size_t kLowWaterSamples = 2048;
// Longest status tone (Error: 60 ms + 80 ms at 16 kHz) is 2240 samples.
// Kept in static storage so playTone() does not put 5 KB on the loop stack.
constexpr std::size_t kToneBufferSamples = 2400;
}

AudioPlayer::AudioPlayer(const Settings& settings, AudioSink& sink)
    : settings_(settings), sink_(sink) {
  sink_.setVolumePercent(volumePercent(volumeLevel_));
}

void AudioPlayer::setVolumeLevel(int level) {
  volumeLevel_ = std::max(0, std::min(5, level));
  sink_.setVolumePercent(volumePercent(volumeLevel_));
}

bool AudioPlayer::writeAll(const uint8_t* data, std::size_t size) {
  std::size_t sent = 0;
  while (sent < size) {
    if (!client_.connected()) return false;
    const std::size_t n = client_.write(data + sent, size - sent);
    if (!n) return false;
    sent += n;
  }
  return true;
}

bool AudioPlayer::writeAll(const std::string& text) {
  return writeAll(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

void AudioPlayer::playTone(ToneKind kind) {
  if (kind == ToneKind::None) return;
  if (!settings_.ttsHost || !*settings_.ttsHost) return;  // Audio off.
  if (state_ == State::Playing || state_ == State::Paused) return;
  static int16_t samples[kToneBufferSamples];
  const std::size_t count = renderTone(kind, samples, kToneBufferSamples);
  if (count == 0) return;
  sink_.write(samples, count);
  sink_.pump();
}

bool AudioPlayer::startTts(const std::string& text) {
  if (!settings_.ttsHost || !*settings_.ttsHost) return false;
  if (text.empty()) return false;
  stop();
  if (!client_.connect(settings_.ttsHost, settings_.ttsPort,
                       kTtsConnectTimeoutMs)) {
    Serial.println("TTS: connect failed.");
    return false;
  }
  const std::string voice =
      settings_.ttsVoice ? std::string(settings_.ttsVoice) : std::string();
  if (!writeAll(wyomingSynthesize(text, voice))) {
    client_.stop();
    Serial.println("TTS: synthesize send failed.");
    return false;
  }
  state_ = State::Playing;
  Serial.println("TTS: streaming reply.");
  return true;
}

void AudioPlayer::pause() {
  if (state_ == State::Playing) {
    state_ = State::Paused;
    level_ = 0.0f;
  }
}

void AudioPlayer::resume() {
  if (state_ == State::Paused) state_ = State::Playing;
}

bool AudioPlayer::togglePause() {
  if (state_ == State::Playing) {
    pause();
    return false;
  }
  if (state_ == State::Paused) {
    resume();
    return true;
  }
  return false;
}

void AudioPlayer::stop() {
  client_.stop();
  parser_ = WyomingParser();
  stream_.reset();
  state_ = State::Idle;
  failed_ = false;
  finishedPending_ = false;
  serverDone_ = false;
  level_ = 0.0f;
  sink_.clear();
}

void AudioPlayer::finish() {
  client_.stop();
  state_ = State::Idle;
  failed_ = false;
  finishedPending_ = true;
  level_ = 0.0f;
}

void AudioPlayer::fail() {
  client_.stop();
  state_ = State::Failed;
  failed_ = true;
  finishedPending_ = true;
  level_ = 0.0f;
  sink_.clear();
}

bool AudioPlayer::takeFinished() {
  if (!finishedPending_) return false;
  finishedPending_ = false;
  return true;
}

void AudioPlayer::updateLevel(const int16_t* samples, std::size_t count) {
  uint32_t peak = 0;
  for (std::size_t i = 0; i < count; ++i) {
    const int32_t value = samples[i];
    const uint32_t magnitude =
        value < 0 ? static_cast<uint32_t>(-value) : static_cast<uint32_t>(value);
    if (magnitude > peak) peak = magnitude;
  }
  const float gain = static_cast<float>(volumePercent(volumeLevel_)) / 100.0f;
  float target = static_cast<float>(peak) * gain / 12000.0f;
  if (target > 1.0f) target = 1.0f;
  level_ = target > level_ ? target : level_ * 0.85f;
  if (level_ < 0.01f) level_ = 0.0f;
}

bool AudioPlayer::processPending() {
  int16_t out[kOutputBufferSamples];
  uint8_t slice[kInputSliceBytes];
  while (parser_.payloadRemaining() > 0 &&
         sink_.pending() < kLowWaterSamples) {
    const std::size_t bytes = parser_.readPayload(slice, sizeof(slice));
    if (!bytes) break;  // Wait for more network bytes.
    std::size_t produced = 0;
    bool overflow = false;
    const TtsStream::Step step = stream_.audio(
        slice, bytes, out, kOutputBufferSamples, produced, overflow);
    if (step == TtsStream::Step::Error || overflow) return false;
    if (produced) {
      if (sink_.write(out, produced) < produced) return false;
      updateLevel(out, produced);
    }
  }
  return true;
}

bool AudioPlayer::processEvents() {
  WyomingEvent event;
  int16_t out[kOutputBufferSamples];
  while (parser_.next(event)) {
    if (event.type == "audio-chunk") {
      if (!stream_.started() || stream_.ended()) return false;
      // The payload streams through processPending() in bounded slices.
      if (parser_.payloadRemaining() == 0) continue;
      return true;
    }
    std::size_t produced = 0;
    bool overflow = false;
    const TtsStream::Step step = stream_.handle(
        event, out, kOutputBufferSamples, produced, overflow);
    if (step == TtsStream::Step::Error || overflow) return false;
    if (step == TtsStream::Step::Started) {
      Serial.println("TTS: audio started.");
    } else if (step == TtsStream::Step::Audio) {
      if (produced) {
        if (sink_.write(out, produced) < produced) return false;
        updateLevel(out, produced);
      }
    } else if (step == TtsStream::Step::Stopped) {
      serverDone_ = true;
      client_.stop();
      break;
    }
  }
  return !parser_.failed();
}

void AudioPlayer::pump(unsigned long nowMs) {
  (void)nowMs;
  if (state_ == State::Idle) {
    sink_.pump();
    return;
  }
  if (state_ == State::Paused || state_ == State::Failed) return;
  sink_.pump();
  // Always drain buffered payload slices before parsing new events so the
  // parser's buffer stays bounded and an unread payload is consumed before
  // the next event (including audio-stop).
  if (!processPending()) {
    fail();
    return;
  }
  if (parser_.payloadRemaining() == 0 && !processEvents()) {
    fail();
    return;
  }
  if (!processPending()) {
    fail();
    return;
  }
  if (sink_.pending() < kLowWaterSamples && client_.available() > 0) {
    char buffer[kNetworkReadBytes];
    const int n = client_.read(reinterpret_cast<uint8_t*>(buffer), sizeof(buffer));
    if (n > 0) {
      parser_.feed(buffer, static_cast<std::size_t>(n));
      if (parser_.failed() ||
          (parser_.payloadRemaining() == 0 && !processEvents()) ||
          !processPending()) {
        fail();
        return;
      }
    }
  }
  sink_.pump();
  if (serverDone_ && parser_.payloadRemaining() == 0 && sink_.pending() == 0) {
    finish();
    return;
  }
  if (!client_.connected() && client_.available() == 0 && !serverDone_) fail();
}

}  // namespace kaia
