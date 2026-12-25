#include "audio.h"

#include "stub_clip.h"

#include <cstring>

namespace kaia {

int16_t sph0645ToPcm16(int32_t raw) {
  // Arithmetic shift right by 15 without relying on negative-right-shift
  // behavior: floor(raw / 32768), then saturate before narrowing.
  int64_t value = static_cast<int64_t>(raw) / 32768;
  if (raw < 0 && static_cast<int64_t>(raw) % 32768 != 0) --value;
  if (value < -32768) return -32768;
  if (value > 32767) return 32767;
  return static_cast<int16_t>(value);
}

PcmRingBuffer::PcmRingBuffer(uint8_t* storage, std::size_t capacity)
    : storage_(storage), capacity_(capacity & ~std::size_t{1}) {}

std::size_t PcmRingBuffer::write(const uint8_t* data, std::size_t bytes) {
  bytes &= ~std::size_t{1};  // Whole frames only.
  if (capacity_ == 0 || bytes == 0) return 0;
  if (bytes >= capacity_) {
    // The write alone fills the buffer: keep only its last capacity bytes.
    std::memcpy(storage_, data + (bytes - capacity_), capacity_);
    head_ = 0;
    size_ = capacity_;
    return capacity_;
  }
  if (bytes + size_ > capacity_) {
    // Full: drop the oldest whole frames so the newest audio is kept.
    const std::size_t overflow = bytes + size_ - capacity_;
    head_ = (head_ + overflow) % capacity_;
    size_ -= overflow;
  }
  const std::size_t tail = (head_ + size_) % capacity_;
  const std::size_t first = capacity_ - tail < bytes ? capacity_ - tail : bytes;
  std::memcpy(storage_ + tail, data, first);
  std::memcpy(storage_, data + first, bytes - first);
  size_ += bytes;
  return bytes;
}

std::size_t PcmRingBuffer::read(uint8_t* buffer, std::size_t maxBytes) {
  std::size_t bytes = maxBytes & ~std::size_t{1};  // Whole frames only.
  if (bytes > size_) bytes = size_;
  if (bytes == 0) return 0;
  const std::size_t first =
      capacity_ - head_ < bytes ? capacity_ - head_ : bytes;
  std::memcpy(buffer, storage_ + head_, first);
  std::memcpy(buffer + first, storage_, bytes - first);
  head_ = (head_ + bytes) % capacity_;
  size_ -= bytes;
  if (size_ == 0) head_ = 0;
  return bytes;
}

std::size_t PcmRingBuffer::available() const { return size_; }

void PcmRingBuffer::clear() {
  head_ = 0;
  size_ = 0;
}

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

}  // namespace kaia
