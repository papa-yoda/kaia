#include "reply.h"

#include <cstdlib>
#include <iostream>
#include <string>

#define CHECK(expression)                                                     \
  do {                                                                        \
    if (!(expression)) {                                                      \
      std::cerr << __LINE__ << ": CHECK failed: " #expression << '\n';        \
      std::exit(1);                                                           \
    }                                                                         \
  } while (false)

void parseOutput() {
  std::string reply;
  CHECK(kaia::parseReplyOutput("Reply:\nhello\n", reply));
  CHECK(reply == "hello");
  CHECK(kaia::parseReplyOutput("Reply:\nline1\nline2\n\n", reply));
  CHECK(reply == "line1\nline2");
  CHECK(!kaia::parseReplyOutput("Not sent.\n", reply));
  CHECK(!kaia::parseReplyOutput("Request failed (HTTP 500).\n", reply));
  CHECK(!kaia::parseReplyOutput("Reply:", reply));
  std::cout << "PASS reply output: Reply prefix parsed, trailing newlines trimmed, other outcomes rejected\n";
}

void shortAndLongViews() {
  kaia::ReplyView empty = kaia::buildReplyView("  \n ");
  CHECK(!empty.available);
  kaia::ReplyView shortReply = kaia::buildReplyView("Lights off");
  CHECK(shortReply.available && shortReply.shortReply);
  CHECK(shortReply.text == "Lights off");
  CHECK(shortReply.headline == "Lights off");
  CHECK(shortReply.pages.empty());

  // Design example: 2 pages of 2 wrapped lines (21-char wrapping).
  kaia::ReplyView longReply = kaia::buildReplyView(
      "All set. The lights are off downstairs. You can turn them back on any "
      "time.");
  CHECK(longReply.available && !longReply.shortReply);
  CHECK(longReply.headline == "All set");
  CHECK(longReply.pages.size() == 2);
  CHECK(longReply.pages[0].lines.size() == 2);
  CHECK(longReply.pages[0].lines[0] == "All set. The lights");
  CHECK(longReply.pages[0].lines[1] == "are off downstairs.");
  CHECK(longReply.pages[1].lines[0] == "You can turn them");
  CHECK(longReply.pages[1].lines[1] == "back on any time.");

  // Single line longer than 10 chars becomes a long reply with headline.
  kaia::ReplyView oneLine = kaia::buildReplyView("The hall stays on.");
  CHECK(oneLine.available && !oneLine.shortReply);
  CHECK(oneLine.headline == "The hall stays on");
  CHECK(oneLine.pages.size() == 1);
  CHECK(oneLine.pages[0].lines.size() == 1);

  // Long first sentence is cut to 21 chars with an ellipsis at a word edge.
  kaia::ReplyView cut = kaia::buildReplyView(
      "This is a very long opening sentence without a stop and then more");
  CHECK(cut.headline.size() <= 21);
  CHECK(cut.headline.substr(cut.headline.size() - 3) == "...");

  // Paged lines wrap at 20 glyphs so x=6 stays on screen; all content is
  // preserved across pages (a 21-char unbroken word splits 20 + 1).
  kaia::ReplyView wide = kaia::buildReplyView("abcdefghijklmnopqrstu");
  CHECK(wide.pages.size() == 1);
  CHECK(wide.pages[0].lines.size() == 2);
  CHECK(wide.pages[0].lines[0] == "abcdefghijklmnopqrst");
  CHECK(wide.pages[0].lines[1] == "u");
  for (const auto& page : longReply.pages) {
    for (const auto& line : page.lines) CHECK(line.size() <= 20);
  }

  // Newlines force page breaks and empty lines are retained.
  kaia::ReplyView lines = kaia::buildReplyView("First line\nSecond line\nThird line");
  CHECK(lines.pages.size() == 2);
  CHECK(lines.pages[0].lines.size() == 2);
  CHECK(lines.pages[1].lines.size() == 1);
  std::cout << "PASS reply view: short legacy, headline derivation, 2-line pages, long content paged\n";
}

void pager() {
  kaia::Pager pager(2);
  CHECK(pager.pageCount() == 2 && pager.page() == 0);
  CHECK(!pager.previous());
  CHECK(pager.page() == 0);
  CHECK(pager.next());
  CHECK(pager.page() == 1);
  CHECK(!pager.next());  // Clamp at last page.
  CHECK(pager.page() == 1);
  CHECK(pager.previous());
  CHECK(pager.page() == 0);
  pager.reset(3);
  CHECK(pager.page() == 0 && pager.pageCount() == 3);
  kaia::Pager none(0);
  CHECK(!none.next() && !none.previous());
  std::cout << "PASS pager: next/previous clamp, reset, empty pager inert\n";
}

int main() {
  parseOutput();
  shortAndLongViews();
  pager();
}
