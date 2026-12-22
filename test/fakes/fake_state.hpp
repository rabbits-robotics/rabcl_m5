// fake の内部状態とテスト用の操作。レジスタの中身、呼ばれた順番の記録、失敗の仕込み、偽の時計。
#ifndef FAKES__FAKE_STATE_HPP_
#define FAKES__FAKE_STATE_HPP_

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "M5IOE1.h"
#include "M5PM1.h"
#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_touch.h"

namespace fake
{

struct State
{
  // 呼ばれた順の記録。"i2c_new_master_bus"、"ioe1.digitalWrite(11,1)"、"pm1.wdtSet(0)"、"vTaskDelay(1)"、
  // "esp_lcd_new_panel_io_i2c"、"esp_lcd_panel_io_del"、"esp_lcd_touch_new_i2c_cst3xx" など。テストが足してもよい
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
  int panel_ios_alive = 0;                         // 作った数 − 放した数
  // タッチ。ドライバ
  esp_err_t touch_new_result = ESP_OK;             // esp_lcd_touch_new_i2c_cst3xx の戻り値
  bool touch_new_returns_null = false;             // 真なら、成功を返すのに、ドライバを渡さない
  esp_lcd_panel_io_handle_t touch_io = nullptr;    // 渡された口
  esp_lcd_touch_config_t touch_config = {};
};

State & state();
// 状態を最初に戻す。テストの始めに呼ぶ
void Reset();
// calls のうち、prefix で始まるものの数
int CountCalls(const std::string & prefix);

}  // namespace fake

#endif  // FAKES__FAKE_STATE_HPP_
