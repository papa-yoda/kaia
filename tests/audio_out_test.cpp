#include "audio_out.h"

#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(expression)                                                     \
  do {                                                                        \
    if (!(expression)) {                                                      \
      std::cerr << __LINE__ << ": CHECK failed: " #expression << '\n';        \
      std::exit(1);                                                           \
    }                                                                         \
  } while (false)

void tones() {
  CHECK(kaia::toneSampleCount(kaia::ToneKind::None) == 0);
  CHECK(kaia::toneSampleCount(kaia::ToneKind::Send) == 45u * 16u);
  CHECK(kaia::toneSampleCount(kaia::ToneKind::Receive) == 70u * 16u);
  CHECK(kaia::toneSampleCount(kaia::ToneKind::Error) ==
        (60u + 80u) * 16u);

  const kaia::ToneKind kinds[] = {kaia::ToneKind::Send,
                                  kaia::ToneKind::Receive,
                                  kaia::ToneKind::Error};
  for (const kaia::ToneKind kind : kinds) {
    const std::size_t total = kaia::toneSampleCount(kind);
    std::vector<int16_t> first(total);
    std::vector<int16_t> second(total);
    CHECK(kaia::renderTone(kind, first.data(), first.size()) == total);
    CHECK(kaia::renderTone(kind, second.data(), second.size()) == total);
    for (std::size_t i = 0; i < total; ++i) {
      CHECK(first[i] == second[i]);  // Deterministic.
      CHECK(first[i] >= -6000 && first[i] <= 6000);  // Quiet before volume.
    }
    int peak = 0;
    for (const int16_t sample : first) {
      const int magnitude = sample < 0 ? -sample : sample;
      if (magnitude > peak) peak = magnitude;
    }
    CHECK(peak > 3000);              // Audible shape, not silence.
    CHECK(first.front() == 0);       // Faded edge avoids clicks.
    CHECK(first.back() == 0);
  }

  // Partial buffer renders only what fits; None writes nothing.
  int16_t small[10] = {};
  CHECK(kaia::renderTone(kaia::ToneKind::Send, small, 10) == 10);
  int16_t none[4] = {};
  CHECK(kaia::renderTone(kaia::ToneKind::None, none, 4) == 0);
  CHECK(kaia::renderTone(kaia::ToneKind::Send, nullptr, 4) == 0);
  CHECK(kaia::renderTone(kaia::ToneKind::Send, small, 0) == 0);
  std::cout << "PASS tones: quiet deterministic send/receive/error with faded edges\n";
}

void toneMapping() {
  CHECK(kaia::toneForResult("Reply:\nok\n") == kaia::ToneKind::Receive);
  CHECK(kaia::toneForResult("Not sent.\n") == kaia::ToneKind::Error);
  CHECK(kaia::toneForResult("Delivery unknown. Check agent before repeating.\n") ==
        kaia::ToneKind::Error);
  CHECK(kaia::toneForResult("Request failed (HTTP 500). No automatic resend.\n") ==
        kaia::ToneKind::Error);
  CHECK(kaia::toneForResult("Invalid reply. No automatic resend.\n") ==
        kaia::ToneKind::Error);
  CHECK(kaia::toneForResult(
            "Request timed out. Delivery unknown. Check agent before repeating.\n") ==
        kaia::ToneKind::Error);
  CHECK(kaia::toneForResult("Approval needed\nCheck agent") ==
        kaia::ToneKind::Error);
  CHECK(kaia::toneForResult("Cancelled.\n") == kaia::ToneKind::None);
  CHECK(kaia::toneForResult("Staged. Hold Talk and release to send.\n") ==
        kaia::ToneKind::None);
  CHECK(kaia::toneForResult("") == kaia::ToneKind::None);
  std::cout << "PASS tone mapping: reply receive, failures error, cancel/stage silent\n";
}

void volume() {
  CHECK(kaia::volumePercent(-1) == 0);
  CHECK(kaia::volumePercent(0) == 0);
  CHECK(kaia::volumePercent(1) == 20);
  CHECK(kaia::volumePercent(3) == 60);
  CHECK(kaia::volumePercent(5) == 100);
  CHECK(kaia::volumePercent(9) == 100);

  CHECK(kaia::applyGain(1000, 100) == 1000);
  CHECK(kaia::applyGain(1000, 60) == 600);
  CHECK(kaia::applyGain(-1000, 60) == -600);
  CHECK(kaia::applyGain(1000, 0) == 0);
  CHECK(kaia::applyGain(32767, 100) == 32767);
  CHECK(kaia::applyGain(-32768, 100) == -32768);
  std::cout << "PASS volume: 0..5 -> 0..100 percent, saturating gain\n";
}

void stubSink() {
  kaia::StubAudioSink sink;
  const int16_t samples[3] = {10, -20, 30};
  CHECK(sink.write(samples, 3) == 0);  // Inactive until begin.
  CHECK(sink.begin());
  CHECK(sink.active());
  CHECK(sink.write(samples, 3) == 3);
  CHECK(sink.pending() == 3);
  CHECK(sink.samples().size() == 3);
  CHECK(sink.samples()[1] == -20);
  sink.pump();
  CHECK(sink.pending() == 0);
  CHECK(sink.samples().size() == 3);  // Log kept after pump.
  sink.setVolumePercent(150);
  CHECK(sink.volumePercent() == 100);
  sink.setVolumePercent(-5);
  CHECK(sink.volumePercent() == 0);
  sink.clear();
  sink.reset();
  CHECK(sink.samples().empty());
  sink.end();
  CHECK(!sink.active());
  CHECK(sink.write(samples, 3) == 0);
  std::cout << "PASS stub sink: bounded write/pump/clear/volume and inactive guard\n";
}

int main() {
  tones();
  toneMapping();
  volume();
  stubSink();
}
