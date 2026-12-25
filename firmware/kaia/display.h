#pragma once

#include <string>
#include <vector>

#include <U8g2lib.h>

#include "ui.h"

namespace kaia {

// 2.42" 128x64 SSD1309 OLED on 4-wire SPI (the 7-pin header order matches
// the earlier Inland 1.3" SH1106 panel), rendering the kaia designs
// (design/ui/screens.html and design/ui/explore.html) through UiRenderer
// frames. Software SPI is deliberate: GPIO19 is the Talk button, so the
// hardware SPI constructor (default MISO on GPIO19) must not be used.
//
// Object screens and the startup ball animate: the show* methods render and
// push one frame immediately, then tick() advances the pose at 10 Hz. After
// startup completes, the ball cross-fades into the idle animation for the
// selected theme. Text screens and lists are static pure black; tick()
// leaves them alone. Paused playback freezes the Play pose at zero level.
class OledDisplay {
 public:
  OledDisplay();

  // Selects the object atmosphere (Nebula default, or Vapor). Call before
  // showing an object screen; an active object is redrawn immediately.
  void setTheme(UiTheme theme);

  // Powers the panel. Returns u8g2's begin status.
  bool begin();

  // Startup: a small pulsing ball shown from power-on through connection
  // and time sync.
  void showStartup();
  // Startup is complete: slowly cross-fade the ball into the idle object
  // animation for the selected theme (about two seconds).
  void finishStartup();
  // The think object: sending, transcribing and thinking share this pose.
  void showThinking();
  // Ready/home: the full idle plume.
  void showIdle();
  // Recording/listening: the gathered plume. amp is the mic level 0..1.
  void showListening(float amp);
  // Updates the listen level without restarting the animation; the next
  // tick() frame picks it up.
  void setListenAmp(float amp);
  // Playback pose: the same object fans with audio level 0..1.
  void showPlayback(float amp);
  // Updates the playback level without restarting the animation.
  void setPlaybackAmp(float amp);
  // Paused playback: holds the Play pose at zero level, animation frozen.
  void showPaused();

  // Vapor text screen from explicit centered lines (single line of at most
  // 10 characters renders double size). Optional page indicator ("1/2")
  // uses the left-aligned paged layout.
  void showMessage(const std::vector<std::string>& lines,
                   const char* page = nullptr);
  // Pure-black list screen (header + up to 3 rows, selected row inverted).
  void showList(const std::string& header,
                const std::vector<std::string>& rows, std::size_t selected,
                std::size_t scroll = 0);
  // Arbitrary text, word-wrapped with an ellipsis instead of silent
  // truncation.
  void showText(const std::string& text);
  // Renders a serial outcome string ("Reply:\n...", "Not sent...",
  // "Delivery unknown...", "Cancelled." or any other message) as its Vapor
  // screen. See classifyOutput in ui.h.
  void showResult(const std::string& output);
  // Blank black frame.
  void off();

  // Advances an active object animation. Rate-limited to 10 Hz by millis();
  // safe to call from wait loops. Frames are skipped, never queued, when
  // calls come slower than 10 Hz, so a busy main loop only costs motion
  // smoothness. Inert on text screens and paused playback.
  void tick();

 private:
  enum class Anim { None, Object, Startup, FadeIn };
  void showObject(UiMode mode, float amp, float reveal);
  void beginTextScreen();
  void beginObjectScreen();
  void drawFadeIn(unsigned long now);
  void pushFrame();  // memcpy the UI frame into u8g2 and send it.

  U8G2_SSD1309_128X64_NONAME0_F_4W_SW_SPI u8g2_;
  UiRenderer ui_;

  // Active animation; objectActive_ is true only while Anim::Object.
  UiTheme theme_ = kDefaultUiTheme;
  Anim anim_ = Anim::None;
  bool objectActive_ = false;
  bool textVisible_ = false;  // Last screen shown was a text/list screen.
  bool frozen_ = false;
  UiMode mode_ = UiMode::Idle;
  float amp_ = 0.0f;
  float reveal_ = 1.0f;
  uint32_t tick_ = 0;
  unsigned long lastFrameMs_ = 0;
  unsigned long fadeStartedMs_ = 0;
};

}  // namespace kaia
