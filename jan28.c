#include "stm32f4xx_hal.h"
#include <stdio.h>

/* ================= HANDLES ================= */
I2C_HandleTypeDef hi2c1;
UART_HandleTypeDef huart2;

/* ================= VL53L0X ================= */
#define VL53L0X_ADDR  0x52  // 7-bit address 0x29, shifted = 0x52

/* Key Registers from Datasheet */
#define VL53L0X_REG_IDENTIFICATION_MODEL_ID         0xC0
#define VL53L0X_REG_IDENTIFICATION_REVISION_ID      0xC2
#define VL53L0X_REG_SYSRANGE_START                  0x00
#define VL53L0X_REG_RESULT_INTERRUPT_STATUS         0x13
#define VL53L0X_REG_RESULT_RANGE_STATUS             0x14
#define VL53L0X_REG_SYSTEM_INTERRUPT_CLEAR          0x0B

/* ================= I2C HELPERS ================= */
uint8_t VL_Read8(uint8_t reg)
{
    uint8_t val = 0;
    HAL_I2C_Mem_Read(&hi2c1, VL53L0X_ADDR, reg, I2C_MEMADD_SIZE_8BIT, &val, 1, 100);
    return val;
}

void VL_Write8(uint8_t reg, uint8_t val)
{
    HAL_I2C_Mem_Write(&hi2c1, VL53L0X_ADDR, reg, I2C_MEMADD_SIZE_8BIT, &val, 1, 100);
}

uint16_t VL_Read16(uint8_t reg)
{
    uint8_t buf[2];
    HAL_I2C_Mem_Read(&hi2c1, VL53L0X_ADDR, reg, I2C_MEMADD_SIZE_8BIT, buf, 2, 100);
    return (buf[0] << 8) | buf[1];  // Big-endian format
}

void VL_Write16(uint8_t reg, uint16_t val)
{
    uint8_t buf[2];
    buf[0] = (val >> 8) & 0xFF;
    buf[1] = val & 0xFF;
    HAL_I2C_Mem_Write(&hi2c1, VL53L0X_ADDR, reg, I2C_MEMADD_SIZE_8BIT, buf, 2, 100);
}

/* ================= I2C SCANNER ================= */
void I2C_Scanner(void)
{
    printf("\r\nScanning I2C bus...\r\n");
    uint8_t found = 0;

    for (uint8_t i = 1; i < 128; i++)
    {
        if (HAL_I2C_IsDeviceReady(&hi2c1, i << 1, 1, 10) == HAL_OK)
        {
            printf("  Found device at 0x%02X (shifted: 0x%02X)\r\n", i, i << 1);
            found = 1;
        }
    }

    if (!found)
    {
        printf("  No I2C devices found!\r\n");
    }
    printf("\r\n");
}

/* ================= VL53L0X INITIALIZATION ================= */
uint8_t VL53L0X_Init(void)
{
    uint8_t val;

    printf("Checking VL53L0X...\r\n");

    // Read Model ID (should be 0xEE per datasheet Table 5)
    val = VL_Read8(VL53L0X_REG_IDENTIFICATION_MODEL_ID);
    printf("Model ID (0xC0): 0x%02X ", val);

    if (val == 0xEE)
    {
        printf("✓\r\n");
    }
    else
    {
        printf("✗ (Expected 0xEE)\r\n");
        printf("\r\nTroubleshooting:\r\n");
        printf("1. Run I2C scanner to find device\r\n");
        printf("2. Check connections:\r\n");
        printf("   - VCC: 2.6V to 3.5V (typically 3.3V)\r\n");
        printf("   - GND: Connected\r\n");
        printf("   - SDA/SCL: Pull-up resistors 2kΩ to 3.3V\r\n");
        printf("   - XSHUT: Connect to 3.3V or leave floating\r\n");
        return 0;
    }

    // Read Revision ID (should be 0x10 per datasheet)
    val = VL_Read8(VL53L0X_REG_IDENTIFICATION_REVISION_ID);
    printf("Revision ID (0xC2): 0x%02X\r\n", val);

    // Data initialization (minimal sequence)
    VL_Write8(0x88, 0x00);
    VL_Write8(0x80, 0x01);
    VL_Write8(0xFF, 0x01);
    VL_Write8(0x00, 0x00);
    val = VL_Read8(0x91);
    VL_Write8(0x00, 0x01);
    VL_Write8(0xFF, 0x00);
    VL_Write8(0x80, 0x00);

    // Set signal rate limit (0.25 MCPS)
    VL_Write16(0x44, 0x0020);

    // Set VCSEL pulse period
    VL_Write8(0x50, 0x08);
    VL_Write8(0x70, 0x04);

    // Set timing budget (33ms default from datasheet)
    VL_Write16(0x71, 0x01FE);
    VL_Write8(0x47, 0x00);
    VL_Write8(0x48, 0xFF);

    printf("VL53L0X initialized ✓\r\n\r\n");
    return 1;
}

/* ================= READ DISTANCE ================= */
uint16_t VL53L0X_ReadDistance(void)
{
    // Start single ranging
    VL_Write8(VL53L0X_REG_SYSRANGE_START, 0x01);

    // Wait for measurement ready (poll interrupt status)
    uint32_t timeout = HAL_GetTick() + 500;
    while (HAL_GetTick() < timeout)
    {
        if (VL_Read8(VL53L0X_REG_RESULT_INTERRUPT_STATUS) & 0x07)
        {
            break;
        }
        HAL_Delay(5);
    }

    // Read range (register 0x14 + 10 = 0x1E, per datasheet)
    uint16_t distance = VL_Read16(0x1E);

    // Clear interrupt
    VL_Write8(VL53L0X_REG_SYSTEM_INTERRUPT_CLEAR, 0x01);

    return distance;
}

/* ================= UART PRINT ================= */
int _write(int file, char *ptr, int len)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)ptr, len, HAL_MAX_DELAY);
    return len;
}

/* ================= INIT PROTOTYPES ================= */
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_USART2_UART_Init(void);

/* ================= MAIN ================= */
int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_I2C1_Init();
    MX_USART2_UART_Init();

    HAL_Delay(200);  // Sensor power-up time (tBOOT = 1.2ms from datasheet)

    printf("\r\n================================\r\n");
    printf("  VL53L0X Distance Sensor Test\r\n");
    printf("================================\r\n");
    printf("I2C Address: 0x29 (0x52 shifted)\r\n");
    printf("Range: 30mm - 2000mm\r\n");
    printf("================================\r\n\r\n");

    // Scan I2C bus
    I2C_Scanner();

    // Initialize sensor
    if (!VL53L0X_Init())
    {
        printf("*** SENSOR INIT FAILED ***\r\n");
        while (1)
        {
            HAL_Delay(1000);
        }
    }

    printf("Starting measurements...\r\n");
    printf("-------------------------\r\n\r\n");

    // Main loop
    while (1)
    {
        uint16_t distance = VL53L0X_ReadDistance();

        printf("Distance: %4d mm\r\n", distance);

        HAL_Delay(250);  // Measurement interval
    }
}

///* ================= PERIPHERALS ================= */

static void MX_I2C1_Init(void)
{
    hi2c1.Instance = I2C1;
    hi2c1.Init.ClockSpeed = 100000;  // 100kHz (Standard mode per datasheet)
    hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1 = 0;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.OwnAddress2 = 0;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;

    if (HAL_I2C_Init(&hi2c1) != HAL_OK)
    {
        Error_Handler();
    }
}

static void MX_USART2_UART_Init(void)
{
    huart2.Instance = USART2;
    huart2.Init.BaudRate = 115200;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&huart2) != HAL_OK)
    {
        Error_Handler();
    }
}

static void MX_GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
}

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
    RCC_OscInitStruct.PLL.PLLM = 8;
    RCC_OscInitStruct.PLL.PLLN = 100;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = 4;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
    {
        Error_Handler();
    }
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}
