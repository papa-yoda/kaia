#include "audio.h"
#include "chat.h"
#include "stub_clip.h"
#include "stt.h"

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

// Counts start/stop calls and serves a fixed repeating byte pattern.
struct FakeAudioSource : bloke::AudioSource {
  int starts = 0;
  int stops = 0;
  bool available = true;
  bool active = false;
  uint8_t next = 0;
  bool start() override {
    ++starts;
    active = available;
    return available;
  }
  void stop() override {
    ++stops;
    active = false;
  }
  std::size_t read(uint8_t* buffer, std::size_t maxBytes) override {
    if (!active) return 0;
    for (std::size_t i = 0; i < maxBytes; ++i) buffer[i] = next++;
    return maxBytes;
  }
};

void stubSource() {
  // The clip is the pipeline's one format: 16 kHz mono 16-bit.
  CHECK(bloke::kStubClipRate == bloke::kAudioSampleRate);
  bloke::StubAudioSource stub;
  uint8_t buffer[100];
  CHECK(stub.read(buffer, sizeof(buffer)) == 0);  // Silent before start.
  CHECK(stub.start());
  const std::size_t bytes = stub.read(buffer, sizeof(buffer));
  CHECK(bytes == sizeof(buffer));
  // The stream is the clip's own PCM, little-endian, from sample 0.
  for (std::size_t i = 0; i < bytes; i += 2) {
    const int16_t sample = static_cast<int16_t>(buffer[i] |
                                                (buffer[i + 1] << 8));
    CHECK(sample == bloke::kStubClip[i / 2]);
  }
  // An odd request is rounded down to whole 16-bit frames.
  CHECK(stub.read(buffer, 7) == 6);
  for (std::size_t i = 0; i < 3; ++i) {
    const int16_t sample = static_cast<int16_t>(buffer[2 * i] |
                                                (buffer[2 * i + 1] << 8));
    CHECK(sample == bloke::kStubClip[50 + i]);
  }
  // A continuing read resumes the clip rather than restarting it, runs to
  // the clip's end, then emits silence while the source stays active.
  const std::size_t done = 53;  // Samples read so far.
  const std::size_t remaining = bloke::kStubClipSamples - done;
  std::vector<uint8_t> rest(remaining * 2 + 200);
  CHECK(stub.read(rest.data(), rest.size()) == rest.size());
  for (std::size_t s = 0; s < remaining; ++s) {
    const int16_t sample = static_cast<int16_t>(rest[2 * s] |
                                                (rest[2 * s + 1] << 8));
    CHECK(sample == bloke::kStubClip[done + s]);
  }
  for (std::size_t i = remaining * 2; i < rest.size(); ++i) {
    CHECK(rest[i] == 0);  // Silence after the clip.
  }
  CHECK(stub.read(buffer, sizeof(buffer)) == sizeof(buffer));
  for (std::size_t i = 0; i < sizeof(buffer); ++i) CHECK(buffer[i] == 0);
  // Deterministic: a restart replays the exact same stream.
  stub.stop();
  CHECK(stub.read(buffer, sizeof(buffer)) == 0);  // Silent after stop.
  CHECK(stub.start());
  uint8_t again[100];
  CHECK(stub.read(again, sizeof(again)) == sizeof(again));
  for (std::size_t i = 0; i < sizeof(again); i += 2) {
    const int16_t sample = static_cast<int16_t>(again[i] |
                                                (again[i + 1] << 8));
    CHECK(sample == bloke::kStubClip[i / 2]);
  }
  std::cout << "PASS stub: embedded 16 kHz clip, silence after clip and off, restart replays, whole frames only\n";
}

void recorder() {
  using bloke::RecordAction;
  FakeAudioSource source;
  bloke::Recorder recorder(source);
  uint8_t chunk[64];

  CHECK(!recorder.recording());
  CHECK(recorder.read(chunk, sizeof(chunk)) == 0);  // Idle reads nothing.
  CHECK(recorder.talkChanged(false) == RecordAction::None);  // Inert release.
  CHECK(recorder.previousPressed() == RecordAction::None);   // Inert Previous.
  CHECK(source.starts == 0 && source.stops == 0);

  // Hold Talk: capture starts and chunks flow.
  CHECK(recorder.talkChanged(true) == RecordAction::Start);
  CHECK(recorder.recording());
  CHECK(source.starts == 1);
  CHECK(recorder.talkChanged(true) == RecordAction::None);  // Double press.
  CHECK(source.starts == 1);
  CHECK(recorder.read(chunk, sizeof(chunk)) == sizeof(chunk));
  CHECK(recorder.streamed() == 64);
  CHECK(recorder.read(chunk, sizeof(chunk)) == sizeof(chunk));
  CHECK(recorder.streamed() == 128);
  CHECK(chunk[0] == 64);  // Continuous fake pattern, no restart mid-hold.

  // Release ends the stream exactly once; no more audio flows after.
  CHECK(recorder.talkChanged(false) == RecordAction::Finish);
  CHECK(!recorder.recording());
  CHECK(source.stops == 1);
  CHECK(recorder.read(chunk, sizeof(chunk)) == 0);
  CHECK(recorder.talkChanged(false) == RecordAction::None);
  CHECK(source.stops == 1);

  // Previous while holding stops and discards; the later release is inert.
  CHECK(recorder.talkChanged(true) == RecordAction::Start);
  CHECK(recorder.read(chunk, sizeof(chunk)) == sizeof(chunk));
  CHECK(recorder.streamed() == 64);
  CHECK(recorder.previousPressed() == RecordAction::Cancel);
  CHECK(!recorder.recording());
  CHECK(recorder.streamed() == 0);  // Discarded.
  CHECK(source.stops == 2);
  CHECK(recorder.talkChanged(false) == RecordAction::None);  // No Finish.
  CHECK(source.stops == 2);

  // A source that cannot start never enters recording.
  source.available = false;
  CHECK(recorder.talkChanged(true) == RecordAction::None);
  CHECK(!recorder.recording());
  CHECK(recorder.talkChanged(false) == RecordAction::None);
  source.available = true;
  CHECK(recorder.talkChanged(true) == RecordAction::Start);
  CHECK(recorder.talkChanged(false) == RecordAction::Finish);

  std::cout << "PASS recorder: hold starts, chunks flow, release finishes once, cancel discards, inert edges\n";
}

void recorderNoLengthCap() {
  // Streaming removes the length cap: far more audio passes through than any
  // buffer could hold, in fixed-size chunks, with no growth in memory use.
  FakeAudioSource source;
  bloke::Recorder recorder(source);
  uint8_t chunk[256];
  CHECK(recorder.talkChanged(true) == bloke::RecordAction::Start);
  constexpr uint32_t kTotal = 8 * 1024 * 1024;  // 8 MiB > any ESP32 buffer.
  while (recorder.streamed() < kTotal) {
    CHECK(recorder.read(chunk, sizeof(chunk)) == sizeof(chunk));
  }
  CHECK(recorder.streamed() == kTotal);
  CHECK(recorder.talkChanged(false) == bloke::RecordAction::Finish);
  std::cout << "PASS recorder: 8 MiB streamed in 256-byte chunks, no length cap\n";
}

void wyomingFrames() {
  // transcribe: bare without hints, with name/language when configured.
  CHECK(bloke::wyomingTranscribe("", "") == "{\"type\":\"transcribe\"}\n");
  CHECK(bloke::wyomingTranscribe("tiny-int8", "en") ==
        "{\"type\":\"transcribe\",\"data\":{\"name\":\"tiny-int8\",\"language\":\"en\"}}\n");
  CHECK(bloke::wyomingTranscribe("tiny-int8", "") ==
        "{\"type\":\"transcribe\",\"data\":{\"name\":\"tiny-int8\"}}\n");
  CHECK(bloke::wyomingTranscribe("", "en") ==
        "{\"type\":\"transcribe\",\"data\":{\"language\":\"en\"}}\n");

  // audio-start carries the pipeline's one format: 16 kHz mono 16-bit.
  CHECK(bloke::wyomingAudioStart() ==
        "{\"type\":\"audio-start\",\"data\":{\"rate\":16000,\"width\":2,\"channels\":1}}\n");

  // audio-chunk: header line, then payload_length raw PCM bytes.
  const uint8_t pcm[4] = {0xE0, 0x2E, 0x20, 0xD1};
  const std::string chunk = bloke::wyomingAudioChunk(pcm, sizeof(pcm));
  const std::string header =
      "{\"type\":\"audio-chunk\",\"data\":{\"rate\":16000,\"width\":2,\"channels\":1},\"payload_length\":4}\n";
  CHECK(chunk.size() == header.size() + 4);
  CHECK(chunk.compare(0, header.size(), header) == 0);
  CHECK(std::memcmp(chunk.data() + header.size(), pcm, 4) == 0);

  // Empty chunks are never framed: only audio-stop ends the stream.
  CHECK(bloke::wyomingAudioChunk(pcm, 0).empty());
  CHECK(bloke::wyomingAudioStop() == "{\"type\":\"audio-stop\"}\n");
  std::cout << "PASS wyoming frames: transcribe hints, audio-start format, chunk header + raw PCM, empty skipped, audio-stop\n";
}

void wyomingParsing() {
  // One complete event with inline data in a single feed.
  bloke::WyomingParser parser;
  const std::string single =
      "{\"type\":\"transcript\",\"data\":{\"text\":\"hello there\"}}\n";
  parser.feed(single.data(), single.size());
  bloke::WyomingEvent event;
  CHECK(parser.next(event));
  CHECK(event.type == "transcript");
  CHECK(event.data == "{\"text\":\"hello there\"}");
  CHECK(event.payload.empty());
  CHECK(!parser.next(event));  // Consumed.

  // The same event split at every byte boundary still parses.
  const std::string dataBlock = "{\"text\":\"split everywhere\"}";
  const std::string wire =
      "{\"type\":\"transcript-start\",\"data\":{\"foo\":1}}\n"
      "{\"type\":\"transcript\",\"data_length\":" +
      std::to_string(dataBlock.size()) + "}\n" + dataBlock +
      "{\"type\":\"audio-chunk\",\"payload_length\":3}\n\x01\x02\x03";
  for (std::size_t cut = 0; cut <= wire.size(); ++cut) {
    bloke::WyomingParser split;
    split.feed(wire.data(), cut);
    split.feed(wire.data() + cut, wire.size() - cut);
    bloke::WyomingEvent first;
    CHECK(split.next(first));
    CHECK(first.type == "transcript-start");
    bloke::WyomingEvent second;
    CHECK(split.next(second));
    CHECK(second.type == "transcript");
    CHECK(second.data == "{\"text\":\"split everywhere\"}");
    bloke::WyomingEvent third;
    CHECK(split.next(third));
    CHECK(third.type == "audio-chunk");
    CHECK(third.payload == std::string("\x01\x02\x03", 3));
    CHECK(!split.next(third));
    CHECK(!split.failed());
  }

  // A partial event waits for the rest instead of failing.
  const std::string dataPart = "{\"text\":\"ok\"}";
  const std::string whole =
      "{\"type\":\"transcript\",\"data_length\":" +
      std::to_string(dataPart.size()) + "}\n" + dataPart;
  const std::size_t cutAt = whole.find("{\"te") + 4;
  bloke::WyomingParser partial;
  partial.feed(whole.data(), cutAt);
  CHECK(!partial.next(event));
  CHECK(!partial.failed());
  partial.feed(whole.data() + cutAt, whole.size() - cutAt);
  CHECK(partial.next(event));
  CHECK(event.data == "{\"text\":\"ok\"}");

  std::cout << "PASS wyoming parse: inline data, data_length block, payload, byte-split feeds, partial waits\n";
}

void wyomingParsingRejects() {
  const char* bad[] = {
      "not json\n",                                        // Malformed header.
      "{\"data\":{}}\n",                                    // Missing type.
      "{\"type\":\"\"}\n",                                   // Empty type.
      "\n",                                                 // Empty header line.
      "{\"type\":\"x\",\"data_length\":99999999}\n",         // Oversize data block.
      "{\"type\":\"x\",\"payload_length\":99999999}\n",      // Oversize payload.
  };
  for (const char* wire : bad) {
    bloke::WyomingParser parser;
    parser.feed(wire, std::strlen(wire));
    bloke::WyomingEvent event;
    CHECK(!parser.next(event));
    CHECK(parser.failed());
  }
  // A header line that never terminates within the bound fails too.
  bloke::WyomingParser parser;
  const std::string endless(bloke::kWyomingMaxHeaderBytes + 1, 'x');
  parser.feed(endless.data(), endless.size());
  bloke::WyomingEvent event;
  CHECK(!parser.next(event));
  CHECK(parser.failed());
  // Failure latches: later valid bytes are not parsed.
  const std::string late = "{\"type\":\"transcript\"}\n";
  parser.feed(late.data(), late.size());
  CHECK(!parser.next(event));
  CHECK(parser.failed());
  std::cout << "PASS wyoming reject: malformed/missing type, oversize data/payload/header, failure latches\n";
}

void deliverySemantics() {
  // Before audio-stop leaves the device the server never saw a complete
  // stream: provably Not sent. After it, the outcome is unknowable.
  bloke::Transcription failed = bloke::failedTranscription(false);
  CHECK(!failed.ok && failed.message == "Not sent.\n");
  failed = bloke::failedTranscription(true);
  CHECK(!failed.ok &&
        failed.message == "Delivery unknown. Check agent before repeating.\n");
  std::cout << "PASS stt delivery: pre-audio-stop Not sent, post-audio-stop Delivery unknown\n";
}

void transcriptParsing() {
  bloke::Transcription parsed =
      bloke::transcriptFromData(R"({"text":"turn on the lights"})");
  CHECK(parsed.ok);
  CHECK(parsed.transcript == "turn on the lights");

  const char* bodies[] = {
      "not json", "{", "null", "[]", "{}", R"({"text":null})",
      R"({"text":42})", R"({"text":[]})", R"({"text":""})", ""};
  for (const char* body : bodies) {
    parsed = bloke::transcriptFromData(body);
    CHECK(!parsed.ok);
    CHECK(parsed.message == "Invalid reply. No automatic resend.\n");
  }
  parsed = bloke::transcriptFromData(R"({"text":"recovered"})");
  CHECK(parsed.ok && parsed.transcript == "recovered");
  std::cout << "PASS stt transcript: {\"text\"} parsed, malformed/missing/wrong/empty rejected, fresh reply recovers\n";
}

void wyomingSettings() {
  const bloke::Settings settings;
  CHECK(std::string(settings.wyomingHost).empty());  // Voice off by default.
  CHECK(settings.wyomingPort == 10300);
  CHECK(std::string(settings.wyomingModel).empty());
  CHECK(std::string(settings.wyomingLanguage).empty());

  // Wyoming fields never affect chat validation, in either direction.
  bloke::Settings chat = settings;
  CHECK(!bloke::validSettings(chat));  // Chat fields still empty.
  chat.ssid = "test-wifi";
  chat.host = "agent.example.com";
  chat.model = "test-model";
  chat.rootCa = "test-only";
  CHECK(bloke::validSettings(chat));  // Voice stays optional.
  chat.wyomingHost = "whisper.lan";
  CHECK(bloke::validSettings(chat));
  std::cout << "PASS stt settings: empty host disables voice, port 10300 default, chat validation unchanged\n";
}

void transcriptFeedsSession() {
  // A parsed transcript stages through the same Session path as a typed line
  // and sends once, with the transcript as the user's message.
  struct FakeTransport : bloke::Transport {
    bloke::HttpResult result{200,
                             R"({"choices":[{"message":{"content":"done"}}]})"};
    int calls = 0;
    std::string request;
    bool online() override { return true; }
    bloke::HttpResult post(const bloke::Settings&,
                           const std::string& body) override {
      ++calls;
      request = body;
      return result;
    }
  } transport;
  const bloke::Settings settings{"test-wifi", "", "agent.example.com", 443,
                                 "/v1/chat/completions", "test-model", "token",
                                 "-----BEGIN CERTIFICATE-----\ntest-only\n-----END CERTIFICATE-----"};
  bloke::Session session(settings, transport);
  bloke::WyomingParser parser;
  const std::string wire =
      "{\"type\":\"transcript\",\"data\":{\"text\":\"what time is it\"}}\n";
  parser.feed(wire.data(), wire.size());
  bloke::WyomingEvent event;
  CHECK(parser.next(event));
  CHECK(event.type == "transcript");
  const auto parsed = bloke::transcriptFromData(event.data);
  CHECK(parsed.ok);
  std::string output;
  for (char byte : parsed.transcript) output += session.receive(byte);
  output += session.receive('\n');
  CHECK(session.hasStaged());
  CHECK(session.staged() == "what time is it");
  CHECK(transport.calls == 0);  // Nothing leaves before the explicit send.
  CHECK(session.sendStaged() == "Reply:\ndone\n");
  CHECK(transport.calls == 1);
  CHECK(transport.request.find("what time is it") != std::string::npos);
  CHECK(session.sendStaged() == "");  // Sent once: no automatic resend.
  CHECK(transport.calls == 1);
  std::cout << "PASS pipeline: transcript stages through Session unchanged and sends once\n";
}

void pcmRingBuffer() {
  uint8_t storage[16];
  bloke::PcmRingBuffer ring(storage, sizeof(storage));
  uint8_t out[16];

  // Empty buffer reads nothing.
  CHECK(ring.available() == 0);
  CHECK(ring.read(out, sizeof(out)) == 0);

  // Basic write/read, byte-for-byte.
  const uint8_t pcm[8] = {0, 1, 2, 3, 4, 5, 6, 7};
  CHECK(ring.write(pcm, sizeof(pcm)) == sizeof(pcm));
  CHECK(ring.available() == 8);
  CHECK(ring.read(out, sizeof(out)) == 8);
  CHECK(std::memcmp(out, pcm, 8) == 0);
  CHECK(ring.available() == 0);

  // Partial reads consume in order.
  CHECK(ring.write(pcm, sizeof(pcm)) == 8);
  CHECK(ring.read(out, 4) == 4);
  CHECK(std::memcmp(out, pcm, 4) == 0);
  CHECK(ring.available() == 4);
  CHECK(ring.read(out, 4) == 4);
  CHECK(std::memcmp(out, pcm + 4, 4) == 0);
  CHECK(ring.available() == 0);

  // Wrap-around: drain partway, then write past the storage end.
  CHECK(ring.write(pcm, sizeof(pcm)) == 8);
  CHECK(ring.read(out, 4) == 4);  // Head now mid-buffer.
  const uint8_t more[10] = {10, 11, 12, 13, 14, 15, 16, 17, 18, 19};
  CHECK(ring.write(more, sizeof(more)) == 10);  // Wraps around.
  CHECK(ring.available() == 14);
  CHECK(ring.read(out, 14) == 14);
  CHECK(std::memcmp(out, pcm + 4, 4) == 0);
  CHECK(std::memcmp(out + 4, more, 10) == 0);
  CHECK(ring.available() == 0);

  // Overflow drops the oldest whole frames and keeps the newest.
  CHECK(ring.write(pcm, sizeof(pcm)) == 8);   // 0..7 stored.
  CHECK(ring.write(more, sizeof(more)) == 10);  // Needs 18 > 16: drops 0..1.
  CHECK(ring.available() == 16);
  CHECK(ring.read(out, 16) == 16);
  CHECK(std::memcmp(out, pcm + 2, 6) == 0);
  CHECK(std::memcmp(out + 6, more, 10) == 0);

  // A write larger than capacity keeps only the last capacity bytes.
  const uint8_t big[20] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  9,
                           10, 11, 12, 13, 14, 15, 16, 17, 18, 19};
  CHECK(ring.write(big, sizeof(big)) == 16);
  CHECK(ring.available() == 16);
  CHECK(ring.read(out, sizeof(out)) == 16);
  CHECK(std::memcmp(out, big + 4, 16) == 0);
  CHECK(ring.available() == 0);

  // Odd byte counts round down to whole 16-bit frames.
  CHECK(ring.write(big, 7) == 6);
  CHECK(ring.available() == 6);
  CHECK(ring.read(out, 5) == 4);  // Never an odd byte count.
  CHECK(std::memcmp(out, big, 4) == 0);
  CHECK(ring.available() == 2);

  // Clear resets to empty; the buffer stays usable.
  ring.clear();
  CHECK(ring.available() == 0);
  CHECK(ring.read(out, sizeof(out)) == 0);
  CHECK(ring.write(pcm, sizeof(pcm)) == 8);
  CHECK(ring.read(out, 8) == 8);
  CHECK(std::memcmp(out, pcm, 8) == 0);

  // An odd capacity rounds down to whole frames.
  uint8_t oddStorage[9];
  bloke::PcmRingBuffer odd(oddStorage, sizeof(oddStorage));  // Capacity 8.
  CHECK(odd.write(pcm, sizeof(pcm)) == 8);
  CHECK(odd.available() == 8);
  CHECK(odd.write(pcm, 2) == 2);  // Full: drops the two oldest bytes.
  CHECK(odd.available() == 8);
  CHECK(odd.read(out, 8) == 8);
  CHECK(std::memcmp(out, pcm + 2, 6) == 0);
  CHECK(out[6] == pcm[0] && out[7] == pcm[1]);

  // Capacity 0 is safe: writes and reads are no-ops.
  bloke::PcmRingBuffer empty(storage, 0);
  CHECK(empty.available() == 0);
  CHECK(empty.write(pcm, sizeof(pcm)) == 0);
  CHECK(empty.read(out, sizeof(out)) == 0);

  std::cout << "PASS pcm ring: empty reads 0, byte-for-byte, partial reads, wrap-around, overflow drops oldest, oversize write keeps last, odd counts round down, clear, available\n";
}

int main() {
  stubSource();
  recorder();
  recorderNoLengthCap();
  wyomingFrames();
  wyomingParsing();
  wyomingParsingRejects();
  deliverySemantics();
  transcriptParsing();
  wyomingSettings();
  transcriptFeedsSession();
  pcmRingBuffer();
}
