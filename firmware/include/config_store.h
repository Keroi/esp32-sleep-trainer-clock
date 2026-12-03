#pragma once

#include <Arduino.h>
#include <lvgl.h>

#define CLOCKDATA_MAGIC       "SCLK"
#define CLOCKDATA_VERSION     1
#define CLOCKDATA_HEADER_SIZE 16
#define CLOCKDATA_JSON_MAX    4080

#define CLOCK_IMG_WIDTH       480
#define CLOCK_IMG_HEIGHT      480
#define CLOCK_IMG_SIZE        (CLOCK_IMG_WIDTH * CLOCK_IMG_HEIGHT * 2) // 460800 bytes (RGB565)
#define CLOCK_IMG_STRIDE      0x71000                                   // 4KB-aligned slot stride

#define CLOCK_OFFSET_DAY      0x001000
#define CLOCK_OFFSET_NAP      0x072000
#define CLOCK_OFFSET_EVENING  0x0E3000
#define CLOCK_OFFSET_NIGHT    0x154000

enum ImageSlot {
    IMG_SLOT_DAY = 0,
    IMG_SLOT_NAP = 1,
    IMG_SLOT_EVENING = 2,
    IMG_SLOT_NIGHT = 3,
    IMG_SLOT_COUNT = 4
};

enum ClockState {
    STATE_INIT = 0,
    STATE_DAY,
    STATE_NAP,
    STATE_EVENING,
    STATE_NIGHT,
    STATE_OFF
};

struct ClockConfig {
    bool valid = false;
    uint32_t configHash = 0;

    // Wi-Fi
    String wifiSsid;
    String wifiPassword;

    // MQTT
    bool mqttEnabled = false;
    String mqttServer;
    uint16_t mqttPort = 1883;
    String mqttUser;
    String mqttPassword;
    String mqttTopic = "sleepclock/set";

    // Modes
    bool manualModeDefault = true;
    bool allowModeToggle = true;
    bool napEnabled = true;
    bool eveningEnabled = true;

    // Manual / vacation mode durations (in minutes, 0 = disabled)
    uint32_t durationDayMin = 120;      // 2h
    uint32_t durationNapMin = 120;      // 2h
    uint32_t durationEveningMin = 30;   // 30m
    uint32_t durationNightMin = 660;    // 11h

    // Target state after timer expires
    ClockState nextAfterDay = STATE_OFF;
    ClockState nextAfterNap = STATE_OFF;
    ClockState nextAfterEvening = STATE_NIGHT;
    ClockState nextAfterNight = STATE_DAY;

    // Default brightness per state (1..100)
    uint8_t brightnessDay = 15;
    uint8_t brightnessNap = 5;
    uint8_t brightnessEvening = 15;
    uint8_t brightnessNight = 5;
};

bool ConfigStore_Init(ClockConfig& outConfig);
const lv_img_dsc_t* ConfigStore_GetImage(ImageSlot slot);
