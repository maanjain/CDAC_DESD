#include "stm32f4xx_hal.h"
#include <stdio.h>

/* ================= HANDLES ================= */
I2C_HandleTypeDef hi2c1;
UART_HandleTypeDef huart2;

/* ================= VL53L0X ================= */
#define VL53L0X_ADDR        (0x52)

#define REG_ID              0xC0
#define REG_SYSRANGE_START  0x00
#define REG_RANGE_STATUS    0x14
#define REG_INT_CLEAR       0x0B

/* ================= LED ================= */
#define LED_PORT GPIOD
#define LED_PIN  GPIO_PIN_14

/* ================= LOW LEVEL I2C ================= */
static void VL_Write8(uint8_t reg, uint8_t val)
{
    HAL_I2C_Mem_Write(&hi2c1, VL53L0X_ADDR, reg,
                      I2C_MEMADD_SIZE_8BIT, &val, 1, 100);
}

static uint8_t VL_Read8(uint8_t reg)
{
    uint8_t val;
    HAL_I2C_Mem_Read(&hi2c1, VL53L0X_ADDR, reg,
                     I2C_MEMADD_SIZE_8BIT, &val, 1, 100);
    return val;
}

static uint16_t VL_Read16(uint8_t reg)
{
    uint8_t buf[2];
    HAL_I2C_Mem_Read(&hi2c1, VL53L0X_ADDR, reg,
                     I2C_MEMADD_SIZE_8BIT, buf, 2, 100);
    return (buf[0] << 8) | buf[1];
}

/* ================= VL53L0X INIT ================= */
uint8_t VL53L0X_Init(void)
{
    HAL_Delay(100);

    if (VL_Read8(REG_ID) != 0xEE)
        return 0;

    /* Mandatory internal config */
    VL_Write8(0x80, 0x01);
    VL_Write8(0xFF, 0x01);
    VL_Write8(0x00, 0x00);
    VL_Write8(0x91, 0x3C);
    VL_Write8(0x00, 0x01);
    VL_Write8(0xFF, 0x00);
    VL_Write8(0x80, 0x00);

    /* Start continuous ranging */
    VL_Write8(REG_SYSRANGE_START, 0x02);

    return 1;
}

/* ================= READ DISTANCE ================= */
uint16_t VL53L0X_ReadDistance(void)
{
    uint8_t status = VL_Read8(REG_RANGE_STATUS);
    uint8_t range_status;
    uint16_t distance;

    /* New data ready? */
    if (status & 0x01)
    {
        range_status = (status >> 3) & 0x1F;
        distance = VL_Read16(0x1E);

        /* ALWAYS clear interrupt */
        VL_Write8(REG_INT_CLEAR, 0x01);

        if (range_status == 0)
            return distance;
    }

    return 0xFFFF;
}

/* ================= UART PRINTF ================= */
int _write(int file, char *ptr, int len)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)ptr, len, HAL_MAX_DELAY);
    return len;
}

/* ================= PROTOTYPES ================= */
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

    printf("\r\nVL53L0X TOF SENSOR DEMO\r\n");

    if (!VL53L0X_Init())
    {
        printf("VL53L0X NOT DETECTED\r\n");
        while (1);
    }

    printf("VL53L0X READY\r\n");

    uint8_t stuck_cnt = 0;

    while (1)
    {
        uint16_t d = VL53L0X_ReadDistance();

        if (d == 0xFFFF)
        {
            stuck_cnt++;

            /* Sensor recovery */
            if (stuck_cnt > 10)
            {
                VL_Write8(REG_SYSRANGE_START, 0x02);
                stuck_cnt = 0;
            }
        }
        else
        {
            stuck_cnt = 0;
            printf("Distance = %d mm\r\n", d);

            if (d < 500)
                HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_SET);
            else
                HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_RESET);
        }

        HAL_Delay(200);
    }
}

/* ================= PERIPHERALS ================= */
static void MX_I2C1_Init(void)
{
    hi2c1.Instance = I2C1;
    hi2c1.Init.ClockSpeed = 100000;
    hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.OwnAddress1 = 0;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    HAL_I2C_Init(&hi2c1);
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
    HAL_UART_Init(&huart2);
}

static void MX_GPIO_Init(void)
{
    __HAL_RCC_GPIOD_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = LED_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_PORT, &GPIO_InitStruct);
}

void SystemClock_Config(void)
{
    /* Use CubeMX generated clock config */
}
