// fake: esp_lvgl_port.h（ユニットテスト用。LVGL を始める、排他、画面とタッチの登録。
// 渡された設定を fake_state が覚える。設定は、使うメンバだけ）
#ifndef FAKES__ESP_LVGL_PORT_H_
#define FAKES__ESP_LVGL_PORT_H_

#include <cstdint>

#include "esp_err.h"
#include "esp_lcd_touch.h"
#include "esp_lcd_types.h"
#include "lvgl.h"

typedef struct
{
  int task_priority;
  int task_stack;
  int task_affinity;
  int task_max_sleep_ms;
  unsigned task_stack_caps;
  int timer_period_ms;
} lvgl_port_cfg_t;

typedef struct
{
  esp_lcd_panel_handle_t panel_handle;
  uint32_t buffer_size;
  bool double_buffer;
  uint32_t hres;
  uint32_t vres;
  lv_color_format_t color_format;
  struct
  {
    unsigned int buff_dma : 1;
    unsigned int buff_spiram : 1;
    unsigned int sw_rotate : 1;
  } flags;
} lvgl_port_display_cfg_t;

typedef struct
{
  struct
  {
    unsigned int avoid_tearing : 1;
  } flags;
} lvgl_port_display_dsi_cfg_t;

typedef struct
{
  lv_display_t * disp;
  esp_lcd_touch_handle_t handle;
  struct
  {
    float x;
    float y;
  } scale;
} lvgl_port_touch_cfg_t;

esp_err_t lvgl_port_init(const lvgl_port_cfg_t * cfg);
esp_err_t lvgl_port_deinit(void);
bool lvgl_port_lock(uint32_t timeout_ms);
void lvgl_port_unlock(void);
lv_display_t * lvgl_port_add_disp_dsi(
  const lvgl_port_display_cfg_t * disp_cfg, const lvgl_port_display_dsi_cfg_t * dsi_cfg);
lv_indev_t * lvgl_port_add_touch(const lvgl_port_touch_cfg_t * touch_cfg);

#endif  // FAKES__ESP_LVGL_PORT_H_
