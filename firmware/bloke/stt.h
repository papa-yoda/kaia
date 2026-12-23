#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "audio.h"

namespace bloke {

// Bounds for incoming Wyoming events: the newline-terminated JSON header
// line, its optional JSON data block and any binary payload are all capped.
// Anything larger is a protocol error and the stream is dropped.
constexpr std::size_t kWyomingMaxHeaderBytes = 1024;
constexpr std::size_t kWyomingMaxDataBytes = 16384;
constexpr std::size_t kWyomingMaxPayloadBytes = 65536;

// Outgoing frames. Each is a newline-terminated JSON header line; audio-chunk
// is followed by payload_length raw PCM bytes in the pipeline's one format
// (16 kHz mono 16-bit little-endian). Model and language are optional hints;
// empty leaves them out so the server uses its own defaults.
std::string wyomingTranscribe(const char* model, const char* language);
std::string wyomingAudioStart();
// Empty input produces no frame: only real audio is ever framed.
std::string wyomingAudioChunk(const uint8_t* pcm, std::size_t bytes);
std::string wyomingAudioStop();

struct WyomingEvent {
  std::string type;
  std::string data;     // JSON data block; empty when the event has none.
  std::string payload;  // Binary payload; empty when the event has none.
};

// Streaming parser for the incoming Wyoming event stream. Feed bytes as they
// arrive, then poll complete events with next(). Every event parses the same
// way; the caller ignores types it does not care about. Malformed or oversize
// input latches failed() and parsing stops: drop the connection then.
class WyomingParser {
 public:
  void feed(const char* bytes, std::size_t size);
  bool failed() const { return failed_; }
  // Returns true and fills event when a complete event is available.
  bool next(WyomingEvent& event);

 private:
  std::string buffer_;  // Received bytes not yet consumed by a whole event.
  bool failed_ = false;
};

struct Transcription {
  bool ok = false;
  std::string transcript;  // Valid only when ok.
  std::string message;     // User-facing line when !ok; matches Session wording.
};

// Delivery rule: until audio-stop has left the device the server cannot have
// a complete stream, so an earlier failure is provably Not sent. Once
// audio-stop has left, the outcome is unknowable. Never resend.
Transcription failedTranscription(bool audioStopSent);

// Extracts the transcript text from a "transcript" event's JSON data block.
// Malformed JSON, missing, non-string or empty text is an invalid reply.
Transcription transcriptFromData(const std::string& dataJson);

}  // namespace bloke
