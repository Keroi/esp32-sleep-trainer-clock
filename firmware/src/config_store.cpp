#include "config_store.h"
#include <ArduinoJson.h>
#include <esp_partition.h>

struct __attribute__((packed)) ClockDataHeader {
    char magic[4];
    uint32_t version;
    uint32_t json_len;
    uint32_t img_mask;
};

static const void* s_mappedPtr = nullptr;
static esp_partition_mmap_handle_t s_mmapHandle = 0;
static lv_img_dsc_t s_images[IMG_SLOT_COUNT];
static bool s_imagePresent[IMG_SLOT_COUNT] = {false, false, false, false};

static const uint32_t s_slotOffsets[IMG_SLOT_COUNT] = {
    CLOCK_OFFSET_DAY,
    CLOCK_OFFSET_NAP,
    CLOCK_OFFSET_EVENING,
    CLOCK_OFFSET_NIGHT
};

static uint32_t fnv1a32(const uint8_t* data, size_t len) {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < len; ++i) {
        hash ^= data[i];
        hash *= 16777619u;
    }
    return hash;
}

static uint8_t clampBrightness(int value, uint8_t fallback) {
    if (value < 1 || value > 100) return fallback;
    return static_cast<uint8_t>(value);
}

static ClockState parseStateName(const char* name, ClockState fallback) {
    if (name == nullptr) return fallback;
    if (strcmp(name, "day") == 0)     return STATE_DAY;
    if (strcmp(name, "nap") == 0)     return STATE_NAP;
    if (strcmp(name, "evening") == 0) return STATE_EVENING;
    if (strcmp(name, "night") == 0)   return STATE_NIGHT;
    if (strcmp(name, "off") == 0)     return STATE_OFF;
    return fallback;
}

bool ConfigStore_Init(ClockConfig& outConfig) {
    outConfig = ClockConfig();

    const esp_partition_t* part = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA,
        static_cast<esp_partition_subtype_t>(0x80),
        "clockdata"
    );

    if (part == nullptr) {
        Serial.println("[ConfigStore] Partition 'clockdata' not found.");
        return false;
    }

    esp_err_t err = esp_partition_mmap(
        part,
        0,
        part->size,
        ESP_PARTITION_MMAP_DATA,
        &s_mappedPtr,
        &s_mmapHandle
    );

    if (err != ESP_OK || s_mappedPtr == nullptr) {
        Serial.printf("[ConfigStore] esp_partition_mmap failed: %d\n", err);
        return false;
    }

    const auto* header = reinterpret_cast<const ClockDataHeader*>(s_mappedPtr);
    if (memcmp(header->magic, CLOCKDATA_MAGIC, 4) != 0 ||
        header->version != CLOCKDATA_VERSION ||
        header->json_len == 0 ||
        header->json_len > CLOCKDATA_JSON_MAX) {
        Serial.println("[ConfigStore] Partition empty or invalid header.");
        return false;
    }

    const char* jsonStart = reinterpret_cast<const char*>(s_mappedPtr) + CLOCKDATA_HEADER_SIZE;
    outConfig.configHash = fnv1a32(reinterpret_cast<const uint8_t*>(jsonStart), header->json_len);

    JsonDocument doc;
    DeserializationError jsonErr = deserializeJson(doc, jsonStart, header->json_len);
    if (jsonErr) {
        Serial.printf("[ConfigStore] JSON parse error: %s\n", jsonErr.c_str());
        return false;
    }

    outConfig.wifiSsid          = doc["wifi"]["ssid"] | "";
    outConfig.wifiPassword      = doc["wifi"]["password"] | "";

    outConfig.mqttEnabled       = doc["mqtt"]["enabled"] | false;
    outConfig.mqttServer        = doc["mqtt"]["server"] | "";
    outConfig.mqttPort          = doc["mqtt"]["port"] | 1883;
    outConfig.mqttUser          = doc["mqtt"]["user"] | "";
    outConfig.mqttPassword      = doc["mqtt"]["password"] | "";
    outConfig.mqttTopic         = doc["mqtt"]["topic"] | "sleepclock/set";

    outConfig.manualModeDefault = doc["manual"]["default_active"] | true;
    outConfig.allowModeToggle   = doc["manual"]["allow_toggle"] | true;
    outConfig.napEnabled        = doc["modes"]["nap_enabled"] | true;
    outConfig.eveningEnabled    = doc["modes"]["evening_enabled"] | true;

    outConfig.durationDayMin     = doc["durations"]["day_min"] | 120;
    outConfig.durationNapMin     = doc["durations"]["nap_min"] | 120;
    outConfig.durationEveningMin = doc["durations"]["evening_min"] | 30;
    outConfig.durationNightMin   = doc["durations"]["night_min"] | 660;

    outConfig.nextAfterDay     = parseStateName(doc["transitions"]["day"] | "off", STATE_OFF);
    outConfig.nextAfterNap     = parseStateName(doc["transitions"]["nap"] | "off", STATE_OFF);
    outConfig.nextAfterEvening = parseStateName(doc["transitions"]["evening"] | "night", STATE_NIGHT);
    outConfig.nextAfterNight   = parseStateName(doc["transitions"]["night"] | "day", STATE_DAY);

    outConfig.brightnessDay     = clampBrightness(doc["brightness"]["day"] | 15, 15);
    outConfig.brightnessNap     = clampBrightness(doc["brightness"]["nap"] | 5, 5);
    outConfig.brightnessEvening = clampBrightness(doc["brightness"]["evening"] | 15, 15);
    outConfig.brightnessNight   = clampBrightness(doc["brightness"]["night"] | 5, 5);

    const auto* baseBytes = reinterpret_cast<const uint8_t*>(s_mappedPtr);
    for (int i = 0; i < IMG_SLOT_COUNT; ++i) {
        if ((header->img_mask & (1u << i)) && (s_slotOffsets[i] + CLOCK_IMG_SIZE <= part->size)) {
            s_images[i].header.always_zero = 0;
            s_images[i].header.w = CLOCK_IMG_WIDTH;
            s_images[i].header.h = CLOCK_IMG_HEIGHT;
            s_images[i].header.cf = LV_IMG_CF_TRUE_COLOR;
            s_images[i].data_size = CLOCK_IMG_SIZE;
            s_images[i].data = baseBytes + s_slotOffsets[i];
            s_imagePresent[i] = true;
        }
    }

    outConfig.valid = true;
    Serial.printf("[ConfigStore] Config loaded (img_mask=0x%02X, mqtt=%d, manual_default=%d)\n",
                  header->img_mask, outConfig.mqttEnabled, outConfig.manualModeDefault);
    return true;
}

const lv_img_dsc_t* ConfigStore_GetImage(ImageSlot slot) {
    if (slot < 0 || slot >= IMG_SLOT_COUNT) return nullptr;
    return s_imagePresent[slot] ? &s_images[slot] : nullptr;
}
