// fake: esp_lcd_mipi_dsi.h（ユニットテスト用。DSI のバス、コマンドの口、DPI のパネルの設定と、画面のバッファを取る関数。
// 渡された設定を fake_state が覚える。設定は、使うメンバだけ）
#ifndef FAKES__ESP_LCD_MIPI_DSI_H_
#define FAKES__ESP_LCD_MIPI_DSI_H_

#include <cstdint>

#include "esp_err.h"
#include "esp_lcd_types.h"

typedef struct esp_lcd_dsi_bus_t * esp_lcd_dsi_bus_handle_t;

// 0 を、設定していないことの印にする
typedef enum
{
  MIPI_DSI_DPI_CLK_SRC_UNSET = 0,
  MIPI_DSI_DPI_CLK_SRC_DEFAULT,
} mipi_dsi_dpi_clock_source_t;

typedef struct
{
  int bus_id;
  uint8_t num_data_lanes;
  float lane_bit_rate_mbps;
} esp_lcd_dsi_bus_config_t;

typedef struct
{
  uint8_t virtual_channel;
  int lcd_cmd_bits;
  int lcd_param_bits;
} esp_lcd_dbi_io_config_t;

typedef struct
{
  uint32_t h_size;
  uint32_t v_size;
  uint32_t hsync_pulse_width;
  uint32_t hsync_back_porch;
  uint32_t hsync_front_porch;
  uint32_t vsync_pulse_width;
  uint32_t vsync_back_porch;
  uint32_t vsync_front_porch;
} esp_lcd_video_timing_t;

typedef struct
{
  uint8_t virtual_channel;
  mipi_dsi_dpi_clock_source_t dpi_clk_src;
  float dpi_clock_freq_mhz;
  lcd_color_format_t in_color_format;
  lcd_color_format_t out_color_format;
  uint8_t num_fbs;
  esp_lcd_video_timing_t video_timing;
} esp_lcd_dpi_panel_config_t;

esp_err_t esp_lcd_new_dsi_bus(
  const esp_lcd_dsi_bus_config_t * bus_config, esp_lcd_dsi_bus_handle_t * ret_bus);
esp_err_t esp_lcd_del_dsi_bus(esp_lcd_dsi_bus_handle_t bus);
esp_err_t esp_lcd_new_panel_io_dbi(
  esp_lcd_dsi_bus_handle_t bus, const esp_lcd_dbi_io_config_t * io_config,
  esp_lcd_panel_io_handle_t * ret_io);
// 画面のバッファは、fake_state が持つ（パネルに渡された大きさ × 2 バイト）
esp_err_t esp_lcd_dpi_panel_get_frame_buffer(
  esp_lcd_panel_handle_t dpi_panel, uint32_t fb_num, void ** fb0, ...);

#endif  // FAKES__ESP_LCD_MIPI_DSI_H_
