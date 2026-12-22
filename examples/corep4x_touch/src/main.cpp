// rabcl_m5 example: CoreP4X のタッチ
// 電源を初期化し、タッチのリセットを掛けてドライバを作る。そのあとは、触っている間、座標を表示する。
// 2 秒ごとに、これまでに触った回数と、座標の範囲も表示する（四隅を触ると、向きと範囲が分かる）。
// 座標は、液晶のバッファの向き（左上が 0, 0）。画面は使わない。

#include <cstdio>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <esp_lcd_touch.h>

#include <rabcl_m5/corep4x/board_power.hpp>
#include <rabcl_m5/corep4x/touch.hpp>

namespace
{

constexpr TickType_t POLL_PERIOD = pdMS_TO_TICKS(50);
constexpr uint32_t SUMMARY_POLLS = 40;  // 2 秒
constexpr uint8_t MAX_POINTS = 1;

rabcl_m5::corep4x::BoardPower board_power;

}  // namespace

extern "C" void app_main(void)
{
  const rabcl_m5::corep4x::BoardPowerReport report = board_power.Init();
  printf("\n=== rabcl_m5 corep4x_touch ===\n");
  printf(
    "board power: i2c=0x%x ioe1=%d pm1=%d\n", static_cast<unsigned>(report.i2c_err),
    report.ioe1_err, report.pm1_err);

  static rabcl_m5::corep4x::Touch touch(rabcl_m5::corep4x::MakeTouchConfig(board_power));
  const esp_err_t err = touch.Init();
  printf("touch init : %s\n", esp_err_to_name(err));
  if (err != ESP_OK) {
    return;
  }
  printf("touch the screen\n");

  bool touching = false;
  uint32_t presses = 0;
  unsigned x_min = 0xFFFF;
  unsigned x_max = 0;
  unsigned y_min = 0xFFFF;
  unsigned y_max = 0;
  uint32_t polls = 0;
  while (true) {
    esp_lcd_touch_point_data_t points[MAX_POINTS] = {};
    uint8_t count = 0;
    if (esp_lcd_touch_read_data(touch.handle()) == ESP_OK &&
      esp_lcd_touch_get_data(touch.handle(), points, &count, MAX_POINTS) == ESP_OK && count > 0)
    {
      const unsigned x = points[0].x;
      const unsigned y = points[0].y;
      printf("touch: x=%u y=%u\n", x, y);
      if (!touching) {
        ++presses;
      }
      touching = true;
      x_min = x < x_min ? x : x_min;
      x_max = x > x_max ? x : x_max;
      y_min = y < y_min ? y : y_min;
      y_max = y > y_max ? y : y_max;
    } else if (touching) {
      printf("released\n");
      touching = false;
    }
    if (++polls >= SUMMARY_POLLS) {
      polls = 0;
      if (presses > 0) {
        printf("summary: presses=%lu x=%u..%u y=%u..%u\n",
          static_cast<unsigned long>(presses), x_min, x_max, y_min, y_max);
      } else {
        printf("summary: presses=0\n");
      }
    }
    vTaskDelay(POLL_PERIOD);
  }
}
