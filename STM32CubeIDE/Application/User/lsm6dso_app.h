/*
 * lsm6dso_app.h
 *
 *  Created on: 2026年5月26日
 *      Author: Administrator
 */

#ifndef APPLICATION_USER_LSM6DSO_APP_H_
#define APPLICATION_USER_LSM6DSO_APP_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

typedef struct
{
  int16_t ax_raw;
  int16_t ay_raw;
  int16_t az_raw;
  int16_t gx_raw;
  int16_t gy_raw;
  int16_t gz_raw;

  float ax_g;
  float ay_g;
  float az_g;
  float gx_dps;
  float gy_dps;
  float gz_dps;

  int32_t ax_mg;
  int32_t ay_mg;
  int32_t az_mg;
  int32_t gx_mdps;
  int32_t gy_mdps;
  int32_t gz_mdps;

  int32_t acc_mag_mg;
  int32_t acc_mag_filtered_mg;
} ImuSample_t;

HAL_StatusTypeDef LSM6DSO_ReadWhoAmI(uint8_t addr, uint8_t *whoami);
HAL_StatusTypeDef LSM6DSO_Init(void);
HAL_StatusTypeDef LSM6DSO_SetActiveMode(void);
HAL_StatusTypeDef LSM6DSO_SetScreenOffMode(void);
HAL_StatusTypeDef LSM6DSO_EnableWakeupInterrupt(void);
HAL_StatusTypeDef LSM6DSO_ReadWakeupSource(uint8_t *source);
void LSM6DSO_CalibrateGyro(void);
HAL_StatusTypeDef LSM6DSO_ReadSample(ImuSample_t *sample);

#ifdef __cplusplus
}
#endif

#endif /* APPLICATION_USER_LSM6DSO_APP_H_ */
