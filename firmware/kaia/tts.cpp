#include "tts.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cmath>

namespace kaia {

bool TtsFormat::valid() const {
  return rate >= 8000 && rate <= 48000 && width == 2 &&
         (channels == 1 || channels == 2);
}

std::string wyomingSynthesize(const std::string& text,
                              const std::string& voice) {
  if (text.empty()) return "";
  JsonDocument data;
  data["text"] = text;
  if (!voice.empty()) data["voice"] = voice;
  std::string dataJson;
  serializeJson(data, dataJson);
  std::string frame = "{\"type\":\"synthesize\",\"data_length\":" +
                      std::to_string(dataJson.size()) +
                      ",\"payload_length\":0}\n";
  frame += dataJson;
  return frame;
}

bool parseTtsAudioStart(const std::string& dataJson, TtsFormat& format) {
  JsonDocument doc;
  if (deserializeJson(doc, dataJson)) return false;
  const JsonVariantConst rate = doc["rate"];
  const JsonVariantConst width = doc["width"];
  const JsonVariantConst channels = doc["channels"];
  if (!rate.is<int>() || !width.is<int>() || !channels.is<int>()) return false;
  const long r = rate.as<long>();
  const long w = width.as<long>();
  const long c = channels.as<long>();
  if (r < 0 || w < 0 || c < 0) return false;
  TtsFormat parsed;
  parsed.rate = static_cast<uint32_t>(r);
  parsed.width = static_cast<uint8_t>(w);
  parsed.channels = static_cast<uint8_t>(c);
  if (!parsed.valid()) return false;
  format = parsed;
  return true;
}

bool PcmResampler::configure(uint32_t inputRate, uint8_t channels,
                             uint8_t width) {
  configured_ = false;
  havePrev_ = false;
  useFir_ = false;
  carrySize_ = 0;
  frameIndex_ = 0;
  nextPos_ = 0.0;
  prev_ = 0;
  historyPos_ = 0;
  for (auto& h : history_) h = 0;
  if (inputRate < 8000 || inputRate > 48000) return false;
  if (width != 2) return false;
  if (channels != 1 && channels != 2) return false;
  inputRate_ = inputRate;
  channels_ = channels;
  frameBytes_ = static_cast<std::size_t>(channels) * width;
  step_ = static_cast<double>(inputRate) /
          static_cast<double>(kAudioSampleRate);
  if (inputRate > 16000) {
    // Anti-aliased downsampling (e.g. Kokoro 24 kHz): 49-tap Hann-windowed
    // sinc low-pass at 0.45 * 16 kHz, evaluated at 64 fractional-delay
    // phases over the 49-sample history ring. Each phase is normalized to
    // unity DC gain. Lower/equal rates keep the exact linear path.
    constexpr double kPi = 3.14159265358979323846;
    const double halfWidth = static_cast<double>((kFirTaps - 1) / 2);
    const double fcNorm =
        (0.45 * static_cast<double>(kAudioSampleRate)) /
        static_cast<double>(inputRate);
    for (int phase = 0; phase < kFirPhases; ++phase) {
      const double frac = static_cast<double>(phase) /
                          static_cast<double>(kFirPhases - 1);
      double sum = 0.0;
      for (int k = 0; k < kFirTaps; ++k) {
        // Kernel offset relative to history sample k (newest at k = taps-1).
        const double t = (halfWidth - 1.0) + frac - static_cast<double>(k);
        double coeff = 0.0;
        if (std::fabs(t) < halfWidth) {
          const double x = 2.0 * fcNorm * t;
          const double sinc =
              (std::fabs(x) < 1e-9) ? 1.0 : std::sin(kPi * x) / (kPi * x);
          const double w =
              0.5 * (1.0 + std::cos(kPi * t / halfWidth));
          coeff = sinc * w;
        }
        firCoeffs_[phase][k] = static_cast<float>(coeff);
        sum += coeff;
      }
      if (sum != 0.0) {
        const float inv = static_cast<float>(1.0 / sum);
        for (int k = 0; k < kFirTaps; ++k) firCoeffs_[phase][k] *= inv;
      }
    }
    useFir_ = true;
  }
  configured_ = true;
  return true;
}

std::size_t PcmResampler::maxOutputSamples(std::size_t bytes) const {
  if (!configured_ || !frameBytes_) return 0;
  const std::size_t frames = (carrySize_ + bytes) / frameBytes_;
  // At most ceil(frames * 16000 / rate) outputs plus the initial sample and
  // interpolation rounding headroom.
  const std::size_t scaled =
      frames * static_cast<std::size_t>(kAudioSampleRate);
  return (scaled + inputRate_ - 1) / inputRate_ + 3;
}

void PcmResampler::emit(int32_t value, int16_t* out, std::size_t maxSamples,
                        std::size_t& count, bool& overflow) {
  if (overflow) return;
  if (count >= maxSamples) {
    overflow = true;
    return;
  }
  long clamped = value;
  if (clamped > 32767) clamped = 32767;
  if (clamped < -32768) clamped = -32768;
  out[count++] = static_cast<int16_t>(clamped);
}

void PcmResampler::processMono(int32_t sample, int16_t* out,
                               std::size_t maxSamples, std::size_t& count,
                               bool& overflow) {
  if (!havePrev_) {
    havePrev_ = true;
    prev_ = sample;
    frameIndex_ = 0;
    nextPos_ = 0.0;
    if (useFir_) {
      for (auto& h : history_) h = sample;
      historyPos_ = 0;
    }
    emit(prev_, out, maxSamples, count, overflow);
    nextPos_ = step_;
    return;
  }
  ++frameIndex_;
  if (useFir_) {
    historyPos_ = (historyPos_ + 1) % kFirHistory;
    history_[historyPos_] = sample;
  }
  while (nextPos_ <= static_cast<double>(frameIndex_) + 1e-9) {
    if (overflow) return;
    double frac = nextPos_ - static_cast<double>(frameIndex_ - 1);
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;
    double value;
    if (useFir_) {
      const double pf = frac * static_cast<double>(kFirPhases - 1);
      int i0 = static_cast<int>(pf);
      if (i0 > kFirPhases - 2) i0 = kFirPhases - 2;
      if (i0 < 0) i0 = 0;
      const float alpha = static_cast<float>(pf - i0);
      const float* row0 = firCoeffs_[i0];
      const float* row1 = firCoeffs_[i0 + 1];
      float sum = 0.0f;
      std::size_t idx = (historyPos_ + 1) % kFirHistory;
      for (int k = 0; k < kFirTaps; ++k) {
        const float c = row0[k] + (row1[k] - row0[k]) * alpha;
        sum += c * static_cast<float>(history_[idx]);
        if (++idx == kFirHistory) idx = 0;
      }
      value = sum;
    } else {
      value = static_cast<double>(prev_) +
              (static_cast<double>(sample) - static_cast<double>(prev_)) * frac;
    }
    const long rounded = static_cast<long>(
        value >= 0.0 ? std::floor(value + 0.5) : std::ceil(value - 0.5));
    emit(static_cast<int32_t>(rounded), out, maxSamples, count, overflow);
    nextPos_ += step_;
  }
  prev_ = sample;
}

std::size_t PcmResampler::process(const uint8_t* data, std::size_t bytes,
                                  int16_t* out, std::size_t maxSamples,
                                  bool& overflow) {
  overflow = false;
  if (!configured_ || !data || bytes == 0) return 0;
  std::size_t count = 0;
  for (std::size_t i = 0; i < bytes; ++i) {
    carry_[carrySize_++] = data[i];
    if (carrySize_ < frameBytes_) continue;
    carrySize_ = 0;
    int32_t sum = 0;
    for (uint8_t ch = 0; ch < channels_; ++ch) {
      const uint16_t raw =
          static_cast<uint16_t>(carry_[2 * ch]) |
          (static_cast<uint16_t>(carry_[2 * ch + 1]) << 8);
      sum += static_cast<int16_t>(raw);
    }
    const int32_t mono = sum / static_cast<int32_t>(channels_);
    processMono(mono, out, maxSamples, count, overflow);
    if (overflow) {
      carrySize_ = 0;
      break;
    }
  }
  return count;
}

TtsStream::Step TtsStream::handle(const WyomingEvent& event, int16_t* out,
                                  std::size_t maxSamples,
                                  std::size_t& outSamples, bool& overflow) {
  outSamples = 0;
  overflow = false;
  if (failed_) return Step::Error;
  if (event.type == "audio-start") {
    if (started_) {
      failed_ = true;
      return Step::Error;
    }
    if (!parseTtsAudioStart(event.data, format_) ||
        !resampler_.configure(format_.rate, format_.channels, format_.width)) {
      failed_ = true;
      return Step::Error;
    }
    started_ = true;
    return Step::Started;
  }
  if (event.type == "audio-chunk") {
    if (event.payload.empty()) {
      if (!started_ || ended_) {
        failed_ = true;
        return Step::Error;
      }
      return Step::Audio;
    }
    return audio(reinterpret_cast<const uint8_t*>(event.payload.data()),
                 event.payload.size(), out, maxSamples, outSamples, overflow);
  }
  if (event.type == "audio-stop") {
    if (!started_) {
      failed_ = true;
      return Step::Error;
    }
    ended_ = true;
    return Step::Stopped;
  }
  return Step::Ignore;
}

TtsStream::Step TtsStream::audio(const uint8_t* data, std::size_t bytes,
                                 int16_t* out, std::size_t maxSamples,
                                 std::size_t& outSamples, bool& overflow) {
  outSamples = 0;
  overflow = false;
  if (failed_) return Step::Error;
  if (!started_ || ended_) {
    failed_ = true;
    return Step::Error;
  }
  outSamples = resampler_.process(data, bytes, out, maxSamples, overflow);
  if (overflow) {
    failed_ = true;
    return Step::Error;
  }
  return Step::Audio;
}

}  // namespace kaia
