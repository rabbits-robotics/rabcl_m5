// fake: esp_lcd_types.h（ユニットテスト用。口とパネルの型と、色の形式だけ）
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

// 0 を、設定していないことの印にする（テストが、設定されたことを見分けられるように）
typedef enum
{
  LCD_COLOR_FMT_UNSET = 0,
  LCD_COLOR_FMT_RGB565,
  LCD_COLOR_FMT_RGB888,
} lcd_color_format_t;

typedef enum
{
  LCD_RGB_ELEMENT_ORDER_RGB = 0,
  LCD_RGB_ELEMENT_ORDER_BGR,
} lcd_rgb_element_order_t;

#endif  // FAKES__ESP_LCD_TYPES_H_
