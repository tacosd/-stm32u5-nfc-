#ifndef APPLICATION_USER_DHT11_APP_H_
#define APPLICATION_USER_DHT11_APP_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

typedef enum
{
  DHT11_STATUS_OK = 0,
  DHT11_STATUS_TIMEOUT,
  DHT11_STATUS_CHECKSUM,
  DHT11_STATUS_ZERO_DATA,
  DHT11_STATUS_PARAM
} Dht11Status_t;

typedef struct
{
  uint8_t humidity_percent;
  uint8_t temperature_c;
  uint8_t humidity_decimal;
  uint8_t temperature_decimal;
  uint8_t raw[5];
  uint8_t one_bits;
  uint32_t high_min_us;
  uint32_t high_max_us;
} Dht11Sample_t;

void DHT11_Init(void);
Dht11Status_t DHT11_Read(Dht11Sample_t *sample);
const char *DHT11_StatusString(Dht11Status_t status);

#ifdef __cplusplus
}
#endif

#endif /* APPLICATION_USER_DHT11_APP_H_ */
