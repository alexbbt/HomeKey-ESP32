#pragma once
#include "esp_timer.h"
#include "app_event_loop.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <cstdint>
#include <expected>
#include <map>
#include "GPIOAllocator.hpp"

class ConfigManager;
class Pixel;
namespace espConfig { struct actions_config_t; }

/**
 * @class HardwareManager
 * @brief Manages all low-level hardware interactions (GPIO, NeoPixels, etc.).
 *
 * This class provides a high-level API for controlling physical hardware. It abstracts
 * away pin numbers, active high/low logic, and the implementation details of
 * providing user feedback (e.g., blinking an LED or lighting a NeoPixel).
 */
class HardwareManager {
public:
    /**
     * Connectivity ladder shown on the NeoPixel until auth overlays run.
     * NoLink: flash amber; HasIp: solid amber; Ready: idle blue; SetupAP: flash magenta.
     */
    enum class ConnectivityStatus : uint8_t {
        NoLink = 0,
        HasIp = 1,
        Ready = 2,
        SetupAP = 3,
    };

    /**
     * @brief Constructs the HardwareManager.
     * @param configManager Reference to the application configuration manager.
     */
    HardwareManager(const espConfig::actions_config_t &);
    /**
 * @brief Unsubscribes the manager's event listeners from the global EventBus.
 *
 * Ensures the HardwareManager's subscribers for hardware actions, NFC events,
 * and GPIO pin events are removed from the EventBus before destruction.
 */
~HardwareManager() = default;

    /**
     * @brief Initializes all hardware pins and starts background tasks for feedback.
     */
    void begin();

    /**
     * @brief Sets the physical output for the lock mechanism (e.g., relay or motor driver).
     * @param state The desired lock state (e.g., lockStates::LOCKED).
     */
    void setLockOutput(int state);

    /**
     * @brief Triggers a non-blocking visual/audible signal for a successful action.
     */
    void showSuccessFeedback();

    /**
     * @brief Triggers a non-blocking visual/audible signal for a failed action.
     */
    void showFailureFeedback();

    /**
     * @brief Triggers the alternative GPIO pin action.
     */
    void triggerAltAction();

private:
    /**
     * @enum HwEventType
     * @brief Defines the kinds of events processed by the hardware event task.
     */
    enum class HwEventType : uint8_t {
        FEEDBACK_SUCCESS,
        FEEDBACK_FAILURE,
        FEEDBACK_TAG_EVENT,
        LOCK_STATE
    };

    struct HwEvent {
        HwEventType type;
        int state; ///< Desired lock state, valid when type == LOCK_STATE.
    };

    enum class TimerSources : uint8_t {
      GPIO_S,
      GPIO_F,
      TAG_EVENT,
      PIXEL_S,
      PIXEL_F,
      PIXEL_TAG_EVENT,
      PIXEL_KEYPRESS,
      PIXEL_STATUS_FLASH,
      ALT_GPIO,
      ALT_GPIO_INIT
    };

    struct TimerContext {
        HardwareManager* hw_manager;
        TimerSources timer_source;
    };

    // --- FreeRTOS Task Management ---
    static void hwEventTaskEntry(void* instance);
    void hwEventTask();
    void runFeedbackSequence(HwEventType type);
    void applyLockState(int state);
    void setIdlePixel();
    void restoreStatusPixel();
    void applyConnectivityPixel(bool allow_interrupt_auth = false);
    void recomputeConnectivityStatus();
    void setConnectivityStatus(ConnectivityStatus status);
    void startStatusFlash();
    void stopStatusFlash();
    void statusRgb(uint8_t& r, uint8_t& g, uint8_t& b) const;
    void showKeypressDip();
    bool authPixelFeedbackActive() const;
    void subscribeConnectivityEvents();

    static void initiator_task_entry(void* arg);
    void initiator_task();
    static void IRAM_ATTR initiator_isr_handler(void* arg);

    static void handleTimer(void *instance);
    
    // --- Member Variables ---
    const espConfig::actions_config_t& m_miscConfig;

    Pixel* m_pixel = nullptr;
  
    esp_timer_handle_t m_gpioSuccessTimer;
    esp_timer_handle_t m_gpioFailTimer;
    esp_timer_handle_t m_tagEventTimer;
    esp_timer_handle_t m_pixelSuccessTimer;
    esp_timer_handle_t m_pixelFailTimer;
    esp_timer_handle_t m_pixelTagEventTimer;
    esp_timer_handle_t m_pixelKeypressTimer = nullptr;
    esp_timer_handle_t m_pixelStatusFlashTimer = nullptr;
    esp_timer_handle_t m_altActionTimer;
    esp_timer_handle_t m_altActionInitTimer;

    TaskHandle_t m_hwEventTaskHandle;
    QueueHandle_t m_hwEventQueue;

    TaskHandle_t m_initiatorTaskHandle = nullptr;
    QueueHandle_t m_initiatorQueue = nullptr;

    bool m_altActionArmed = false;

    ConnectivityStatus m_connectivityStatus = ConnectivityStatus::NoLink;
    bool m_wifiHasIp = false;
    bool m_ethHasIp = false;
    bool m_mqttReady = false; // connected, or MQTT not configured
    bool m_setupAp = false;
    bool m_statusFlashOn = true;

    // Timer contexts (non-static to handle re-initialization correctly)
    TimerContext m_gpioS_context;
    TimerContext m_gpioF_context;
    TimerContext m_tagEvent_context;
    TimerContext m_pixelS_context;
    TimerContext m_pixelF_context;
    TimerContext m_pixelTagEvent_context;
    TimerContext m_pixelKeypress_context;
    TimerContext m_pixelStatusFlash_context;
    TimerContext m_altAction_context;
    TimerContext m_altActionInit_context;

    static const char* TAG;
    static HardwareManager* s_instance;

    AppEventLoop::SubscriptionHandle m_hardware_action_event;
    AppEventLoop::SubscriptionHandle m_nfc_event;
    AppEventLoop::SubscriptionHandle m_auth_feedback_event;
    AppEventLoop::SubscriptionHandle m_keypress_event;
    AppEventLoop::SubscriptionHandle m_gpio_pin_event;
    AppEventLoop::SubscriptionHandle m_eth_got_ip;
    AppEventLoop::SubscriptionHandle m_eth_lost_ip;
    AppEventLoop::SubscriptionHandle m_eth_disconnected;
    AppEventLoop::SubscriptionHandle m_eth_stopped;
    AppEventLoop::SubscriptionHandle m_wifi_got_ip;
    AppEventLoop::SubscriptionHandle m_wifi_lost_ip;
    AppEventLoop::SubscriptionHandle m_wifi_setup_ap;
    AppEventLoop::SubscriptionHandle m_mqtt_status;

    enum PinFunctions {
      ACTION,
      SUCCESS,
      FAIL,
      PIXEL,
      ALT_ACTION,
      ALT_ACTION_INIT,
      ALT_ACTION_LED,
      TAG_EVENT
    };
    static constexpr const char* pin_function_str(PinFunctions fn) {
      switch (fn) {
        case ACTION:         return "ACTION";
        case SUCCESS:        return "SUCCESS";
        case FAIL:           return "FAIL";
        case PIXEL:          return "PIXEL";
        case ALT_ACTION:     return "ALT_ACTION";
        case ALT_ACTION_INIT: return "ALT_ACTION_INIT";
        case ALT_ACTION_LED: return "ALT_ACTION_LED";
        case TAG_EVENT:      return "TAG_EVENT";
      }
      return "Unknown";
    }

    std::map<PinFunctions, std::expected<GPIOAllocator::GPIOLease, GPIOAllocator::GPIOAllocatorError>> pinAllocations;

    // True when the entry holds a usable pin. acquire() succeeds for the
    // 255 "no pin" sentinel with an empty lease, so has_value() alone is not
    // enough to gate hardware access.
    static bool live(const std::expected<GPIOAllocator::GPIOLease, GPIOAllocator::GPIOAllocatorError>& e) {
      return e.has_value() && e->valid();
    }
    bool isr_service_installed;
};
