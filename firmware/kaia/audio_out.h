#pragma once

// Audio output boundary and short status tones. Pure C++ so host tests can
// exercise the tone shapes, volume mapping and the sink contract without I2S
// hardware. The ESP32 implementation is amp.cpp (I2sAudioOutput).

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kaia {

// 16 kHz mono 16-bit output, matching the pipeline's one audio format.
constexpr uint32_t kOutputSampleRate = 16000;

enum class ToneKind { None, Send, Receive, Error };

// Total samples in a tone at kOutputSampleRate.
std::size_t toneSampleCount(ToneKind kind);
// Renders up to maxSamples mono 16-bit samples into out. Notes use a short
// linear fade so they never click; amplitude stays quiet before volume.
// Returns the number of samples written (0 for None or maxSamples == 0).
std::size_t renderTone(ToneKind kind, int16_t* out, std::size_t maxSamples);

// Maps a serial/Session outcome line to its status tone: a reply gives the
// receive tone, failure/Not sent/Delivery unknown/approval give the error
// tone, and staging/cancel lines stay silent.
ToneKind toneForResult(const std::string& output);

// Volume setting 0..5 -> output gain percent 0..100. Level 3 is the default.
int volumePercent(int level);
// Applies the percent gain with rounding and saturation to one sample.
int16_t applyGain(int16_t sample, int percent);

// The only code that reaches the speaker. Mono 16 kHz 16-bit samples flow
// into write(); pump() pushes queued audio to hardware without blocking long
// enough to miss a button cancel; clear() discards queued audio immediately.
class AudioSink {
 public:
  virtual ~AudioSink() = default;
  virtual bool begin() = 0;
  virtual void end() = 0;
  virtual void clear() = 0;
  virtual void setVolumePercent(int percent) = 0;
  // Queues mono samples. Returns the number accepted (may be less than count
  // when the bounded queue is full).
  virtual std::size_t write(const int16_t* samples, std::size_t count) = 0;
  virtual void pump() = 0;
  virtual std::size_t pending() const = 0;
};

// Deterministic host stub: records accepted samples in a bounded vector and
// treats pump() as draining the queue, with no hardware or timing.
class StubAudioSink : public AudioSink {
 public:
  static constexpr std::size_t kCapacity = 65536;
  bool begin() override;
  void end() override;
  void clear() override;
  void setVolumePercent(int percent) override;
  std::size_t write(const int16_t* samples, std::size_t count) override;
  void pump() override;
  std::size_t pending() const override;

  const std::vector<int16_t>& samples() const { return samples_; }
  int volumePercent() const { return volumePercent_; }
  bool active() const { return active_; }
  void reset();

 private:
  std::vector<int16_t> samples_;
  std::size_t pending_ = 0;
  int volumePercent_ = 60;
  bool active_ = false;
};

}  // namespace kaia
