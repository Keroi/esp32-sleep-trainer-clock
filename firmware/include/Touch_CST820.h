#pragma once

#include <Arduino.h>
#include "I2C_Driver.h"
#include "TCA9554PWR.h"

#define CST820_ADDR              0x15
#define CST820_INT_PIN           16
#define CST820_LCD_TOUCH_MAX_POINTS 1

enum GESTURE {
    NONE         = 0x00,
    SWIPE_UP     = 0x01,
    SWIPE_DOWN   = 0x02,
    SWIPE_LEFT   = 0x03,
    SWIPE_RIGHT  = 0x04,
    SINGLE_CLICK = 0x05,
    DOUBLE_CLICK = 0x0B,
    LONG_PRESS   = 0x0C
};

#define CST820_REG_Mode          0x00
#define CST820_REG_GestureID     0x01
#define CST820_REG_Version       0x15
#define CST820_REG_ChipID        0xA7
#define CST820_REG_ProjID        0xA8
#define CST820_REG_FwVersion     0xA9
#define CST820_REG_AutoSleepTime 0xF9
#define CST820_REG_DisAutoSleep  0xFE

struct CST820_Touch {
    uint8_t points;
    GESTURE gesture;
    uint16_t x;
    uint16_t y;
};

extern CST820_Touch touch_data;

bool Touch_Init(void);
void CST820_Touch_Reset(void);
void CST820_AutoSleep(bool sleepEnabled);
bool CST820_Read_cfg(void);
bool Touch_Read_Data(void);
