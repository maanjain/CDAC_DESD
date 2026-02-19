/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "fatfs.h"
#include "stdio.h"
#include "string.h"
#include "fatfs_sd.h"

/* Variables -----------------------------------------------------------------*/
SPI_HandleTypeDef hspi1;
UART_HandleTypeDef huart2;

FATFS fs;
FIL fil;
FRESULT fres;
char msg[100];
uint8_t sectorBuffer[512];
UINT br; /* <--- THIS WAS MISSING. I ADDED IT NOW. */

/* Prototypes ----------------------------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);
static void MX_USART2_UART_Init(void);
void UART_Print(char *str);

/* Main ----------------------------------------------------------------------*/
int main(void) {
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_SPI1_Init();
  MX_USART2_UART_Init();
  MX_FATFS_Init();

  HAL_Delay(1000);

  UART_Print("\r\n===================================\r\n");
  UART_Print("    STM32 SD Card Deep Diagnostic    \r\n");
  UART_Print("===================================\r\n");

  // --- STEP 1: LOW LEVEL DRIVER CHECK ---
  UART_Print("\r\n[Step 1] Checking Low-Level Driver (SD_disk_initialize)...\r\n");

  DSTATUS status = SD_disk_initialize(0);

  if (status & STA_NOINIT) {
      UART_Print("FAIL: Low-Level Driver returned STA_NOINIT.\r\n");
      UART_Print("-> Card did not wake up. Check Wiring (MISO/MOSI) or Power (5V).\r\n");
      while(1);
  } else {
      UART_Print("PASS: Low-Level Driver Initialized (Card is Awake!)\r\n");
  }

  // --- STEP 2: READING MBR (SECTOR 0) ---
  UART_Print("\r\n[Step 2] Reading Boot Sector (Sector 0)...\r\n");

  if (SD_disk_read(0, sectorBuffer, 0, 1) == RES_OK) {
      UART_Print("PASS: Sector 0 Read Successfully.\r\n");

      // Check Signature
      sprintf(msg, "-> MBR Signature: 0x%02X 0x%02X ", sectorBuffer[510], sectorBuffer[511]);
      UART_Print(msg);

      if (sectorBuffer[510] == 0x55 && sectorBuffer[511] == 0xAA) {
          UART_Print("(VALID)\r\n");
      } else {
          UART_Print("(INVALID - Card format issue)\r\n");
      }

      // Check Partition Type (Byte 450)
      uint8_t partitionType = sectorBuffer[450];
      sprintf(msg, "-> Partition Type Byte: 0x%02X\r\n", partitionType);
      UART_Print(msg);

      UART_Print("-> Diagnosis: ");
      if (partitionType == 0x0B || partitionType == 0x0C) UART_Print("FAT32 (Correct!)\r\n");
      else if (partitionType == 0x07) UART_Print("NTFS/exFAT (WRONG - Reformat to FAT32)\r\n");
      else if (partitionType == 0x83) UART_Print("Linux ext3/ext4 (WRONG - Reformat to FAT32)\r\n");
      else UART_Print("Unknown/Raw (Reformat needed)\r\n");

  } else {
      UART_Print("FAIL: Could not read Sector 0. (Wiring noise?)\r\n");
  }

  // --- STEP 3: MOUNT TEST ---
  UART_Print("\r\n[Step 3] Attempting f_mount...\r\n");
  fres = f_mount(&fs, "", 1);

  if (fres == FR_OK) {
      UART_Print("PASS: Filesystem Mounted!\r\n");

      // Check File
      UART_Print("-> Opening TEST.TXT...\r\n");
      fres = f_open(&fil, "TEST.TXT", FA_READ);
      if (fres == FR_OK) {
          UART_Print("PASS: File Opened. Content:\r\n[ ");
          f_read(&fil, sectorBuffer, 64, &br);
          sectorBuffer[br] = 0;
          UART_Print((char*)sectorBuffer);
          UART_Print(" ]\r\n");
          f_close(&fil);
      } else {
          sprintf(msg, "FAIL: f_open error code: %d (Check filename)\r\n", fres);
          UART_Print(msg);
      }

  } else {
      sprintf(msg, "FAIL: f_mount error code: %d\r\n", fres);
      UART_Print(msg);
  }

  UART_Print("\r\n--- End of Diagnostic ---\r\n");

  while (1) {
      HAL_GPIO_TogglePin(GPIOD, GPIO_PIN_12);
      HAL_Delay(250);
  }
}

// Helpers
void UART_Print(char *str) {
    HAL_UART_Transmit(&huart2, (uint8_t*)str, strlen(str), 100);
}

// SETUP FUNCTIONS
void SystemClock_Config(void) {
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
  HAL_RCC_OscConfig(&RCC_OscInitStruct);
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;
  HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5);
}

static void MX_SPI1_Init(void) {
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_256;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  HAL_SPI_Init(&hspi1);
}

static void MX_USART2_UART_Init(void) {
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

static void MX_GPIO_Init(void) {
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_RESET);
  GPIO_InitStruct.Pin = GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
  GPIO_InitStruct.Pin = GPIO_PIN_12;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);
}
