// fake: M5PM1.h（ユニットテスト用。電源 IC のライブラリの、使っている関数だけ。
// 関数の形と値は、本物（M5PM1 1.0.7）に合わせる。呼ばれたことは fake_state に記録する）
#ifndef FAKES__M5PM1_H_
#define FAKES__M5PM1_H_

#include <cstdint>

#include "driver/i2c_master.h"

typedef enum {
  M5PM1_OK = 0,
  M5PM1_FAIL = -1,
  M5PM1_ERR_I2C_CONFIG = -2,
  M5PM1_ERR_RULE_VIOLATION = -3,
  M5PM1_ERR_INVALID_ARG = -4,
  M5PM1_ERR_TIMEOUT = -5,
  M5PM1_ERR_NOT_SUPPORTED = -6,
  M5PM1_ERR_I2C_COMM = -7,
  M5PM1_ERR_NOT_INIT = -8,
  M5PM1_ERR_INTERNAL = -9,
  M5PM1_ERR_VERIFY_FAILED = -10,
} m5pm1_err_t;

#define M5PM1_DEFAULT_ADDR 0x6E
#define M5PM1_I2C_FREQ_100K 100000

class M5PM1
{
public:
  m5pm1_err_t begin(
    i2c_master_bus_handle_t bus, uint8_t addr = M5PM1_DEFAULT_ADDR, uint32_t speed = M5PM1_I2C_FREQ_100K);
  m5pm1_err_t wdtSet(uint8_t timeout_sec);
};

#endif  // FAKES__M5PM1_H_
