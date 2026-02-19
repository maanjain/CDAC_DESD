#ifndef VL53L0X_SIMPLE_H
#define VL53L0X_SIMPLE_H

#include "stm32f4xx_hal.h"

// Default I2C Address (0x29 shifted left by 1 for HAL = 0x52)
#define VL53L0X_ADDR  0x52

// Register Definitions
#define VL53L0X_REG_IDENTIFICATION_MODEL_ID         0xC0
#define VL53L0X_REG_IDENTIFICATION_REVISION_ID      0xC2
#define VL53L0X_REG_PRE_RANGE_CONFIG_VCSEL_PERIOD   0x50
#define VL53L0X_REG_FINAL_RANGE_CONFIG_VCSEL_PERIOD 0x70
#define VL53L0X_REG_SYSRANGE_START                  0x00
#define VL53L0X_REG_RESULT_INTERRUPT_STATUS         0x13
#define VL53L0X_REG_RESULT_RANGE_STATUS             0x14

// Setup structure
typedef struct {
    I2C_HandleTypeDef *hi2c;
    uint8_t address;
    uint8_t revision_id;
    uint8_t model_id;
} VL53L0X_Dev;

// Functions
uint8_t VL53L0X_Init(VL53L0X_Dev *dev, I2C_HandleTypeDef *hi2c);
uint16_t VL53L0X_ReadDistance(VL53L0X_Dev *dev);

#endif
