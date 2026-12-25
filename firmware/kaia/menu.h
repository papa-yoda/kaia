#pragma once

// Pure menu/navigation state machine: main menu, recent
// conversations, settings, volume adjustment, conversation timeout,
// Talk Lock status, About and Status. The device turns MenuView into the
// existing drawList/drawMessage screens and applies MenuAction results.

#include <cstddef>
#include <string>
#include <vector>

namespace kaia {

enum class MenuScreen {
  None,
  Main,
  Conversations,
  Settings,
  Volume,
  Timeout,
  TalkLock,
  About,
  Status,
};

enum class MenuCommand {
  None,
  Close,
  ReopenConversation,
  NewConversation,
  VolumeChanged,
  VolumeConfirmed,
  TimeoutChanged,
};

struct MenuAction {
  MenuCommand command = MenuCommand::None;
  std::size_t index = 0;  // Conversation index for ReopenConversation.
};

struct MenuContext {
  std::vector<std::string> conversations;  // Names, newest first.
  std::size_t activeConversation = 0;      // kNoConversation if none.
  std::string activeName = "New chat";
  int volume = 3;             // 0..5
  int timeoutMinutes = 15;    // 5, 15 or 60
  bool locked = false;
  bool wifiConnected = false;
  bool agentReady = false;
};

struct MenuView {
  MenuScreen screen = MenuScreen::None;
  bool textScreen = false;  // Volume uses drawMessage, not drawList.
  std::string header;
  std::vector<std::string> rows;
  std::size_t selected = 0;
  std::size_t scroll = 0;
  std::vector<std::string> messageLines;
};

class MenuState {
 public:
  static constexpr int kMaxVolume = 5;
  static constexpr std::size_t kVisibleRows = 3;

  bool active() const { return screen_ != MenuScreen::None; }
  MenuScreen screen() const { return screen_; }

  // Opens at the main menu with the first row highlighted.
  void open(const MenuContext& ctx);
  void close();

  // Previous/Next move the highlight, or adjust volume on the Volume screen.
  MenuAction previous(MenuContext& ctx);
  MenuAction next(MenuContext& ctx);

  // Talk selects the highlighted row without recording. Volume confirms and
  // returns to Settings; sub-screens return to their parent; Back closes only
  // from the main menu.
  MenuAction select(MenuContext& ctx);

  MenuView view(const MenuContext& ctx) const;

  // Timeout screen option helper: 5 -> 0, 15 -> 1, 60 -> 2.
  static std::size_t timeoutIndex(int minutes);

 private:
  std::vector<std::string> rowsFor(MenuScreen screen,
                                   const MenuContext& ctx) const;
  static std::string headerFor(MenuScreen screen);
  static void keepVisible(std::size_t rowCount, std::size_t& selected,
                          std::size_t& scroll);
  static std::string fitRow(const std::string& text);

  MenuScreen screen_ = MenuScreen::None;
  std::size_t selected_ = 0;
  std::size_t scroll_ = 0;
};

}  // namespace kaia
