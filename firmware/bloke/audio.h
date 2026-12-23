#pragma once

#include <cstddef>
#include <cstdint>

namespace bloke {

// The pipeline's one audio format: 16 kHz mono 16-bit PCM frames.
constexpr uint32_t kAudioSampleRate = 16000;
constexpr uint16_t kAudioChannels = 1;
constexpr uint16_t kAudioBitsPerSample = 16;
constexpr uint32_t kAudioBytesPerSecond =
    kAudioSampleRate * kAudioChannels * (kAudioBitsPerSample / 8);

// The only code a microphone touches. The stub and the real I2S microphone
// (v0.0.4b) are interchangeable behind this interface, so the pipeline is
// testable without hardware.
class AudioSource {
 public:
  virtual ~AudioSource() = default;
  // Begins capture. Returns false when the source is unavailable.
  virtual bool start() = 0;
  virtual void stop() = 0;
  // Reads up to maxBytes of PCM, rounded down to whole 16-bit frames.
  // Returns 0 when not capturing.
  virtual std::size_t read(uint8_t* buffer, std::size_t maxBytes) = 0;
};

// Deterministic canned PCM for the stub pipeline: the embedded Piper clip
// (stub_clip.h), a spoken question at 16 kHz mono 16-bit, with no pins, I2S
// or timing hardware. Emits the clip once, then silence until stopped, so a
// recording has no length cap; restarting replays from the clip's beginning.
class StubAudioSource final : public AudioSource {
 public:
  bool start() override;
  void stop() override;
  std::size_t read(uint8_t* buffer, std::size_t maxBytes) override;

 private:
  bool active_ = false;
  uint32_t pos_ = 0;  // Clip samples emitted since start.
};

enum class RecordAction { None, Start, Finish, Cancel };

// Pure recording state machine fed debounced Talk/Previous edges, like
// TalkController. Holds no clip: audio leaves through read() chunk by chunk,
// so recording length is never capped by RAM. Audio already streamed cannot
// be recalled; a cancel tells the source to stop and the caller drops the
// stream without a terminating chunk.
class Recorder {
 public:
  explicit Recorder(AudioSource& source) : source_(source) {}

  // Press starts capture; release ends the stream exactly once. A release
  // after a cancel is inert, mirroring TalkController's hold semantics.
  RecordAction talkChanged(bool pressed);
  // Previous while recording stops the stream and discards the clip.
  RecordAction previousPressed();

  bool recording() const { return recording_; }
  // PCM bytes read since the current recording started.
  uint32_t streamed() const { return streamed_; }

  // While recording, reads the next PCM chunk from the source. Returns 0
  // when not recording; the caller must not stream anything then.
  std::size_t read(uint8_t* buffer, std::size_t maxBytes);

 private:
  AudioSource& source_;
  bool recording_ = false;
  uint32_t streamed_ = 0;
};

}  // namespace bloke
