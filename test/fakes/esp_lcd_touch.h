// fake: esp_lcd_touch.h（ユニットテスト用。タッチのドライバの型と設定だけ。
// 設定の並びは、本物（espressif/esp_lcd_touch 1.2.1）に合わせる）
#ifndef FAKES__ESP_LCD_TOUCH_H_
#define FAKES__ESP_LCD_TOUCH_H_

#include <cstdint>

#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_lcd_types.h"

struct esp_lcd_touch_s
{
  int unused;
};
typedef struct esp_lcd_touch_s esp_lcd_touch_t;
typedef esp_lcd_touch_t * esp_lcd_touch_handle_t;
typedef void (* esp_lcd_touch_interrupt_callback_t)(esp_lcd_touch_handle_t tp);

typedef struct
{
  uint16_t x_max;
  uint16_t y_max;
  gpio_num_t rst_gpio_num;
  gpio_num_t int_gpio_num;
  struct
  {
    unsigned int reset : 1;
    unsigned int interrupt : 1;
  } levels;
  struct
  {
    unsigned int swap_xy : 1;
    unsigned int mirror_x : 1;
    unsigned int mirror_y : 1;
  } flags;
  void (* process_coordinates)(
    esp_lcd_touch_handle_t tp, uint16_t * x, uint16_t * y, uint16_t * strength, uint8_t * point_num,
    uint8_t max_point_num);
  esp_lcd_touch_interrupt_callback_t interrupt_callback;
  void * user_data;
  void * driver_data;
} esp_lcd_touch_config_t;

#endif  // FAKES__ESP_LCD_TOUCH_H_
