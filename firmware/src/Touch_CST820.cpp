#include "Touch_CST820.h"
#include <stdio.h>

CST820_Touch touch_data = {0, NONE, 0, 0};

bool Touch_Init(void) {
    pinMode(CST820_INT_PIN, INPUT_PULLUP);
    CST820_Touch_Reset();
    CST820_AutoSleep(false);
    return CST820_Read_cfg();
}

void CST820_Touch_Reset(void) {
    Set_EXIO(EXIO_PIN2, EXIO_LOW);
    vTaskDelay(pdMS_TO_TICKS(10));
    Set_EXIO(EXIO_PIN2, EXIO_HIGH);
    vTaskDelay(pdMS_TO_TICKS(50));
}

bool CST820_Read_cfg(void) {
    uint8_t ver = 0;
    uint8_t idBuf[3] = {0, 0, 0};
    bool ok1 = I2C_Read(CST820_ADDR, CST820_REG_Version, &ver, 1);
    bool ok2 = I2C_Read(CST820_ADDR, CST820_REG_ChipID, idBuf, 3);
    printf("TouchPad_Version:0x%02x | ChipID:0x%02x ProjID:0x%02x FwVersion:0x%02x\r\n",
           ver, idBuf[0], idBuf[1], idBuf[2]);
    return ok1 && ok2;
}

void CST820_AutoSleep(bool sleepEnabled) {
    CST820_Touch_Reset();
    uint8_t val = sleepEnabled ? 0x00 : 0xFF;
    I2C_Write(CST820_ADDR, CST820_REG_DisAutoSleep, &val, 1);
}

bool Touch_Read_Data(void) {
    uint8_t buf[6] = {0};
    if (!I2C_Read(CST820_ADDR, CST820_REG_GestureID, buf, sizeof(buf))) {
        return false;
    }

    if (buf[0] != 0x00) {
        touch_data.gesture = static_cast<GESTURE>(buf[0]);
    }
    if (buf[1] != 0x00) {
        uint8_t pts = buf[1];
        if (pts > CST820_LCD_TOUCH_MAX_POINTS) {
            pts = CST820_LCD_TOUCH_MAX_POINTS;
        }
        touch_data.points = pts;
        touch_data.x = static_cast<uint16_t>(((buf[2] & 0x0Fu) << 8) | buf[3]);
        touch_data.y = static_cast<uint16_t>(((buf[4] & 0x0Fu) << 8) | buf[5]);
    }
    return true;
}
