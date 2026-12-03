#pragma once
#include <Wire.h>
#include <stdint.h>

#define I2C_SCL_PIN 7
#define I2C_SDA_PIN 15

void I2C_Init(void);
bool I2C_Read(uint8_t driverAddr, uint8_t regAddr, uint8_t* regData, size_t length);
bool I2C_Write(uint8_t driverAddr, uint8_t regAddr, const uint8_t* regData, size_t length);
