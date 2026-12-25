// Host preview generator: renders representative Nebula and Vapor screens to
// PPM images so reviewers can inspect the actual firmware renderer output.
#include "ui.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

void writePpm(const kaia::UiRenderer& ui, const std::string& path) {
  FILE* file = std::fopen(path.c_str(), "wb");
  if (!file) {
    std::perror(path.c_str());
    std::exit(1);
  }
  std::fprintf(file, "P6\n%d %d\n255\n", kaia::kUiWidth, kaia::kUiHeight);
  const uint8_t* buffer = ui.buffer();
  for (int y = 0; y < kaia::kUiHeight; ++y) {
    for (int x = 0; x < kaia::kUiWidth; ++x) {
      const uint8_t bit = (buffer[(y / 8) * kaia::kUiWidth + x] >> (y % 8)) & 1;
      const uint8_t pixel[3] = {0, 0, 0};
      const uint8_t ink[3] = {20, 140, 255};
      std::fwrite(bit ? ink : pixel, 1, 3, file);
    }
  }
  std::fclose(file);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    std::fprintf(stderr, "usage: %s <output-dir>\n", argv[0]);
    return 2;
  }
  const std::string dir = argv[1];
  kaia::UiRenderer ui;

  auto object = [&](kaia::UiTheme theme, const std::string& name,
                    kaia::UiMode mode, uint32_t tick, float amp, float reveal) {
    ui.drawObject(theme, mode, tick, amp, reveal);
    writePpm(ui, dir + "/" + name + ".ppm");
  };
  auto message = [&](const char* name, const std::vector<std::string>& lines) {
    ui.drawMessage(lines);
    writePpm(ui, dir + "/" + name + ".ppm");
  };
  auto page = [&](const char* name, const std::vector<std::string>& lines,
                  const char* indicator) {
    ui.drawMessage(lines, indicator);
    writePpm(ui, dir + "/" + name + ".ppm");
  };
  auto list = [&](const char* name, const std::string& header,
                  const std::vector<std::string>& rows, std::size_t selected,
                  std::size_t scroll = 0) {
    ui.drawList(header, rows, selected, scroll);
    writePpm(ui, dir + "/" + name + ".ppm");
  };
  auto result = [&](const char* name, const std::string& output) {
    const kaia::UiMessage m = kaia::classifyOutput(output);
    if (m.wrap) {
      ui.drawText(m.text);
    } else {
      ui.drawMessage(m.lines);
    }
    writePpm(ui, dir + "/" + name + ".ppm");
  };

  struct Theme {
    kaia::UiTheme value;
    const char* prefix;
  };
  const Theme themes[] = {{kaia::UiTheme::Nebula, "nebula-"},
                          {kaia::UiTheme::Vapor, "vapor-"}};
  for (const Theme& theme : themes) {
    const std::string p = theme.prefix;
    // Time-based startup-to-idle cross-fade: 2 s / 20 frames total, sampled
    // at 0.5 s, 1.0 s and 1.5 s with smoothStep blend.
    for (const int frames : {5, 10, 15}) {
      const float progress = frames / 20.0f;
      const float blend = progress * progress * (3.0f - 2.0f * progress);
      ui.drawObject(theme.value, kaia::UiMode::Idle,
                    static_cast<uint32_t>(frames), 0.0f, blend);
      ui.drawStartupBall(static_cast<uint32_t>(frames), 1.0f - blend);
      writePpm(ui, dir + "/" + p + "fade-" +
                        std::to_string(static_cast<int>(progress * 100)) +
                        ".ppm");
    }

    // Boot / emerge strip (design steps including the Nebula point frame).
    object(theme.value, p + "boot-dark", kaia::UiMode::Idle, 0, 0.0f, 0.0f);
    object(theme.value, p + "boot-08", kaia::UiMode::Idle, 0, 0.0f, 0.08f);
    object(theme.value, p + "boot-28", kaia::UiMode::Idle, 0, 0.0f, 0.28f);
    object(theme.value, p + "boot-55", kaia::UiMode::Idle, 0, 0.0f, 0.55f);
    object(theme.value, p + "boot-82", kaia::UiMode::Idle, 0, 0.0f, 0.82f);
    object(theme.value, p + "boot-idle", kaia::UiMode::Idle, 0, 0.0f, 1.0f);

    // Network, talk and playback object poses.
    object(theme.value, p + "wifi-connecting", kaia::UiMode::Think, 22, 0.0f,
           1.0f);
    object(theme.value, p + "ntp-sync", kaia::UiMode::Think, 0, 0.0f, 1.0f);
    object(theme.value, p + "home", kaia::UiMode::Idle, 14, 0.0f, 1.0f);
    object(theme.value, p + "listening", kaia::UiMode::Listen, 2, 0.7f, 1.0f);
    object(theme.value, p + "sending", kaia::UiMode::Think, 24, 0.0f, 1.0f);
    object(theme.value, p + "transcribing", kaia::UiMode::Think, 28, 0.0f,
           1.0f);
    object(theme.value, p + "thinking", kaia::UiMode::Think, 8, 0.0f, 1.0f);
    object(theme.value, p + "playing", kaia::UiMode::Play, 3, 0.8f, 1.0f);
    object(theme.value, p + "paused", kaia::UiMode::Play, 3, 0.0f, 1.0f);
  }

  // Startup pulsing ball (shared by both themes).
  const struct {
    const char* name;
    uint32_t tick;
    float fade;
  } balls[] = {{"startup-ball-0", 0, 1.0f},
               {"startup-ball-6", 6, 1.0f},
               {"startup-ball-18", 18, 1.0f},
               {"startup-ball-fade-50", 6, 0.5f}};
  for (const auto& ball : balls) {
    ui.clear();
    ui.drawStartupBall(ball.tick, ball.fade);
    writePpm(ui, dir + "/" + ball.name + ".ppm");
  }

  // Text states: identical in both themes, pure black with blue type.
  result("text-reply-short", "Reply:\nLights off\n");
  result("text-reply-long",
         "Reply:\nAll set. The lights are off downstairs. You can turn them "
         "back on any time.\n");
  result("text-not-sent", "Not sent.\n");
  result("text-delivery-unknown",
         "Delivery unknown. Check agent before repeating.\n");
  result("text-discarded", "Cancelled.\n");
  result("text-wifi-failed", "Wi-Fi failed\nCheck network");
  result("text-wifi-lost", "Wi-Fi lost\nCheck status");
  message("text-staged-prompt",
          {"Hold Talk", "Release to send", "Previous cancels"});
  message("text-invalid-config",
          {"Configure secrets.h", "Wi-Fi disabled."});

  // v0.1 text screens: pure black, minimal labels, no overlays.
  message("text-locked", {"Locked", "Unlock to talk"});
  message("text-approval", {"Approval needed", "Check agent"});
  message("text-volume", {"Volume 3/5", "Previous -  Next +", "Talk to confirm"});
  message("text-headline", {"All set"});
  message("text-audio-off", {"Audio off", "Set ttsHost"});
  page("text-reading-1", {"All set. The lights", "are off downstairs."}, "1/2");
  page("text-reading-2", {"You can turn them", "back on any time."}, "2/2");

  // Menus, settings and conversation browsing.
  list("menu-main", "Menu", {"Conversations", "Settings", "Status", "Back"}, 0);
  list("menu-settings-selected", "Menu",
       {"Conversations", "Settings", "Status", "Back"}, 1);
  list("list-settings", "Settings",
       {"Volume", "Conversation timeout", "Talk Lock", "About", "Back"}, 0);
  list("list-conversations", "Conversations",
       {"Home", "Garden", "New chat", "Back"}, 0);
  list("list-conversations-scrolled", "Conversations",
       {"Garden", "New chat", "Back"}, 1);
  list("list-talk-lock", "Talk Lock", {"Physical switch", "Unlocked", "Back"},
       2);
  list("list-timeout", "New chat after",
       {"5 minutes", "15 minutes", "1 hour", "Back"}, 1);
  list("list-about", "About", {"Firmware v0.1", "Back"}, 1);
  list("list-status", "Status",
       {"Wi-Fi connected", "Agent ready", "Chat Garden", "Back"}, 0);

  ui.clear();
  writePpm(ui, dir + "/text-off.ppm");
  return 0;
}
