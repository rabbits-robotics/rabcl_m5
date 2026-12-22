// fake: driver/i2c_types.h（ユニットテスト用。ポートの番号と、クロックの元の型だけ）
#ifndef FAKES__DRIVER__I2C_TYPES_H_
#define FAKES__DRIVER__I2C_TYPES_H_

typedef int i2c_port_num_t;

typedef enum {
  I2C_NUM_0 = 0,
  I2C_NUM_1,
  I2C_NUM_MAX
} i2c_port_t;

typedef enum {
  I2C_CLK_SRC_DEFAULT = 0
} i2c_clock_source_t;

#endif  // FAKES__DRIVER__I2C_TYPES_H_
