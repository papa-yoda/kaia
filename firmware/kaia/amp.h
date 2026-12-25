#pragma once

// MAX98357A I2S amplifier output behind the pure AudioSink interface.
// Shares I2S0 with the SPH0645 mic via i2s_bus. Mono 16 kHz samples are
// duplicated into both stereo slots (amp defaults to stereo average) and
// queued in a bounded ring; pump() writes only what DMA accepts right now
// (timeout 0) so button polling and cancels are never blocked by audio.

#include <cstddef>
#include <cstdint>

#include "audio_out.h"

namespace kaia {

class I2sAudioOutput final : public AudioSink {
 public:
  static constexpr std::size_t kPendingSamples = 4096;  // 256 ms at 16 kHz.

  bool begin() override;
  void end() override;
  void clear() override;
  void setVolumePercent(int percent) override;
  std::size_t write(const int16_t* samples, std::size_t count) override;
  void pump() override;
  std::size_t pending() const override { return size_; }
  bool available() const { return active_ && busReady_; }

 private:
  void consume(std::size_t samples);

  int16_t ring_[kPendingSamples] = {};
  std::size_t head_ = 0;
  std::size_t size_ = 0;
  int volumePercent_ = 60;
  bool busReady_ = false;
  bool active_ = false;
};

}  // namespace kaia
