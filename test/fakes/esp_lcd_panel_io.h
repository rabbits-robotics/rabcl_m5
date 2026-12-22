// fake: esp_lcd_panel_io.h（ユニットテスト用。I2C の口を作る、放す、だけ。渡された設定を fake_state が覚える）
#ifndef FAKES__ESP_LCD_PANEL_IO_H_
#define FAKES__ESP_LCD_PANEL_IO_H_

#include <cstddef>
#include <cstdint>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_lcd_types.h"

typedef struct
{
  uint32_t dev_addr;
  void * on_color_trans_done;
  void * user_ctx;
  size_t control_phase_bytes;
  unsigned int dc_bit_offset;
  int lcd_cmd_bits;
  int lcd_param_bits;
  struct
  {
    unsigned int dc_low_on_data : 1;
    unsigned int disable_control_phase : 1;
  } flags;
  uint32_t scl_speed_hz;
  int transaction_timeout_ms;
} esp_lcd_panel_io_i2c_config_t;

esp_err_t esp_lcd_new_panel_io_i2c(
  i2c_master_bus_handle_t bus, const esp_lcd_panel_io_i2c_config_t * io_config,
  esp_lcd_panel_io_handle_t * ret_io);
esp_err_t esp_lcd_panel_io_del(esp_lcd_panel_io_handle_t io);

#endif  // FAKES__ESP_LCD_PANEL_IO_H_
