#ifndef APPLICATION_USER_GC9A01_DISPLAY_H_
#define APPLICATION_USER_GC9A01_DISPLAY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "health_data.h"
#include "main.h"

#define GC9A01_WIDTH                 240U
#define GC9A01_HEIGHT                240U

typedef void (*GC9A01_TransferDoneCallback_t)(HAL_StatusTypeDef status, void *context);

typedef enum
{
  GC9A01_PAGE_OVERVIEW = 0,
  GC9A01_PAGE_PPG,
  GC9A01_PAGE_MOTION,
  GC9A01_PAGE_ENV,
  GC9A01_PAGE_NFC,
  GC9A01_PAGE_STOPWATCH,
  GC9A01_PAGE_WECHAT_PAY,
  GC9A01_PAGE_COUNT
} Gc9a01Page_t;

#define GC9A01_PAGE_HEALTH GC9A01_PAGE_OVERVIEW

HAL_StatusTypeDef GC9A01_DisplayInit(void);
void GC9A01_DisplayOff(void);
void GC9A01_DisplayOn(void);
HAL_StatusTypeDef GC9A01_WritePixels(uint16_t x,
                                     uint16_t y,
                                     uint16_t w,
                                     uint16_t h,
                                     const uint16_t *pixels);
HAL_StatusTypeDef GC9A01_WritePixelsAsync(uint16_t x,
                                          uint16_t y,
                                          uint16_t w,
                                          uint16_t h,
                                          const uint16_t *pixels,
                                          GC9A01_TransferDoneCallback_t callback,
                                          void *context);
void GC9A01_AbortAsyncTransfer(void);
uint8_t GC9A01_IsAsyncBusy(void);
void GC9A01_RenderHealth(const HealthData_t *data);
void GC9A01_RenderPage(const HealthData_t *data, Gc9a01Page_t page);
void GC9A01_AddPpgSample(int32_t ppg_ac);
void GC9A01_AddMotionSample(int32_t motion_level_mg);

#ifdef __cplusplus
}
#endif

#endif /* APPLICATION_USER_GC9A01_DISPLAY_H_ */
