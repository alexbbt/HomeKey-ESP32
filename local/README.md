# Garage keypad notes

This directory is local work on top of [HomeKey-ESP32](https://github.com/rednblkx/HomeKey-ESP32) v0.9. It is not part of the upstream wiki.

The connected lock is an ESP32-WROOM-32 (4 MB flash, flash encryption off) running the unencrypted v0.9 layout. HomeKit pairing, Wi-Fi, settings, and access codes live in NVS at `0x9000`. An application update can reboot the chip without clearing that data. See [UPDATING.md](UPDATING.md).

| File | What it is |
|---|---|
| [UPDATING.md](UPDATING.md) | Build a custom image from an upstream release and flash it without a reset |
| [ACCESS_CODE_PATCH.md](ACCESS_CODE_PATCH.md) | Why deleted Apple Home PINs still unlocked, and what to re-check after the HomeSpan removal |
| [flash-app.sh](flash-app.sh) | Writes only the two app slots |
| [homekey_esp32_pin_revocation_handoff.md](homekey_esp32_pin_revocation_handoff.md) | Original revocation investigation notes |
| [garage_homekey_project_implementation_handoff.md](garage_homekey_project_implementation_handoff.md) | Full garage-entry project notes |

Do not commit log exports. The keypad still logs each pressed key and the buffer at debug level, the same line as upstream v0.9.
