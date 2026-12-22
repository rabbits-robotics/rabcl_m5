// fake: hal/spi_types.h（ユニットテスト用。ホストの番号の型だけ）
#ifndef FAKES__HAL__SPI_TYPES_H_
#define FAKES__HAL__SPI_TYPES_H_

typedef enum {
  SPI1_HOST = 0,
  SPI2_HOST = 1,
  SPI3_HOST = 2,
  SPI_HOST_MAX
} spi_host_device_t;

#endif  // FAKES__HAL__SPI_TYPES_H_
