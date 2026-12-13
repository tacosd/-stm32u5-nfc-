#include "gc9a01_display.h"
#include "wechat_pay_qr.h"
#include <stdio.h>
#include <string.h>

#define GC9A01_CS_PORT               GPIOA
#define GC9A01_CS_PIN                GPIO_PIN_4
#define GC9A01_SCK_PORT              GPIOA
#define GC9A01_SCK_PIN               GPIO_PIN_5
#define GC9A01_DC_PORT               GPIOA
#define GC9A01_DC_PIN                GPIO_PIN_6
#define GC9A01_MOSI_PORT             GPIOA
#define GC9A01_MOSI_PIN              GPIO_PIN_7
#define GC9A01_RST_PORT              GPIOA
#define GC9A01_RST_PIN               GPIO_PIN_8
#define GC9A01_BLK_PORT              GPIOB
#define GC9A01_BLK_PIN               GPIO_PIN_0

#define GC9A01_CMD_SWRESET           0x01U
#define GC9A01_CMD_SLPIN             0x10U
#define GC9A01_CMD_SLPOUT            0x11U
#define GC9A01_CMD_DISPOFF           0x28U
#define GC9A01_CMD_DISPON            0x29U
#define GC9A01_CMD_CASET             0x2AU
#define GC9A01_CMD_RASET             0x2BU
#define GC9A01_CMD_RAMWR             0x2CU
#define GC9A01_CMD_MADCTL            0x36U
#define GC9A01_CMD_COLMOD            0x3AU
#define GC9A01_CMD_INVON             0x21U

#define COLOR_BLACK                  0x0000U
#define COLOR_WHITE                  0xFFFFU
#define COLOR_GRAY                   0x8410U
#define COLOR_DARK                   0x1082U
#define COLOR_BLUE                   0x04DFU
#define COLOR_CYAN                   0x07FFU
#define COLOR_GREEN                  0x07E0U
#define COLOR_YELLOW                 0xFFE0U
#define COLOR_ORANGE                 0xFD20U
#define COLOR_RED                    0xF800U
#define COLOR_MAGENTA                0xF81FU

#define GC9A01_PPG_WAVE_POINTS       120U
#define GC9A01_PPG_WAVE_SCALE        18L
#define GC9A01_MOTION_POINTS         48U
#define GC9A01_STEP_LENGTH_CM        70UL
#define GC9A01_WALK_KCAL_PER_KM_X10  420UL
#define GC9A01_DMA_MAX_LINES         24U
#define GC9A01_SPI_TIMEOUT_MS        100U

extern SPI_HandleTypeDef hspi1;

static void GC9A01_GPIOInit(void);
static void GC9A01_Reset(void);
static HAL_StatusTypeDef GC9A01_WriteCommand(uint8_t command);
static HAL_StatusTypeDef GC9A01_WriteData(const uint8_t *data, uint16_t len);
static HAL_StatusTypeDef GC9A01_WriteReg(uint8_t command, const uint8_t *data, uint16_t len);
static HAL_StatusTypeDef GC9A01_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
static void GC9A01_FinishAsyncTransfer(HAL_StatusTypeDef status);
static void GC9A01_Flush(void);
static void GC9A01_FillScreen(uint16_t color);
static void GC9A01_ShowStartupTest(void);
static void GC9A01_RenderPpgPage(const HealthData_t *data);
static void GC9A01_RenderMotionPage(const HealthData_t *data);
static void GC9A01_RenderEnvPage(const HealthData_t *data);
static void GC9A01_RenderNfcPage(const HealthData_t *data);
static void GC9A01_RenderWechatPayPage(const HealthData_t *data);
static void GC9A01_DrawPixel(int16_t x, int16_t y, uint16_t color);
static void GC9A01_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
static void GC9A01_DrawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color);
static void GC9A01_DrawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
static void GC9A01_FillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
static void GC9A01_DrawCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color);
static void GC9A01_DrawRing(int16_t x0, int16_t y0, int16_t radius, uint8_t thickness, uint16_t color);
static void GC9A01_DrawChar(int16_t x, int16_t y, char ch, uint16_t color, uint16_t bg, uint8_t scale);
static void GC9A01_DrawText(int16_t x, int16_t y, const char *text, uint16_t color, uint16_t bg, uint8_t scale);
static void GC9A01_DrawCenteredText(int16_t y, const char *text, uint16_t color, uint8_t scale);
static void GC9A01_DrawRgb565Bitmap(int16_t x, int16_t y, uint16_t w, uint16_t h, const uint16_t *pixels);
static void GC9A01_DrawPowerStatus(const HealthData_t *data);
static void GC9A01_DrawPageIndicator(Gc9a01Page_t page);
static void GC9A01_DrawNfcMark(int16_t x, int16_t y, int16_t scale);
static void GC9A01_DrawClock(void);
static void GC9A01_DrawDate(void);
static void GC9A01_DrawHomeIcon(int16_t x, int16_t y, uint16_t color);
static uint32_t GC9A01_CompileTimeSeconds(void);
static void GC9A01_CompileDate(uint32_t *year, uint32_t *month, uint32_t *day);
static uint32_t GC9A01_MonthFromText(const char *month_text);
static uint32_t GC9A01_DaysInMonth(uint32_t year, uint32_t month);
static uint8_t GC9A01_IsLeapYear(uint32_t year);
static const uint8_t *GC9A01_FontForChar(char ch);
static uint16_t GC9A01_MotionColor(HealthMotionState_t motion);

static const uint8_t font_blank[5] = {0x00, 0x00, 0x00, 0x00, 0x00};
static const uint8_t font_digits[10][5] =
{
  {0x3E, 0x51, 0x49, 0x45, 0x3E},
  {0x00, 0x42, 0x7F, 0x40, 0x00},
  {0x42, 0x61, 0x51, 0x49, 0x46},
  {0x21, 0x41, 0x45, 0x4B, 0x31},
  {0x18, 0x14, 0x12, 0x7F, 0x10},
  {0x27, 0x45, 0x45, 0x45, 0x39},
  {0x3C, 0x4A, 0x49, 0x49, 0x30},
  {0x01, 0x71, 0x09, 0x05, 0x03},
  {0x36, 0x49, 0x49, 0x49, 0x36},
  {0x06, 0x49, 0x49, 0x29, 0x1E}
};
static const uint8_t font_upper[26][5] =
{
  {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36},
  {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x41, 0x41, 0x22, 0x1C},
  {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01},
  {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 0x08, 0x08, 0x08, 0x7F},
  {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01},
  {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
  {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F},
  {0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x09, 0x09, 0x09, 0x06},
  {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46},
  {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7F, 0x01, 0x01},
  {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F},
  {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 0x08, 0x14, 0x63},
  {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}
};
static const uint8_t font_colon[5] = {0x00, 0x36, 0x36, 0x00, 0x00};
static const uint8_t font_dash[5] = {0x08, 0x08, 0x08, 0x08, 0x08};
static const uint8_t font_percent[5] = {0x63, 0x13, 0x08, 0x64, 0x63};
static const uint8_t font_slash[5] = {0x20, 0x10, 0x08, 0x04, 0x02};
static uint16_t frame_buffer[GC9A01_WIDTH * GC9A01_HEIGHT];
static int16_t ppg_wave[GC9A01_PPG_WAVE_POINTS];
static uint8_t ppg_wave_index = 0U;
static uint8_t ppg_wave_count = 0U;
static uint8_t motion_wave[GC9A01_MOTION_POINTS];
static uint8_t motion_wave_index = 0U;
static uint8_t motion_wave_count = 0U;
static uint8_t gc9a01_dma_buf[GC9A01_WIDTH * GC9A01_DMA_MAX_LINES * 2U];
static volatile uint8_t gc9a01_dma_busy;
static GC9A01_TransferDoneCallback_t gc9a01_dma_callback;
static void *gc9a01_dma_context;
static uint8_t gc9a01_initialized;
static uint8_t gc9a01_sleeping;

HAL_StatusTypeDef GC9A01_DisplayInit(void)
{
  typedef struct
  {
    uint8_t command;
    uint8_t data_len;
    uint8_t data[16];
    uint16_t delay_ms;
  } Gc9a01InitCmd_t;

  static const Gc9a01InitCmd_t init_table[] =
  {
    {0xEFU, 0U, {0}, 0U},
    {0xEBU, 1U, {0x14U}, 0U},
    {0xFEU, 0U, {0}, 0U},
    {0xEFU, 0U, {0}, 0U},
    {0xEBU, 1U, {0x14U}, 0U},
    {0x84U, 1U, {0x40U}, 0U},
    {0x85U, 1U, {0xFFU}, 0U},
    {0x86U, 1U, {0xFFU}, 0U},
    {0x87U, 1U, {0xFFU}, 0U},
    {0x88U, 1U, {0x0AU}, 0U},
    {0x89U, 1U, {0x21U}, 0U},
    {0x8AU, 1U, {0x00U}, 0U},
    {0x8BU, 1U, {0x80U}, 0U},
    {0x8CU, 1U, {0x01U}, 0U},
    {0x8DU, 1U, {0x01U}, 0U},
    {0x8EU, 1U, {0xFFU}, 0U},
    {0x8FU, 1U, {0xFFU}, 0U},
    {0xB6U, 2U, {0x00U, 0x20U}, 0U},
    {GC9A01_CMD_MADCTL, 1U, {0x00U}, 0U},
    {GC9A01_CMD_COLMOD, 1U, {0x05U}, 0U},
    {0x90U, 4U, {0x08U, 0x08U, 0x08U, 0x08U}, 0U},
    {0xBDU, 1U, {0x06U}, 0U},
    {0xBCU, 1U, {0x00U}, 0U},
    {0xFFU, 3U, {0x60U, 0x01U, 0x04U}, 0U},
    {0xC3U, 1U, {0x13U}, 0U},
    {0xC4U, 1U, {0x13U}, 0U},
    {0xC9U, 1U, {0x22U}, 0U},
    {0xBEU, 1U, {0x11U}, 0U},
    {0xE1U, 2U, {0x10U, 0x0EU}, 0U},
    {0xDFU, 3U, {0x21U, 0x0CU, 0x02U}, 0U},
    {0xF0U, 6U, {0x45U, 0x09U, 0x08U, 0x08U, 0x26U, 0x2AU}, 0U},
    {0xF1U, 6U, {0x43U, 0x70U, 0x72U, 0x36U, 0x37U, 0x6FU}, 0U},
    {0xF2U, 6U, {0x45U, 0x09U, 0x08U, 0x08U, 0x26U, 0x2AU}, 0U},
    {0xF3U, 6U, {0x43U, 0x70U, 0x72U, 0x36U, 0x37U, 0x6FU}, 0U},
    {0xEDU, 2U, {0x1BU, 0x0BU}, 0U},
    {0xAEU, 1U, {0x77U}, 0U},
    {0xCDU, 1U, {0x63U}, 0U},
    {0x70U, 9U, {0x07U, 0x07U, 0x04U, 0x0EU, 0x0FU, 0x09U, 0x07U, 0x08U, 0x03U}, 0U},
    {0xE8U, 1U, {0x34U}, 0U},
    {0x62U, 12U, {0x18U, 0x0DU, 0x71U, 0xEDU, 0x70U, 0x70U, 0x18U, 0x0FU, 0x71U, 0xEFU, 0x70U, 0x70U}, 0U},
    {0x63U, 12U, {0x18U, 0x11U, 0x71U, 0xF1U, 0x70U, 0x70U, 0x18U, 0x13U, 0x71U, 0xF3U, 0x70U, 0x70U}, 0U},
    {0x64U, 7U, {0x28U, 0x29U, 0xF1U, 0x01U, 0xF1U, 0x00U, 0x07U}, 0U},
    {0x66U, 10U, {0x3CU, 0x00U, 0xCDU, 0x67U, 0x45U, 0x45U, 0x10U, 0x00U, 0x00U, 0x00U}, 0U},
    {0x67U, 10U, {0x00U, 0x3CU, 0x00U, 0x00U, 0x00U, 0x01U, 0x54U, 0x10U, 0x32U, 0x98U}, 0U},
    {0x74U, 7U, {0x10U, 0x85U, 0x80U, 0x00U, 0x00U, 0x4EU, 0x00U}, 0U},
    {0x98U, 2U, {0x3EU, 0x07U}, 0U},
    {GC9A01_CMD_INVON, 0U, {0}, 0U},
    {GC9A01_CMD_SLPOUT, 0U, {0}, 120U},
    {GC9A01_CMD_DISPON, 0U, {0}, 20U}
  };

  GC9A01_GPIOInit();
  GC9A01_DisplayOn();
  GC9A01_Reset();

  if (GC9A01_WriteCommand(GC9A01_CMD_SWRESET) != HAL_OK)
  {
    return HAL_ERROR;
  }
  HAL_Delay(120);

  for (uint32_t i = 0; i < (sizeof(init_table) / sizeof(init_table[0])); i++)
  {
    if (GC9A01_WriteReg(init_table[i].command,
                        init_table[i].data,
                        init_table[i].data_len) != HAL_OK)
    {
      return HAL_ERROR;
    }

    if (init_table[i].delay_ms > 0U)
    {
      HAL_Delay(init_table[i].delay_ms);
    }
  }

  GC9A01_ShowStartupTest();
  GC9A01_FillScreen(COLOR_BLACK);
  GC9A01_DrawRing(120, 120, 112, 3, COLOR_BLUE);
  GC9A01_DrawCenteredText(88, "STM32", COLOR_CYAN, 3);
  GC9A01_DrawCenteredText(120, "HEALTH", COLOR_WHITE, 2);
  GC9A01_DrawCenteredText(145, "BAND", COLOR_GRAY, 2);
  GC9A01_Flush();
  gc9a01_initialized = 1U;
  gc9a01_sleeping = 0U;
  return HAL_OK;
}

void GC9A01_DisplayOff(void)
{
  HAL_GPIO_WritePin(GC9A01_BLK_PORT, GC9A01_BLK_PIN, GPIO_PIN_RESET);

  if ((gc9a01_initialized == 0U) || (gc9a01_sleeping != 0U))
  {
    return;
  }

  GC9A01_AbortAsyncTransfer();
  if ((GC9A01_WriteCommand(GC9A01_CMD_DISPOFF) == HAL_OK) &&
      (GC9A01_WriteCommand(GC9A01_CMD_SLPIN) == HAL_OK))
  {
    HAL_Delay(5U);
    gc9a01_sleeping = 1U;
  }
}

void GC9A01_DisplayOn(void)
{
  if ((gc9a01_initialized != 0U) && (gc9a01_sleeping != 0U))
  {
    GC9A01_AbortAsyncTransfer();
    if (GC9A01_WriteCommand(GC9A01_CMD_SLPOUT) != HAL_OK)
    {
      return;
    }
    HAL_Delay(120U);
    if (GC9A01_WriteCommand(GC9A01_CMD_DISPON) != HAL_OK)
    {
      return;
    }
    HAL_Delay(20U);
    gc9a01_sleeping = 0U;
  }

  HAL_GPIO_WritePin(GC9A01_BLK_PORT, GC9A01_BLK_PIN, GPIO_PIN_SET);
}

HAL_StatusTypeDef GC9A01_WritePixels(uint16_t x,
                                     uint16_t y,
                                     uint16_t w,
                                     uint16_t h,
                                     const uint16_t *pixels)
{
  uint8_t line[GC9A01_WIDTH * 2U];

  if ((pixels == NULL) ||
      (x >= GC9A01_WIDTH) ||
      (y >= GC9A01_HEIGHT) ||
      (w == 0U) ||
      (h == 0U))
  {
    return HAL_ERROR;
  }

  if ((x + w) > GC9A01_WIDTH)
  {
    w = (uint16_t)(GC9A01_WIDTH - x);
  }
  if ((y + h) > GC9A01_HEIGHT)
  {
    h = (uint16_t)(GC9A01_HEIGHT - y);
  }

  if (GC9A01_SetWindow(x, y, (uint16_t)(x + w - 1U), (uint16_t)(y + h - 1U)) != HAL_OK)
  {
    return HAL_ERROR;
  }

  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GC9A01_DC_PORT, GC9A01_DC_PIN, GPIO_PIN_SET);

  for (uint16_t row = 0U; row < h; row++)
  {
    const uint16_t *src = &pixels[(uint32_t)row * w];

    for (uint16_t col = 0U; col < w; col++)
    {
      uint16_t color = src[col];
      line[col * 2U] = (uint8_t)(color >> 8);
      line[(col * 2U) + 1U] = (uint8_t)(color & 0xFFU);
    }

    if (HAL_SPI_Transmit(&hspi1, line, (uint16_t)(w * 2U), GC9A01_SPI_TIMEOUT_MS) != HAL_OK)
    {
      HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
      (void)HAL_SPI_Abort(&hspi1);
      return HAL_ERROR;
    }
  }

  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
  return HAL_OK;
}

HAL_StatusTypeDef GC9A01_WritePixelsAsync(uint16_t x,
                                          uint16_t y,
                                          uint16_t w,
                                          uint16_t h,
                                          const uint16_t *pixels,
                                          GC9A01_TransferDoneCallback_t callback,
                                          void *context)
{
  uint32_t pixel_count;
  uint32_t byte_count;
  uint32_t dst = 0U;

  if ((pixels == NULL) ||
      (x >= GC9A01_WIDTH) ||
      (y >= GC9A01_HEIGHT) ||
      (w == 0U) ||
      (h == 0U) ||
      (hspi1.hdmatx == NULL))
  {
    return HAL_ERROR;
  }

  if ((x + w) > GC9A01_WIDTH)
  {
    w = (uint16_t)(GC9A01_WIDTH - x);
  }
  if ((y + h) > GC9A01_HEIGHT)
  {
    h = (uint16_t)(GC9A01_HEIGHT - y);
  }

  pixel_count = (uint32_t)w * (uint32_t)h;
  byte_count = pixel_count * 2U;
  if ((byte_count > sizeof(gc9a01_dma_buf)) || (byte_count > 0xFFFFU))
  {
    return HAL_ERROR;
  }

  if (gc9a01_dma_busy != 0U)
  {
    return HAL_BUSY;
  }

  if (GC9A01_SetWindow(x, y, (uint16_t)(x + w - 1U), (uint16_t)(y + h - 1U)) != HAL_OK)
  {
    return HAL_ERROR;
  }

  for (uint16_t row = 0U; row < h; row++)
  {
    const uint16_t *src = &pixels[(uint32_t)row * w];

    for (uint16_t col = 0U; col < w; col++)
    {
      uint16_t color = src[col];
      gc9a01_dma_buf[dst++] = (uint8_t)(color >> 8);
      gc9a01_dma_buf[dst++] = (uint8_t)(color & 0xFFU);
    }
  }

  gc9a01_dma_callback = callback;
  gc9a01_dma_context = context;
  gc9a01_dma_busy = 1U;

  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GC9A01_DC_PORT, GC9A01_DC_PIN, GPIO_PIN_SET);

  if (HAL_SPI_Transmit_DMA(&hspi1, gc9a01_dma_buf, (uint16_t)byte_count) != HAL_OK)
  {
    HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
    gc9a01_dma_busy = 0U;
    gc9a01_dma_callback = NULL;
    gc9a01_dma_context = NULL;
    return HAL_ERROR;
  }

  return HAL_OK;
}

void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi)
{
  if (hspi->Instance == SPI1)
  {
    GC9A01_FinishAsyncTransfer(HAL_OK);
  }
}

void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *hspi)
{
  if (hspi->Instance == SPI1)
  {
    GC9A01_FinishAsyncTransfer(HAL_ERROR);
  }
}

void GC9A01_AbortAsyncTransfer(void)
{
  if (gc9a01_dma_busy != 0U)
  {
    (void)HAL_SPI_Abort(&hspi1);
    HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
    gc9a01_dma_busy = 0U;
    gc9a01_dma_callback = NULL;
    gc9a01_dma_context = NULL;
  }
}

uint8_t GC9A01_IsAsyncBusy(void)
{
  return gc9a01_dma_busy;
}

void GC9A01_RenderHealth(const HealthData_t *data)
{
  char buf[24];
  char steps_buf[12];
  char heart_buf[8];
  char temp_buf[8];
  uint16_t motion_color;

  if (data == NULL)
  {
    return;
  }

  motion_color = GC9A01_MotionColor(data->motion);
  GC9A01_FillScreen(COLOR_BLACK);
  GC9A01_DrawRing(120, 120, 116, 2, COLOR_DARK);
  GC9A01_DrawRing(120, 120, 106, 3, motion_color);
  GC9A01_DrawRing(120, 120, 84, 1, COLOR_DARK);

  GC9A01_DrawClock();
  GC9A01_DrawDate();
  GC9A01_DrawPowerStatus(data);

  GC9A01_DrawCenteredText(112, HealthData_MotionString(data->motion), motion_color, 2);

  if (data->steps >= 10000UL)
  {
    (void)snprintf(steps_buf, sizeof(steps_buf), "%luK", (unsigned long)(data->steps / 1000UL));
  }
  else
  {
    (void)snprintf(steps_buf, sizeof(steps_buf), "%lu", (unsigned long)data->steps);
  }

  if (data->heart_rate_bpm > 0)
  {
    (void)snprintf(heart_buf, sizeof(heart_buf), "%d", (int)data->heart_rate_bpm);
  }
  else
  {
    (void)snprintf(heart_buf, sizeof(heart_buf), "--");
  }

  if (data->environment_valid != 0U)
  {
    (void)snprintf(temp_buf, sizeof(temp_buf), "%dC", (int)data->temperature_c);
  }
  else
  {
    (void)snprintf(temp_buf, sizeof(temp_buf), "--");
  }

  GC9A01_DrawRect(34, 144, 52, 48, COLOR_DARK);
  GC9A01_DrawRect(94, 144, 52, 48, COLOR_DARK);
  GC9A01_DrawRect(154, 144, 52, 48, COLOR_DARK);

  GC9A01_DrawFastHLine(38, 148, 44, COLOR_GREEN);
  GC9A01_DrawFastHLine(98, 148, 44, COLOR_RED);
  GC9A01_DrawFastHLine(158, 148, 44, COLOR_CYAN);

  GC9A01_DrawText(45, 155, "STEP", COLOR_GRAY, COLOR_BLACK, 1);
  GC9A01_DrawText(113, 155, "HR", COLOR_GRAY, COLOR_BLACK, 1);
  GC9A01_DrawText(168, 155, "TEMP", COLOR_GRAY, COLOR_BLACK, 1);

  GC9A01_DrawText(42, 171, steps_buf, COLOR_GREEN, COLOR_BLACK, 2);
  GC9A01_DrawText(110, 171, heart_buf, (data->heart_rate_bpm > 0) ? COLOR_RED : COLOR_GRAY, COLOR_BLACK, 2);
  GC9A01_DrawText(160, 171, temp_buf, data->environment_valid ? COLOR_CYAN : COLOR_GRAY, COLOR_BLACK, 2);

  if (data->environment_valid != 0U)
  {
    (void)snprintf(buf, sizeof(buf), "HUM %u%%", (unsigned int)data->humidity_percent);
    GC9A01_DrawCenteredText(198, buf, COLOR_CYAN, 1);
  }

  GC9A01_DrawPageIndicator(GC9A01_PAGE_OVERVIEW);

  GC9A01_Flush();
}

void GC9A01_RenderPage(const HealthData_t *data, Gc9a01Page_t page)
{
  switch (page)
  {
    case GC9A01_PAGE_PPG:
      GC9A01_RenderPpgPage(data);
      break;

    case GC9A01_PAGE_MOTION:
      GC9A01_RenderMotionPage(data);
      break;

    case GC9A01_PAGE_ENV:
      GC9A01_RenderEnvPage(data);
      break;

    case GC9A01_PAGE_NFC:
      GC9A01_RenderNfcPage(data);
      break;

    case GC9A01_PAGE_STOPWATCH:
      GC9A01_RenderHealth(data);
      break;

    case GC9A01_PAGE_WECHAT_PAY:
      GC9A01_RenderWechatPayPage(data);
      break;

    case GC9A01_PAGE_OVERVIEW:
    default:
      GC9A01_RenderHealth(data);
      break;
  }
}

void GC9A01_AddPpgSample(int32_t ppg_ac)
{
  int32_t scaled = ppg_ac / GC9A01_PPG_WAVE_SCALE;

  if (scaled > 60L)
  {
    scaled = 60L;
  }
  else if (scaled < -60L)
  {
    scaled = -60L;
  }

  ppg_wave[ppg_wave_index] = (int16_t)scaled;
  ppg_wave_index = (uint8_t)((ppg_wave_index + 1U) % GC9A01_PPG_WAVE_POINTS);

  if (ppg_wave_count < GC9A01_PPG_WAVE_POINTS)
  {
    ppg_wave_count++;
  }
}

void GC9A01_AddMotionSample(int32_t motion_level_mg)
{
  int32_t scaled = motion_level_mg / 8L;

  if (scaled > 70L)
  {
    scaled = 70L;
  }
  else if (scaled < 2L)
  {
    scaled = 2L;
  }

  motion_wave[motion_wave_index] = (uint8_t)scaled;
  motion_wave_index = (uint8_t)((motion_wave_index + 1U) % GC9A01_MOTION_POINTS);

  if (motion_wave_count < GC9A01_MOTION_POINTS)
  {
    motion_wave_count++;
  }
}

static void GC9A01_RenderPpgPage(const HealthData_t *data)
{
  char buf[24];
  const char *quality_text;
  uint16_t quality_color;
  const int16_t chart_x = 20;
  const int16_t chart_y = 74;
  const int16_t chart_w = 200;
  const int16_t chart_h = 84;
  const int16_t mid_y = chart_y + (chart_h / 2);

  if (data == NULL)
  {
    return;
  }

  if (data->finger_present == 0U)
  {
    quality_text = "NO FINGER";
    quality_color = COLOR_GRAY;
  }
  else if (data->ppg_signal_quality >= 70U)
  {
    quality_text = "GOOD";
    quality_color = COLOR_GREEN;
  }
  else if (data->ppg_signal_quality >= 35U)
  {
    quality_text = "FAIR";
    quality_color = COLOR_YELLOW;
  }
  else
  {
    quality_text = "WEAK";
    quality_color = COLOR_ORANGE;
  }

  GC9A01_FillScreen(COLOR_BLACK);
  GC9A01_DrawRing(120, 120, 116, 2, COLOR_DARK);
  GC9A01_DrawCenteredText(12, "PPG SIGNAL", COLOR_CYAN, 2);
  GC9A01_DrawPowerStatus(data);

  GC9A01_DrawText(28, 42, "SQ", COLOR_GRAY, COLOR_BLACK, 1);
  (void)snprintf(buf, sizeof(buf), "%u%%", (unsigned int)data->ppg_signal_quality);
  GC9A01_DrawText(28, 54, buf, quality_color, COLOR_BLACK, 2);
  GC9A01_DrawText(126, 42, "SPO2", COLOR_GRAY, COLOR_BLACK, 1);
  if (data->spo2_valid != 0U)
  {
    (void)snprintf(buf, sizeof(buf), "%d%%", (int)data->spo2_percent);
    GC9A01_DrawText(132, 54, buf, COLOR_MAGENTA, COLOR_BLACK, 2);
  }
  else
  {
    GC9A01_DrawText(144, 54, "--", COLOR_GRAY, COLOR_BLACK, 2);
  }

  GC9A01_DrawFastHLine(chart_x, mid_y, chart_w, COLOR_DARK);
  GC9A01_DrawRect(chart_x, chart_y, chart_w, chart_h, COLOR_DARK);

  if (ppg_wave_count > 1U)
  {
    int16_t prev_x = chart_x;
    int16_t prev_y = mid_y;

    for (uint8_t i = 0U; i < ppg_wave_count; i++)
    {
      uint8_t idx = (uint8_t)((ppg_wave_index + GC9A01_PPG_WAVE_POINTS - ppg_wave_count + i) % GC9A01_PPG_WAVE_POINTS);
      int16_t x = (int16_t)(chart_x + ((int32_t)i * (chart_w - 1)) / (GC9A01_PPG_WAVE_POINTS - 1));
      int16_t y = (int16_t)(mid_y - ppg_wave[idx]);

      if (y < chart_y + 2)
      {
        y = chart_y + 2;
      }
      else if (y > chart_y + chart_h - 3)
      {
        y = chart_y + chart_h - 3;
      }

      if (i > 0U)
      {
        GC9A01_DrawLine(prev_x, prev_y, x, y, COLOR_GREEN);
      }

      prev_x = x;
      prev_y = y;
    }
  }

  GC9A01_DrawCenteredText(168, quality_text, quality_color, 2);
  if (data->heart_rate_bpm > 0)
  {
    (void)snprintf(buf, sizeof(buf), "HR %d BPM", (int)data->heart_rate_bpm);
    GC9A01_DrawCenteredText(194, buf, COLOR_RED, 1);
  }
  else
  {
    GC9A01_DrawCenteredText(194, "HR MEASURING", COLOR_GRAY, 1);
  }
  GC9A01_DrawPageIndicator(GC9A01_PAGE_PPG);
  GC9A01_Flush();
}

static void GC9A01_RenderMotionPage(const HealthData_t *data)
{
  char buf[24];
  uint32_t distance_m;
  uint32_t kcal_x10;
  uint16_t motion_color;
  const int16_t chart_x = 28;
  const int16_t chart_y = 138;
  const int16_t chart_w = 184;
  const int16_t chart_h = 50;
  const int16_t bar_w = 3;

  if (data == NULL)
  {
    return;
  }

  motion_color = GC9A01_MotionColor(data->motion);
  GC9A01_FillScreen(COLOR_BLACK);
  GC9A01_DrawRing(120, 120, 116, 2, COLOR_DARK);
  GC9A01_DrawCenteredText(14, "MOTION", COLOR_CYAN, 2);
  GC9A01_DrawPowerStatus(data);

  GC9A01_DrawCenteredText(42, "STEPS", COLOR_GRAY, 2);
  (void)snprintf(buf, sizeof(buf), "%lu", (unsigned long)data->steps);
  GC9A01_DrawCenteredText(66, buf, COLOR_WHITE, 5);
  GC9A01_DrawCenteredText(106, HealthData_MotionString(data->motion), motion_color, 2);

  distance_m = ((data->steps * 7UL) + 5UL) / 10UL;
  kcal_x10 = ((distance_m * 42UL) + 50UL) / 100UL;

  GC9A01_DrawText(36, 48, "M", COLOR_GRAY, COLOR_BLACK, 1);
  (void)snprintf(buf, sizeof(buf), "%lu", (unsigned long)distance_m);
  GC9A01_DrawText(28, 62, buf, COLOR_CYAN, COLOR_BLACK, 2);

  GC9A01_DrawText(158, 48, "KCAL", COLOR_GRAY, COLOR_BLACK, 1);
  (void)snprintf(buf, sizeof(buf), "%lu.%lu",
                 (unsigned long)(kcal_x10 / 10UL),
                 (unsigned long)(kcal_x10 % 10UL));
  GC9A01_DrawText(166, 62, buf, COLOR_ORANGE, COLOR_BLACK, 2);

  GC9A01_DrawText(24, 190, "STILL", COLOR_BLUE, COLOR_BLACK, 1);
  GC9A01_DrawText(82, 190, "MOVE", COLOR_ORANGE, COLOR_BLACK, 1);
  GC9A01_DrawText(134, 190, "WALK", COLOR_GREEN, COLOR_BLACK, 1);
  GC9A01_DrawText(188, 190, "RUN", COLOR_RED, COLOR_BLACK, 1);

  GC9A01_DrawRect(chart_x, chart_y, chart_w, chart_h, COLOR_DARK);
  GC9A01_DrawFastHLine(chart_x, (int16_t)(chart_y + chart_h - 18), chart_w, COLOR_DARK);

  for (uint8_t i = 0U; i < motion_wave_count; i++)
  {
    uint8_t idx = (uint8_t)((motion_wave_index + GC9A01_MOTION_POINTS - motion_wave_count + i) % GC9A01_MOTION_POINTS);
    int16_t x = (int16_t)(chart_x + 3 + ((int32_t)i * (chart_w - 8)) / GC9A01_MOTION_POINTS);
    int16_t h = motion_wave[idx];
    uint16_t color = (h > 35) ? COLOR_GREEN : ((h > 18) ? COLOR_ORANGE : COLOR_BLUE);

    if (h > (chart_h - 4))
    {
      h = chart_h - 4;
    }
    GC9A01_FillRect(x, (int16_t)(chart_y + chart_h - 2 - h), bar_w, h, color);
  }

  GC9A01_DrawPageIndicator(GC9A01_PAGE_MOTION);
  GC9A01_Flush();
}

static void GC9A01_RenderEnvPage(const HealthData_t *data)
{
  char buf[24];

  if (data == NULL)
  {
    return;
  }

  GC9A01_FillScreen(COLOR_BLACK);
  GC9A01_DrawRing(120, 120, 116, 2, COLOR_DARK);
  GC9A01_DrawCenteredText(14, "ENV", COLOR_CYAN, 2);
  GC9A01_DrawHomeIcon(150, 18, COLOR_GREEN);
  GC9A01_DrawPowerStatus(data);

  if (data->environment_valid != 0U)
  {
    GC9A01_DrawText(54, 50, "TEMP", COLOR_GRAY, COLOR_BLACK, 2);
    (void)snprintf(buf, sizeof(buf), "%d", (int)data->temperature_c);
    GC9A01_DrawCenteredText(76, buf, COLOR_ORANGE, 5);
    GC9A01_DrawCircle(158, 80, 3, COLOR_CYAN);
    GC9A01_DrawText(166, 82, "C", COLOR_CYAN, COLOR_BLACK, 3);

    GC9A01_DrawText(58, 132, "HUMID", COLOR_GRAY, COLOR_BLACK, 2);
    (void)snprintf(buf, sizeof(buf), "%u%%", (unsigned int)data->humidity_percent);
    GC9A01_DrawCenteredText(156, buf, COLOR_CYAN, 4);
  }
  else
  {
    GC9A01_DrawCenteredText(80, "DHT11", COLOR_GRAY, 3);
    GC9A01_DrawCenteredText(118, "NO DATA", COLOR_ORANGE, 2);
    GC9A01_DrawCenteredText(152, "CHECK WIRE", COLOR_GRAY, 1);
  }

  GC9A01_DrawText(55, 204, "DHT11", (data->dht11_ready != 0U) ? COLOR_GREEN : COLOR_RED, COLOR_BLACK, 1);
  GC9A01_DrawText(132, 204, data->environment_valid ? "VALID" : "WAIT", data->environment_valid ? COLOR_GREEN : COLOR_ORANGE, COLOR_BLACK, 1);
  GC9A01_DrawPageIndicator(GC9A01_PAGE_ENV);
  GC9A01_Flush();
}

static void GC9A01_RenderNfcPage(const HealthData_t *data)
{
  if (data == NULL)
  {
    return;
  }

  GC9A01_FillScreen(COLOR_BLACK);
  GC9A01_DrawRing(120, 120, 116, 2, (data->nfc_ready != 0U) ? COLOR_GREEN : COLOR_RED);
  GC9A01_DrawCenteredText(12, "NFC RECORD", COLOR_CYAN, 2);
  GC9A01_DrawPowerStatus(data);

  GC9A01_DrawNfcMark(68, 46, 6);
  GC9A01_DrawCenteredText(154, (data->nfc_ready != 0U) ? "TAP PHONE" : "NFC OFF", (data->nfc_ready != 0U) ? COLOR_GREEN : COLOR_RED, 2);
  GC9A01_DrawCenteredText(180, "HEALTH FILE", COLOR_WHITE, 1);
  GC9A01_DrawCenteredText(198, "FHIR WEB", COLOR_GRAY, 1);

  GC9A01_DrawPageIndicator(GC9A01_PAGE_NFC);
  GC9A01_Flush();
}

static void GC9A01_RenderWechatPayPage(const HealthData_t *data)
{
  (void)data;

  GC9A01_FillScreen(COLOR_BLACK);
  GC9A01_DrawRing(120, 120, 116, 2, COLOR_DARK);
  GC9A01_DrawCenteredText(6, "PAY", COLOR_GREEN, 2);
  GC9A01_DrawRgb565Bitmap(28,
                          28,
                          WECHAT_PAY_QR_WIDTH,
                          WECHAT_PAY_QR_HEIGHT,
                          wechat_pay_qr_pixels);
  GC9A01_DrawPageIndicator(GC9A01_PAGE_WECHAT_PAY);
  GC9A01_Flush();
}

static void GC9A01_GPIOInit(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GC9A01_DC_PORT, GC9A01_DC_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GC9A01_RST_PORT, GC9A01_RST_PIN, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GC9A01_BLK_PORT, GC9A01_BLK_PIN, GPIO_PIN_RESET);

  GPIO_InitStruct.Pin = GC9A01_CS_PIN | GC9A01_DC_PIN | GC9A01_RST_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GC9A01_BLK_PIN;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

static void GC9A01_Reset(void)
{
  HAL_GPIO_WritePin(GC9A01_RST_PORT, GC9A01_RST_PIN, GPIO_PIN_RESET);
  HAL_Delay(20);
  HAL_GPIO_WritePin(GC9A01_RST_PORT, GC9A01_RST_PIN, GPIO_PIN_SET);
  HAL_Delay(120);
}

static HAL_StatusTypeDef GC9A01_WriteCommand(uint8_t command)
{
  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GC9A01_DC_PORT, GC9A01_DC_PIN, GPIO_PIN_RESET);
  if (HAL_SPI_Transmit(&hspi1, &command, 1, GC9A01_SPI_TIMEOUT_MS) != HAL_OK)
  {
    HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
    (void)HAL_SPI_Abort(&hspi1);
    return HAL_ERROR;
  }
  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
  return HAL_OK;
}

static HAL_StatusTypeDef GC9A01_WriteData(const uint8_t *data, uint16_t len)
{
  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GC9A01_DC_PORT, GC9A01_DC_PIN, GPIO_PIN_SET);
  if (HAL_SPI_Transmit(&hspi1, (uint8_t *)data, len, GC9A01_SPI_TIMEOUT_MS) != HAL_OK)
  {
    HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
    (void)HAL_SPI_Abort(&hspi1);
    return HAL_ERROR;
  }
  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
  return HAL_OK;
}

static HAL_StatusTypeDef GC9A01_WriteReg(uint8_t command, const uint8_t *data, uint16_t len)
{
  if (GC9A01_WriteCommand(command) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if ((data != NULL) && (len > 0U))
  {
    return GC9A01_WriteData(data, len);
  }

  return HAL_OK;
}

static HAL_StatusTypeDef GC9A01_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
  uint8_t data[4];

  data[0] = (uint8_t)(x0 >> 8);
  data[1] = (uint8_t)(x0 & 0xFFU);
  data[2] = (uint8_t)(x1 >> 8);
  data[3] = (uint8_t)(x1 & 0xFFU);
  if ((GC9A01_WriteCommand(GC9A01_CMD_CASET) != HAL_OK) ||
      (GC9A01_WriteData(data, 4) != HAL_OK))
  {
    return HAL_ERROR;
  }

  data[0] = (uint8_t)(y0 >> 8);
  data[1] = (uint8_t)(y0 & 0xFFU);
  data[2] = (uint8_t)(y1 >> 8);
  data[3] = (uint8_t)(y1 & 0xFFU);
  if ((GC9A01_WriteCommand(GC9A01_CMD_RASET) != HAL_OK) ||
      (GC9A01_WriteData(data, 4) != HAL_OK) ||
      (GC9A01_WriteCommand(GC9A01_CMD_RAMWR) != HAL_OK))
  {
    return HAL_ERROR;
  }

  return HAL_OK;
}

static void GC9A01_FinishAsyncTransfer(HAL_StatusTypeDef status)
{
  GC9A01_TransferDoneCallback_t callback = gc9a01_dma_callback;
  void *context = gc9a01_dma_context;

  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
  gc9a01_dma_busy = 0U;
  gc9a01_dma_callback = NULL;
  gc9a01_dma_context = NULL;

  if (callback != NULL)
  {
    callback(status, context);
  }
}

static void GC9A01_Flush(void)
{
  uint8_t line[GC9A01_WIDTH * 2U];

  if (GC9A01_SetWindow(0, 0, GC9A01_WIDTH - 1U, GC9A01_HEIGHT - 1U) != HAL_OK)
  {
    return;
  }

  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GC9A01_DC_PORT, GC9A01_DC_PIN, GPIO_PIN_SET);
  for (uint16_t y = 0; y < GC9A01_HEIGHT; y++)
  {
    for (uint16_t x = 0; x < GC9A01_WIDTH; x++)
    {
      uint16_t color = frame_buffer[(y * GC9A01_WIDTH) + x];
      line[x * 2U] = (uint8_t)(color >> 8);
      line[(x * 2U) + 1U] = (uint8_t)(color & 0xFFU);
    }
    if (HAL_SPI_Transmit(&hspi1, line, sizeof(line), GC9A01_SPI_TIMEOUT_MS) != HAL_OK)
    {
      (void)HAL_SPI_Abort(&hspi1);
      break;
    }
  }
  HAL_GPIO_WritePin(GC9A01_CS_PORT, GC9A01_CS_PIN, GPIO_PIN_SET);
}

static void GC9A01_FillScreen(uint16_t color)
{
  for (uint32_t i = 0; i < (GC9A01_WIDTH * GC9A01_HEIGHT); i++)
  {
    frame_buffer[i] = color;
  }
}

static void GC9A01_ShowStartupTest(void)
{
  GC9A01_FillRect(0, 0, 80, GC9A01_HEIGHT, COLOR_RED);
  GC9A01_FillRect(80, 0, 80, GC9A01_HEIGHT, COLOR_GREEN);
  GC9A01_FillRect(160, 0, 80, GC9A01_HEIGHT, COLOR_BLUE);
  GC9A01_Flush();
  HAL_Delay(350);
}

static void GC9A01_DrawPixel(int16_t x, int16_t y, uint16_t color)
{
  if ((x < 0) || (y < 0) || (x >= (int16_t)GC9A01_WIDTH) || (y >= (int16_t)GC9A01_HEIGHT))
  {
    return;
  }

  frame_buffer[((uint16_t)y * GC9A01_WIDTH) + (uint16_t)x] = color;
}

static void GC9A01_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
{
  int16_t dx = (x1 > x0) ? (int16_t)(x1 - x0) : (int16_t)(x0 - x1);
  int16_t sx = (x0 < x1) ? 1 : -1;
  int16_t dy = (y1 > y0) ? (int16_t)(y0 - y1) : (int16_t)(y1 - y0);
  int16_t sy = (y0 < y1) ? 1 : -1;
  int16_t err = (int16_t)(dx + dy);

  while (1)
  {
    int16_t e2;

    GC9A01_DrawPixel(x0, y0, color);
    if ((x0 == x1) && (y0 == y1))
    {
      break;
    }

    e2 = (int16_t)(2 * err);
    if (e2 >= dy)
    {
      err = (int16_t)(err + dy);
      x0 = (int16_t)(x0 + sx);
    }
    if (e2 <= dx)
    {
      err = (int16_t)(err + dx);
      y0 = (int16_t)(y0 + sy);
    }
  }
}

static void GC9A01_DrawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color)
{
  if ((y < 0) || (y >= (int16_t)GC9A01_HEIGHT) || (w <= 0))
  {
    return;
  }
  if (x < 0)
  {
    w += x;
    x = 0;
  }
  if ((x + w) > (int16_t)GC9A01_WIDTH)
  {
    w = (int16_t)GC9A01_WIDTH - x;
  }
  if (w <= 0)
  {
    return;
  }

  for (int16_t i = 0; i < w; i++)
  {
    frame_buffer[((uint16_t)y * GC9A01_WIDTH) + (uint16_t)(x + i)] = color;
  }
}

static void GC9A01_DrawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
  GC9A01_DrawFastHLine(x, y, w, color);
  GC9A01_DrawFastHLine(x, (int16_t)(y + h - 1), w, color);
  for (int16_t yy = y; yy < (y + h); yy++)
  {
    GC9A01_DrawPixel(x, yy, color);
    GC9A01_DrawPixel((int16_t)(x + w - 1), yy, color);
  }
}

static void GC9A01_FillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
  for (int16_t yy = y; yy < (y + h); yy++)
  {
    GC9A01_DrawFastHLine(x, yy, w, color);
  }
}

static void GC9A01_DrawCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color)
{
  int16_t f = 1 - r;
  int16_t ddF_x = 1;
  int16_t ddF_y = (int16_t)(-2 * r);
  int16_t x = 0;
  int16_t y = r;

  GC9A01_DrawPixel(x0, (int16_t)(y0 + r), color);
  GC9A01_DrawPixel(x0, (int16_t)(y0 - r), color);
  GC9A01_DrawPixel((int16_t)(x0 + r), y0, color);
  GC9A01_DrawPixel((int16_t)(x0 - r), y0, color);

  while (x < y)
  {
    if (f >= 0)
    {
      y--;
      ddF_y += 2;
      f += ddF_y;
    }
    x++;
    ddF_x += 2;
    f += ddF_x;

    GC9A01_DrawPixel((int16_t)(x0 + x), (int16_t)(y0 + y), color);
    GC9A01_DrawPixel((int16_t)(x0 - x), (int16_t)(y0 + y), color);
    GC9A01_DrawPixel((int16_t)(x0 + x), (int16_t)(y0 - y), color);
    GC9A01_DrawPixel((int16_t)(x0 - x), (int16_t)(y0 - y), color);
    GC9A01_DrawPixel((int16_t)(x0 + y), (int16_t)(y0 + x), color);
    GC9A01_DrawPixel((int16_t)(x0 - y), (int16_t)(y0 + x), color);
    GC9A01_DrawPixel((int16_t)(x0 + y), (int16_t)(y0 - x), color);
    GC9A01_DrawPixel((int16_t)(x0 - y), (int16_t)(y0 - x), color);
  }
}

static void GC9A01_DrawRing(int16_t x0, int16_t y0, int16_t radius, uint8_t thickness, uint16_t color)
{
  for (uint8_t i = 0; i < thickness; i++)
  {
    GC9A01_DrawCircle(x0, y0, (int16_t)(radius - i), color);
  }
}

static void GC9A01_DrawChar(int16_t x, int16_t y, char ch, uint16_t color, uint16_t bg, uint8_t scale)
{
  const uint8_t *glyph = GC9A01_FontForChar(ch);

  for (uint8_t col = 0; col < 5U; col++)
  {
    uint8_t bits = glyph[col];
    for (uint8_t row = 0; row < 7U; row++)
    {
      uint16_t pixel_color = ((bits & (1U << row)) != 0U) ? color : bg;
      if (scale <= 1U)
      {
        GC9A01_DrawPixel((int16_t)(x + col), (int16_t)(y + row), pixel_color);
      }
      else
      {
        GC9A01_FillRect((int16_t)(x + (col * scale)),
                        (int16_t)(y + (row * scale)),
                        scale,
                        scale,
                        pixel_color);
      }
    }
  }
}

static void GC9A01_DrawText(int16_t x, int16_t y, const char *text, uint16_t color, uint16_t bg, uint8_t scale)
{
  int16_t cursor = x;

  while ((text != NULL) && (*text != '\0'))
  {
    GC9A01_DrawChar(cursor, y, *text, color, bg, scale);
    cursor = (int16_t)(cursor + (6 * scale));
    text++;
  }
}

static void GC9A01_DrawCenteredText(int16_t y, const char *text, uint16_t color, uint8_t scale)
{
  uint16_t len = (uint16_t)strlen(text);
  int16_t width = (int16_t)(len * 6U * scale);
  int16_t x = (int16_t)(((int16_t)GC9A01_WIDTH - width) / 2);
  GC9A01_DrawText(x, y, text, color, COLOR_BLACK, scale);
}

static void GC9A01_DrawRgb565Bitmap(int16_t x, int16_t y, uint16_t w, uint16_t h, const uint16_t *pixels)
{
  if (pixels == NULL)
  {
    return;
  }

  for (uint16_t row = 0U; row < h; row++)
  {
    int16_t yy = (int16_t)(y + (int16_t)row);
    if ((yy < 0) || (yy >= (int16_t)GC9A01_HEIGHT))
    {
      continue;
    }

    for (uint16_t col = 0U; col < w; col++)
    {
      int16_t xx = (int16_t)(x + (int16_t)col);
      if ((xx < 0) || (xx >= (int16_t)GC9A01_WIDTH))
      {
        continue;
      }

      frame_buffer[(uint32_t)yy * GC9A01_WIDTH + (uint32_t)xx] =
          pixels[(uint32_t)row * w + (uint32_t)col];
    }
  }
}

static void GC9A01_DrawPowerStatus(const HealthData_t *data)
{
  char text[8];
  uint16_t color;

  if (data == NULL)
  {
    return;
  }

  if (data->power_source == HEALTH_POWER_USB)
  {
    (void)snprintf(text, sizeof(text), "USB");
    color = COLOR_CYAN;
  }
  else if ((data->power_source == HEALTH_POWER_BATTERY) && (data->battery_valid != 0U))
  {
    (void)snprintf(text, sizeof(text), "%d%%", (int)data->battery_percent);
    color = (data->battery_percent <= 20) ? COLOR_RED : COLOR_GREEN;
  }
  else
  {
    (void)snprintf(text, sizeof(text), "PWR");
    color = COLOR_GRAY;
  }

  GC9A01_DrawText(168, 30, text, color, COLOR_BLACK, 1);
}

static void GC9A01_DrawPageIndicator(Gc9a01Page_t page)
{
  char text[8];
  uint32_t page_num = (uint32_t)page + 1U;

  if (page_num > (uint32_t)GC9A01_PAGE_COUNT)
  {
    page_num = 1U;
  }

  (void)snprintf(text, sizeof(text), "P%lu/%u",
                 (unsigned long)page_num,
                 (unsigned int)GC9A01_PAGE_COUNT);
  GC9A01_DrawCenteredText((page == GC9A01_PAGE_WECHAT_PAY) ? 222 : 212,
                          text,
                          COLOR_GRAY,
                          1);
}

static void GC9A01_DrawHomeIcon(int16_t x, int16_t y, uint16_t color)
{
  GC9A01_DrawLine(x, y + 8, x + 8, y, color);
  GC9A01_DrawLine(x + 8, y, x + 16, y + 8, color);
  GC9A01_DrawRect(x + 3, y + 8, 11, 9, color);
  GC9A01_DrawRect(x + 7, y + 12, 4, 5, color);
}

static void GC9A01_DrawNfcMark(int16_t x, int16_t y, int16_t scale)
{
  static const uint8_t mark[13] =
  {
    0x7FU, 0x41U, 0x5DU, 0x55U, 0x5DU, 0x41U, 0x7FU,
    0x12U, 0x6BU, 0x2DU, 0x75U, 0x29U, 0x7BU
  };

  GC9A01_FillRect(x, y, (int16_t)(13 * scale), (int16_t)(13 * scale), COLOR_WHITE);

  for (int16_t row = 0; row < 13; row++)
  {
    for (int16_t col = 0; col < 7; col++)
    {
      if ((mark[row] & (1U << col)) != 0U)
      {
        GC9A01_FillRect((int16_t)(x + (col * scale)),
                        (int16_t)(y + (row * scale)),
                        scale,
                        scale,
                        COLOR_BLACK);
      }
    }

    for (int16_t col = 7; col < 13; col++)
    {
      uint8_t bit = (uint8_t)(((row * 5) + col) & 0x07);
      if (((mark[(row + col) % 13] >> bit) & 0x01U) != 0U)
      {
        GC9A01_FillRect((int16_t)(x + (col * scale)),
                        (int16_t)(y + (row * scale)),
                        scale,
                        scale,
                        COLOR_BLACK);
      }
    }
  }

  GC9A01_DrawRect((int16_t)(x - 2), (int16_t)(y - 2), (int16_t)((13 * scale) + 4), (int16_t)((13 * scale) + 4), COLOR_CYAN);
}

static void GC9A01_DrawClock(void)
{
  char text[8];
  uint32_t seconds = (GC9A01_CompileTimeSeconds() + (HAL_GetTick() / 1000U)) % 86400U;
  uint32_t hours = seconds / 3600U;
  uint32_t minutes = (seconds / 60U) % 60U;

  (void)snprintf(text, sizeof(text), "%02lu:%02lu",
                 (unsigned long)hours,
                 (unsigned long)minutes);
  GC9A01_DrawCenteredText(46, text, COLOR_WHITE, 5);
}

static void GC9A01_DrawDate(void)
{
  char text[12];
  uint32_t year;
  uint32_t month;
  uint32_t day;
  uint32_t elapsed_days = (GC9A01_CompileTimeSeconds() + (HAL_GetTick() / 1000U)) / 86400U;

  GC9A01_CompileDate(&year, &month, &day);

  while (elapsed_days > 0U)
  {
    day++;
    if (day > GC9A01_DaysInMonth(year, month))
    {
      day = 1U;
      month++;
      if (month > 12U)
      {
        month = 1U;
        year++;
      }
    }
    elapsed_days--;
  }

  (void)snprintf(text, sizeof(text), "%04lu-%02lu-%02lu",
                 (unsigned long)year,
                 (unsigned long)month,
                 (unsigned long)day);
  GC9A01_DrawCenteredText(88, text, COLOR_GRAY, 1);
}

static uint32_t GC9A01_CompileTimeSeconds(void)
{
  const char *time_text = __TIME__;
  uint32_t hours = ((uint32_t)(time_text[0] - '0') * 10U) + (uint32_t)(time_text[1] - '0');
  uint32_t minutes = ((uint32_t)(time_text[3] - '0') * 10U) + (uint32_t)(time_text[4] - '0');
  uint32_t seconds = ((uint32_t)(time_text[6] - '0') * 10U) + (uint32_t)(time_text[7] - '0');

  return (hours * 3600U) + (minutes * 60U) + seconds;
}

static void GC9A01_CompileDate(uint32_t *year, uint32_t *month, uint32_t *day)
{
  const char *date_text = __DATE__;

  *month = GC9A01_MonthFromText(date_text);
  *day = 0U;

  if ((date_text[4] >= '0') && (date_text[4] <= '9'))
  {
    *day = (uint32_t)(date_text[4] - '0') * 10U;
  }
  if ((date_text[5] >= '0') && (date_text[5] <= '9'))
  {
    *day += (uint32_t)(date_text[5] - '0');
  }

  *year = ((uint32_t)(date_text[7] - '0') * 1000U) +
          ((uint32_t)(date_text[8] - '0') * 100U) +
          ((uint32_t)(date_text[9] - '0') * 10U) +
          (uint32_t)(date_text[10] - '0');

  if ((*month == 0U) || (*day == 0U))
  {
    *year = 2026U;
    *month = 1U;
    *day = 1U;
  }
}

static uint32_t GC9A01_MonthFromText(const char *month_text)
{
  static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";

  for (uint32_t i = 0U; i < 12U; i++)
  {
    if (strncmp(month_text, &months[i * 3U], 3U) == 0)
    {
      return i + 1U;
    }
  }

  return 0U;
}

static uint32_t GC9A01_DaysInMonth(uint32_t year, uint32_t month)
{
  static const uint8_t days[12] =
  {
    31U, 28U, 31U, 30U, 31U, 30U, 31U, 31U, 30U, 31U, 30U, 31U
  };

  if ((month == 2U) && (GC9A01_IsLeapYear(year) != 0U))
  {
    return 29U;
  }

  if ((month < 1U) || (month > 12U))
  {
    return 31U;
  }

  return days[month - 1U];
}

static uint8_t GC9A01_IsLeapYear(uint32_t year)
{
  if ((year % 400U) == 0U)
  {
    return 1U;
  }

  if ((year % 100U) == 0U)
  {
    return 0U;
  }

  return ((year % 4U) == 0U) ? 1U : 0U;
}

static const uint8_t *GC9A01_FontForChar(char ch)
{
  if ((ch >= 'a') && (ch <= 'z'))
  {
    ch = (char)(ch - ('a' - 'A'));
  }

  if ((ch >= '0') && (ch <= '9'))
  {
    return font_digits[ch - '0'];
  }
  if ((ch >= 'A') && (ch <= 'Z'))
  {
    return font_upper[ch - 'A'];
  }
  if (ch == ':')
  {
    return font_colon;
  }
  if (ch == '-')
  {
    return font_dash;
  }
  if (ch == '%')
  {
    return font_percent;
  }
  if (ch == '/')
  {
    return font_slash;
  }

  return font_blank;
}

static uint16_t GC9A01_MotionColor(HealthMotionState_t motion)
{
  switch (motion)
  {
    case HEALTH_MOTION_RUNNING:
      return COLOR_RED;

    case HEALTH_MOTION_WALKING:
      return COLOR_GREEN;

    case HEALTH_MOTION_MOVING:
      return COLOR_ORANGE;

    case HEALTH_MOTION_STILL:
    default:
      return COLOR_BLUE;
  }
}
