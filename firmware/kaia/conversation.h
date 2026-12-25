#pragma once

// Bounded conversation store: short derived names, recent-conversation list,
// follow-up history, Hermes session ids and the inactivity timeout. Pure C++
// so naming, timeout and history behavior are host-testable. The store lives
// in RAM: recent conversations survive until reboot; the volume setting is
// the only preference persisted to NVS.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "chat.h"

namespace kaia {

constexpr std::size_t kMaxConversations = 5;
constexpr std::size_t kMaxTurnsPerConversation = 6;
constexpr std::size_t kMaxTurnChars = 1024;      // Bound stored history.
constexpr std::size_t kMaxSessionIdChars = 256;  // Matches gateway header cap.
constexpr uint32_t kDefaultFollowupTimeoutMs = 15u * 60u * 1000u;
constexpr std::size_t kNoConversation = static_cast<std::size_t>(-1);

// Short display name derived from the first user text: up to three words,
// at most 16 printable ASCII characters (including "..." when cut), first
// letter capitalized. Empty/non-ASCII input becomes "New chat".
std::string deriveConversationName(const std::string& firstUserText);

struct ChatTurn {
  std::string user;
  std::string assistant;
};

class ConversationStore {
 public:
  explicit ConversationStore(uint32_t timeoutMs = kDefaultFollowupTimeoutMs);

  void setTimeoutMs(uint32_t timeoutMs) { timeoutMs_ = timeoutMs; }
  uint32_t timeoutMs() const { return timeoutMs_; }
  // True when no conversation is active or the active one has been idle for
  // at least the configured timeout (0 disables the timeout).
  bool timedOut(uint32_t nowMs) const;

  // Prepares the conversation for a new request at nowMs. Starts a new
  // conversation (name derived from userText) when none is active or the
  // active one timed out. Returns the active index.
  std::size_t prepareRequest(uint32_t nowMs, const std::string& userText);

  // Records a completed exchange, bounded in turns and characters. Stores a
  // non-empty Hermes session id and refreshes activity.
  bool recordReply(std::size_t index, const std::string& userText,
                   const std::string& reply, const std::string& sessionId,
                   uint32_t nowMs);

  // Starts fresh: clears the active pointer. An empty active placeholder is
  // removed so it does not clutter the recent list.
  void startNew();
  // Reopens a recent conversation and counts that as activity.
  bool setActive(std::size_t index, uint32_t nowMs);

  bool activeValid() const { return active_ < conversations_.size(); }
  std::size_t activeIndex() const;
  std::size_t size() const { return conversations_.size(); }

  std::string name(std::size_t index) const;
  std::string sessionId(std::size_t index) const;
  std::string lastReply(std::size_t index) const;
  std::size_t turnCount(std::size_t index) const;
  std::vector<std::string> names() const;
  std::string activeName() const;

  // Prior user/assistant turns for the local follow-up fallback (when the
  // Hermes session header is unavailable). Bounded by the store limits.
  std::vector<ChatMessage> followupHistory(std::size_t index) const;

 private:
  struct Conversation {
    std::string name;
    std::string sessionId;
    std::vector<ChatTurn> turns;
    uint32_t lastActivityMs = 0;
  };

  std::vector<Conversation> conversations_;
  std::size_t active_ = kNoConversation;
  uint32_t timeoutMs_ = kDefaultFollowupTimeoutMs;
};

}  // namespace kaia
