#include "stt.h"

#include <ArduinoJson.h>

namespace bloke {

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
  if (failed_) return;
  buffer_.append(bytes, size);
  // A flooded buffer with no complete event must not grow without bound.
  if (buffer_.size() > kWyomingMaxHeaderBytes + kWyomingMaxDataBytes +
                            kWyomingMaxPayloadBytes) {
    failed_ = true;
  }
}

bool WyomingParser::next(WyomingEvent& event) {
  if (failed_) return false;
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
  // Absent or non-numeric lengths read as zero; oversize lengths fail.
  const std::size_t dataLength = doc["data_length"].as<uint32_t>();
  const std::size_t payloadLength = doc["payload_length"].as<uint32_t>();
  if (dataLength > kWyomingMaxDataBytes ||
      payloadLength > kWyomingMaxPayloadBytes) {
    failed_ = true;
    return false;
  }
  const std::size_t total = newline + 1 + dataLength + payloadLength;
  if (buffer_.size() < total) return false;  // Wait for the rest of the event.

  event.type = type.as<const char*>();
  event.data.clear();
  event.payload.clear();
  std::size_t offset = newline + 1;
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

}  // namespace bloke
