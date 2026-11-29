# Access-code revocation patch

Apple Home can add a PIN, and the keypad accepts it. Deleting that PIN in Apple Home left it working. v0.9 is responsible. The lock only has to be rebuilt when upstream has not yet shipped an equivalent fix.

## What the logs showed

Operation and status values from `main/AccessCodeManager.cpp`:

| Value | Meaning |
|---|---|
| Operation 1 | List |
| Operation 2 | Read |
| Operation 3 | Add |
| Operation 4 | Update |
| Operation 5 | Remove |
| Status 0 | Success |
| Status 2 | Too many codes |
| Status 4 | Duplicate code |
| Status 9 | Identifier does not exist |

During the deletion, the log repeated `Handling Access Code operation: 1` and never logged operation 5. The deleted PIN still matched `validateCode`, which compares the keypad entry with every stored string. Status 4 on Lindsey's re-add is the duplicate check: her code was already stored, so the rejection is expected.

Apple Home learns identifiers from the list and add responses. The v0.9 response encoder hid every code after the first, so the controller never sent remove.

## v0.9 cause

HomeSpan `TLV8::add` appends a new item onto the previous one when the tags match. `list_codes` added every control response with that call, so several codes became one TLV. `pack_response` then unpacked each value and packed it again. A one-byte operation such as `03` was turned into a nested TLV (`01 02 01 00`) instead of `01 01 03`.

The bulk separator has to be the two bytes `00 00` (a type-0 TLV with length 0) between control responses. The old code inserted type 0 with a two-byte value, which is the four bytes `00 02 00 00`, and the merge bug meant that separator was not between the responses anyway.

`HKServices.cpp` sends those bytes back as the write response. Apple Home retries list, does not send remove, and the NVS record stays. Changing a personal code is add-plus-remove in Apple Home, so the old code stayed valid for the same reason.

## What this tree changes

- `append_control_response` inserts a zero-length type 0 before every control response after the first, then packs the TLV once.
- Identifiers use the shortest little-endian width. Values under 256 are one byte, matching the protocol traces. `extract_id` still accepts one or two bytes.
- Remove walks every control request in the write, then saves once.
- Logs record the operation name, identifier, stored count, status, and whether NVS accepted the save. They do not record the code.
- `KeypadManager` debug output records the buffer length only.

Stored records are still the same msgpack array in NVS namespace `acc_codes`, key `access_codes`. Existing codes do not need to be re-entered for the new firmware to load them.

## After upstream leaves HomeSpan

[PR 308](https://github.com/rednblkx/HomeKey-ESP32/pull/308) (`yahap-refactor`, open as of 2026-10-24) rewrites this file against YAHAP. It already avoids HomeSpan's merging `add`, and it returns the response bytes directly from `HomeKitService`. The separator it inserts is still wrong:

```cpp
response.emplace_back(0x00, std::vector<uint8_t>{0x00, 0x00});
```

YAHAP `TLV8::encode` writes that as `00 02 00 00`. An empty value encodes as `00 00`, which is what the comment in that pull request describes:

```cpp
response.emplace_back(0x00, std::vector<uint8_t>{});
```

When a release includes that migration, diff `main/AccessCodeManager.cpp` and keep the empty type-0 separator if upstream has not changed it. Leave the `KeypadManager` debug line as upstream wrote it.

Then prove it with a disposable guest PIN only:

1. Add it in Apple Home and unlock once on the keypad.
2. Delete it in Apple Home. The log should show `remove` for that identifier and `persisted=yes`, with a lower stored count.
3. The same PIN must be rejected immediately.
4. Reboot. The boot log should show the new count, and the PIN must still be rejected.

Leave household codes unchanged. Do not enable the garage-door action until that test passes.
