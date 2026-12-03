#include "TCA9554PWR.h"
#include <stdio.h>

uint8_t I2C_Read_EXIO(uint8_t reg) {
    uint8_t val = 0;
    if (!I2C_Read(TCA9554_ADDRESS, reg, &val, 1)) {
        printf("[TCA9554] I2C read error (reg 0x%02X)\r\n", reg);
    }
    return val;
}

bool I2C_Write_EXIO(uint8_t reg, uint8_t data) {
    if (!I2C_Write(TCA9554_ADDRESS, reg, &data, 1)) {
        printf("[TCA9554] I2C write error (reg 0x%02X)\r\n", reg);
        return false;
    }
    return true;
}

void Mode_EXIO(uint8_t pin, uint8_t state) {
    if (pin < 1 || pin > 8) return;
    uint8_t bitsStatus = I2C_Read_EXIO(TCA9554_CONFIG_REG);
    uint8_t mask = static_cast<uint8_t>(0x01u << (pin - 1));
    uint8_t data = state ? (bitsStatus | mask) : (bitsStatus & ~mask);
    I2C_Write_EXIO(TCA9554_CONFIG_REG, data);
}

void Mode_EXIOS(uint8_t pinState) {
    I2C_Write_EXIO(TCA9554_CONFIG_REG, pinState);
}

uint8_t Read_EXIO(uint8_t pin) {
    if (pin < 1 || pin > 8) return 0;
    uint8_t inputBits = I2C_Read_EXIO(TCA9554_INPUT_REG);
    return (inputBits >> (pin - 1)) & 0x01u;
}

uint8_t Read_EXIOS(uint8_t reg) {
    return I2C_Read_EXIO(reg);
}

void Set_EXIO(uint8_t pin, uint8_t state) {
    if (state > 1 || pin < 1 || pin > 8) return;
    uint8_t bitsStatus = Read_EXIOS(TCA9554_OUTPUT_REG);
    uint8_t mask = static_cast<uint8_t>(0x01u << (pin - 1));
    uint8_t data = (state == EXIO_HIGH) ? (bitsStatus | mask) : (bitsStatus & ~mask);
    I2C_Write_EXIO(TCA9554_OUTPUT_REG, data);
}

void Set_EXIOS(uint8_t pinState) {
    I2C_Write_EXIO(TCA9554_OUTPUT_REG, pinState);
}

void Set_Toggle(uint8_t pin) {
    uint8_t bitsStatus = Read_EXIO(pin);
    Set_EXIO(pin, bitsStatus ? EXIO_LOW : EXIO_HIGH);
}

void TCA9554PWR_Init(uint8_t pinState) {
    Mode_EXIOS(pinState);
}
