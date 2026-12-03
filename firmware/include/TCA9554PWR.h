#pragma once

#include <stdint.h>
#include "I2C_Driver.h"

#define TCA9554_ADDRESS      0x20
#define TCA9554_INPUT_REG    0x00
#define TCA9554_OUTPUT_REG   0x01
#define TCA9554_POLARITY_REG 0x02
#define TCA9554_CONFIG_REG   0x03

constexpr uint8_t EXIO_LOW  = 0;
constexpr uint8_t EXIO_HIGH = 1;

#define EXIO_PIN1 1
#define EXIO_PIN2 2
#define EXIO_PIN3 3
#define EXIO_PIN4 4
#define EXIO_PIN5 5
#define EXIO_PIN6 6
#define EXIO_PIN7 7
#define EXIO_PIN8 8

uint8_t I2C_Read_EXIO(uint8_t reg);
bool I2C_Write_EXIO(uint8_t reg, uint8_t data);

void Mode_EXIO(uint8_t pin, uint8_t state);
void Mode_EXIOS(uint8_t pinState);

uint8_t Read_EXIO(uint8_t pin);
uint8_t Read_EXIOS(uint8_t reg = TCA9554_INPUT_REG);

void Set_EXIO(uint8_t pin, uint8_t state);
void Set_EXIOS(uint8_t pinState);
void Set_Toggle(uint8_t pin);

void TCA9554PWR_Init(uint8_t pinState = 0x00);
