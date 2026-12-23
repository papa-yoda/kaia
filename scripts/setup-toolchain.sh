#!/usr/bin/env bash
# Install a pinned, checksum-verified arduino-cli toolchain into the
# git-ignored .local/ directory. Safe to re-run; each step skips if done.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
LOCAL="$ROOT/.local"
BIN="$LOCAL/bin"
CLI="$BIN/arduino-cli"
CONFIG="$LOCAL/arduino-cli.yaml"

ARDUINO_CLI_VERSION="1.6.1"
ARDUINO_CLI_SHA256="dfc19ec8da960ac5ab8b527a8964ce1ba9252b29bf025971c496efc3294f24c4"
ARDUINO_CLI_URL="https://downloads.arduino.cc/arduino-cli/arduino-cli_${ARDUINO_CLI_VERSION}_Linux_64bit.tar.gz"

# Pinned library/core versions (filled in after first verified install;
# update README.md when bumping).
ESP32_CORE_VERSION="${ESP32_CORE_VERSION:-3.3.4}"
ARDUINOJSON_VERSION="${ARDUINOJSON_VERSION:-7.4.2}"
U8G2_VERSION="${U8G2_VERSION:-2.36.19}"
WM8960_VERSION="${WM8960_VERSION:-1.0.6}"
ESP32_INDEX_URL="https://espressif.github.io/arduino-esp32/package_esp32_index.json"

mkdir -p "$BIN" "$LOCAL/dl"

if [ ! -x "$CLI" ]; then
  echo "==> Downloading arduino-cli $ARDUINO_CLI_VERSION"
  curl -fsSL "$ARDUINO_CLI_URL" -o "$LOCAL/dl/arduino-cli.tar.gz"
  echo "$ARDUINO_CLI_SHA256  $LOCAL/dl/arduino-cli.tar.gz" | sha256sum -c -
  tar -xzf "$LOCAL/dl/arduino-cli.tar.gz" -C "$BIN" arduino-cli
fi
"$CLI" version

if [ ! -f "$CONFIG" ]; then
  cat > "$CONFIG" <<EOF
board_manager:
  additional_urls:
    - $ESP32_INDEX_URL
directories:
  data: $LOCAL/arduino15
  downloads: $LOCAL/arduino15/staging
  user: $LOCAL/arduino15/user
EOF
fi

CLI_RUN=("$CLI" --config-file "$CONFIG")

echo "==> Updating indexes"
"${CLI_RUN[@]}" core update-index

if ! "${CLI_RUN[@]}" core list | grep -q "esp32:esp32"; then
  echo "==> Installing esp32:esp32 core $ESP32_CORE_VERSION (large download)"
  "${CLI_RUN[@]}" core install "esp32:esp32@$ESP32_CORE_VERSION"
fi

"${CLI_RUN[@]}" lib install "ArduinoJson@$ARDUINOJSON_VERSION"
"${CLI_RUN[@]}" lib install "U8g2@$U8G2_VERSION"
"${CLI_RUN[@]}" lib install "SparkFun WM8960 Arduino Library@$WM8960_VERSION"

echo "==> Installed versions:"
"${CLI_RUN[@]}" core list
"${CLI_RUN[@]}" lib list | grep -Ei 'arduinojson|u8g2|wm8960' || true
echo "Done. Use scripts/build.sh and scripts/test.sh."
