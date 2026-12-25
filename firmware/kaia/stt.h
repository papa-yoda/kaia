#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "audio.h"

namespace kaia {

// Bounds for incoming Wyoming events: the newline-terminated JSON header
// line and its optional JSON data block are capped for every event. Binary
// payloads are capped for whole-event types; audio-chunk payloads are streamed
// and may be any length. Oversize input is a protocol error for capped events.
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
//
// Audio-chunk payloads are streamed instead of buffered whole: next() returns
// the audio-chunk header (type and data) once it is complete and leaves the
// payload unread, to be drained with readPayload() as bytes arrive. The
// payload must be fully consumed before next() can return the following event.
// Every other event type is materialised whole and keeps the
// kWyomingMaxPayloadBytes bound.
class WyomingParser {
 public:
  void feed(const char* bytes, std::size_t size);
  bool failed() const { return failed_; }
  // Returns true and fills event when an event is available. For audio-chunk
  // events event.payload is always empty and the payload is read through
  // readPayload(); returns false while an audio-chunk payload is still unread.
  bool next(WyomingEvent& event);
  // Bytes of the current audio-chunk payload that have not been read yet.
  std::size_t payloadRemaining() const { return payloadRemaining_; }
  // Copies up to maxBytes of the current audio-chunk payload into dst,
  // draining the parser's buffer. Returns 0 when no payload bytes are buffered
  // yet; feed() more input and call again. Never allocates for the payload.
  std::size_t readPayload(uint8_t* dst, std::size_t maxBytes);

 private:
  std::string buffer_;  // Received bytes not yet consumed.
  std::size_t payloadRemaining_ = 0;  // Unread bytes of current audio-chunk.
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

}  // namespace kaia
