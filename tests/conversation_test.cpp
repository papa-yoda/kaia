#include "chat.h"
#include "conversation.h"

#include <ArduinoJson.h>

#include <cstdlib>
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

void naming() {
  CHECK(kaia::deriveConversationName("turn off lights") == "Turn off lights");
  CHECK(kaia::deriveConversationName("  turn off the kitchen lights! ") ==
        "Turn off the");
  CHECK(kaia::deriveConversationName("hello\nworld") == "Hello world");
  CHECK(kaia::deriveConversationName("") == "New chat");
  CHECK(kaia::deriveConversationName("   ...") == "New chat");
  CHECK(kaia::deriveConversationName("led \xE2\x80\x94 lights") ==
        "Led lights");
  CHECK(kaia::deriveConversationName("supercalifragilistic") ==
        "Supercalifrag...");
  CHECK(kaia::deriveConversationName("supercalifragilistic").size() == 16);
  std::cout << "PASS conversation naming: words, punctuation, ASCII limit, fallback\n";
}

void storeLifecycle() {
  kaia::ConversationStore store(1000);
  CHECK(!store.activeValid());
  CHECK(store.timedOut(500));
  CHECK(store.activeName() == "New chat");
  CHECK(store.names().empty());

  const std::size_t first = store.prepareRequest(1000, "turn off lights");
  CHECK(first == 0 && store.activeValid());
  CHECK(store.size() == 1);
  CHECK(store.name(0) == "Turn off lights");
  CHECK(store.followupHistory(0).empty());
  CHECK(!store.timedOut(1999));
  CHECK(store.timedOut(2000));  // Exactly one timeout after last activity.

  CHECK(store.recordReply(0, "turn off lights", "Lights off", "sess-1", 2000));
  CHECK(store.turnCount(0) == 1);
  CHECK(store.sessionId(0) == "sess-1");
  CHECK(store.lastReply(0) == "Lights off");
  auto history = store.followupHistory(0);
  CHECK(history.size() == 2);
  CHECK(history[0].role == "user" && history[0].content == "turn off lights");
  CHECK(history[1].role == "assistant" && history[1].content == "Lights off");

  // Follow-up within timeout keeps the same conversation.
  CHECK(store.prepareRequest(2500, "and the hall?") == 0);
  CHECK(store.size() == 1);
  CHECK(store.recordReply(0, "and the hall?", "Hall stays on", "", 3000));
  CHECK(store.turnCount(0) == 2);
  CHECK(store.sessionId(0) == "sess-1");  // Empty new id preserves stored one.
  CHECK(store.followupHistory(0).size() == 4);

  // After inactivity, the next request starts a new conversation; old stays
  // in the recent list.
  CHECK(store.timedOut(4000));
  const std::size_t next = store.prepareRequest(4000, "weather tomorrow");
  CHECK(next == 0);
  CHECK(store.size() == 2);
  CHECK(store.name(0) == "Weather tomorrow");
  CHECK(store.name(1) == "Turn off lights");
  CHECK(store.activeName() == "Weather tomorrow");
  CHECK(store.turnCount(0) == 0);

  // Reopening old conversation counts as activity and avoids immediate timeout.
  CHECK(store.setActive(1, 9000));
  CHECK(store.activeIndex() == 1);
  CHECK(!store.timedOut(9500));
  CHECK(store.prepareRequest(9500, "again") == 1);
  CHECK(store.activeName() == "Turn off lights");

  // startNew removes an empty active placeholder and clears active.
  kaia::ConversationStore fresh(1000);
  CHECK(fresh.prepareRequest(10, "hello") == 0);
  fresh.startNew();
  CHECK(!fresh.activeValid());
  CHECK(fresh.size() == 0);
  CHECK(fresh.activeName() == "New chat");
  std::cout << "PASS conversation store: prepare, reply, follow-up history, timeout, reopen, new chat\n";
}

void boundsAndSession() {
  kaia::ConversationStore store(100);
  const std::string longText(2000, 'x');
  const std::string longReply(2000, 'y');
  for (int i = 0; i < 10; ++i) {
    const std::size_t idx = store.prepareRequest(
        static_cast<uint32_t>(i * 10), "question " + std::to_string(i));
    store.recordReply(idx, longText, longReply, "session-" + std::to_string(i),
                      static_cast<uint32_t>(i * 10));
  }
  CHECK(store.turnCount(store.activeIndex()) <= kaia::kMaxTurnsPerConversation);
  for (const auto& message : store.followupHistory(store.activeIndex())) {
    CHECK(message.content.size() <= kaia::kMaxTurnChars);
  }

  // Bound recent conversations by expiring between each new request.
  for (int i = 0; i < 12; ++i) {
    store.prepareRequest(static_cast<uint32_t>(1000 + i * 1000),
                         "conversation " + std::to_string(i));
  }
  CHECK(store.size() <= kaia::kMaxConversations);

  // Session id bounded to the gateway header limit.
  kaia::ConversationStore sessionStore(1000);
  const std::size_t idx = sessionStore.prepareRequest(10, "hi");
  sessionStore.recordReply(idx, "hi", "ok", std::string(400, 's'), 20);
  CHECK(sessionStore.sessionId(0).size() == kaia::kMaxSessionIdChars);

  // Invalid indexes are safe.
  CHECK(store.name(999).empty());
  CHECK(store.sessionId(999).empty());
  CHECK(store.lastReply(999).empty());
  CHECK(store.turnCount(999) == 0);
  CHECK(!store.recordReply(999, "u", "a", "s", 1));
  CHECK(!store.setActive(999, 1));
  std::cout << "PASS conversation bounds: turns/chars/conversations/session capped, invalid indexes safe\n";
}

struct FakeTransport : kaia::Transport {
  bool connected = true;
  int calls = 0;
  std::string request;
  std::string sessionHeader;
  kaia::HttpResult result{200, R"({"choices":[{"message":{"content":"done"}}]})"};
  bool online() override { return connected; }
  kaia::HttpResult post(const kaia::Settings&, const std::string& body) override {
    ++calls;
    request = body;
    return result;
  }
  kaia::HttpResult post(const kaia::Settings&, const std::string& body,
                        const std::string& sessionId) override {
    ++calls;
    request = body;
    sessionHeader = sessionId;
    return result;
  }
};

std::string stage(kaia::Session& session, const std::string& text) {
  std::string out;
  for (char byte : text) out += session.receive(byte);
  out += session.receive('\n');
  return out;
}

void followupSessionRequests() {
  const kaia::Settings configured{
      "test-wifi", "", "agent.example.com", 443, "/v1/chat/completions",
      "test-model", "test-token",
      "-----BEGIN CERTIFICATE-----\ntest-only\n-----END CERTIFICATE-----"};
  const std::vector<kaia::ChatMessage> history = {{"user", "first"},
                                                  {"assistant", "answer"}};

  // Authenticated + session id: header carries continuity; body has only the
  // new user message because the server ignores earlier body messages.
  FakeTransport transport;
  transport.result.sessionId = "sess-2";
  kaia::Session session(configured, transport);
  CHECK(stage(session, "follow up") ==
        "Staged. Hold Talk and release to send.\n");
  const std::string output = session.sendStaged(history, "sess-1");
  CHECK(output == "Reply:\ndone\n");
  CHECK(session.lastReply() == "done");
  CHECK(session.responseSessionId() == "sess-2");
  CHECK(transport.sessionHeader == "sess-1");
  JsonDocument req;
  CHECK(!deserializeJson(req, transport.request));
  CHECK(req["messages"].size() == 1);
  CHECK(req["messages"][0]["content"] == "follow up");

  // No API key: the gateway refuses session continuation, so fall back to
  // sending bounded prior turns in the body and never send the header.
  kaia::Settings noKey = configured;
  noKey.apiKey = "";
  FakeTransport fallback;
  fallback.result.sessionId = "sess-ignored";
  kaia::Session fallbackSession(noKey, fallback);
  CHECK(stage(fallbackSession, "follow up") ==
        "Staged. Hold Talk and release to send.\n");
  CHECK(fallbackSession.sendStaged(history, "sess-1") == "Reply:\ndone\n");
  CHECK(fallback.sessionHeader.empty());
  CHECK(!deserializeJson(req, fallback.request));
  CHECK(req["messages"].size() == 3);
  CHECK(req["messages"][0]["role"] == "user");
  CHECK(req["messages"][0]["content"] == "first");
  CHECK(req["messages"][1]["role"] == "assistant");
  CHECK(req["messages"][1]["content"] == "answer");
  CHECK(req["messages"][2]["role"] == "user");
  CHECK(req["messages"][2]["content"] == "follow up");
  CHECK(fallbackSession.responseSessionId() == "sess-ignored");

  // Newline in a response header is rejected rather than stored.
  FakeTransport dirty;
  dirty.result = {200, R"({"choices":[{"message":{"content":"ok"}}]})",
                  "bad\r\nheader"};
  kaia::Session dirtySession(configured, dirty);
  CHECK(stage(dirtySession, "x") == "Staged. Hold Talk and release to send.\n");
  CHECK(dirtySession.sendStaged() == "Reply:\nok\n");
  CHECK(dirtySession.responseSessionId().empty());

  // Timed-out POST after send is Delivery unknown; never resend.
  FakeTransport timeout;
  timeout.result = {200, R"({"choices":[{"message":{"content":"ok"}}]})"};
  timeout.result.timedOut = true;
  kaia::Session timeoutSession(configured, timeout);
  CHECK(stage(timeoutSession, "slow") ==
        "Staged. Hold Talk and release to send.\n");
  CHECK(timeoutSession.sendStaged() ==
        "Request timed out. Delivery unknown. Check agent before repeating.\n");
  CHECK(timeout.calls == 1);
  CHECK(timeoutSession.sendStaged() == "");
  CHECK(timeout.calls == 1);

  // Unusable Hermes failure flags map to a failure; partial keeps content.
  FakeTransport incomplete;
  incomplete.result = {200, R"({"choices":[{"message":{"content":"x"}}]})"};
  incomplete.result.hermesCompleted = false;
  kaia::Session incompleteSession(configured, incomplete);
  CHECK(stage(incompleteSession, "x") ==
        "Staged. Hold Talk and release to send.\n");
  CHECK(incompleteSession.sendStaged() ==
        "Request failed. No automatic resend.\n");
  FakeTransport partial;
  partial.result = {200, R"({"choices":[{"message":{"content":"x"}}]})"};
  partial.result.hermesCompleted = false;
  partial.result.hermesPartial = true;
  kaia::Session partialSession(configured, partial);
  CHECK(stage(partialSession, "x") ==
        "Staged. Hold Talk and release to send.\n");
  CHECK(partialSession.sendStaged() == "Reply:\nx\n");
  std::cout << "PASS session follow-ups: session header path, body-history fallback, response id capture, timeout/incomplete safety\n";
}

int main() {
  naming();
  storeLifecycle();
  boundsAndSession();
  followupSessionRequests();
}
