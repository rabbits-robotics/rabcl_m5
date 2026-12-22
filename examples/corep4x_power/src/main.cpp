// rabcl_m5 example: CoreP4X の電源の初期化
// 起動時に電源を初期化して、結果を表示する。そのあとは、microSD の検出を 1 秒ごとに表示する。
// 周辺回路の 3.3V（L3B）が入ると、M5-Bus の 3.3V（12 番）に電圧が出る。

#include <cinttypes>
#include <cstdio>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <rabcl_m5/corep4x/board_power.hpp>
#include <rabcl_m5/corep4x/pins.hpp>

namespace
{

constexpr TickType_t LOOP_PERIOD = pdMS_TO_TICKS(1000);

rabcl_m5::corep4x::BoardPower board_power;

}  // namespace

extern "C" void app_main(void)
{
  const rabcl_m5::corep4x::BoardPowerReport report = board_power.Init();

  printf("\n=== rabcl_m5 corep4x_power ===\n");
  printf("i2c bus       : err=0x%x\n", static_cast<unsigned>(report.i2c_err));
  printf(
    "io expander   : err=%d attempts=%" PRIu32 " (addr 0x%02X)\n", report.ioe1_err,
    report.ioe1_attempts, rabcl_m5::corep4x::IOE1_I2C_ADDR);
  printf(
    "  before      : mode=0x%04X output=0x%04X\n", report.ioe1_mode_before,
    report.ioe1_output_before);
  printf("L3B (3.3V)    : on at %" PRId64 " us (-1 = failed)\n", report.l3b_on_us);
  printf(
    "power ic      : err=%d (addr 0x%02X)\n", report.pm1_err, rabcl_m5::corep4x::PM1_I2C_ADDR);
  printf("init done     : %" PRId64 " us\n", report.done_us);

  while (true) {
    bool inserted = false;
    if (board_power.ReadSdDetect(&inserted)) {
      printf("microSD: %s\n", inserted ? "inserted" : "none");
    } else {
      printf("microSD: read failed\n");
    }
    vTaskDelay(LOOP_PERIOD);
  }
}
