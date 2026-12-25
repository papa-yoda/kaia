#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
scratch="$(mktemp -d "${TMPDIR:-$PWD/.local}/kaia-tests.XXXXXX")"
trap 'rm -rf "$scratch"' EXIT
CXXFLAGS=(-std=c++17 -Wall -Wextra -Wpedantic -Werror)
JSON_INCLUDE=".local/arduino15/user/libraries/ArduinoJson/src"
run() {
  local name="$1"
  shift
  "${CXX:-c++}" "${CXXFLAGS[@]}" -I firmware/kaia -I "$JSON_INCLUDE" "$@" \
    -o "$scratch/$name"
  "$scratch/$name"
}
run chat-test tests/chat_test.cpp firmware/kaia/chat.cpp
run audio-test tests/audio_test.cpp firmware/kaia/audio.cpp firmware/kaia/stt.cpp \
  firmware/kaia/chat.cpp
run audio-out-test tests/audio_out_test.cpp firmware/kaia/audio_out.cpp
run tts-test tests/tts_test.cpp firmware/kaia/tts.cpp firmware/kaia/stt.cpp
run conversation-test tests/conversation_test.cpp firmware/kaia/conversation.cpp \
  firmware/kaia/chat.cpp
run controls-test tests/controls_test.cpp firmware/kaia/controls.cpp
run menu-test tests/menu_test.cpp firmware/kaia/menu.cpp
run reply-test tests/reply_test.cpp firmware/kaia/reply.cpp firmware/kaia/ui.cpp
run ui-test tests/ui_test.cpp firmware/kaia/ui.cpp
