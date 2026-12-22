#include "chat.h"
#include <ArduinoJson.h>

#include <cstdlib>
#include <iostream>
#include <string>

#define CHECK(expression)                                                     \
  do {                                                                        \
    if (!(expression)) {                                                      \
      std::cerr << __LINE__ << ": CHECK failed: " #expression << '\n';         \
      std::exit(1);                                                           \
    }                                                                         \
  } while (false)

struct FakeTransport : bloke::Transport {
  bool connected = false;
  int calls = 0;
  std::string request;
  bloke::HttpResult result;
  bool online() override { return connected; }
  bloke::HttpResult post(const bloke::Settings&, const std::string& body) override {
    ++calls;
    request = body;
    return result;
  }
};

std::string type(bloke::Session& session, const std::string& bytes) {
  std::string output;
  for (char byte : bytes) output += session.receive(byte);
  return output;
}

const bloke::Settings configured{"test-wifi", "", "agent.example.com", 443,
                                 "/v1/chat/completions", "test-model", "test-token",
                                 "-----BEGIN CERTIFICATE-----\ntest-only\n-----END CERTIFICATE-----"};

void staging() {
  FakeTransport transport;
  transport.connected = true;
  transport.result = {200, R"({"choices":[{"message":{"content":"ok"}}]})"};
  bloke::Session session(configured, transport);
  CHECK(session.sendStaged() == "");
  CHECK(session.cancelStaged() == "Nothing to cancel.\n");
  CHECK(type(session, "first\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.hasStaged());
  CHECK(session.staged() == "first");
  CHECK(type(session, "second\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.staged() == "second");  // Newest completed line replaces the staged one.
  CHECK(transport.calls == 0);          // Staging never posts.
  CHECK(session.cancelStaged() == "Cancelled.\n");
  CHECK(!session.hasStaged());
  CHECK(session.staged().empty());
  CHECK(session.cancelStaged() == "Nothing to cancel.\n");
  CHECK(session.sendStaged() == "");
  CHECK(transport.calls == 0);
  std::cout << "PASS staging: stage/replace/cancel, no post until send, empty send is inert\n";
}

void offline() {
  FakeTransport transport;
  bloke::Session session(configured, transport);
  CHECK(type(session, "hello") == "");
  CHECK(type(session, "\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.hasStaged());
  CHECK(transport.calls == 0);
  // Offline send fails once: staged line cleared, nothing left to replay.
  CHECK(session.sendStaged() == "Not sent.\n");
  CHECK(!session.hasStaged());
  CHECK(transport.calls == 0);
  transport.connected = true;
  CHECK(session.sendStaged() == "");
  CHECK(transport.calls == 0);  // Reconnecting cannot replay the discarded line.
  bloke::Settings empty;
  bloke::Session unconfigured(empty, transport);
  CHECK(type(unconfigured, "hello\n") == "Not sent. Configure secrets.h.\n");
  CHECK(!unconfigured.hasStaged());
  CHECK(unconfigured.sendStaged() == "");
  CHECK(unconfigured.cancelStaged() == "Nothing to cancel.\n");
  CHECK(transport.calls == 0);
  std::cout << "PASS offline/unconfigured: Not sent clears staged, no queue or replay\n";
}

void success() {
  FakeTransport transport;
  transport.connected = true;
  transport.result = {200, R"({"choices":[{"message":{"content":"hello\nworld ☀"}}]})"};
  bloke::Session session(configured, transport);
  CHECK(type(session, "say \"hi\" \\ ☀\r\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.staged() == "say \"hi\" \\ ☀");
  CHECK(transport.calls == 0);  // Nothing leaves before Talk releases.
  CHECK(session.sendStaged() == "Reply:\nhello\nworld ☀\n");
  CHECK(transport.calls == 1);
  CHECK(!session.hasStaged());
  JsonDocument request;
  CHECK(!deserializeJson(request, transport.request));
  CHECK(request["model"] == "test-model");
  CHECK(request["stream"].is<bool>() && request["stream"] == false);
  CHECK(request["messages"].size() == 1);
  CHECK(request["messages"][0]["role"] == "user");
  CHECK(request["messages"][0]["content"] == "say \"hi\" \\ ☀");
  CHECK(session.sendStaged() == "");  // Sent once: no automatic resend.
  CHECK(transport.calls == 1);
  CHECK(type(session, "second\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.sendStaged() == "Reply:\nhello\nworld ☀\n");
  CHECK(transport.calls == 2);
  CHECK(!deserializeJson(request, transport.request));
  CHECK(request["messages"].size() == 1);
  CHECK(request["messages"][0]["content"] == "second");
  std::cout << "PASS chat: staged single-turn request, real JSON reply, one POST per send\n";
}

void failures() {
  FakeTransport transport;
  transport.connected = true;
  bloke::Session session(configured, transport);
  transport.result = {-1, "private transport detail"};
  CHECK(type(session, "uncertain\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.sendStaged() == "Delivery unknown. Check agent before repeating.\n");
  CHECK(transport.calls == 1);
  CHECK(!session.hasStaged());
  transport.connected = false;
  CHECK(type(session, "\r\n") == "");
  CHECK(!session.hasStaged());
  transport.connected = true;
  CHECK(type(session, "\n") == "");
  CHECK(transport.calls == 1);

  transport.result = {0, "private transport detail"};
  CHECK(type(session, "not sent\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.sendStaged() == "Not sent.\n");
  CHECK(transport.calls == 2);
  CHECK(!session.hasStaged());
  for (int status : {301, 400, 401, 429, 500}) {
    transport.result = {status, "private server detail"};
    CHECK(type(session, "http error\n") == "Staged. Hold Talk and release to send.\n");
    CHECK(session.sendStaged() ==
          "Request failed (HTTP " + std::to_string(status) + "). No automatic resend.\n");
    CHECK(!session.hasStaged());
  }
  CHECK(transport.calls == 7);
  CHECK(session.sendStaged() == "");
  CHECK(transport.calls == 7);
  std::cout << "PASS delivery: not sent, uncertain and HTTP failures clear staged, never resend or leak bodies\n";
}

void malformed() {
  FakeTransport transport;
  transport.connected = true;
  bloke::Session session(configured, transport);
  const char* bodies[] = {
      "not json", "{", "null", "[]", "{}", R"({"choices":[]})",
      R"({"choices":[{}]})", R"({"choices":[{"message":{}}]})",
      R"({"choices":[{"message":{"content":null}}]})",
      R"({"choices":[{"message":{"content":42}}]})",
      R"({"choices":[{"message":{"content":[]}}]})",
      R"({"choices":[{"message":{"content":""}}]})"};
  int expectedCalls = 0;
  for (const char* body : bodies) {
    transport.result = {200, body};
    CHECK(type(session, "question\n") == "Staged. Hold Talk and release to send.\n");
    CHECK(session.sendStaged() == "Invalid reply. No automatic resend.\n");
    CHECK(transport.calls == ++expectedCalls);
    CHECK(!session.hasStaged());
    CHECK(session.sendStaged() == "");
    CHECK(transport.calls == expectedCalls);
  }
  transport.result = {200, R"({"choices":[{"message":{"content":"recovered"}}]})"};
  CHECK(type(session, "fresh\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.sendStaged() == "Reply:\nrecovered\n");
  CHECK(transport.calls == ++expectedCalls);
  std::cout << "PASS reply: malformed and missing/wrong/empty content rejected, fresh request recovers\n";
}

void overflow() {
  FakeTransport transport;
  transport.connected = true;
  transport.result = {200, R"({"choices":[{"message":{"content":"ok"}}]})"};
  bloke::Session session(configured, transport);
  const std::string limit(bloke::kMaxInputBytes, 'x');
  CHECK(type(session, limit + "\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.sendStaged() == "Reply:\nok\n");
  CHECK(type(session, limit + "\r\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.sendStaged() == "Reply:\nok\n");
  CHECK(transport.calls == 2);
  // A rejected line never stages and never clobbers an already staged line.
  CHECK(type(session, "keep\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(type(session, limit + "x\n") == "Not sent. Invalid input (max 512 bytes).\n");
  CHECK(session.hasStaged());
  CHECK(session.staged() == "keep");
  CHECK(session.cancelStaged() == "Cancelled.\n");
  CHECK(type(session, limit + "x\r\n") == "Not sent. Invalid input (max 512 bytes).\n");
  CHECK(type(session, std::string(4096, 'x') + "\n") ==
        "Not sent. Invalid input (max 512 bytes).\n");
  CHECK(type(session, std::string("bad\0line\n", 9)) ==
        "Not sent. Invalid input (max 512 bytes).\n");
  CHECK(!session.hasStaged());
  CHECK(transport.calls == 2);
  CHECK(type(session, "\n") == "");
  CHECK(transport.calls == 2);
  CHECK(type(session, "fresh\n") == "Staged. Hold Talk and release to send.\n");
  CHECK(session.sendStaged() == "Reply:\nok\n");
  CHECK(transport.calls == 3);
  JsonDocument request;
  CHECK(!deserializeJson(request, transport.request));
  CHECK(request["messages"][0]["content"] == "fresh");
  std::cout << "PASS overflow: exact LF/CRLF limit, rejected lines never stage or clobber, clean recovery\n";
}

void talk() {
  using bloke::TalkAction;
  bloke::TalkController controller;
  // Talk press without a staged line never holds, even if a line stages mid-press.
  CHECK(controller.talkChanged(true, false) == TalkAction::None);
  CHECK(controller.talkChanged(false, false) == TalkAction::None);
  CHECK(controller.talkChanged(true, false) == TalkAction::None);
  CHECK(controller.talkChanged(false, true) == TalkAction::None);
  // Hold with a staged line: release sends exactly once.
  CHECK(controller.talkChanged(true, true) == TalkAction::None);
  CHECK(controller.talkChanged(false, true) == TalkAction::Send);
  CHECK(controller.talkChanged(false, true) == TalkAction::None);
  // Previous while holding cancels; the following release is inert.
  CHECK(controller.talkChanged(true, true) == TalkAction::None);
  CHECK(controller.previousPressed(true) == TalkAction::Cancel);
  CHECK(controller.talkChanged(false, true) == TalkAction::None);
  // Previous while not holding is inert, even with a staged line: the staged
  // line must survive. Prove it against a real Session.
  CHECK(controller.previousPressed(true) == TalkAction::None);
  CHECK(controller.previousPressed(false) == TalkAction::None);
  {
    FakeTransport transport;
    bloke::Session session(configured, transport);
    CHECK(type(session, "keep\n") == "Staged. Hold Talk and release to send.\n");
    bloke::TalkController idle;
    CHECK(idle.previousPressed(true) == TalkAction::None);
    CHECK(session.hasStaged());
    CHECK(session.staged() == "keep");  // Untouched: no cancel was requested.
    CHECK(session.cancelStaged() == "Cancelled.\n");
  }
  // Previous while holding but the staged line is gone: the hold still drops,
  // so the following release sends nothing.
  CHECK(controller.talkChanged(true, true) == TalkAction::None);
  CHECK(controller.previousPressed(false) == TalkAction::None);
  CHECK(controller.talkChanged(false, true) == TalkAction::None);
  // Controller recovers for the next hold.
  CHECK(controller.talkChanged(true, true) == TalkAction::None);
  CHECK(controller.talkChanged(false, false) == TalkAction::Send);
  std::cout << "PASS talk: hold needs staged, release sends once, Previous cancels only while holding, staged survives idle Previous\n";
}

int main() {
  staging();
  offline();
  failures();
  malformed();
  overflow();
  talk();
  success();
  bloke::LineInput input;
  CHECK(input.push('h') == bloke::LineEvent::None);
  CHECK(input.push('i') == bloke::LineEvent::None);
  CHECK(input.push('\r') == bloke::LineEvent::None);
  CHECK(input.push('\n') == bloke::LineEvent::Ready);
  CHECK(input.text() == "hi");
  CHECK(input.push('\n') == bloke::LineEvent::None);
  CHECK(input.push(' ') == bloke::LineEvent::None);
  CHECK(input.push('\t') == bloke::LineEvent::None);
  CHECK(input.push('\n') == bloke::LineEvent::None);
  CHECK(input.push('x') == bloke::LineEvent::None);
  CHECK(input.push('\n') == bloke::LineEvent::Ready);
  CHECK(input.text() == "x");
  std::cout << "PASS serial: LF/CRLF, blank lines, fresh next line\n";
}
