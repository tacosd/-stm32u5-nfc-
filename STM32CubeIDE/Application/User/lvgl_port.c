#include "lvgl_port.h"
#include "gc9a01_display.h"
#include "wechat_pay_qr.h"
#include "lv_font_cn16.h"
#include "lv_font_cn16_extra.h"
#include "lv_font_cn20.h"
#include "lv_font_menu16.h"
#include "lv_font_menu20.h"
#include "lv_font_selftest16.h"
#include "../../../Middlewares/lvgl-9.2.2/lvgl.h"
#include <stdio.h>
#include <string.h>

#define LVGL_DRAW_BUF_LINES 24U
#define LVGL_STEP_GOAL      8000UL
#define LVGL_STEP_LENGTH_CM 70UL
#define LVGL_KCAL_PER_KM_X10 420UL
#define LVGL_PPG_BARS       24U
#define LVGL_MOTION_BARS    14U
#define LVGL_MOTION_BAR_BASE_Y 180
#define LVGL_MOTION_BAR_MAX_H 7
#define LVGL_ENV_HISTORY_POINTS 10U
#define LVGL_ENV_TEMP_MIN_C 0
#define LVGL_ENV_TEMP_MAX_C 40
#define LVGL_MENU_ITEM_W     158
#define LVGL_MENU_ITEM_H     21
#define LVGL_MENU_ITEM_X     37
#define LVGL_MENU_ITEM_Y     36
#define LVGL_MENU_ITEM_GAP   22
#define LVGL_USE_DMA_FLUSH  0U
#define LVGL_DMA_FLUSH_TIMEOUT_MS 80U
/* The current GC9A01 path renders LVGL red/blue swapped on this panel. */
#define LVGL_COLOR_PANEL_RED 0x3D2DFFU

static lv_display_t *lvgl_display;
static uint16_t lvgl_draw_buf[GC9A01_WIDTH * LVGL_DRAW_BUF_LINES];
static uint32_t lvgl_last_tick;
static Gc9a01Page_t lvgl_page = GC9A01_PAGE_OVERVIEW;
static uint8_t lvgl_menu_mode = 1U;
static uint8_t lvgl_sos_mode;
static uint8_t lvgl_self_test_mode;
static uint8_t lvgl_paused;
static uint8_t lvgl_transition_pending;
static uint8_t lvgl_dma_flush_pending;
static uint8_t lvgl_dma_disabled;
static uint8_t lvgl_dma_done_pending;
static HAL_StatusTypeDef lvgl_dma_done_status;
static uint32_t lvgl_dma_flush_start_tick;
static lv_display_t *lvgl_dma_flush_display;

static lv_obj_t *root;
static lv_obj_t *title_label;
static lv_obj_t *time_label;
static lv_obj_t *date_label;
static lv_obj_t *power_label;
static lv_obj_t *primary_label;
static lv_obj_t *secondary_label;
static lv_obj_t *motion_label;
static lv_obj_t *left_value_label;
static lv_obj_t *middle_value_label;
static lv_obj_t *right_value_label;
static lv_obj_t *left_caption_label;
static lv_obj_t *middle_caption_label;
static lv_obj_t *right_caption_label;
static lv_obj_t *status_label;
static lv_obj_t *progress_bar;
static lv_obj_t *page_label;
static lv_obj_t *step_arc;
static lv_obj_t *heart_arc;
static lv_obj_t *spo2_arc;
static lv_obj_t *heart_icon_label;
static lv_obj_t *icon_left_label;
static lv_obj_t *icon_middle_label;
static lv_obj_t *icon_right_label;
static lv_obj_t *power_battery_icon;
static lv_obj_t *power_usb_icon;
static lv_obj_t *env_chart;
static lv_obj_t *env_temp_line;
static lv_obj_t *env_hum_line;
static lv_obj_t *env_temp_tag;
static lv_obj_t *env_hum_tag;
static lv_obj_t *env_temp_degree_dot;
static lv_obj_t *env_temp_unit_label;
static lv_obj_t *pay_qr_image;
static lv_obj_t *menu_item_boxes[GC9A01_PAGE_COUNT];
static lv_obj_t *menu_item_labels[GC9A01_PAGE_COUNT];
static lv_obj_t *menu_item_icons[GC9A01_PAGE_COUNT];
static lv_obj_t *self_test_status_labels[6];
static lv_obj_t *self_test_mode_label;
static lv_obj_t *ppg_bars[LVGL_PPG_BARS];
static lv_obj_t *motion_bars[LVGL_MOTION_BARS];
static uint8_t ppg_bar_values[LVGL_PPG_BARS];
static uint8_t motion_bar_values[LVGL_MOTION_BARS];
static uint32_t last_ppg_ir;
static int16_t env_temp_history[LVGL_ENV_HISTORY_POINTS];
static uint8_t env_hum_history[LVGL_ENV_HISTORY_POINTS];
static uint8_t env_history_index;
static uint8_t env_history_count;
static uint32_t env_last_sequence;
static uint8_t self_test_display_ready;
static uint8_t self_test_buzzer_ready;
static uint8_t self_test_stop_mode;
static uint8_t stopwatch_running;
static uint32_t stopwatch_start_tick;
static uint32_t stopwatch_elapsed_ms;
static lv_point_precise_t env_temp_points[LVGL_ENV_HISTORY_POINTS];
static lv_point_precise_t env_hum_points[LVGL_ENV_HISTORY_POINTS];
static lv_point_precise_t walker_body_points[2];
static lv_point_precise_t walker_arm_front_points[2];
static lv_point_precise_t walker_arm_back_points[2];
static lv_point_precise_t walker_leg_front_points[2];
static lv_point_precise_t walker_leg_back_points[2];
static lv_point_precise_t walker_foot_front_points[2];
static lv_point_precise_t walker_foot_back_points[2];
static lv_point_precise_t home_roof_left_points[2];
static lv_point_precise_t home_roof_right_points[2];
static lv_point_precise_t sos_warning_points[4];
static lv_point_precise_t route_icon_points[4];
static lv_point_precise_t energy_icon_points[5];

static void lvgl_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map);
static void lvgl_flush_done_cb(HAL_StatusTypeDef status, void *context);
static void lvgl_rebuild_page(const HealthData_t *data);
static void lvgl_build_menu(void);
static void lvgl_update_menu(const HealthData_t *data);
static void lvgl_update_menu_selection(void);
static void lvgl_build_self_test(void);
static void lvgl_update_self_test(const HealthData_t *data);
static void lvgl_build_sos_page(void);
static void lvgl_build_overview(void);
static void lvgl_build_simple_page(const char *title);
static void lvgl_update_sos(const HealthData_t *data, uint32_t now_ms);
static void lvgl_update_overview(const HealthData_t *data);
static void lvgl_update_ppg(const HealthData_t *data);
static void lvgl_update_motion(const HealthData_t *data);
static void lvgl_update_env(const HealthData_t *data);
static void lvgl_update_nfc(const HealthData_t *data);
static void lvgl_update_stopwatch(const HealthData_t *data, uint32_t now_ms);
static void lvgl_update_wechat_pay(const HealthData_t *data);
static lv_obj_t *lvgl_label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color);
static lv_obj_t *lvgl_pill(lv_obj_t *parent, int32_t w, int32_t h, uint32_t bg, uint32_t border);
static lv_obj_t *lvgl_arc(lv_obj_t *parent, int32_t size, uint32_t main_color, uint32_t indicator_color, int32_t width);
static lv_obj_t *lvgl_icon_box(lv_obj_t *parent, int32_t size);
static lv_obj_t *lvgl_icon_part(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius, uint32_t color);
static lv_obj_t *lvgl_icon_line_part(lv_obj_t *parent, lv_point_precise_t *points, uint32_t point_count, int32_t size, int32_t width, uint32_t color);
static lv_obj_t *lvgl_icon_arc_part(lv_obj_t *parent, int32_t x, int32_t y, int32_t size, int32_t width, uint32_t color);
static lv_obj_t *lvgl_create_heart_icon(lv_obj_t *parent, int32_t size, uint32_t color);
static lv_obj_t *lvgl_create_steps_icon(lv_obj_t *parent, int32_t size, uint32_t color);
static lv_obj_t *lvgl_create_walker_icon(lv_obj_t *parent, int32_t size, uint32_t color);
static lv_obj_t *lvgl_create_env_icon(lv_obj_t *parent, int32_t size, uint32_t temp_color, uint32_t hum_color);
static lv_obj_t *lvgl_create_home_icon(lv_obj_t *parent, int32_t size, uint32_t color);
static lv_obj_t *lvgl_create_nfc_icon(lv_obj_t *parent, int32_t size, uint32_t color);
static lv_obj_t *lvgl_create_power_icon(lv_obj_t *parent, int32_t size, uint32_t color);
static lv_obj_t *lvgl_create_warning_icon(lv_obj_t *parent, int32_t size, uint32_t color);
static lv_obj_t *lvgl_create_route_icon(lv_obj_t *parent, int32_t size, uint32_t color);
static lv_obj_t *lvgl_create_energy_icon(lv_obj_t *parent, int32_t size, uint32_t color);
static lv_obj_t *lvgl_create_page_icon(lv_obj_t *parent, Gc9a01Page_t page);
static void lvgl_start_page_transition(void);
static void lvgl_anim_opa_cb(void *obj, int32_t value);
static void lvgl_set_text(lv_obj_t *obj, const char *text);
static void lvgl_set_bar_value(lv_obj_t *obj, int32_t value);
static void lvgl_set_arc_value(lv_obj_t *obj, int32_t value);
static void lvgl_reset_widgets(void);
static void lvgl_push_ppg_sample(const HealthData_t *data);
static void lvgl_push_motion_sample(const HealthData_t *data);
static void lvgl_push_env_sample(const HealthData_t *data);
static void lvgl_update_bar_series(lv_obj_t **bars, const uint8_t *values, uint32_t count, int32_t base_y, int32_t max_h);
static void lvgl_update_env_chart(void);
static void lvgl_update_power_status(const HealthData_t *data);
static int32_t lvgl_map_clamped(int32_t value, int32_t in_min, int32_t in_max, int32_t out_min, int32_t out_max);
static const char *lvgl_page_title(Gc9a01Page_t page);
static const char *lvgl_motion_text(HealthMotionState_t motion);
static void lvgl_power_text(const HealthData_t *data, char *buf, size_t len);
static void lvgl_time_text(char *buf, size_t len);
static void lvgl_date_text(char *buf, size_t len);
static const char *lvgl_weekday_name(uint32_t year, uint32_t month, uint32_t day);
static uint32_t lvgl_compile_time_seconds(void);
static void lvgl_compile_date(uint32_t *year, uint32_t *month, uint32_t *day);
static uint32_t lvgl_month_from_text(const char *month_text);
static uint32_t lvgl_days_in_month(uint32_t year, uint32_t month);
static uint8_t lvgl_is_leap_year(uint32_t year);

static void lvgl_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
  int32_t width = (area->x2 - area->x1) + 1;
  int32_t height = (area->y2 - area->y1) + 1;

  if ((width > 0) && (height > 0))
  {
    if ((LVGL_USE_DMA_FLUSH != 0U) && (lvgl_dma_disabled == 0U))
    {
      HAL_StatusTypeDef dma_status;

      lvgl_dma_flush_pending = 1U;
      lvgl_dma_flush_start_tick = HAL_GetTick();
      lvgl_dma_flush_display = disp;
      dma_status = GC9A01_WritePixelsAsync((uint16_t)area->x1,
                                           (uint16_t)area->y1,
                                           (uint16_t)width,
                                           (uint16_t)height,
                                           (const uint16_t *)px_map,
                                           lvgl_flush_done_cb,
                                           disp);
      if (dma_status == HAL_OK)
      {
        return;
      }

      lvgl_dma_flush_pending = 0U;
      lvgl_dma_flush_display = NULL;
      if (dma_status == HAL_BUSY)
      {
        GC9A01_AbortAsyncTransfer();
        lvgl_dma_disabled = 1U;
      }
    }

    (void)GC9A01_WritePixels((uint16_t)area->x1,
                             (uint16_t)area->y1,
                             (uint16_t)width,
                             (uint16_t)height,
                             (const uint16_t *)px_map);
  }

  lv_display_flush_ready(disp);
}

static void lvgl_flush_done_cb(HAL_StatusTypeDef status, void *context)
{
  (void)context;
  lvgl_dma_done_status = status;
  lvgl_dma_done_pending = 1U;
}

HAL_StatusTypeDef LVGL_PortInit(void)
{
  lv_init();

  lvgl_display = lv_display_create(GC9A01_WIDTH, GC9A01_HEIGHT);
  if (lvgl_display == NULL)
  {
    return HAL_ERROR;
  }

  lv_display_set_color_format(lvgl_display, LV_COLOR_FORMAT_RGB565);
  lv_display_set_flush_cb(lvgl_display, lvgl_flush_cb);
  lv_display_set_buffers(lvgl_display,
                         lvgl_draw_buf,
                         NULL,
                         sizeof(lvgl_draw_buf),
                         LV_DISPLAY_RENDER_MODE_PARTIAL);

  lvgl_last_tick = HAL_GetTick();
  return HAL_OK;
}

void LVGL_PortTick(uint32_t now_ms)
{
  uint32_t elapsed = now_ms - lvgl_last_tick;

  if (lvgl_paused != 0U)
  {
    lvgl_last_tick = now_ms;
    return;
  }

  if (elapsed > 0U)
  {
    lv_tick_inc(elapsed);
    lvgl_last_tick = now_ms;
  }

  if (lvgl_dma_done_pending != 0U)
  {
    lv_display_t *pending_display = lvgl_dma_flush_display;

    lvgl_dma_done_pending = 0U;
    lvgl_dma_flush_pending = 0U;
    lvgl_dma_flush_display = NULL;
    if (lvgl_dma_done_status != HAL_OK)
    {
      lvgl_dma_disabled = 1U;
    }

    if (pending_display != NULL)
    {
      lv_display_flush_ready(pending_display);
    }
  }

  if ((lvgl_dma_flush_pending != 0U) &&
      ((now_ms - lvgl_dma_flush_start_tick) > LVGL_DMA_FLUSH_TIMEOUT_MS))
  {
    lv_display_t *pending_display = lvgl_dma_flush_display;

    GC9A01_AbortAsyncTransfer();
    lvgl_dma_disabled = 1U;
    lvgl_dma_flush_pending = 0U;
    lvgl_dma_flush_display = NULL;

    if (pending_display != NULL)
    {
      lv_display_flush_ready(pending_display);
    }
  }

  (void)lv_timer_handler();
}

void LVGL_PortSetPaused(uint8_t paused, uint32_t now_ms)
{
  lvgl_paused = (paused != 0U) ? 1U : 0U;
  lvgl_last_tick = now_ms;
}

void LVGL_AppCreate(const HealthData_t *data)
{
  lvgl_page = GC9A01_PAGE_OVERVIEW;
  lvgl_menu_mode = 1U;
  lvgl_sos_mode = 0U;
  lvgl_self_test_mode = 0U;
  lvgl_rebuild_page(data);
}

void LVGL_AppUpdate(const HealthData_t *data, uint32_t now_ms)
{
  if ((data == NULL) || (root == NULL))
  {
    return;
  }

  if (lvgl_sos_mode != 0U)
  {
    lvgl_update_sos(data, now_ms);
    return;
  }

  if (lvgl_self_test_mode != 0U)
  {
    lvgl_update_self_test(data);
    return;
  }

  lvgl_update_power_status(data);

  if (lvgl_menu_mode != 0U)
  {
    lvgl_update_menu(data);
    return;
  }

  switch (lvgl_page)
  {
    case GC9A01_PAGE_PPG:
      lvgl_update_ppg(data);
      break;

    case GC9A01_PAGE_MOTION:
      lvgl_update_motion(data);
      break;

    case GC9A01_PAGE_ENV:
      lvgl_update_env(data);
      break;

    case GC9A01_PAGE_NFC:
      lvgl_update_nfc(data);
      break;

    case GC9A01_PAGE_STOPWATCH:
      lvgl_update_stopwatch(data, now_ms);
      break;

    case GC9A01_PAGE_WECHAT_PAY:
      lvgl_update_wechat_pay(data);
      break;

    case GC9A01_PAGE_OVERVIEW:
    default:
      lvgl_update_overview(data);
      break;
  }
}

void LVGL_AppNextPage(const HealthData_t *data)
{
  if (lvgl_sos_mode != 0U)
  {
    return;
  }

  lvgl_page = (Gc9a01Page_t)(((uint32_t)lvgl_page + 1U) % (uint32_t)GC9A01_PAGE_COUNT);
  lvgl_transition_pending = 1U;
  lvgl_rebuild_page(data);
}

void LVGL_AppMenuNext(const HealthData_t *data)
{
  if ((lvgl_sos_mode != 0U) || (lvgl_menu_mode == 0U))
  {
    return;
  }

  lvgl_page = (Gc9a01Page_t)(((uint32_t)lvgl_page + 1U) % (uint32_t)GC9A01_PAGE_COUNT);
  lvgl_update_menu_selection();
  LVGL_AppUpdate(data, HAL_GetTick());
}

void LVGL_AppMenuEnter(const HealthData_t *data)
{
  if ((lvgl_sos_mode != 0U) || (lvgl_menu_mode == 0U))
  {
    return;
  }

  lvgl_menu_mode = 0U;
  lvgl_transition_pending = 1U;
  lvgl_rebuild_page(data);
}

void LVGL_AppReturnToMenu(const HealthData_t *data)
{
  if ((lvgl_sos_mode != 0U) ||
      ((lvgl_menu_mode != 0U) && (lvgl_self_test_mode == 0U)))
  {
    return;
  }

  lvgl_self_test_mode = 0U;
  lvgl_menu_mode = 1U;
  lvgl_transition_pending = 1U;
  lvgl_rebuild_page(data);
}

uint8_t LVGL_AppIsMenu(void)
{
  return lvgl_menu_mode;
}

void LVGL_AppSetSelfTest(const HealthData_t *data,
                         uint8_t enabled,
                         uint8_t display_ready,
                         uint8_t buzzer_ready,
                         uint8_t stop_mode)
{
  uint8_t next = (enabled != 0U) ? 1U : 0U;

  self_test_display_ready = (display_ready != 0U) ? 1U : 0U;
  self_test_buzzer_ready = (buzzer_ready != 0U) ? 1U : 0U;
  self_test_stop_mode = stop_mode;

  if (lvgl_self_test_mode == next)
  {
    LVGL_AppUpdate(data, HAL_GetTick());
    return;
  }

  lvgl_self_test_mode = next;
  lvgl_menu_mode = (next != 0U) ? 0U : 1U;
  lvgl_transition_pending = 1U;
  lvgl_rebuild_page(data);
}

uint8_t LVGL_AppIsSelfTest(void)
{
  return lvgl_self_test_mode;
}

void LVGL_AppStopwatchToggle(void)
{
  uint32_t now = HAL_GetTick();

  if (lvgl_page != GC9A01_PAGE_STOPWATCH)
  {
    return;
  }

  if (stopwatch_running != 0U)
  {
    stopwatch_elapsed_ms += now - stopwatch_start_tick;
    stopwatch_running = 0U;
  }
  else
  {
    stopwatch_start_tick = now;
    stopwatch_running = 1U;
  }
}

void LVGL_AppStopwatchReset(void)
{
  stopwatch_elapsed_ms = 0U;
  stopwatch_start_tick = HAL_GetTick();
}

uint8_t LVGL_AppStopwatchIsRunning(void)
{
  return ((lvgl_menu_mode == 0U) &&
          (lvgl_page == GC9A01_PAGE_STOPWATCH) &&
          (stopwatch_running != 0U)) ? 1U : 0U;
}

void LVGL_AppSetSosMode(const HealthData_t *data, uint8_t enabled)
{
  uint8_t next = (enabled != 0U) ? 1U : 0U;

  if (lvgl_sos_mode == next)
  {
    LVGL_AppUpdate(data, HAL_GetTick());
    return;
  }

  lvgl_sos_mode = next;
  lvgl_transition_pending = 1U;
  lvgl_rebuild_page(data);
}

Gc9a01Page_t LVGL_AppGetPage(void)
{
  return lvgl_page;
}

void LVGL_DemoCreate(void)
{
  LVGL_AppCreate(NULL);
}

static void lvgl_rebuild_page(const HealthData_t *data)
{
  lv_obj_t *screen = lv_screen_active();
  uint8_t animate = lvgl_transition_pending;

  lvgl_transition_pending = 0U;
  lvgl_reset_widgets();
  lv_obj_clean(screen);
  lv_obj_set_style_bg_color(screen, lv_color_hex(0x02050A), 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

  root = lv_obj_create(screen);
  lv_obj_set_size(root, 232, 232);
  lv_obj_center(root);
  lv_obj_set_style_radius(root, 116, 0);
  lv_obj_set_style_bg_color(root, lv_color_hex(0x06101A), 0);
  lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(root, lv_color_hex(0x142536), 0);
  lv_obj_set_style_border_width(root, 1, 0);
  lv_obj_set_style_pad_all(root, 0, 0);
  lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);

  if (animate != 0U)
  {
    lv_obj_set_style_opa(root, LV_OPA_TRANSP, 0);
  }

  if (lvgl_sos_mode != 0U)
  {
    lvgl_build_sos_page();
  }
  else if (lvgl_self_test_mode != 0U)
  {
    lvgl_build_self_test();
  }
  else if (lvgl_menu_mode != 0U)
  {
    lvgl_build_menu();
  }
  else if (lvgl_page == GC9A01_PAGE_OVERVIEW)
  {
    lvgl_build_overview();
  }
  else
  {
    lvgl_build_simple_page(lvgl_page_title(lvgl_page));
  }

  LVGL_AppUpdate(data, HAL_GetTick());
  if (animate != 0U)
  {
    lvgl_start_page_transition();
  }
}

static void lvgl_build_menu(void)
{
  title_label = lvgl_label(root, "功能菜单", &lv_font_menu20, 0x68D8FF);
  lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 8);

  for (uint32_t i = 0U; i < (uint32_t)GC9A01_PAGE_COUNT; i++)
  {
    lv_obj_t *item = lv_obj_create(root);
    const lv_font_t *font =
        (i == (uint32_t)GC9A01_PAGE_NFC) ? &lv_font_montserrat_14 : &lv_font_menu16;

    lv_obj_set_size(item, LVGL_MENU_ITEM_W, LVGL_MENU_ITEM_H);
    lv_obj_set_pos(item,
                   LVGL_MENU_ITEM_X,
                   LVGL_MENU_ITEM_Y + ((int32_t)i * LVGL_MENU_ITEM_GAP));
    lv_obj_set_style_radius(item, 4, 0);
    lv_obj_set_style_bg_opa(item, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(item, 0, 0);
    lv_obj_clear_flag(item, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(item, LV_OBJ_FLAG_CLICKABLE);
    menu_item_boxes[i] = item;

    menu_item_icons[i] = lvgl_create_page_icon(item, (Gc9a01Page_t)i);
    lv_obj_align(menu_item_icons[i], LV_ALIGN_LEFT_MID, 10, 0);

    menu_item_labels[i] = lvgl_label(item,
                                     lvgl_page_title((Gc9a01Page_t)i),
                                     font,
                                     0x93A8B8);
    lv_obj_align(menu_item_labels[i], LV_ALIGN_LEFT_MID, 36, 0);
  }

  status_label = lvgl_label(root, "单击选择  双击进入", &lv_font_menu16, 0x93A8B8);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -18);
  lvgl_update_menu_selection();
}

static void lvgl_update_menu(const HealthData_t *data)
{
  (void)data;
}

static void lvgl_update_menu_selection(void)
{
  for (uint32_t i = 0U; i < (uint32_t)GC9A01_PAGE_COUNT; i++)
  {
    uint8_t selected = (i == (uint32_t)lvgl_page) ? 1U : 0U;

    if (menu_item_boxes[i] != NULL)
    {
      lv_obj_set_style_bg_color(menu_item_boxes[i],
                                lv_color_hex((selected != 0U) ? 0x16415A : 0x0B1722),
                                0);
      lv_obj_set_style_border_color(menu_item_boxes[i],
                                    lv_color_hex((selected != 0U) ? 0x68D8FF : 0x294255),
                                    0);
      lv_obj_set_style_border_width(menu_item_boxes[i], (selected != 0U) ? 2 : 0, 0);
    }
    if (menu_item_labels[i] != NULL)
    {
      lv_obj_set_style_text_color(menu_item_labels[i],
                                  lv_color_hex((selected != 0U) ? 0xFFFFFF : 0x93A8B8),
                                  0);
    }
    if (menu_item_icons[i] != NULL)
    {
      lv_obj_set_style_opa(menu_item_icons[i],
                           (selected != 0U) ? LV_OPA_COVER : LV_OPA_60,
                           0);
    }
  }
}

static void lvgl_build_self_test(void)
{
  static const char *names[6] =
  {
    "IMU", "PPG", "NFC", "DHT", "DISPLAY", "BUZZER"
  };

  title_label = lvgl_label(root, "系统自检", &lv_font_selftest16, 0x68D8FF);
  lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 11);

  for (uint32_t i = 0U; i < 6U; i++)
  {
    lv_obj_t *name =
        lvgl_label(root, names[i], &lv_font_montserrat_14, 0xDCEAF2);
    lv_obj_set_pos(name, 51, 45 + ((int32_t)i * 22));

    self_test_status_labels[i] =
        lvgl_label(root, "--", &lv_font_montserrat_14, 0x93A8B8);
    lv_obj_set_pos(self_test_status_labels[i], 146, 45 + ((int32_t)i * 22));
  }

  self_test_mode_label =
      lvgl_label(root, "POWER: STOP?", &lv_font_montserrat_14, 0xFFD45A);
  lv_obj_align(self_test_mode_label, LV_ALIGN_BOTTOM_MID, 0, -28);

  status_label =
      lvgl_label(root, "双击退出", &lv_font_selftest16, 0x93A8B8);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -10);
}

static void lvgl_update_self_test(const HealthData_t *data)
{
  uint8_t states[6];
  char mode[20];

  if (data == NULL)
  {
    return;
  }

  states[0] = data->imu_ready;
  states[1] = data->max30105_ready;
  states[2] = data->nfc_ready;
  states[3] = data->dht11_ready;
  states[4] = self_test_display_ready;
  states[5] = self_test_buzzer_ready;

  for (uint32_t i = 0U; i < 6U; i++)
  {
    if (self_test_status_labels[i] != NULL)
    {
      lvgl_set_text(self_test_status_labels[i], (states[i] != 0U) ? "OK" : "ERR");
      lv_obj_set_style_text_color(self_test_status_labels[i],
                                  lv_color_hex((states[i] != 0U) ?
                                               0x63FF5A : LVGL_COLOR_PANEL_RED),
                                  0);
    }
  }

  if (self_test_mode_label != NULL)
  {
    (void)snprintf(mode, sizeof(mode), "POWER: %s",
                   (self_test_stop_mode == 2U) ? "STOP2" :
                   ((self_test_stop_mode == 1U) ? "STOP0" : "SLEEP"));
    lvgl_set_text(self_test_mode_label, mode);
  }
}

static void lvgl_build_sos_page(void)
{
  lv_obj_t *bar;

  lv_obj_set_style_bg_color(root, lv_color_hex(0x100205), 0);
  lv_obj_set_style_radius(root, 0, 0);
  lv_obj_set_style_border_width(root, 0, 0);

  bar = lv_obj_create(root);
  lv_obj_set_size(bar, 158, 5);
  lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 22);
  lv_obj_set_style_radius(bar, 0, 0);
  lv_obj_set_style_bg_color(bar, lv_color_hex(LVGL_COLOR_PANEL_RED), 0);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_pad_all(bar, 0, 0);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);

  bar = lv_obj_create(root);
  lv_obj_set_size(bar, 158, 5);
  lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 188);
  lv_obj_set_style_radius(bar, 0, 0);
  lv_obj_set_style_bg_color(bar, lv_color_hex(0xFFD45A), 0);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_pad_all(bar, 0, 0);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);

  icon_middle_label = lvgl_create_warning_icon(root, 30, 0xFFD45A);
  lv_obj_align(icon_middle_label, LV_ALIGN_TOP_MID, 0, 30);

  icon_left_label = lvgl_label(root, "!!!", &lv_font_montserrat_24, 0xFFD45A);
  lv_obj_align(icon_left_label, LV_ALIGN_TOP_LEFT, 36, 42);
  icon_right_label = lvgl_label(root, "!!!", &lv_font_montserrat_24, 0xFFD45A);
  lv_obj_align(icon_right_label, LV_ALIGN_TOP_RIGHT, -36, 42);

  title_label = lvgl_label(root, "EMERGENCY", &lv_font_montserrat_14, 0xFFFFFF);
  lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 62);

  primary_label = lvgl_label(root, "SOS", &lv_font_montserrat_32, LVGL_COLOR_PANEL_RED);
  lv_obj_align(primary_label, LV_ALIGN_TOP_MID, 0, 86);

  secondary_label = lvgl_label(root, "CALL FOR HELP", &lv_font_montserrat_14, 0xFFD45A);
  lv_obj_align(secondary_label, LV_ALIGN_TOP_MID, 0, 130);

  motion_label = lvgl_label(root, "!!! SOS LOCKED !!!", &lv_font_montserrat_14, LVGL_COLOR_PANEL_RED);
  lv_obj_align(motion_label, LV_ALIGN_TOP_MID, 0, 158);

  status_label = lvgl_label(root, "HOLD USER 3S EXIT", &lv_font_montserrat_14, 0xFFFFFF);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -30);

  page_label = lvgl_label(root, "--", &lv_font_montserrat_14, 0x5A6570);
  lv_obj_align(page_label, LV_ALIGN_BOTTOM_MID, 0, -12);
}

static void lvgl_build_overview(void)
{
  lv_obj_t *metric;

  title_label = NULL;
  step_arc = lvgl_arc(root, 218, 0x102233, 0x63FF5A, 7);
  lv_obj_center(step_arc);

  time_label = lvgl_label(root, "--:--", &lv_font_montserrat_32, 0xFFFFFF);
  lv_obj_align(time_label, LV_ALIGN_TOP_MID, 0, 14);

  date_label = lvgl_label(root, "----/--/-- ---", &lv_font_montserrat_14, 0x89E9FF);
  lv_obj_align(date_label, LV_ALIGN_TOP_MID, 0, 48);

  power_label = lvgl_label(root, "USB", &lv_font_montserrat_14, 0x7DFFB7);
  lv_obj_align(power_label, LV_ALIGN_TOP_RIGHT, -22, 60);
  icon_right_label = lvgl_create_power_icon(root, 16, 0x7DFFB7);
  lv_obj_align(icon_right_label, LV_ALIGN_TOP_RIGHT, -58, 59);

  lv_obj_t *step_card = lvgl_pill(root, 118, 58, 0x0E1B27, 0x294255);
  lv_obj_align(step_card, LV_ALIGN_TOP_MID, 0, 74);

  secondary_label = lvgl_label(step_card, "步数", &lv_font_cn16, 0x93A8B8);
  lv_obj_align(secondary_label, LV_ALIGN_TOP_MID, 0, 6);

  primary_label = lvgl_label(step_card, "0", &lv_font_montserrat_32, 0xFFFFFF);
  lv_obj_align(primary_label, LV_ALIGN_TOP_MID, 0, 20);

  progress_bar = lv_bar_create(root);
  lv_obj_set_size(progress_bar, 122, 7);
  lv_obj_align(progress_bar, LV_ALIGN_TOP_MID, 0, 138);
  lv_bar_set_range(progress_bar, 0, 100);
  lv_obj_set_style_bg_color(progress_bar, lv_color_hex(0x183040), 0);
  lv_obj_set_style_bg_color(progress_bar, lv_color_hex(0x1FE6A3), LV_PART_INDICATOR);

  motion_label = lvgl_label(root, "静止", &lv_font_cn16, 0xFFD45A);
  lv_obj_align(motion_label, LV_ALIGN_TOP_MID, 0, 142);

  metric = lvgl_pill(root, 54, 30, 0x101824, 0x1A2B39);
  lv_obj_align(metric, LV_ALIGN_TOP_LEFT, 38, 178);
  left_value_label = lvgl_label(metric, "HR--", &lv_font_montserrat_14, LVGL_COLOR_PANEL_RED);
  lv_obj_center(left_value_label);
  left_caption_label = NULL;

  metric = lvgl_pill(root, 54, 30, 0x101824, 0x1A2B39);
  lv_obj_align(metric, LV_ALIGN_TOP_MID, 0, 178);
  middle_value_label = lvgl_label(metric, "--", &lv_font_montserrat_14, 0x68D8FF);
  lv_obj_center(middle_value_label);
  middle_caption_label = NULL;

  metric = lvgl_pill(root, 54, 30, 0x101824, 0x1A2B39);
  lv_obj_align(metric, LV_ALIGN_TOP_RIGHT, -38, 178);
  right_value_label = lvgl_label(metric, "--", &lv_font_montserrat_14, 0xB9FF7A);
  lv_obj_center(right_value_label);
  right_caption_label = NULL;

  status_label = lvgl_label(root, "I P N E", &lv_font_montserrat_14, 0x536575);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -12);

  page_label = lvgl_label(root, "P1/7", &lv_font_montserrat_14, 0x89E9FF);
  lv_obj_align(page_label, LV_ALIGN_TOP_LEFT, 42, 66);

  icon_left_label = lvgl_create_heart_icon(root, 18, LVGL_COLOR_PANEL_RED);
  lv_obj_align(icon_left_label, LV_ALIGN_TOP_LEFT, 48, 164);

  icon_middle_label = lvgl_create_env_icon(root, 18, 0x68D8FF, 0xB9FF7A);
  lv_obj_align(icon_middle_label, LV_ALIGN_TOP_MID, 0, 164);

  icon_right_label = lvgl_create_env_icon(root, 18, 0x7A90A5, 0xB9FF7A);
  lv_obj_align(icon_right_label, LV_ALIGN_TOP_RIGHT, -50, 164);
}

static void lvgl_build_simple_page(const char *title)
{
  uint32_t i;
  const lv_font_t *title_font;

  if (lvgl_page == GC9A01_PAGE_PPG)
  {
    heart_arc = lvgl_arc(root, 160, 0x221726, LVGL_COLOR_PANEL_RED, 6);
    lv_obj_align(heart_arc, LV_ALIGN_CENTER, 0, 12);
    spo2_arc = lvgl_arc(root, 142, 0x102233, 0x68D8FF, 5);
    lv_obj_align(spo2_arc, LV_ALIGN_CENTER, 0, 12);

    for (i = 0U; i < LVGL_PPG_BARS; i++)
    {
      ppg_bars[i] = lv_obj_create(root);
      lv_obj_set_size(ppg_bars[i], 4, 2);
      lv_obj_set_style_radius(ppg_bars[i], 2, 0);
      lv_obj_set_style_bg_color(ppg_bars[i], lv_color_hex(0x68D8FF), 0);
      lv_obj_set_style_bg_opa(ppg_bars[i], LV_OPA_COVER, 0);
      lv_obj_set_style_border_width(ppg_bars[i], 0, 0);
      lv_obj_align(ppg_bars[i], LV_ALIGN_TOP_LEFT, 40 + (int32_t)(i * 7U), 150);
    }
  }
  else if (lvgl_page == GC9A01_PAGE_MOTION)
  {
    step_arc = lvgl_arc(root, 160, 0x102233, 0x63FF5A, 6);
    lv_obj_align(step_arc, LV_ALIGN_CENTER, 0, 12);

    for (i = 0U; i < LVGL_MOTION_BARS; i++)
    {
      motion_bars[i] = lv_obj_create(root);
      lv_obj_set_size(motion_bars[i], 7, 2);
      lv_obj_set_style_radius(motion_bars[i], 3, 0);
      lv_obj_set_style_bg_color(motion_bars[i], lv_color_hex(0xFFD45A), 0);
      lv_obj_set_style_bg_opa(motion_bars[i], LV_OPA_COVER, 0);
      lv_obj_set_style_border_width(motion_bars[i], 0, 0);
      lv_obj_align(motion_bars[i], LV_ALIGN_TOP_LEFT, 48 + (int32_t)(i * 10U), LVGL_MOTION_BAR_BASE_Y - 3);
    }
  }
  else if (lvgl_page == GC9A01_PAGE_ENV)
  {
    env_chart = lvgl_pill(root, 162, 50, 0x071622, 0x183040);
    lv_obj_align(env_chart, LV_ALIGN_TOP_MID, 0, 132);

    for (i = 0U; i < 3U; i++)
    {
      lv_obj_t *grid = lv_obj_create(env_chart);
      lv_obj_set_size(grid, 142, 1);
      lv_obj_set_style_radius(grid, 0, 0);
      lv_obj_set_style_bg_color(grid, lv_color_hex(0x163040), 0);
      lv_obj_set_style_bg_opa(grid, LV_OPA_50, 0);
      lv_obj_set_style_border_width(grid, 0, 0);
      lv_obj_align(grid, LV_ALIGN_TOP_MID, 0, 12 + (int32_t)(i * 12U));
      lv_obj_clear_flag(grid, LV_OBJ_FLAG_SCROLLABLE);
      lv_obj_clear_flag(grid, LV_OBJ_FLAG_CLICKABLE);
    }

    env_temp_line = lv_line_create(env_chart);
    lv_obj_set_style_line_color(env_temp_line, lv_color_hex(0x68D8FF), 0);
    lv_obj_set_style_line_width(env_temp_line, 3, 0);
    lv_obj_set_style_line_rounded(env_temp_line, true, 0);

    env_hum_line = lv_line_create(env_chart);
    lv_obj_set_style_line_color(env_hum_line, lv_color_hex(0xB9FF7A), 0);
    lv_obj_set_style_line_width(env_hum_line, 3, 0);
    lv_obj_set_style_line_rounded(env_hum_line, true, 0);

    env_temp_tag = lvgl_label(root, "温度", &lv_font_cn16_extra, 0x68D8FF);
    lv_obj_align(env_temp_tag, LV_ALIGN_TOP_LEFT, 48, 184);
    env_hum_tag = lvgl_label(root, "湿度", &lv_font_cn16_extra, 0xB9FF7A);
    lv_obj_align(env_hum_tag, LV_ALIGN_TOP_RIGHT, -48, 184);
  }
  else if (lvgl_page == GC9A01_PAGE_NFC)
  {
    step_arc = lvgl_arc(root, 160, 0x102233, 0x1FE6A3, 6);
    lv_obj_align(step_arc, LV_ALIGN_CENTER, 0, 12);
  }
  else if (lvgl_page == GC9A01_PAGE_STOPWATCH)
  {
    step_arc = lvgl_arc(root, 166, 0x102233, 0x68D8FF, 6);
    lv_obj_align(step_arc, LV_ALIGN_CENTER, 0, 13);
  }

  title_font = (lvgl_page == GC9A01_PAGE_NFC) ? &lv_font_montserrat_24 : &lv_font_cn20;
  title_label = lvgl_label(root, title, title_font, 0x1FE6A3);
  lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 11);

  icon_left_label = lvgl_create_page_icon(root, lvgl_page);
  lv_obj_align(icon_left_label, LV_ALIGN_TOP_LEFT, 48, 17);

  if (lvgl_page == GC9A01_PAGE_ENV)
  {
    icon_middle_label = lvgl_create_home_icon(root, 18, 0x7DFFB7);
    lv_obj_align(icon_middle_label, LV_ALIGN_TOP_MID, 45, 18);
  }

  power_label = lvgl_label(root, "USB", &lv_font_montserrat_14, 0x7DFFB7);
  lv_obj_align(power_label, LV_ALIGN_TOP_RIGHT, -22, 52);
  icon_right_label = lvgl_create_power_icon(root, 14, 0x7DFFB7);
  lv_obj_align(icon_right_label, LV_ALIGN_TOP_RIGHT, -56, 52);

  if (lvgl_page == GC9A01_PAGE_PPG)
  {
    heart_icon_label = lvgl_create_heart_icon(root, 18, LVGL_COLOR_PANEL_RED);
    lv_obj_align(heart_icon_label, LV_ALIGN_TOP_MID, 0, 46);
  }
  primary_label = lvgl_label(root, "--", &lv_font_montserrat_32, 0xFFFFFF);
  lv_obj_align(primary_label, LV_ALIGN_CENTER, 0, -22);

  secondary_label = lvgl_label(root, "--", &lv_font_montserrat_24, 0x68D8FF);
  lv_obj_align(secondary_label, LV_ALIGN_CENTER, 0, 18);

  if (lvgl_page == GC9A01_PAGE_MOTION)
  {
    lv_obj_t *metric_icon;

    lv_obj_set_style_text_font(secondary_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(secondary_label, lv_color_hex(0x93A8B8), 0);
    lv_obj_set_style_text_font(secondary_label, &lv_font_cn16, 0);
    lvgl_set_text(secondary_label, "步数");
    lv_obj_align(secondary_label, LV_ALIGN_CENTER, 18, -50);

    icon_middle_label = lvgl_create_walker_icon(root, 32, 0x63FF5A);
    lv_obj_align(icon_middle_label, LV_ALIGN_CENTER, -42, -20);
    lv_obj_align(primary_label, LV_ALIGN_CENTER, 16, -20);

    metric_icon = lvgl_create_route_icon(root, 18, 0x68D8FF);
    lv_obj_align(metric_icon, LV_ALIGN_CENTER, -80, 21);
    left_caption_label = lvgl_label(root, "DIST", &lv_font_montserrat_14, 0x93A8B8);
    lv_obj_align(left_caption_label, LV_ALIGN_CENTER, -42, 20);
    left_value_label = lvgl_label(root, "0m", &lv_font_montserrat_14, 0xFFD45A);
    lv_obj_align(left_value_label, LV_ALIGN_CENTER, -48, 40);

    metric_icon = lvgl_create_energy_icon(root, 18, 0xFFD45A);
    lv_obj_align(metric_icon, LV_ALIGN_CENTER, 20, 21);
    right_caption_label = lvgl_label(root, "KCAL", &lv_font_montserrat_14, 0x93A8B8);
    lv_obj_align(right_caption_label, LV_ALIGN_CENTER, 56, 20);
    right_value_label = lvgl_label(root, "0.0kcal", &lv_font_montserrat_14, 0xFFD45A);
    lv_obj_align(right_value_label, LV_ALIGN_CENTER, 50, 40);
  }

  progress_bar = lv_bar_create(root);
  lv_obj_set_size(progress_bar, 132, 9);
  lv_obj_align(progress_bar, LV_ALIGN_CENTER, 0, 58);
  lv_bar_set_range(progress_bar, 0, 100);
  lv_obj_set_style_bg_color(progress_bar, lv_color_hex(0x183040), 0);
  lv_obj_set_style_bg_color(progress_bar, lv_color_hex(0x1FE6A3), LV_PART_INDICATOR);
  lv_obj_set_style_radius(progress_bar, 5, 0);
  lv_obj_set_style_radius(progress_bar, 5, LV_PART_INDICATOR);

  status_label = lvgl_label(root, "--", &lv_font_montserrat_14, 0x93A8B8);
  lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -30);

  page_label = lvgl_label(root, "P-/7", &lv_font_montserrat_14, 0xFFD45A);
  lv_obj_align(page_label, LV_ALIGN_BOTTOM_MID, 0, -10);

  if (lvgl_page == GC9A01_PAGE_ENV)
  {
    env_temp_degree_dot = lv_obj_create(root);
    lv_obj_set_size(env_temp_degree_dot, 5, 5);
    lv_obj_set_style_radius(env_temp_degree_dot, 3, 0);
    lv_obj_set_style_bg_color(env_temp_degree_dot, lv_color_hex(0x68D8FF), 0);
    lv_obj_set_style_bg_opa(env_temp_degree_dot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(env_temp_degree_dot, 0, 0);
    lv_obj_set_style_pad_all(env_temp_degree_dot, 0, 0);
    lv_obj_align(env_temp_degree_dot, LV_ALIGN_CENTER, 31, -50);
    lv_obj_clear_flag(env_temp_degree_dot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(env_temp_degree_dot, LV_OBJ_FLAG_CLICKABLE);

    env_temp_unit_label = lvgl_label(root, "C", &lv_font_montserrat_24, 0x68D8FF);
    lv_obj_align(env_temp_unit_label, LV_ALIGN_CENTER, 43, -36);

    lv_obj_align(primary_label, LV_ALIGN_CENTER, 0, -36);
    lv_obj_align(secondary_label, LV_ALIGN_CENTER, 0, -4);
    lv_obj_set_size(progress_bar, 116, 6);
    lv_obj_align(progress_bar, LV_ALIGN_TOP_MID, 0, 118);
    lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -26);
    lv_obj_align(page_label, LV_ALIGN_BOTTOM_MID, 0, -7);
  }
  else if (lvgl_page == GC9A01_PAGE_MOTION)
  {
    lv_obj_set_size(progress_bar, 120, 7);
    lv_obj_align(progress_bar, LV_ALIGN_CENTER, 0, 64);
    lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -26);
    lv_obj_align(page_label, LV_ALIGN_BOTTOM_MID, 0, -6);
  }
  else if (lvgl_page == GC9A01_PAGE_STOPWATCH)
  {
    lv_obj_align(primary_label, LV_ALIGN_CENTER, 0, -18);
    lv_obj_set_style_text_font(secondary_label, &lv_font_montserrat_14, 0);
    lv_obj_align(secondary_label, LV_ALIGN_CENTER, 0, 22);
    lv_obj_set_size(progress_bar, 120, 7);
    lv_obj_align(progress_bar, LV_ALIGN_CENTER, 0, 57);
    lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -28);
    lv_obj_align(page_label, LV_ALIGN_BOTTOM_MID, 0, -8);
  }
  else if (lvgl_page == GC9A01_PAGE_WECHAT_PAY)
  {
    pay_qr_image = lv_image_create(root);
    lv_image_set_src(pay_qr_image, &wechat_pay_qr_img);
    lv_obj_align(pay_qr_image, LV_ALIGN_TOP_MID, 0, 36);
    lv_obj_clear_flag(pay_qr_image, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_add_flag(icon_left_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(icon_right_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(power_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(primary_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(secondary_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(progress_bar, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(status_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_align(page_label, LV_ALIGN_BOTTOM_MID, 0, -2);
  }

}

static void lvgl_update_sos(const HealthData_t *data, uint32_t now_ms)
{
  uint32_t phase = (now_ms / 500U) & 1U;

  (void)data;

  if (primary_label != NULL)
  {
    lv_obj_set_style_text_color(primary_label,
                                lv_color_hex((phase != 0U) ? LVGL_COLOR_PANEL_RED : 0xFFD45A),
                                0);
  }
  if (icon_left_label != NULL)
  {
    lv_obj_set_style_text_color(icon_left_label,
                                lv_color_hex((phase != 0U) ? 0xFFD45A : LVGL_COLOR_PANEL_RED),
                                0);
  }
  if (icon_right_label != NULL)
  {
    lv_obj_set_style_text_color(icon_right_label,
                                lv_color_hex((phase != 0U) ? 0xFFD45A : LVGL_COLOR_PANEL_RED),
                                0);
  }
  if (motion_label != NULL)
  {
    lv_obj_set_style_text_color(motion_label,
                                lv_color_hex((phase != 0U) ? LVGL_COLOR_PANEL_RED : 0xFFD45A),
                                0);
  }
  lvgl_set_text(page_label, "--");
}

static void lvgl_update_overview(const HealthData_t *data)
{
  char buf[48];
  uint32_t progress;

  lvgl_time_text(buf, sizeof(buf));
  lvgl_set_text(time_label, buf);

  lvgl_date_text(buf, sizeof(buf));
  lvgl_set_text(date_label, buf);

  lvgl_power_text(data, buf, sizeof(buf));
  lvgl_set_text(power_label, buf);

  (void)snprintf(buf, sizeof(buf), "%lu", (unsigned long)data->steps);
  lvgl_set_text(primary_label, buf);

  progress = (uint32_t)(((uint64_t)data->steps * 100ULL) / LVGL_STEP_GOAL);
  if (progress > 100U)
  {
    progress = 100U;
  }
  if (step_arc != NULL)
  {
    lvgl_set_arc_value(step_arc, (int32_t)progress);
  }
  lvgl_set_bar_value(progress_bar, (int32_t)progress);

  lvgl_set_text(motion_label, lvgl_motion_text(data->motion));
  if (data->motion == HEALTH_MOTION_RUNNING)
  {
    lv_obj_set_style_text_color(motion_label, lv_color_hex(LVGL_COLOR_PANEL_RED), 0);
  }
  else if (data->motion == HEALTH_MOTION_WALKING)
  {
    lv_obj_set_style_text_color(motion_label, lv_color_hex(0x1FE6A3), 0);
  }
  else if (data->motion == HEALTH_MOTION_MOVING)
  {
    lv_obj_set_style_text_color(motion_label, lv_color_hex(0x68D8FF), 0);
  }
  else
  {
    lv_obj_set_style_text_color(motion_label, lv_color_hex(0xFFD45A), 0);
  }

  if (data->heart_rate_bpm > 0)
  {
    (void)snprintf(buf, sizeof(buf), "HR%d", (int)data->heart_rate_bpm);
  }
  else
  {
    (void)snprintf(buf, sizeof(buf), "HR--");
  }
  lvgl_set_text(left_value_label, buf);

  if (data->environment_valid != 0U)
  {
    (void)snprintf(buf, sizeof(buf), "%dC", (int)data->temperature_c);
  }
  else
  {
    (void)snprintf(buf, sizeof(buf), "--");
  }
  lvgl_set_text(middle_value_label, buf);

  if (data->environment_valid != 0U)
  {
    (void)snprintf(buf, sizeof(buf), "%u%%", (unsigned int)data->humidity_percent);
  }
  else
  {
    (void)snprintf(buf, sizeof(buf), "--");
  }
  lvgl_set_text(right_value_label, buf);

  (void)snprintf(buf,
                 sizeof(buf),
                 "%c %c %c %c",
                 (data->imu_ready != 0U) ? 'I' : '-',
                 (data->max30105_ready != 0U) ? 'P' : '-',
                 (data->nfc_ready != 0U) ? 'N' : '-',
                 (data->dht11_ready != 0U) ? 'E' : '-');
  lvgl_set_text(status_label, buf);
  lvgl_set_text(page_label, "P1/7");
}

static void lvgl_update_ppg(const HealthData_t *data)
{
  char buf[48];
  uint32_t beat_phase = (HAL_GetTick() / 350U) & 1U;

  lvgl_push_ppg_sample(data);
  if (data->heart_rate_bpm > 0)
  {
    lv_obj_set_style_text_font(primary_label, &lv_font_montserrat_32, 0);
    (void)snprintf(buf, sizeof(buf), "%d BPM", (int)data->heart_rate_bpm);
  }
  else if (data->finger_present != 0U)
  {
    lv_obj_set_style_text_font(primary_label, &lv_font_cn16_extra, 0);
    (void)snprintf(buf, sizeof(buf), "测量中");
  }
  else
  {
    lv_obj_set_style_text_font(primary_label, &lv_font_cn16_extra, 0);
    (void)snprintf(buf, sizeof(buf), "未检测到手指");
  }
  lvgl_set_text(primary_label, buf);

  if (data->spo2_valid != 0U)
  {
    (void)snprintf(buf, sizeof(buf), "SpO2 %d%%", (int)data->spo2_percent);
  }
  else
  {
    (void)snprintf(buf, sizeof(buf), "SQ %u%%", (unsigned int)data->ppg_signal_quality);
  }
  lvgl_set_text(secondary_label, buf);
  if (heart_arc != NULL)
  {
    lvgl_set_arc_value(heart_arc, (data->heart_confidence > 100U) ? 100 : data->heart_confidence);
  }
  if (spo2_arc != NULL)
  {
    lvgl_set_arc_value(spo2_arc, (data->spo2_valid != 0U) ? (int32_t)data->spo2_percent : (int32_t)data->ppg_signal_quality);
  }
  if (heart_icon_label != NULL)
  {
    lv_obj_set_style_opa(heart_icon_label,
                         ((data->finger_present != 0U) && (beat_phase != 0U)) ? LV_OPA_COVER : LV_OPA_60,
                         0);
  }
  lvgl_update_bar_series(ppg_bars, ppg_bar_values, LVGL_PPG_BARS, 176, 28);
  lvgl_set_bar_value(progress_bar, data->ppg_signal_quality);
  lvgl_set_text(status_label, (data->finger_present != 0U) ? "OK PPG contact" : "Place finger");
  lvgl_set_text(page_label, "P2/7");
  lvgl_power_text(data, buf, sizeof(buf));
  lvgl_set_text(power_label, buf);
}

static void lvgl_update_motion(const HealthData_t *data)
{
  char buf[48];
  uint32_t distance_m = ((data->steps * 7UL) + 5UL) / 10UL;
  uint32_t kcal_x10 = ((distance_m * 42UL) + 50UL) / 100UL;
  uint32_t progress = (uint32_t)(((uint64_t)data->steps * 100ULL) / LVGL_STEP_GOAL);

  lvgl_push_motion_sample(data);
  if (progress > 100U)
  {
    progress = 100U;
  }
  if (step_arc != NULL)
  {
    lvgl_set_arc_value(step_arc, (int32_t)progress);
  }

  (void)snprintf(buf, sizeof(buf), "%lu", (unsigned long)data->steps);
  lvgl_set_text(primary_label, buf);

  (void)snprintf(buf, sizeof(buf), "%lum", (unsigned long)distance_m);
  lvgl_set_text(left_value_label, buf);

  (void)snprintf(buf,
                 sizeof(buf),
                 "%lu.%lukcal",
                 (unsigned long)(kcal_x10 / 10UL),
                 (unsigned long)(kcal_x10 % 10UL));
  lvgl_set_text(right_value_label, buf);

  lvgl_set_bar_value(progress_bar, (int32_t)progress);
  lvgl_update_bar_series(motion_bars, motion_bar_values, LVGL_MOTION_BARS, LVGL_MOTION_BAR_BASE_Y, LVGL_MOTION_BAR_MAX_H);
  lv_obj_set_style_text_font(status_label, &lv_font_cn16, 0);
  lvgl_set_text(status_label, lvgl_motion_text(data->motion));
  lvgl_set_text(page_label, "P3/7");
  lvgl_power_text(data, buf, sizeof(buf));
  lvgl_set_text(power_label, buf);
}

static void lvgl_update_env(const HealthData_t *data)
{
  char buf[48];

  if (data->environment_valid != 0U)
  {
    lvgl_push_env_sample(data);
    (void)snprintf(buf, sizeof(buf), "%d", (int)data->temperature_c);
    lvgl_set_text(primary_label, buf);
    if (env_temp_degree_dot != NULL)
    {
      lv_obj_clear_flag(env_temp_degree_dot, LV_OBJ_FLAG_HIDDEN);
    }
    if (env_temp_unit_label != NULL)
    {
      lv_obj_clear_flag(env_temp_unit_label, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_style_text_font(secondary_label, &lv_font_cn16_extra, 0);
    (void)snprintf(buf, sizeof(buf), "湿度 %u%%", (unsigned int)data->humidity_percent);
    lvgl_set_text(secondary_label, buf);
    lvgl_set_bar_value(progress_bar, data->humidity_percent);
    if (heart_arc != NULL)
    {
      int32_t temp_value = (int32_t)data->temperature_c;
      if (temp_value < 0)
      {
        temp_value = 0;
      }
      else if (temp_value > LVGL_ENV_TEMP_MAX_C)
      {
        temp_value = LVGL_ENV_TEMP_MAX_C;
      }
      lvgl_set_arc_value(heart_arc, (temp_value * 100) / LVGL_ENV_TEMP_MAX_C);
    }
    if (spo2_arc != NULL)
    {
      lvgl_set_arc_value(spo2_arc, data->humidity_percent);
    }
    lvgl_update_env_chart();
    (void)snprintf(buf, sizeof(buf), "T/H trend %u", (unsigned int)env_history_count);
    lvgl_set_text(status_label, buf);
  }
  else
  {
    lvgl_set_text(primary_label, "--");
    if (env_temp_degree_dot != NULL)
    {
      lv_obj_add_flag(env_temp_degree_dot, LV_OBJ_FLAG_HIDDEN);
    }
    if (env_temp_unit_label != NULL)
    {
      lv_obj_add_flag(env_temp_unit_label, LV_OBJ_FLAG_HIDDEN);
    }
    lvgl_set_text(secondary_label, "DHT11");
    lvgl_set_bar_value(progress_bar, 0);
    lvgl_set_text(status_label, "Waiting DHT11");
  }
  lvgl_set_text(page_label, "P4/7");
  lvgl_power_text(data, buf, sizeof(buf));
  lvgl_set_text(power_label, buf);
}

static void lvgl_update_nfc(const HealthData_t *data)
{
  char buf[48];

  lvgl_set_text(primary_label, (data->nfc_ready != 0U) ? "NFC" : "NFC OFF");
  lv_obj_set_style_text_font(secondary_label, &lv_font_cn16_extra, 0);
  lvgl_set_text(secondary_label, "请用手机触碰");
  if (step_arc != NULL)
  {
    lvgl_set_arc_value(step_arc, (data->nfc_ready != 0U) ? 100 : 0);
  }
  lvgl_set_bar_value(progress_bar, (data->nfc_ready != 0U) ? 100 : 0);
  lvgl_set_text(status_label, (data->nfc_ready != 0U) ? "OK Link ready" : "ST25DV offline");
  lvgl_set_text(page_label, "P5/7");
  lvgl_power_text(data, buf, sizeof(buf));
  lvgl_set_text(power_label, buf);
}

static void lvgl_update_wechat_pay(const HealthData_t *data)
{
  (void)data;
  lvgl_set_text(page_label, "P7/7");
}

static void lvgl_update_stopwatch(const HealthData_t *data, uint32_t now_ms)
{
  char buf[32];
  uint32_t elapsed = stopwatch_elapsed_ms;
  uint32_t minutes;
  uint32_t seconds;
  uint32_t centiseconds;

  if (stopwatch_running != 0U)
  {
    elapsed += now_ms - stopwatch_start_tick;
  }

  minutes = (elapsed / 60000U) % 100U;
  seconds = (elapsed / 1000U) % 60U;
  centiseconds = (elapsed / 10U) % 100U;
  (void)snprintf(buf, sizeof(buf), "%02lu:%02lu.%02lu",
                 (unsigned long)minutes,
                 (unsigned long)seconds,
                 (unsigned long)centiseconds);
  lvgl_set_text(primary_label, buf);
  lv_obj_set_style_text_font(secondary_label, &lv_font_cn16, 0);
  lvgl_set_text(secondary_label, (stopwatch_running != 0U) ? "计时中" : "已暂停");
  lvgl_set_text(status_label, "PRESS run  HOLD reset");
  lvgl_set_text(page_label, "P6/7");
  lvgl_set_bar_value(progress_bar, (int32_t)((elapsed % 1000U) / 10U));
  if (step_arc != NULL)
  {
    lvgl_set_arc_value(step_arc, (int32_t)((elapsed % 60000U) / 600U));
  }
  (void)data;
}

static lv_obj_t *lvgl_label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color)
{
  lv_obj_t *obj = lv_label_create(parent);
  lv_label_set_text(obj, text);
  lv_obj_set_style_text_font(obj, font, 0);
  lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
  return obj;
}

static lv_obj_t *lvgl_pill(lv_obj_t *parent, int32_t w, int32_t h, uint32_t bg, uint32_t border)
{
  lv_obj_t *obj = lv_obj_create(parent);
  lv_obj_set_size(obj, w, h);
  lv_obj_set_style_radius(obj, 16, 0);
  lv_obj_set_style_bg_color(obj, lv_color_hex(bg), 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(obj, lv_color_hex(border), 0);
  lv_obj_set_style_border_width(obj, 1, 0);
  lv_obj_set_style_pad_all(obj, 0, 0);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  return obj;
}

static lv_obj_t *lvgl_arc(lv_obj_t *parent, int32_t size, uint32_t main_color, uint32_t indicator_color, int32_t width)
{
  lv_obj_t *obj = lv_arc_create(parent);
  lv_obj_set_size(obj, size, size);
  lv_arc_set_range(obj, 0, 100);
  lv_arc_set_value(obj, 0);
  lv_arc_set_bg_angles(obj, 135, 45);
  lv_obj_set_style_arc_color(obj, lv_color_hex(main_color), LV_PART_MAIN);
  lv_obj_set_style_arc_color(obj, lv_color_hex(indicator_color), LV_PART_INDICATOR);
  lv_obj_set_style_arc_width(obj, width, LV_PART_MAIN);
  lv_obj_set_style_arc_width(obj, width, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_set_style_border_width(obj, 0, LV_PART_KNOB);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  return obj;
}

static lv_obj_t *lvgl_icon_box(lv_obj_t *parent, int32_t size)
{
  lv_obj_t *obj = lv_obj_create(parent);
  lv_obj_set_size(obj, size, size);
  lv_obj_set_style_radius(obj, 0, 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(obj, 0, 0);
  lv_obj_set_style_pad_all(obj, 0, 0);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  return obj;
}

static lv_obj_t *lvgl_icon_part(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius, uint32_t color)
{
  lv_obj_t *obj = lv_obj_create(parent);
  lv_obj_set_size(obj, w, h);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_style_radius(obj, radius, 0);
  lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(obj, 0, 0);
  lv_obj_set_style_pad_all(obj, 0, 0);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  return obj;
}

static lv_obj_t *lvgl_icon_line_part(lv_obj_t *parent, lv_point_precise_t *points, uint32_t point_count, int32_t size, int32_t width, uint32_t color)
{
  lv_obj_t *obj = lv_line_create(parent);
  lv_obj_set_size(obj, size, size);
  lv_obj_set_pos(obj, 0, 0);
  lv_line_set_points_mutable(obj, points, point_count);
  lv_obj_set_style_line_color(obj, lv_color_hex(color), 0);
  lv_obj_set_style_line_opa(obj, LV_OPA_COVER, 0);
  lv_obj_set_style_line_width(obj, width, 0);
  lv_obj_set_style_line_rounded(obj, true, 0);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  return obj;
}

static lv_obj_t *lvgl_icon_arc_part(lv_obj_t *parent, int32_t x, int32_t y, int32_t size, int32_t width, uint32_t color)
{
  lv_obj_t *obj = lv_arc_create(parent);
  lv_obj_set_size(obj, size, size);
  lv_obj_set_pos(obj, x, y);
  lv_arc_set_range(obj, 0, 100);
  lv_arc_set_value(obj, 100);
  lv_arc_set_bg_angles(obj, 305, 55);
  lv_obj_set_style_arc_color(obj, lv_color_hex(color), LV_PART_MAIN);
  lv_obj_set_style_arc_color(obj, lv_color_hex(color), LV_PART_INDICATOR);
  lv_obj_set_style_arc_width(obj, width, LV_PART_MAIN);
  lv_obj_set_style_arc_width(obj, width, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_set_style_border_width(obj, 0, LV_PART_KNOB);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  return obj;
}

static lv_obj_t *lvgl_create_heart_icon(lv_obj_t *parent, int32_t size, uint32_t color)
{
  lv_obj_t *box = lvgl_icon_box(parent, size);
  int32_t unit = size / 6;
  if (unit < 2)
  {
    unit = 2;
  }

  (void)lvgl_icon_part(box, unit, unit, unit * 2, unit * 2, unit, color);
  (void)lvgl_icon_part(box, unit * 3, unit, unit * 2, unit * 2, unit, color);
  (void)lvgl_icon_part(box, unit * 2, unit * 2, unit * 2, unit * 3, unit, color);
  (void)lvgl_icon_part(box, unit + 1, unit * 3, unit * 4, unit, unit / 2, color);
  return box;
}

static lv_obj_t *lvgl_create_steps_icon(lv_obj_t *parent, int32_t size, uint32_t color)
{
  lv_obj_t *box = lvgl_icon_box(parent, size);
  int32_t unit = size / 8;
  if (unit < 2)
  {
    unit = 2;
  }

  (void)lvgl_icon_part(box, unit, unit * 3, unit * 3, unit * 2, unit, color);
  (void)lvgl_icon_part(box, unit * 4, unit, unit * 3, unit * 2, unit, color);
  (void)lvgl_icon_part(box, unit * 2, unit * 5, unit, unit, unit / 2, color);
  (void)lvgl_icon_part(box, unit * 5, unit * 3, unit, unit, unit / 2, color);
  return box;
}

static lv_obj_t *lvgl_create_walker_icon(lv_obj_t *parent, int32_t size, uint32_t color)
{
  lv_obj_t *box = lvgl_icon_box(parent, size);
  int32_t line_width = size / 8;
  int32_t head = size / 5;
  if (line_width < 3)
  {
    line_width = 3;
  }
  if (head < 6)
  {
    head = 6;
  }

  walker_body_points[0].x = (size * 54) / 100;
  walker_body_points[0].y = (size * 30) / 100;
  walker_body_points[1].x = (size * 44) / 100;
  walker_body_points[1].y = (size * 52) / 100;

  walker_arm_front_points[0].x = (size * 47) / 100;
  walker_arm_front_points[0].y = (size * 39) / 100;
  walker_arm_front_points[1].x = (size * 75) / 100;
  walker_arm_front_points[1].y = (size * 35) / 100;

  walker_arm_back_points[0].x = (size * 47) / 100;
  walker_arm_back_points[0].y = (size * 40) / 100;
  walker_arm_back_points[1].x = (size * 25) / 100;
  walker_arm_back_points[1].y = (size * 49) / 100;

  walker_leg_front_points[0].x = (size * 44) / 100;
  walker_leg_front_points[0].y = (size * 52) / 100;
  walker_leg_front_points[1].x = (size * 71) / 100;
  walker_leg_front_points[1].y = (size * 75) / 100;

  walker_leg_back_points[0].x = (size * 44) / 100;
  walker_leg_back_points[0].y = (size * 52) / 100;
  walker_leg_back_points[1].x = (size * 28) / 100;
  walker_leg_back_points[1].y = (size * 82) / 100;

  walker_foot_front_points[0].x = (size * 68) / 100;
  walker_foot_front_points[0].y = (size * 75) / 100;
  walker_foot_front_points[1].x = (size * 86) / 100;
  walker_foot_front_points[1].y = (size * 75) / 100;

  walker_foot_back_points[0].x = (size * 22) / 100;
  walker_foot_back_points[0].y = (size * 82) / 100;
  walker_foot_back_points[1].x = (size * 39) / 100;
  walker_foot_back_points[1].y = (size * 82) / 100;

  (void)lvgl_icon_part(box, (size * 49) / 100, (size * 7) / 100, head, head, head / 2, color);
  (void)lvgl_icon_line_part(box, walker_body_points, 2U, size, line_width, color);
  (void)lvgl_icon_line_part(box, walker_arm_front_points, 2U, size, line_width, color);
  (void)lvgl_icon_line_part(box, walker_arm_back_points, 2U, size, line_width, color);
  (void)lvgl_icon_line_part(box, walker_leg_front_points, 2U, size, line_width, color);
  (void)lvgl_icon_line_part(box, walker_leg_back_points, 2U, size, line_width, color);
  (void)lvgl_icon_line_part(box, walker_foot_front_points, 2U, size, line_width, color);
  (void)lvgl_icon_line_part(box, walker_foot_back_points, 2U, size, line_width, color);
  return box;
}

static lv_obj_t *lvgl_create_env_icon(lv_obj_t *parent, int32_t size, uint32_t temp_color, uint32_t hum_color)
{
  lv_obj_t *box = lvgl_icon_box(parent, size);
  int32_t unit = size / 8;
  if (unit < 2)
  {
    unit = 2;
  }

  (void)lvgl_icon_part(box, unit, unit, unit * 2, unit * 5, unit, temp_color);
  (void)lvgl_icon_part(box, unit - 1, unit * 5, unit * 4, unit * 3, unit * 2, temp_color);
  (void)lvgl_icon_part(box, unit * 5, unit * 2, unit * 2, unit * 3, unit, hum_color);
  (void)lvgl_icon_part(box, unit * 4, unit * 4, unit * 4, unit * 3, unit * 2, hum_color);
  return box;
}

static lv_obj_t *lvgl_create_home_icon(lv_obj_t *parent, int32_t size, uint32_t color)
{
  lv_obj_t *box = lvgl_icon_box(parent, size);
  int32_t unit = size / 9;
  if (unit < 2)
  {
    unit = 2;
  }

  home_roof_left_points[0].x = unit;
  home_roof_left_points[0].y = unit * 4;
  home_roof_left_points[1].x = unit * 4;
  home_roof_left_points[1].y = unit;
  home_roof_right_points[0].x = unit * 4;
  home_roof_right_points[0].y = unit;
  home_roof_right_points[1].x = unit * 7;
  home_roof_right_points[1].y = unit * 4;

  (void)lvgl_icon_line_part(box, home_roof_left_points, 2U, size, unit, color);
  (void)lvgl_icon_line_part(box, home_roof_right_points, 2U, size, unit, color);
  (void)lvgl_icon_part(box, unit * 2, unit * 4, unit * 5, unit * 4, unit, color);
  (void)lvgl_icon_part(box, unit * 4, unit * 6, unit, unit * 2, 0, 0x071622);
  return box;
}

static lv_obj_t *lvgl_create_nfc_icon(lv_obj_t *parent, int32_t size, uint32_t color)
{
  lv_obj_t *box = lvgl_icon_box(parent, size);
  int32_t unit = size / 8;
  if (unit < 2)
  {
    unit = 2;
  }

  (void)lvgl_icon_part(box, unit, unit * 3, unit, unit * 2, unit / 2, color);
  (void)lvgl_icon_arc_part(box, unit, unit * 2, unit * 4, unit, color);
  (void)lvgl_icon_arc_part(box, unit, unit, unit * 6, unit, color);
  (void)lvgl_icon_arc_part(box, 0, 0, unit * 8, unit, color);
  return box;
}

static lv_obj_t *lvgl_create_power_icon(lv_obj_t *parent, int32_t size, uint32_t color)
{
  lv_obj_t *box = lvgl_icon_box(parent, size);
  lv_obj_t *frame;
  int32_t unit = size / 8;
  if (unit < 1)
  {
    unit = 1;
  }

  power_battery_icon = lvgl_icon_box(box, size);
  lv_obj_set_pos(power_battery_icon, 0, 0);
  power_usb_icon = lvgl_icon_box(box, size);
  lv_obj_set_pos(power_usb_icon, 0, 0);
  lv_obj_add_flag(power_usb_icon, LV_OBJ_FLAG_HIDDEN);

  frame = lv_obj_create(power_battery_icon);
  lv_obj_set_size(frame, unit * 6, unit * 4);
  lv_obj_set_pos(frame, unit, unit * 2);
  lv_obj_set_style_radius(frame, unit, 0);
  lv_obj_set_style_bg_opa(frame, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_color(frame, lv_color_hex(color), 0);
  lv_obj_set_style_border_width(frame, 1, 0);
  lv_obj_set_style_pad_all(frame, 0, 0);
  lv_obj_clear_flag(frame, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(frame, LV_OBJ_FLAG_CLICKABLE);

  (void)lvgl_icon_part(power_battery_icon, unit * 7, unit * 3, unit, unit * 2, unit / 2, color);
  (void)lvgl_icon_part(power_battery_icon, unit * 2, unit * 3, unit * 3, unit * 2, unit / 2, color);

  /* Compact USB trident: stem, two branches, round and square endpoints. */
  (void)lvgl_icon_part(power_usb_icon, unit * 4, unit, unit, unit * 6, unit / 2, 0x68D8FF);
  (void)lvgl_icon_part(power_usb_icon, unit * 2, unit * 3, unit * 3, unit, unit / 2, 0x68D8FF);
  (void)lvgl_icon_part(power_usb_icon, unit * 4, unit * 5, unit * 3, unit, unit / 2, 0x68D8FF);
  (void)lvgl_icon_part(power_usb_icon, unit, unit * 2, unit * 2, unit * 2, unit, 0x68D8FF);
  (void)lvgl_icon_part(power_usb_icon, unit * 6, unit * 4, unit * 2, unit * 2, 0, 0x68D8FF);
  (void)lvgl_icon_part(power_usb_icon, unit * 3, 0, unit * 3, unit * 2, unit, 0x68D8FF);
  return box;
}

static lv_obj_t *lvgl_create_warning_icon(lv_obj_t *parent, int32_t size, uint32_t color)
{
  lv_obj_t *box = lvgl_icon_box(parent, size);
  lv_obj_t *mark;
  int32_t line_width = size / 12;

  if (line_width < 2)
  {
    line_width = 2;
  }

  sos_warning_points[0].x = size / 2;
  sos_warning_points[0].y = size / 10;
  sos_warning_points[1].x = (size * 9) / 10;
  sos_warning_points[1].y = (size * 9) / 10;
  sos_warning_points[2].x = size / 10;
  sos_warning_points[2].y = (size * 9) / 10;
  sos_warning_points[3].x = size / 2;
  sos_warning_points[3].y = size / 10;

  (void)lvgl_icon_line_part(box, sos_warning_points, 4U, size, line_width, color);
  mark = lvgl_label(box, "!", &lv_font_montserrat_14, color);
  lv_obj_align(mark, LV_ALIGN_CENTER, 0, 4);
  return box;
}

static lv_obj_t *lvgl_create_route_icon(lv_obj_t *parent, int32_t size, uint32_t color)
{
  lv_obj_t *box = lvgl_icon_box(parent, size);
  int32_t unit = size / 6;

  if (unit < 2)
  {
    unit = 2;
  }

  route_icon_points[0].x = unit;
  route_icon_points[0].y = (size * 4) / 5;
  route_icon_points[1].x = (size * 2) / 5;
  route_icon_points[1].y = size / 5;
  route_icon_points[2].x = (size * 3) / 5;
  route_icon_points[2].y = (size * 3) / 5;
  route_icon_points[3].x = size - unit;
  route_icon_points[3].y = unit;

  (void)lvgl_icon_line_part(box, route_icon_points, 4U, size, 2, color);
  (void)lvgl_icon_part(box, 0, (size * 4) / 5, unit, unit, 0, color);
  (void)lvgl_icon_part(box, size - unit, 0, unit, unit, 0, color);
  return box;
}

static lv_obj_t *lvgl_create_energy_icon(lv_obj_t *parent, int32_t size, uint32_t color)
{
  lv_obj_t *box = lvgl_icon_box(parent, size);

  energy_icon_points[0].x = size / 2;
  energy_icon_points[0].y = 0;
  energy_icon_points[1].x = (size * 2) / 3;
  energy_icon_points[1].y = (size * 2) / 5;
  energy_icon_points[2].x = size / 2;
  energy_icon_points[2].y = size - 1;
  energy_icon_points[3].x = size / 3;
  energy_icon_points[3].y = (size * 2) / 5;
  energy_icon_points[4].x = size / 2;
  energy_icon_points[4].y = 0;

  (void)lvgl_icon_line_part(box, energy_icon_points, 5U, size, 2, color);
  (void)lvgl_icon_part(box, (size * 5) / 12, size / 2, size / 6, size / 4, 0, color);
  return box;
}

static lv_obj_t *lvgl_create_page_icon(lv_obj_t *parent, Gc9a01Page_t page)
{
  switch (page)
  {
    case GC9A01_PAGE_PPG:
      return lvgl_create_heart_icon(parent, 15, LVGL_COLOR_PANEL_RED);

    case GC9A01_PAGE_MOTION:
      return lvgl_create_steps_icon(parent, 15, 0xFFD45A);

    case GC9A01_PAGE_ENV:
      return lvgl_create_env_icon(parent, 15, 0x68D8FF, 0xB9FF7A);

    case GC9A01_PAGE_NFC:
      return lvgl_create_nfc_icon(parent, 15, 0x1FE6A3);

    case GC9A01_PAGE_STOPWATCH:
      return lvgl_create_energy_icon(parent, 15, 0x68D8FF);

    case GC9A01_PAGE_WECHAT_PAY:
      return lvgl_create_nfc_icon(parent, 15, 0x1FE6A3);

    case GC9A01_PAGE_OVERVIEW:
    default:
      return lvgl_create_steps_icon(parent, 15, 0x63FF5A);
  }
}

static void lvgl_start_page_transition(void)
{
  lv_anim_t anim;

  if (root == NULL)
  {
    return;
  }

  lv_anim_init(&anim);
  lv_anim_set_var(&anim, root);
  lv_anim_set_values(&anim, LV_OPA_TRANSP, LV_OPA_COVER);
  lv_anim_set_time(&anim, 160);
  lv_anim_set_exec_cb(&anim, lvgl_anim_opa_cb);
  lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
  (void)lv_anim_start(&anim);
}

static void lvgl_anim_opa_cb(void *obj, int32_t value)
{
  lv_obj_set_style_opa((lv_obj_t *)obj, (lv_opa_t)value, 0);
}

static void lvgl_set_text(lv_obj_t *obj, const char *text)
{
  if ((obj != NULL) && (text != NULL))
  {
    const char *old_text = lv_label_get_text(obj);
    if ((old_text == NULL) || (strcmp(old_text, text) != 0))
    {
      lv_label_set_text(obj, text);
    }
  }
}

static void lvgl_set_bar_value(lv_obj_t *obj, int32_t value)
{
  if ((obj != NULL) && (lv_bar_get_value(obj) != value))
  {
    lv_bar_set_value(obj, value, LV_ANIM_OFF);
  }
}

static void lvgl_set_arc_value(lv_obj_t *obj, int32_t value)
{
  if ((obj != NULL) && (lv_arc_get_value(obj) != value))
  {
    lv_arc_set_value(obj, value);
  }
}

static void lvgl_reset_widgets(void)
{
  uint32_t i;

  title_label = NULL;
  time_label = NULL;
  date_label = NULL;
  power_label = NULL;
  primary_label = NULL;
  secondary_label = NULL;
  motion_label = NULL;
  left_value_label = NULL;
  middle_value_label = NULL;
  right_value_label = NULL;
  left_caption_label = NULL;
  middle_caption_label = NULL;
  right_caption_label = NULL;
  status_label = NULL;
  progress_bar = NULL;
  page_label = NULL;
  step_arc = NULL;
  heart_arc = NULL;
  spo2_arc = NULL;
  heart_icon_label = NULL;
  icon_left_label = NULL;
  icon_middle_label = NULL;
  icon_right_label = NULL;
  power_battery_icon = NULL;
  power_usb_icon = NULL;
  env_chart = NULL;
  env_temp_line = NULL;
  env_hum_line = NULL;
  env_temp_tag = NULL;
  env_hum_tag = NULL;
  env_temp_degree_dot = NULL;
  env_temp_unit_label = NULL;
  pay_qr_image = NULL;
  self_test_mode_label = NULL;

  for (i = 0U; i < (uint32_t)GC9A01_PAGE_COUNT; i++)
  {
    menu_item_boxes[i] = NULL;
    menu_item_labels[i] = NULL;
    menu_item_icons[i] = NULL;
  }
  for (i = 0U; i < 6U; i++)
  {
    self_test_status_labels[i] = NULL;
  }
  for (i = 0U; i < LVGL_PPG_BARS; i++)
  {
    ppg_bars[i] = NULL;
  }
  for (i = 0U; i < LVGL_MOTION_BARS; i++)
  {
    motion_bars[i] = NULL;
  }
}

static void lvgl_push_ppg_sample(const HealthData_t *data)
{
  uint32_t i;
  uint32_t diff;
  uint8_t value;

  if (data->finger_present == 0U)
  {
    value = 4U;
  }
  else if (last_ppg_ir == 0U)
  {
    value = 18U;
  }
  else
  {
    diff = (data->ppg_ir > last_ppg_ir) ? (data->ppg_ir - last_ppg_ir) : (last_ppg_ir - data->ppg_ir);
    value = (uint8_t)(6U + (diff / 45U));
    if (value > 100U)
    {
      value = 100U;
    }
  }

  last_ppg_ir = data->ppg_ir;
  for (i = 0U; i < (LVGL_PPG_BARS - 1U); i++)
  {
    ppg_bar_values[i] = ppg_bar_values[i + 1U];
  }
  ppg_bar_values[LVGL_PPG_BARS - 1U] = value;
}

static void lvgl_push_motion_sample(const HealthData_t *data)
{
  uint32_t i;
  uint8_t value;

  if (data->motion == HEALTH_MOTION_RUNNING)
  {
    value = 100U;
  }
  else if (data->motion == HEALTH_MOTION_WALKING)
  {
    value = 82U;
  }
  else if (data->motion == HEALTH_MOTION_MOVING)
  {
    value = 48U;
  }
  else
  {
    value = 12U;
  }

  for (i = 0U; i < (LVGL_MOTION_BARS - 1U); i++)
  {
    motion_bar_values[i] = motion_bar_values[i + 1U];
  }
  motion_bar_values[LVGL_MOTION_BARS - 1U] = value;
}

static void lvgl_push_env_sample(const HealthData_t *data)
{
  if ((data == NULL) ||
      (data->environment_valid == 0U) ||
      (data->environment_sequence == env_last_sequence))
  {
    return;
  }

  env_last_sequence = data->environment_sequence;
  env_temp_history[env_history_index] = data->temperature_c;
  env_hum_history[env_history_index] = data->humidity_percent;
  env_history_index = (uint8_t)((env_history_index + 1U) % LVGL_ENV_HISTORY_POINTS);
  if (env_history_count < LVGL_ENV_HISTORY_POINTS)
  {
    env_history_count++;
  }
}

static void lvgl_update_bar_series(lv_obj_t **bars, const uint8_t *values, uint32_t count, int32_t base_y, int32_t max_h)
{
  uint32_t i;

  for (i = 0U; i < count; i++)
  {
    int32_t h;

    if (bars[i] == NULL)
    {
      continue;
    }

    h = 3 + (int32_t)(((uint32_t)values[i] * (uint32_t)max_h) / 100U);
    lv_obj_set_height(bars[i], h);
    lv_obj_set_y(bars[i], base_y - h);
  }
}

static void lvgl_update_env_chart(void)
{
  const int32_t chart_w = 142;
  const int32_t chart_h = 34;
  const int32_t chart_x = 10;
  const int32_t chart_y = 8;
  uint8_t oldest;

  if ((env_temp_line == NULL) || (env_hum_line == NULL))
  {
    return;
  }

  if (env_history_count == 0U)
  {
    lv_line_set_points_mutable(env_temp_line, env_temp_points, 0);
    lv_line_set_points_mutable(env_hum_line, env_hum_points, 0);
    return;
  }

  oldest = (env_history_count < LVGL_ENV_HISTORY_POINTS) ? 0U : env_history_index;
  for (uint8_t i = 0U; i < env_history_count; i++)
  {
    uint8_t idx = (uint8_t)((oldest + i) % LVGL_ENV_HISTORY_POINTS);
    int32_t x = chart_x;

    if (env_history_count > 1U)
    {
      x += (int32_t)(((uint32_t)i * (uint32_t)chart_w) / (uint32_t)(env_history_count - 1U));
    }

    env_temp_points[i].x = x;
    env_temp_points[i].y = chart_y + lvgl_map_clamped(env_temp_history[idx],
                                                      LVGL_ENV_TEMP_MIN_C,
                                                      LVGL_ENV_TEMP_MAX_C,
                                                      chart_h,
                                                      0);
    env_hum_points[i].x = x;
    env_hum_points[i].y = chart_y + lvgl_map_clamped(env_hum_history[idx], 20, 60, chart_h, 0);
  }

  lv_line_set_points_mutable(env_temp_line, env_temp_points, env_history_count);
  lv_line_set_points_mutable(env_hum_line, env_hum_points, env_history_count);
}

static void lvgl_update_power_status(const HealthData_t *data)
{
  uint32_t text_color;

  if ((data == NULL) || (power_label == NULL) || (icon_right_label == NULL))
  {
    return;
  }

  if (data->power_source == HEALTH_POWER_USB)
  {
    lvgl_set_text(power_label, "USB");
    text_color = 0x68D8FF;
    if (power_battery_icon != NULL)
    {
      lv_obj_add_flag(power_battery_icon, LV_OBJ_FLAG_HIDDEN);
    }
    if (power_usb_icon != NULL)
    {
      lv_obj_clear_flag(power_usb_icon, LV_OBJ_FLAG_HIDDEN);
    }
  }
  else
  {
    lvgl_set_text(power_label, "BAT");
    text_color = 0x7DFFB7;
    if (power_usb_icon != NULL)
    {
      lv_obj_add_flag(power_usb_icon, LV_OBJ_FLAG_HIDDEN);
    }
    if (power_battery_icon != NULL)
    {
      lv_obj_clear_flag(power_battery_icon, LV_OBJ_FLAG_HIDDEN);
    }
  }

  lv_obj_set_style_text_color(power_label, lv_color_hex(text_color), 0);
}

static int32_t lvgl_map_clamped(int32_t value, int32_t in_min, int32_t in_max, int32_t out_min, int32_t out_max)
{
  int32_t numerator;
  int32_t denominator;

  if (value < in_min)
  {
    value = in_min;
  }
  else if (value > in_max)
  {
    value = in_max;
  }

  numerator = (value - in_min) * (out_max - out_min);
  denominator = in_max - in_min;
  if (denominator == 0)
  {
    return out_min;
  }

  return out_min + (numerator / denominator);
}

static const char *lvgl_page_title(Gc9a01Page_t page)
{
  switch (page)
  {
    case GC9A01_PAGE_PPG:
      return "心率";
    case GC9A01_PAGE_MOTION:
      return "运动";
    case GC9A01_PAGE_ENV:
      return "环境";
    case GC9A01_PAGE_NFC:
      return "NFC";
    case GC9A01_PAGE_STOPWATCH:
      return "秒表";
    case GC9A01_PAGE_WECHAT_PAY:
      return "支付";
    case GC9A01_PAGE_OVERVIEW:
    default:
      return "健康主页";
  }
}

static const char *lvgl_motion_text(HealthMotionState_t motion)
{
  switch (motion)
  {
    case HEALTH_MOTION_RUNNING:
      return "跑步";
    case HEALTH_MOTION_WALKING:
      return "行走";
    case HEALTH_MOTION_MOVING:
      return "运动";
    case HEALTH_MOTION_STILL:
    default:
      return "静止";
  }
}

static void lvgl_power_text(const HealthData_t *data, char *buf, size_t len)
{
  const char *source;

  if ((data == NULL) || (buf == NULL) || (len == 0U))
  {
    return;
  }

  source = HealthData_PowerSourceString(data->power_source);
  if ((source[0] == 'U') || (source[0] == 'u'))
  {
    (void)snprintf(buf, len, "USB");
  }
  else if ((source[0] == 'B') || (source[0] == 'b'))
  {
    (void)snprintf(buf, len, "BAT");
  }
  else
  {
    (void)snprintf(buf, len, "PWR");
  }
}

static void lvgl_time_text(char *buf, size_t len)
{
  uint32_t seconds = (lvgl_compile_time_seconds() + (HAL_GetTick() / 1000U)) % 86400U;
  uint32_t hours = seconds / 3600U;
  uint32_t minutes = (seconds / 60U) % 60U;

  (void)snprintf(buf, len, "%02lu:%02lu", (unsigned long)hours, (unsigned long)minutes);
}

static void lvgl_date_text(char *buf, size_t len)
{
  uint32_t year;
  uint32_t month;
  uint32_t day;
  uint32_t elapsed_days = (lvgl_compile_time_seconds() + (HAL_GetTick() / 1000U)) / 86400U;

  lvgl_compile_date(&year, &month, &day);

  while (elapsed_days > 0U)
  {
    uint32_t days_in_month = lvgl_days_in_month(year, month);

    day++;
    if (day > days_in_month)
    {
      day = 1U;
      month++;
      if (month > 12U)
      {
        month = 1U;
        year++;
      }
    }
    elapsed_days--;
  }

  (void)snprintf(buf, len, "%04lu/%02lu/%02lu %s",
                 (unsigned long)year,
                 (unsigned long)month,
                 (unsigned long)day,
                 lvgl_weekday_name(year, month, day));
}

static const char *lvgl_weekday_name(uint32_t year, uint32_t month, uint32_t day)
{
  static const char *const names[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  uint32_t y = year;
  uint32_t m = month;
  uint32_t weekday;

  if (m < 3U)
  {
    m += 12U;
    y--;
  }

  weekday = (day + ((13U * (m + 1U)) / 5U) + (y % 100U) +
             ((y % 100U) / 4U) + ((y / 100U) / 4U) +
             (5U * (y / 100U))) % 7U;
  return names[(weekday + 6U) % 7U];
}

static uint32_t lvgl_compile_time_seconds(void)
{
  const char *time_text = __TIME__;
  uint32_t hours = ((uint32_t)(time_text[0] - '0') * 10U) + (uint32_t)(time_text[1] - '0');
  uint32_t minutes = ((uint32_t)(time_text[3] - '0') * 10U) + (uint32_t)(time_text[4] - '0');
  uint32_t seconds = ((uint32_t)(time_text[6] - '0') * 10U) + (uint32_t)(time_text[7] - '0');

  return (hours * 3600U) + (minutes * 60U) + seconds;
}

static void lvgl_compile_date(uint32_t *year, uint32_t *month, uint32_t *day)
{
  const char *date_text = __DATE__;

  *month = lvgl_month_from_text(date_text);
  *day = 0U;

  if ((date_text[4] >= '0') && (date_text[4] <= '9'))
  {
    *day = (uint32_t)(date_text[4] - '0') * 10U;
  }
  if ((date_text[5] >= '0') && (date_text[5] <= '9'))
  {
    *day += (uint32_t)(date_text[5] - '0');
  }

  *year = ((uint32_t)(date_text[7] - '0') * 1000U) +
          ((uint32_t)(date_text[8] - '0') * 100U) +
          ((uint32_t)(date_text[9] - '0') * 10U) +
          (uint32_t)(date_text[10] - '0');

  if ((*month == 0U) || (*day == 0U))
  {
    *year = 2026U;
    *month = 6U;
    *day = 7U;
  }
}

static uint32_t lvgl_month_from_text(const char *month_text)
{
  static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  uint32_t i;

  for (i = 0U; i < 12U; i++)
  {
    const char *m = &months[i * 3U];
    if ((month_text[0] == m[0]) && (month_text[1] == m[1]) && (month_text[2] == m[2]))
    {
      return i + 1U;
    }
  }

  return 0U;
}

static uint32_t lvgl_days_in_month(uint32_t year, uint32_t month)
{
  static const uint8_t days[] = {31U, 28U, 31U, 30U, 31U, 30U, 31U, 31U, 30U, 31U, 30U, 31U};

  if ((month == 2U) && (lvgl_is_leap_year(year) != 0U))
  {
    return 29U;
  }

  if ((month >= 1U) && (month <= 12U))
  {
    return days[month - 1U];
  }

  return 30U;
}

static uint8_t lvgl_is_leap_year(uint32_t year)
{
  return (((year % 4U) == 0U) && (((year % 100U) != 0U) || ((year % 400U) == 0U))) ? 1U : 0U;
}
