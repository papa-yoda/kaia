#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
scratch="$(mktemp -d "${TMPDIR:-$PWD/.local}/kaia-tests.XXXXXX")"
trap 'rm -rf "$scratch"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  -I firmware/kaia -I .local/arduino15/user/libraries/ArduinoJson/src \
  tests/chat_test.cpp firmware/kaia/chat.cpp -o "$scratch/chat-test"
"$scratch/chat-test"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  -I firmware/kaia -I .local/arduino15/user/libraries/ArduinoJson/src \
  tests/audio_test.cpp firmware/kaia/audio.cpp firmware/kaia/stt.cpp \
  firmware/kaia/chat.cpp -o "$scratch/audio-test"
"$scratch/audio-test"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  -I firmware/kaia tests/ui_test.cpp firmware/kaia/ui.cpp -o "$scratch/ui-test"
"$scratch/ui-test"
