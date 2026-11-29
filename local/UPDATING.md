# Updating this lock

The running firmware can be replaced without unpairing HomeKit or erasing stored codes. Flash encryption is off (`FLASH_CRYPT_CNT` is 0) and UART download is still enabled, so a USB update is possible.

## What must stay untouched

Read from the lock on 2026-10-24:

| Region | Offset | Size | Contents |
|---|---|---|---|
| nvs | `0x9000` | `0x10000` | HomeKit pairing, Wi-Fi, settings, access codes |
| otadata | `0x19000` | `0x2000` | Which app slot boots (currently app0, sequence 1) |
| app0 | `0x20000` | `0x1E0000` | Running application |
| app1 | `0x200000` | `0x1E0000` | Second OTA slot |
| spiffs | `0x3E0000` | `0x20000` | Web UI filesystem |

`local/flash-app.sh` writes the new app image to `0x20000` and `0x200000` only. The chip reboots. Pairing and codes remain.

Do not use:

- `esptool erase-flash`, or any full-chip erase
- `*.firmware.factory.bin` or `merged-binary.bin` written at `0x0` (bootloader and partition table)
- `*.enc.firmware.*` (flash encryption disables later USB updates, and the partition map differs)
- `idf.py flash` for this lock. That command also writes the bootloader and partition table

Before the first flash of a new image, copy the running app out so it can be written back the same way:

```bash
esptool --port /dev/cu.usbserial-0001 --chip esp32 read-flash \
  0x20000 0x1E0000 local/backup/app0-before-update.bin
```

## Build the custom image

Upstream releases are built with ESP-IDF v5.5.5 for `esp32`. This tree is v0.9 plus the access-code patch in [ACCESS_CODE_PATCH.md](ACCESS_CODE_PATCH.md).

```bash
# Once, on the Mac that will build:
git clone --depth 1 --branch v5.5.5 https://github.com/espressif/esp-idf.git "$HOME/esp/esp-idf"
"$HOME/esp/esp-idf/install.sh" esp32
brew install ninja cmake

# Each update:
cd /Users/alexbbt/Development/home/homekey-keypad
git fetch --tags origin
# Check out the new upstream tag, then re-apply the access-code patch
# (or confirm the upstream file already emits a real 00 00 separator).
git submodule update --init --recursive
. "$HOME/esp/esp-idf/export.sh"

# The web UI already on the lock is left in place, so skip the bun rebuild.
mkdir -p data/dist && touch data/dist/.build-placeholder
CI=true idf.py set-target esp32
CI=true idf.py build
```

`build/HomeKey-ESP32.bin` is the file to flash. It must start with `e9` and be smaller than `0x1E0000` (1,966,080 bytes).

```bash
chmod +x local/flash-app.sh
ESPTOOL=/tmp/esptool-venv/bin/esptool PORT=/dev/cu.usbserial-0001 \
  local/flash-app.sh build/HomeKey-ESP32.bin
```

Install esptool with `python3 -m venv /tmp/esptool-venv && /tmp/esptool-venv/bin/pip install esptool` if that path is missing. The serial port on this Mac is `/dev/cu.usbserial-0001`.

## When upstream publishes a new release

1. Read the release notes. Stop if they change the partition table, turn on flash encryption, or require a HomeKit re-pair.
2. Fetch the tag and diff `main/AccessCodeManager.cpp` against the patch notes. Re-apply the separator fix if a list of codes would still be merged or if the separator encodes as `00 02 00 00`.
3. Build with the same ESP-IDF version the release used (v5.5.5 for v0.9; the open YAHAP pull request moves to IDF 6.1).
4. Back up app0, flash with `local/flash-app.sh`, and watch the serial log.
5. On boot, expect `Successfully loaded N access codes` with the same count as before. A setup AP named `HomeSpan-Setup` means pairing was lost; write the backup image back before doing anything else.

## After the HomeSpan migration

[PR 308](https://github.com/rednblkx/HomeKey-ESP32/pull/308) replaces HomeSpan with YAHAP and adds `HapMigration` to copy pairing out of the HomeSpan `HAP` and `WIFI` namespaces. That is a different update from an app-only v0.9 flash. When a release actually contains that migration:

- Confirm the migration runs once and does not erase NVS on failure.
- Re-check the access-code separator, described in [ACCESS_CODE_PATCH.md](ACCESS_CODE_PATCH.md).
- Keep a copy of the last HomeSpan app image until a disposable PIN can be added, deleted, and rejected after a reboot.
- Still refuse the encrypted factory image.

## Check the boot log

```bash
python3 - << 'PY'
import serial, time
ser = serial.Serial('/dev/cu.usbserial-0001', 115200, timeout=0.2)
end = time.time() + 25
while time.time() < end:
    line = ser.readline().decode('utf-8', 'replace').rstrip()
    if line:
        print(line)
PY
```

A useful boot mentions the loaded access-code count and joins the existing Wi-Fi network. It should not print PIN digits or a full keypad buffer.
