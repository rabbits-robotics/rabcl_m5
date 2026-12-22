// fake: esp_lcd_panel_ops.h（ユニットテスト用。パネルの操作。呼ばれたことと、描画の引数を fake_state が覚える）
#ifndef FAKES__ESP_LCD_PANEL_OPS_H_
#define FAKES__ESP_LCD_PANEL_OPS_H_

#include "esp_err.h"
#include "esp_lcd_types.h"

esp_err_t esp_lcd_panel_reset(esp_lcd_panel_handle_t panel);
esp_err_t esp_lcd_panel_init(esp_lcd_panel_handle_t panel);
esp_err_t esp_lcd_panel_del(esp_lcd_panel_handle_t panel);
esp_err_t esp_lcd_panel_draw_bitmap(
  esp_lcd_panel_handle_t panel, int x_start, int y_start, int x_end, int y_end,
  const void * color_data);
esp_err_t esp_lcd_panel_disp_on_off(esp_lcd_panel_handle_t panel, bool on_off);

#endif  // FAKES__ESP_LCD_PANEL_OPS_H_
