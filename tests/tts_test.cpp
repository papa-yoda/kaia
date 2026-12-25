#include "stt.h"
#include "tts.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(expression)                                                     \
  do {                                                                        \
    if (!(expression)) {                                                      \
      std::cerr << __LINE__ << ": CHECK failed: " #expression << '\n';        \
      std::exit(1);                                                           \
    }                                                                         \
  } while (false)

void synthesizeFrames() {
  CHECK(kaia::wyomingSynthesize("", "").empty());
  const std::string frame = kaia::wyomingSynthesize("hello there", "");
  const std::string data = R"({"text":"hello there"})";
  const std::string header =
      "{\"type\":\"synthesize\",\"data_length\":" +
      std::to_string(data.size()) + ",\"payload_length\":0}\n";
  CHECK(frame.size() == header.size() + data.size());
  CHECK(frame.compare(0, header.size(), header) == 0);
  CHECK(frame.compare(header.size(), data.size(), data) == 0);

  const std::string voiced = kaia::wyomingSynthesize("hi", "en_US");
  CHECK(voiced.find("\"voice\":\"en_US\"") != std::string::npos);

  // JSON escaping for quotes/newlines comes from ArduinoJson.
  const std::string escaped = kaia::wyomingSynthesize("say \"hi\"\nnow", "");
  CHECK(escaped.find("\\\"hi\\\"") != std::string::npos);
  CHECK(escaped.find("\\n") != std::string::npos);
  std::cout << "PASS tts frames: synthesize data_length framing, voice hint, escaping, empty skipped\n";
}

void audioStartParsing() {
  kaia::TtsFormat format;
  CHECK(kaia::parseTtsAudioStart(R"({"rate":22050,"width":2,"channels":1})",
                                 format));
  CHECK(format.valid() && format.rate == 22050 && format.width == 2 &&
        format.channels == 1);
  CHECK(kaia::parseTtsAudioStart(R"({"rate":16000,"width":2,"channels":2})",
                                 format));
  CHECK(format.channels == 2);

  const char* bad[] = {
      "not json", "{}", R"({"rate":22050,"width":2})",
      R"({"rate":7999,"width":2,"channels":1})",
      R"({"rate":48001,"width":2,"channels":1})",
      R"({"rate":22050,"width":1,"channels":1})",
      R"({"rate":22050,"width":4,"channels":1})",
      R"({"rate":22050,"width":2,"channels":0})",
      R"({"rate":22050,"width":2,"channels":3})",
      R"({"rate":-16000,"width":2,"channels":1})"};
  for (const char* json : bad) {
    kaia::TtsFormat rejected;
    CHECK(!kaia::parseTtsAudioStart(json, rejected));
  }
  std::cout << "PASS tts format: 8-48 kHz, 16-bit mono/stereo accepted, invalid rejected\n";
}

void resamplerBasics() {
  kaia::PcmResampler resampler;
  CHECK(!resampler.configure(22050, 1, 1));
  CHECK(!resampler.configure(22050, 3, 2));
  CHECK(!resampler.configure(22050, 1, 4));
  CHECK(!resampler.configure(7999, 1, 2));
  CHECK(!resampler.configure(48001, 1, 2));
  CHECK(!resampler.configured());

  // 16 kHz mono is identity and emits the first sample immediately.
  CHECK(resampler.configure(16000, 1, 2));
  const uint8_t mono[6] = {0x00, 0x00, 0xE8, 0x03, 0x18, 0xFC};  // 0,1000,-1000
  int16_t out[16] = {};
  bool overflow = false;
  const std::size_t count =
      resampler.process(mono, sizeof(mono), out, 16, overflow);
  CHECK(!overflow && count == 3);
  CHECK(out[0] == 0 && out[1] == 1000 && out[2] == -1000);

  // Stereo is averaged to mono.
  kaia::PcmResampler stereo;
  CHECK(stereo.configure(16000, 2, 2));
  const uint8_t twoFrames[8] = {0x64, 0x00, 0xC8, 0x00,  // 100,200 -> 150
                                0x2C, 0x01, 0x90, 0x01}; // 300,400 -> 350
  int16_t stereoOut[8] = {};
  const std::size_t stereoCount =
      stereo.process(twoFrames, sizeof(twoFrames), stereoOut, 8, overflow);
  CHECK(!overflow && stereoCount == 2);
  CHECK(stereoOut[0] == 150 && stereoOut[1] == 350);

  // 8 kHz mono upsamples linearly (2x).
  kaia::PcmResampler upsample;
  CHECK(upsample.configure(8000, 1, 2));
  const uint8_t low[4] = {0x00, 0x00, 0xE8, 0x03};  // 0, 1000
  int16_t upOut[8] = {};
  const std::size_t upCount =
      upsample.process(low, sizeof(low), upOut, 8, overflow);
  CHECK(!overflow && upCount == 3);
  CHECK(upOut[0] == 0 && upOut[1] == 500 && upOut[2] == 1000);

  // Partial frames carry across calls.
  kaia::PcmResampler carry;
  CHECK(carry.configure(16000, 1, 2));
  int16_t carryOut[4] = {};
  CHECK(carry.process(mono, 1, carryOut, 4, overflow) == 0);
  CHECK(carry.process(mono + 1, 1, carryOut, 4, overflow) == 1);
  CHECK(carryOut[0] == 0);
  CHECK(carry.process(mono + 2, 4, carryOut, 4, overflow) == 2);
  CHECK(carryOut[0] == 1000 && carryOut[1] == -1000);
  std::cout << "PASS resampler: identity, stereo downmix, 8k upsample, partial-frame carry, invalid formats\n";
}

double sineRms(uint32_t rate, double freq, double amplitude,
               std::size_t frames, std::size_t skip) {
  kaia::PcmResampler resampler;
  CHECK(resampler.configure(rate, 1, 2));
  constexpr double kPi = 3.14159265358979323846;
  std::vector<uint8_t> input(frames * 2);
  for (std::size_t i = 0; i < frames; ++i) {
    const double s = amplitude * std::sin(2.0 * kPi * freq *
                                          static_cast<double>(i) /
                                          static_cast<double>(rate));
    const long v = static_cast<long>(s >= 0.0 ? std::floor(s + 0.5)
                                               : std::ceil(s - 0.5));
    const int16_t sample = static_cast<int16_t>(v);
    input[2 * i] = static_cast<uint8_t>(sample & 0xFF);
    input[2 * i + 1] = static_cast<uint8_t>((sample >> 8) & 0xFF);
  }
  std::vector<int16_t> out(resampler.maxOutputSamples(input.size()));
  bool overflow = false;
  const std::size_t count = resampler.process(
      input.data(), input.size(), out.data(), out.size(), overflow);
  CHECK(!overflow);
  CHECK(count > skip + 100);
  double energy = 0.0;
  for (std::size_t i = skip; i < count; ++i) {
    energy += static_cast<double>(out[i]) * static_cast<double>(out[i]);
  }
  return std::sqrt(energy / static_cast<double>(count - skip));
}

void resamplerAntiAlias() {
  // 1 kHz passes through the anti-aliasing low-pass at comparable RMS.
  const double rms1k = sineRms(22050, 1000.0, 12000.0, 11025, 400);
  const double expected = 12000.0 / std::sqrt(2.0);
  CHECK(rms1k > expected * 0.8 && rms1k < expected * 1.2);

  // 10 kHz is far above the ~7.2 kHz cutoff and must be strongly attenuated
  // relative to the 1 kHz passband reference (alias suppression > 30 dB).
  const double rms10k = sineRms(22050, 10000.0, 12000.0, 11025, 400);
  const double ratio = rms10k / rms1k;
  const double attenuationDb = 20.0 * std::log10(ratio);
  CHECK(rms10k < rms1k * 0.0316227766);  // -30 dB
  std::cout << "PASS resampler anti-alias: 22050->16000 1 kHz RMS "
            << static_cast<long>(rms1k) << ", 10 kHz attenuation "
            << static_cast<long>(-attenuationDb) << " dB\n";
}

void resamplerBounds() {
  // 0.2 s at 22.05 kHz -> 3200 samples at 16 kHz.
  kaia::PcmResampler resampler;
  CHECK(resampler.configure(22050, 1, 2));
  constexpr std::size_t kFrames = 4410;
  std::vector<uint8_t> input(kFrames * 2);
  for (std::size_t i = 0; i < kFrames; ++i) {
    const int16_t sample = static_cast<int16_t>((i * 7) % 3000 - 1500);
    input[2 * i] = static_cast<uint8_t>(sample & 0xFF);
    input[2 * i + 1] = static_cast<uint8_t>((sample >> 8) & 0xFF);
  }
  const std::size_t bound = resampler.maxOutputSamples(input.size());
  CHECK(bound >= 3200);
  std::vector<int16_t> out(bound);
  bool overflow = false;
  const std::size_t count =
      resampler.process(input.data(), input.size(), out.data(), out.size(),
                        overflow);
  CHECK(!overflow);
  CHECK(count >= 3198 && count <= 3201);
  CHECK(count <= bound);

  // A buffer smaller than required reports overflow without overrunning.
  kaia::PcmResampler tight;
  CHECK(tight.configure(16000, 1, 2));
  int16_t tiny[2] = {};
  const uint8_t three[6] = {0, 0, 1, 0, 2, 0};
  overflow = false;
  const std::size_t written =
      tight.process(three, sizeof(three), tiny, 2, overflow);
  CHECK(overflow);
  CHECK(written == 2);
  CHECK(tiny[0] == 0 && tiny[1] == 1);
  CHECK(tight.maxOutputSamples(0) >= 3);
  std::cout << "PASS resampler bounds: 22050->16000 count bounded, overflow flagged without overrun\n";
}

kaia::WyomingEvent feedEvent(kaia::WyomingParser& parser,
                             const std::string& wire) {
  parser.feed(wire.data(), wire.size());
  kaia::WyomingEvent event;
  CHECK(parser.next(event));
  return event;
}

void streamEvents() {
  const std::string format = R"({"rate":16000,"width":2,"channels":1})";
  const std::string start ="{\"type\":\"audio-start\",\"data_length\":" +
                           std::to_string(format.size()) + "}\n" + format;
  const uint8_t pcm[6] = {0x00, 0x00, 0xE8, 0x03, 0x18, 0xFC};
  const std::string chunkHeader =
      "{\"type\":\"audio-chunk\",\"payload_length\":6}\n";
  const std::string stop = "{\"type\":\"audio-stop\"}\n";

  kaia::WyomingParser parser;
  kaia::TtsStream stream;
  int16_t out[16];
  std::size_t produced = 0;
  bool overflow = false;

  kaia::WyomingEvent ignore =
      feedEvent(parser, "{\"type\":\"synthesize-start\"}\n");
  CHECK(stream.handle(ignore, out, 16, produced, overflow) ==
        kaia::TtsStream::Step::Ignore);

  kaia::WyomingEvent started = feedEvent(parser, start);
  CHECK(stream.handle(started, out, 16, produced, overflow) ==
        kaia::TtsStream::Step::Started);
  CHECK(stream.started() && !stream.ended() && !stream.failed());
  CHECK(stream.format().rate == 16000);

  parser.feed(chunkHeader.data(), chunkHeader.size());
  parser.feed(reinterpret_cast<const char*>(pcm), sizeof(pcm));
  kaia::WyomingEvent chunk;
  CHECK(parser.next(chunk));
  CHECK(chunk.type == "audio-chunk");
  CHECK(chunk.payload.empty());
  uint8_t drained[6] = {};
  CHECK(parser.readPayload(drained, sizeof(drained)) == 6);
  CHECK(stream.handle(chunk, out, 16, produced, overflow) ==
        kaia::TtsStream::Step::Audio);
  CHECK(stream.audio(drained, sizeof(drained), out, 16, produced, overflow) ==
        kaia::TtsStream::Step::Audio);
  CHECK(!overflow && produced == 3);
  CHECK(out[0] == 0 && out[1] == 1000 && out[2] == -1000);

  kaia::WyomingEvent ended = feedEvent(parser, stop);
  CHECK(stream.handle(ended, out, 16, produced, overflow) ==
        kaia::TtsStream::Step::Stopped);
  CHECK(stream.ended());

  // Chunk after stop is an error; failure latches.
  kaia::WyomingEvent late = feedEvent(parser,
      "{\"type\":\"audio-chunk\",\"payload_length\":2}\n\x01\x02");
  CHECK(stream.handle(late, out, 16, produced, overflow) ==
        kaia::TtsStream::Step::Error);
  CHECK(stream.failed());

  // Malformed audio-start fails.
  kaia::WyomingParser badParser;
  kaia::TtsStream badStream;
  const std::string badStart = "{\"type\":\"audio-start\",\"data\":{}}\n";
  kaia::WyomingEvent bad = feedEvent(badParser, badStart);
  CHECK(badStream.handle(bad, out, 16, produced, overflow) ==
        kaia::TtsStream::Step::Error);
  CHECK(badStream.failed());

  // Chunk before audio-start fails.
  kaia::WyomingParser earlyParser;
  kaia::TtsStream earlyStream;
  kaia::WyomingEvent early = feedEvent(earlyParser,
      "{\"type\":\"audio-chunk\",\"payload_length\":2}\n\x01\x02");
  CHECK(earlyStream.handle(early, out, 16, produced, overflow) ==
        kaia::TtsStream::Step::Error);
  CHECK(earlyStream.failed());

  // Overflow is reported and latches failed.
  kaia::WyomingParser overflowParser;
  kaia::TtsStream overflowStream;
  kaia::WyomingEvent overflowStart = feedEvent(overflowParser, start);
  CHECK(overflowStream.handle(overflowStart, out, 16, produced, overflow) ==
        kaia::TtsStream::Step::Started);
  const std::string bigHeader =
      "{\"type\":\"audio-chunk\",\"payload_length\":20}\n";
  std::string big(20, '\x01');
  overflowParser.feed(bigHeader.data(), bigHeader.size());
  overflowParser.feed(big.data(), big.size());
  kaia::WyomingEvent bigChunk;
  CHECK(overflowParser.next(bigChunk));
  uint8_t bigBytes[20] = {};
  CHECK(overflowParser.readPayload(bigBytes, sizeof(bigBytes)) == 20);
  int16_t small[2] = {};
  CHECK(overflowStream.audio(bigBytes, sizeof(bigBytes), small, 2, produced,
                             overflow) == kaia::TtsStream::Step::Error);
  CHECK(overflow && overflowStream.failed());
  CHECK(produced <= 2);

  // audio() rejects data before audio-start.
  kaia::TtsStream unstarted;
  CHECK(unstarted.audio(pcm, 2, out, 16, produced, overflow) ==
        kaia::TtsStream::Step::Error);
  CHECK(unstarted.failed());
  std::cout << "PASS tts stream: start/chunk/stop events, resampled output, invalid order/format/overflow fail\n";
}

int main() {
  synthesizeFrames();
  audioStartParsing();
  resamplerBasics();
  resamplerAntiAlias();
  resamplerBounds();
  streamEvents();
}
