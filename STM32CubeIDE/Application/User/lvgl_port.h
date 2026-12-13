#ifndef APPLICATION_USER_LVGL_PORT_H_
#define APPLICATION_USER_LVGL_PORT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "gc9a01_display.h"
#include "health_data.h"

HAL_StatusTypeDef LVGL_PortInit(void);
void LVGL_PortTick(uint32_t now_ms);
void LVGL_PortSetPaused(uint8_t paused, uint32_t now_ms);
void LVGL_AppCreate(const HealthData_t *data);
void LVGL_AppUpdate(const HealthData_t *data, uint32_t now_ms);
void LVGL_AppNextPage(const HealthData_t *data);
void LVGL_AppMenuNext(const HealthData_t *data);
void LVGL_AppMenuEnter(const HealthData_t *data);
void LVGL_AppReturnToMenu(const HealthData_t *data);
uint8_t LVGL_AppIsMenu(void);
void LVGL_AppSetSelfTest(const HealthData_t *data,
                         uint8_t enabled,
                         uint8_t display_ready,
                         uint8_t buzzer_ready,
                         uint8_t stop_mode);
uint8_t LVGL_AppIsSelfTest(void);
void LVGL_AppStopwatchToggle(void);
void LVGL_AppStopwatchReset(void);
uint8_t LVGL_AppStopwatchIsRunning(void);
void LVGL_AppSetSosMode(const HealthData_t *data, uint8_t enabled);
Gc9a01Page_t LVGL_AppGetPage(void);
void LVGL_DemoCreate(void);

#ifdef __cplusplus
}
#endif

#endif /* APPLICATION_USER_LVGL_PORT_H_ */
