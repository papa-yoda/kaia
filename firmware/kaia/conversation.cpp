#include "conversation.h"

#include <cctype>

namespace kaia {
namespace {

constexpr std::size_t kMaxNameChars = 16;
constexpr std::size_t kMaxNameWords = 3;

std::string truncateChars(const std::string& text, std::size_t limit) {
  if (text.size() <= limit) return text;
  return text.substr(0, limit);
}

std::string trimPunctuation(const std::string& word) {
  std::size_t begin = 0;
  std::size_t end = word.size();
  auto punct = [](char c) {
    return c == '.' || c == ',' || c == '!' || c == '?' || c == ';' ||
           c == ':' || c == '"' || c == '(' || c == ')';
  };
  while (begin < end && punct(word[begin])) ++begin;
  while (end > begin && punct(word[end - 1])) --end;
  return word.substr(begin, end - begin);
}

}  // namespace

std::string deriveConversationName(const std::string& firstUserText) {
  std::vector<std::string> words;
  std::string current;
  for (const char raw : firstUserText) {
    const unsigned char c = static_cast<unsigned char>(raw);
    if (c >= 0x21 && c <= 0x7e) {
      current += raw;
    } else if (!current.empty()) {
      std::string word = trimPunctuation(current);
      if (!word.empty()) words.push_back(word);
      current.clear();
    }
  }
  if (!current.empty()) {
    std::string word = trimPunctuation(current);
    if (!word.empty()) words.push_back(word);
  }
  if (words.empty()) return "New chat";

  std::string name;
  for (std::size_t i = 0; i < words.size() && i < kMaxNameWords; ++i) {
    const std::string& word = words[i];
    if (name.empty()) {
      if (word.size() <= kMaxNameChars) {
        name = word;
        continue;
      }
      // Single long word: keep 13 characters plus "...".
      name = word.substr(0, kMaxNameChars - 3);
      name += "...";
      break;
    }
    if (name.size() + 1 + word.size() <= kMaxNameChars) {
      name += ' ';
      name += word;
    } else {
      break;
    }
  }
  if (name.empty()) return "New chat";
  if (name[0] >= 'a' && name[0] <= 'z') {
    name[0] = static_cast<char>(name[0] - ('a' - 'A'));
  }
  return name;
}

ConversationStore::ConversationStore(uint32_t timeoutMs)
    : timeoutMs_(timeoutMs) {}

bool ConversationStore::timedOut(uint32_t nowMs) const {
  if (!activeValid()) return true;
  if (timeoutMs_ == 0) return false;
  return static_cast<uint32_t>(nowMs - conversations_[active_].lastActivityMs) >=
         timeoutMs_;
}

std::size_t ConversationStore::prepareRequest(uint32_t nowMs,
                                              const std::string& userText) {
  if (active_ < conversations_.size() && !timedOut(nowMs)) {
    if (conversations_[active_].turns.empty()) {
      // The first send attempt names the conversation; a later retry can
      // rename it while it still has no turns.
      conversations_[active_].name = deriveConversationName(userText);
    }
    conversations_[active_].lastActivityMs = nowMs;
    return active_;
  }
  Conversation created;
  created.name = deriveConversationName(userText);
  created.lastActivityMs = nowMs;
  conversations_.insert(conversations_.begin(), std::move(created));
  active_ = 0;
  if (conversations_.size() > kMaxConversations) {
    conversations_.pop_back();
  }
  return active_;
}

bool ConversationStore::recordReply(std::size_t index,
                                    const std::string& userText,
                                    const std::string& reply,
                                    const std::string& sessionId,
                                    uint32_t nowMs) {
  if (index >= conversations_.size()) return false;
  Conversation& conversation = conversations_[index];
  if (conversation.turns.empty()) {
    conversation.name = deriveConversationName(userText);
  }
  ChatTurn turn;
  turn.user = truncateChars(userText, kMaxTurnChars);
  turn.assistant = truncateChars(reply, kMaxTurnChars);
  conversation.turns.push_back(std::move(turn));
  if (conversation.turns.size() > kMaxTurnsPerConversation) {
    conversation.turns.erase(conversation.turns.begin());
  }
  if (!sessionId.empty()) {
    conversation.sessionId = truncateChars(sessionId, kMaxSessionIdChars);
  }
  conversation.lastActivityMs = nowMs;
  if (active_ >= conversations_.size()) active_ = index;
  return true;
}

void ConversationStore::startNew() {
  if (active_ < conversations_.size() &&
      conversations_[active_].turns.empty()) {
    conversations_.erase(conversations_.begin() +
                         static_cast<std::ptrdiff_t>(active_));
  }
  active_ = kNoConversation;
}

bool ConversationStore::setActive(std::size_t index, uint32_t nowMs) {
  if (index >= conversations_.size()) return false;
  active_ = index;
  conversations_[index].lastActivityMs = nowMs;
  return true;
}

std::size_t ConversationStore::activeIndex() const {
  return activeValid() ? active_ : kNoConversation;
}

std::string ConversationStore::name(std::size_t index) const {
  if (index >= conversations_.size()) return "";
  return conversations_[index].name;
}

std::string ConversationStore::sessionId(std::size_t index) const {
  if (index >= conversations_.size()) return "";
  return conversations_[index].sessionId;
}

std::string ConversationStore::lastReply(std::size_t index) const {
  if (index >= conversations_.size()) return "";
  const auto& turns = conversations_[index].turns;
  if (turns.empty()) return "";
  return turns.back().assistant;
}

std::size_t ConversationStore::turnCount(std::size_t index) const {
  if (index >= conversations_.size()) return 0;
  return conversations_[index].turns.size();
}

std::vector<std::string> ConversationStore::names() const {
  std::vector<std::string> result;
  result.reserve(conversations_.size());
  for (const auto& conversation : conversations_) {
    result.push_back(conversation.name);
  }
  return result;
}

std::string ConversationStore::activeName() const {
  if (!activeValid() || conversations_[active_].name.empty()) {
    return "New chat";
  }
  return conversations_[active_].name;
}

std::vector<ChatMessage> ConversationStore::followupHistory(
    std::size_t index) const {
  std::vector<ChatMessage> history;
  if (index >= conversations_.size()) return history;
  const auto& turns = conversations_[index].turns;
  history.reserve(turns.size() * 2);
  for (const auto& turn : turns) {
    if (!turn.user.empty()) history.push_back({"user", turn.user});
    if (!turn.assistant.empty()) history.push_back({"assistant", turn.assistant});
  }
  return history;
}

}  // namespace kaia
