#include "controls.h"

namespace kaia {

LockEvent LockController::updateLock(bool lockedNow) {
  if (lockedNow == locked_) return LockEvent::None;
  locked_ = lockedNow;
  return locked_ ? LockEvent::Locked : LockEvent::Unlocked;
}

bool LockController::talkPressed() {
  if (locked_ || talkHeld_ || pressBlocked_) {
    talkHeld_ = true;
    pressBlocked_ = true;
    return false;
  }
  talkHeld_ = true;
  return true;
}

void LockController::talkReleased() {
  talkHeld_ = false;
  pressBlocked_ = false;
}

}  // namespace kaia
