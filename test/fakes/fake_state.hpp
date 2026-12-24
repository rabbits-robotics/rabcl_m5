// fake の内部状態とテスト用の操作。レジスタの中身、呼ばれた順番の記録、失敗の仕込み、偽の時計。
#ifndef FAKES__FAKE_STATE_HPP_
#define FAKES__FAKE_STATE_HPP_

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "M5IOE1.h"
#include "M5PM1.h"
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_st7102.h"
#include "esp_lcd_touch.h"
#include "esp_ldo_regulator.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"

namespace fake
{

// xTaskCreate に渡された値
struct TaskRecord
{
  std::string name;
  uint32_t stack_depth = 0;
  unsigned int priority = 0;
};

// esp_lcd_panel_draw_bitmap に渡された値と、そのときの様子
struct DrawRecord
{
  esp_lcd_panel_handle_t panel = nullptr;
  int x_start = 0;
  int y_start = 0;
  int x_end = 0;
  int y_end = 0;
  const void * data = nullptr;
  int mutexes_held = 0;      // 呼ばれたときに、取られていた排他の数
  uint16_t first_pixel = 0;  // 呼ばれたときの、データの最初と最後の画素（RGB565）
  uint16_t last_pixel = 0;
};

struct State
{
  // 呼ばれた順の記録。"i2c_new_master_bus"、"ioe1.digitalWrite(11,1)"、"pm1.wdtSet(0)"、"vTaskDelay(1)"、
  // "esp_lcd_new_panel_io_i2c"、"esp_lcd_panel_io_del"、"esp_lcd_touch_new_i2c_cst3xx"、"xTaskCreate"、
  // "esp_lcd_panel_disp_on_off(1)" など。テストが足してもよい
  std::vector<std::string> calls;

  // 時計 [us]。vTaskDelay で進む
  int64_t now_us = 0;

  // I2C のバス
  esp_err_t new_bus_result = ESP_OK;         // i2c_new_master_bus の戻り値
  i2c_master_bus_config_t bus_config = {};   // 最後に渡された設定

  // 排他
  bool mutex_create_fails = false;  // 真なら、xSemaphoreCreateMutex が nullptr を返す
  int mutexes_created = 0;
  int mutexes_held = 0;             // いま取られている数
  int mutexes_deleted = 0;          // vSemaphoreDelete で消された数

  // タスク
  bool task_create_fails = false;        // 真なら、xTaskCreate が失敗する
  std::vector<TaskRecord> tasks;         // 作られたタスク
  unsigned int stack_high_water = 1234;  // uxTaskGetStackHighWaterMark が返す値

  // IO エキスパンダ
  int ioe1_begin_failures = 0;                     // この回数だけ begin が失敗する。負なら、ずっと失敗する
  m5ioe1_err_t ioe1_error = M5IOE1_ERR_I2C_COMM;   // 失敗させるときに返す値
  // 失敗させる呼び出し。"digitalWrite(11)"、"pinMode(11)"、"digitalRead(12)"（かっこの中はピン）、
  // "getModeReg"、"getOutputReg"、"setPwmFrequency"、"setPwmDuty"、"setDriveMode"
  std::set<std::string> ioe1_fail;
  bool ioe1_begun = false;
  i2c_master_bus_handle_t ioe1_bus = nullptr;      // begin に渡された値
  uint8_t ioe1_addr = 0;
  uint32_t ioe1_speed = 0;
  m5ioe1_int_mode_t ioe1_int_mode = M5IOE1_INT_MODE_POLLING;
  uint16_t ioe1_mode_reg = 0;     // ビットが 1 のピンは出力
  uint16_t ioe1_output_reg = 0;   // 出力の値
  uint16_t ioe1_open_drain = 0;   // ビットが 1 のピンはオープンドレイン
  uint16_t ioe1_pullup = 0;       // ビットが 1 のピンはプルアップ付き
  uint16_t ioe1_input = 0xFFFF;   // digitalRead が返すレベル
  uint16_t pwm_frequency = 0;     // setPwmFrequency に渡された値
  uint8_t pwm_channel = 0xFF;     // setPwmDuty に渡された値
  uint8_t pwm_duty = 0;
  bool pwm_polarity = false;
  bool pwm_enable = false;
  uint8_t drive_mode_pin = 0xFF;  // setDriveMode に渡された値
  uint8_t drive_mode = 0xFF;
  // 排他が作られているのに、取らずに呼ばれた回数（ピンの読み書き、PWM、駆動の種類）
  int ioe1_unlocked_calls = 0;

  // 電源 IC
  m5pm1_err_t pm1_begin_result = M5PM1_OK;
  i2c_master_bus_handle_t pm1_bus = nullptr;  // begin に渡された値
  uint8_t pm1_addr = 0;
  uint32_t pm1_speed = 0;

  // タッチ。I2C の口
  esp_err_t panel_io_result = ESP_OK;              // esp_lcd_new_panel_io_i2c の戻り値
  i2c_master_bus_handle_t panel_io_bus = nullptr;  // 渡されたバス
  esp_lcd_panel_io_i2c_config_t panel_io_config = {};
  int panel_ios_alive = 0;                         // 作った数 − 放した数（I2C の口と、DSI のコマンドの口）
  // タッチ。ドライバ
  esp_err_t touch_new_result = ESP_OK;             // esp_lcd_touch_new_i2c_cst3xx の戻り値
  bool touch_new_returns_null = false;             // 真なら、成功を返すのに、ドライバを渡さない
  esp_lcd_panel_io_handle_t touch_io = nullptr;    // 渡された口
  esp_lcd_touch_config_t touch_config = {};

  // 液晶。失敗させる関数の名前（"esp_lcd_new_dsi_bus" など。calls に入る名前から、かっこを除いたもの）と、返す値
  std::map<std::string, esp_err_t> lcd_fail;
  // チップの中の LDO
  esp_ldo_channel_config_t ldo_config = {};
  int ldos_alive = 0;
  // DSI のバスと、コマンドの口
  esp_lcd_dsi_bus_config_t dsi_bus_config = {};
  int dsi_buses_alive = 0;
  esp_lcd_dsi_bus_handle_t dsi_bus = nullptr;      // 作って返したバス
  esp_lcd_dsi_bus_handle_t dbi_bus = nullptr;      // esp_lcd_new_panel_io_dbi に渡されたバス
  esp_lcd_dbi_io_config_t dbi_io_config = {};
  esp_lcd_panel_io_handle_t dbi_io = nullptr;      // 作って返した口
  // パネル。設定は、呼ばれたときに写す（渡されるポインタは、呼んだ関数のローカルを指す）
  esp_lcd_panel_io_handle_t st7102_io = nullptr;   // esp_lcd_new_panel_st7102 に渡された口
  esp_lcd_panel_dev_config_t st7102_dev_config = {};
  st7102_vendor_config_t st7102_vendor_config = {};
  esp_lcd_dpi_panel_config_t st7102_dpi_config = {};
  int panels_alive = 0;
  esp_lcd_panel_handle_t panel = nullptr;          // 作って返したパネル
  bool panel_on = false;                           // esp_lcd_panel_disp_on_off に渡された値
  uint32_t frame_buffer_count = 0;                 // esp_lcd_dpi_panel_get_frame_buffer に渡された数
  std::vector<uint8_t> frame_buffer;               // 画面のバッファ。取られたときに確保する
  std::vector<DrawRecord> draws;

  // LVGL（esp_lvgl_port）
  esp_err_t lvgl_init_result = ESP_OK;             // lvgl_port_init の戻り値
  bool lvgl_lock_fails = false;                    // 真なら、lvgl_port_lock が取れない
  bool lvgl_add_display_fails = false;             // 真なら、画面の登録が nullptr を返す
  bool lvgl_add_touch_fails = false;               // 真なら、タッチの登録が nullptr を返す
  bool lvgl_running = false;                       // 始まっていて、止められていない
  int lvgl_lock_depth = 0;                         // いま取られている数
  lvgl_port_cfg_t lvgl_port_config = {};
  lvgl_port_display_cfg_t lvgl_display_config = {};
  lvgl_port_display_dsi_cfg_t lvgl_dsi_config = {};
  lvgl_port_touch_cfg_t lvgl_touch_config = {};
  lv_display_t * lvgl_display = nullptr;           // 登録して返した画面
  lv_display_t * rotated_display = nullptr;        // lv_display_set_rotation に渡された値
  lv_display_rotation_t rotation = LV_DISPLAY_ROTATION_0;
  bool lvgl_task_missing = false;                  // 真なら、LVGL のタスクが見つからない
  unsigned int lvgl_stack_high_water = 5678;       // LVGL のタスクのスタックの、最小の空き
};

State & state();
// 状態を最初に戻す。テストの始めに呼ぶ
void Reset();
// xTaskCreate で作られて、まだ走っていないタスクを、作られた順に最後まで走らせる
void RunTasks();
// calls のうち、prefix で始まるものの数
int CountCalls(const std::string & prefix);

}  // namespace fake

#endif  // FAKES__FAKE_STATE_HPP_
