#include "vl53l0x_simple.h"

// Helper: Write single byte to register
static void VL53L0X_WriteReg(VL53L0X_Dev *dev, uint8_t reg, uint8_t value) {
    HAL_I2C_Mem_Write(dev->hi2c, dev->address, reg, I2C_MEMADD_SIZE_8BIT, &value, 1, 100);
}

// Helper: Read single byte from register
static uint8_t VL53L0X_ReadReg(VL53L0X_Dev *dev, uint8_t reg) {
    uint8_t value = 0;
    HAL_I2C_Mem_Read(dev->hi2c, dev->address, reg, I2C_MEMADD_SIZE_8BIT, &value, 1, 100);
    return value;
}

uint8_t VL53L0X_Init(VL53L0X_Dev *dev, I2C_HandleTypeDef *hi2c) {
    dev->hi2c = hi2c;
    dev->address = VL53L0X_ADDR;

    // 1. Check if device is ready
    if (HAL_I2C_IsDeviceReady(dev->hi2c, dev->address, 5, 100) != HAL_OK) {
        return 0; // Device not found
    }

    // 2. Read ID (Should be 0xEE)
    dev->model_id = VL53L0X_ReadReg(dev, VL53L0X_REG_IDENTIFICATION_MODEL_ID);
    dev->revision_id = VL53L0X_ReadReg(dev, VL53L0X_REG_IDENTIFICATION_REVISION_ID);

    if (dev->model_id != 0xEE) {
        return 0; // Invalid ID
    }

    // 3. Simplified Data Init (Magic sequence usually handled by ST API)
    // This sets the sensor to standard mode for basic ranging.
    VL53L0X_WriteReg(dev, 0x88, 0x00);
    VL53L0X_WriteReg(dev, 0x80, 0x01);
    VL53L0X_WriteReg(dev, 0xFF, 0x01);
    VL53L0X_WriteReg(dev, 0x00, 0x00);
    VL53L0X_WriteReg(dev, 0x91, 0x3C);
    VL53L0X_WriteReg(dev, 0x00, 0x01);
    VL53L0X_WriteReg(dev, 0xFF, 0x00);
    VL53L0X_WriteReg(dev, 0x80, 0x00);

    return 1; // Success
}

uint16_t VL53L0X_ReadDistance(VL53L0X_Dev *dev) {
    uint8_t val = 0;
    uint8_t cnt = 0;

    // 1. Start Single Range Measurement
    VL53L0X_WriteReg(dev, 0x80, 0x01);
    VL53L0X_WriteReg(dev, 0xFF, 0x01);
    VL53L0X_WriteReg(dev, 0x00, 0x00);
    VL53L0X_WriteReg(dev, 0x91, 0x3C);
    VL53L0X_WriteReg(dev, 0x00, 0x01);
    VL53L0X_WriteReg(dev, 0xFF, 0x00);
    VL53L0X_WriteReg(dev, 0x80, 0x00);

    VL53L0X_WriteReg(dev, VL53L0X_REG_SYSRANGE_START, 0x01);

    // 2. Wait for measurement to complete (Polling)
    // We check bit 0 of RESULT_INTERRUPT_STATUS (0x13)
    do {
        val = VL53L0X_ReadReg(dev, VL53L0X_REG_RESULT_INTERRUPT_STATUS);
        cnt++;
        HAL_Delay(1); 
    } while ((val & 0x07) == 0 && cnt < 100); 
    
    // 3. Read Data (0x1E is MSB, 0x1F is LSB - total range in mm)
    // Note: The standard API adds +10 to the register address usually (0x1E)
    // Depending on the mode, result might be at 0x14 + 10 bytes = 0x1E
    
    uint8_t range_high = VL53L0X_ReadReg(dev, 0x1E);
    uint8_t range_low  = VL53L0X_ReadReg(dev, 0x1F);
    
    uint16_t distance_mm = (range_high << 8) | range_low;

    // 4. Clear Interrupt
    VL53L0X_WriteReg(dev, 0x0B, 0x01);

    return distance_mm;
}
