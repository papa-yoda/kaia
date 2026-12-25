#include "ui.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace kaia {
namespace {

constexpr double kPi = 3.14159265358979323846;

// Decodes UTF-8 and folds common typographic punctuation and Latin accents
// into the ASCII bitmap font. Unsupported or malformed input becomes '?' so
// nothing is silently dropped.
void appendAsciiForCodepoint(std::string& out, uint32_t cp) {
  switch (cp) {
    // Latin-1 letters.
    case 0x00C0: case 0x00C1: case 0x00C2: case 0x00C3: case 0x00C4:
    case 0x00C5: out += 'A'; return;
    case 0x00E0: case 0x00E1: case 0x00E2: case 0x00E3: case 0x00E4:
    case 0x00E5: out += 'a'; return;
    case 0x00C6: out += "AE"; return;
    case 0x00E6: out += "ae"; return;
    case 0x00C7: out += 'C'; return;
    case 0x00E7: out += 'c'; return;
    case 0x00C8: case 0x00C9: case 0x00CA: case 0x00CB: out += 'E'; return;
    case 0x00E8: case 0x00E9: case 0x00EA: case 0x00EB: out += 'e'; return;
    case 0x00CC: case 0x00CD: case 0x00CE: case 0x00CF: out += 'I'; return;
    case 0x00EC: case 0x00ED: case 0x00EE: case 0x00EF: out += 'i'; return;
    case 0x00D0: out += 'D'; return;
    case 0x00F0: out += 'd'; return;
    case 0x00D1: out += 'N'; return;
    case 0x00F1: out += 'n'; return;
    case 0x00D2: case 0x00D3: case 0x00D4: case 0x00D5: case 0x00D6:
    case 0x00D8: out += 'O'; return;
    case 0x00F2: case 0x00F3: case 0x00F4: case 0x00F5: case 0x00F6:
    case 0x00F8: out += 'o'; return;
    case 0x00D9: case 0x00DA: case 0x00DB: case 0x00DC: out += 'U'; return;
    case 0x00F9: case 0x00FA: case 0x00FB: case 0x00FC: out += 'u'; return;
    case 0x00DD: out += 'Y'; return;
    case 0x00FD: case 0x00FF: out += 'y'; return;
    case 0x00DE: out += "TH"; return;
    case 0x00FE: out += "th"; return;
    case 0x00DF: out += "ss"; return;
    // Latin Extended-A.
    case 0x0100: case 0x0102: case 0x0104: out += 'A'; return;
    case 0x0101: case 0x0103: case 0x0105: out += 'a'; return;
    case 0x0106: case 0x0108: case 0x010A: case 0x010C: out += 'C'; return;
    case 0x0107: case 0x0109: case 0x010B: case 0x010D: out += 'c'; return;
    case 0x010E: case 0x0110: out += 'D'; return;
    case 0x010F: case 0x0111: out += 'd'; return;
    case 0x0112: case 0x0114: case 0x0116: case 0x0118: case 0x011A:
      out += 'E'; return;
    case 0x0113: case 0x0115: case 0x0117: case 0x0119: case 0x011B:
      out += 'e'; return;
    case 0x011C: case 0x011E: case 0x0120: case 0x0122: out += 'G'; return;
    case 0x011D: case 0x011F: case 0x0121: case 0x0123: out += 'g'; return;
    case 0x0124: case 0x0126: out += 'H'; return;
    case 0x0125: case 0x0127: out += 'h'; return;
    case 0x0128: case 0x012A: case 0x012C: case 0x012E: case 0x0130:
      out += 'I'; return;
    case 0x0129: case 0x012B: case 0x012D: case 0x012F: case 0x0131:
      out += 'i'; return;
    case 0x0132: out += "IJ"; return;
    case 0x0133: out += "ij"; return;
    case 0x0134: out += 'J'; return;
    case 0x0135: out += 'j'; return;
    case 0x0136: out += 'K'; return;
    case 0x0137: out += 'k'; return;
    case 0x0139: case 0x013B: case 0x013D: case 0x013F: case 0x0141:
      out += 'L'; return;
    case 0x013A: case 0x013C: case 0x013E: case 0x0140: case 0x0142:
      out += 'l'; return;
    case 0x0143: case 0x0145: case 0x0147: out += 'N'; return;
    case 0x0144: case 0x0146: case 0x0148: out += 'n'; return;
    case 0x014C: case 0x014E: case 0x0150: out += 'O'; return;
    case 0x014D: case 0x014F: case 0x0151: out += 'o'; return;
    case 0x0152: out += "OE"; return;
    case 0x0153: out += "oe"; return;
    case 0x0154: case 0x0156: case 0x0158: out += 'R'; return;
    case 0x0155: case 0x0157: case 0x0159: out += 'r'; return;
    case 0x015A: case 0x015C: case 0x015E: case 0x0160: out += 'S'; return;
    case 0x015B: case 0x015D: case 0x015F: case 0x0161: out += 's'; return;
    case 0x0162: case 0x0164: case 0x0166: out += 'T'; return;
    case 0x0163: case 0x0165: case 0x0167: out += 't'; return;
    case 0x0168: case 0x016A: case 0x016C: case 0x016E: case 0x0170:
    case 0x0172: out += 'U'; return;
    case 0x0169: case 0x016B: case 0x016D: case 0x016F: case 0x0171:
    case 0x0173: out += 'u'; return;
    case 0x0174: out += 'W'; return;
    case 0x0175: out += 'w'; return;
    case 0x0176: case 0x0178: out += 'Y'; return;
    case 0x0177: out += 'y'; return;
    case 0x0179: case 0x017B: case 0x017D: out += 'Z'; return;
    case 0x017A: case 0x017C: case 0x017E: out += 'z'; return;
    // Punctuation and spaces.
    case 0x00A0: case 0x2000: case 0x2001: case 0x2002: case 0x2003:
    case 0x2004: case 0x2005: case 0x2006: case 0x2007: case 0x2008:
    case 0x2009: case 0x200A: case 0x202F: case 0x205F: case 0x3000:
      out += ' '; return;
    case 0x00AD: out += '-'; return;
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014:
    case 0x2015: case 0x2212: out += '-'; return;
    case 0x2018: case 0x2019: case 0x201B: case 0x2032: out += '\''; return;
    case 0x201A: out += ','; return;
    case 0x201C: case 0x201D: case 0x201E: case 0x201F: case 0x2033:
      out += '"'; return;
    case 0x2022: out += '*'; return;
    case 0x2026: out += "..."; return;
    case 0x2039: case 0x203A: out += '\''; return;
    case 0x2044: out += '/'; return;
    case 0xFB01: out += "fi"; return;
    case 0xFB02: out += "fl"; return;
    default: out += '?'; return;
  }
}

std::string normalizeUtf8(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (std::size_t i = 0; i < text.size();) {
    const uint8_t c = static_cast<uint8_t>(text[i]);
    if (c < 0x80) {
      out.push_back(static_cast<char>(c));
      ++i;
      continue;
    }
    uint32_t cp = 0;
    std::size_t len = 0;
    if ((c & 0xE0) == 0xC0) {
      cp = c & 0x1F;
      len = 2;
    } else if ((c & 0xF0) == 0xE0) {
      cp = c & 0x0F;
      len = 3;
    } else if ((c & 0xF8) == 0xF0) {
      cp = c & 0x07;
      len = 4;
    } else {
      out += '?';
      ++i;
      continue;
    }
    if (i + len > text.size()) {
      out += '?';
      ++i;
      continue;
    }
    bool valid = true;
    for (std::size_t k = 1; k < len; ++k) {
      const uint8_t next = static_cast<uint8_t>(text[i + k]);
      if ((next & 0xC0) != 0x80) {
        valid = false;
        break;
      }
      cp = (cp << 6) | (next & 0x3F);
    }
    const bool overlong = (len == 2 && cp < 0x80) || (len == 3 && cp < 0x800) ||
                          (len == 4 && cp < 0x10000);
    const bool surrogate = cp >= 0xD800 && cp <= 0xDFFF;
    if (!valid || overlong || surrogate || cp > 0x10FFFF) {
      out += '?';
      ++i;
      continue;
    }
    appendAsciiForCodepoint(out, cp);
    i += len;
  }
  return out;
}

// Ordered 4x4 Bayer threshold matrix, exactly as the design.
constexpr uint8_t kMatrix[16] = {0, 8,  2,  10, 12, 4,  14, 6,
                                 3, 11, 1, 9,  15, 7, 13, 5};

double threshold(int x, int y) {
  return (kMatrix[(y & 3) * 4 + (x & 3)] + .5) / 16;
}

double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// Math.round: halves round toward positive infinity.
int iround(double v) { return static_cast<int>(std::floor(v + .5)); }

// Deterministic exp() approximation for x <= 0, used inside the painter's
// inner loop where libm expf would dominate the frame budget on the ESP32.
// Splits exp(x) = 2^n * e^g with g in [0, ln2) and a degree-5 Taylor for
// e^g; relative error stays below 2e-4, far under the dither threshold
// granularity, so rendered frames are visually identical to the browser
// mockups (checked against the preview renders).
float fastExp(float x) {
  if (x <= -80.0f) return 0.0f;
  const float t = x * 1.4426950408889634f;  // log2(e)
  const int n = static_cast<int>(std::floor(t));
  const float g = (t - static_cast<float>(n)) * 0.6931471805599453f;  // ln2
  const float p =
      1.0f + g * (1.0f + g * (0.5f + g * (1.0f / 6.0f +
                                          g * (1.0f / 24.0f + g * (1.0f / 120.0f)))));
  const int32_t bits = (n + 127) << 23;  // 2^n as a float's exponent field.
  float scale;
  std::memcpy(&scale, &bits, sizeof(scale));
  return p * scale;
}

// Single-precision sine/cosine for the Nebula painter's inner loop. Range
// reduced to [-pi/2, pi/2] and evaluated with a degree-9 Taylor polynomial;
// absolute error is below 2e-5, far under the 1-bit dither granularity.
float fastSin(float x) {
  constexpr float kTwoPi = 6.283185307179586f;
  constexpr float kPi = 3.141592653589793f;
  constexpr float kHalfPi = 1.570796326794897f;
  x -= kTwoPi * std::floor(x / kTwoPi + 0.5f);  // [-pi, pi)
  if (x > kHalfPi) {
    x = kPi - x;
  } else if (x < -kHalfPi) {
    x = -kPi - x;
  }
  const float x2 = x * x;
  return x * (1.0f + x2 * (-1.0f / 6.0f +
                           x2 * (1.0f / 120.0f +
                                 x2 * (-1.0f / 5040.0f +
                                       x2 * (1.0f / 362880.0f)))));
}

float fastCos(float x) { return fastSin(x + 1.570796326794897f); }

float bell(float x, float y) { return fastExp(-x * x - y * y); }

// The design's 5x7 bitmap font. Five-bit rows; the descender glyphs carry an
// eighth row one pixel below the seven-row body. Unsupported characters draw
// as a hollow box so missing coverage is visible instead of silently blank
// (complete glyph coverage is a known open design item).
struct Glyph {
  uint8_t rows[8];
  uint8_t count;
};

Glyph glyphFor(char c) {
  switch (c) {
    case ' ': return {{0, 0, 0, 0, 0, 0, 0}, 7};
    case '%': return {{25, 25, 2, 4, 8, 19, 19}, 7};
    case '+': return {{0, 4, 4, 31, 4, 4, 0}, 7};
    case '-': return {{0, 0, 0, 31, 0, 0, 0}, 7};
    case '.': return {{0, 0, 0, 0, 0, 6, 6}, 7};
    case '/': return {{1, 1, 2, 4, 8, 16, 16}, 7};
    case '0': return {{14, 17, 19, 21, 25, 17, 14}, 7};
    case '1': return {{4, 12, 4, 4, 4, 4, 14}, 7};
    case '2': return {{14, 17, 1, 2, 4, 8, 31}, 7};
    case '3': return {{30, 1, 1, 14, 1, 1, 30}, 7};
    case '4': return {{2, 6, 10, 18, 31, 2, 2}, 7};
    case '5': return {{31, 16, 16, 30, 1, 1, 30}, 7};
    case '6': return {{6, 8, 16, 30, 17, 17, 14}, 7};
    case '7': return {{31, 1, 2, 4, 8, 8, 8}, 7};
    case '8': return {{14, 17, 17, 14, 17, 17, 14}, 7};
    case '9': return {{14, 17, 17, 15, 1, 2, 12}, 7};
    case ':': return {{0, 6, 6, 0, 6, 6, 0}, 7};
    case ';': return {{0, 6, 6, 0, 6, 6, 4, 8}, 8};
    case '!': return {{4, 4, 4, 4, 4, 0, 4}, 7};
    case '?': return {{14, 17, 1, 2, 4, 0, 4}, 7};
    case ',': return {{0, 0, 0, 0, 0, 6, 6, 8}, 8};
    case '"': return {{10, 10, 0, 0, 0, 0, 0}, 7};
    case '\'': return {{4, 4, 0, 0, 0, 0, 0}, 7};
    case '(': return {{2, 4, 8, 8, 8, 4, 2}, 7};
    case ')': return {{8, 4, 2, 2, 2, 4, 8}, 7};
    case '[': return {{14, 8, 8, 8, 8, 8, 14}, 7};
    case ']': return {{14, 2, 2, 2, 2, 2, 14}, 7};
    case '{': return {{6, 4, 4, 8, 4, 4, 6}, 7};
    case '}': return {{12, 4, 4, 2, 4, 4, 12}, 7};
    case '<': return {{2, 4, 8, 16, 8, 4, 2}, 7};
    case '>': return {{8, 4, 2, 1, 2, 4, 8}, 7};
    case '=': return {{0, 0, 31, 0, 31, 0, 0}, 7};
    case '_': return {{0, 0, 0, 0, 0, 0, 31}, 7};
    case '@': return {{14, 17, 23, 21, 23, 16, 14}, 7};
    case '#': return {{10, 31, 10, 10, 31, 10, 0}, 7};
    case '&': return {{12, 18, 20, 8, 21, 18, 13}, 7};
    case '*': return {{0, 4, 21, 14, 21, 4, 0}, 7};
    case '$': return {{4, 15, 20, 14, 5, 30, 4}, 7};
    case '|': return {{4, 4, 4, 4, 4, 4, 4}, 7};
    case '\\': return {{16, 16, 8, 4, 2, 1, 1}, 7};
    case '~': return {{0, 0, 8, 21, 2, 0, 0}, 7};
    case '`': return {{8, 4, 0, 0, 0, 0, 0}, 7};
    case '^': return {{4, 10, 17, 0, 0, 0, 0}, 7};
    case 'A': return {{14, 17, 17, 31, 17, 17, 17}, 7};
    case 'B': return {{30, 17, 17, 30, 17, 17, 30}, 7};
    case 'C': return {{15, 16, 16, 16, 16, 16, 15}, 7};
    case 'D': return {{30, 17, 17, 17, 17, 17, 30}, 7};
    case 'E': return {{31, 16, 16, 30, 16, 16, 31}, 7};
    case 'F': return {{31, 16, 16, 30, 16, 16, 16}, 7};
    case 'G': return {{15, 16, 16, 23, 17, 17, 15}, 7};
    case 'H': return {{17, 17, 17, 31, 17, 17, 17}, 7};
    case 'I': return {{14, 4, 4, 4, 4, 4, 14}, 7};
    case 'J': return {{7, 2, 2, 2, 2, 18, 12}, 7};
    case 'K': return {{17, 18, 20, 24, 20, 18, 17}, 7};
    case 'L': return {{16, 16, 16, 16, 16, 16, 31}, 7};
    case 'M': return {{17, 27, 21, 21, 17, 17, 17}, 7};
    case 'N': return {{17, 25, 25, 21, 19, 19, 17}, 7};
    case 'O': return {{14, 17, 17, 17, 17, 17, 14}, 7};
    case 'P': return {{30, 17, 17, 30, 16, 16, 16}, 7};
    case 'Q': return {{14, 17, 17, 17, 21, 18, 13}, 7};
    case 'R': return {{30, 17, 17, 30, 20, 18, 17}, 7};
    case 'S': return {{15, 16, 16, 14, 1, 1, 30}, 7};
    case 'T': return {{31, 4, 4, 4, 4, 4, 4}, 7};
    case 'U': return {{17, 17, 17, 17, 17, 17, 14}, 7};
    case 'V': return {{17, 17, 17, 17, 17, 10, 4}, 7};
    case 'W': return {{17, 17, 17, 21, 21, 21, 10}, 7};
    case 'X': return {{17, 17, 10, 4, 10, 17, 17}, 7};
    case 'Y': return {{17, 17, 10, 4, 4, 4, 4}, 7};
    case 'Z': return {{31, 1, 2, 4, 8, 16, 31}, 7};
    case 'a': return {{0, 0, 14, 1, 15, 17, 15}, 7};
    case 'b': return {{16, 16, 30, 17, 17, 17, 30}, 7};
    case 'c': return {{0, 0, 14, 17, 16, 17, 14}, 7};
    case 'd': return {{1, 1, 15, 17, 17, 17, 15}, 7};
    case 'e': return {{0, 0, 14, 17, 31, 16, 14}, 7};
    case 'f': return {{6, 8, 8, 30, 8, 8, 8}, 7};
    case 'g': return {{0, 0, 15, 17, 17, 15, 1, 14}, 8};
    case 'h': return {{16, 16, 30, 17, 17, 17, 17}, 7};
    case 'i': return {{4, 0, 12, 4, 4, 4, 14}, 7};
    case 'j': return {{2, 0, 6, 2, 2, 2, 2, 12}, 8};
    case 'k': return {{16, 16, 18, 20, 24, 20, 18}, 7};
    case 'l': return {{12, 4, 4, 4, 4, 4, 14}, 7};
    case 'm': return {{0, 0, 26, 21, 21, 21, 21}, 7};
    case 'n': return {{0, 0, 30, 17, 17, 17, 17}, 7};
    case 'o': return {{0, 0, 14, 17, 17, 17, 14}, 7};
    case 'p': return {{0, 0, 30, 17, 17, 30, 16, 16}, 8};
    case 'q': return {{0, 0, 15, 17, 17, 15, 1, 1}, 8};
    case 'r': return {{0, 0, 22, 25, 16, 16, 16}, 7};
    case 's': return {{0, 0, 15, 16, 14, 1, 30}, 7};
    case 't': return {{8, 8, 30, 8, 8, 8, 6}, 7};
    case 'u': return {{0, 0, 17, 17, 17, 17, 15}, 7};
    case 'v': return {{0, 0, 17, 17, 17, 10, 4}, 7};
    case 'w': return {{0, 0, 17, 17, 21, 21, 10}, 7};
    case 'x': return {{0, 0, 17, 10, 4, 10, 17}, 7};
    case 'y': return {{0, 0, 17, 17, 17, 15, 1, 14}, 8};
    case 'z': return {{0, 0, 31, 2, 4, 8, 31}, 7};
    default: return {{31, 17, 17, 17, 17, 17, 31}, 7};  // Hollow box.
  }
}

uint32_t period(UiMode mode) {
  switch (mode) {
    case UiMode::Idle: return 80;
    case UiMode::Listen: return 18;
    case UiMode::Think: return 32;
    case UiMode::Play: return 24;
  }
  return 80;
}

}  // namespace

UiRenderer::UiRenderer() : pixels_{}, density_{} {}

void UiRenderer::clear() { std::memset(pixels_, 0, sizeof(pixels_)); }

void UiRenderer::setPixel(int x, int y, uint8_t ink) {
  if (x < 0 || x >= kUiWidth || y < 0 || y >= kUiHeight) return;
  uint8_t& byte = pixels_[(y / 8) * kUiWidth + x];
  const uint8_t mask = static_cast<uint8_t>(1u << (y % 8));
  if (ink) {
    byte |= mask;
  } else {
    byte &= static_cast<uint8_t>(~mask);
  }
}

void UiRenderer::fillRows(int yFirst, int yLast, uint8_t ink) {
  for (int y = std::max(0, yFirst); y <= std::min(kUiHeight - 1, yLast); ++y) {
    uint8_t* row = pixels_ + (y / 8) * kUiWidth;
    const uint8_t mask = static_cast<uint8_t>(1u << (y % 8));
    for (int x = 0; x < kUiWidth; ++x) {
      if (ink) {
        row[x] |= mask;
      } else {
        row[x] &= static_cast<uint8_t>(~mask);
      }
    }
  }
}

// One continuous plume. Broad, soft sections overlap along a single rising
// curl. Direct port of vapor() in design/ui/screens.html.
void UiRenderer::vapor(UiMode mode, float phase, float amp, float k) {
  const bool listen = mode == UiMode::Listen;
  const bool think = mode == UiMode::Think;
  const bool play = mode == UiMode::Play;
  const double sway = std::sin(phase);
  const double lift = 1.0 - k;
  const double fold = think ? (.5 + .5 * sway) : 0;
  const double spread =
      listen ? .81 - .32 * amp : think ? .94 : play ? 1 + .44 * amp : 1;
  const double path[20] = {32,           59, 50,           48, 88,
                           52,           66, 36,           44, 20,
                           52,           16, 71,           14, 96 - 12 * fold,
                           11,           100 - 11 * fold, 37 + 5 * fold,
                           72 - 13 * fold, 23 + 7 * fold};
  const double scale = spread * (.22 + .78 * k);
  std::memset(density_, 0, sizeof(density_));
  for (int j = 0; j < 120; ++j) {
    const double s = j / 120.0;
    const int n = j / 40;
    const double t = j / 40.0 - n;
    const double r = 1 - t;
    const double* base = path + n * 6;
    const auto coord = [&](int i) {
      return r * r * r * base[i] + 3 * r * r * t * base[i + 2] +
             3 * r * t * t * base[i + 4] + t * t * t * base[i + 6];
    };
    const double fade =
        clamp01((s - lift * .59) * 8) * clamp01((1 - s) * 4);
    if (!fade) continue;
    const double flow = std::sin(phase - s * 11);
    const double px =
        64 + scale * (coord(0) - 64 + s * (5 * sway + 3 * flow)) + lift * 9;
    const double py = coord(1) + s * (std::cos(phase) + 1.6 * flow) - lift * 7;
    const double width =
        (3 + 8 * std::pow(std::sin(kPi * s), 1.3) + flow) * (1 - .76 * lift);
    const double rx = width * 1.53 * spread;
    const double ry = width * .69;
    const double strength =
        (.55 + .105 * flow +
         (listen ? .09 + .15 * amp : play ? .12 * amp : 0)) *
        fade * (1 - .83 * lift);
    if (rx <= 0 || ry <= 0 || strength <= 0) continue;
    const int yFirst = std::max(0, iround(py - 2 * ry));
    const int yLast = std::min(kUiHeight - 1, iround(py + 2 * ry));
    const int xFirst = std::max(0, iround(px - 2 * rx));
    const int xLast = std::min(kUiWidth - 1, iround(px + 2 * rx));
    for (int y = yFirst; y <= yLast; ++y) {
      for (int x = xFirst; x <= xLast; ++x) {
        const double u = (x - px) / rx;
        const double v = (y - py) / ry + .38 * u;
        const double q = u * u + v * v;
        const float d = static_cast<float>(
            strength * fastExp(static_cast<float>(-q)) *
            (.78 + .42 * fastExp(static_cast<float>(-2.89 * q))));
        float& slot = density_[y * kUiWidth + x];
        if (d > slot) slot = d;
      }
    }
  }
  // Carry small ripples up through the volume, not across the dither screen.
  for (int y = 0; y < kUiHeight; ++y) {
    for (int x = 0; x < kUiWidth; ++x) {
      const float den = density_[y * kUiWidth + x];
      if (den == 0.0f) continue;
      const double ripple =
          std::sin(.43 * y + .18 * x + 2 * phase +
                   1.7 * std::sin(.17 * x - .23 * y + phase));
      if (den * (1 + .25 * ripple) > threshold(x, y)) setPixel(x, y, 1);
    }
  }
}

// Nebula: one cloud around a dark seam, five fixed stars, a dense fold when
// thinking, an inward pull when listening and light spreading outward on
// playback. Direct port of nebula() in design/ui/explore.html.
void UiRenderer::nebula(UiMode mode, float phase, float amp, float k) {
  if (k < .1f) {
    setPixel(68, 31, 1);  // The design's single-point contract frame.
    return;
  }
  const bool listen = mode == UiMode::Listen;
  const bool think = mode == UiMode::Think;
  const bool play = mode == UiMode::Play;
  const float sx = k * (listen   ? .76f - .29f * amp
                        : think  ? .78f
                        : play   ? 1.0f + .25f * amp
                                 : 1.0f);
  const float sy = k * (listen   ? 1.0f + .25f * amp
                        : think  ? .84f
                        : play   ? .83f + .14f * amp
                                 : 1.0f);
  const float drift = fastSin(phase);
  const float inward = listen ? 1.0f - phase / (2 * static_cast<float>(kPi))
                              : 0.0f;
  const float swell = think    ? 14.0f * fastSin(phase)
                      : listen ? 16.0f * inward
                      : play   ? 36.0f * phase / (2 * static_cast<float>(kPi))
                               : 0.0f;
  const float span = .58f + .42f * k;
  for (int y = 0; y < kUiHeight; ++y) {
    for (int x = 0; x < kUiWidth; ++x) {
      const float u = (x - 68) / sx;
      const float v = (y - 31) / sy + .34f * u;
      if (std::fabs(v) > 30.0f || std::fabs(u) > 57.0f) continue;
      const float a =
          u + 2.3f * fastSin(v * .28f + u * .073f + drift * .4f) +
          1.4f * fastSin(v * .53f - u * .22f);
      const float b =
          v + 2.6f * fastSin(u * .16f + drift * .42f) +
          1.35f * fastCos(v * .38f - u * .29f) +
          .65f * fastSin(u * .55f + v * .49f);
      const float body = .51f * bell((a + 18) / 18, (b + 5) / 10) +
                         .69f * bell((a - 6) / 18, (b + 2) / 12) +
                         .38f * bell((a - 22) / 12, (b - 6) / 9);
      const float lane = b - 2.7f - 3.3f * fastSin(.125f * a + .5f * drift);
      const float lip = bell(lane / 2.3f, 0);
      const float dust = bell((lane - 3.6f) / 3.2f, 0);
      const float focus = bell((a + 1) / (6 + 5 * amp), (b + 1) / (4 + 3 * amp));
      const float pulse = bell((std::fabs(a) - swell) / 6, 0);
      const float light = think  ? .68f * pulse
                          : listen ? .5f * pulse + .26f * amp
                          : play   ? amp * (.28f + .92f * pulse)
                                   : 0.0f;
      const float d = body * (.84f + .06f * drift + .58f * lip - .87f * dust +
                              light) +
                      (.64f + .5f * amp) * focus;
      if ((d - .065f) * span > threshold(x, y)) setPixel(x, y, 1);
    }
  }
  constexpr struct {
    int x;
    int y;
    float cut;
  } kStars[] = {{19, 26, .81f},
                {39, 12, .94f},
                {92, 48, .68f},
                {111, 35, .89f},
                {81, 8, .75f}};
  for (const auto& star : kStars) {
    if (k > star.cut) setPixel(star.x, star.y, 1);
  }
}

void UiRenderer::drawStartupBall(uint32_t tick, float fade) {
  fade = static_cast<float>(clamp01(fade));
  if (fade <= 0.0f) return;
  constexpr uint32_t kPeriod = 24;  // 2.4 s pulse at the 10 Hz frame rate.
  const float phase =
      static_cast<float>(2 * kPi * (tick % kPeriod) / kPeriod);
  const float pulse = .5f + .5f * fastSin(phase);
  // Small ball, about 4-10 pixels across; it shrinks as it fades away.
  const float radius = (2.2f + 2.8f * pulse) * (.45f + .55f * fade);
  constexpr float kCx = 63.5f;
  constexpr float kCy = 31.5f;
  const int reach = static_cast<int>(radius + 1.5f);
  for (int y = 31 - reach; y <= 32 + reach; ++y) {
    for (int x = 63 - reach; x <= 64 + reach; ++x) {
      if (x < 0 || x >= kUiWidth || y < 0 || y >= kUiHeight) continue;
      const float dx = x - kCx;
      const float dy = y - kCy;
      const float dist = std::sqrt(dx * dx + dy * dy);
      const float edge = radius - dist;
      if (edge <= -1.0f) continue;
      const float coverage = clamp01((edge + 1.0f) / 1.5f) * fade;
      if (coverage > threshold(x, y)) setPixel(x, y, 1);
    }
  }
}

void UiRenderer::drawObject(UiTheme theme, UiMode mode, uint32_t tick,
                            float amp, float reveal) {
  clear();
  amp = static_cast<float>(clamp01(amp));
  reveal = static_cast<float>(clamp01(reveal));
  if (reveal <= 0.0f) return;
  // The browser studies advance tick modulo the mode's period so phase stays
  // in [0, 2pi); Nebula's inward/playback swell depends on that range.
  const uint32_t p = period(mode);
  const float phase = static_cast<float>(2 * kPi * (tick % p) / p);
  if (theme == UiTheme::Nebula) {
    nebula(mode, phase, amp, reveal);
  } else {
    vapor(mode, phase, amp, reveal);
  }
}

UiTheme parseUiTheme(const char* value) {
  if (!value) return kDefaultUiTheme;
  auto equalsIgnoreCase = [](const char* a, const char* b) {
    while (*a && *b) {
      const char ca = *a >= 'A' && *a <= 'Z' ? *a + ('a' - 'A') : *a;
      const char cb = *b >= 'A' && *b <= 'Z' ? *b + ('a' - 'A') : *b;
      if (ca != cb) return false;
      ++a;
      ++b;
    }
    return *a == *b;
  };
  if (equalsIgnoreCase(value, "vapor")) return UiTheme::Vapor;
  return kDefaultUiTheme;
}

void UiRenderer::type(const std::string& str, int y, int x, int size,
                      uint8_t ink) {
  // All rendered text passes through the UTF-8 -> ASCII fold, so callers
  // cannot accidentally drop typographic punctuation or accented letters.
  const std::string display = normalizeUtf8(str);
  if (x < 0) {
    // ceil((W - (6*len - 1)*size) / 2), matching the design's centering.
    const int margin =
        kUiWidth - (6 * static_cast<int>(display.size()) - 1) * size;
    x = margin >= 0 ? (margin + 1) / 2 : margin / 2;
  }
  for (const char c : display) {
    // Control bytes are skipped rather than drawn as placeholder boxes.
    if (static_cast<unsigned char>(c) < 0x20 ||
        static_cast<unsigned char>(c) >= 0x7f) {
      x += 6 * size;
      continue;
    }
    const Glyph glyph = glyphFor(c);
    for (int row = 0; row < glyph.count; ++row) {
      for (int col = 0; col < 5; ++col) {
        if (!(glyph.rows[row] & (16 >> col))) continue;
        for (int dy = 0; dy < size; ++dy) {
          for (int dx = 0; dx < size; ++dx) {
            setPixel(x + col * size + dx, y + row * size + dy, ink);
          }
        }
      }
    }
    x += 6 * size;
  }
}

void UiRenderer::drawMessage(const std::vector<std::string>& lines,
                             const char* page) {
  clear();
  if (page && *page) {
    constexpr int kPageRightMargin = 6;
    for (std::size_t n = 0; n < lines.size(); ++n) {
      const std::string line = normalizeUtf8(lines[n]);
      const int width = 6 * static_cast<int>(line.size()) - 1;
      // Start at the design's x=6 when it fits; nudge left only if a caller
      // passes a 21-glyph line so its last glyph is never clipped at x=128.
      const int x = std::min(6, std::max(0, kUiWidth - width));
      type(line, 13 + 13 * static_cast<int>(n), x, 1, 1);
    }
    const std::string indicator = normalizeUtf8(page);
    const int width = 6 * static_cast<int>(indicator.size()) - 1;
    const int x = std::max(0, kUiWidth - kPageRightMargin - width);
    type(indicator, 51, x, 1, 1);
  } else {
    const bool singleShort =
        lines.size() == 1 && normalizeUtf8(lines[0]).size() <= 10;
    if (singleShort) {
      type(lines[0], 24, -1, 2, 1);
    } else {
      const int top = 28 - 7 * (static_cast<int>(lines.size()) - 1);
      for (std::size_t n = 0; n < lines.size(); ++n) {
        type(lines[n], top + 14 * static_cast<int>(n), -1, 1, 1);
      }
    }
  }
}

void UiRenderer::drawText(const std::string& text, std::size_t maxLines) {
  clear();
  drawMessage(wrapLines(text, maxLines));
}

void UiRenderer::drawList(const std::string& header,
                          const std::vector<std::string>& rows,
                          std::size_t selected, std::size_t scroll) {
  clear();
  type(header, 4, 6, 1, 1);
  constexpr std::size_t kVisibleRows = 3;  // Design layout: 20 + 14n at 64px.
  for (std::size_t n = 0; n < kVisibleRows && scroll + n < rows.size(); ++n) {
    const int y = 20 + 14 * static_cast<int>(n);
    const bool isSelected = scroll + n == selected;
    if (isSelected) fillRows(y - 3, y + 9, 1);
    type(rows[scroll + n], y, 6, 1, isSelected ? 0 : 1);
  }
}

// Word-wrap with the old OLED layer's guarantees: words wider than a line
// split character-wise, '\n' forces a break, and content beyond maxLines is
// never dropped silently — the last line ends with "..." instead. Text is
// folded to the ASCII font first; maxChars defaults to 21 for the centered
// layout (6px cells, 21*6-1 = 125 <= 128) and paged replies use 20.
std::vector<std::string> UiRenderer::wrapLines(const std::string& text,
                                               std::size_t maxLines,
                                               std::size_t maxChars) {
  const std::size_t kMaxChars = std::max<std::size_t>(4, maxChars);
  const std::string normalized = normalizeUtf8(text);
  std::vector<std::string> lines;
  if (!maxLines) return lines;
  bool truncated = false;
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
    std::size_t start = 0;
    while (!done && start < word.size()) {
      const std::size_t take = std::min(kMaxChars, word.size() - start);
      line = word.substr(start, take);
      start += take;
      if (start < word.size()) pushLine();
    }
  };

  auto addWord = [&](const std::string& word) {
    if (done || word.empty()) return;
    if (word.size() > kMaxChars) {
      if (!line.empty()) pushLine();
      if (!done) charSplit(word);
      return;
    }
    if (line.empty()) {
      line = word;
      return;
    }
    if (line.size() + 1 + word.size() <= kMaxChars) {
      line += ' ';
      line += word;
    } else {
      pushLine();
      if (!done) line = word;
    }
  };

  std::string word;
  for (const char c : normalized) {
    if (done) break;
    const unsigned char byte = static_cast<unsigned char>(c);
    if (c == '\n') {
      addWord(word);
      word.clear();
      if (!done) pushLine();  // Hard line break.
    } else if (c == ' ' || c == '\t' || c == '\r' || byte < 0x20 ||
               byte >= 0x7f) {
      // Whitespace and any remaining control bytes separate words.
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

  if (truncated && !lines.empty()) {
    std::string& last = lines.back();
    while (!last.empty() && last.back() == ' ') last.pop_back();
    while (last.size() + 3 > kMaxChars) last.pop_back();
    last += "...";
  }
  return lines;
}

UiMessage classifyOutput(const std::string& output) {
  UiMessage message;
  constexpr char kReplyPrefix[] = "Reply:\n";
  constexpr std::size_t kReplyPrefixLen = sizeof(kReplyPrefix) - 1;
  if (output.compare(0, kReplyPrefixLen, kReplyPrefix) == 0) {
    std::string body = output.substr(kReplyPrefixLen);
    while (!body.empty() && (body.back() == '\n' || body.back() == '\r')) {
      body.pop_back();
    }
    if (body.size() <= 10 && body.find('\n') == std::string::npos) {
      message.lines = {body};  // Short single line: drawn at double size.
    } else {
      message.wrap = true;
      message.text = body;
    }
    return message;
  }
  // The plain "Not sent.\n" is the connectivity/offline outcome from the
  // session and STT paths. Detailed "Not sent. <reason>" lines wrap as text
  // so the reason (configuration, invalid input) is not replaced by the
  // generic connection hint.
  if (output == "Not sent.\n" || output == "Not sent.") {
    message.lines = {"Not sent", "Check connection"};
    return message;
  }
  if (output.compare(0, 16, "Delivery unknown") == 0) {
    message.lines = {"Delivery unknown", "Check before", "repeating"};
    return message;
  }
  if (output.compare(0, 16, "Request timed out") == 0) {
    message.lines = {"Request timed out", "Check agent"};
    return message;
  }
  if (output.compare(0, 15, "Approval needed") == 0) {
    message.lines = {"Approval needed", "Check agent"};
    return message;
  }
  if (output.compare(0, 14, "Request failed") == 0) {
    const std::string marker = "HTTP ";
    const std::size_t at = output.find(marker);
    std::string detail = "No resend";
    if (at != std::string::npos) {
      const std::size_t begin = at + marker.size();
      std::size_t end = begin;
      while (end < output.size() && output[end] >= '0' && output[end] <= '9') {
        ++end;
      }
      if (end > begin) detail = "HTTP " + output.substr(begin, end - begin);
    }
    message.lines = {"Request failed", detail};
    return message;
  }
  if (output.compare(0, 13, "Invalid reply") == 0) {
    message.lines = {"Invalid reply", "No resend"};
    return message;
  }
  if (output.compare(0, 10, "Cancelled.") == 0) {
    message.lines = {"Discarded", "Not sent"};
    return message;
  }
  message.wrap = true;
  message.text = output;
  return message;
}

}  // namespace kaia
