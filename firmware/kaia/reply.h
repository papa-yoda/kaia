#pragma once

// Reply view model: legacy short single-line replies, headline for
// longer replies, paginated wrapped lines (two per screen) and a bounded
// pager. Pure C++ and host-testable.

#include <cstddef>
#include <string>
#include <vector>

namespace kaia {

struct ReplyPage {
  std::vector<std::string> lines;
};

struct ReplyView {
  bool available = false;
  bool shortReply = false;  // Single line of at most 10 characters.
  std::string text;         // Trimmed full reply.
  std::string headline;     // Short headline for longer replies.
  std::vector<ReplyPage> pages;
};

// Extracts the reply text from a Session outcome starting with "Reply:\n".
// Returns false for any other outcome; trailing newlines are trimmed.
bool parseReplyOutput(const std::string& output, std::string& replyText);

// Builds the display/playback view from a reply. Short single-line replies
// keep legacy behavior (shortReply true, no paging). Longer replies get a
// derived headline (first sentence, at most 21 chars) and wrapped lines
// grouped two per page.
ReplyView buildReplyView(const std::string& replyText);

class Pager {
 public:
  explicit Pager(std::size_t pageCount = 0);
  void reset(std::size_t pageCount);
  std::size_t page() const { return page_; }
  std::size_t pageCount() const { return pageCount_; }
  // Moves within bounds; returns true when the page changed.
  bool next();
  bool previous();

 private:
  std::size_t pageCount_ = 0;
  std::size_t page_ = 0;
};

}  // namespace kaia
