# Garage Door Home Key + Keypad — Complete Software Implementation Handoff

**Prepared:** October 2026  
**Audience:** Local coding agent working on firmware, MQTT, and Home Assistant  
**Project:** DIY Apple Home Key / Apple Home access-code garage entry controller  
**Status:** NFC Home Key, physical keypad, Apple Home PIN provisioning, and MQTT discovery work. **PIN revocation is broken and must be fixed before operating the real garage door.**

## 1. Desired end state

Build a reliable, secure, weather-appropriate garage entry device that:

1. Accepts **Apple Home Key** taps from an authorized iPhone/Apple Watch using the PN532 NFC reader.
2. Accepts **Apple Home-managed access codes** through a physical 3×4 numeric keypad, with `#` submitting a PIN.
3. Supports the household's existing **personal access codes** plus Apple Home **guest/temporary codes**, including adding, changing, and **revoking** codes correctly.
4. On successful authorization, signals **Home Assistant** over MQTT; Home Assistant then commands the **existing garage door controller**. The ESP32 does **not** directly power or actuate the garage motor/relay.
5. Emits **one deliberate garage action per authorization**, with duplicate-event protection, safe handling of door state, and no accidental repeated toggles.
6. Retains Home Key pairing and valid codes across reboot, network interruption, and software upgrades; fails safely when disconnected.
7. Provides useful, privacy-preserving diagnostics without logging actual PIN digits.
8. Ultimately fits in an outdoor-mounted enclosure with appropriate power, cabling, and mounting. **Hardware/enclosure design is intentionally deferred to a separate discussion; the local agent owns software implementation.**

The virtual lock is an **authorization pulse**, not a representation of the garage door's actual open/closed position. Real door state must come from the existing garage door integration/sensors.

## 2. Scope and ownership

**Local agent should own:** repository inspection, firmware investigation and patching, safe build/flash process, redacted diagnostics, MQTT event design, Home Assistant automation/configuration, tests, and deployment documentation.

**Out of scope for now:** designing the physical enclosure, choosing final mounting location, permanent wiring/power supply, weatherproofing, and PCB/mechanical fabrication. User will revisit those separately. Do not let hardware decisions block software progress; document any electrical or mounting assumptions needing later confirmation.

**Do not presume:** garage entity IDs, garage controller brand/integration, final action semantics (open-only vs toggle), Home Assistant YAML structure, firmware support for additional MQTT topics, or Apple Home's exact code-operation enum. Inspect the actual systems/source and confirm with the user before making irreversible changes.

## 3. Current working prototype (preserve)

| Component | Confirmed configuration |
|---|---|
| Firmware | `rednblkx/HomeKey-ESP32` **v0.9**; upstream: https://github.com/rednblkx/HomeKey-ESP32 |
| MCU | AITRIP ESP32-WROOM-32, 30-pin development board |
| NFC | PN532 V3, SPI mode, DIP 1 OFF / DIP 2 ON |
| NFC pins | SCK GPIO18, MISO GPIO19, MOSI GPIO23, SS GPIO5, 3V3 and GND |
| Keypad | DIYables 3×4 membrane matrix, https://diyables.io/products/keypad-3x4 |
| Keypad rows | R1 GPIO13, R2 GPIO14, R3 GPIO25, R4 GPIO26 |
| Keypad columns | C1 GPIO27, C2 GPIO32, C3 GPIO33 |
| Keypad firmware layout | **4×4 (A–D)**, unused fourth column set to **GPIO255**; working despite physical 3×4 keypad |
| Keypad parameters | Active High; debounce ticks 8; PIN length 4–16; configured max codes 8 |
| HomeKit | `Always Unlock on HomeKey` ON; `Always Lock` OFF |
| Actions / state triggers | Dummy action enabled; momentary `Home App + Home Key`; relock timeout **2000 ms** |
| Physical output | No GPIO action pin configured (255); **no direct garage relay** |
| MQTT | Broker `10.0.0.20:1883`, client ID `garage_door_keypad`, Home Assistant discovery enabled |
| HA | Discovered virtual **Garage Door Keypad** lock; unlock/relock state events visible |
| Network | ESP32 web UI previously `10.0.30.193` on IoT VLAN 30; verify live IP |

**Do not rewire, change the 4×4/disabled-column workaround, or reset Apple Home pairing** merely to debug access codes. NFC, keypad scanning, and Home Key already work.

## 4. What works today

- Home Key NFC unlock/authentication succeeds.
- Apple Home `Manage Access` can provision guest PINs to ESP32.
- Physical keypad reads input, validates codes, and submits with `#`.
- Household personal PINs have worked on the garage keypad (including Lindsey's).
- Valid PIN causes virtual unlock and automatic relock ~2 seconds later.
- MQTT discovery and lock state updates reach Home Assistant.
- Invalid PINs are rejected.

## 5. Blocking security defect: deleted PINs still work

**Confirmed reproduction:** create a disposable test PIN in Apple Home, confirm it works on the physical keypad, delete it in Apple Home, and observe that the deleted PIN **still unlocks** the ESP32. Changing a personal PIN and changing it back also appeared to leave both PINs active.

Evidence in original JSON logs (provide locally, **do not publish raw**):

- `logs-2026-10-25-05-43-19.json`: successful code additions `Added new access code with ID: 3` at 05:41:24 UTC and `ID: 4` at 05:42:40; subsequent `Add rejected with status 4` at 05:43:07 when trying to restore Lindsey's code, **even though her code works**.
- `logs-2026-10-25-05-47-32.json`: user confirms a test code was deleted in Apple Home during this period; `AccessCodeManager` repeatedly logged `Handling Access Code operation: 1` at 05:46:29, 05:46:42, 05:46:48, 05:46:59, and 05:47:10, but no obvious successful deletion message. An intentionally invalid PIN was rejected at 05:46:56.
- `operation: 1`, `operation: 3`, and `status 4` **must be decoded from v0.9 source**, not guessed. The absence of a delete log does not prove Apple Home sent no deletion command.

### Required investigation

1. Check out exact v0.9 source. Find `AccessCodeManager`, HAP/HomeKit access-code characteristic handlers, ID allocation, code storage/persistence, and PIN validator.
2. Trace Apple Home's add/list/change/delete paths and responses, including whether deletion references stable record IDs.
3. Determine whether revocation is missing, rejected, mishandled, not persisted, or leaves stale in-memory validators. Verify reboot behavior.
4. Check code-capacity/duplicate handling and explain `Add rejected with status 4`.
5. Add **redacted instrumentation**: operation name, code record ID, count, result, persistence outcome, and active-table change, but **never PIN digits, full input buffers, or PIN-derived hashes**.
6. Fix root cause or, if Apple Home does not issue a compatible delete, clearly document compatibility limitation and a safe mitigation. Avoid claiming success without a real delete → rejection test.
7. Regression-test add, update, delete, duplicate, capacity, reboot, Home Key, keypad, and MQTT.

**Security gate:** Do **not** connect the HA automation to the real garage opener until deleted PINs are rejected immediately and after restart, and the user approves enabling physical operation.

## 6. Garage control architecture

```text
Authorized iPhone / Apple Watch -- NFC --> PN532 -- SPI --┐
                                                          │
Apple Home-managed PIN -- 3×4 keypad ----------------------> ESP32 HomeKey firmware
                                                          │
                                             successful authentication
                                                          │
                                                  MQTT / HA discovery
                                                          │
                                                   Home Assistant
                                                          │
                                        existing garage door controller
                                                          │
                                      actual garage door + state sensors
```

### Design requirements

- **Authentication event, not raw button press:** Trigger garage action only after Home Key or PIN has been validated. Never unlock from unvalidated keypress or mere HomeKit state sync.
- **Momentary behavior:** Preserve 2-second virtual unlock/relock, but avoid generating a second garage action on relock.
- **Prefer a dedicated authorization event** (or another source-qualified, unique event) rather than blindly automating on generic lock `unlocked` state. Investigate whether v0.9 exposes a reliable MQTT topic/event that distinguishes a successful NFC/PIN authentication from a Home app command, startup restore, retained message, or state replay. If not, implement the smallest safe extension.
- **Door state matters:** Determine the actual HA `cover` entity and whether the intended behavior is **open-only** (preferred for an outside entry device) or **toggle**. Do not send a blind toggle without explicit user approval. Open-only should not close an already open door; if the controller requires a toggle pulse, guard it using fresh and reliable door state and fail closed on unknown/unavailable state.
- **Idempotency / anti-replay:** One physical authentication → at most one actuation. Use a bounded cooldown and/or unique event ID, handle reconnects and MQTT retained messages, and avoid repeated triggers from the 2-second state transition. Set appropriate MQTT QoS/retain policies after inspecting implementation.
- **Network failures:** No actuation on startup, broker reconnection, HA restart, stale MQTT messages, or unavailable/unknown door state. Decide whether to queue/drop actions; for physical access, dropping stale actions is safer.
- **Source policy:** Decide explicitly whether remote **Home app unlock** should actuate the garage, or only local Home Key/PIN. Current momentary setting says `Home App + Home Key`; it does not automatically prove all sources should open the garage. Ask user before enabling remote Home app unlock as a garage action.
- **HA security:** Restrict MQTT access to authorized clients, use broker credentials/secrets appropriately, and ensure the IoT VLAN can only reach required services. Do not log credentials or PINs.
- **Observability:** Expose useful non-secret counters/status (last successful auth timestamp/source if safely available, MQTT connected, last command outcome, door state from HA). Avoid identifying individual PINs unless privacy/security requirements are agreed.

### Suggested software separation

1. **Firmware authentication layer:** NFC/PIN verification, HomeKit code synchronization, secure persistence, source-qualified successful-auth event.
2. **MQTT transport:** Reliable publication of non-retained, unique authorization events; existing discovery/lock state can remain for UI.
3. **Home Assistant automation:** Validate event freshness and source, check real garage door state, debounce/deduplicate, invoke existing controller's appropriate `cover.open_cover`/service, and log outcome.
4. **Physical garage integration:** Existing HA-managed controller, not a GPIO directly wired from the ESP32.

Agent may choose an implementation matching actual firmware capabilities; do not invent existing MQTT topic names.

## 7. Implementation phases and acceptance criteria

### Phase A — Investigate and repair access-code lifecycle (blocker)

**Done when:**
- New disposable guest code works.
- Deleted disposable code fails **immediately** and **after ESP32 reboot**.
- Replacing a disposable code invalidates old and accepts new.
- Duplicate/capacity handling is understood; Lindsey's and other existing codes remain functional.
- Home Key NFC still works; pairing and settings survive the patch.
- No PIN digits appear in firmware logs.

### Phase B — Establish correct MQTT authentication signal

**Done when:**
- A successful local Home Key tap and valid PIN each produce exactly one identifiable event.
- Invalid/revoked PINs produce no authorization event.
- Virtual lock relocks after ~2 seconds without producing a second authorization event.
- Reboot, Home app state refresh, MQTT reconnect, and HA restart do not produce spurious authorization events.
- Source distinctions (NFC, PIN, remote Home app) are documented and tested.

### Phase C — Home Assistant garage automation (initially dry-run)

**Done when:**
- Agent identifies actual HA garage `cover`/controller entity, current state sensor, and correct service/action.
- Automation first runs in **dry-run** mode (log/notification only) and proves event mapping, dedupe, and safety checks.
- User explicitly approves physical enablement **after Phase A passes**.
- With real action enabled, an authorized tap/PIN opens a closed door exactly once.
- An already open, moving, unknown, or unavailable door is handled according to an agreed, safe policy (default: do not send blind toggle).
- Invalid/revoked PIN, duplicate event, relock, startup, and reconnect never actuate garage.

### Phase D — Operational hardening and deployment

**Done when:**
- Secure firmware build and rollback instructions, including backup of non-secret settings and pairing-preservation precautions.
- Secrets managed outside source control; debug PIN logging removed/disabled; exposed PINs rotated when feasible.
- Documented behavior under power loss, Wi-Fi/MQTT outage, HA restart, and firmware reboot.
- Clear dashboard/status and troubleshooting instructions.
- Hardware interface assumptions recorded for later enclosure/power discussion.

## 8. Agent workflow and deliverables

**Start by reading the existing PIN-revocation handoff** (`homekey_esp32_pin_revocation_handoff.md`) and original logs, then inspect the checked-out firmware. Do not start with reflashing, resetting HomeKit, or changing production PINs.

Provide:

1. **Source-backed root cause** of PIN revocation, including file/line references and decoded operation/status values.
2. Minimal reviewed firmware patch with tests and a safe deployment/rollback plan.
3. Documentation of the exact existing and proposed MQTT topics/payloads; note whether any firmware extension is necessary.
4. Home Assistant automation/config (with placeholders only for unconfirmed entity IDs), initially **disabled or dry-run**.
5. Test matrix and results for valid/invalid/revoked PIN, Home Key, remote Home app behavior, relock, reconnect, duplicate events, door states, and reboot.
6. A concise list of decisions/questions for the user before activating the real opener.
7. Separate hardware follow-up notes (power, enclosure, mounting, NFC range, keypad mounting, environmental protection), **without undertaking mechanical design now**.

## 9. Explicit guardrails

- Preserve working Apple Home pairing, Home Key, keypad wiring, and MQTT discovery.
- No factory reset, unpairing, production PIN changes, or actual garage movement without user approval.
- No logging, copying, publishing, or committing real PINs or raw DEBUG log files. Existing logs contain plaintext PIN digits; treat them as secrets.
- Never assume a generic `unlock` state transition means a fresh physical authentication.
- No blind garage toggle unless specifically requested and guarded by reliable real door state.
- Do not conflate the virtual lock's 2-second relock with physical garage closure.
- No security claims based only on a successful code addition; deletion/revocation must be tested.

## 10. Questions the agent should resolve with the user at integration time

- Which **Home Assistant garage cover entity** and controller should be used?
- Should valid authentication **only open** the door, or toggle open/close? Default design preference: open-only.
- Should unlocking the virtual lock from the **Apple Home app remotely** trigger the garage, or only physical NFC/PIN authentication?
- What is the reliable real door state source, and how should moving/unknown states behave?
- Is the firmware/HA setup running from a local repository or a different installed build, and what is the safest flash method preserving pairing?

## 11. First instruction to local agent

> Continue the existing HomeKey-ESP32 v0.9 garage keypad prototype. First diagnose and fix the confirmed Apple Home PIN-revocation bug from source; do not change household PINs or Home Key pairing. Then implement a source-qualified, non-replayed MQTT authentication event and a dry-run Home Assistant automation for the existing garage door controller. Preserve the working PN532/keypad wiring and 2-second virtual relock. Do not enable physical garage actuation until revocation and duplicate-trigger tests pass and the user explicitly approves. Leave enclosure and permanent hardware design for a later discussion.
