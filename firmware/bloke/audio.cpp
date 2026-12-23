#include "audio.h"

#include "stub_clip.h"

namespace bloke {

bool StubAudioSource::start() {
  active_ = true;
  pos_ = 0;
  return true;
}

void StubAudioSource::stop() { active_ = false; }

std::size_t StubAudioSource::read(uint8_t* buffer, std::size_t maxBytes) {
  if (!active_) return 0;
  const std::size_t bytes = maxBytes & ~std::size_t{1};  // Whole frames only.
  for (std::size_t i = 0; i < bytes; i += 2) {
    // The clip once, then silence: the stream keeps its real-time pace.
    const int16_t sample =
        pos_ < kStubClipSamples ? kStubClip[pos_++] : 0;
    buffer[i] = static_cast<uint8_t>(sample & 0xFF);         // Little-endian.
    buffer[i + 1] = static_cast<uint8_t>((sample >> 8) & 0xFF);
  }
  return bytes;
}

RecordAction Recorder::talkChanged(bool pressed) {
  if (pressed) {
    if (recording_) return RecordAction::None;
    if (!source_.start()) return RecordAction::None;
    recording_ = true;
    streamed_ = 0;
    return RecordAction::Start;
  }
  if (!recording_) return RecordAction::None;
  recording_ = false;
  source_.stop();
  return RecordAction::Finish;
}

RecordAction Recorder::previousPressed() {
  if (!recording_) return RecordAction::None;
  recording_ = false;
  source_.stop();
  streamed_ = 0;  // Discarded: nothing counts as sent beyond this point.
  return RecordAction::Cancel;
}

std::size_t Recorder::read(uint8_t* buffer, std::size_t maxBytes) {
  if (!recording_) return 0;
  const std::size_t bytes = source_.read(buffer, maxBytes);
  streamed_ += static_cast<uint32_t>(bytes);
  return bytes;
}

}  // namespace bloke
