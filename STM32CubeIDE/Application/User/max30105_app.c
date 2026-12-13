#include "max30105_app.h"
#include <string.h>

#define MAX30105_REG_INTR_STATUS_1        0x00U
#define MAX30105_REG_INTR_STATUS_2        0x01U
#define MAX30105_REG_INTR_ENABLE_1        0x02U
#define MAX30105_REG_INTR_ENABLE_2        0x03U
#define MAX30105_REG_FIFO_WR_PTR          0x04U
#define MAX30105_REG_FIFO_RD_PTR          0x06U
#define MAX30105_REG_FIFO_DATA            0x07U
#define MAX30105_REG_FIFO_CONFIG          0x08U
#define MAX30105_REG_MODE_CONFIG          0x09U
#define MAX30105_REG_SPO2_CONFIG          0x0AU
#define MAX30105_REG_LED1_PA              0x0CU
#define MAX30105_REG_LED2_PA              0x0DU
#define MAX30105_REG_LED3_PA              0x0EU
#define MAX30105_REG_MULTI_LED_CTRL1      0x11U
#define MAX30105_REG_MULTI_LED_CTRL2      0x12U
#define MAX30105_REG_PART_ID              0xFFU

#define MAX30105_MODE_RESET               0x40U
#define MAX30105_MODE_SHUTDOWN            0x80U
#define MAX30105_MODE_MULTI_LED           0x07U
#define MAX30105_MODE_MASK                0x07U
#define MAX30105_INT_PPG_RDY              0x40U
#define MAX30105_IO_RETRY_COUNT            3U

#define MAX30105_FIFO_CONFIG_VALUE        0x4FU
#define MAX30105_SPO2_CONFIG_VALUE        0x27U
#define MAX30105_LED_CURRENT_DEFAULT      0x24U
#define MAX30105_LED_CURRENT_IDLE         0x10U
#define MAX30105_EXPECTED_PART_ID         0x15U

#define MAX30105_FIFO_DEPTH               32U
#define MAX30105_FINGER_ENTER_THRESHOLD   50000UL
#define MAX30105_FINGER_EXIT_THRESHOLD    40000UL
#define MAX30105_BEAT_THRESHOLD_MIN       250L
#define MAX30105_BEAT_THRESHOLD_MAX       8000L
#define MAX30105_MIN_BEAT_INTERVAL_MS     350U
#define MAX30105_MAX_BEAT_INTERVAL_MS     2600U
#define MAX30105_HEART_STALE_MS           4000U
#define MAX30105_HEART_TIMEOUT_MS         10000U
#define MAX30105_RR_REJECT_PERCENT        35U
#define MAX30105_MISSED_BEAT_MIN_PERCENT 160U
#define MAX30105_MISSED_BEAT_TOL_PERCENT  28U
#define MAX30105_HALF_RATE_RR_MIN_MS     1250U
#define MAX30105_HALF_RATE_MIN_PERCENT     40U
#define MAX30105_HALF_RATE_MAX_PERCENT     60U
#define MAX30105_HALF_RATE_CONFIRM_COUNT     2U
#define MAX30105_HALF_RATE_MATCH_PERCENT    20U
#define MAX30105_HALF_RATE_TIMEOUT_MS     5000U
#define MAX30105_FINGER_SETTLE_MS         1500U
#define MAX30105_MIN_RR_FOR_BPM           3U

extern I2C_HandleTypeDef hi2c2;

#ifndef MAX30105_I2C_HANDLE
#define MAX30105_I2C_HANDLE              hi2c2
#endif

static HAL_StatusTypeDef MAX30105_WriteReg(uint8_t reg, uint8_t value);
static HAL_StatusTypeDef MAX30105_ReadReg(uint8_t reg, uint8_t *value);
static uint32_t MAX30105_Parse18Bit(const uint8_t *data);
static int32_t MAX30105_SelectHeartSignal(const Max30105Sample_t *sample);
static uint8_t MAX30105_FingerPresent(const Max30105Context_t *ctx,
                                      const Max30105Sample_t *sample);
static void MAX30105_ResetHeartTracking(Max30105Context_t *ctx);
static uint16_t MAX30105_AverageRrMs(const Max30105Context_t *ctx);
static uint16_t MAX30105_CorrectMissedBeatRr(const Max30105Context_t *ctx,
                                             uint16_t rr_ms);
static uint8_t MAX30105_RrIsPlausible(const Max30105Context_t *ctx, uint16_t rr_ms);
static void MAX30105_AddRrInterval(Max30105Context_t *ctx, uint16_t rr_ms);
static uint8_t MAX30105_Confidence(const Max30105Context_t *ctx);

HAL_StatusTypeDef MAX30105_Init(Max30105Context_t *ctx)
{
  uint8_t part_id = 0;

  if (ctx == NULL)
  {
    return HAL_ERROR;
  }

  memset(ctx, 0, sizeof(*ctx));
  ctx->beat_armed = 1U;
  ctx->bpm = -1;

  if (HAL_I2C_IsDeviceReady(&MAX30105_I2C_HANDLE, MAX30105_I2C_ADDR << 1, 2, 100) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (MAX30105_ReadReg(MAX30105_REG_PART_ID, &part_id) != HAL_OK)
  {
    return HAL_ERROR;
  }

  ctx->detected = 1U;
  ctx->part_id = part_id;
  ctx->power_mode = MAX30105_POWER_SHUTDOWN;

  if (ctx->part_id != MAX30105_EXPECTED_PART_ID)
  {
    ctx->detected = 0U;
    return HAL_ERROR;
  }

  if (MAX30105_WriteReg(MAX30105_REG_MODE_CONFIG, MAX30105_MODE_RESET) != HAL_OK)
  {
    return HAL_ERROR;
  }
  HAL_Delay(20);

  if (MAX30105_WriteReg(MAX30105_REG_FIFO_WR_PTR, 0x00U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_WriteReg(MAX30105_REG_FIFO_RD_PTR, 0x00U) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (MAX30105_WriteReg(MAX30105_REG_FIFO_CONFIG, MAX30105_FIFO_CONFIG_VALUE) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_WriteReg(MAX30105_REG_SPO2_CONFIG, MAX30105_SPO2_CONFIG_VALUE) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (MAX30105_WriteReg(MAX30105_REG_LED1_PA, MAX30105_LED_CURRENT_DEFAULT) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_WriteReg(MAX30105_REG_LED2_PA, MAX30105_LED_CURRENT_DEFAULT) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_WriteReg(MAX30105_REG_LED3_PA, MAX30105_LED_CURRENT_DEFAULT) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (MAX30105_WriteReg(MAX30105_REG_MULTI_LED_CTRL1, 0x21U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_WriteReg(MAX30105_REG_MULTI_LED_CTRL2, 0x03U) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (MAX30105_WriteReg(MAX30105_REG_MODE_CONFIG, MAX30105_MODE_MULTI_LED) != HAL_OK)
  {
    return HAL_ERROR;
  }
  ctx->power_mode = MAX30105_POWER_ACTIVE;

  (void)MAX30105_EnableDataReadyInterrupt(0U);
  (void)MAX30105_ReadInterruptStatus(&part_id, NULL);

  return HAL_OK;
}

HAL_StatusTypeDef MAX30105_SetPowerMode(Max30105Context_t *ctx, Max30105PowerMode_t mode)
{
  uint8_t led_current;
  uint8_t mode_config;

  if ((ctx == NULL) || (ctx->detected == 0U))
  {
    return HAL_ERROR;
  }

  if (ctx->power_mode == mode)
  {
    return HAL_OK;
  }

  if (mode == MAX30105_POWER_SHUTDOWN)
  {
    if ((MAX30105_WriteReg(MAX30105_REG_LED1_PA, 0x00U) != HAL_OK) ||
        (MAX30105_WriteReg(MAX30105_REG_LED2_PA, 0x00U) != HAL_OK) ||
        (MAX30105_WriteReg(MAX30105_REG_LED3_PA, 0x00U) != HAL_OK))
    {
      return HAL_ERROR;
    }
    if (MAX30105_WriteReg(MAX30105_REG_MODE_CONFIG, MAX30105_MODE_SHUTDOWN) != HAL_OK)
    {
      return HAL_ERROR;
    }
    if ((MAX30105_ReadReg(MAX30105_REG_MODE_CONFIG, &mode_config) != HAL_OK) ||
        ((mode_config & MAX30105_MODE_SHUTDOWN) == 0U))
    {
      return HAL_ERROR;
    }
    MAX30105_ResetHeartTracking(ctx);
    ctx->power_mode = mode;
    return HAL_OK;
  }

  led_current = (mode == MAX30105_POWER_ACTIVE) ? MAX30105_LED_CURRENT_DEFAULT : MAX30105_LED_CURRENT_IDLE;

  if (MAX30105_WriteReg(MAX30105_REG_MODE_CONFIG, MAX30105_MODE_MULTI_LED) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_WriteReg(MAX30105_REG_FIFO_WR_PTR, 0x00U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_WriteReg(MAX30105_REG_FIFO_RD_PTR, 0x00U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_WriteReg(MAX30105_REG_LED1_PA, led_current) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_WriteReg(MAX30105_REG_LED2_PA, led_current) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_WriteReg(MAX30105_REG_LED3_PA, led_current) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if ((MAX30105_ReadReg(MAX30105_REG_MODE_CONFIG, &mode_config) != HAL_OK) ||
      ((mode_config & MAX30105_MODE_SHUTDOWN) != 0U) ||
      ((mode_config & MAX30105_MODE_MASK) != MAX30105_MODE_MULTI_LED))
  {
    return HAL_ERROR;
  }

  MAX30105_ResetHeartTracking(ctx);
  ctx->power_mode = mode;
  return HAL_OK;
}

HAL_StatusTypeDef MAX30105_EnableDataReadyInterrupt(uint8_t enable)
{
  uint8_t status1;

  if (MAX30105_WriteReg(MAX30105_REG_INTR_ENABLE_2, 0x00U) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (MAX30105_WriteReg(MAX30105_REG_INTR_ENABLE_1,
                        (enable != 0U) ? MAX30105_INT_PPG_RDY : 0x00U) != HAL_OK)
  {
    return HAL_ERROR;
  }

  (void)MAX30105_ReadInterruptStatus(&status1, NULL);
  return HAL_OK;
}

HAL_StatusTypeDef MAX30105_ReadInterruptStatus(uint8_t *status1, uint8_t *status2)
{
  uint8_t s1 = 0U;
  uint8_t s2 = 0U;

  if (MAX30105_ReadReg(MAX30105_REG_INTR_STATUS_1, &s1) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (MAX30105_ReadReg(MAX30105_REG_INTR_STATUS_2, &s2) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (status1 != NULL)
  {
    *status1 = s1;
  }
  if (status2 != NULL)
  {
    *status2 = s2;
  }

  return HAL_OK;
}

HAL_StatusTypeDef MAX30105_ReadSample(Max30105Sample_t *sample)
{
  uint8_t wr_ptr = 0;
  uint8_t rd_ptr = 0;
  uint8_t fifo[9];
  uint8_t available;

  if (sample == NULL)
  {
    return HAL_ERROR;
  }

  if (MAX30105_ReadReg(MAX30105_REG_FIFO_WR_PTR, &wr_ptr) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (MAX30105_ReadReg(MAX30105_REG_FIFO_RD_PTR, &rd_ptr) != HAL_OK)
  {
    return HAL_ERROR;
  }

  wr_ptr &= (MAX30105_FIFO_DEPTH - 1U);
  rd_ptr &= (MAX30105_FIFO_DEPTH - 1U);

  if (wr_ptr == rd_ptr)
  {
    return HAL_BUSY;
  }

  available = (uint8_t)((wr_ptr - rd_ptr) & (MAX30105_FIFO_DEPTH - 1U));
  if (available > 0U)
  {
    if (HAL_I2C_Mem_Read(&MAX30105_I2C_HANDLE,
                         MAX30105_I2C_ADDR << 1,
                         MAX30105_REG_FIFO_DATA,
                         I2C_MEMADD_SIZE_8BIT,
                         fifo,
                         sizeof(fifo),
                         100) != HAL_OK)
    {
      return HAL_ERROR;
    }

    sample->red = MAX30105_Parse18Bit(&fifo[0]);
    sample->ir = MAX30105_Parse18Bit(&fifo[3]);
    sample->green = MAX30105_Parse18Bit(&fifo[6]);
  }

  sample->tick_ms = HAL_GetTick();

  return HAL_OK;
}

void MAX30105_ProcessSample(Max30105Context_t *ctx,
                            const Max30105Sample_t *sample,
                            Max30105Heart_t *heart)
{
  int32_t signal;
  int32_t ppg_ac;
  int32_t abs_ac;
  int32_t threshold;

  if ((ctx == NULL) || (sample == NULL) || (heart == NULL))
  {
    return;
  }

  memset(heart, 0, sizeof(*heart));
  heart->bpm = ctx->bpm;
  heart->confidence = ctx->confidence;
  heart->finger_present = MAX30105_FingerPresent(ctx, sample);

  if (heart->finger_present == 0U)
  {
    MAX30105_ResetHeartTracking(ctx);
    ctx->finger_present_prev = 0U;
    heart->bpm = -1;
    heart->confidence = 0;
    return;
  }

  if (ctx->finger_present_prev == 0U)
  {
    MAX30105_ResetHeartTracking(ctx);
    ctx->finger_present_prev = 1U;
    ctx->finger_settle_until_tick = sample->tick_ms + MAX30105_FINGER_SETTLE_MS;
  }

  signal = MAX30105_SelectHeartSignal(sample);
  if (ctx->ppg_dc == 0)
  {
    ctx->ppg_dc = signal;
  }
  else
  {
    int32_t dc_shift = (ctx->sample_count < 25U) ? 4 : 16;
    ctx->ppg_dc += (signal - ctx->ppg_dc) / dc_shift;
  }
  if (ctx->sample_count < 0xFFFFU)
  {
    ctx->sample_count++;
  }

  ppg_ac = signal - ctx->ppg_dc;
  abs_ac = (ppg_ac >= 0) ? ppg_ac : -ppg_ac;
  if (ctx->ac_level == 0)
  {
    ctx->ac_level = abs_ac;
  }
  else
  {
    ctx->ac_level += (abs_ac - ctx->ac_level) / 8;
  }

  /*
   * Keep the threshold only slightly above the mean absolute AC level.  The
   * previous below-average threshold recovered weak pulses, but also counted
   * the secondary notch of one pulse as another beat.
   */
  threshold = ctx->ac_level + (ctx->ac_level / 16);
  if (threshold < MAX30105_BEAT_THRESHOLD_MIN)
  {
    threshold = MAX30105_BEAT_THRESHOLD_MIN;
  }
  else if (threshold > MAX30105_BEAT_THRESHOLD_MAX)
  {
    threshold = MAX30105_BEAT_THRESHOLD_MAX;
  }

  heart->ppg_ac = ppg_ac;
  heart->ac_level = ctx->ac_level;
  heart->threshold = threshold;
  heart->rr_count = ctx->rr_count;

  if ((int32_t)(sample->tick_ms - ctx->finger_settle_until_tick) < 0)
  {
    ctx->prev_ppg_ac = ppg_ac;
    ctx->beat_armed = (ppg_ac < 0) ? 1U : ctx->beat_armed;
    heart->bpm = -1;
    heart->confidence = 5U;
    return;
  }

  if ((ctx->beat_armed != 0U) &&
      (ppg_ac > threshold) &&
      (ctx->prev_ppg_ac <= threshold))
  {
    uint32_t dt = sample->tick_ms - ctx->last_beat_tick;

    if (ctx->last_beat_tick == 0U)
    {
      ctx->last_beat_tick = sample->tick_ms;
      ctx->confidence = 10U;
      ctx->diag_beat_seen = 1U;
    }
    else if ((dt >= MAX30105_MIN_BEAT_INTERVAL_MS) &&
             (dt <= MAX30105_MAX_BEAT_INTERVAL_MS))
    {
      uint16_t rr_ms = MAX30105_CorrectMissedBeatRr(ctx, (uint16_t)dt);
      uint16_t avg_rr;

      if (MAX30105_RrIsPlausible(ctx, rr_ms) == 0U)
      {
        avg_rr = MAX30105_AverageRrMs(ctx);

        /*
         * If a detector has locked to every second pulse, a newly recovered
         * intermediate pulse appears at about half the established RR.  That
         * is evidence of a faster real rhythm, so discard the half-rate
         * history and start again from this shorter interval.
         */
        if ((ctx->rr_count >= 3U) &&
            (avg_rr >= MAX30105_HALF_RATE_RR_MIN_MS) &&
            ((uint32_t)rr_ms >=
             (((uint32_t)avg_rr * MAX30105_HALF_RATE_MIN_PERCENT) / 100U)) &&
            ((uint32_t)rr_ms <=
             (((uint32_t)avg_rr * MAX30105_HALF_RATE_MAX_PERCENT) / 100U)))
        {
          uint32_t candidate_lower;
          uint32_t candidate_upper;

          if ((ctx->half_rate_candidate_count == 0U) ||
              ((sample->tick_ms - ctx->half_rate_candidate_tick) >
               MAX30105_HALF_RATE_TIMEOUT_MS))
          {
            ctx->half_rate_candidate_count = 1U;
            ctx->half_rate_candidate_rr_ms = rr_ms;
          }
          else
          {
            candidate_lower =
                ((uint32_t)ctx->half_rate_candidate_rr_ms *
                 (100U - MAX30105_HALF_RATE_MATCH_PERCENT)) / 100U;
            candidate_upper =
                ((uint32_t)ctx->half_rate_candidate_rr_ms *
                 (100U + MAX30105_HALF_RATE_MATCH_PERCENT)) / 100U;

            if (((uint32_t)rr_ms >= candidate_lower) &&
                ((uint32_t)rr_ms <= candidate_upper))
            {
              ctx->half_rate_candidate_count++;
              ctx->half_rate_candidate_rr_ms =
                  (uint16_t)(((uint32_t)ctx->half_rate_candidate_rr_ms +
                              rr_ms + 1U) / 2U);
            }
            else
            {
              ctx->half_rate_candidate_count = 1U;
              ctx->half_rate_candidate_rr_ms = rr_ms;
            }
          }
          ctx->half_rate_candidate_tick = sample->tick_ms;

          if (ctx->half_rate_candidate_count <
              MAX30105_HALF_RATE_CONFIRM_COUNT)
          {
            ctx->beat_armed = 0U;
            ctx->prev_ppg_ac = ppg_ac;
            heart->bpm = ctx->bpm;
            heart->confidence = ctx->confidence;
            heart->avg_rr_ms = avg_rr;
            return;
          }

          rr_ms = ctx->half_rate_candidate_rr_ms;
          ctx->rr_count = 0U;
          ctx->rr_index = 0U;
          ctx->bpm = -1;
          ctx->confidence = 20U;
          ctx->half_rate_candidate_count = 0U;
          ctx->half_rate_candidate_rr_ms = 0U;
          ctx->half_rate_candidate_tick = 0U;
          memset(ctx->rr_history_ms, 0, sizeof(ctx->rr_history_ms));
        }
        else
        {
          ctx->half_rate_candidate_count = 0U;
          ctx->half_rate_candidate_rr_ms = 0U;
          ctx->half_rate_candidate_tick = 0U;
          ctx->beat_armed = 0U;
          ctx->prev_ppg_ac = ppg_ac;
          heart->bpm = ctx->bpm;
          heart->confidence = ctx->confidence;
          heart->avg_rr_ms = avg_rr;
          return;
        }
      }

      MAX30105_AddRrInterval(ctx, rr_ms);
      avg_rr = MAX30105_AverageRrMs(ctx);

      if (avg_rr != 0U)
      {
        if (ctx->rr_count >= MAX30105_MIN_RR_FOR_BPM)
        {
          int16_t candidate_bpm = (int16_t)(60000UL / avg_rr);

          if (ctx->bpm > 0)
          {
            ctx->bpm = (int16_t)(((int32_t)ctx->bpm * 3 + candidate_bpm + 2) / 4);
          }
          else
          {
            ctx->bpm = candidate_bpm;
          }
          ctx->confidence = MAX30105_Confidence(ctx);
        }
        else
        {
          ctx->confidence = 20U + ((uint8_t)ctx->rr_count * 10U);
        }
      }

      ctx->last_beat_tick = sample->tick_ms;
      heart->beat_detected = 1U;
      ctx->diag_beat_seen = 1U;
    }
    else if (dt > MAX30105_MAX_BEAT_INTERVAL_MS)
    {
      ctx->rr_count = 0;
      ctx->rr_index = 0;
      ctx->last_beat_tick = sample->tick_ms;
      ctx->confidence = (ctx->bpm > 0) ? 25U : 10U;
      ctx->diag_beat_seen = 1U;
    }

    ctx->beat_armed = 0U;
  }

  /*
   * Rearm after the pulse has fallen well below the detection threshold.
   * Requiring the AC waveform to become negative was too strict when the
   * slowly moving DC baseline kept the trough slightly positive, causing
   * every second pulse to be skipped and displaying half the true BPM.
   */
  if (ppg_ac < (threshold / 3))
  {
    ctx->beat_armed = 1U;
  }

  if ((ctx->last_beat_tick != 0U) &&
      ((sample->tick_ms - ctx->last_beat_tick) > MAX30105_HEART_STALE_MS) &&
      ((sample->tick_ms - ctx->last_beat_tick) <= MAX30105_HEART_TIMEOUT_MS))
  {
    ctx->confidence = 20U;
  }

  if ((ctx->last_beat_tick != 0U) &&
      ((sample->tick_ms - ctx->last_beat_tick) > MAX30105_HEART_TIMEOUT_MS))
  {
    ctx->bpm = -1;
    ctx->confidence = 0;
    ctx->last_beat_tick = 0;
    ctx->beat_armed = 1U;
  }

  ctx->prev_ppg_ac = ppg_ac;
  heart->bpm = ctx->bpm;
  heart->confidence = ctx->confidence;
  heart->ppg_ac = ppg_ac;
  heart->ac_level = ctx->ac_level;
  heart->threshold = threshold;
  heart->rr_count = ctx->rr_count;
  heart->avg_rr_ms = MAX30105_AverageRrMs(ctx);
}

uint8_t MAX30105_ConsumeBeatFlag(Max30105Context_t *ctx)
{
  uint8_t seen;

  if (ctx == NULL)
  {
    return 0U;
  }

  seen = ctx->diag_beat_seen;
  ctx->diag_beat_seen = 0U;
  return seen;
}

static HAL_StatusTypeDef MAX30105_WriteReg(uint8_t reg, uint8_t value)
{
  HAL_StatusTypeDef status = HAL_ERROR;

  for (uint32_t attempt = 0U; attempt < MAX30105_IO_RETRY_COUNT; attempt++)
  {
    status = HAL_I2C_Mem_Write(&MAX30105_I2C_HANDLE,
                              MAX30105_I2C_ADDR << 1,
                              reg,
                              I2C_MEMADD_SIZE_8BIT,
                              &value,
                              1,
                              100);
    if (status == HAL_OK)
    {
      break;
    }
    HAL_Delay(1U);
  }

  return status;
}

static HAL_StatusTypeDef MAX30105_ReadReg(uint8_t reg, uint8_t *value)
{
  HAL_StatusTypeDef status = HAL_ERROR;

  for (uint32_t attempt = 0U; attempt < MAX30105_IO_RETRY_COUNT; attempt++)
  {
    status = HAL_I2C_Mem_Read(&MAX30105_I2C_HANDLE,
                             MAX30105_I2C_ADDR << 1,
                             reg,
                             I2C_MEMADD_SIZE_8BIT,
                             value,
                             1,
                             100);
    if (status == HAL_OK)
    {
      break;
    }
    HAL_Delay(1U);
  }

  return status;
}

static uint32_t MAX30105_Parse18Bit(const uint8_t *data)
{
  return (((uint32_t)data[0] & 0x03UL) << 16) |
         ((uint32_t)data[1] << 8) |
         (uint32_t)data[2];
}

static int32_t MAX30105_SelectHeartSignal(const Max30105Sample_t *sample)
{
  if (sample->ir > MAX30105_FINGER_EXIT_THRESHOLD)
  {
    return (int32_t)sample->ir;
  }

  if (sample->red > MAX30105_FINGER_EXIT_THRESHOLD)
  {
    return (int32_t)sample->red;
  }

  return (int32_t)sample->green;
}

static uint8_t MAX30105_FingerPresent(const Max30105Context_t *ctx,
                                      const Max30105Sample_t *sample)
{
  uint32_t strongest = sample->red;
  uint32_t threshold;

  if (sample->ir > strongest)
  {
    strongest = sample->ir;
  }
  if (sample->green > strongest)
  {
    strongest = sample->green;
  }

  threshold = (ctx->finger_present_prev != 0U) ?
      MAX30105_FINGER_EXIT_THRESHOLD :
      MAX30105_FINGER_ENTER_THRESHOLD;

  return (strongest > threshold) ? 1U : 0U;
}

static void MAX30105_ResetHeartTracking(Max30105Context_t *ctx)
{
  ctx->ppg_dc = 0;
  ctx->prev_ppg_ac = 0;
  ctx->ac_level = 0;
  ctx->last_beat_tick = 0;
  ctx->sample_count = 0;
  ctx->rr_count = 0;
  ctx->rr_index = 0;
  ctx->beat_armed = 1U;
  ctx->finger_present_prev = 0U;
  ctx->diag_beat_seen = 0U;
  ctx->finger_settle_until_tick = 0U;
  ctx->half_rate_candidate_count = 0U;
  ctx->half_rate_candidate_rr_ms = 0U;
  ctx->half_rate_candidate_tick = 0U;
  ctx->bpm = -1;
  ctx->confidence = 0;
  memset(ctx->rr_history_ms, 0, sizeof(ctx->rr_history_ms));
}

static uint16_t MAX30105_AverageRrMs(const Max30105Context_t *ctx)
{
  uint32_t sum = 0;
  uint16_t minimum = UINT16_MAX;
  uint16_t maximum = 0U;
  uint8_t divisor;

  if (ctx->rr_count == 0U)
  {
    return 0U;
  }

  for (uint8_t i = 0; i < ctx->rr_count; i++)
  {
    uint16_t rr_ms = ctx->rr_history_ms[i];

    sum += rr_ms;
    if (rr_ms < minimum)
    {
      minimum = rr_ms;
    }
    if (rr_ms > maximum)
    {
      maximum = rr_ms;
    }
  }

  divisor = ctx->rr_count;
  if (ctx->rr_count >= 4U)
  {
    sum -= minimum;
    sum -= maximum;
    divisor -= 2U;
  }

  return (uint16_t)(sum / divisor);
}

static uint16_t MAX30105_CorrectMissedBeatRr(const Max30105Context_t *ctx,
                                             uint16_t rr_ms)
{
  uint16_t avg_rr;
  uint16_t half_rr;
  uint32_t lower;
  uint32_t upper;

  if (ctx->rr_count == 0U)
  {
    return rr_ms;
  }

  avg_rr = MAX30105_AverageRrMs(ctx);
  if ((avg_rr == 0U) ||
      ((uint32_t)rr_ms <
       (((uint32_t)avg_rr * MAX30105_MISSED_BEAT_MIN_PERCENT) / 100U)))
  {
    return rr_ms;
  }

  half_rr = (uint16_t)((rr_ms + 1U) / 2U);
  lower = ((uint32_t)avg_rr * (100U - MAX30105_MISSED_BEAT_TOL_PERCENT)) / 100U;
  upper = ((uint32_t)avg_rr * (100U + MAX30105_MISSED_BEAT_TOL_PERCENT)) / 100U;

  if (((uint32_t)half_rr >= lower) && ((uint32_t)half_rr <= upper))
  {
    return half_rr;
  }

  return rr_ms;
}

static uint8_t MAX30105_RrIsPlausible(const Max30105Context_t *ctx, uint16_t rr_ms)
{
  uint16_t avg_rr;
  uint32_t lower;
  uint32_t upper;

  if (ctx->rr_count < 3U)
  {
    return 1U;
  }

  avg_rr = MAX30105_AverageRrMs(ctx);
  lower = ((uint32_t)avg_rr * (100U - MAX30105_RR_REJECT_PERCENT)) / 100U;
  upper = ((uint32_t)avg_rr * (100U + MAX30105_RR_REJECT_PERCENT)) / 100U;

  return (((uint32_t)rr_ms >= lower) && ((uint32_t)rr_ms <= upper)) ? 1U : 0U;
}

static void MAX30105_AddRrInterval(Max30105Context_t *ctx, uint16_t rr_ms)
{
  ctx->rr_history_ms[ctx->rr_index] = rr_ms;
  ctx->rr_index = (uint8_t)((ctx->rr_index + 1U) % MAX30105_RR_HISTORY_SIZE);

  if (ctx->rr_count < MAX30105_RR_HISTORY_SIZE)
  {
    ctx->rr_count++;
  }
}

static uint8_t MAX30105_Confidence(const Max30105Context_t *ctx)
{
  uint32_t confidence = 25U + ((uint32_t)ctx->rr_count * 15U);

  if (ctx->ac_level > 2000)
  {
    confidence += 20U;
  }
  else if (ctx->ac_level > 800)
  {
    confidence += 10U;
  }

  if (confidence > 90U)
  {
    confidence = 90U;
  }

  return (uint8_t)confidence;
}
