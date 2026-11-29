# HomeKey-ESP32 v0.9 — Apple Home PIN Revocation Bug

## Local coding agent handoff — 2026-10-24 (Seattle local time)

### Mission
Investigate and, if feasible, fix a **security-relevant access-code revocation failure** in the `rednblkx/HomeKey-ESP32` firmware **v0.9**. Apple Home can provision PINs to a DIY ESP32 Home Key lock, and the keypad validates them correctly, but **a test PIN deleted in Apple Home continues to unlock the ESP32**. Changing a personal access code also appeared to leave both old and new PINs valid. Do not connect this device to the real garage opener until deletion/revocation behavior is confirmed.

**Upstream:** https://github.com/rednblkx/HomeKey-ESP32

**Scope:** Investigate exact deployed v0.9 source first; compare newer code or upstream issues only after reproducing/understanding v0.9. No source-level root cause has yet been established. The operation numbers and status codes below must be decoded from source rather than guessed.

## Confirmed behavior

1. Apple Home Key NFC authentication works with the PN532.
2. Apple Home **Manage Access** can create a temporary/guest PIN; the firmware receives it and the physical keypad successfully unlocks the virtual lock.
3. The user's restored personal access code works on the garage keypad.
4. Lindsey's personal code works on the garage keypad, despite one subsequent add attempt being rejected with status `4` (possibly a duplicate or another condition; **not verified**).
5. A temporary PIN used while changing the user's personal code still worked after switching the personal code back.
6. **Explicit revocation reproduction:** a separate test PIN was deleted in Apple Home, but it **still worked** on the physical keypad afterward.
7. An invalid test PIN is rejected, so this is not a keypad bypass that accepts arbitrary input.
8. On valid entry the virtual lock unlocks and relocks after approximately 2000 ms. Home Assistant MQTT discovery and state updates are working.

## Relevant log evidence

Two original JSON log exports are available in the conversation / local workspace if copied there:

- `logs-2026-10-25-05-43-19.json` — access-code additions, PIN tests, final rejected add.
- `logs-2026-10-25-05-47-32.json` — period when user **deleted a test code in Apple Home**; repeated operation `1` entries, no clearly logged successful delete, and an invalid test PIN rejected.

**Do not publish these raw logs.** DEBUG `KeypadManager` entries include actual PIN digits and full input buffers in plaintext. Redact before sharing, committing, or filing an issue. Rotate exposed PINs once synchronization is repaired. Do not copy PIN values into issue descriptions or agent output.

### Log timeline A — 05:43 export (UTC times as recorded in JSON)

| Time | `AccessCodeManager` / related observation |
|---|---|
| 05:41:09 | A PIN attempt was invalid. |
| 05:41:13 | A different PIN was valid; `HomeKitBridge: Access code accepted, unlocking.` |
| 05:41:24 | `Handling Access Code operation: 1`, then `operation: 3`; `Added new access code with ID: 3`. |
| 05:41:56 | PIN accepted and unlock triggered. |
| 05:42:18 | PIN accepted and unlock triggered. |
| 05:42:23 | PIN accepted and unlock triggered. |
| 05:42:40 | `Handling Access Code operation: 3`; `Added new access code with ID: 4`. |
| 05:43:07 | `Handling Access Code operation: 1`, then `operation: 3`; `Add rejected with status 4`. User says this happened while attempting to restore Lindsey's code; Lindsey's code nevertheless works. |

### Log timeline B — 05:47 export

| Time | Observation |
|---|---|
| 05:46:29 | `Handling Access Code operation: 1` |
| 05:46:42 | `Handling Access Code operation: 1` |
| 05:46:48 | `Handling Access Code operation: 1` |
| 05:46:56 | An intentionally invalid PIN was rejected: `Code is invalid.` |
| 05:46:59 | `Handling Access Code operation: 1` |
| 05:47:10 | `Handling Access Code operation: 1` |

**Critical user clarification:** During the 05:46–05:47 window, the user **actually deleted a test PIN in Apple Home**, not merely viewed Manage Access. The deleted test PIN still worked after deletion. The export contains no obvious `Deleted access code` or equivalent confirmation. However, logging might omit a relevant handler, and the exact semantics of `operation: 1` are not yet known.

## Device / working configuration — preserve

- Board: AITRIP ESP32-WROOM-32, 30-pin dev board.
- Firmware: HomeKey-ESP32 **v0.9**.
- PN532 V3 NFC reader via SPI: SCK GPIO18, MISO GPIO19, MOSI GPIO23, SS GPIO5, 3V3 and GND; PN532 DIP 1 OFF, DIP 2 ON.
- DIYables 3×4 matrix keypad: https://diyables.io/products/keypad-3x4
- Keypad rows R1–R4: GPIO13, GPIO14, GPIO25, GPIO26.
- Keypad columns C1–C3: GPIO27, GPIO32, GPIO33.
- Firmware keypad setting: **4×4 (A–D)** with fourth column disabled (GPIO255). Do not change this; it works with the 3×4 hardware.
- Active High, debounce ticks 8, PIN length 4–16, max codes setting 8.
- HomeKit: `Always Unlock on HomeKey` ON; `Always Lock` OFF.
- Actions → State Triggers: `Dummy` enabled; momentary source `Home App + Home Key`; timeout **2000 ms**.
- Hardware action GPIO unconfigured (255); no direct relay activation.
- MQTT: broker `10.0.0.20:1883`, client ID `garage_door_keypad`, Home Assistant discovery enabled. HA shows the virtual `Garage Door Keypad` lock and its state changes.
- ESP32 web UI previously at `10.0.30.193` on IoT VLAN 30 (address may have changed).
- Apple Home pairing and NFC Home Key are **already working**; avoid factory resets, unpair/re-pair, and broad access-code resets unless explicitly approved.
- The user has other Aqara locks sharing Apple Home personal access codes. **Do not modify family PINs as a debugging step.**

## Investigation plan

### 1. Inspect v0.9 code and define the protocol precisely

- Locate `AccessCodeManager` implementation, HomeKit/HAP Access Code service characteristic callbacks, and persistence/storage classes.
- Decode operation IDs (`1`, `3`, and all other supported values) and the meaning of status `4` from the actual enum/spec.
- Map every request path: list/read, add, modify, remove, clear, and error/response.
- Determine whether Apple Home deletion maps to a remove request or a different synchronization/replacement flow.
- Verify access-code IDs are stable and that the firmware uses the ID Apple Home sends when deleting/replacing a code.
- Check for duplicate entries, stale code records, maximum-code behavior, and failed add semantics.
- Verify NVS/flash persistence and runtime cache are updated on deletion; check reboot behavior.
- Confirm whether firmware acknowledges deletion successfully even when it fails to remove the code.

### 2. Instrument safely

Add **redacted, structured logging** around the access-code request handler:

- Operation enum/name, record ID, current code count, status, persistence result, and whether the active validation table changed.
- **Never log plaintext PINs, hashes suitable for offline guessing, or full keypad buffers.**
- Ensure DEBUG logging of `KeypadManager` does not expose entered PINs in normal operation.
- If needed, log only a per-test random identifier not derived from the PIN.

### 3. Reproduce with disposable PINs only

1. Record existing code count / IDs without revealing secrets.
2. Add a unique **disposable guest PIN** in Apple Home for this lock; verify provisioning and unlock.
3. Delete that PIN in Apple Home while capturing the newly instrumented logs.
4. Confirm whether a delete command reaches the ESP32, which ID it references, what response is returned, and whether active validation rejects the PIN.
5. Reboot the ESP32 (only after confirming it is safe) and retest the revoked disposable PIN to distinguish RAM cache vs persisted state.
6. Repeat as necessary for update/replace and duplicate-code behavior; avoid changing the family's shared personal PINs.

### 4. Fix and verify

- Apply the smallest safe fix to deletion and any related ID/persistence bug.
- Add unit/integration tests if the repository's architecture supports them.
- Test add → valid, delete → invalid, replace → old invalid/new valid, duplicate add, capacity limit, and reboot persistence.
- Verify Home Key NFC, guest PIN creation, MQTT discovery, and 2-second momentary relock still work.
- Do not enable the physical garage automation until revoked PINs are reliably rejected, including after reboot.

## Potential hypotheses (NOT conclusions)

- Apple Home issues only reads during the deletion UI workflow, so no deletion request reaches this device.
- Firmware parses/acknowledges a remove operation incorrectly or does not implement it.
- Deletion uses an Apple Home code ID that does not match local IDs.
- Deletion removes a persisted record but leaves a stale in-memory validator entry (or vice versa).
- Replacement creates new records instead of updating/removing the prior one.
- `Add rejected with status 4` reflects duplicate or capacity behavior, but its meaning must be confirmed from the source.

## Desired deliverables from local agent

1. **Root-cause report** with exact source file/line references and decoded operation/status enums.
2. Explanation of what Apple Home actually sent during a deletion (from logs or protocol trace), distinguishing observations from hypotheses.
3. Minimal patch/diff and tests, if firmware is responsible.
4. Build/flash steps for the exact ESP32 board, including safe rollback and settings/pairing preservation.
5. A redacted validation log showing a deleted disposable PIN is rejected, both immediately and after reboot.
6. If Apple Home never sends deletion, document that fact and recommend a safe workaround or compatibility fix rather than falsely claiming a firmware fix.

## Safety constraints

- Treat this as an **access-control vulnerability** until proven otherwise.
- No garage door relay or Home Assistant garage-opening automation until revoked codes stop working.
- No factory reset or HomeKit pairing reset without explicit user approval.
- No production personal-code changes or exposing codes in logs, commits, issues, screenshots, or responses.
- Avoid broad changes to known-good SPI, keypad GPIO mapping, Home Key, MQTT, or momentary lock logic.

## First action for agent

> Check out `rednblkx/HomeKey-ESP32` at **v0.9**, locate `AccessCodeManager` and its HomeKit characteristic handling, decode `operation: 1`, `operation: 3`, and `status 4`, then trace the code-deletion path end to end. Report the findings **before** modifying device state or changing any PINs.
