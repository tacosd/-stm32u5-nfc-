#ifndef APPLICATION_USER_MAX30105_APP_H_
#define APPLICATION_USER_MAX30105_APP_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

#define MAX30105_I2C_ADDR                 0x57U
#define MAX30105_SAMPLE_INTERVAL_MS       10U
#define MAX30105_RR_HISTORY_SIZE          4U
/* Override MAX30105_I2C_HANDLE in max30105_app.c if the sensor is moved off I2C2. */

typedef enum
{
  MAX30105_POWER_SHUTDOWN = 0,
  MAX30105_POWER_IDLE,
  MAX30105_POWER_ACTIVE
} Max30105PowerMode_t;

typedef struct
{
  uint32_t red;
  uint32_t ir;
  uint32_t green;
  uint32_t tick_ms;
} Max30105Sample_t;

typedef struct
{
  int16_t bpm;
  uint8_t confidence;
  uint8_t finger_present;
  uint8_t beat_detected;
  int32_t ppg_ac;
  int32_t ac_level;
  int32_t threshold;
  uint8_t rr_count;
  uint16_t avg_rr_ms;
} Max30105Heart_t;

typedef struct
{
  uint8_t detected;
  uint8_t part_id;
  int32_t ppg_dc;
  int32_t prev_ppg_ac;
  int32_t ac_level;
  uint16_t rr_history_ms[MAX30105_RR_HISTORY_SIZE];
  uint32_t last_beat_tick;
  uint16_t sample_count;
  uint8_t rr_count;
  uint8_t rr_index;
  uint8_t beat_armed;
  uint8_t finger_present_prev;
  uint8_t diag_beat_seen;
  uint32_t finger_settle_until_tick;
  uint8_t half_rate_candidate_count;
  uint16_t half_rate_candidate_rr_ms;
  uint32_t half_rate_candidate_tick;
  int16_t bpm;
  uint8_t confidence;
  Max30105PowerMode_t power_mode;
} Max30105Context_t;

HAL_StatusTypeDef MAX30105_Init(Max30105Context_t *ctx);
HAL_StatusTypeDef MAX30105_SetPowerMode(Max30105Context_t *ctx, Max30105PowerMode_t mode);
HAL_StatusTypeDef MAX30105_EnableDataReadyInterrupt(uint8_t enable);
HAL_StatusTypeDef MAX30105_ReadInterruptStatus(uint8_t *status1, uint8_t *status2);
HAL_StatusTypeDef MAX30105_ReadSample(Max30105Sample_t *sample);
void MAX30105_ProcessSample(Max30105Context_t *ctx,
                            const Max30105Sample_t *sample,
                            Max30105Heart_t *heart);
uint8_t MAX30105_ConsumeBeatFlag(Max30105Context_t *ctx);

#ifdef __cplusplus
}
#endif

#endif /* APPLICATION_USER_MAX30105_APP_H_ */
