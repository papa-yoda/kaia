#include "menu.h"

#include <algorithm>

#include "conversation.h"

namespace kaia {
namespace {
constexpr std::size_t kMaxRowChars = 21;
}

std::size_t MenuState::timeoutIndex(int minutes) {
  if (minutes <= 5) return 0;
  if (minutes <= 15) return 1;
  return 2;
}

std::string MenuState::fitRow(const std::string& text) {
  if (text.size() <= kMaxRowChars) return text;
  return text.substr(0, kMaxRowChars - 3) + "...";
}

std::string MenuState::headerFor(MenuScreen screen) {
  switch (screen) {
    case MenuScreen::Main: return "Menu";
    case MenuScreen::Conversations: return "Conversations";
    case MenuScreen::Settings: return "Settings";
    case MenuScreen::Volume: return "Volume";
    case MenuScreen::Timeout: return "New chat after";
    case MenuScreen::TalkLock: return "Talk Lock";
    case MenuScreen::About: return "About";
    case MenuScreen::Status: return "Status";
    case MenuScreen::None: break;
  }
  return "";
}

std::vector<std::string> MenuState::rowsFor(MenuScreen screen,
                                            const MenuContext& ctx) const {
  std::vector<std::string> rows;
  switch (screen) {
    case MenuScreen::Main:
      rows = {"Conversations", "Settings", "Status", "Back"};
      break;
    case MenuScreen::Conversations:
      for (const auto& name : ctx.conversations) rows.push_back(fitRow(name));
      rows.push_back("New chat");
      rows.push_back("Back");
      break;
    case MenuScreen::Settings:
      rows = {"Volume", "Conversation timeout", "Talk Lock", "About", "Back"};
      break;
    case MenuScreen::Volume:
      break;
    case MenuScreen::Timeout:
      rows = {"5 minutes", "15 minutes", "1 hour", "Back"};
      break;
    case MenuScreen::TalkLock:
      rows = {"Physical switch", ctx.locked ? "Locked" : "Unlocked", "Back"};
      break;
    case MenuScreen::About:
      rows = {"Firmware v0.1", "Back"};
      break;
    case MenuScreen::Status:
      rows = {ctx.wifiConnected ? "Wi-Fi connected" : "Wi-Fi off",
              ctx.agentReady ? "Agent ready" : "Agent offline",
              fitRow("Chat " + ctx.activeName), "Back"};
      break;
    case MenuScreen::None:
      break;
  }
  return rows;
}

void MenuState::keepVisible(std::size_t rowCount, std::size_t& selected,
                            std::size_t& scroll) {
  if (rowCount == 0) {
    selected = 0;
    scroll = 0;
    return;
  }
  if (selected >= rowCount) selected = rowCount - 1;
  if (selected < scroll) scroll = selected;
  if (selected >= scroll + kVisibleRows) {
    scroll = selected - kVisibleRows + 1;
  }
  const std::size_t maxScroll =
      rowCount > kVisibleRows ? rowCount - kVisibleRows : 0;
  if (scroll > maxScroll) scroll = maxScroll;
}

void MenuState::open(const MenuContext& ctx) {
  (void)ctx;
  screen_ = MenuScreen::Main;
  selected_ = 0;
  scroll_ = 0;
}

void MenuState::close() {
  screen_ = MenuScreen::None;
  selected_ = 0;
  scroll_ = 0;
}

MenuAction MenuState::previous(MenuContext& ctx) {
  MenuAction action;
  if (screen_ == MenuScreen::None) return action;
  if (screen_ == MenuScreen::Volume) {
    const int before = ctx.volume;
    ctx.volume = std::max(0, ctx.volume - 1);
    if (ctx.volume != before) action.command = MenuCommand::VolumeChanged;
    return action;
  }
  const std::size_t count = rowsFor(screen_, ctx).size();
  if (count == 0) return action;
  keepVisible(count, selected_, scroll_);
  if (selected_ > 0) --selected_;
  keepVisible(count, selected_, scroll_);
  return action;
}

MenuAction MenuState::next(MenuContext& ctx) {
  MenuAction action;
  if (screen_ == MenuScreen::None) return action;
  if (screen_ == MenuScreen::Volume) {
    const int before = ctx.volume;
    ctx.volume = std::min(kMaxVolume, ctx.volume + 1);
    if (ctx.volume != before) action.command = MenuCommand::VolumeChanged;
    return action;
  }
  const std::size_t count = rowsFor(screen_, ctx).size();
  if (count == 0) return action;
  keepVisible(count, selected_, scroll_);
  if (selected_ + 1 < count) ++selected_;
  keepVisible(count, selected_, scroll_);
  return action;
}

MenuAction MenuState::select(MenuContext& ctx) {
  MenuAction action;
  if (screen_ == MenuScreen::None) return action;
  if (screen_ == MenuScreen::Volume) {
    screen_ = MenuScreen::Settings;
    selected_ = 0;
    scroll_ = 0;
    action.command = MenuCommand::VolumeConfirmed;
    return action;
  }
  const std::size_t count = rowsFor(screen_, ctx).size();
  keepVisible(count, selected_, scroll_);
  switch (screen_) {
    case MenuScreen::Main:
      if (selected_ == 0) {
        screen_ = MenuScreen::Conversations;
        selected_ = ctx.activeConversation < ctx.conversations.size()
                        ? ctx.activeConversation
                        : 0;
        scroll_ = 0;
        keepVisible(rowsFor(screen_, ctx).size(), selected_, scroll_);
      } else if (selected_ == 1) {
        screen_ = MenuScreen::Settings;
        selected_ = 0;
        scroll_ = 0;
      } else if (selected_ == 2) {
        screen_ = MenuScreen::Status;
        selected_ = 0;
        scroll_ = 0;
      } else {
        close();
        action.command = MenuCommand::Close;
      }
      break;
    case MenuScreen::Conversations:
      if (selected_ < ctx.conversations.size()) {
        action.command = MenuCommand::ReopenConversation;
        action.index = selected_;
        close();
      } else if (selected_ == ctx.conversations.size()) {
        action.command = MenuCommand::NewConversation;
        close();
      } else {
        screen_ = MenuScreen::Main;
        selected_ = 0;
        scroll_ = 0;
      }
      break;
    case MenuScreen::Settings:
      if (selected_ == 0) {
        screen_ = MenuScreen::Volume;
        selected_ = 0;
        scroll_ = 0;
      } else if (selected_ == 1) {
        screen_ = MenuScreen::Timeout;
        selected_ = timeoutIndex(ctx.timeoutMinutes);
        scroll_ = 0;
      } else if (selected_ == 2) {
        screen_ = MenuScreen::TalkLock;
        selected_ = 2;  // Design shows Back selected on the status screen.
        scroll_ = 0;
      } else if (selected_ == 3) {
        screen_ = MenuScreen::About;
        selected_ = 1;
        scroll_ = 0;
      } else {
        screen_ = MenuScreen::Main;
        selected_ = 1;  // Return to Settings row.
        scroll_ = 0;
      }
      break;
    case MenuScreen::Timeout:
      if (selected_ < 3) {
        static constexpr int kTimeoutMinutes[] = {5, 15, 60};
        ctx.timeoutMinutes = kTimeoutMinutes[selected_];
        action.command = MenuCommand::TimeoutChanged;
        screen_ = MenuScreen::Settings;
        selected_ = 1;
        scroll_ = 0;
      } else {
        screen_ = MenuScreen::Settings;
        selected_ = 1;
        scroll_ = 0;
      }
      break;
    case MenuScreen::TalkLock:
      if (selected_ == 2) {
        screen_ = MenuScreen::Settings;
        selected_ = 2;
        scroll_ = 0;
      }
      break;
    case MenuScreen::About:
      if (selected_ == 1) {
        screen_ = MenuScreen::Settings;
        selected_ = 3;
        scroll_ = 0;
      }
      break;
    case MenuScreen::Status:
      if (selected_ == 3) {
        screen_ = MenuScreen::Main;
        selected_ = 2;
        scroll_ = 0;
      }
      break;
    case MenuScreen::Volume:
    case MenuScreen::None:
      break;
  }
  return action;
}

MenuView MenuState::view(const MenuContext& ctx) const {
  MenuView out;
  out.screen = screen_;
  out.header = headerFor(screen_);
  if (screen_ == MenuScreen::None) return out;
  if (screen_ == MenuScreen::Volume) {
    out.textScreen = true;
    out.messageLines = {"Volume " + std::to_string(ctx.volume) + "/5",
                        "Previous -  Next +", "Talk to confirm"};
    return out;
  }
  out.rows = rowsFor(screen_, ctx);
  out.selected = selected_;
  out.scroll = scroll_;
  keepVisible(out.rows.size(), out.selected, out.scroll);
  return out;
}

}  // namespace kaia
