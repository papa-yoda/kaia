#include "reply.h"

#include <algorithm>

#include "ui.h"

namespace kaia {
namespace {

constexpr std::size_t kHeadlineChars = 21;
constexpr std::size_t kLinesPerPage = 2;

std::string trim(const std::string& text) {
  std::size_t begin = 0;
  std::size_t end = text.size();
  auto space = [](unsigned char c) { return c <= 0x20 || c == 0x7f; };
  while (begin < end && space(static_cast<unsigned char>(text[begin]))) ++begin;
  while (end > begin && space(static_cast<unsigned char>(text[end - 1]))) --end;
  return text.substr(begin, end - begin);
}

std::string collapseSpaces(const std::string& text) {
  std::string out;
  bool pendingSpace = false;
  for (const char raw : text) {
    const unsigned char c = static_cast<unsigned char>(raw);
    if (c <= 0x20 || c == 0x7f) {
      pendingSpace = !out.empty();
      continue;
    }
    if (pendingSpace) {
      out += ' ';
      pendingSpace = false;
    }
    out += raw;
  }
  return out;
}

std::string deriveHeadline(const std::string& text) {
  std::string first = text;
  const std::size_t end = first.find_first_of(".!?\n");
  if (end != std::string::npos && end > 0) first = first.substr(0, end);
  first = collapseSpaces(first);
  while (!first.empty() &&
         (first.back() == '.' || first.back() == '!' || first.back() == '?' ||
          first.back() == ',' || first.back() == ';' || first.back() == ':' ||
          first.back() == ' ')) {
    first.pop_back();
  }
  if (first.empty()) {
    first = collapseSpaces(text);
    if (first.size() > kHeadlineChars) {
      first = first.substr(0, kHeadlineChars - 3) + "...";
    }
    return first;
  }
  if (first.size() <= kHeadlineChars) return first;
  std::size_t cut = kHeadlineChars - 3;
  const std::size_t space = first.rfind(' ', cut);
  if (space != std::string::npos && space > 0) cut = space;
  std::string headline = first.substr(0, cut);
  while (!headline.empty() && headline.back() == ' ') headline.pop_back();
  headline += "...";
  return headline;
}

}  // namespace

bool parseReplyOutput(const std::string& output, std::string& replyText) {
  constexpr char kPrefix[] = "Reply:\n";
  constexpr std::size_t kPrefixLen = sizeof(kPrefix) - 1;
  if (output.compare(0, kPrefixLen, kPrefix) != 0) return false;
  replyText = output.substr(kPrefixLen);
  while (!replyText.empty() &&
         (replyText.back() == '\n' || replyText.back() == '\r')) {
    replyText.pop_back();
  }
  return true;
}

ReplyView buildReplyView(const std::string& replyText) {
  ReplyView view;
  view.text = trim(replyText);
  if (view.text.empty()) return view;
  view.available = true;
  view.shortReply =
      view.text.size() <= 10 && view.text.find('\n') == std::string::npos;
  if (view.shortReply) {
    view.headline = view.text;
    return view;
  }
  view.headline = deriveHeadline(view.text);
  if (view.headline.empty()) view.headline = view.text.substr(0, kHeadlineChars);
  // Wrap all content (never silently truncated) at 20 glyphs so paged lines
  // fit the x=6 paged layout without clipping, then split into two-line pages.
  std::vector<std::string> lines =
      UiRenderer::wrapLines(view.text, view.text.size() + 2, 20);
  if (lines.empty()) lines.push_back(view.text);
  for (std::size_t i = 0; i < lines.size(); i += kLinesPerPage) {
    ReplyPage page;
    for (std::size_t n = 0;
         n < kLinesPerPage && i + n < lines.size(); ++n) {
      page.lines.push_back(lines[i + n]);
    }
    view.pages.push_back(std::move(page));
  }
  return view;
}

Pager::Pager(std::size_t pageCount) { reset(pageCount); }

void Pager::reset(std::size_t pageCount) {
  pageCount_ = pageCount;
  page_ = 0;
}

bool Pager::next() {
  if (pageCount_ == 0 || page_ + 1 >= pageCount_) return false;
  ++page_;
  return true;
}

bool Pager::previous() {
  if (page_ == 0) return false;
  --page_;
  return true;
}

}  // namespace kaia
