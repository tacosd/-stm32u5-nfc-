#ifndef APPLICATION_USER_HEALTH_DATA_H_
#define APPLICATION_USER_HEALTH_DATA_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

typedef enum
{
  HEALTH_MOTION_STILL = 0,
  HEALTH_MOTION_MOVING,
  HEALTH_MOTION_WALKING,
  HEALTH_MOTION_RUNNING
} HealthMotionState_t;

typedef enum
{
  HEALTH_SENSOR_IMU = 0,
  HEALTH_SENSOR_MAX30105,
  HEALTH_SENSOR_NFC,
  HEALTH_SENSOR_DHT11
} HealthSensor_t;

typedef enum
{
  HEALTH_POWER_UNKNOWN = 0,
  HEALTH_POWER_USB,
  HEALTH_POWER_BATTERY
} HealthPowerSource_t;

typedef struct
{
  uint32_t sequence;
  uint32_t uptime_ms;
  uint32_t steps;
  HealthMotionState_t motion;

  int16_t heart_rate_bpm;
  uint8_t heart_confidence;
  uint8_t finger_present;

  uint32_t ppg_red;
  uint32_t ppg_ir;
  uint32_t ppg_green;
  uint8_t ppg_signal_quality;
  int16_t spo2_percent;
  uint8_t spo2_valid;

  int16_t temperature_c;
  uint8_t humidity_percent;
  uint8_t environment_valid;
  uint32_t environment_sequence;

  uint8_t imu_ready;
  uint8_t max30105_ready;
  uint8_t nfc_ready;
  uint8_t dht11_ready;

  HealthPowerSource_t power_source;
  int16_t battery_percent;
  uint8_t battery_valid;

  uint8_t sos_active;
} HealthData_t;

void HealthData_Init(HealthData_t *data);
void HealthData_Tick(HealthData_t *data, uint32_t uptime_ms);
void HealthData_SetSensorReady(HealthData_t *data, HealthSensor_t sensor, uint8_t ready);
void HealthData_SetMotion(HealthData_t *data, uint32_t steps, HealthMotionState_t motion);
void HealthData_SetPpg(HealthData_t *data,
                       uint32_t red,
                       uint32_t ir,
                       uint32_t green,
                       uint8_t finger_present);
void HealthData_SetHeartRate(HealthData_t *data, int16_t bpm, uint8_t confidence);
void HealthData_SetEnvironment(HealthData_t *data, int16_t temperature_c, uint8_t humidity_percent);
void HealthData_SetPpgMetrics(HealthData_t *data,
                              uint8_t signal_quality,
                              int16_t spo2_percent,
                              uint8_t spo2_valid);
void HealthData_SetPower(HealthData_t *data,
                         HealthPowerSource_t source,
                         int16_t battery_percent,
                         uint8_t battery_valid);
void HealthData_SetSosMode(HealthData_t *data, uint8_t active);
const char *HealthData_MotionString(HealthMotionState_t motion);
const char *HealthData_PowerSourceString(HealthPowerSource_t source);
int HealthData_FormatSummary(const HealthData_t *data, char *buf, size_t len);
int HealthData_FormatNfcText(const HealthData_t *data, char *buf, size_t len);
int HealthData_FormatNfcUrl(const HealthData_t *data, const char *base_url, char *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* APPLICATION_USER_HEALTH_DATA_H_ */
