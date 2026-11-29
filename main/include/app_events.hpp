#pragma once
#include "esp_event.h"

ESP_EVENT_DECLARE_BASE(LOCK_EVENT);
enum {
    LOCK_STATE_CHANGED,
    LOCK_UPDATE_STATE,
    LOCK_TARGET_STATE_CHANGED,
    LOCK_OVERRIDE_STATE,
};

ESP_EVENT_DECLARE_BASE(NFC_EVENT);
enum {
    NFC_TAP_EVENT,
    NFC_STATUS_CHANGED,
};

ESP_EVENT_DECLARE_BASE(HK_EVENT);
enum {
    HK_INTERNAL_EVENT,
};

ESP_EVENT_DECLARE_BASE(HW_EVENT);
enum {
    HW_ACTION,
    HW_ALT_ACTION,
    HW_CONFIG_CHANGED,
    HW_AUTH_FEEDBACK, // payload: one uint8_t, 1 = success, 0 = failure
};

ESP_EVENT_DECLARE_BASE(MQTT_EVENT);
enum {
    MQTT_STATUS_CHANGED,
};

// ETH_EVENT is taken by esp_eth (esp_eth_com.h), hence the APP_ prefix.
ESP_EVENT_DECLARE_BASE(ETH_APP_EVENT);
enum {
    ETH_STARTED,
    ETH_GOT_IP,
    ETH_LOST_IP,
    ETH_DISCONNECTED,
    ETH_STOPPED,
};

// WIFI_EVENT is taken by esp_wifi; APP_ prefix mirrors ETH_APP_EVENT.
ESP_EVENT_DECLARE_BASE(WIFI_APP_EVENT);
enum {
    WIFI_GOT_IP,
    WIFI_LOST_IP,
    WIFI_SETUP_AP_STARTED, // captive portal softAP is up
};

ESP_EVENT_DECLARE_BASE(KEYPAD_EVENT);
enum {
    KEYPAD_CODE_ENTERED,
    KEYPAD_DOORBELL,
    KEYPAD_KEY_PRESSED, // any recognized key; used for press acknowledgement feedback
    KEYPAD_AUTH_SUCCESS, // payload: EventKeypadAuth (access code identifier)
    KEYPAD_CLEAR_PRESSED, // '*' with empty buffer — intentional clear/close action
};
