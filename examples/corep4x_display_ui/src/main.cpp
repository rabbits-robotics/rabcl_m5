// rabcl_m5 example: CoreP4X の画面の UI（LVGL）
// 電源、液晶、タッチを初期化し、LVGL を始めて、最初の画面を出す。
// 左上に「TOP LEFT」、右下に「BOTTOM RIGHT」（画面の向きが分かる）、中央に、押した回数を数えるボタンを出す。
// ボタンを押すと、回数が画面とコンソールに出る。2 秒ごとに、別のタスクから排他を取って、下の秒数を書き換える。

#include <cstdint>
#include <cstdio>

#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <lvgl.h>

#include <rabcl_m5/corep4x/board_power.hpp>
#include <rabcl_m5/corep4x/display.hpp>
#include <rabcl_m5/corep4x/display_ui.hpp>
#include <rabcl_m5/corep4x/touch.hpp>

namespace
{

constexpr TickType_t WAIT_PERIOD = pdMS_TO_TICKS(10);
constexpr TickType_t UPDATE_PERIOD = pdMS_TO_TICKS(2000);
constexpr uint32_t LOCK_TIMEOUT_MS = 100;

rabcl_m5::corep4x::BoardPower board_power;
lv_obj_t * count_label = nullptr;
lv_obj_t * uptime_label = nullptr;
int press_count = 0;

// LVGL のタスクの中で呼ばれる
void OnClicked(lv_event_t *)
{
  ++press_count;
  lv_label_set_text_fmt(count_label, "PRESSED %d", press_count);
  printf("pressed: %d\n", press_count);
}

// 最初の画面を作る。排他を取ったまま呼ばれる
void Build()
{
  lv_obj_t * screen = lv_screen_active();

  lv_obj_t * top_left = lv_label_create(screen);
  lv_label_set_text(top_left, "TOP LEFT");
  lv_obj_align(top_left, LV_ALIGN_TOP_LEFT, 16, 16);

  lv_obj_t * bottom_right = lv_label_create(screen);
  lv_label_set_text(bottom_right, "BOTTOM RIGHT");
  lv_obj_align(bottom_right, LV_ALIGN_BOTTOM_RIGHT, -16, -16);

  lv_obj_t * button = lv_button_create(screen);
  lv_obj_set_size(button, 200, 100);
  lv_obj_center(button);
  lv_obj_add_event_cb(button, OnClicked, LV_EVENT_CLICKED, nullptr);
  count_label = lv_label_create(button);
  lv_label_set_text(count_label, "PRESSED 0");
  lv_obj_center(count_label);

  uptime_label = lv_label_create(screen);
  lv_label_set_text(uptime_label, "0 s");
  lv_obj_align(uptime_label, LV_ALIGN_CENTER, 0, 90);
}

}  // namespace

extern "C" void app_main(void)
{
  const rabcl_m5::corep4x::BoardPowerReport report = board_power.Init();
  printf("\n=== rabcl_m5 corep4x_display_ui ===\n");
  printf(
    "board power: i2c=0x%x ioe1=%d pm1=%d\n", static_cast<unsigned>(report.i2c_err),
    report.ioe1_err, report.pm1_err);

  static rabcl_m5::corep4x::Display display(rabcl_m5::corep4x::MakeDisplayConfig(board_power));
  const esp_err_t display_err = display.Start();
  if (display_err != ESP_OK) {
    printf("display start: %s\n", esp_err_to_name(display_err));
    return;
  }

  // タッチが無くても、画面は出す
  static rabcl_m5::corep4x::Touch touch(rabcl_m5::corep4x::MakeTouchConfig(board_power));
  printf("touch init : %s\n", esp_err_to_name(touch.Init()));

  // 液晶の初期化のタスクが終わるのを待つ
  while (!display.status().ok && !display.status().failed) {
    vTaskDelay(WAIT_PERIOD);
  }

  rabcl_m5::corep4x::DisplayUiConfig config;
  config.panel = display.TakePanel();  // 初期化に失敗していれば nullptr で、Start が断る
  config.touch = touch.handle();
  static rabcl_m5::corep4x::DisplayUi ui;
  const esp_err_t ui_err = ui.Start(config, Build);
  printf("ui start   : %s (touch %d)\n", esp_err_to_name(ui_err), ui.touch() ? 1 : 0);
  if (ui_err != ESP_OK) {
    return;
  }

  while (true) {
    vTaskDelay(UPDATE_PERIOD);
    const int seconds = static_cast<int>(esp_timer_get_time() / 1000000);
    if (ui.Lock(LOCK_TIMEOUT_MS)) {
      lv_label_set_text_fmt(uptime_label, "%d s", seconds);
      ui.Unlock();
    }
    printf("uptime %d s, lvgl stack_free=%lu\n", seconds,
      static_cast<unsigned long>(ui.stack_free_bytes()));
  }
}
