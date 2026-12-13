#include "health_data.h"
#include <stdio.h>
#include <string.h>

void HealthData_Init(HealthData_t *data)
{
  if (data == NULL)
  {
    return;
  }

  memset(data, 0, sizeof(*data));
  data->motion = HEALTH_MOTION_STILL;
  data->heart_rate_bpm = -1;
  data->power_source = HEALTH_POWER_UNKNOWN;
  data->battery_percent = -1;
}

void HealthData_Tick(HealthData_t *data, uint32_t uptime_ms)
{
  if (data == NULL)
  {
    return;
  }

  data->uptime_ms = uptime_ms;
  data->sequence++;
}

void HealthData_SetSensorReady(HealthData_t *data, HealthSensor_t sensor, uint8_t ready)
{
  if (data == NULL)
  {
    return;
  }

  switch (sensor)
  {
    case HEALTH_SENSOR_IMU:
      data->imu_ready = ready ? 1U : 0U;
      break;

    case HEALTH_SENSOR_MAX30105:
      data->max30105_ready = ready ? 1U : 0U;
      break;

    case HEALTH_SENSOR_NFC:
      data->nfc_ready = ready ? 1U : 0U;
      break;

    case HEALTH_SENSOR_DHT11:
      data->dht11_ready = ready ? 1U : 0U;
      break;

    default:
      break;
  }
}

void HealthData_SetMotion(HealthData_t *data, uint32_t steps, HealthMotionState_t motion)
{
  if (data == NULL)
  {
    return;
  }

  data->steps = steps;
  data->motion = motion;
}

void HealthData_SetPpg(HealthData_t *data,
                       uint32_t red,
                       uint32_t ir,
                       uint32_t green,
                       uint8_t finger_present)
{
  if (data == NULL)
  {
    return;
  }

  data->ppg_red = red;
  data->ppg_ir = ir;
  data->ppg_green = green;
  data->finger_present = finger_present ? 1U : 0U;

  if (data->finger_present == 0U)
  {
    data->heart_rate_bpm = -1;
    data->heart_confidence = 0;
  }
}

void HealthData_SetHeartRate(HealthData_t *data, int16_t bpm, uint8_t confidence)
{
  if (data == NULL)
  {
    return;
  }

  data->heart_rate_bpm = bpm;
  data->heart_confidence = confidence;
}

void HealthData_SetPpgMetrics(HealthData_t *data,
                              uint8_t signal_quality,
                              int16_t spo2_percent,
                              uint8_t spo2_valid)
{
  if (data == NULL)
  {
    return;
  }

  if (signal_quality > 100U)
  {
    signal_quality = 100U;
  }

  data->ppg_signal_quality = signal_quality;
  data->spo2_percent = spo2_percent;
  data->spo2_valid = spo2_valid ? 1U : 0U;
}

void HealthData_SetEnvironment(HealthData_t *data, int16_t temperature_c, uint8_t humidity_percent)
{
  if (data == NULL)
  {
    return;
  }

  data->temperature_c = temperature_c;
  data->humidity_percent = humidity_percent;
  data->environment_valid = 1U;
  data->environment_sequence++;
}

void HealthData_SetPower(HealthData_t *data,
                         HealthPowerSource_t source,
                         int16_t battery_percent,
                         uint8_t battery_valid)
{
  if (data == NULL)
  {
    return;
  }

  if (battery_percent > 100)
  {
    battery_percent = 100;
  }
  else if (battery_percent < 0)
  {
    battery_percent = -1;
  }

  data->power_source = source;
  data->battery_percent = battery_percent;
  data->battery_valid = battery_valid ? 1U : 0U;
}

void HealthData_SetSosMode(HealthData_t *data, uint8_t active)
{
  if (data == NULL)
  {
    return;
  }

  data->sos_active = active ? 1U : 0U;
}

const char *HealthData_MotionString(HealthMotionState_t motion)
{
  switch (motion)
  {
    case HEALTH_MOTION_RUNNING:
      return "RUNNING";

    case HEALTH_MOTION_WALKING:
      return "WALKING";

    case HEALTH_MOTION_MOVING:
      return "MOVING";

    case HEALTH_MOTION_STILL:
    default:
      return "STILL";
  }
}

const char *HealthData_PowerSourceString(HealthPowerSource_t source)
{
  switch (source)
  {
    case HEALTH_POWER_USB:
      return "USB";

    case HEALTH_POWER_BATTERY:
      return "BAT";

    case HEALTH_POWER_UNKNOWN:
    default:
      return "UNK";
  }
}

static const char *HealthData_MotionDisplayString(HealthMotionState_t motion)
{
  switch (motion)
  {
    case HEALTH_MOTION_RUNNING:
      return "Running";

    case HEALTH_MOTION_WALKING:
      return "Walking";

    case HEALTH_MOTION_MOVING:
      return "Moving";

    case HEALTH_MOTION_STILL:
    default:
      return "Still";
  }
}

int HealthData_FormatSummary(const HealthData_t *data, char *buf, size_t len)
{
  if ((data == NULL) || (buf == NULL) || (len == 0U))
  {
    return 0;
  }

  return snprintf(buf,
                  len,
                  "SEQ=%lu;UP=%lu;SOS=%u;STEPS=%lu;MOTION=%s;HR=%d;CONF=%u;FINGER=%u;PPG=%lu,%lu,%lu;SQ=%u;SPO2=%d,%u;ENV=%d,%u,%u;PWR=%s;BAT=%d,%u;SENS=%u%u%u%u",
                  (unsigned long)data->sequence,
                  (unsigned long)data->uptime_ms,
                  (unsigned int)data->sos_active,
                  (unsigned long)data->steps,
                  HealthData_MotionString(data->motion),
                  (int)data->heart_rate_bpm,
                  (unsigned int)data->heart_confidence,
                  (unsigned int)data->finger_present,
                  (unsigned long)data->ppg_red,
                  (unsigned long)data->ppg_ir,
                  (unsigned long)data->ppg_green,
                  (unsigned int)data->ppg_signal_quality,
                  (int)data->spo2_percent,
                  (unsigned int)data->spo2_valid,
                  (int)data->temperature_c,
                  (unsigned int)data->humidity_percent,
                  (unsigned int)data->environment_valid,
                  HealthData_PowerSourceString(data->power_source),
                  (int)data->battery_percent,
                  (unsigned int)data->battery_valid,
                  (unsigned int)data->imu_ready,
                  (unsigned int)data->max30105_ready,
                  (unsigned int)data->nfc_ready,
                  (unsigned int)data->dht11_ready);
}

int HealthData_FormatNfcText(const HealthData_t *data, char *buf, size_t len)
{
  const char *heart_text;
  char heart_buf[24];
  char temperature_buf[16];
  char humidity_buf[16];
  char spo2_buf[16];

  if ((data == NULL) || (buf == NULL) || (len == 0U))
  {
    return 0;
  }

  if (data->heart_rate_bpm > 0)
  {
    (void)snprintf(heart_buf, sizeof(heart_buf), "%d bpm", (int)data->heart_rate_bpm);
    heart_text = heart_buf;
  }
  else if (data->max30105_ready == 0U)
  {
    heart_text = "Sensor offline";
  }
  else if (data->finger_present == 0U)
  {
    heart_text = "No finger";
  }
  else
  {
    heart_text = "Measuring";
  }

  if (data->environment_valid != 0U)
  {
    (void)snprintf(temperature_buf, sizeof(temperature_buf), "%d C", (int)data->temperature_c);
    (void)snprintf(humidity_buf, sizeof(humidity_buf), "%u%%", (unsigned int)data->humidity_percent);
  }
  else
  {
    (void)snprintf(temperature_buf, sizeof(temperature_buf), "--");
    (void)snprintf(humidity_buf, sizeof(humidity_buf), "--");
  }

  if (data->spo2_valid != 0U)
  {
    (void)snprintf(spo2_buf, sizeof(spo2_buf), "%d%%", (int)data->spo2_percent);
  }
  else
  {
    (void)snprintf(spo2_buf, sizeof(spo2_buf), "--");
  }

  return snprintf(buf,
                  len,
                  "STM32 Health Band\n"
                  "SOS: %s\n"
                  "Steps: %lu\n"
                  "Motion: %s\n"
                  "Heart rate: %s\n"
                  "Heart confidence: %u%%\n"
                  "PPG contact: %s\n"
                  "PPG quality: %u%%\n"
                  "SpO2: %s\n"
                  "Temperature: %s\n"
                  "Humidity: %s\n"
                  "Power: %s\n"
                  "Sensors: IMU %s, PPG %s, NFC %s, ENV %s",
                  (data->sos_active != 0U) ? "ACTIVE" : "OFF",
                  (unsigned long)data->steps,
                  HealthData_MotionDisplayString(data->motion),
                  heart_text,
                  (unsigned int)data->heart_confidence,
                  (data->finger_present != 0U) ? "Detected" : "None",
                  (unsigned int)data->ppg_signal_quality,
                  spo2_buf,
                  temperature_buf,
                  humidity_buf,
                  HealthData_PowerSourceString(data->power_source),
                  (data->imu_ready != 0U) ? "OK" : "OFF",
                  (data->max30105_ready != 0U) ? "OK" : "OFF",
                  (data->nfc_ready != 0U) ? "OK" : "OFF",
                  (data->dht11_ready != 0U) ? "OK" : "OFF");
}

int HealthData_FormatNfcUrl(const HealthData_t *data, const char *base_url, char *buf, size_t len)
{
  const char *sep;

  if ((data == NULL) || (base_url == NULL) || (buf == NULL) || (len == 0U))
  {
    return 0;
  }

  sep = (strchr(base_url, '?') == NULL) ? "?" : "&";

  return snprintf(buf,
                  len,
                  "%s%ssos=%u&steps=%lu&motion=%s&hr=%d&conf=%u&finger=%u&spo2=%d&spo2v=%u&sq=%u&temp=%d&hum=%u&env=%u&pwr=%s&bat=%d&batv=%u&imu=%u&ppg=%u&nfc=%u",
                  base_url,
                  sep,
                  (unsigned int)data->sos_active,
                  (unsigned long)data->steps,
                  HealthData_MotionString(data->motion),
                  (int)data->heart_rate_bpm,
                  (unsigned int)data->heart_confidence,
                  (unsigned int)data->finger_present,
                  (int)data->spo2_percent,
                  (unsigned int)data->spo2_valid,
                  (unsigned int)data->ppg_signal_quality,
                  (int)data->temperature_c,
                  (unsigned int)data->humidity_percent,
                  (unsigned int)data->environment_valid,
                  HealthData_PowerSourceString(data->power_source),
                  (int)data->battery_percent,
                  (unsigned int)data->battery_valid,
                  (unsigned int)data->imu_ready,
                  (unsigned int)data->max30105_ready,
                  (unsigned int)data->nfc_ready);
}
