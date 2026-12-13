#ifndef APPLICATION_USER_NFC_HEALTH_APP_H_
#define APPLICATION_USER_NFC_HEALTH_APP_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

#define ST25DV64KC_USER_I2C_ADDR          0x53U
#define NFC_HEALTH_PUBLISH_INTERVAL_MS    10000U
#define NFC_HEALTH_TEXT_MAX               240U
#define NFC_HEALTH_URI_MAX                240U
/* Override NFC_HEALTH_I2C_HANDLE in nfc_health_app.c if the tag uses another I2C bus. */

typedef struct
{
  uint8_t detected;
  uint32_t publish_count;
  uint32_t last_publish_tick;
} NfcHealthContext_t;

HAL_StatusTypeDef NFC_Health_Init(NfcHealthContext_t *ctx);
HAL_StatusTypeDef NFC_Health_PublishText(NfcHealthContext_t *ctx, const char *text);
HAL_StatusTypeDef NFC_Health_PublishUri(NfcHealthContext_t *ctx, const char *uri);

#ifdef __cplusplus
}
#endif

#endif /* APPLICATION_USER_NFC_HEALTH_APP_H_ */
