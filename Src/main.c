/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    GPIO/GPIO_IOToggle/Src/main.c
  * @author  MCD Application Team
  * @brief   This example describes how to configure and use GPIOs through
  *          the STM32U5xx HAL API.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2022 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "health_data.h"
#include "dht11_app.h"
#include "gc9a01_display.h"
#include "lsm6dso_app.h"
#include "lvgl_port.h"
#include "max30105_app.h"
#include "nfc_health_app.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum
{
  MOTION_STATE_STILL = 0,
  MOTION_STATE_MOVING,
  MOTION_STATE_WALKING,
  MOTION_STATE_RUNNING
} MotionState_t;

typedef enum
{
  POWER_STATE_ACTIVE = 0,
  POWER_STATE_HR_MEASURE,
  POWER_STATE_SCREEN_OFF
} PowerState_t;


/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define LSM6DSO_WHO_AM_I_REG   0x0F
#define LSM6DSO_WHO_AM_I_VAL   0x6C
#define LSM6DSO_ADDR_LOW       0x6A
#define LSM6DSO_ADDR_HIGH      0x6B
#define LSM6DSO_ADDR            0x6A

#define LSM6DSO_CTRL1_XL        0x10
#define LSM6DSO_CTRL2_G         0x11
#define LSM6DSO_CTRL3_C         0x12

#define LSM6DSO_OUTX_L_G        0x22
#define LSM6DSO_OUTX_L_A        0x28

#define LSM6DSO_ACCEL_SENS_2G_G_PER_LSB     0.000061f
#define LSM6DSO_GYRO_SENS_250DPS_PER_LSB    0.00875f

#define MOTION_STILL_LOW_G                  0.95f
#define MOTION_STILL_HIGH_G                 1.05f

#define GYRO_CALIB_SAMPLES      100
#define GYRO_CALIB_DELAY_MS     20

#define ACC_MAG_FILTER_ALPHA                0.10f
#define ACC_MAG_VALID_MIN_MG                 200
#define LSM6DSO_INVALID_RECOVERY_SAMPLES       3U
#define MOTION_DELTA_STILL_MG               80
#define MOTION_DELTA_MOVING_MG              150

#define STEP_PEAK_LEVEL_MG            1300
#define STEP_RELEASE_LEVEL_MG         1200
#define STEP_MIN_INTERVAL_MS          300

#define WALKING_HOLD_MS                3000
#define RUNNING_HOLD_MS                3000
#define RUNNING_STEP_MAX_INTERVAL_MS    500U

#define MOTION_SAMPLE_INTERVAL_MS       200U
#define HEALTH_PRINT_INTERVAL_MS       1000U
#define HEART_RATE_HOLD_MS            60000U
#define DHT11_SAMPLE_INTERVAL_MS       2000U
#define DHT11_SAMPLE_INTERVAL_SLEEP_MS 30000U
#define PPG_DIAG_INTERVAL_MS           1000U
#define MAX30105_IDLE_SAMPLE_INTERVAL_MS 250U
#define MAX30105_POLL_FALLBACK_INTERVAL_MS MAX30105_SAMPLE_INTERVAL_MS
#define HEALTH_PRINT_SLEEP_INTERVAL_MS 5000U
#define NFC_HEALTH_SLEEP_PUBLISH_INTERVAL_MS 60000U
#ifndef HEALTH_RECORD_WEB_URL
#define HEALTH_RECORD_WEB_URL          ""
#endif
#define BOARD_LED_DIAG_ENABLE           0U
#define DISPLAY_REFRESH_INTERVAL_MS     500U
#define SOS_DISPLAY_REFRESH_INTERVAL_MS 500U
#define STOPWATCH_DISPLAY_REFRESH_INTERVAL_MS 50U
#define RTC_WAKEUP_INTERVAL_S            30U
#define USER_BUTTON_DEBOUNCE_MS         250U
#define USER_BUTTON_DOUBLE_CLICK_MS      450U
#define USER_BUTTON_STOPWATCH_RESET_MS 1000U
#define USER_BUTTON_SELF_TEST_HOLD_MS  1000U
#define USER_BUTTON_SOS_HOLD_MS        3000U
#define SCREEN_IDLE_TIMEOUT_MS        15000U
#define SCREEN_WAKE_MOTION_DELTA_MG     220
#define BUZZER_TIMER_HZ             1000000U
#define BUZZER_SOS_DUTY_PERCENT          50U
#define LSM6DSO_INT_IRQn              EXTI1_IRQn
#define MAX30105_INT_IRQn             EXTI2_IRQn
#define LSM6DSO_WAKE_SOURCE_WU_IA          0x08U
#define LSM6DSO_MODE_SETTLE_MS               100U
#define PURE_STOP0_MEASURE_MODE          0U
#define LOW_POWER_SLEEP_IDLE             1U
#define LOW_POWER_STOP_MODE              2U /* 0: Sleep, 1: STOP0, 2: STOP2 */
#define LOW_POWER_STOP_TRACE             1U
#define USE_LVGL_STAGE1                  1U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

I2C_HandleTypeDef hi2c1;

I2C_HandleTypeDef hi2c2;

SPI_HandleTypeDef hspi1;
DMA_HandleTypeDef handle_GPDMA1_Channel0;

RTC_HandleTypeDef hrtc;

UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
static float acc_mag_filtered_g = 1.0f;
static uint8_t acc_filter_initialized = 0;
static uint8_t motion_is_moving = 0;
static uint8_t lsm6dso_invalid_accel_count = 0U;

static uint32_t step_count = 0;
static uint32_t last_step_tick = 0;
static uint32_t last_running_tick = 0;
static uint8_t step_peak_armed = 1;

static uint32_t last_motion_tick = 0;
static MotionState_t motion_state = MOTION_STATE_STILL;

static HealthData_t health_data;
static Max30105Context_t max30105_ctx;
static NfcHealthContext_t nfc_health_ctx;
static TIM_HandleTypeDef htim2;

static uint8_t imu_ready = 0;
static uint8_t max30105_ready = 0;
static uint8_t nfc_ready = 0;
static uint8_t dht11_ready = 0;
static uint8_t display_ready = 0;
static Gc9a01Page_t display_page = GC9A01_PAGE_HEALTH;
static PowerState_t power_state = POWER_STATE_ACTIVE;
static uint8_t sos_mode = 0U;
static uint8_t screen_on = 1U;
static uint8_t screen_refresh_enabled = 1U;
static uint32_t last_screen_activity_tick = 0U;
static uint8_t lvgl_ready = 0U;
static volatile uint8_t lsm6dso_wakeup_irq_pending = 0U;
static volatile uint8_t max30105_data_irq_pending = 0U;
static volatile uint8_t user_button_irq_pending = 0U;
static volatile uint8_t rtc_wakeup_pending = 0U;
static uint32_t lsm6dso_wakeup_irq_count = 0U;
static uint32_t max30105_data_irq_count = 0U;
static uint32_t rtc_wakeup_count = 0U;
static uint32_t low_power_stop_entry_count = 0U;
static uint32_t low_power_stop_wake_count = 0U;
static uint8_t buzzer_ready = 0U;
static uint8_t buzzer_sos_enabled = 0U;
static uint8_t buzzer_output_on = 0U;
static uint32_t buzzer_sos_start_tick = 0U;
static uint16_t buzzer_frequency_hz = 0U;
static uint8_t buzzer_pin_pwm_mode = 0U;

static int32_t spo2_red_dc = 0;
static int32_t spo2_ir_dc = 0;
static int32_t spo2_red_ac_level = 0;
static int32_t spo2_ir_ac_level = 0;

static char last_nfc_text[NFC_HEALTH_TEXT_MAX + 1U] = {0};
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void SystemPower_Config(void);
static void MX_GPIO_Init(void);
static void MX_ICACHE_Init(void);
static void MX_I2C1_Init(void);
static void MX_I2C2_Init(void);
static void MX_SPI1_Init(void);
static void MX_RTC_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */
static void uart_printf(const char *fmt, ...);
static void health_print_summary(void);
static HAL_StatusTypeDef nfc_publish_if_changed(void);
static HealthMotionState_t health_motion_from_motion_state(MotionState_t state);
static void i2c_scan(void);
static void i2c_scan_bus(I2C_HandleTypeDef *hi2c, const char *name);
static void step_counter_update(int32_t acc_mag_mg);
static HAL_StatusTypeDef lsm6dso_read_print_raw(void);
static uint8_t lsm6dso_sample_accel_valid(const ImuSample_t *sample);
static void lsm6dso_recover_after_invalid_accel(uint32_t now);
static void motion_update(ImuSample_t *sample);
static void motion_print(const ImuSample_t *sample);
static const char *motion_state_to_string(MotionState_t state);
static void ppg_update_metrics(const Max30105Sample_t *sample, const Max30105Heart_t *heart);
#if (PURE_STOP0_MEASURE_MODE == 0U)
static void lsm6dso_int_gpio_init(void);
#endif
static void lsm6dso_wakeup_irq_update(uint32_t now);
static void max30105_int_gpio_init(void);
static void max30105_int_set_enabled(uint8_t enabled);
static uint8_t max30105_data_irq_consume(uint32_t now);
static void user_button_update(uint32_t now);
static void user_button_single_action(uint32_t now);
static void user_button_double_action(uint32_t now);
static void sos_mode_set(uint8_t enabled, uint32_t now);
static HAL_StatusTypeDef buzzer_init(void);
static void buzzer_sos_set(uint8_t enabled, uint32_t now);
static void buzzer_update(uint32_t now);
static void buzzer_output_set(uint16_t frequency_hz, uint8_t duty_percent);
static void buzzer_output_stop(void);
static void buzzer_pin_set_pwm_mode(void);
static void buzzer_pin_set_low_leakage(void);
static void screen_note_activity(uint32_t now, uint8_t wake_screen);
static void screen_power_update(uint32_t now);
static void power_set_state(PowerState_t next_state, uint32_t now);
static uint8_t screen_can_refresh(void);
static void low_power_idle_update(void);
static void low_power_enter_stop(void);
static void power_source_update(void);
#if (LOW_POWER_STOP_TRACE != 0U)
static const char *low_power_stop_mode_string(void);
#endif
static uint8_t rtc_wakeup_consume(uint32_t now);
static const char *power_state_to_string(PowerState_t state);
static Max30105PowerMode_t max30105_desired_power_mode(void);
static const char *max30105_power_mode_string(Max30105PowerMode_t mode);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void power_source_update(void)
{
  HealthPowerSource_t source =
      ((CoreDebug->DHCSR & CoreDebug_DHCSR_C_DEBUGEN_Msk) != 0U) ?
      HEALTH_POWER_USB : HEALTH_POWER_BATTERY;

  HealthData_SetPower(&health_data, source, -1, 0U);
}

static void uart_printf(const char *fmt, ...)
{
  char buf[128];
  va_list args;

  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);

  HAL_UART_Transmit(&huart1, (uint8_t *)buf, strlen(buf), HAL_MAX_DELAY);
}

static void health_print_summary(void)
{
  char summary[256];

  (void)HealthData_FormatSummary(&health_data, summary, sizeof(summary));
  uart_printf("HEALTH %s\r\n", summary);
}

static HAL_StatusTypeDef nfc_publish_if_changed(void)
{
  char nfc_text[sizeof(last_nfc_text)];
  const uint8_t use_web_url = (HEALTH_RECORD_WEB_URL[0] != '\0');
  HAL_StatusTypeDef status;

  if (use_web_url)
  {
    (void)HealthData_FormatNfcUrl(&health_data, HEALTH_RECORD_WEB_URL,
                                  nfc_text, sizeof(nfc_text));
  }
  else
  {
    (void)HealthData_FormatNfcText(&health_data, nfc_text, sizeof(nfc_text));
  }

  if (strcmp(nfc_text, last_nfc_text) == 0)
  {
    return HAL_OK;
  }

  status = use_web_url ? NFC_Health_PublishUri(&nfc_health_ctx, nfc_text)
                       : NFC_Health_PublishText(&nfc_health_ctx, nfc_text);
  if (status != HAL_OK)
  {
    return HAL_ERROR;
  }

  strncpy(last_nfc_text, nfc_text, sizeof(last_nfc_text) - 1U);
  last_nfc_text[sizeof(last_nfc_text) - 1U] = '\0';
  return HAL_OK;
}


static void i2c_scan(void)
{
  i2c_scan_bus(&hi2c1, "I2C1");
  i2c_scan_bus(&hi2c2, "I2C2");
}

static void i2c_scan_bus(I2C_HandleTypeDef *hi2c, const char *name)
{
  uart_printf("\r\n%s scan start\r\n", name);

  for (uint8_t addr = 0x08; addr <= 0x77; addr++)
  {
    if (HAL_I2C_IsDeviceReady(hi2c, addr << 1, 2, 10) == HAL_OK)
    {
      uart_printf("%s found device at 0x%02X\r\n", name, addr);
    }
  }

  uart_printf("%s scan end\r\n", name);
}

static HealthMotionState_t health_motion_from_motion_state(MotionState_t state)
{
  switch (state)
  {
    case MOTION_STATE_RUNNING:
      return HEALTH_MOTION_RUNNING;

    case MOTION_STATE_WALKING:
      return HEALTH_MOTION_WALKING;

    case MOTION_STATE_MOVING:
      return HEALTH_MOTION_MOVING;

    case MOTION_STATE_STILL:
    default:
      return HEALTH_MOTION_STILL;
  }
}

static const char *motion_state_to_string(MotionState_t state)
{
  switch (state)
  {
    case MOTION_STATE_RUNNING:
      return "RUNNING";

    case MOTION_STATE_WALKING:
      return "WALKING";

    case MOTION_STATE_MOVING:
      return "MOVING";

    case MOTION_STATE_STILL:
    default:
      return "STILL";
  }
}

static void ppg_update_metrics(const Max30105Sample_t *sample, const Max30105Heart_t *heart)
{
  int32_t red_ac;
  int32_t ir_ac;
  int32_t red_abs;
  int32_t ir_abs;
  uint8_t quality;
  int16_t spo2 = -1;
  uint8_t spo2_valid = 0U;

  if ((sample == NULL) || (heart == NULL) || (heart->finger_present == 0U))
  {
    spo2_red_dc = 0;
    spo2_ir_dc = 0;
    spo2_red_ac_level = 0;
    spo2_ir_ac_level = 0;
    HealthData_SetPpgMetrics(&health_data, 0U, -1, 0U);
    return;
  }

  if (spo2_red_dc == 0)
  {
    spo2_red_dc = (int32_t)sample->red;
    spo2_ir_dc = (int32_t)sample->ir;
  }
  else
  {
    spo2_red_dc += ((int32_t)sample->red - spo2_red_dc) / 16;
    spo2_ir_dc += ((int32_t)sample->ir - spo2_ir_dc) / 16;
  }

  red_ac = (int32_t)sample->red - spo2_red_dc;
  ir_ac = (int32_t)sample->ir - spo2_ir_dc;
  red_abs = (red_ac >= 0) ? red_ac : -red_ac;
  ir_abs = (ir_ac >= 0) ? ir_ac : -ir_ac;
  spo2_red_ac_level += (red_abs - spo2_red_ac_level) / 8;
  spo2_ir_ac_level += (ir_abs - spo2_ir_ac_level) / 8;

  if (heart->ac_level <= 0)
  {
    quality = 0U;
  }
  else if (heart->ac_level >= 900L)
  {
    quality = 100U;
  }
  else
  {
    quality = (uint8_t)(((uint32_t)heart->ac_level * 100U) / 900U);
  }

  if ((heart->confidence > 0U) && (quality < 100U))
  {
    uint32_t boosted = (uint32_t)quality + ((uint32_t)heart->confidence / 4U);
    quality = (boosted > 100U) ? 100U : (uint8_t)boosted;
  }

  if ((spo2_red_dc > 50000L) &&
      (spo2_ir_dc > 50000L) &&
      (spo2_red_ac_level > 30L) &&
      (spo2_ir_ac_level > 60L) &&
      (quality >= 25U))
  {
    int32_t ratio_x100 =
        (int32_t)(((int64_t)spo2_red_ac_level * (int64_t)spo2_ir_dc * 100LL) /
                  ((int64_t)spo2_ir_ac_level * (int64_t)spo2_red_dc));

    spo2 = (int16_t)(110L - ((25L * ratio_x100) / 100L));
    if (spo2 > 100)
    {
      spo2 = 100;
    }
    else if (spo2 < 70)
    {
      spo2 = 70;
    }
    spo2_valid = 1U;
  }

  HealthData_SetPpgMetrics(&health_data, quality, spo2, spo2_valid);
}

#if (PURE_STOP0_MEASURE_MODE == 0U)
static void lsm6dso_int_gpio_init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();

  gpio.Pin = LSM6DSO_INT_Pin;
  gpio.Mode = GPIO_MODE_IT_RISING;
  gpio.Pull = GPIO_PULLDOWN;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LSM6DSO_INT_GPIO_Port, &gpio);

  HAL_NVIC_SetPriority(LSM6DSO_INT_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(LSM6DSO_INT_IRQn);
}
#endif

static void lsm6dso_wakeup_irq_update(uint32_t now)
{
  uint8_t source = 0U;
  HAL_StatusTypeDef status;

  if (lsm6dso_wakeup_irq_pending == 0U)
  {
    return;
  }

  lsm6dso_wakeup_irq_pending = 0U;
  lsm6dso_wakeup_irq_count++;
  status = (imu_ready != 0U) ?
      LSM6DSO_ReadWakeupSource(&source) :
      HAL_ERROR;

  if ((status == HAL_OK) &&
      ((source & LSM6DSO_WAKE_SOURCE_WU_IA) != 0U))
  {
    screen_note_activity(now, 1U);
    uart_printf("LSM6DSO wake IRQ #%lu SRC=0x%02X\r\n",
                (unsigned long)lsm6dso_wakeup_irq_count,
                (unsigned int)source);
  }
  else
  {
    uart_printf("LSM6DSO IRQ ignored #%lu SRC=0x%02X\r\n",
                (unsigned long)lsm6dso_wakeup_irq_count,
                (unsigned int)source);
  }
}

static void max30105_int_gpio_init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOC_CLK_ENABLE();

  gpio.Pin = MAX30105_INT_Pin;
  gpio.Mode = GPIO_MODE_IT_FALLING;
  gpio.Pull = GPIO_PULLUP;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(MAX30105_INT_GPIO_Port, &gpio);

  HAL_NVIC_SetPriority(MAX30105_INT_IRQn, 6, 0);
  HAL_NVIC_EnableIRQ(MAX30105_INT_IRQn);
}

static void max30105_int_set_enabled(uint8_t enabled)
{
  uint8_t status1;
  uint8_t status2;

  if (enabled != 0U)
  {
    (void)MAX30105_ReadInterruptStatus(&status1, &status2);
    max30105_data_irq_pending = 0U;
    HAL_NVIC_EnableIRQ(MAX30105_INT_IRQn);
  }
  else
  {
    HAL_NVIC_DisableIRQ(MAX30105_INT_IRQn);
    max30105_data_irq_pending = 0U;
  }
}

static uint8_t max30105_data_irq_consume(uint32_t now)
{
  uint8_t status1 = 0U;
  uint8_t status2 = 0U;

  if (max30105_data_irq_pending == 0U)
  {
    return 0U;
  }

  max30105_data_irq_pending = 0U;
  max30105_data_irq_count++;

  if ((max30105_ready != 0U) &&
      (MAX30105_ReadInterruptStatus(&status1, &status2) == HAL_OK))
  {
    (void)status2;
    if ((status1 & 0x40U) == 0U)
    {
      return 0U;
    }
  }

  (void)now;
  return 1U;
}

void HAL_GPIO_EXTI_Rising_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == LSM6DSO_INT_Pin)
  {
    lsm6dso_wakeup_irq_pending = 1U;
  }
}

void HAL_GPIO_EXTI_Falling_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == MAX30105_INT_Pin)
  {
    max30105_data_irq_pending = 1U;
  }
}

void BSP_PB_Callback(Button_TypeDef Button)
{
  if (Button == BUTTON_USER)
  {
    user_button_irq_pending = 1U;
  }
}

void HAL_RTCEx_WakeUpTimerEventCallback(RTC_HandleTypeDef *rtc)
{
  if (rtc->Instance == RTC)
  {
    rtc_wakeup_pending = 1U;
  }
}

static void user_button_update(uint32_t now)
{
  static uint8_t prev_pressed = 0U;
  static uint8_t long_press_handled = 0U;
  static uint8_t press_woke_screen = 0U;
  static uint8_t short_press_pending = 0U;
  static uint32_t press_start_tick = 0U;
  static uint32_t short_press_tick = 0U;
  uint8_t pressed = (BSP_PB_GetState(BUTTON_USER) == BUTTON_PRESSED) ? 1U : 0U;
  uint8_t irq_pressed = user_button_irq_pending;
  uint8_t was_screen_off = (screen_on == 0U) ? 1U : 0U;

  if ((short_press_pending != 0U) &&
      (pressed == 0U) &&
      ((now - short_press_tick) > USER_BUTTON_DOUBLE_CLICK_MS))
  {
    short_press_pending = 0U;
    user_button_single_action(now);
  }

  if (irq_pressed != 0U)
  {
    user_button_irq_pending = 0U;
  }

  if (pressed != 0U)
  {
    screen_note_activity(now, was_screen_off);
  }

  if ((pressed != 0U) &&
      ((prev_pressed == 0U) || (press_start_tick == 0U)))
  {
    press_start_tick = now;
    long_press_handled = 0U;
    press_woke_screen = 0U;

    if (was_screen_off != 0U)
    {
      press_woke_screen = 1U;
    }
  }

  if ((pressed != 0U) &&
      (long_press_handled == 0U) &&
      ((now - press_start_tick) >= USER_BUTTON_SOS_HOLD_MS))
  {
    short_press_pending = 0U;
    sos_mode_set((sos_mode == 0U) ? 1U : 0U, now);
    long_press_handled = 1U;
    press_woke_screen = 0U;
  }

  if ((pressed == 0U) && (prev_pressed != 0U))
  {
    if ((long_press_handled == 0U) &&
        (press_woke_screen == 0U))
    {
      uint32_t press_duration = now - press_start_tick;

      if (sos_mode != 0U)
      {
        short_press_pending = 0U;
        screen_note_activity(now, 0U);
      }
      else if ((lvgl_ready != 0U) &&
               (LVGL_AppIsMenu() == 0U) &&
               (LVGL_AppGetPage() == GC9A01_PAGE_STOPWATCH) &&
               (press_duration >= USER_BUTTON_STOPWATCH_RESET_MS))
      {
        short_press_pending = 0U;
        LVGL_AppStopwatchReset();
        screen_note_activity(now, 0U);
      }
      else if ((lvgl_ready != 0U) &&
               (LVGL_AppIsMenu() != 0U) &&
               (press_duration >= USER_BUTTON_SELF_TEST_HOLD_MS))
      {
        short_press_pending = 0U;
        LVGL_AppSetSelfTest(&health_data,
                            1U,
                            display_ready,
                            buzzer_ready,
                            LOW_POWER_STOP_MODE);
        screen_note_activity(now, 0U);
      }
      else if (press_duration < USER_BUTTON_STOPWATCH_RESET_MS)
      {
        if ((short_press_pending != 0U) &&
            ((now - short_press_tick) <= USER_BUTTON_DOUBLE_CLICK_MS))
        {
          short_press_pending = 0U;
          user_button_double_action(now);
        }
        else
        {
          short_press_pending = 1U;
          short_press_tick = now;
        }
      }
    }

    press_start_tick = 0U;
    long_press_handled = 0U;
    press_woke_screen = 0U;
  }

  prev_pressed = pressed;
}

static void user_button_single_action(uint32_t now)
{
  if (sos_mode != 0U)
  {
    return;
  }

  if (lvgl_ready != 0U)
  {
    if (LVGL_AppIsMenu() != 0U)
    {
      LVGL_AppMenuNext(&health_data);
    }
    else if (LVGL_AppGetPage() == GC9A01_PAGE_STOPWATCH)
    {
      LVGL_AppStopwatchToggle();
    }
    screen_note_activity(now, 0U);
    return;
  }

  display_page = (Gc9a01Page_t)(((uint32_t)display_page + 1U) % (uint32_t)GC9A01_PAGE_COUNT);
  screen_note_activity(now, 0U);
  if (display_ready != 0U)
  {
    GC9A01_RenderPage(&health_data, display_page);
  }
}

static void user_button_double_action(uint32_t now)
{
  if (sos_mode != 0U)
  {
    return;
  }

  if (lvgl_ready != 0U)
  {
    if (LVGL_AppIsMenu() != 0U)
    {
      LVGL_AppMenuEnter(&health_data);
    }
    else
    {
      LVGL_AppReturnToMenu(&health_data);
    }
    screen_note_activity(now, 0U);
  }
}

static void sos_mode_set(uint8_t enabled, uint32_t now)
{
  uint8_t next = (enabled != 0U) ? 1U : 0U;

  if (sos_mode == next)
  {
    return;
  }

  sos_mode = next;
  buzzer_sos_set(sos_mode, now);
  HealthData_SetSosMode(&health_data, sos_mode);
  screen_note_activity(now, 1U);
  if (display_ready != 0U)
  {
    GC9A01_DisplayOn();
  }
  power_state = POWER_STATE_ACTIVE;
  screen_on = 1U;
  screen_refresh_enabled = 1U;
  if (lvgl_ready != 0U)
  {
    LVGL_PortSetPaused(0U, now);
  }

  if (lvgl_ready != 0U)
  {
    LVGL_AppSetSosMode(&health_data, sos_mode);
    LVGL_AppUpdate(&health_data, now);
    LVGL_PortTick(now);
  }
  else if ((display_ready != 0U) && (sos_mode == 0U))
  {
    GC9A01_RenderPage(&health_data, display_page);
  }

  if ((nfc_ready != 0U) && (nfc_publish_if_changed() != HAL_OK))
  {
    uart_printf("NFC SOS publish failed\r\n");
  }

  uart_printf("SOS mode: %s\r\n", (sos_mode != 0U) ? "ON" : "OFF");
}

static HAL_StatusTypeDef buzzer_init(void)
{
  TIM_OC_InitTypeDef pwm = {0};
  uint32_t timer_clock_hz;

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_TIM2_CLK_ENABLE();
  buzzer_pin_set_pwm_mode();

  timer_clock_hz = HAL_RCC_GetPCLK1Freq();
  if (timer_clock_hz < BUZZER_TIMER_HZ)
  {
    return HAL_ERROR;
  }

  htim2.Instance = TIM2;
  htim2.Init.Prescaler = (timer_clock_hz / BUZZER_TIMER_HZ) - 1U;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = (BUZZER_TIMER_HZ / 523U) - 1U;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    return HAL_ERROR;
  }

  pwm.OCMode = TIM_OCMODE_PWM1;
  pwm.Pulse = 0U;
  pwm.OCPolarity = TIM_OCPOLARITY_HIGH;
  pwm.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &pwm, TIM_CHANNEL_4) != HAL_OK)
  {
    return HAL_ERROR;
  }

  buzzer_output_stop();
  return HAL_OK;
}

static void buzzer_sos_set(uint8_t enabled, uint32_t now)
{
  buzzer_sos_enabled = (enabled != 0U) ? 1U : 0U;
  buzzer_sos_start_tick = now;

  if (buzzer_sos_enabled == 0U)
  {
    buzzer_output_stop();
  }
  else
  {
    buzzer_update(now);
  }
}

static void buzzer_update(uint32_t now)
{
  typedef struct
  {
    uint16_t frequency_hz;
    uint16_t duration_ms;
  } BuzzerNote_t;
  static const BuzzerNote_t melody[] =
  {
    {523U, 110U}, {659U, 110U}, {784U, 110U}, {1047U, 180U},
    {0U,    55U},
    {587U, 110U}, {698U, 110U}, {880U, 110U}, {1175U, 180U},
    {0U,    55U},
    {1047U, 100U}, {880U, 100U}, {784U, 100U}, {659U, 150U},
    {523U, 220U}, {0U, 300U}
  };
  uint32_t cycle_ms = 0U;
  uint32_t phase_ms;

  if ((buzzer_ready == 0U) || (buzzer_sos_enabled == 0U))
  {
    buzzer_output_stop();
    return;
  }

  for (uint32_t i = 0U; i < (sizeof(melody) / sizeof(melody[0])); i++)
  {
    cycle_ms += melody[i].duration_ms;
  }

  phase_ms = (now - buzzer_sos_start_tick) % cycle_ms;
  for (uint32_t i = 0U; i < (sizeof(melody) / sizeof(melody[0])); i++)
  {
    if (phase_ms < melody[i].duration_ms)
    {
      if (melody[i].frequency_hz == 0U)
      {
        buzzer_output_stop();
      }
      else
      {
        buzzer_output_set(melody[i].frequency_hz, BUZZER_SOS_DUTY_PERCENT);
      }
      return;
    }
    phase_ms -= melody[i].duration_ms;
  }

  buzzer_output_stop();
}

static void buzzer_output_set(uint16_t frequency_hz, uint8_t duty_percent)
{
  uint32_t period;
  uint32_t pulse;

  if ((buzzer_ready == 0U) || (frequency_hz == 0U) || (duty_percent == 0U))
  {
    buzzer_output_stop();
    return;
  }

  if (duty_percent > 50U)
  {
    duty_percent = 50U;
  }

  if ((buzzer_output_on != 0U) && (buzzer_frequency_hz == frequency_hz))
  {
    return;
  }

  __HAL_RCC_TIM2_CLK_ENABLE();
  buzzer_pin_set_pwm_mode();

  period = BUZZER_TIMER_HZ / frequency_hz;
  if (period < 2U)
  {
    period = 2U;
  }
  pulse = (period * duty_percent) / 100U;
  if (pulse == 0U)
  {
    pulse = 1U;
  }

  __HAL_TIM_SET_AUTORELOAD(&htim2, period - 1U);
  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, pulse);
  __HAL_TIM_SET_COUNTER(&htim2, 0U);
  if (buzzer_output_on == 0U)
  {
    if (HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_4) == HAL_OK)
    {
      buzzer_output_on = 1U;
      buzzer_frequency_hz = frequency_hz;
    }
  }
  else
  {
    buzzer_frequency_hz = frequency_hz;
  }
}

static void buzzer_output_stop(void)
{
  if (buzzer_output_on != 0U)
  {
    (void)HAL_TIM_PWM_Stop(&htim2, TIM_CHANNEL_4);
    buzzer_output_on = 0U;
  }
  buzzer_frequency_hz = 0U;
  if (htim2.Instance == TIM2)
  {
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_4, 0U);
  }
  buzzer_pin_set_low_leakage();
  __HAL_RCC_TIM2_CLK_DISABLE();
}

static void buzzer_pin_set_pwm_mode(void)
{
  GPIO_InitTypeDef gpio = {0};

  if (buzzer_pin_pwm_mode != 0U)
  {
    return;
  }

  __HAL_RCC_GPIOA_CLK_ENABLE();
  gpio.Pin = BUZZER_PWM_Pin;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  gpio.Alternate = GPIO_AF1_TIM2;
  HAL_GPIO_Init(BUZZER_PWM_GPIO_Port, &gpio);
  buzzer_pin_pwm_mode = 1U;
}

static void buzzer_pin_set_low_leakage(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  gpio.Pin = BUZZER_PWM_Pin;
  gpio.Mode = GPIO_MODE_ANALOG;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BUZZER_PWM_GPIO_Port, &gpio);
  buzzer_pin_pwm_mode = 0U;
}

static void screen_note_activity(uint32_t now, uint8_t wake_screen)
{
  last_screen_activity_tick = now;

  if (wake_screen != 0U)
  {
    if (power_state == POWER_STATE_SCREEN_OFF)
    {
      power_set_state(POWER_STATE_ACTIVE, now);
    }
  }
}

static void screen_power_update(uint32_t now)
{
  if (display_ready == 0U)
  {
    return;
  }

  if (sos_mode != 0U)
  {
    last_screen_activity_tick = now;
    if ((power_state == POWER_STATE_SCREEN_OFF) || (screen_on == 0U))
    {
      power_set_state(POWER_STATE_ACTIVE, now);
    }
    else
    {
      screen_on = 1U;
      screen_refresh_enabled = 1U;
    }
    return;
  }

  if (power_state == POWER_STATE_SCREEN_OFF)
  {
    return;
  }

  if (power_state == POWER_STATE_HR_MEASURE)
  {
    return;
  }

  if ((now - last_screen_activity_tick) >= SCREEN_IDLE_TIMEOUT_MS)
  {
    power_set_state(POWER_STATE_SCREEN_OFF, now);
  }
}

static void power_set_state(PowerState_t next_state, uint32_t now)
{
  if (power_state == next_state)
  {
    return;
  }

  power_state = next_state;

  if (next_state == POWER_STATE_SCREEN_OFF)
  {
    if (imu_ready != 0U)
    {
      uint8_t wake_source = 0U;

      /*
       * Changing the accelerometer ODR can briefly toggle INT1.  Mask that
       * transition, wait for the first 26 Hz samples, and clear both the
       * sensor source and MCU pending flag before accepting real motion.
       */
      HAL_NVIC_DisableIRQ(LSM6DSO_INT_IRQn);
      if (LSM6DSO_SetScreenOffMode() != HAL_OK)
      {
        uart_printf("LSM6DSO screen-off mode failed\r\n");
      }
      HAL_Delay(LSM6DSO_MODE_SETTLE_MS);
      (void)LSM6DSO_ReadWakeupSource(&wake_source);
      lsm6dso_wakeup_irq_pending = 0U;
      __HAL_GPIO_EXTI_CLEAR_IT(LSM6DSO_INT_Pin);
      HAL_NVIC_ClearPendingIRQ(LSM6DSO_INT_IRQn);
      HAL_NVIC_EnableIRQ(LSM6DSO_INT_IRQn);
    }
    if (max30105_ready != 0U)
    {
      max30105_int_set_enabled(0U);
    }
    screen_refresh_enabled = 0U;
    if (lvgl_ready != 0U)
    {
      LVGL_PortSetPaused(1U, now);
    }
    GC9A01_AbortAsyncTransfer();
    if (display_ready != 0U)
    {
      GC9A01_DisplayOff();
    }
    screen_on = 0U;
  }
  else
  {
    if ((imu_ready != 0U) && (LSM6DSO_SetActiveMode() != HAL_OK))
    {
      uart_printf("LSM6DSO active mode restore failed\r\n");
    }
    if (display_ready != 0U)
    {
      GC9A01_DisplayOn();
    }
    if (max30105_ready != 0U)
    {
      max30105_int_set_enabled(1U);
    }
    screen_on = 1U;
    screen_refresh_enabled = 1U;
    if (lvgl_ready != 0U)
    {
      LVGL_PortSetPaused(0U, now);
    }
    else if (display_ready != 0U)
    {
      GC9A01_RenderPage(&health_data, display_page);
    }
  }

  uart_printf("Power state: %s\r\n", power_state_to_string(power_state));
}

static uint8_t screen_can_refresh(void)
{
  return ((display_ready != 0U) &&
          (screen_on != 0U) &&
          (screen_refresh_enabled != 0U)) ? 1U : 0U;
}

static void low_power_idle_update(void)
{
  if (LOW_POWER_SLEEP_IDLE == 0U)
  {
    HAL_Delay(5);
    return;
  }

  if (power_state != POWER_STATE_SCREEN_OFF)
  {
    HAL_Delay(5);
    return;
  }

  if ((lsm6dso_wakeup_irq_pending != 0U) ||
      (user_button_irq_pending != 0U) ||
      (rtc_wakeup_pending != 0U))
  {
    return;
  }

  if ((max30105_ready != 0U) &&
      (max30105_ctx.power_mode != MAX30105_POWER_SHUTDOWN))
  {
    return;
  }

  HAL_SuspendTick();
  __disable_irq();
  if ((power_state == POWER_STATE_SCREEN_OFF) &&
      (lsm6dso_wakeup_irq_pending == 0U) &&
      (user_button_irq_pending == 0U) &&
      (rtc_wakeup_pending == 0U))
  {
    low_power_enter_stop();
    __enable_irq();
    return;
  }
  __enable_irq();
  HAL_ResumeTick();
}

static void low_power_enter_stop(void)
{
#if (LOW_POWER_STOP_MODE == 0U)
  __WFI();
#else
  low_power_stop_entry_count++;

#if (LOW_POWER_STOP_MODE == 2U)
  HAL_PWREx_EnterSTOP2Mode(PWR_STOPENTRY_WFI);
#elif (LOW_POWER_STOP_MODE == 1U)
  HAL_PWR_EnterSTOPMode(PWR_MAINREGULATOR_ON, PWR_STOPENTRY_WFI);
#else
#error "LOW_POWER_STOP_MODE must be 0 (Sleep), 1 (STOP0), or 2 (STOP2)"
#endif

  SystemClock_Config();
  HAL_ResumeTick();
  low_power_stop_wake_count++;
  __enable_irq();

#if (LOW_POWER_STOP_TRACE != 0U)
  uart_printf("Wake from %s #%lu/%lu\r\n",
              low_power_stop_mode_string(),
              (unsigned long)low_power_stop_wake_count,
              (unsigned long)low_power_stop_entry_count);
#endif
#endif
}

#if (LOW_POWER_STOP_TRACE != 0U)
static const char *low_power_stop_mode_string(void)
{
#if (LOW_POWER_STOP_MODE == 2U)
  return "STOP2";
#elif (LOW_POWER_STOP_MODE == 1U)
  return "STOP0";
#else
  return "SLEEP";
#endif
}
#endif

static uint8_t rtc_wakeup_consume(uint32_t now)
{
  if (rtc_wakeup_pending == 0U)
  {
    return 0U;
  }

  rtc_wakeup_pending = 0U;
  rtc_wakeup_count++;
  uart_printf("RTC wake #%lu UP=%lu\r\n",
              (unsigned long)rtc_wakeup_count,
              (unsigned long)now);

  return 1U;
}

static const char *power_state_to_string(PowerState_t state)
{
  switch (state)
  {
    case POWER_STATE_HR_MEASURE:
      return "HR_MEASURE";
    case POWER_STATE_SCREEN_OFF:
      return "SCREEN_OFF";
    case POWER_STATE_ACTIVE:
    default:
      return "ACTIVE";
  }
}

static Max30105PowerMode_t max30105_desired_power_mode(void)
{
  if (power_state == POWER_STATE_SCREEN_OFF)
  {
    return MAX30105_POWER_SHUTDOWN;
  }

  return MAX30105_POWER_ACTIVE;
}

static const char *max30105_power_mode_string(Max30105PowerMode_t mode)
{
  switch (mode)
  {
    case MAX30105_POWER_ACTIVE:
      return "ACTIVE";
    case MAX30105_POWER_IDLE:
      return "IDLE";
    case MAX30105_POWER_SHUTDOWN:
    default:
      return "SHUTDOWN";
  }
}



static void motion_update(ImuSample_t *sample)
{
	float acc_mag_g = sample->acc_mag_mg / 1000.0f;
  int32_t wake_delta_mg;

	if (acc_filter_initialized == 0)
	{
	  acc_mag_filtered_g = acc_mag_g;
	  acc_filter_initialized = 1;
	}
	else
	{
	  acc_mag_filtered_g += ACC_MAG_FILTER_ALPHA * (acc_mag_g - acc_mag_filtered_g);
	}

	sample->acc_mag_filtered_mg = (int32_t)(acc_mag_filtered_g * 1000.0f);
  int32_t motion_delta_mg =
      (sample->acc_mag_filtered_mg > 1000) ?
      (sample->acc_mag_filtered_mg - 1000) :
      (1000 - sample->acc_mag_filtered_mg);

  wake_delta_mg = (sample->acc_mag_mg > sample->acc_mag_filtered_mg) ?
      (sample->acc_mag_mg - sample->acc_mag_filtered_mg) :
      (sample->acc_mag_filtered_mg - sample->acc_mag_mg);

  if ((wake_delta_mg > SCREEN_WAKE_MOTION_DELTA_MG) ||
      (motion_delta_mg > SCREEN_WAKE_MOTION_DELTA_MG))
  {
    screen_note_activity(HAL_GetTick(), 1U);
  }

  GC9A01_AddMotionSample((wake_delta_mg > motion_delta_mg) ? wake_delta_mg : motion_delta_mg);

  if (motion_delta_mg > MOTION_DELTA_MOVING_MG)
  {
    motion_is_moving = 1;
  }
  else if (motion_delta_mg < MOTION_DELTA_STILL_MG)
  {
    motion_is_moving = 0;
  }

  step_counter_update(sample->acc_mag_mg);

  if ((last_running_tick != 0U) &&
      ((HAL_GetTick() - last_running_tick) < RUNNING_HOLD_MS))
  {
    motion_state = MOTION_STATE_RUNNING;
  }
  else if ((last_motion_tick != 0U) &&
           ((HAL_GetTick() - last_motion_tick) < WALKING_HOLD_MS))
  {
    motion_state = MOTION_STATE_WALKING;
  }
  else if (motion_is_moving)
  {
    motion_state = MOTION_STATE_MOVING;
  }
  else
  {
    motion_state = MOTION_STATE_STILL;
  }

  HealthData_SetMotion(&health_data,
                       step_count,
                       health_motion_from_motion_state(motion_state));
}

static void motion_print(const ImuSample_t *sample)
{
  uart_printf("A[mg]: %ld %ld %ld | G[mdps]: %ld %ld %ld | MAG[mg]: %ld | MAG_F[mg]: %ld | %s | STEPS: %lu\r\n",
              (long)sample->ax_mg,
              (long)sample->ay_mg,
              (long)sample->az_mg,
              (long)sample->gx_mdps,
              (long)sample->gy_mdps,
              (long)sample->gz_mdps,
              (long)sample->acc_mag_mg,
              (long)sample->acc_mag_filtered_mg,
              motion_state_to_string(motion_state),
              (unsigned long)step_count);
}

static HAL_StatusTypeDef lsm6dso_read_print_raw(void)
{
  ImuSample_t imu;
  uint32_t now = HAL_GetTick();

  if (LSM6DSO_ReadSample(&imu) != HAL_OK)
  {
    uart_printf("Read raw data failed\r\n");
    return HAL_ERROR;
  }

  if (lsm6dso_sample_accel_valid(&imu) == 0U)
  {
    lsm6dso_invalid_accel_count++;
    imu.acc_mag_filtered_mg = (int32_t)(acc_mag_filtered_g * 1000.0f);

    if ((lsm6dso_invalid_accel_count == 1U) ||
        (lsm6dso_invalid_accel_count >= LSM6DSO_INVALID_RECOVERY_SAMPLES))
    {
      uart_printf("LSM6DSO accel invalid #%u A=%ld,%ld,%ld MAG=%ld; skip motion/steps\r\n",
                  (unsigned int)lsm6dso_invalid_accel_count,
                  (long)imu.ax_mg,
                  (long)imu.ay_mg,
                  (long)imu.az_mg,
                  (long)imu.acc_mag_mg);
    }

    if (lsm6dso_invalid_accel_count >= LSM6DSO_INVALID_RECOVERY_SAMPLES)
    {
      lsm6dso_recover_after_invalid_accel(now);
      lsm6dso_invalid_accel_count = 0U;
    }

    return HAL_ERROR;
  }

  if (lsm6dso_invalid_accel_count != 0U)
  {
    uart_printf("LSM6DSO accel recovered after %u invalid sample(s)\r\n",
                (unsigned int)lsm6dso_invalid_accel_count);
    lsm6dso_invalid_accel_count = 0U;
    acc_filter_initialized = 0U;
  }

  motion_update(&imu);
  motion_print(&imu);
  return HAL_OK;
}

static uint8_t lsm6dso_sample_accel_valid(const ImuSample_t *sample)
{
  if (sample == NULL)
  {
    return 0U;
  }

  /*
   * A stationary board should still measure roughly 1 g from gravity.
   * Treat near-zero acceleration as a stale/invalid accelerometer frame so
   * it does not look like heavy motion and poison the step filter.
   */
  return (sample->acc_mag_mg >= ACC_MAG_VALID_MIN_MG) ? 1U : 0U;
}

static void lsm6dso_recover_after_invalid_accel(uint32_t now)
{
  HAL_StatusTypeDef status;

  status = (screen_on != 0U) ? LSM6DSO_SetActiveMode() : LSM6DSO_SetScreenOffMode();
#if (PURE_STOP0_MEASURE_MODE == 0U)
  if (status == HAL_OK)
  {
    status = LSM6DSO_EnableWakeupInterrupt();
  }
#endif

  acc_mag_filtered_g = 1.0f;
  acc_filter_initialized = 0U;
  motion_is_moving = 0U;
  motion_state = MOTION_STATE_STILL;
  HealthData_SetMotion(&health_data,
                       step_count,
                       health_motion_from_motion_state(motion_state));

  uart_printf("LSM6DSO accel recovery %s at UP=%lu mode=%s\r\n",
              (status == HAL_OK) ? "OK" : "ERROR",
              (unsigned long)now,
              (screen_on != 0U) ? "ACTIVE" : "SCREEN_OFF");
}



static void step_counter_update(int32_t acc_mag_mg)
{
  uint32_t now = HAL_GetTick();

  if (step_peak_armed && (acc_mag_mg > STEP_PEAK_LEVEL_MG))
  {
    uint32_t dt = now - last_step_tick;

    if ((last_step_tick == 0) ||
        (dt >= STEP_MIN_INTERVAL_MS))
    {
      if ((last_step_tick != 0U) && (dt <= RUNNING_STEP_MAX_INTERVAL_MS))
      {
        last_running_tick = now;
      }

    	step_count++;
    	last_step_tick = now;
    	last_motion_tick = now;
      screen_note_activity(now, 1U);
    }

    step_peak_armed = 0;
  }

  if (acc_mag_mg < STEP_RELEASE_LEVEL_MG)
  {
    step_peak_armed = 1;
  }
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  /* STM32U5xx HAL library initialization:
       - Configure the Flash prefetch
       - Configure the Systick to generate an interrupt each 1 msec
       - Set NVIC Group Priority to 3
       - Low Level Initialization
     */
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the System Power */
  SystemPower_Config();

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ICACHE_Init();
  MX_I2C1_Init();
  MX_I2C2_Init();
  MX_SPI1_Init();
  MX_USART1_UART_Init();
  MX_RTC_Init();
  /* USER CODE BEGIN 2 */
  HealthData_Init(&health_data);
  buzzer_ready = (buzzer_init() == HAL_OK) ? 1U : 0U;
  uart_printf("Buzzer PWM: %s PA3/A0 TIM2_CH4 duty=%u%%\r\n",
              (buzzer_ready != 0U) ? "READY" : "ERROR",
              (unsigned int)BUZZER_SOS_DUTY_PERCENT);
  power_source_update();
  if (GC9A01_DisplayInit() == HAL_OK)
  {
    display_ready = 1U;
    power_state = POWER_STATE_ACTIVE;
    screen_on = 1U;
    screen_refresh_enabled = 1U;
    last_screen_activity_tick = HAL_GetTick();
  }
  else
  {
    uart_printf("GC9A01 display init failed\r\n");
  }

#if (BOARD_LED_DIAG_ENABLE != 0U)
  GPIO_InitTypeDef GPIO_InitStruct = {0};

   /* -1- Enable GPIO Clock (to be able to program the configuration registers) */
  LED1_GPIO_CLK_ENABLE();
  LED2_GPIO_CLK_ENABLE();

  /* -2- Configure IO in output push-pull mode to drive external LEDs */
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;

  GPIO_InitStruct.Pin = LED1_PIN;
  HAL_GPIO_Init(LED1_GPIO_PORT, &GPIO_InitStruct);
  GPIO_InitStruct.Pin = LED2_PIN;
  HAL_GPIO_Init(LED2_GPIO_PORT, &GPIO_InitStruct);
#endif

  if (BSP_PB_Init(BUTTON_USER, BUTTON_MODE_EXTI) != BSP_ERROR_NONE)
  {
    uart_printf("USER button init failed\r\n");
  }
#if (PURE_STOP0_MEASURE_MODE == 0U)
  lsm6dso_int_gpio_init();
#endif

  DHT11_Init();
  uart_printf("\r\nDHT11 test start: +->3V3, -->GND, S->PA0\r\n");
  HealthData_SetSensorReady(&health_data, HEALTH_SENSOR_DHT11, dht11_ready);

  uart_printf("\r\nLSM6DSO bring-up start\r\n");

  i2c_scan();

  uint8_t whoami = 0;

  if (LSM6DSO_ReadWhoAmI(LSM6DSO_ADDR_LOW, &whoami) == HAL_OK)
  {
    uart_printf("Read 0x6A WHO_AM_I = 0x%02X\r\n", whoami);
  }
  else if (LSM6DSO_ReadWhoAmI(LSM6DSO_ADDR_HIGH, &whoami) == HAL_OK)
  {
    uart_printf("Read 0x6B WHO_AM_I = 0x%02X\r\n", whoami);
  }
  else
  {
    uart_printf("LSM6DSO not responding\r\n");
  }

  if (whoami == LSM6DSO_WHO_AM_I_VAL)
  {
    uart_printf("LSM6DSO OK\r\n");
    if (LSM6DSO_Init() == HAL_OK)
    {
      HAL_Delay(100);
      LSM6DSO_CalibrateGyro();
#if (PURE_STOP0_MEASURE_MODE == 0U)
      if (LSM6DSO_EnableWakeupInterrupt() == HAL_OK)
      {
        uart_printf("LSM6DSO wake-up interrupt enabled: INT1 -> PA1\r\n");
      }
      else
      {
        uart_printf("LSM6DSO wake-up interrupt config failed\r\n");
      }
#else
      uart_printf("LSM6DSO wake-up interrupt disabled for pure STOP0 measurement\r\n");
#endif
      imu_ready = 1U;
    }
    else
    {
      uart_printf("LSM6DSO init failed\r\n");
    }
  }
  else
  {
    uart_printf("LSM6DSO WHO_AM_I mismatch\r\n");
  }

  HealthData_SetSensorReady(&health_data, HEALTH_SENSOR_IMU, imu_ready);

  uart_printf("\r\nMAX30105 bring-up start\r\n");
  max30105_int_gpio_init();
  if (MAX30105_Init(&max30105_ctx) == HAL_OK)
  {
    max30105_ready = 1U;
    uart_printf("MAX30105 ready, PART_ID = 0x%02X\r\n", max30105_ctx.part_id);
    if (MAX30105_EnableDataReadyInterrupt(1U) == HAL_OK)
    {
      max30105_int_set_enabled(1U);
      uart_printf("MAX30105 data-ready interrupt enabled: INT -> PC2\r\n");
    }
    else
    {
      uart_printf("MAX30105 data-ready interrupt config failed\r\n");
    }
  }
  else
  {
    uart_printf("MAX30105 not responding or PART_ID mismatch, read 0x%02X\r\n", max30105_ctx.part_id);
  }
  HealthData_SetSensorReady(&health_data, HEALTH_SENSOR_MAX30105, max30105_ready);

  uart_printf("\r\nST25DV64KC NFC bring-up start\r\n");
  if (NFC_Health_Init(&nfc_health_ctx) == HAL_OK)
  {
    nfc_ready = 1U;
    uart_printf("ST25DV64KC NFC user memory ready\r\n");
  }
  else
  {
    uart_printf("ST25DV64KC NFC not responding, will skip publish\r\n");
  }
  HealthData_SetSensorReady(&health_data, HEALTH_SENSOR_NFC, nfc_ready);
  if ((display_ready != 0U) && (USE_LVGL_STAGE1 == 0U))
  {
    GC9A01_RenderHealth(&health_data);
  }
  if ((nfc_ready != 0U) && (nfc_publish_if_changed() != HAL_OK))
  {
    uart_printf("Initial NFC publish failed\r\n");
  }
  if ((display_ready != 0U) && (USE_LVGL_STAGE1 != 0U))
  {
    if (LVGL_PortInit() == HAL_OK)
    {
      lvgl_ready = 1U;
      LVGL_AppCreate(&health_data);
      LVGL_PortTick(HAL_GetTick());
      uart_printf("LVGL stage2 watch UI ready\r\n");
    }
    else
    {
      uart_printf("LVGL stage1 init failed\r\n");
    }
  }
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  uint32_t last_motion_sample_tick = 0;
  uint32_t last_ppg_sample_tick = 0;
  uint32_t last_ppg_success_tick = 0;
  uint32_t last_ppg_reinit_tick = 0;
  uint32_t last_heart_valid_tick = 0;
  uint32_t last_health_print_tick = 0;
  uint32_t last_nfc_publish_tick = 0;
  uint32_t last_dht11_sample_tick = 0;
  uint32_t last_ppg_diag_tick = 0;
  uint32_t last_display_refresh_tick = 0;

  while (1)
  {
    uint32_t now = HAL_GetTick();
    uint32_t dht11_interval_ms;
    uint32_t health_print_interval_ms;
    uint32_t nfc_publish_interval_ms;
    uint32_t display_refresh_interval_ms;
    uint32_t ppg_sample_interval_ms;
    Max30105PowerMode_t desired_ppg_mode;
    uint8_t rtc_wakeup_now;
    uint8_t max30105_irq_now;

    user_button_update(now);
    buzzer_update(now);
    power_source_update();
    screen_power_update(now);
    lsm6dso_wakeup_irq_update(now);
    max30105_irq_now = max30105_data_irq_consume(now);
    rtc_wakeup_now = rtc_wakeup_consume(now);
    if ((lvgl_ready != 0U) && (screen_can_refresh() != 0U))
    {
      LVGL_PortTick(now);
    }

    if ((now - last_motion_sample_tick) >= MOTION_SAMPLE_INTERVAL_MS)
    {
      last_motion_sample_tick = now;

#if (BOARD_LED_DIAG_ENABLE != 0U)
      HAL_GPIO_TogglePin(LED1_GPIO_PORT, LED1_PIN);
      HAL_GPIO_TogglePin(LED2_GPIO_PORT, LED2_PIN);
#endif

      if (imu_ready != 0U)
      {
        (void)lsm6dso_read_print_raw();
      }
    }

    dht11_interval_ms = (power_state == POWER_STATE_SCREEN_OFF) ?
        DHT11_SAMPLE_INTERVAL_SLEEP_MS :
        DHT11_SAMPLE_INTERVAL_MS;
    health_print_interval_ms = (power_state == POWER_STATE_SCREEN_OFF) ?
        HEALTH_PRINT_SLEEP_INTERVAL_MS :
        HEALTH_PRINT_INTERVAL_MS;
    nfc_publish_interval_ms = (power_state == POWER_STATE_SCREEN_OFF) ?
        NFC_HEALTH_SLEEP_PUBLISH_INTERVAL_MS :
        NFC_HEALTH_PUBLISH_INTERVAL_MS;
    if (sos_mode != 0U)
    {
      display_refresh_interval_ms = SOS_DISPLAY_REFRESH_INTERVAL_MS;
    }
    else if ((lvgl_ready != 0U) &&
             (LVGL_AppIsMenu() == 0U) &&
             (LVGL_AppGetPage() == GC9A01_PAGE_STOPWATCH))
    {
      display_refresh_interval_ms = STOPWATCH_DISPLAY_REFRESH_INTERVAL_MS;
      if (LVGL_AppStopwatchIsRunning() != 0U)
      {
        screen_note_activity(now, 0U);
      }
    }
    else
    {
      display_refresh_interval_ms = DISPLAY_REFRESH_INTERVAL_MS;
    }

    desired_ppg_mode = max30105_desired_power_mode();
    if ((max30105_ready != 0U) && (max30105_ctx.power_mode != desired_ppg_mode))
    {
      if (MAX30105_SetPowerMode(&max30105_ctx, desired_ppg_mode) == HAL_OK)
      {
        last_ppg_sample_tick = now;
        last_ppg_success_tick = 0U;
        last_ppg_diag_tick = now;
        if (desired_ppg_mode == MAX30105_POWER_SHUTDOWN)
        {
          HealthData_SetPpg(&health_data, 0, 0, 0, 0);
          HealthData_SetPpgMetrics(&health_data, 0U, -1, 0U);
          HealthData_SetHeartRate(&health_data, -1, 0);
        }
        uart_printf("MAX30105 power: %s\r\n", max30105_power_mode_string(desired_ppg_mode));
      }
      else
      {
        uart_printf("MAX30105 power switch failed: %s\r\n", max30105_power_mode_string(desired_ppg_mode));
      }
    }

    if ((max30105_ready == 0U) &&
        (screen_on != 0U) &&
        ((now - last_ppg_reinit_tick) > 5000U))
    {
      last_ppg_reinit_tick = now;
      HealthData_SetPpg(&health_data, 0, 0, 0, 0);
      HealthData_SetPpgMetrics(&health_data, 0U, -1, 0U);
      HealthData_SetHeartRate(&health_data, -1, 0);
      uart_printf("MAX30105 offline, recovery init...\r\n");

      if (MAX30105_Init(&max30105_ctx) == HAL_OK)
      {
        max30105_ready = 1U;
        HealthData_SetSensorReady(&health_data, HEALTH_SENSOR_MAX30105, 1U);
        (void)MAX30105_EnableDataReadyInterrupt(1U);
        max30105_int_set_enabled(1U);
        last_ppg_sample_tick = now;
        last_ppg_success_tick = 0U;
        uart_printf("MAX30105 recovery OK, PART_ID = 0x%02X\r\n", max30105_ctx.part_id);
      }
      else
      {
        HealthData_SetSensorReady(&health_data, HEALTH_SENSOR_MAX30105, 0U);
        uart_printf("MAX30105 recovery failed\r\n");
      }
    }

    ppg_sample_interval_ms = (screen_on != 0U) ?
        MAX30105_POLL_FALLBACK_INTERVAL_MS :
        MAX30105_IDLE_SAMPLE_INTERVAL_MS;

    if ((max30105_ready != 0U) &&
        (max30105_ctx.power_mode != MAX30105_POWER_SHUTDOWN) &&
        (screen_on != 0U) &&
        ((max30105_irq_now != 0U) ||
         ((now - last_ppg_sample_tick) >= ppg_sample_interval_ms)))
    {
      Max30105Sample_t ppg_sample;
      Max30105Heart_t heart;

      last_ppg_sample_tick = now;

      HAL_StatusTypeDef ppg_status = MAX30105_ReadSample(&ppg_sample);

      if (ppg_status == HAL_OK)
      {
        last_ppg_success_tick = now;
        MAX30105_ProcessSample(&max30105_ctx, &ppg_sample, &heart);
        GC9A01_AddPpgSample(heart.ppg_ac);
        HealthData_SetPpg(&health_data,
                          ppg_sample.red,
                          ppg_sample.ir,
                          ppg_sample.green,
                          heart.finger_present);
        ppg_update_metrics(&ppg_sample, &heart);

        if ((sos_mode == 0U) && (heart.finger_present != 0U))
        {
          screen_note_activity(now, 1U);
          power_set_state(POWER_STATE_HR_MEASURE, now);
        }
        else if ((sos_mode == 0U) && (power_state == POWER_STATE_HR_MEASURE))
        {
          power_set_state(POWER_STATE_ACTIVE, now);
        }

        if ((heart.finger_present != 0U) && (heart.bpm > 0))
        {
          last_heart_valid_tick = now;
          HealthData_SetHeartRate(&health_data, heart.bpm, heart.confidence);
        }
        else if (heart.finger_present == 0U)
        {
          HealthData_SetHeartRate(&health_data, -1, 0);
        }
        else if (last_heart_valid_tick == 0U)
        {
          HealthData_SetHeartRate(&health_data, -1, 0);
        }
        else if (((now - last_heart_valid_tick) > HEART_RATE_HOLD_MS) &&
                 (health_data.heart_rate_bpm > 0))
        {
          HealthData_SetHeartRate(&health_data, health_data.heart_rate_bpm, 10U);
        }

        if ((now - last_ppg_diag_tick) >= PPG_DIAG_INTERVAL_MS)
        {
          uint8_t beat_seen = MAX30105_ConsumeBeatFlag(&max30105_ctx);

          last_ppg_diag_tick = now;
          uart_printf("PPGDBG R=%lu IR=%lu G=%lu F=%u AC=%ld LVL=%ld TH=%ld BEAT=%u RR=%u AVG=%ums BPM=%d CONF=%u\r\n",
                      (unsigned long)ppg_sample.red,
                      (unsigned long)ppg_sample.ir,
                      (unsigned long)ppg_sample.green,
                      (unsigned int)heart.finger_present,
                      (long)heart.ppg_ac,
                      (long)heart.ac_level,
                      (long)heart.threshold,
                      (unsigned int)beat_seen,
                      (unsigned int)heart.rr_count,
                      (unsigned int)heart.avg_rr_ms,
                      (int)heart.bpm,
                      (unsigned int)heart.confidence);
        }
      }
      else if ((((last_ppg_success_tick == 0U) && (now > 3000U)) ||
                ((last_ppg_success_tick != 0U) && ((now - last_ppg_success_tick) > 3000U))) &&
               ((now - last_ppg_reinit_tick) > 5000U))
      {
        last_ppg_reinit_tick = now;
        HealthData_SetPpg(&health_data, 0, 0, 0, 0);
        HealthData_SetPpgMetrics(&health_data, 0U, -1, 0U);
        HealthData_SetHeartRate(&health_data, -1, 0);

        uart_printf("MAX30105 no FIFO samples, reinit... status=%ld\r\n", (long)ppg_status);
        if (MAX30105_Init(&max30105_ctx) == HAL_OK)
        {
          max30105_ready = 1U;
          HealthData_SetSensorReady(&health_data, HEALTH_SENSOR_MAX30105, 1U);
          (void)MAX30105_EnableDataReadyInterrupt(1U);
          if (screen_on != 0U)
          {
            max30105_int_set_enabled(1U);
          }
          last_ppg_sample_tick = now;
          last_ppg_success_tick = 0U;
          uart_printf("MAX30105 reinit OK, PART_ID = 0x%02X\r\n", max30105_ctx.part_id);
        }
        else
        {
          max30105_ready = 0U;
          HealthData_SetSensorReady(&health_data, HEALTH_SENSOR_MAX30105, 0U);
          uart_printf("MAX30105 reinit failed, PART_ID = 0x%02X\r\n", max30105_ctx.part_id);
        }
      }
    }

    if ((rtc_wakeup_now != 0U) ||
        ((now - last_dht11_sample_tick) >= dht11_interval_ms))
    {
      Dht11Sample_t dht11_sample;
      Dht11Status_t dht11_status;

      last_dht11_sample_tick = now;
      dht11_status = DHT11_Read(&dht11_sample);

      if (dht11_status == DHT11_STATUS_OK)
      {
        HealthData_SetEnvironment(&health_data,
                                  (int16_t)dht11_sample.temperature_c,
                                  dht11_sample.humidity_percent);
        dht11_ready = 1U;
        HealthData_SetSensorReady(&health_data, HEALTH_SENSOR_DHT11, dht11_ready);

        uart_printf("DHT11 OK TEMP=%u.%uC HUM=%u.%u%% RAW=%02X %02X %02X %02X %02X ONES=%u HIGH=%lu..%luus\r\n",
                    (unsigned int)dht11_sample.temperature_c,
                    (unsigned int)dht11_sample.temperature_decimal,
                    (unsigned int)dht11_sample.humidity_percent,
                    (unsigned int)dht11_sample.humidity_decimal,
                    (unsigned int)dht11_sample.raw[0],
                    (unsigned int)dht11_sample.raw[1],
                    (unsigned int)dht11_sample.raw[2],
                    (unsigned int)dht11_sample.raw[3],
                    (unsigned int)dht11_sample.raw[4],
                    (unsigned int)dht11_sample.one_bits,
                    (unsigned long)dht11_sample.high_min_us,
                    (unsigned long)dht11_sample.high_max_us);
      }
      else
      {
        uart_printf("DHT11 read failed: %s RAW=%02X %02X %02X %02X %02X ONES=%u HIGH=%lu..%luus\r\n",
                    DHT11_StatusString(dht11_status),
                    (unsigned int)dht11_sample.raw[0],
                    (unsigned int)dht11_sample.raw[1],
                    (unsigned int)dht11_sample.raw[2],
                    (unsigned int)dht11_sample.raw[3],
                    (unsigned int)dht11_sample.raw[4],
                    (unsigned int)dht11_sample.one_bits,
                    (unsigned long)dht11_sample.high_min_us,
                    (unsigned long)dht11_sample.high_max_us);
      }
    }

    if ((rtc_wakeup_now != 0U) ||
        ((now - last_health_print_tick) >= health_print_interval_ms))
    {
      last_health_print_tick = now;
      HealthData_Tick(&health_data, now);
      health_print_summary();
    }

    if ((lvgl_ready == 0U) &&
        (screen_can_refresh() != 0U) &&
        ((now - last_display_refresh_tick) >= display_refresh_interval_ms))
    {
      last_display_refresh_tick = now;
      GC9A01_RenderPage(&health_data, display_page);
    }
    else if ((lvgl_ready != 0U) &&
             (screen_can_refresh() != 0U) &&
             ((now - last_display_refresh_tick) >= display_refresh_interval_ms))
    {
      last_display_refresh_tick = now;
      LVGL_AppUpdate(&health_data, now);
    }

    if ((nfc_ready != 0U) &&
        ((rtc_wakeup_now != 0U) ||
         ((now - last_nfc_publish_tick) >= nfc_publish_interval_ms)))
    {
      last_nfc_publish_tick = now;
      if (nfc_publish_if_changed() != HAL_OK)
      {
        uart_printf("NFC publish failed\r\n");
      }
    }

    low_power_idle_update();
  }
  /* USER CODE END 3 */
}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  SPI_AutonomousModeConfTypeDef HAL_SPI_AutonomousMode_Cfg_Struct = {0};

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 0x7;
  hspi1.Init.NSSPMode = SPI_NSS_PULSE_DISABLE;
  hspi1.Init.NSSPolarity = SPI_NSS_POLARITY_LOW;
  hspi1.Init.FifoThreshold = SPI_FIFO_THRESHOLD_01DATA;
  hspi1.Init.MasterSSIdleness = SPI_MASTER_SS_IDLENESS_00CYCLE;
  hspi1.Init.MasterInterDataIdleness = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
  hspi1.Init.MasterReceiverAutoSusp = SPI_MASTER_RX_AUTOSUSP_DISABLE;
  hspi1.Init.MasterKeepIOState = SPI_MASTER_KEEP_IO_STATE_DISABLE;
  hspi1.Init.IOSwap = SPI_IO_SWAP_DISABLE;
  hspi1.Init.ReadyMasterManagement = SPI_RDY_MASTER_MANAGEMENT_INTERNALLY;
  hspi1.Init.ReadyPolarity = SPI_RDY_POLARITY_HIGH;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  HAL_SPI_AutonomousMode_Cfg_Struct.TriggerState = SPI_AUTO_MODE_DISABLE;
  HAL_SPI_AutonomousMode_Cfg_Struct.TriggerSelection = SPI_GRP1_GPDMA_CH0_TCF_TRG;
  HAL_SPI_AutonomousMode_Cfg_Struct.TriggerPolarity = SPI_TRIG_POLARITY_RISING;
  if (HAL_SPIEx_SetConfigAutonomousMode(&hspi1, &HAL_SPI_AutonomousMode_Cfg_Struct) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief RTC Initialization Function
  * @param None
  * @retval None
  */
static void MX_RTC_Init(void)
{
  hrtc.Instance = RTC;
  hrtc.Init.HourFormat = RTC_HOURFORMAT_24;
  hrtc.Init.AsynchPrediv = 0x7F;
  hrtc.Init.SynchPrediv = 0xFF;
  hrtc.Init.OutPut = RTC_OUTPUT_DISABLE;
  hrtc.Init.OutPutRemap = RTC_OUTPUT_REMAP_NONE;
  hrtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
  hrtc.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;
  hrtc.Init.OutPutPullUp = RTC_OUTPUT_PULLUP_NONE;
  hrtc.Init.BinMode = RTC_BINARY_NONE;
  if (HAL_RTC_Init(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_RTCEx_DeactivateWakeUpTimer(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }

#if (PURE_STOP0_MEASURE_MODE == 0U)
  if (HAL_RTCEx_SetWakeUpTimer_IT(&hrtc,
                                  RTC_WAKEUP_INTERVAL_S - 1U,
                                  RTC_WAKEUPCLOCK_CK_SPRE_16BITS,
                                  0U) != HAL_OK)
  {
    Error_Handler();
  }
#else
  (void)HAL_RTCEx_DeactivateWakeUpTimer(&hrtc);
#endif
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSI|RCC_OSCILLATORTYPE_LSI;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.LSIDiv = RCC_LSI_DIV1;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = RCC_MSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_4;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_MSI;
  RCC_OscInitStruct.PLL.PLLMBOOST = RCC_PLLMBOOST_DIV1;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 80;
  RCC_OscInitStruct.PLL.PLLP = 2;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLLVCIRANGE_0;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_PCLK3;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief Power Configuration
  * @retval None
  */
static void SystemPower_Config(void)
{

  /*
   * Disable the internal Pull-Up in Dead Battery pins of UCPD peripheral
   */
  HAL_PWREx_DisableUCPDDeadBattery();

  /*
   * Switch to SMPS regulator instead of LDO
   */
  if (HAL_PWREx_ConfigSupply(PWR_SMPS_SUPPLY) != HAL_OK)
  {
    Error_Handler();
  }
/* USER CODE BEGIN PWR */
  __HAL_RCC_WAKEUPSTOP_CLK_CONFIG(RCC_STOP_WAKEUPCLOCK_MSI);
/* USER CODE END PWR */
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.Timing = 0x30909DEC;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief I2C2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C2_Init(void)
{

  /* USER CODE BEGIN I2C2_Init 0 */

  /* USER CODE END I2C2_Init 0 */

  /* USER CODE BEGIN I2C2_Init 1 */

  /* USER CODE END I2C2_Init 1 */
  hi2c2.Instance = I2C2;
  hi2c2.Init.Timing = 0x30909DEC;
  hi2c2.Init.OwnAddress1 = 0;
  hi2c2.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c2.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c2.Init.OwnAddress2 = 0;
  hi2c2.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c2.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c2.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c2) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c2, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c2, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C2_Init 2 */

  /* USER CODE END I2C2_Init 2 */

}

/**
  * @brief ICACHE Initialization Function
  * @param None
  * @retval None
  */
static void MX_ICACHE_Init(void)
{

  /* USER CODE BEGIN ICACHE_Init 0 */

  /* USER CODE END ICACHE_Init 0 */

  /* USER CODE BEGIN ICACHE_Init 1 */

  /* USER CODE END ICACHE_Init 1 */

  /** Enable instruction cache in 1-way (direct mapped cache)
  */
  if (HAL_ICACHE_ConfigAssociativityMode(ICACHE_1WAY) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_ICACHE_Enable() != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ICACHE_Init 2 */

  /* USER CODE END ICACHE_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart1, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart1, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  while(1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
    ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* Infinite loop */
  while (1)
  {
  }

  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
