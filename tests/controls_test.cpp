#include "controls.h"

#include <cstdlib>
#include <iostream>

#define CHECK(expression)                                                     \
  do {                                                                        \
    if (!(expression)) {                                                      \
      std::cerr << __LINE__ << ": CHECK failed: " #expression << '\n';        \
      std::exit(1);                                                           \
    }                                                                         \
  } while (false)

void lockEdges() {
  kaia::LockController lock;
  CHECK(!lock.locked());
  CHECK(lock.updateLock(false) == kaia::LockEvent::None);
  CHECK(lock.updateLock(true) == kaia::LockEvent::Locked);
  CHECK(lock.locked());
  CHECK(lock.updateLock(true) == kaia::LockEvent::None);
  CHECK(lock.updateLock(false) == kaia::LockEvent::Unlocked);
  CHECK(!lock.locked());
  CHECK(lock.updateLock(false) == kaia::LockEvent::None);

  kaia::LockController initiallyLocked(true);
  CHECK(initiallyLocked.locked());
  CHECK(initiallyLocked.updateLock(true) == kaia::LockEvent::None);
  CHECK(initiallyLocked.updateLock(false) == kaia::LockEvent::Unlocked);
  std::cout << "PASS lock edges: lock/unlock transitions and initial locked state\n";
}

void talkGate() {
  kaia::LockController lock;
  // Normal press/release when unlocked.
  CHECK(lock.talkPressed());
  CHECK(lock.talkHeld());
  CHECK(!lock.talkPressed());  // Duplicate press while held is ignored.
  lock.talkReleased();
  CHECK(!lock.talkHeld());
  lock.talkReleased();  // Extra release is inert.
  CHECK(lock.talkPressed());
  lock.talkReleased();

  // Locked Talk is refused and latches until release.
  CHECK(lock.updateLock(true) == kaia::LockEvent::Locked);
  CHECK(!lock.talkPressed());
  CHECK(lock.talkHeld());
  CHECK(!lock.talkPressed());
  lock.talkReleased();
  CHECK(!lock.talkPressed());
  CHECK(lock.talkHeld());
  lock.talkReleased();

  // Unlocking never starts a recording by itself.
  CHECK(lock.updateLock(false) == kaia::LockEvent::Unlocked);
  CHECK(lock.talkHeld() == false);
  // A press that is still held across unlock cannot become a new press.
  CHECK(lock.talkPressed());
  CHECK(lock.updateLock(true) == kaia::LockEvent::Locked);
  CHECK(lock.updateLock(false) == kaia::LockEvent::Unlocked);
  CHECK(!lock.talkPressed());
  lock.talkReleased();
  CHECK(lock.talkPressed());  // Fresh press after release works.
  lock.talkReleased();

  // Locking while Talk is held cancels during hold; release is required.
  CHECK(lock.talkPressed());
  CHECK(lock.updateLock(true) == kaia::LockEvent::Locked);
  CHECK(lock.updateLock(false) == kaia::LockEvent::Unlocked);
  CHECK(!lock.talkPressed());
  CHECK(!lock.talkPressed());
  lock.talkReleased();
  CHECK(lock.talkPressed());
  lock.talkReleased();
  std::cout << "PASS lock talk gate: locked presses refused, unlock/hold never auto-record, fresh press recovers\n";
}

int main() {
  lockEdges();
  talkGate();
}
