// CoreP4X のタッチ（CST3xx、I2C）のリセットと、ドライバを作ること
//
// リセットの線は IO エキスパンダの先にあるので、動かし方は関数で受け取る（MakeTouchConfig が BoardPower につなぐ）。
// 失敗したら、作ったものを放して、エラーを返す。止まらない（タッチなしで続けるかは、呼ぶ側が決める）。
#ifndef RABCL_M5__COREP4X__TOUCH_HPP_
#define RABCL_M5__COREP4X__TOUCH_HPP_

#include <cstdint>
#include <functional>

#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <esp_err.h>
#include <esp_lcd_types.h>

#include <esp_lcd_touch.h>

#include "rabcl_m5/corep4x/board_power.hpp"
#include "rabcl_m5/corep4x/pins.hpp"

namespace rabcl_m5
{
namespace corep4x
{

// 既定の値は、製品のピンの表のもの。向きは、液晶のバッファの向きに合わせてある
struct TouchConfig
{
  i2c_master_bus_handle_t bus = nullptr;
  uint8_t i2c_addr = TOUCH_I2C_ADDR;
  uint32_t i2c_hz = TOUCH_I2C_HZ;
  gpio_num_t int_pin = TOUCH_INT_PIN;   // 割り込み。LOW で有効
  uint16_t x_max = LCD_H_RES;
  uint16_t y_max = LCD_V_RES;
  bool swap_xy = false;
  bool mirror_x = true;
  bool mirror_y = true;
  uint32_t reset_low_ms = TOUCH_RESET_LOW_MS;        // リセットを LOW にしておく時間
  uint32_t reset_settle_ms = TOUCH_RESET_SETTLE_MS;  // リセットを離してから、読み書きを始めるまでの時間

  // 真でリセットを掛ける。成功なら true。空なら、リセットを掛けない
  std::function<bool(bool asserted)> set_reset;
};

// 既定の値に、power の I2C のバスとタッチのリセットをつないだ設定を返す。
// power.Init() のあとに呼ぶ。power は、Touch より長く生きていること
TouchConfig MakeTouchConfig(BoardPower & power);

// コンストラクタはハードを触らない
class Touch
{
public:
  explicit Touch(const TouchConfig & config);

  // リセットを掛けて、ドライバを作る。待ちがあるので、タスクから呼ぶ。2 回目は ESP_ERR_INVALID_STATE
  esp_err_t Init();

  // ドライバ。Init が成功していなければ nullptr
  esp_lcd_touch_handle_t handle() const;

private:
  TouchConfig config_;
  esp_lcd_panel_io_handle_t io_ = nullptr;
  esp_lcd_touch_handle_t handle_ = nullptr;
};

}  // namespace corep4x
}  // namespace rabcl_m5

#endif  // RABCL_M5__COREP4X__TOUCH_HPP_
