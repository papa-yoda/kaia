#include "amp.h"

#include <algorithm>
#include <cstring>

#include <driver/i2s.h>

#include "i2s_bus.h"

namespace kaia {
namespace {
constexpr std::size_t kFramesPerWrite = 128;
}

bool I2sAudioOutput::begin() {
  busReady_ = i2sBusBegin();
  active_ = busReady_;
  head_ = 0;
  size_ = 0;
  if (busReady_) setVolumePercent(volumePercent_);
  return busReady_;
}

void I2sAudioOutput::end() {
  clear();
  active_ = false;
}

void I2sAudioOutput::clear() {
  head_ = 0;
  size_ = 0;
  i2sBusZeroDma();
}

void I2sAudioOutput::setVolumePercent(int percent) {
  volumePercent_ = std::max(0, std::min(100, percent));
}

std::size_t I2sAudioOutput::write(const int16_t* samples, std::size_t count) {
  if (!active_ || !busReady_ || !samples || count == 0) return 0;
  const std::size_t space = kPendingSamples - size_;
  if (space == 0) return 0;
  const std::size_t accepted = std::min(count, space);
  const std::size_t tail = (head_ + size_) % kPendingSamples;
  const std::size_t first = std::min(accepted, kPendingSamples - tail);
  std::memcpy(ring_ + tail, samples, first * sizeof(int16_t));
  if (accepted > first) {
    std::memcpy(ring_, samples + first, (accepted - first) * sizeof(int16_t));
  }
  size_ += accepted;
  return accepted;
}

void I2sAudioOutput::consume(std::size_t samples) {
  if (samples >= size_) {
    head_ = 0;
    size_ = 0;
  } else {
    head_ = (head_ + samples) % kPendingSamples;
    size_ -= samples;
  }
}

void I2sAudioOutput::pump() {
  if (!active_ || !busReady_ || size_ == 0) return;
  if (volumePercent_ == 0) {
    consume(size_);
    return;
  }
  int32_t stereo[kFramesPerWrite * 2];
  while (size_ > 0) {
    const std::size_t frames = std::min(size_, kFramesPerWrite);
    for (std::size_t i = 0; i < frames; ++i) {
      const std::size_t idx = (head_ + i) % kPendingSamples;
      const int16_t gained = applyGain(ring_[idx], volumePercent_);
      // Duplicate mono into both L/R slots; top 16 bits match the shared
      // 32-bit slot format used by the mic.
      const int32_t slot = static_cast<int32_t>(gained) << 16;
      stereo[2 * i] = slot;
      stereo[2 * i + 1] = slot;
    }
    std::size_t written = 0;
    const std::size_t bytes = frames * 2 * sizeof(int32_t);
    if (i2s_write(kI2sBusPort, stereo, bytes, &written, 0) != ESP_OK) break;
    const std::size_t done = written / (2 * sizeof(int32_t));
    if (done == 0) break;
    consume(done);
    if (done < frames) break;
  }
}

}  // namespace kaia
