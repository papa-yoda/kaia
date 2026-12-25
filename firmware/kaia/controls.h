#pragma once

// Talk-lock slide switch semantics, independent of GPIO polling.
// Locking disables Talk; unlocking never starts a recording by itself. If
// Talk is held across an unlock, a fresh press is required after release.

namespace kaia {

enum class LockEvent { None, Locked, Unlocked };

class LockController {
 public:
  explicit LockController(bool locked = false) : locked_(locked) {}

  // Feed the debounced switch state. Returns the edge on a change.
  LockEvent updateLock(bool lockedNow);
  bool locked() const { return locked_; }

  // Debounced Talk press: true only when unlocked and no hold is latched.
  // A press while locked or held is refused and latches until release.
  bool talkPressed();
  void talkReleased();
  bool talkHeld() const { return talkHeld_; }

 private:
  bool locked_ = false;
  bool talkHeld_ = false;
  bool pressBlocked_ = false;
};

}  // namespace kaia
