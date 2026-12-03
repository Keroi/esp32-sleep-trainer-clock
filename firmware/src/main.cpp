#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>

#include "I2C_Driver.h"
#include "TCA9554PWR.h"
#include "Display_ST7701.h"
#include "Touch_CST820.h"
#include "LVGL_Driver.h"
#include "config_store.h"

// =========================================================================
// State & Configuration
// =========================================================================
static ClockConfig config;
static Preferences preferences;
static bool manualMode = true;

static WiFiClient espClient;
static PubSubClient mqttClient(espClient);
static String mqttClientId;
static uint32_t lastWifiAttempt = 0;
static uint32_t lastMqttAttempt = 0;
static uint8_t lastWifiDisconnectReason = 0;

static lv_obj_t* backgroundImage = nullptr;
static lv_obj_t* statusLabel = nullptr;

static ClockState currentState = STATE_INIT;
static uint32_t stateStartTime = 0;
static uint32_t touchStartTime = 0;
static bool touchActive = false;
static bool longPressHandled = false;
static uint32_t statusBannerUntil = 0;
static bool pendingInitialOff = false;

static constexpr uint32_t LONG_PRESS_MS = 3000;
static constexpr uint32_t BANNER_DURATION_MS = 4000;
static constexpr uint32_t WIFI_RETRY_MS = 15000;
static constexpr uint32_t MQTT_RETRY_MS = 10000;

// =========================================================================
// UI Helpers
// =========================================================================
static void showStatusBanner(const char* text, uint32_t durationMs = BANNER_DURATION_MS) {
    if (statusLabel == nullptr) {
        statusLabel = lv_label_create(lv_scr_act());
        lv_obj_set_style_text_color(statusLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
        lv_obj_set_style_text_align(statusLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
        lv_obj_set_style_bg_color(statusLabel, lv_color_hex(0x000000), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(statusLabel, LV_OPA_80, LV_PART_MAIN);
        lv_obj_set_style_radius(statusLabel, 12, LV_PART_MAIN);
        lv_obj_set_style_pad_hor(statusLabel, 14, LV_PART_MAIN);
        lv_obj_set_style_pad_ver(statusLabel, 8, LV_PART_MAIN);
        lv_obj_align(statusLabel, LV_ALIGN_CENTER, 0, 0);
    }
    lv_label_set_text(statusLabel, text);
    lv_obj_move_foreground(statusLabel);
    statusBannerUntil = (durationMs > 0) ? (millis() + durationMs) : 0;
}

static void hideStatusBanner() {
    if (statusLabel != nullptr) {
        lv_obj_del(statusLabel);
        statusLabel = nullptr;
    }
    statusBannerUntil = 0;
}

static uint8_t defaultBrightnessFor(ClockState state) {
    switch (state) {
        case STATE_DAY:     return config.brightnessDay;
        case STATE_NAP:     return config.brightnessNap;
        case STATE_EVENING: return config.brightnessEvening;
        case STATE_NIGHT:   return config.brightnessNight;
        default:            return 0;
    }
}

static const lv_img_dsc_t* imageForState(ClockState state) {
    switch (state) {
        case STATE_DAY:     return ConfigStore_GetImage(IMG_SLOT_DAY);
        case STATE_NAP:     return ConfigStore_GetImage(IMG_SLOT_NAP);
        case STATE_EVENING: return ConfigStore_GetImage(IMG_SLOT_EVENING);
        case STATE_NIGHT:   return ConfigStore_GetImage(IMG_SLOT_NIGHT);
        default:            return nullptr;
    }
}

static void applyState(ClockState newState, int brightness) {
    pendingInitialOff = false;

    if (currentState != newState || currentState == STATE_INIT) {
        currentState = newState;
        const lv_img_dsc_t* img = imageForState(currentState);
        if (img != nullptr) {
            lv_img_set_src(backgroundImage, img);
            lv_obj_clear_flag(backgroundImage, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(backgroundImage, LV_OBJ_FLAG_HIDDEN);
        }
    }

    stateStartTime = millis();

    if (currentState == STATE_OFF) {
        Set_Backlight(0);
        Serial.println("[State] OFF");
    } else {
        if (brightness < 1) brightness = 1;
        if (brightness > 100) brightness = 100;
        Set_Backlight(static_cast<uint8_t>(brightness));
        Serial.printf("[State] %d | Brightness: %d%%\n", currentState, brightness);
    }
}

static ClockState nextManualState(ClockState state) {
    switch (state) {
        case STATE_INIT:
        case STATE_OFF:
            return STATE_DAY;
        case STATE_DAY:
            if (config.napEnabled) return STATE_NAP;
            if (config.eveningEnabled) return STATE_EVENING;
            return STATE_NIGHT;
        case STATE_NAP:
            if (config.eveningEnabled) return STATE_EVENING;
            return STATE_NIGHT;
        case STATE_EVENING:
            return STATE_NIGHT;
        case STATE_NIGHT:
            return STATE_OFF;
        default:
            return STATE_DAY;
    }
}

// =========================================================================
// Touch Handling (short tap in manual mode, immediate 3s hold to toggle mode)
// =========================================================================
static void touchEventCallback(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_PRESSED) {
        touchActive = true;
        longPressHandled = false;
        touchStartTime = millis();
    } else if (code == LV_EVENT_PRESSING) {
        if (touchActive && !longPressHandled && config.allowModeToggle && config.mqttEnabled) {
            if (millis() - touchStartTime >= LONG_PRESS_MS) {
                longPressHandled = true;
                touchActive = false;
                manualMode = !manualMode;

                preferences.begin("clock_cfg", false);
                preferences.putBool("manual_mode", manualMode);
                preferences.putUInt("cfg_hash", config.configHash);
                preferences.end();

                showStatusBanner(
                    manualMode ? "MANUAL MODE\nRestarting..." : "MQTT MODE\nRestarting...",
                    0
                );
                Set_Backlight(70);
                Lvgl_Loop();
                delay(1500);
                ESP.restart();
            }
        }
    } else if (code == LV_EVENT_RELEASED) {
        if (touchActive && !longPressHandled && manualMode) {
            ClockState next = nextManualState(currentState);
            applyState(next, defaultBrightnessFor(next));
        }
        touchActive = false;
    } else if (code == LV_EVENT_PRESS_LOST) {
        touchActive = false;
    }
}

// =========================================================================
// MQTT
// =========================================================================
static void mqttCallback(char* topic, byte* payload, unsigned int length) {
    Serial.printf("[MQTT] Message on '%s': %.*s\n", topic, length, reinterpret_cast<const char*>(payload));

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, payload, length);
    if (error) {
        Serial.printf("[MQTT] JSON error: %s\n", error.c_str());
        return;
    }

    const char* modeStr = doc["image"].as<const char*>();
    if (modeStr == nullptr) {
        modeStr = doc["mode"].as<const char*>();
    }
    if (modeStr == nullptr) {
        Serial.println("[MQTT] Missing 'image' or 'mode' field");
        return;
    }

    ClockState targetState = currentState;
    if (strcmp(modeStr, "day") == 0) {
        targetState = STATE_DAY;
    } else if (strcmp(modeStr, "nap") == 0) {
        if (!config.napEnabled) return;
        targetState = STATE_NAP;
    } else if (strcmp(modeStr, "evening") == 0) {
        if (!config.eveningEnabled) return;
        targetState = STATE_EVENING;
    } else if (strcmp(modeStr, "night") == 0) {
        targetState = STATE_NIGHT;
    } else if (strcmp(modeStr, "off") == 0) {
        targetState = STATE_OFF;
    } else {
        Serial.printf("[MQTT] Unknown mode '%s'\n", modeStr);
        return;
    }

    int brightness = !doc["brightness"].isNull()
        ? doc["brightness"].as<int>()
        : static_cast<int>(defaultBrightnessFor(targetState));

    hideStatusBanner();
    applyState(targetState, brightness);
}

static bool reconnectMqtt() {
    if (config.mqttServer.length() == 0) return false;

    bool connected = false;
    if (config.mqttUser.length() > 0) {
        connected = mqttClient.connect(
            mqttClientId.c_str(),
            config.mqttUser.c_str(),
            config.mqttPassword.c_str()
        );
    } else {
        connected = mqttClient.connect(mqttClientId.c_str());
    }

    if (connected) {
        mqttClient.subscribe(config.mqttTopic.c_str());
        Serial.printf("[MQTT] Connected, subscribed to %s\n", config.mqttTopic.c_str());
    } else {
        Serial.printf("[MQTT] Connect failed, rc=%d\n", mqttClient.state());
    }
    return connected;
}

static void onWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
        lastWifiDisconnectReason = info.wifi_sta_disconnected.reason;
        Serial.printf("[WiFi] Disconnected, reason=%u\n", lastWifiDisconnectReason);
    }
}

static void startWifi() {
    if (config.wifiSsid.length() == 0) {
        Serial.println("[WiFi] SSID is empty!");
        return;
    }
    static bool eventRegistered = false;
    if (!eventRegistered) {
        WiFi.onEvent(onWifiEvent);
        eventRegistered = true;
    }
    lastWifiDisconnectReason = 0;
    Serial.printf("[WiFi] Connecting to '%s'...\n", config.wifiSsid.c_str());
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    WiFi.begin(config.wifiSsid.c_str(), config.wifiPassword.c_str());
    lastWifiAttempt = millis();
}

// =========================================================================
// Setup & Loop
// =========================================================================
void setup() {
    Serial.begin(115200);
    delay(300);

    // Hardware initialization (Waveshare ESP32-S3-Touch-LCD-2.1)
    I2C_Init();
    TCA9554PWR_Init(0x00);
    Set_EXIO(EXIO_PIN8, EXIO_LOW);
    LCD_Init();
    Lvgl_Init();
    Set_Backlight(0);

    lv_obj_clean(lv_scr_act());
    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_hex(0x000000), LV_PART_MAIN);
    lv_obj_clear_flag(lv_scr_act(), LV_OBJ_FLAG_SCROLLABLE);

    backgroundImage = lv_img_create(lv_scr_act());
    lv_obj_align(backgroundImage, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(backgroundImage, LV_OBJ_FLAG_HIDDEN);

    // Load config & images from custom flash partition
    if (!ConfigStore_Init(config)) {
        showStatusBanner("Sleep Trainer Clock\n\nNot configured.\nConnect via USB\nand use the Web UI.", 0);
        Set_Backlight(50);
        Lvgl_Loop();
        return;
    }

    // Determine active mode (manual vs MQTT)
    if (!config.mqttEnabled) {
        manualMode = true;
    } else if (!config.allowModeToggle) {
        manualMode = config.manualModeDefault;
    } else {
        preferences.begin("clock_cfg", false);
        uint32_t savedHash = preferences.getUInt("cfg_hash", 0);
        if (savedHash != config.configHash) {
            manualMode = config.manualModeDefault;
            preferences.putBool("manual_mode", manualMode);
            preferences.putUInt("cfg_hash", config.configHash);
        } else {
            manualMode = preferences.getBool("manual_mode", config.manualModeDefault);
        }
        preferences.end();
    }

    // Attach touch handler to the entire 480x480 screen (works even in STATE_OFF)
    lv_obj_add_flag(lv_scr_act(), LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(lv_scr_act(), touchEventCallback, LV_EVENT_ALL, nullptr);

    if (manualMode) {
        applyState(STATE_DAY, config.brightnessDay);
        showStatusBanner("MANUAL MODE\n(Vacation)");
    } else {
        currentState = STATE_OFF;
        pendingInitialOff = true;
        showStatusBanner("MQTT MODE\nConnecting Wi-Fi...", 0);
        Set_Backlight(40);
    }

    Lvgl_Loop();

    // Start Wi-Fi & MQTT if in connected mode
    if (!manualMode && config.mqttEnabled) {
        uint64_t mac = ESP.getEfuseMac();
        char idBuf[32];
        snprintf(idBuf, sizeof(idBuf), "SleepClock-%06X", static_cast<uint32_t>(mac & 0xFFFFFF));
        mqttClientId = idBuf;

        // Keep TCP/MQTT connect timeouts short so touch UI stays responsive if broker is offline
        espClient.setConnectionTimeout(1500);
        mqttClient.setSocketTimeout(2);
        mqttClient.setServer(config.mqttServer.c_str(), config.mqttPort);
        mqttClient.setCallback(mqttCallback);

        startWifi();
        uint32_t wifiStart = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 12000) {
            delay(100);
            Lvgl_Loop();
        }

        char msgBuf[96];
        if (WiFi.status() == WL_CONNECTED) {
            String ip = WiFi.localIP().toString();
            Serial.printf("[WiFi] Connected! IP: %s\n", ip.c_str());

            bool mqttOk = reconnectMqtt();
            lastMqttAttempt = millis();
            if (mqttOk) {
                snprintf(msgBuf, sizeof(msgBuf), "MQTT MODE\n%s\nMQTT OK", ip.c_str());
            } else {
                snprintf(msgBuf, sizeof(msgBuf), "Wi-Fi OK (%s)\nMQTT Err: %d", ip.c_str(), mqttClient.state());
            }
            showStatusBanner(msgBuf, BANNER_DURATION_MS);
        } else {
            Serial.printf("[WiFi] Connection failed, status=%d, reason=%u\n", WiFi.status(), lastWifiDisconnectReason);
            snprintf(msgBuf, sizeof(msgBuf), "Wi-Fi Failed (r=%u)\nCheck SSID / Pass", lastWifiDisconnectReason);
            showStatusBanner(msgBuf, 6000);
        }
        Lvgl_Loop();
    }
}

void loop() {
    Lvgl_Loop();

    if (!config.valid) {
        vTaskDelay(pdMS_TO_TICKS(50));
        return;
    }

    // Auto-hide temporary status banner
    if (statusLabel != nullptr && statusBannerUntil > 0 && static_cast<int32_t>(millis() - statusBannerUntil) >= 0) {
        hideStatusBanner();
        if (pendingInitialOff) {
            pendingInitialOff = false;
            Set_Backlight(0);
        }
    }

    if (manualMode) {
        uint32_t elapsedMin = (millis() - stateStartTime) / 60000UL;
        uint32_t durationMin = 0;
        ClockState targetState = STATE_INIT;

        switch (currentState) {
            case STATE_DAY:
                durationMin = config.durationDayMin;
                targetState = config.nextAfterDay;
                break;
            case STATE_NAP:
                durationMin = config.durationNapMin;
                targetState = config.nextAfterNap;
                break;
            case STATE_EVENING:
                durationMin = config.durationEveningMin;
                targetState = config.nextAfterEvening;
                break;
            case STATE_NIGHT:
                durationMin = config.durationNightMin;
                targetState = config.nextAfterNight;
                break;
            case STATE_OFF:
            default:
                break;
        }

        if (durationMin > 0 && targetState != STATE_INIT && elapsedMin >= durationMin) {
            if ((targetState == STATE_NAP && !config.napEnabled) ||
                (targetState == STATE_EVENING && !config.eveningEnabled)) {
                targetState = STATE_OFF;
            }
            applyState(targetState, defaultBrightnessFor(targetState));
        }
    } else if (config.mqttEnabled) {
        if (WiFi.status() != WL_CONNECTED) {
            if (millis() - lastWifiAttempt >= WIFI_RETRY_MS) {
                Serial.println("[WiFi] Reconnecting...");
                startWifi();
            }
        } else {
            if (!mqttClient.connected()) {
                if (millis() - lastMqttAttempt >= MQTT_RETRY_MS) {
                    lastMqttAttempt = millis();
                    reconnectMqtt();
                }
            } else {
                mqttClient.loop();
            }
        }
    }

    vTaskDelay(pdMS_TO_TICKS(15));
}
