#include "stt.h"

#include <ArduinoJson.h>

#include <cstring>

namespace kaia {

namespace {

// The audio format block shared by audio-start and audio-chunk headers.
void addAudioFormat(JsonObject data) {
  data["rate"] = kAudioSampleRate;
  data["width"] = kAudioBitsPerSample / 8;
  data["channels"] = kAudioChannels;
}

std::string headerLine(JsonDocument& doc) {
  std::string line;
  serializeJson(doc, line);
  line += '\n';
  return line;
}

}  // namespace

std::string wyomingTranscribe(const char* model, const char* language) {
  JsonDocument doc;
  doc["type"] = "transcribe";
  const bool hasModel = model && *model;
  const bool hasLanguage = language && *language;
  if (hasModel || hasLanguage) {
    JsonObject data = doc["data"].to<JsonObject>();
    if (hasModel) data["name"] = model;
    if (hasLanguage) data["language"] = language;
  }
  return headerLine(doc);
}

std::string wyomingAudioStart() {
  JsonDocument doc;
  doc["type"] = "audio-start";
  addAudioFormat(doc["data"].to<JsonObject>());
  return headerLine(doc);
}

std::string wyomingAudioChunk(const uint8_t* pcm, std::size_t bytes) {
  if (!bytes) return "";
  JsonDocument doc;
  doc["type"] = "audio-chunk";
  addAudioFormat(doc["data"].to<JsonObject>());
  doc["payload_length"] = bytes;
  std::string frame = headerLine(doc);
  frame.append(reinterpret_cast<const char*>(pcm), bytes);
  return frame;
}

std::string wyomingAudioStop() { return "{\"type\":\"audio-stop\"}\n"; }

void WyomingParser::feed(const char* bytes, std::size_t size) {
  if (failed_ || !bytes || !size) return;
  buffer_.append(bytes, size);
  // A header line with no newline must not grow without bound. While an
  // audio-chunk payload is pending the buffer holds payload bytes, which are
  // drained by readPayload(); its length is bounded by the caller's feeds.
  if (payloadRemaining_ == 0 &&
      buffer_.find('\n') == std::string::npos &&
      buffer_.size() > kWyomingMaxHeaderBytes) {
    failed_ = true;
  }
}

std::size_t WyomingParser::readPayload(uint8_t* dst, std::size_t maxBytes) {
  if (failed_ || !dst || !maxBytes || payloadRemaining_ == 0) return 0;
  std::size_t n = maxBytes;
  if (n > payloadRemaining_) n = payloadRemaining_;
  if (n > buffer_.size()) n = buffer_.size();
  if (!n) return 0;
  std::memcpy(dst, buffer_.data(), n);
  buffer_.erase(0, n);
  payloadRemaining_ -= n;
  return n;
}

bool WyomingParser::next(WyomingEvent& event) {
  if (failed_) return false;
  // The pending audio-chunk payload must be fully consumed before the next
  // event can be parsed, so its bytes are never mistaken for a header.
  if (payloadRemaining_ > 0) return false;
  const std::size_t newline = buffer_.find('\n');
  if (newline == std::string::npos) {
    if (buffer_.size() > kWyomingMaxHeaderBytes) failed_ = true;
    return false;
  }
  if (newline == 0 || newline > kWyomingMaxHeaderBytes) {
    failed_ = true;
    return false;
  }
  const std::string header = buffer_.substr(0, newline);

  JsonDocument doc;
  if (deserializeJson(doc, header)) {
    failed_ = true;
    return false;
  }
  JsonVariantConst type = doc["type"];
  if (!type.is<const char*>() || !*type.as<const char*>()) {
    failed_ = true;
    return false;
  }
  const char* typeName = type.as<const char*>();
  const bool audioChunk = std::strcmp(typeName, "audio-chunk") == 0;
  // Absent or non-numeric lengths read as zero. The data block is always
  // capped; whole-event payloads are capped too, but audio-chunk payloads
  // stream in slices and may be any length.
  const std::size_t dataLength = doc["data_length"].as<uint32_t>();
  const std::size_t payloadLength = doc["payload_length"].as<uint32_t>();
  if (dataLength > kWyomingMaxDataBytes ||
      (!audioChunk && payloadLength > kWyomingMaxPayloadBytes)) {
    failed_ = true;
    return false;
  }
  const std::size_t dataOffset = newline + 1;
  if (audioChunk) {
    // Wait for the header's data block, then hand the payload to readPayload().
    if (buffer_.size() < dataOffset + dataLength) return false;
    event.type = typeName;
    event.data.clear();
    event.payload.clear();
    if (dataLength) {
      event.data = buffer_.substr(dataOffset, dataLength);
    } else if (doc["data"].is<JsonObjectConst>() ||
               doc["data"].is<JsonArrayConst>()) {
      serializeJson(doc["data"], event.data);  // Inline data block.
    }
    buffer_.erase(0, dataOffset + dataLength);
    payloadRemaining_ = payloadLength;
    return true;
  }
  const std::size_t total = dataOffset + dataLength + payloadLength;
  if (buffer_.size() < total) return false;  // Wait for the rest of the event.

  event.type = typeName;
  event.data.clear();
  event.payload.clear();
  std::size_t offset = dataOffset;
  if (dataLength) {
    event.data = buffer_.substr(offset, dataLength);
    offset += dataLength;
  } else if (doc["data"].is<JsonObjectConst>() ||
             doc["data"].is<JsonArrayConst>()) {
    serializeJson(doc["data"], event.data);  // Inline data block.
  }
  if (payloadLength) {
    event.payload = buffer_.substr(offset, payloadLength);
  }
  buffer_.erase(0, total);
  return true;
}

Transcription failedTranscription(bool audioStopSent) {
  Transcription result;
  result.message = audioStopSent
                       ? "Delivery unknown. Check agent before repeating.\n"
                       : "Not sent.\n";
  return result;
}

Transcription transcriptFromData(const std::string& dataJson) {
  Transcription result;
  JsonDocument data;
  if (deserializeJson(data, dataJson)) {
    result.message = "Invalid reply. No automatic resend.\n";
    return result;
  }
  JsonVariantConst text = data["text"];
  if (!text.is<const char*>() || !*text.as<const char*>()) {
    result.message = "Invalid reply. No automatic resend.\n";
    return result;
  }
  result.ok = true;
  result.transcript = text.as<const char*>();
  return result;
}

}  // namespace kaia
