#include "dht11_app.h"

#define DHT11_PORT                   GPIOA
#define DHT11_PIN                    GPIO_PIN_0

#define DHT11_START_LOW_MS           20U
#define DHT11_START_RELEASE_US       30U
#define DHT11_TIMEOUT_US             120U
#define DHT11_ONE_THRESHOLD_US       30U

static void DHT11_SetOutput(void);
static void DHT11_SetInput(void);
static void DHT11_DelayUs(uint32_t us);
static Dht11Status_t DHT11_WaitWhile(GPIO_PinState state, uint32_t timeout_us, uint32_t *elapsed_us);

void DHT11_Init(void)
{
  __HAL_RCC_GPIOA_CLK_ENABLE();

  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  DHT11_SetOutput();
  HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
}

Dht11Status_t DHT11_Read(Dht11Sample_t *sample)
{
  uint8_t data[5] = {0};
  uint32_t high_us;

  if (sample == NULL)
  {
    return DHT11_STATUS_PARAM;
  }

  for (uint8_t i = 0U; i < 5U; i++)
  {
    sample->raw[i] = 0U;
  }
  sample->one_bits = 0U;
  sample->high_min_us = 0xFFFFFFFFU;
  sample->high_max_us = 0U;

  DHT11_SetOutput();
  HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_RESET);
  HAL_Delay(DHT11_START_LOW_MS);
  HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
  DHT11_DelayUs(DHT11_START_RELEASE_US);
  DHT11_SetInput();

  if (DHT11_WaitWhile(GPIO_PIN_SET, DHT11_TIMEOUT_US, NULL) != DHT11_STATUS_OK)
  {
    DHT11_SetOutput();
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    return DHT11_STATUS_TIMEOUT;
  }

  if (DHT11_WaitWhile(GPIO_PIN_RESET, DHT11_TIMEOUT_US, NULL) != DHT11_STATUS_OK)
  {
    DHT11_SetOutput();
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    return DHT11_STATUS_TIMEOUT;
  }

  if (DHT11_WaitWhile(GPIO_PIN_SET, DHT11_TIMEOUT_US, NULL) != DHT11_STATUS_OK)
  {
    DHT11_SetOutput();
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    return DHT11_STATUS_TIMEOUT;
  }

  for (uint8_t bit = 0U; bit < 40U; bit++)
  {
    if (DHT11_WaitWhile(GPIO_PIN_RESET, DHT11_TIMEOUT_US, NULL) != DHT11_STATUS_OK)
    {
      DHT11_SetOutput();
      HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
      return DHT11_STATUS_TIMEOUT;
    }

    if (DHT11_WaitWhile(GPIO_PIN_SET, DHT11_TIMEOUT_US, &high_us) != DHT11_STATUS_OK)
    {
      DHT11_SetOutput();
      HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
      return DHT11_STATUS_TIMEOUT;
    }

    if (high_us < sample->high_min_us)
    {
      sample->high_min_us = high_us;
    }
    if (high_us > sample->high_max_us)
    {
      sample->high_max_us = high_us;
    }

    data[bit / 8U] <<= 1U;
    if (high_us > DHT11_ONE_THRESHOLD_US)
    {
      data[bit / 8U] |= 1U;
      sample->one_bits++;
    }
  }

  DHT11_SetOutput();
  HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);

  for (uint8_t i = 0U; i < 5U; i++)
  {
    sample->raw[i] = data[i];
  }

  if ((((uint16_t)data[0] + data[1] + data[2] + data[3]) & 0xFFU) != data[4])
  {
    return DHT11_STATUS_CHECKSUM;
  }

  if ((data[0] == 0U) && (data[1] == 0U) && (data[2] == 0U) && (data[3] == 0U) && (data[4] == 0U))
  {
    return DHT11_STATUS_ZERO_DATA;
  }

  sample->humidity_percent = data[0];
  sample->humidity_decimal = data[1];
  sample->temperature_c = data[2];
  sample->temperature_decimal = data[3];
  return DHT11_STATUS_OK;
}

const char *DHT11_StatusString(Dht11Status_t status)
{
  switch (status)
  {
    case DHT11_STATUS_OK:
      return "OK";

    case DHT11_STATUS_TIMEOUT:
      return "TIMEOUT";

    case DHT11_STATUS_CHECKSUM:
      return "CHECKSUM";

    case DHT11_STATUS_ZERO_DATA:
      return "ZERO_DATA";

    case DHT11_STATUS_PARAM:
    default:
      return "PARAM";
  }
}

static void DHT11_SetOutput(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  GPIO_InitStruct.Pin = DHT11_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
}

static void DHT11_SetInput(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  GPIO_InitStruct.Pin = DHT11_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
}

static void DHT11_DelayUs(uint32_t us)
{
  uint32_t cycles_per_us = SystemCoreClock / 1000000U;
  uint32_t start = DWT->CYCCNT;
  uint32_t cycles = us * cycles_per_us;

  while ((DWT->CYCCNT - start) < cycles)
  {
  }
}

static Dht11Status_t DHT11_WaitWhile(GPIO_PinState state, uint32_t timeout_us, uint32_t *elapsed_us)
{
  uint32_t elapsed = 0U;

  while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == state)
  {
    if (elapsed >= timeout_us)
    {
      if (elapsed_us != NULL)
      {
        *elapsed_us = elapsed;
      }
      return DHT11_STATUS_TIMEOUT;
    }

    DHT11_DelayUs(1U);
    elapsed++;
  }

  if (elapsed_us != NULL)
  {
    *elapsed_us = elapsed;
  }
  return DHT11_STATUS_OK;
}
