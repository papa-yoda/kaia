#include "chat.h"

#include <ArduinoJson.h>

namespace kaia {
namespace {

std::string boundedHeader(const std::string& value, std::size_t limit) {
  if (value.empty()) return "";
  std::string out;
  for (const char c : value) {
    if (c == '\r' || c == '\n' || c == '\0') return "";
    if (out.size() < limit) out += c;
  }
  return out;
}

}  // namespace

bool validSettings(const Settings& settings) {
  return settings.ssid && *settings.ssid && settings.host && *settings.host &&
         settings.model && *settings.model && settings.rootCa && *settings.rootCa;
}

bool wyomingEnabled(const Settings& settings) {
  return validSettings(settings) && settings.wyomingHost &&
         *settings.wyomingHost;
}

bool ttsEnabled(const Settings& settings) {
  return validSettings(settings) && settings.ttsHost && *settings.ttsHost;
}

std::string Session::receive(char byte) {
  const auto event = input_.push(byte);
  if (event == LineEvent::None) return "";
  if (event == LineEvent::Rejected) return "Not sent. Invalid input (max 512 bytes).\n";
  if (!validSettings(settings_)) return "Not sent. Configure secrets.h.\n";
  // Stage only; sending is an explicit Talk release. Works offline.
  staged_ = input_.text();
  return "Staged. Hold Talk and release to send.\n";
}

std::string Session::sendStaged() { return sendStaged({}, ""); }

std::string Session::sendStaged(const std::vector<ChatMessage>& history,
                                const std::string& sessionId) {
  if (staged_.empty()) return "";
  std::string text;
  text.swap(staged_);  // Send once: clear before any outcome, never replay.
  lastReply_.clear();
  responseSessionId_.clear();
  if (!validSettings(settings_)) return "Not sent. Configure secrets.h.\n";
  if (!transport_.online()) return "Not sent.\n";
  return post(text, history, sessionId);
}

std::string Session::cancelStaged() {
  if (staged_.empty()) return "Nothing to cancel.\n";
  staged_.clear();
  return "Cancelled.\n";
}

std::string Session::post(const std::string& text,
                          const std::vector<ChatMessage>& history,
                          const std::string& sessionId) {
  // Each send owns a fresh document: no queue or automatic retry.
  JsonDocument request;
  request["model"] = settings_.model;
  request["stream"] = false;
  JsonArray messages = request["messages"].to<JsonArray>();
  // Session continuation requires an authenticated API key on the gateway;
  // otherwise fall back to sending bounded prior turns in the body.
  const bool useSession =
      !sessionId.empty() && settings_.apiKey && *settings_.apiKey;
  if (!useSession) {
    for (const auto& message : history) {
      if (message.content.empty()) continue;
      if (message.role != "user" && message.role != "assistant") continue;
      JsonObject entry = messages.add<JsonObject>();
      entry["role"] = message.role;
      entry["content"] = message.content;
    }
  }
  JsonObject message = messages.add<JsonObject>();
  message["role"] = "user";
  message["content"] = text;
  if (request.overflowed()) return "Not sent.\n";
  std::string body;
  serializeJson(request, body);
  const HttpResult result =
      transport_.post(settings_, body, useSession ? sessionId : "");
  responseSessionId_ = boundedHeader(result.sessionId, 256);
  if (result.timedOut) {
    return "Request timed out. Delivery unknown. Check agent before repeating.\n";
  }
  if (result.status == 0) return "Not sent.\n";
  if (result.status < 0) {
    return "Delivery unknown. Check agent before repeating.\n";
  }
  if (result.status < 200 || result.status >= 300) {
    return "Request failed (HTTP " + std::to_string(result.status) +
           "). No automatic resend.\n";
  }

  JsonDocument reply;
  if (deserializeJson(reply, result.body)) {
    return "Invalid reply. No automatic resend.\n";
  }
  JsonVariantConst content = reply["choices"][0]["message"]["content"];
  if (!content.is<const char*>()) {
    return "Invalid reply. No automatic resend.\n";
  }
  const std::string replyText = content.as<std::string>();
  if (replyText.empty()) return "Invalid reply. No automatic resend.\n";
  if (!result.hermesCompleted && !result.hermesPartial) {
    return "Request failed. No automatic resend.\n";
  }
  lastReply_ = replyText;
  return "Reply:\n" + replyText + "\n";
}

LineEvent LineInput::push(char byte) {
  if (byte != '\n') {
    // One extra byte permits CRLF even at the input limit.
    if (pending_.size() < kMaxInputBytes + 1) {
      pending_ += byte;
    } else {
      overflow_ = true;
    }
    return LineEvent::None;
  }
  text_.swap(pending_);
  pending_.clear();
  if (!text_.empty() && text_.back() == '\r') {
    text_.pop_back();
  }
  bool rejected = overflow_ || text_.size() > kMaxInputBytes;
  overflow_ = false;
  bool nonblank = false;
  for (unsigned char byte : text_) {
    rejected |= (byte < 32 && byte != '\t') || byte == 127;
    nonblank |= byte != ' ' && byte != '\t';
  }
  if (rejected) {
    text_.clear();
    return LineEvent::Rejected;
  }
  return nonblank ? LineEvent::Ready : LineEvent::None;
}

TalkAction TalkController::talkChanged(bool pressed, bool hasStaged) {
  if (pressed) {
    holding_ = hasStaged;  // A press without a staged line never holds.
    return TalkAction::None;
  }
  if (!holding_) return TalkAction::None;
  holding_ = false;
  return TalkAction::Send;
}

TalkAction TalkController::previousPressed(bool hasStaged) {
  if (!holding_) return TalkAction::None;  // Not holding: staged stays put.
  holding_ = false;  // Any release after this is inert.
  return hasStaged ? TalkAction::Cancel : TalkAction::None;
}

}  // namespace kaia
