#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
scratch="$(mktemp -d "${TMPDIR:-$PWD/.local}/bloke-tests.XXXXXX")"
trap 'rm -rf "$scratch"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  -I firmware/bloke -I .local/arduino15/user/libraries/ArduinoJson/src \
  tests/chat_test.cpp firmware/bloke/chat.cpp -o "$scratch/chat-test"
"$scratch/chat-test"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  -I firmware/bloke -I .local/arduino15/user/libraries/ArduinoJson/src \
  tests/audio_test.cpp firmware/bloke/audio.cpp firmware/bloke/stt.cpp \
  firmware/bloke/chat.cpp -o "$scratch/audio-test"
"$scratch/audio-test"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  -I firmware/bloke tests/ui_test.cpp firmware/bloke/ui.cpp -o "$scratch/ui-test"
"$scratch/ui-test"
