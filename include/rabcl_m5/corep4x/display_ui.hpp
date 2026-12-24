// CoreP4X の画面の UI を動かす土台。LVGL を始めて、液晶（MIPI DSI のパネル）とタッチにつなぐ
//
// ボタンやページは持たない。何を出すかは、使う側が Start() の build の中で LVGL の部品を作って決める。
// 液晶とタッチの初期化は、Display と Touch が行う。ここでは、できたパネルとドライバを受け取る。
// LVGL のタスクは esp_lvgl_port が作る。画面は 180° 回す（CoreP4X は、バッファを 180° 回した向きに出る）。
// 描画のバッファは、画面 1 枚ぶんを 2 枚、PSRAM に確保する。
// LVGL の関数は、LVGL のタスクの中（部品の出来事、LVGL のタイマー）か、Lock() を取った中からだけ呼ぶこと。
#ifndef RABCL_M5__COREP4X__DISPLAY_UI_HPP_
#define RABCL_M5__COREP4X__DISPLAY_UI_HPP_

#include <cstdint>
#include <functional>

#include <esp_err.h>
#include <esp_lcd_types.h>

#include <esp_lcd_touch.h>
#include <lvgl.h>

#include "rabcl_m5/corep4x/pins.hpp"

namespace rabcl_m5
{
namespace corep4x
{

// 大きさの既定の値は、製品のピンの表のもの
struct DisplayUiConfig
{
  esp_lcd_panel_handle_t panel = nullptr;   // Display::TakePanel() で受け取ったもの
  esp_lcd_touch_handle_t touch = nullptr;   // Touch::handle()。nullptr なら、タッチなし
  uint16_t h_res = LCD_H_RES;
  uint16_t v_res = LCD_V_RES;
  int task_priority = 1;        // 制御と音より上にしない
  int task_core = 1;
  uint32_t task_stack = 16384;
};

class DisplayUi
{
public:
  // LVGL を始め、画面とタッチを登録して、180° 回す。
  // build は、LVGL が最初の画面を描く前に、排他を取ったまま呼ぶ（最初の画面を作る。空でもよい）。
  // 失敗したら、始めたものを片付けて、エラーを返す。2 回目は ESP_ERR_INVALID_STATE
  esp_err_t Start(const DisplayUiConfig & config, const std::function<void()> & build);

  // LVGL の排他。timeout_ms が 0 なら、取れるまで待つ
  bool Lock(uint32_t timeout_ms);
  void Unlock();

  bool started() const;
  bool touch() const;                  // タッチを登録できた
  uint32_t stack_free_bytes() const;   // LVGL のタスクのスタックの、最小の空き。始める前は 0

private:
  bool started_ = false;
  lv_display_t * display_ = nullptr;
  lv_indev_t * indev_ = nullptr;
};

}  // namespace corep4x
}  // namespace rabcl_m5

#endif  // RABCL_M5__COREP4X__DISPLAY_UI_HPP_
