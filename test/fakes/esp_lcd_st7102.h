// fake: esp_lcd_st7102.h（ユニットテスト用。パネルを作る関数と、その設定。渡された設定を fake_state が覚える。
// 初期化のコマンドの表は、本物の代わりの短いもの）
#ifndef FAKES__ESP_LCD_ST7102_H_
#define FAKES__ESP_LCD_ST7102_H_

#include <cstddef>
#include <cstdint>

#include "esp_err.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_types.h"

typedef struct
{
  int cmd;
  const void * data;
  size_t data_bytes;
  unsigned int delay_ms;
} st7102_lcd_init_cmd_t;

typedef struct
{
  const st7102_lcd_init_cmd_t * init_cmds;
  uint16_t init_cmds_size;
  bool init_in_command_mode;
  struct
  {
    esp_lcd_dsi_bus_handle_t dsi_bus;
    const esp_lcd_dpi_panel_config_t * dpi_config;
  } mipi_config;
} st7102_vendor_config_t;

esp_err_t esp_lcd_new_panel_st7102(
  const esp_lcd_panel_io_handle_t io, const esp_lcd_panel_dev_config_t * panel_dev_config,
  esp_lcd_panel_handle_t * ret_panel);

// 本物は static const。ここでは inline にして、テストと本体が同じ表を指すようにする
inline const st7102_lcd_init_cmd_t st7102_init_cmds[] = {
  {0x11, nullptr, 0, 120},
  {0x29, nullptr, 0, 20},
  {0x35, nullptr, 0, 0},
};

#endif  // FAKES__ESP_LCD_ST7102_H_
