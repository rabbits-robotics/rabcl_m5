// fake: M5IOE1.h（ユニットテスト用。IO エキスパンダのライブラリの、使っている関数だけ。
// 関数の形と値は、本物（M5IOE1 1.0.9）に合わせる。レジスタの中身は fake_state が覚える）
#ifndef FAKES__M5IOE1_H_
#define FAKES__M5IOE1_H_

#include <cstdint>

#include "driver/i2c_master.h"

typedef enum {
  M5IOE1_PIN_NC = -1,
  M5IOE1_PIN_1 = 0,
  M5IOE1_PIN_2 = 1,
  M5IOE1_PIN_3 = 2,
  M5IOE1_PIN_4 = 3,
  M5IOE1_PIN_5 = 4,
  M5IOE1_PIN_6 = 5,
  M5IOE1_PIN_7 = 6,
  M5IOE1_PIN_8 = 7,
  M5IOE1_PIN_9 = 8,
  M5IOE1_PIN_10 = 9,
  M5IOE1_PIN_11 = 10,
  M5IOE1_PIN_12 = 11,
  M5IOE1_PIN_13 = 12,
  M5IOE1_PIN_14 = 13
} m5ioe1_pin_t;

typedef enum {
  M5IOE1_OK = 0,
  M5IOE1_FAIL = -1,
  M5IOE1_ERR_I2C_CONFIG = -2,
  M5IOE1_ERR_RULE_VIOLATION = -3,
  M5IOE1_ERR_INVALID_ARG = -4,
  M5IOE1_ERR_TIMEOUT = -5,
  M5IOE1_ERR_NOT_SUPPORTED = -6,
  M5IOE1_ERR_I2C_COMM = -7,
  M5IOE1_ERR_NOT_INIT = -8,
  M5IOE1_ERR_INTERNAL = -9,
} m5ioe1_err_t;

typedef enum {
  M5IOE1_INT_MODE_DISABLED = 0,
  M5IOE1_INT_MODE_POLLING,
  M5IOE1_INT_MODE_HARDWARE
} m5ioe1_int_mode_t;

#define M5IOE1_DEFAULT_ADDR 0x6F
#define M5IOE1_I2C_FREQ_100K 100000
#define M5IOE1_PWM_CH1 0
#define M5IOE1_DRIVE_PUSHPULL 0x00

#define LOW 0x0
#define HIGH 0x1
#define INPUT 0x01
#define OUTPUT 0x03
#define INPUT_PULLUP 0x05
#define OUTPUT_OPEN_DRAIN 0x13

class M5IOE1
{
public:
  m5ioe1_err_t begin(
    i2c_master_bus_handle_t bus, uint8_t addr = M5IOE1_DEFAULT_ADDR,
    uint32_t speed = M5IOE1_I2C_FREQ_100K, m5ioe1_int_mode_t intMode = M5IOE1_INT_MODE_POLLING);
  void pinModeWithRes(uint8_t pin, uint8_t mode, m5ioe1_err_t * err);
  void digitalWriteWithRes(uint8_t pin, uint8_t value, m5ioe1_err_t * err);
  int digitalReadWithRes(uint8_t pin, m5ioe1_err_t * err);
  m5ioe1_err_t setDriveMode(uint8_t pin, uint8_t driveMode);
  m5ioe1_err_t setPwmFrequency(uint16_t frequency);
  m5ioe1_err_t setPwmDuty(uint8_t channel, uint8_t duty, bool polarity = false, bool enable = true);
  m5ioe1_err_t getModeReg(uint16_t * reg);
  m5ioe1_err_t getOutputReg(uint16_t * reg);
};

#endif  // FAKES__M5IOE1_H_
