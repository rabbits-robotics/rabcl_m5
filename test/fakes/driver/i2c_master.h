// fake: driver/i2c_master.h（ユニットテスト用。バスを作る関数だけ。渡された設定を覚える）
#ifndef FAKES__DRIVER__I2C_MASTER_H_
#define FAKES__DRIVER__I2C_MASTER_H_

#include <cstdint>

#include "driver/gpio.h"
#include "driver/i2c_types.h"
#include "esp_err.h"

struct i2c_master_bus_t
{
  int unused;
};
typedef struct i2c_master_bus_t * i2c_master_bus_handle_t;

typedef struct
{
  i2c_port_num_t i2c_port;
  gpio_num_t sda_io_num;
  gpio_num_t scl_io_num;
  i2c_clock_source_t clk_source;
  uint8_t glitch_ignore_cnt;
  struct
  {
    uint32_t enable_internal_pullup : 1;
  } flags;
} i2c_master_bus_config_t;

esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t * config, i2c_master_bus_handle_t * bus);

#endif  // FAKES__DRIVER__I2C_MASTER_H_
