// fake: esp_check.h（ユニットテスト用。ログは出さない。条件が外れたら、その場で戻る）
#ifndef FAKES__ESP_CHECK_H_
#define FAKES__ESP_CHECK_H_

#include "esp_err.h"

#define ESP_RETURN_ON_ERROR(x, tag, ...) \
  do { \
    const esp_err_t fake_check_err = (x); \
    if (fake_check_err != ESP_OK) { \
      (void)(tag); \
      return fake_check_err; \
    } \
  } while (0)

#define ESP_RETURN_ON_FALSE(a, err_code, tag, ...) \
  do { \
    if (!(a)) { \
      (void)(tag); \
      return err_code; \
    } \
  } while (0)

#endif  // FAKES__ESP_CHECK_H_
