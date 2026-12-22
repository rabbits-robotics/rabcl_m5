// fake: esp_lcd_panel_vendor.h（ユニットテスト用。パネルを作るときの設定だけ。使うメンバだけ）
#ifndef FAKES__ESP_LCD_PANEL_VENDOR_H_
#define FAKES__ESP_LCD_PANEL_VENDOR_H_

#include <cstdint>

#include "esp_lcd_types.h"

typedef struct
{
  int reset_gpio_num;
  lcd_rgb_element_order_t rgb_ele_order;
  uint32_t bits_per_pixel;
  void * vendor_config;
} esp_lcd_panel_dev_config_t;

#endif  // FAKES__ESP_LCD_PANEL_VENDOR_H_
