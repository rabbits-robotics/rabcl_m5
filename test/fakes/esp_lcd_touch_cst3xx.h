// fake: esp_lcd_touch_cst3xx.h（ユニットテスト用。ドライバを作る関数だけ。渡された設定を fake_state が覚える）
#ifndef FAKES__ESP_LCD_TOUCH_CST3XX_H_
#define FAKES__ESP_LCD_TOUCH_CST3XX_H_

#include "esp_lcd_touch.h"

esp_err_t esp_lcd_touch_new_i2c_cst3xx(
  const esp_lcd_panel_io_handle_t io, const esp_lcd_touch_config_t * config,
  esp_lcd_touch_handle_t * out_touch);

#endif  // FAKES__ESP_LCD_TOUCH_CST3XX_H_
