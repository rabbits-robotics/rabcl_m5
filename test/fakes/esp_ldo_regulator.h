// fake: esp_ldo_regulator.h（ユニットテスト用。チップの中の LDO を取る、放す、だけ。渡された設定を fake_state が覚える）
#ifndef FAKES__ESP_LDO_REGULATOR_H_
#define FAKES__ESP_LDO_REGULATOR_H_

#include "esp_err.h"

typedef struct ldo_regulator_channel_t * esp_ldo_channel_handle_t;

typedef struct
{
  int chan_id;
  int voltage_mv;
} esp_ldo_channel_config_t;

esp_err_t esp_ldo_acquire_channel(
  const esp_ldo_channel_config_t * config, esp_ldo_channel_handle_t * out_handle);
esp_err_t esp_ldo_release_channel(esp_ldo_channel_handle_t chan);

#endif  // FAKES__ESP_LDO_REGULATOR_H_
