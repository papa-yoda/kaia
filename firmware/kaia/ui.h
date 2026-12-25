#pragma once

// Pure C++ 128x64 1-bit renderer for the kaia OLED designs. No Arduino or
// U8g2 dependencies, so it builds and runs in host unit tests. Vapor is a
// faithful port of design/ui/screens.html (23:33 revision): same 4x4
// threshold matrix, 120 spline samples, bell curve, ripple pass, pose
// periods (idle 80, listen 18, think 32, play 24) and 5x7 glyph map with
// descenders. Nebula is a port of the nebula() painter in
// design/ui/explore.html (including the five fixed stars and the reveal
// point). exp/sin/cos use deterministic fast approximations (see ui.cpp);
// preview renders confirm the visual output matches the browser mockups.
//
// Buffer layout matches U8g2 full-buffer mode so the firmware can memcpy
// straight into u8g2's buffer: 8 pages x 128 columns, byte (y/8)*128 + x,
// bit (y%8) with bit 0 the top row of the page.
//
// Memory: one instance carries a 32 KB float density working buffer plus the
// 1 KB pixel buffer. Keep instances static or heap-allocated, never on the
// stack.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kaia {

constexpr int kUiWidth = 128;
constexpr int kUiHeight = 64;
constexpr std::size_t kUiBufferBytes = kUiWidth * kUiHeight / 8;  // 1024

// Object poses. Play is implemented for playback; the
// current firmware only reaches Idle, Listen and Think.
enum class UiMode { Idle, Listen, Think, Play };

// Object atmosphere. Text screens are identical (pure black, blue text) in
// both themes. Nebula is the default; select Vapor with Settings.uiTheme.
enum class UiTheme { Nebula, Vapor };

constexpr UiTheme kDefaultUiTheme = UiTheme::Nebula;

// Parses Settings.uiTheme: "vapor" (any case) selects Vapor; empty, null,
// "nebula" or anything unrecognised selects the default Nebula.
UiTheme parseUiTheme(const char* value);

// How classifyOutput wants a serial outcome rendered: explicit design lines
// or arbitrary text that needs wrapping.
struct UiMessage {
  bool wrap = false;               // true: render `text` with wrapping
  std::vector<std::string> lines;  // explicit Vapor lines when !wrap
  std::string text;                // raw text when wrap
};

class UiRenderer {
 public:
  UiRenderer();

  const uint8_t* buffer() const { return pixels_; }
  uint8_t* buffer() { return pixels_; }

  // Off / blank black frame.
  void clear();

  // Startup pulsing ball, drawn over the current frame buffer (OR-only).
  // Call clear() first for the standalone startup screen, or after
  // drawObject() to cross-fade. `tick` is the 10 Hz frame; `fade` is 0..1
  // (0 draws nothing, 1 is the full ball).
  void drawStartupBall(uint32_t tick, float fade = 1.0f);

  // Object screen for the selected theme. `tick` is the animation frame
  // (phase derives from the mode's period), `amp` is the speech/playback
  // level clamped to 0..1 and `reveal` is the boot/emerge progress clamped
  // to 0..1; reveal 0 is a blank frame. For Nebula, reveal below 0.1 is the
  // design's single-point contract frame (see explore.html).
  void drawObject(UiTheme theme, UiMode mode, uint32_t tick,
                  float amp = 0.0f, float reveal = 1.0f);

  // Vapor message screen from explicit lines, centered. A single line of at
  // most 10 characters renders at double size. With `page` (e.g. "1/2") the
  // lines left-align at x=6 (nudged left for 21 glyphs) and the indicator is
  // right-aligned with a 6px margin.
  void drawMessage(const std::vector<std::string>& lines,
                   const char* page = nullptr);

  // Arbitrary text: word-wraps to at most maxLines centered lines. Nothing
  // is silently truncated: overflow ends the last line with "...".
  void drawText(const std::string& text, std::size_t maxLines = 3);

  // Vapor list screen: header plus up to three visible rows starting at
  // `scroll`. The `selected` absolute row (when visible) inverts to black
  // text on a solid bar.
  void drawList(const std::string& header,
                const std::vector<std::string>& rows, std::size_t selected,
                std::size_t scroll = 0);

  // Word-wrap like drawText but returns the final display lines with the
  // ellipsis already applied. Text is normalized from UTF-8 to the ASCII
  // font first. maxChars defaults to 21 for centered text; paged replies
  // pass 20 so lines fit at x=6. Exposed for tests and callers that need the
  // lines before rendering.
  static std::vector<std::string> wrapLines(const std::string& text,
                                            std::size_t maxLines,
                                            std::size_t maxChars = 21);

 private:
  void vapor(UiMode mode, float phase, float amp, float reveal);
  void nebula(UiMode mode, float phase, float amp, float reveal);
  void setPixel(int x, int y, uint8_t ink);
  void fillRows(int yFirst, int yLast, uint8_t ink);  // Full-width band.
  // Draws str with the 5x7 font at baseline-top y. x < 0 centers the line.
  void type(const std::string& str, int y, int x, int size, uint8_t ink);

  uint8_t pixels_[kUiBufferBytes];
  float density_[kUiWidth * kUiHeight];  // Vapor working buffer.
};

// Maps a serial outcome line to its Vapor text screen. Keeps the product
// mapping in one host-testable place; the OLED layer renders the result.
// "Reply:\n..." stays a reply (short single line gets the 2x treatment via
// drawMessage), "Not sent" / "Delivery unknown" / "Cancelled." get their
// distinct design screens and anything else wraps as readable text.
UiMessage classifyOutput(const std::string& output);

}  // namespace kaia
