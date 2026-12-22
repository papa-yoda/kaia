#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
umask 077
exec .local/bin/arduino-cli --config-file .local/arduino-cli.yaml compile --jobs 4 --fqbn esp32:esp32:esp32 --build-path "$PWD/.local/build" firmware/bloke
