#include "I2C_Driver.h"

void I2C_Init(void) {
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
}

bool I2C_Read(uint8_t driverAddr, uint8_t regAddr, uint8_t* regData, size_t length) {
    Wire.beginTransmission(driverAddr);
    Wire.write(regAddr);
    if (Wire.endTransmission(true) != 0) {
        return false;
    }
    size_t received = Wire.requestFrom(driverAddr, length);
    if (received != length) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        regData[i] = static_cast<uint8_t>(Wire.read());
    }
    return true;
}

bool I2C_Write(uint8_t driverAddr, uint8_t regAddr, const uint8_t* regData, size_t length) {
    Wire.beginTransmission(driverAddr);
    Wire.write(regAddr);
    for (size_t i = 0; i < length; ++i) {
        Wire.write(regData[i]);
    }
    return Wire.endTransmission(true) == 0;
}
