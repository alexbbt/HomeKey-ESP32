# Garage Home Key keypad — enclosure design handoff

Wall-mounted garage entry: Apple Home Key NFC + PIN keypad. ESP32 talks to Home Assistant over MQTT. No garage motor in this box.

## Parts to enclose

| Part | Notes |
|---|---|
| MCU | Final candidate: [wESP32](https://www.amazon.com/dp/B084RV91NQ) (75×40 mm, PoE, **12 V on V+**). Dev board in use today is a 30-pin ESP32-WROOM. Compact D1 Mini ESP32 also under consideration. |
| NFC | PN532 V3, SPI. Needs face clearance for phone tap. |
| Keypad | DIYables 3×4 membrane. Must be reachable from outside. |
| Status light | **One** 12 V addressable RGB pixel (WS2811 / similar). Firmware flashes green / red / blue then off. Not a strip. |

## Constraints

- Outdoor / garage weather and vandal resistance TBD with owner.
- Status LED visible from approach; NFC readable through the face (plastic or thin cover).
- wESP32: do **not** bond the PoE-side plated mounting hole to a touchable metal case (isolation).
- No garage relay in this enclosure. Power: PoE preferred if wESP32; otherwise USB / 5–12 V.

## Out of scope for design

Firmware, HomeKit pairing, HA automation, MQTT. Leave wiring pin maps to the firmware agent unless volumes are needed for cable clearance.
