#include "lsm6dso_app.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define LSM6DSO_ADDR                      0x6A
#define LSM6DSO_WHO_AM_I_REG              0x0F
#define LSM6DSO_CTRL1_XL                  0x10
#define LSM6DSO_CTRL2_G                   0x11
#define LSM6DSO_CTRL3_C                   0x12
#define LSM6DSO_WAKE_UP_SRC               0x1B
#define LSM6DSO_OUTX_L_G                  0x22
#define LSM6DSO_TAP_CFG2                  0x58
#define LSM6DSO_WAKE_UP_THS               0x5B
#define LSM6DSO_WAKE_UP_DUR               0x5C
#define LSM6DSO_MD1_CFG                   0x5E

#define LSM6DSO_ACCEL_SENS_2G_G_PER_LSB   0.000061f
#define LSM6DSO_GYRO_SENS_250DPS_PER_LSB  0.00875f

#define GYRO_CALIB_SAMPLES                100
#define GYRO_CALIB_DELAY_MS               20
#define LSM6DSO_WAKEUP_THS_187MG          0x06U
#define LSM6DSO_XL_104HZ_2G               0x40U
#define LSM6DSO_XL_26HZ_2G                0x20U
#define LSM6DSO_G_104HZ_250DPS            0x40U
#define LSM6DSO_G_POWER_DOWN              0x00U

extern I2C_HandleTypeDef hi2c1;

static int16_t gyro_offset_x = 0;
static int16_t gyro_offset_y = 0;
static int16_t gyro_offset_z = 0;

static HAL_StatusTypeDef LSM6DSO_WriteReg(uint8_t reg, uint8_t value);
static HAL_StatusTypeDef LSM6DSO_ReadRegs(uint8_t start_reg, uint8_t *data, uint16_t len);

HAL_StatusTypeDef LSM6DSO_ReadWhoAmI(uint8_t addr, uint8_t *whoami)
{
  return HAL_I2C_Mem_Read(&hi2c1,
                          addr << 1,
                          LSM6DSO_WHO_AM_I_REG,
                          I2C_MEMADD_SIZE_8BIT,
                          whoami,
                          1,
                          100);
}

HAL_StatusTypeDef LSM6DSO_Init(void)
{
  if (LSM6DSO_WriteReg(LSM6DSO_CTRL3_C, 0x44) != HAL_OK)
  {
    return HAL_ERROR;
  }

  return LSM6DSO_SetActiveMode();
}

HAL_StatusTypeDef LSM6DSO_SetActiveMode(void)
{
  if (LSM6DSO_WriteReg(LSM6DSO_CTRL1_XL, LSM6DSO_XL_104HZ_2G) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (LSM6DSO_WriteReg(LSM6DSO_CTRL2_G, LSM6DSO_G_104HZ_250DPS) != HAL_OK)
  {
    return HAL_ERROR;
  }

  return HAL_OK;
}

HAL_StatusTypeDef LSM6DSO_SetScreenOffMode(void)
{
  /*
   * Keep the accelerometer at 26 Hz for responsive wrist-motion wake-up,
   * while powering the gyroscope down.  The wake-up routing configured in
   * MD1_CFG remains unchanged.
   */
  if (LSM6DSO_WriteReg(LSM6DSO_CTRL2_G, LSM6DSO_G_POWER_DOWN) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (LSM6DSO_WriteReg(LSM6DSO_CTRL1_XL, LSM6DSO_XL_26HZ_2G) != HAL_OK)
  {
    return HAL_ERROR;
  }

  return HAL_OK;
}

HAL_StatusTypeDef LSM6DSO_EnableWakeupInterrupt(void)
{
  uint8_t source;

  (void)LSM6DSO_ReadWakeupSource(&source);

  if (LSM6DSO_WriteReg(LSM6DSO_TAP_CFG2, 0x80U) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (LSM6DSO_WriteReg(LSM6DSO_WAKE_UP_THS, LSM6DSO_WAKEUP_THS_187MG) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (LSM6DSO_WriteReg(LSM6DSO_WAKE_UP_DUR, 0x00U) != HAL_OK)
  {
    return HAL_ERROR;
  }

  if (LSM6DSO_WriteReg(LSM6DSO_MD1_CFG, 0x20U) != HAL_OK)
  {
    return HAL_ERROR;
  }

  (void)LSM6DSO_ReadWakeupSource(&source);
  return HAL_OK;
}

HAL_StatusTypeDef LSM6DSO_ReadWakeupSource(uint8_t *source)
{
  if (source == NULL)
  {
    return HAL_ERROR;
  }

  return LSM6DSO_ReadRegs(LSM6DSO_WAKE_UP_SRC, source, 1);
}

void LSM6DSO_CalibrateGyro(void)
{
  int32_t sum_x = 0;
  int32_t sum_y = 0;
  int32_t sum_z = 0;
  uint8_t buf[6];

  for (uint16_t i = 0; i < GYRO_CALIB_SAMPLES; i++)
  {
    if (LSM6DSO_ReadRegs(LSM6DSO_OUTX_L_G, buf, 6) == HAL_OK)
    {
      int16_t gx_raw = (int16_t)((buf[1] << 8) | buf[0]);
      int16_t gy_raw = (int16_t)((buf[3] << 8) | buf[2]);
      int16_t gz_raw = (int16_t)((buf[5] << 8) | buf[4]);

      sum_x += gx_raw;
      sum_y += gy_raw;
      sum_z += gz_raw;
    }

    HAL_Delay(GYRO_CALIB_DELAY_MS);
  }

  gyro_offset_x = (int16_t)(sum_x / GYRO_CALIB_SAMPLES);
  gyro_offset_y = (int16_t)(sum_y / GYRO_CALIB_SAMPLES);
  gyro_offset_z = (int16_t)(sum_z / GYRO_CALIB_SAMPLES);
}

HAL_StatusTypeDef LSM6DSO_ReadSample(ImuSample_t *sample)
{
  uint8_t buf[12];

  if (LSM6DSO_ReadRegs(LSM6DSO_OUTX_L_G, buf, 12) != HAL_OK)
  {
    return HAL_ERROR;
  }

  sample->gx_raw = (int16_t)((buf[1] << 8) | buf[0]);
  sample->gy_raw = (int16_t)((buf[3] << 8) | buf[2]);
  sample->gz_raw = (int16_t)((buf[5] << 8) | buf[4]);

  sample->ax_raw = (int16_t)((buf[7] << 8) | buf[6]);
  sample->ay_raw = (int16_t)((buf[9] << 8) | buf[8]);
  sample->az_raw = (int16_t)((buf[11] << 8) | buf[10]);

  int16_t gx_corr = sample->gx_raw - gyro_offset_x;
  int16_t gy_corr = sample->gy_raw - gyro_offset_y;
  int16_t gz_corr = sample->gz_raw - gyro_offset_z;

  sample->gx_dps = gx_corr * LSM6DSO_GYRO_SENS_250DPS_PER_LSB;
  sample->gy_dps = gy_corr * LSM6DSO_GYRO_SENS_250DPS_PER_LSB;
  sample->gz_dps = gz_corr * LSM6DSO_GYRO_SENS_250DPS_PER_LSB;

  sample->ax_g = sample->ax_raw * LSM6DSO_ACCEL_SENS_2G_G_PER_LSB;
  sample->ay_g = sample->ay_raw * LSM6DSO_ACCEL_SENS_2G_G_PER_LSB;
  sample->az_g = sample->az_raw * LSM6DSO_ACCEL_SENS_2G_G_PER_LSB;

  float acc_mag_g = sqrtf((sample->ax_g * sample->ax_g) +
                          (sample->ay_g * sample->ay_g) +
                          (sample->az_g * sample->az_g));

  sample->ax_mg = (int32_t)(sample->ax_g * 1000.0f);
  sample->ay_mg = (int32_t)(sample->ay_g * 1000.0f);
  sample->az_mg = (int32_t)(sample->az_g * 1000.0f);

  sample->gx_mdps = (int32_t)(sample->gx_dps * 1000.0f);
  sample->gy_mdps = (int32_t)(sample->gy_dps * 1000.0f);
  sample->gz_mdps = (int32_t)(sample->gz_dps * 1000.0f);

  sample->acc_mag_mg = (int32_t)(acc_mag_g * 1000.0f);

  return HAL_OK;
}

static HAL_StatusTypeDef LSM6DSO_WriteReg(uint8_t reg, uint8_t value)
{
  return HAL_I2C_Mem_Write(&hi2c1,
                           LSM6DSO_ADDR << 1,
                           reg,
                           I2C_MEMADD_SIZE_8BIT,
                           &value,
                           1,
                           100);
}

static HAL_StatusTypeDef LSM6DSO_ReadRegs(uint8_t start_reg, uint8_t *data, uint16_t len)
{
  return HAL_I2C_Mem_Read(&hi2c1,
                          LSM6DSO_ADDR << 1,
                          start_reg,
                          I2C_MEMADD_SIZE_8BIT,
                          data,
                          len,
                          100);
}/*
 * lsm6dso_app.c
 *
 *  Created on: 2026年5月26日
 *      Author: Administrator
 */


