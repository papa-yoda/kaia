#pragma once

#include <string>
#include <vector>

#include <U8g2lib.h>

namespace bloke {

// Inland 1.3" 128x64 SH1106 OLED on 4-wire SPI.
// Software SPI is deliberate: GPIO19 is the Talk button, so the hardware SPI
// constructor (default MISO on GPIO19) must not be used.
class OledDisplay {
 public:
  OledDisplay();

  // Powers the panel and selects the text font. Returns u8g2's begin status.
  bool begin();

  // Shows plain text: word-wrapped to the 128px width, at most 6 lines,
  // '\n' starts a new line. Overflow is truncated with "..." on the last
  // line rather than clipped mid-glyph.
  void show(const std::string& text);

  // Like show(), but draws title as an inverted header bar and wraps body
  // into the remaining 5 lines.
  void showStatus(const std::string& title, const std::string& body);

 private:
  // Breaks text into at most maxLines display lines. Sets truncated when
  // content remains beyond the last line; the caller adds the ellipsis.
  std::vector<std::string> wrap(const std::string& text, size_t maxLines,
                                bool& truncated);
  void drawLines(const std::string& text, size_t firstLine, size_t maxLines);
  void addEllipsis(std::string& line);
  bool fits(const std::string& line);

  U8G2_SH1106_128X64_NONAME_F_4W_SW_SPI u8g2_;
};

}  // namespace bloke
