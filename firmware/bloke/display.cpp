#include "display.h"

namespace bloke {
namespace {

// Board wiring for the Inland 1.3" SH1106. MISO is unused by the panel and
// GPIO19 stays with the Talk button, hence the software SPI constructor.
constexpr uint8_t kPinClock = 18;  // SCK / CLK
constexpr uint8_t kPinData = 23;   // MOSI / Data
constexpr uint8_t kPinCs = 4;
constexpr uint8_t kPinDc = 21;
constexpr uint8_t kPinReset = 22;

constexpr size_t kLineCount = 6;  // 64px tall panel, 10px font line height.

}  // namespace

OledDisplay::OledDisplay()
    : u8g2_(U8G2_R0, kPinClock, kPinData, kPinCs, kPinDc, kPinReset) {}

bool OledDisplay::begin() {
  const bool ok = u8g2_.begin();
  u8g2_.setFont(u8g2_font_6x10_tf);
  return ok;
}

bool OledDisplay::fits(const std::string& line) {
  return u8g2_.getUTF8Width(line.c_str()) <= u8g2_.getDisplayWidth();
}

void OledDisplay::show(const std::string& text) {
  u8g2_.clearBuffer();
  drawLines(text, 0, kLineCount);
  u8g2_.sendBuffer();
}

void OledDisplay::showStatus(const std::string& title,
                             const std::string& body) {
  u8g2_.clearBuffer();
  const int lineHeight = u8g2_.getMaxCharHeight();
  u8g2_.setDrawColor(1);
  u8g2_.drawBox(0, 0, u8g2_.getDisplayWidth(), lineHeight);
  std::string clipped = title;
  while (!clipped.empty() && !fits(clipped)) {
    clipped.pop_back();
  }
  u8g2_.setDrawColor(0);  // Black text on the white header bar.
  u8g2_.drawUTF8(1, u8g2_.getAscent(), clipped.c_str());
  u8g2_.setDrawColor(1);
  drawLines(body, 1, kLineCount - 1);
  u8g2_.sendBuffer();
}

void OledDisplay::drawLines(const std::string& text, size_t firstLine,
                            size_t maxLines) {
  bool truncated = false;
  std::vector<std::string> lines = wrap(text, maxLines, truncated);
  if (truncated && !lines.empty()) {
    addEllipsis(lines.back());
  }
  const int lineHeight = u8g2_.getMaxCharHeight();
  for (size_t i = 0; i < lines.size(); ++i) {
    const int y = u8g2_.getAscent() +
                  static_cast<int>(firstLine + i) * lineHeight;
    u8g2_.drawUTF8(0, y, lines[i].c_str());
  }
}

void OledDisplay::addEllipsis(std::string& line) {
  while (!line.empty() && line.back() == ' ') {
    line.pop_back();
  }
  while (!line.empty() && !fits(line + "...")) {
    line.pop_back();
  }
  line += "...";
}

std::vector<std::string> OledDisplay::wrap(const std::string& text,
                                           size_t maxLines, bool& truncated) {
  std::vector<std::string> lines;
  truncated = false;
  bool done = false;
  std::string line;

  auto pushLine = [&]() {
    if (lines.size() == maxLines) {
      truncated = true;  // Content remains that no longer fits.
      done = true;
      return;
    }
    lines.push_back(line);
    line.clear();
  };

  // Splits a word wider than the screen across whole lines, character-wise.
  // Called with an empty current line; leaves the last piece in `line`.
  auto charSplit = [&](const std::string& word) {
    size_t start = 0;
    while (!done && start < word.size()) {
      size_t take = 0;
      while (take < word.size() - start && fits(word.substr(start, take + 1))) {
        ++take;
      }
      if (take == 0) {  // Not even one glyph fits; drop the rest.
        truncated = true;
        done = true;
        return;
      }
      line = word.substr(start, take);
      start += take;
      if (start < word.size()) {
        pushLine();
      }
    }
  };

  auto addWord = [&](const std::string& word) {
    if (done || word.empty()) return;
    if (!fits(word)) {
      if (!line.empty()) pushLine();
      if (!done) charSplit(word);
      return;
    }
    if (line.empty()) {
      line = word;
      return;
    }
    const std::string candidate = line + ' ' + word;
    if (fits(candidate)) {
      line = candidate;
    } else {
      pushLine();
      if (!done) line = word;
    }
  };

  std::string word;
  for (const char c : text) {
    if (done) break;
    if (c == '\n') {
      addWord(word);
      word.clear();
      if (!done) pushLine();  // Hard line break.
    } else if (c == ' ' || c == '\t' || c == '\r') {
      addWord(word);
      word.clear();
    } else {
      word += c;
    }
  }
  if (!done) {
    addWord(word);
    if (!done && !line.empty()) pushLine();
  }
  return lines;
}

}  // namespace bloke
