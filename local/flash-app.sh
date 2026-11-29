#!/usr/bin/env bash
# Write a HomeKey-ESP32 app image onto this lock without touching pairing.
#
# NVS (0x9000), otadata (0x19000), and the web UI filesystem (0x3E0000) are
# left alone. The chip reboots. HomeKit pairing, Wi-Fi, settings, and stored
# access codes stay where they are.
#
# Refuses factory, merged, and encrypted images. Those replace the bootloader
# or turn off UART updates.
set -euo pipefail

PORT="${PORT:-/dev/cu.usbserial-0001}"
BIN="${1:-build/HomeKey-ESP32.bin}"
ESPTOOL="${ESPTOOL:-esptool}"

if [[ ! -f "$BIN" ]]; then
  echo "App image not found: $BIN" >&2
  exit 1
fi

case "$BIN" in
  *factory*|*merged*|*enc.*)
    echo "Refusing to flash a factory, merged, or encrypted image: $BIN" >&2
    exit 1
    ;;
esac

size=$(wc -c < "$BIN" | tr -d ' ')
if (( size > 0x1E0000 )); then
  echo "Image is ${size} bytes, larger than the 0x1E0000 app slot." >&2
  exit 1
fi

magic=$(od -An -t x1 -N 1 "$BIN" | tr -d ' \n')
if [[ "$magic" != "e9" ]]; then
  echo "Refusing to flash: first byte is 0x${magic}, not an ESP32 app image." >&2
  exit 1
fi

echo "Flashing ${BIN} (${size} bytes) to app0 0x20000 and app1 0x200000 on ${PORT}."
echo "NVS, otadata, and the filesystem are not written."
exec "$ESPTOOL" --port "$PORT" --chip esp32 write-flash \
  --flash-mode keep --flash-freq keep --flash-size keep \
  0x20000 "$BIN" \
  0x200000 "$BIN"
