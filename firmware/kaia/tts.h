#pragma once

// Wyoming text-to-speech framing, response event handling and a bounded
// streaming resampler. Pure C++ (ArduinoJson is used in tts.cpp) so host
// tests cover the wire format, format parsing and sample-rate/channel bounds
// without a network or I2S hardware.

#include <cstddef>
#include <cstdint>
#include <string>

#include "audio.h"
#include "stt.h"

namespace kaia {

// Builds one standard Wyoming synthesize event: a newline-terminated header
// carrying data_length and payload_length, followed by the JSON data block.
// Empty text produces no frame. voice is optional; empty omits the hint so
// the TTS server uses its configured voice. The homelab Kokoro server
// ignores a plain-string voice here, so select it server-side.
std::string wyomingSynthesize(const std::string& text,
                              const std::string& voice = "");

// Audio format announced by the server's audio-start event.
struct TtsFormat {
  uint32_t rate = 0;
  uint8_t width = 0;     // Bytes per sample; only 16-bit (2) is accepted.
  uint8_t channels = 0;  // Mono (1) or stereo (2) is accepted.
  bool valid() const;
};

// Parses an audio-start data block. Missing, non-integer, out-of-range or
// unsupported values (rate outside 8-48 kHz, width != 2, channels not 1/2)
// are rejected.
bool parseTtsAudioStart(const std::string& dataJson, TtsFormat& format);

// Streaming converter from a server PCM format to the device's 16 kHz mono
// 16 kHz output. Stereo is averaged to mono; rates up to 16 kHz use linear
// interpolation, while rates above 16 kHz (e.g. Kokoro 24 kHz) use a
// 49-tap polyphase windowed-sinc anti-aliasing low-pass before output.
// Output is always bounded by the caller's buffer; overflow is reported
// rather than growing memory.
class PcmResampler {
 public:
  bool configure(uint32_t inputRate, uint8_t channels, uint8_t width);
  bool configured() const { return configured_; }
  uint32_t inputRate() const { return inputRate_; }
  uint8_t channels() const { return channels_; }

  // Consumes complete input frames and writes up to maxSamples converted
  // samples. A trailing partial frame is kept for the next call. If more
  // output than maxSamples would be produced, overflow is set and the
  // remainder of this input is dropped (the stream should then fail).
  std::size_t process(const uint8_t* data, std::size_t bytes, int16_t* out,
                      std::size_t maxSamples, bool& overflow);

  // Safe upper bound on output samples for `bytes` of input at the current
  // format (including any carried partial frame).
  std::size_t maxOutputSamples(std::size_t bytes) const;

 private:
  void emit(int32_t value, int16_t* out, std::size_t maxSamples,
            std::size_t& count, bool& overflow);
  void processMono(int32_t sample, int16_t* out, std::size_t maxSamples,
                   std::size_t& count, bool& overflow);

  static constexpr int kFirTaps = 49;
  static constexpr int kFirPhases = 64;
  static constexpr int kFirHistory = kFirTaps;

  bool configured_ = false;
  bool havePrev_ = false;
  bool useFir_ = false;
  uint32_t inputRate_ = 0;
  uint8_t channels_ = 0;
  std::size_t frameBytes_ = 0;
  double step_ = 1.0;      // Input samples per output sample.
  double nextPos_ = 0.0;   // Next output position in input-sample units.
  std::size_t frameIndex_ = 0;
  int32_t prev_ = 0;
  float firCoeffs_[kFirPhases][kFirTaps] = {};
  int32_t history_[kFirHistory] = {};
  std::size_t historyPos_ = 0;
  uint8_t carry_[4] = {};
  std::size_t carrySize_ = 0;
};

// State machine over parsed Wyoming events returned by a Wyoming TTS server.
class TtsStream {
 public:
  enum class Step { Ignore, Started, Audio, Stopped, Error };

  // Processes one complete event. For audio-chunk events, converted 16 kHz
  // mono samples are written to out and outSamples is set. Unknown event
  // types are ignored; malformed/unsupported/failed streams latch failed().
  Step handle(const WyomingEvent& event, int16_t* out, std::size_t maxSamples,
              std::size_t& outSamples, bool& overflow);

  // Converts a slice of audio-chunk payload bytes. Allows streaming large
  // payloads in bounded pieces; requires a valid audio-start first.
  Step audio(const uint8_t* data, std::size_t bytes, int16_t* out,
             std::size_t maxSamples, std::size_t& outSamples, bool& overflow);

  // Clears per-stream flags without constructing a temporary. The resampler
  // is reconfigured by the next audio-start event.
  void reset() {
    started_ = false;
    ended_ = false;
    failed_ = false;
  }

  bool started() const { return started_; }
  bool ended() const { return ended_; }
  bool failed() const { return failed_; }
  const TtsFormat& format() const { return format_; }

 private:
  PcmResampler resampler_;
  TtsFormat format_;
  bool started_ = false;
  bool ended_ = false;
  bool failed_ = false;
};

}  // namespace kaia
