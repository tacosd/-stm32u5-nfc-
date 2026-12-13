#include "nfc_health_app.h"
#include <stddef.h>
#include <string.h>

#define ST25DV64KC_WRITE_CHUNK_SIZE       16U
#define ST25DV64KC_WRITE_DELAY_MS         6U

extern I2C_HandleTypeDef hi2c1;

#ifndef NFC_HEALTH_I2C_HANDLE
#define NFC_HEALTH_I2C_HANDLE            hi2c1
#endif

static const uint8_t nfc_type5_cc_file[8] =
{
  0xE2U, 0x40U, 0x00U, 0x01U, 0x00U, 0x00U, 0x03U, 0xFFU
};

static HAL_StatusTypeDef NFC_Health_WriteUserMemory(uint16_t address,
                                                    const uint8_t *data,
                                                    uint16_t len);
static size_t NFC_Health_Strnlen(const char *text, size_t max_len);

HAL_StatusTypeDef NFC_Health_Init(NfcHealthContext_t *ctx)
{
  if (ctx == NULL)
  {
    return HAL_ERROR;
  }

  memset(ctx, 0, sizeof(*ctx));

  if (HAL_I2C_IsDeviceReady(&NFC_HEALTH_I2C_HANDLE, ST25DV64KC_USER_I2C_ADDR << 1, 2, 100) != HAL_OK)
  {
    return HAL_ERROR;
  }

  ctx->detected = 1U;
  return HAL_OK;
}

HAL_StatusTypeDef NFC_Health_PublishText(NfcHealthContext_t *ctx, const char *text)
{
  uint8_t image[8U + 2U + 4U + 3U + NFC_HEALTH_TEXT_MAX + 1U];
  size_t text_len;
  size_t payload_len;
  size_t ndef_len;
  size_t offset;

  if ((ctx == NULL) || (text == NULL) || (ctx->detected == 0U))
  {
    return HAL_ERROR;
  }

  text_len = NFC_Health_Strnlen(text, NFC_HEALTH_TEXT_MAX);
  payload_len = 3U + text_len;
  ndef_len = 4U + payload_len;

  memcpy(image, nfc_type5_cc_file, sizeof(nfc_type5_cc_file));
  offset = sizeof(nfc_type5_cc_file);

  image[offset++] = 0x03U;
  image[offset++] = (uint8_t)ndef_len;

  image[offset++] = 0xD1U;
  image[offset++] = 0x01U;
  image[offset++] = (uint8_t)payload_len;
  image[offset++] = 0x54U;
  image[offset++] = 0x02U;
  image[offset++] = (uint8_t)'e';
  image[offset++] = (uint8_t)'n';
  memcpy(&image[offset], text, text_len);
  offset += text_len;
  image[offset++] = 0xFEU;

  if (NFC_Health_WriteUserMemory(0x0000U, image, (uint16_t)offset) != HAL_OK)
  {
    return HAL_ERROR;
  }

  ctx->publish_count++;
  ctx->last_publish_tick = HAL_GetTick();
  return HAL_OK;
}

HAL_StatusTypeDef NFC_Health_PublishUri(NfcHealthContext_t *ctx, const char *uri)
{
  uint8_t image[8U + 2U + 4U + 2U + NFC_HEALTH_URI_MAX + 1U];
  size_t uri_len;
  size_t payload_len;
  size_t ndef_len;
  size_t offset;

  if ((ctx == NULL) || (uri == NULL) || (ctx->detected == 0U))
  {
    return HAL_ERROR;
  }

  uri_len = NFC_Health_Strnlen(uri, NFC_HEALTH_URI_MAX);
  payload_len = 1U + uri_len;
  ndef_len = 4U + payload_len;

  memcpy(image, nfc_type5_cc_file, sizeof(nfc_type5_cc_file));
  offset = sizeof(nfc_type5_cc_file);

  image[offset++] = 0x03U;
  image[offset++] = (uint8_t)ndef_len;

  image[offset++] = 0xD1U;
  image[offset++] = 0x01U;
  image[offset++] = (uint8_t)payload_len;
  image[offset++] = 0x55U;
  image[offset++] = 0x00U;
  memcpy(&image[offset], uri, uri_len);
  offset += uri_len;
  image[offset++] = 0xFEU;

  if (NFC_Health_WriteUserMemory(0x0000U, image, (uint16_t)offset) != HAL_OK)
  {
    return HAL_ERROR;
  }

  ctx->publish_count++;
  ctx->last_publish_tick = HAL_GetTick();
  return HAL_OK;
}

static HAL_StatusTypeDef NFC_Health_WriteUserMemory(uint16_t address,
                                                    const uint8_t *data,
                                                    uint16_t len)
{
  uint16_t written = 0;

  while (written < len)
  {
    uint16_t chunk = (uint16_t)(len - written);

    if (chunk > ST25DV64KC_WRITE_CHUNK_SIZE)
    {
      chunk = ST25DV64KC_WRITE_CHUNK_SIZE;
    }

    if (HAL_I2C_Mem_Write(&NFC_HEALTH_I2C_HANDLE,
                          ST25DV64KC_USER_I2C_ADDR << 1,
                          address + written,
                          I2C_MEMADD_SIZE_16BIT,
                          (uint8_t *)&data[written],
                          chunk,
                          100) != HAL_OK)
    {
      return HAL_ERROR;
    }

    HAL_Delay(ST25DV64KC_WRITE_DELAY_MS);
    written = (uint16_t)(written + chunk);
  }

  return HAL_OK;
}

static size_t NFC_Health_Strnlen(const char *text, size_t max_len)
{
  size_t len = 0;

  while ((len < max_len) && (text[len] != '\0'))
  {
    len++;
  }

  return len;
}
