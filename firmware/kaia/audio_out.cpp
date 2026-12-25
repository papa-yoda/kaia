#include "audio_out.h"

#include <algorithm>
#include <cmath>

namespace kaia {
namespace {

struct Note {
  uint16_t hz;
  uint16_t ms;
};

constexpr double kPi = 3.14159265358979323846;
constexpr int16_t kToneAmplitude = 6000;  // Quiet before volume gain.
constexpr std::size_t kFadeSamples = 32;  // 2 ms linear fade at each edge.

struct ToneSpec {
  const Note* notes;
  std::size_t count;
};

constexpr Note kSendNotes[] = {{880, 45}};
constexpr Note kReceiveNotes[] = {{1319, 70}};
constexpr Note kErrorNotes[] = {{330, 60}, {247, 80}};

ToneSpec specFor(ToneKind kind) {
  switch (kind) {
    case ToneKind::Send: return {kSendNotes, 1};
    case ToneKind::Receive: return {kReceiveNotes, 1};
    case ToneKind::Error: return {kErrorNotes, 2};
    case ToneKind::None: break;
  }
  return {nullptr, 0};
}

std::size_t noteSamples(uint16_t ms) {
  return static_cast<std::size_t>(ms) * kOutputSampleRate / 1000;
}

bool startsWith(const std::string& text, const char* prefix) {
  return text.compare(0, std::char_traits<char>::length(prefix), prefix) == 0;
}

}  // namespace

std::size_t toneSampleCount(ToneKind kind) {
  const ToneSpec spec = specFor(kind);
  std::size_t total = 0;
  for (std::size_t n = 0; n < spec.count; ++n) {
    total += noteSamples(spec.notes[n].ms);
  }
  return total;
}

std::size_t renderTone(ToneKind kind, int16_t* out, std::size_t maxSamples) {
  if (!out || maxSamples == 0) return 0;
  const ToneSpec spec = specFor(kind);
  std::size_t written = 0;
  for (std::size_t n = 0; n < spec.count && written < maxSamples; ++n) {
    const std::size_t total = noteSamples(spec.notes[n].ms);
    const double step = 2.0 * kPi * static_cast<double>(spec.notes[n].hz) /
                        static_cast<double>(kOutputSampleRate);
    for (std::size_t i = 0; i < total && written < maxSamples; ++i) {
      double envelope = 1.0;
      if (kFadeSamples && total > 2 * kFadeSamples) {
        if (i < kFadeSamples) {
          envelope = static_cast<double>(i) / kFadeSamples;
        } else if (total - 1 - i < kFadeSamples) {
          envelope = static_cast<double>(total - 1 - i) / kFadeSamples;
        }
      }
      const double value =
          static_cast<double>(kToneAmplitude) * envelope * std::sin(step * i);
      long sample = static_cast<long>(std::lround(value));
      if (sample > 32767) sample = 32767;
      if (sample < -32768) sample = -32768;
      out[written++] = static_cast<int16_t>(sample);
    }
  }
  return written;
}

ToneKind toneForResult(const std::string& output) {
  if (startsWith(output, "Reply:\n")) return ToneKind::Receive;
  if (startsWith(output, "Not sent") ||
      startsWith(output, "Delivery unknown") ||
      startsWith(output, "Request failed") ||
      startsWith(output, "Invalid reply") ||
      startsWith(output, "Request timed out") ||
      startsWith(output, "Approval needed")) {
    return ToneKind::Error;
  }
  return ToneKind::None;
}

int volumePercent(int level) {
  if (level <= 0) return 0;
  if (level >= 5) return 100;
  return level * 20;
}

int16_t applyGain(int16_t sample, int percent) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  long value = static_cast<long>(sample) * percent;
  value = value >= 0 ? (value + 50) / 100 : (value - 50) / 100;
  if (value > 32767) value = 32767;
  if (value < -32768) value = -32768;
  return static_cast<int16_t>(value);
}

bool StubAudioSink::begin() {
  active_ = true;
  return true;
}

void StubAudioSink::end() {
  active_ = false;
  pending_ = 0;
}

void StubAudioSink::clear() { pending_ = 0; }

void StubAudioSink::setVolumePercent(int percent) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  volumePercent_ = percent;
}

std::size_t StubAudioSink::write(const int16_t* samples, std::size_t count) {
  if (!active_ || !samples || count == 0) return 0;
  if (samples_.size() >= kCapacity) return 0;
  const std::size_t accepted =
      std::min(count, kCapacity - samples_.size());
  samples_.insert(samples_.end(), samples, samples + accepted);
  pending_ += accepted;
  return accepted;
}

void StubAudioSink::pump() { pending_ = 0; }

std::size_t StubAudioSink::pending() const { return pending_; }

void StubAudioSink::reset() {
  samples_.clear();
  pending_ = 0;
}

}  // namespace kaia
