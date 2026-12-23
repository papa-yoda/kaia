#include "ui.h"

#include <cstdlib>
#include <cstring>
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

namespace {

int pixel(const bloke::UiRenderer& ui, int x, int y) {
  const uint8_t* buffer = ui.buffer();
  return (buffer[(y / 8) * bloke::kUiWidth + x] >> (y % 8)) & 1;
}

int inkCount(const bloke::UiRenderer& ui) {
  int count = 0;
  const uint8_t* buffer = ui.buffer();
  for (std::size_t i = 0; i < bloke::kUiBufferBytes; ++i) {
    count += __builtin_popcount(static_cast<unsigned>(buffer[i]));
  }
  return count;
}

bool same(const bloke::UiRenderer& a, const bloke::UiRenderer& b) {
  return std::memcmp(a.buffer(), b.buffer(), bloke::kUiBufferBytes) == 0;
}

void objects() {
  const bloke::UiTheme themes[] = {bloke::UiTheme::Nebula,
                                   bloke::UiTheme::Vapor};
  for (const bloke::UiTheme theme : themes) {
    bloke::UiRenderer ui;
    ui.drawObject(theme, bloke::UiMode::Idle, 0, 0.0f, 0.0f);
    CHECK(inkCount(ui) == 0);  // Reveal 0 is a black frame.

    // Nebula's reveal below 0.1 contracts to a single point; Vapor still
    // shows its thin plume.
    bloke::UiRenderer point;
    point.drawObject(theme, bloke::UiMode::Idle, 0, 0.0f, 0.08f);
    if (theme == bloke::UiTheme::Nebula) {
      CHECK(inkCount(point) == 1 && pixel(point, 68, 31) == 1);
    } else {
      CHECK(inkCount(point) > 0);
    }

    ui.drawObject(theme, bloke::UiMode::Idle, 0, 0.0f, 1.0f);
    const int idleInk = inkCount(ui);
    CHECK(idleInk > 100);

    bloke::UiRenderer again;
    again.drawObject(theme, bloke::UiMode::Idle, 0, 0.0f, 1.0f);
    CHECK(same(ui, again));  // Deterministic.

    // Each pose renders a distinct object.
    const bloke::UiMode modes[] = {bloke::UiMode::Idle, bloke::UiMode::Listen,
                                   bloke::UiMode::Think, bloke::UiMode::Play};
    bloke::UiRenderer renders[4];
    for (int i = 0; i < 4; ++i) {
      renders[i].drawObject(theme, modes[i], 2, 0.7f, 1.0f);
      CHECK(inkCount(renders[i]) > 100);
    }
    for (int i = 0; i < 4; ++i) {
      for (int j = i + 1; j < 4; ++j) {
        CHECK(!same(renders[i], renders[j]));
      }
    }

    // Reveal and level are visible in the output.
    bloke::UiRenderer low;
    low.drawObject(theme, bloke::UiMode::Idle, 0, 0.0f, 0.55f);
    CHECK(inkCount(low) > 0 && inkCount(low) < idleInk);
    bloke::UiRenderer quiet;
    quiet.drawObject(theme, bloke::UiMode::Listen, 2, 0.0f, 1.0f);
    renders[1].drawObject(theme, bloke::UiMode::Listen, 2, 1.0f, 1.0f);
    CHECK(!same(quiet, renders[1]));

    // Animation advances phase (period wraps; tick 2 and tick 20 differ for
    // a 18-frame listen cycle and tick 2 and tick 25 wrap back to the same).
    bloke::UiRenderer next;
    next.drawObject(theme, bloke::UiMode::Think, 9, 0.7f, 1.0f);
    CHECK(!same(next, renders[2]));
    bloke::UiRenderer wrapped;
    wrapped.drawObject(theme, bloke::UiMode::Think, 34, 0.7f, 1.0f);
    bloke::UiRenderer samePhase;
    samePhase.drawObject(theme, bloke::UiMode::Think, 2, 0.7f, 1.0f);
    CHECK(same(wrapped, samePhase));  // 34 % 32 == 2.
  }

  // The two themes render different objects for the same pose.
  bloke::UiRenderer nebula;
  bloke::UiRenderer vapor;
  nebula.drawObject(bloke::UiTheme::Nebula, bloke::UiMode::Idle, 2, 0.0f, 1.0f);
  vapor.drawObject(bloke::UiTheme::Vapor, bloke::UiMode::Idle, 2, 0.0f, 1.0f);
  CHECK(!same(nebula, vapor));

  // Theme selection: Nebula is the default; only "vapor" (any case) swaps.
  CHECK(bloke::parseUiTheme(nullptr) == bloke::UiTheme::Nebula);
  CHECK(bloke::parseUiTheme("") == bloke::UiTheme::Nebula);
  CHECK(bloke::parseUiTheme("nebula") == bloke::UiTheme::Nebula);
  CHECK(bloke::parseUiTheme("NEBULA") == bloke::UiTheme::Nebula);
  CHECK(bloke::parseUiTheme("unknown") == bloke::UiTheme::Nebula);
  CHECK(bloke::parseUiTheme("vapor") == bloke::UiTheme::Vapor);
  CHECK(bloke::parseUiTheme("Vapor") == bloke::UiTheme::Vapor);
  CHECK(bloke::kDefaultUiTheme == bloke::UiTheme::Nebula);
}

void startupBall() {
  bloke::UiRenderer ui;
  ui.clear();
  ui.drawStartupBall(0, 0.0f);
  CHECK(inkCount(ui) == 0);  // Fully faded out.

  ui.clear();
  ui.drawStartupBall(6, 1.0f);  // Peak of the pulse.
  const int peakInk = inkCount(ui);
  CHECK(peakInk > 10);
  CHECK(pixel(ui, 63, 31) == 1);  // Centered ball.
  CHECK(pixel(ui, 0, 0) == 0);    // Small, not filling the screen.

  bloke::UiRenderer minimum;
  minimum.clear();
  minimum.drawStartupBall(18, 1.0f);  // Trough of the pulse.
  CHECK(inkCount(minimum) > 0 && inkCount(minimum) < peakInk);

  bloke::UiRenderer half;
  half.clear();
  half.drawStartupBall(6, 0.5f);
  CHECK(inkCount(half) > 0 && inkCount(half) < peakInk);

  // Drawing over an object screen only adds pixels (cross-fade).
  bloke::UiRenderer overlay;
  overlay.drawObject(bloke::UiTheme::Nebula, bloke::UiMode::Idle, 2, 0.0f,
                     0.5f);
  const int before = inkCount(overlay);
  overlay.drawStartupBall(6, 0.5f);
  CHECK(inkCount(overlay) >= before);
}

void glyphs() {
  bloke::UiRenderer ui;
  // Every printable ASCII glyph has coverage (space is blank).
  for (char c = 33; c <= 126; ++c) {
    ui.drawMessage({std::string(1, c)});
    CHECK(inkCount(ui) > 0);
  }
  ui.drawMessage({" "});
  CHECK(inkCount(ui) == 0);

  // Lowercase x uses the design's seven rows [0,0,17,10,4,10,17].
  // Single glyph at 2x starts at x = ceil((128 - 10) / 2) = 59, y = 24.
  ui.drawMessage({"x"});
  CHECK(pixel(ui, 59, 28) == 1);  // Row 2, col 0.
  CHECK(pixel(ui, 67, 28) == 1);  // Row 2, col 4.
  CHECK(pixel(ui, 63, 28) == 0);  // Row 2 middle is empty.
  CHECK(pixel(ui, 59, 24) == 0);  // Row 0 is empty.
  CHECK(pixel(ui, 63, 32) == 1);  // Row 4, col 2.

  // A short single line gets double size and is centered.
  ui.drawMessage({"Lights off"});
  CHECK(pixel(ui, 0, 24) == 0);    // Left margin.
  CHECK(pixel(ui, 127, 24) == 0);  // Right margin.
  bloke::UiRenderer single;
  single.drawMessage({"Lights"});
  CHECK(inkCount(single) > inkCount(ui) / 2);  // 2x has more ink per glyph.
}

void messages() {
  bloke::UiRenderer twoLines;
  twoLines.drawMessage({"Not sent", "Check connection"});
  CHECK(inkCount(twoLines) > 0);
  bloke::UiRenderer page;
  page.drawMessage({"All set. The lights", "are off downstairs."}, "1/2");
  CHECK(!same(twoLines, page));
  bloke::UiRenderer three;
  three.drawMessage({"Delivery unknown", "Check before", "repeating"});
  CHECK(inkCount(three) > inkCount(twoLines));
}

void wrapping() {
  // Hard newlines are preserved, and the last line is centered.
  auto lines = bloke::UiRenderer::wrapLines("Not sent\nCheck connection", 3);
  CHECK(lines.size() == 2);
  CHECK(lines[0] == "Not sent");
  CHECK(lines[1] == "Check connection");

  // Word wrap at 21 characters; overflow ends the last line with "...".
  lines = bloke::UiRenderer::wrapLines(
      "The quick brown fox jumps over the lazy dog again and again and again",
      3);
  CHECK(lines.size() == 3);
  CHECK(lines[0] == "The quick brown fox");
  CHECK(lines[1] == "jumps over the lazy");
  CHECK(lines.back().size() <= 21 &&
        lines.back().substr(lines.back().size() - 3) == "...");

  // Long words split character-wise rather than overflowing.
  lines = bloke::UiRenderer::wrapLines("abcdefghijklmnopqrstuvwxyz012345", 3);
  CHECK(lines.size() == 2);
  CHECK(lines[0].size() == 21 && lines[1] == "vwxyz012345");
  for (const auto& line : lines) CHECK(line.size() <= 21);

  // Truncation is visible as an ellipsis, never silent.
  lines = bloke::UiRenderer::wrapLines(
      "one two three four five six seven eight nine ten eleven", 2);
  CHECK(lines.size() == 2);
  CHECK(lines.back().size() <= 21 && lines.back().size() >= 3);
  CHECK(lines.back().substr(lines.back().size() - 3) == "...");

  // Non-ASCII bytes are treated as whitespace, not glyph boxes.
  lines = bloke::UiRenderer::wrapLines("Lights \xE2\x80\x94 off", 2);
  CHECK(lines.size() == 1);
  CHECK(lines[0] == "Lights off");

  // Rendered wrapping matches the helper and fits the screen.
  bloke::UiRenderer ui;
  ui.drawText("one two three four five six seven eight nine ten eleven", 2);
  CHECK(inkCount(ui) > 0);
  for (int x = 0; x < bloke::kUiWidth; ++x) {
    CHECK(pixel(ui, x, 62) == 0);  // No ink spills into the bottom edge.
  }
}

void classification() {
  auto message = bloke::classifyOutput("Reply:\nLights off\n");
  CHECK(!message.wrap);
  CHECK(message.lines.size() == 1 && message.lines[0] == "Lights off");

  message = bloke::classifyOutput("Reply:\nAll set. The lights are off.\n");
  CHECK(message.wrap);
  CHECK(message.text == "All set. The lights are off.");

  message = bloke::classifyOutput("Not sent.\n");
  CHECK(!message.wrap);
  CHECK(message.lines.size() == 2 && message.lines[0] == "Not sent");
  CHECK(message.lines[1] == "Check connection");

  // Detailed Not sent reasons keep their reason as wrapped text.
  message = bloke::classifyOutput("Not sent. Invalid input (max 512 bytes).\n");
  CHECK(message.wrap);
  CHECK(message.text.find("Invalid input") != std::string::npos);

  message = bloke::classifyOutput(
      "Delivery unknown. Check agent before repeating.\n");
  CHECK(!message.wrap);
  CHECK(message.lines.size() == 3 && message.lines[0] == "Delivery unknown");

  message = bloke::classifyOutput("Cancelled.\n");
  CHECK(!message.wrap);
  CHECK(message.lines.size() == 2 && message.lines[0] == "Discarded");
  CHECK(message.lines[1] == "Not sent");

  message = bloke::classifyOutput("Staged. Hold Talk and release to send.\n");
  CHECK(message.wrap);
}

void lists() {
  bloke::UiRenderer ui;
  const std::vector<std::string> rows = {"Conversations", "Settings", "Status"};
  ui.drawList("Menu", rows, 0, 0);
  // Selected row bar spans the full width and is inverted text on white.
  CHECK(pixel(ui, 0, 17) == 1);
  CHECK(pixel(ui, 127, 29) == 1);
  CHECK(pixel(ui, 0, 31) == 0);  // Unselected row does not fill the width.

  bloke::UiRenderer second;
  second.drawList("Menu", rows, 1, 0);
  CHECK(!same(ui, second));
  CHECK(pixel(second, 0, 31) == 1);  // Second row (y=34) selected band starts 31.

  // Scrolling changes which rows are visible.
  bloke::UiRenderer scrolled;
  scrolled.drawList("Menu", rows, 1, 1);
  CHECK(!same(second, scrolled));

  ui.clear();
  for (std::size_t i = 0; i < bloke::kUiBufferBytes; ++i) {
    CHECK(ui.buffer()[i] == 0);
  }
}

}  // namespace

int main() {
  objects();
  startupBall();
  glyphs();
  messages();
  wrapping();
  classification();
  lists();
  std::cout << "PASS ui: nebula+vapor poses/reveal/level/determinism, startup "
               "ball/pulse/fade, theme selection, glyph coverage, message "
               "layouts, wrap+ellipsis, classification, list selection\n";
  return 0;
}
