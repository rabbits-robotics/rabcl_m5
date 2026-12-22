// fake: esp_lcd_types.h（ユニットテスト用。口とパネルの型だけ）
#ifndef FAKES__ESP_LCD_TYPES_H_
#define FAKES__ESP_LCD_TYPES_H_

struct esp_lcd_panel_io_t
{
  int unused;
};
typedef struct esp_lcd_panel_io_t * esp_lcd_panel_io_handle_t;

struct esp_lcd_panel_t
{
  int unused;
};
typedef struct esp_lcd_panel_t * esp_lcd_panel_handle_t;

#endif  // FAKES__ESP_LCD_TYPES_H_
