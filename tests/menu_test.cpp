#include "conversation.h"
#include "menu.h"

#include <cstdlib>
#include <iostream>

#define CHECK(expression)                                                     \
  do {                                                                        \
    if (!(expression)) {                                                      \
      std::cerr << __LINE__ << ": CHECK failed: " #expression << '\n';        \
      std::exit(1);                                                           \
    }                                                                         \
  } while (false)

kaia::MenuContext context() {
  kaia::MenuContext ctx;
  ctx.conversations = {"Home", "Garden"};
  ctx.activeConversation = 1;
  ctx.activeName = "Garden";
  ctx.volume = 3;
  ctx.timeoutMinutes = 15;
  ctx.locked = false;
  ctx.wifiConnected = true;
  ctx.agentReady = true;
  return ctx;
}

void mainMenu() {
  kaia::MenuContext ctx = context();
  kaia::MenuState menu;
  CHECK(!menu.active());
  CHECK(menu.view(ctx).screen == kaia::MenuScreen::None);
  menu.open(ctx);
  CHECK(menu.active());
  kaia::MenuView view = menu.view(ctx);
  CHECK(view.screen == kaia::MenuScreen::Main);
  CHECK(view.header == "Menu");
  CHECK(view.rows.size() == 4);
  CHECK(view.rows[0] == "Conversations" && view.rows[1] == "Settings");
  CHECK(view.rows[2] == "Status" && view.rows[3] == "Back");
  CHECK(view.selected == 0 && view.scroll == 0);

  // Previous/Next move the highlight and clamp at the ends.
  CHECK(menu.previous(ctx).command == kaia::MenuCommand::None);
  CHECK(menu.view(ctx).selected == 0);
  CHECK(menu.next(ctx).command == kaia::MenuCommand::None);
  CHECK(menu.view(ctx).selected == 1);
  menu.next(ctx);
  menu.next(ctx);
  CHECK(menu.view(ctx).selected == 3);
  CHECK(menu.view(ctx).scroll == 1);  // 4 rows, 3 visible -> scroll 1.
  menu.next(ctx);
  CHECK(menu.view(ctx).selected == 3);

  // Back on the main menu closes it.
  const kaia::MenuAction closed = menu.select(ctx);
  CHECK(closed.command == kaia::MenuCommand::Close);
  CHECK(!menu.active());
  std::cout << "PASS main menu: rows, clamp, scroll, Back closes\n";
}

void conversations() {
  kaia::MenuContext ctx = context();
  kaia::MenuState menu;
  menu.open(ctx);
  menu.select(ctx);  // Conversations
  kaia::MenuView view = menu.view(ctx);
  CHECK(view.screen == kaia::MenuScreen::Conversations);
  CHECK(view.header == "Conversations");
  CHECK(view.rows.size() == 4);
  CHECK(view.rows[0] == "Home" && view.rows[1] == "Garden");
  CHECK(view.rows[2] == "New chat" && view.rows[3] == "Back");
  CHECK(view.selected == 1);  // Active conversation preselected by name.

  const kaia::MenuAction reopen = menu.select(ctx);
  CHECK(reopen.command == kaia::MenuCommand::ReopenConversation);
  CHECK(reopen.index == 1);
  CHECK(!menu.active());

  // New chat action.
  ctx.activeConversation = kaia::kNoConversation;
  menu.open(ctx);
  menu.select(ctx);
  menu.next(ctx);
  menu.next(ctx);
  CHECK(menu.view(ctx).rows[menu.view(ctx).selected] == "New chat");
  const kaia::MenuAction fresh = menu.select(ctx);
  CHECK(fresh.command == kaia::MenuCommand::NewConversation);
  CHECK(!menu.active());

  // Back returns to Main.
  menu.open(ctx);
  menu.select(ctx);
  menu.next(ctx);
  menu.next(ctx);
  menu.next(ctx);
  CHECK(menu.view(ctx).rows[menu.view(ctx).selected] == "Back");
  CHECK(menu.select(ctx).command == kaia::MenuCommand::None);
  CHECK(menu.view(ctx).screen == kaia::MenuScreen::Main);
  std::cout << "PASS conversations menu: active preselection, reopen index, New chat, Back\n";
}

void settingsAndSubscreens() {
  kaia::MenuContext ctx = context();
  kaia::MenuState menu;
  menu.open(ctx);
  menu.next(ctx);
  menu.select(ctx);  // Settings
  kaia::MenuView view = menu.view(ctx);
  CHECK(view.screen == kaia::MenuScreen::Settings);
  CHECK(view.header == "Settings");
  CHECK(view.rows.size() == 5);
  CHECK(view.rows[0] == "Volume");
  CHECK(view.rows[1] == "Conversation timeout");
  CHECK(view.rows[2] == "Talk Lock");
  CHECK(view.rows[3] == "About");
  CHECK(view.rows[4] == "Back");

  // Volume screen: text layout, Previous/Next clamp 0..5 and emit changes.
  menu.select(ctx);
  view = menu.view(ctx);
  CHECK(view.screen == kaia::MenuScreen::Volume);
  CHECK(view.textScreen);
  CHECK(view.messageLines.size() == 3);
  CHECK(view.messageLines[0] == "Volume 3/5");
  CHECK(view.messageLines[1] == "Previous -  Next +");
  CHECK(view.messageLines[2] == "Talk to confirm");
  CHECK(menu.next(ctx).command == kaia::MenuCommand::VolumeChanged);
  CHECK(ctx.volume == 4);
  CHECK(menu.next(ctx).command == kaia::MenuCommand::VolumeChanged);
  CHECK(ctx.volume == 5);
  CHECK(menu.next(ctx).command == kaia::MenuCommand::None);
  CHECK(ctx.volume == 5);
  CHECK(menu.previous(ctx).command == kaia::MenuCommand::VolumeChanged);
  CHECK(ctx.volume == 4);
  ctx.volume = 0;
  CHECK(menu.previous(ctx).command == kaia::MenuCommand::None);
  CHECK(ctx.volume == 0);
  const kaia::MenuAction confirmed = menu.select(ctx);
  CHECK(confirmed.command == kaia::MenuCommand::VolumeConfirmed);
  CHECK(menu.view(ctx).screen == kaia::MenuScreen::Settings);
  CHECK(menu.view(ctx).selected == 0);

  // Timeout screen: current value selected; choosing 1 hour updates context.
  menu.next(ctx);
  menu.select(ctx);  // row 1 = Conversation timeout
  view = menu.view(ctx);
  CHECK(view.screen == kaia::MenuScreen::Timeout);
  CHECK(view.header == "New chat after");
  CHECK(view.rows.size() == 4);
  CHECK(view.selected == kaia::MenuState::timeoutIndex(ctx.timeoutMinutes));
  CHECK(view.selected == 1);
  menu.next(ctx);  // 1 hour
  const kaia::MenuAction timeout = menu.select(ctx);
  CHECK(timeout.command == kaia::MenuCommand::TimeoutChanged);
  CHECK(ctx.timeoutMinutes == 60);
  CHECK(menu.view(ctx).screen == kaia::MenuScreen::Settings);
  CHECK(menu.view(ctx).selected == 1);

  // Talk Lock status reflects the live lock state, Back returns.
  menu.next(ctx);
  menu.select(ctx);  // row 2 = Talk Lock
  view = menu.view(ctx);
  CHECK(view.screen == kaia::MenuScreen::TalkLock);
  CHECK(view.rows[0] == "Physical switch");
  CHECK(view.rows[1] == "Unlocked");
  CHECK(view.rows[2] == "Back");
  CHECK(view.selected == 2);
  ctx.locked = true;
  CHECK(menu.view(ctx).rows[1] == "Locked");
  CHECK(menu.select(ctx).command == kaia::MenuCommand::None);
  CHECK(menu.view(ctx).screen == kaia::MenuScreen::Settings);
  CHECK(menu.view(ctx).selected == 2);

  // About screen.
  menu.next(ctx);
  menu.select(ctx);  // row 3 = About
  view = menu.view(ctx);
  CHECK(view.screen == kaia::MenuScreen::About);
  CHECK(view.rows[0] == "Firmware v0.1" && view.rows[1] == "Back");
  CHECK(view.selected == 1);
  menu.select(ctx);
  CHECK(menu.view(ctx).screen == kaia::MenuScreen::Settings);
  CHECK(menu.view(ctx).selected == 3);

  // Settings Back -> Main (Settings row).
  menu.next(ctx);
  menu.select(ctx);  // Back row 4
  CHECK(menu.view(ctx).screen == kaia::MenuScreen::Main);
  CHECK(menu.view(ctx).selected == 1);

  // Status screen shows connection and active conversation name.
  menu.next(ctx);  // row 2 = Status
  menu.select(ctx);
  view = menu.view(ctx);
  CHECK(view.screen == kaia::MenuScreen::Status);
  CHECK(view.rows[0] == "Wi-Fi connected");
  CHECK(view.rows[1] == "Agent ready");
  CHECK(view.rows[2] == "Chat Garden");
  CHECK(view.rows[3] == "Back");
  menu.next(ctx);
  menu.next(ctx);
  menu.next(ctx);
  menu.select(ctx);  // Back
  CHECK(menu.view(ctx).screen == kaia::MenuScreen::Main);
  CHECK(menu.view(ctx).selected == 2);
  std::cout << "PASS settings/sub-screens: volume clamp/confirm, timeout change, Talk Lock status, About, Status, Back paths\n";
}

int main() {
  mainMenu();
  conversations();
  settingsAndSubscreens();
}
