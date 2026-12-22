// rabcl_m5 example: CoreP4X の液晶
// 電源を初期化し、液晶の初期化のタスクを始める。初期化が終わったら、4 つの色に分けた絵を 1 回描き、
// そのあとは 1 秒ごとに、画面全体を赤、緑、青、白、黒の順に塗る。
// 4 つの色の絵は、バッファの並びで、左上が赤、右上が緑、左下が青、右下が白（液晶のバッファの向きが分かる）。
// 起動の絵は使わない（バックライトが入った直後は黒）。

#include <cstddef>
#include <cstdint>
#include <cstdio>

#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <rabcl_m5/corep4x/board_power.hpp>
#include <rabcl_m5/corep4x/display.hpp>
#include <rabcl_m5/corep4x/pins.hpp>

namespace
{

constexpr uint16_t RED = 0xF800;
constexpr uint16_t GREEN = 0x07E0;
constexpr uint16_t BLUE = 0x001F;
constexpr uint16_t WHITE = 0xFFFF;
constexpr uint16_t BLACK = 0x0000;

constexpr TickType_t WAIT_PERIOD = pdMS_TO_TICKS(10);
constexpr TickType_t QUADRANTS_PERIOD = pdMS_TO_TICKS(3000);
constexpr TickType_t FILL_PERIOD = pdMS_TO_TICKS(1000);

struct NamedColor
{
  const char * name;
  uint16_t rgb565;
};

constexpr NamedColor COLORS[] = {
  {"red", RED}, {"green", GREEN}, {"blue", BLUE}, {"white", WHITE}, {"black", BLACK},
};

rabcl_m5::corep4x::BoardPower board_power;

// 4 つの色に分けた絵を、PSRAM に作る。作れなければ nullptr
uint8_t * MakeQuadrants()
{
  const size_t width = rabcl_m5::corep4x::LCD_H_RES;
  const size_t height = rabcl_m5::corep4x::LCD_V_RES;
  uint16_t * pixels = static_cast<uint16_t *>(
    heap_caps_malloc(width * height * sizeof(uint16_t), MALLOC_CAP_SPIRAM));
  if (pixels == nullptr) {
    return nullptr;
  }
  for (size_t y = 0; y < height; ++y) {
    for (size_t x = 0; x < width; ++x) {
      const bool left = x < width / 2;
      const bool top = y < height / 2;
      pixels[y * width + x] = top ? (left ? RED : GREEN) : (left ? BLUE : WHITE);
    }
  }
  return reinterpret_cast<uint8_t *>(pixels);
}

}  // namespace

extern "C" void app_main(void)
{
  const rabcl_m5::corep4x::BoardPowerReport report = board_power.Init();
  printf("\n=== rabcl_m5 corep4x_display ===\n");
  printf(
    "board power: i2c=0x%x ioe1=%d pm1=%d\n", static_cast<unsigned>(report.i2c_err),
    report.ioe1_err, report.pm1_err);

  static rabcl_m5::corep4x::Display display(rabcl_m5::corep4x::MakeDisplayConfig(board_power));
  const int64_t start_us = esp_timer_get_time();
  const esp_err_t err = display.Start();
  printf("display start: %s\n", esp_err_to_name(err));
  if (err != ESP_OK) {
    return;
  }

  // 初期化のタスクが終わるのを待つ
  rabcl_m5::corep4x::DisplayStatus status = display.status();
  while (!status.ok && !status.failed) {
    vTaskDelay(WAIT_PERIOD);
    status = display.status();
  }
  vTaskDelay(WAIT_PERIOD);  // スタックの空きが入るのを待つ
  status = display.status();
  printf(
    "display: ok=%d failed=%d shown_ms=%lld init_ms=%lld stack_free=%lu\n", status.ok ? 1 : 0,
    status.failed ? 1 : 0, static_cast<long long>(status.shown_us / 1000),
    static_cast<long long>((status.shown_us - start_us) / 1000),
    static_cast<unsigned long>(status.stack_free_bytes));
  if (!status.ok) {
    return;
  }

  uint8_t * quadrants = MakeQuadrants();
  if (quadrants != nullptr) {
    printf("draw quadrants: %s\n", esp_err_to_name(display.Draw(quadrants)));
    heap_caps_free(quadrants);
    vTaskDelay(QUADRANTS_PERIOD);
  } else {
    printf("draw quadrants: no memory\n");
  }

  while (true) {
    for (const NamedColor & color : COLORS) {
      printf("fill %s: %s\n", color.name, esp_err_to_name(display.Fill(color.rgb565)));
      vTaskDelay(FILL_PERIOD);
    }
  }
}
