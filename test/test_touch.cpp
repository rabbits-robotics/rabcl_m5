#include "rabcl_m5/corep4x/touch.hpp"

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "fake_state.hpp"
#include "rabcl_m5/corep4x/board_power.hpp"
#include "rabcl_m5/corep4x/pins.hpp"

using rabcl_m5::corep4x::BoardPower;
using rabcl_m5::corep4x::IOE1_TOUCH_RST_PIN;
using rabcl_m5::corep4x::LCD_H_RES;
using rabcl_m5::corep4x::LCD_V_RES;
using rabcl_m5::corep4x::MakeTouchConfig;
using rabcl_m5::corep4x::TOUCH_I2C_ADDR;
using rabcl_m5::corep4x::TOUCH_I2C_HZ;
using rabcl_m5::corep4x::TOUCH_INT_PIN;
using rabcl_m5::corep4x::TOUCH_RESET_LOW_MS;
using rabcl_m5::corep4x::TOUCH_RESET_SETTLE_MS;
using rabcl_m5::corep4x::Touch;
using rabcl_m5::corep4x::TouchConfig;

namespace
{

using Calls = std::vector<std::string>;

class TouchTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    fake::Reset();
    config_.bus = &bus_;
    // リセットの動きを、fake の呼び出しの記録に足す（待ちとの順番を見るため）
    config_.set_reset = [this](bool asserted) {
        fake::state().calls.push_back(asserted ? "reset(1)" : "reset(0)");
        return asserted ? assert_ok_ : release_ok_;
      };
  }

  i2c_master_bus_t bus_ = {};
  TouchConfig config_;
  bool assert_ok_ = true;
  bool release_ok_ = true;
};

TEST_F(TouchTest, ConstructorDoesNotTouchHardware)
{
  Touch touch(config_);

  EXPECT_TRUE(fake::state().calls.empty());
  EXPECT_EQ(touch.handle(), nullptr);
}

TEST_F(TouchTest, DefaultConfigUsesProductValues)
{
  const TouchConfig config;

  EXPECT_EQ(config.bus, nullptr);
  EXPECT_EQ(config.i2c_addr, TOUCH_I2C_ADDR);
  EXPECT_EQ(config.i2c_hz, TOUCH_I2C_HZ);
  EXPECT_EQ(config.int_pin, TOUCH_INT_PIN);
  EXPECT_EQ(config.x_max, LCD_H_RES);
  EXPECT_EQ(config.y_max, LCD_V_RES);
  EXPECT_FALSE(config.swap_xy);
  EXPECT_TRUE(config.mirror_x);
  EXPECT_TRUE(config.mirror_y);
  EXPECT_EQ(config.reset_low_ms, TOUCH_RESET_LOW_MS);
  EXPECT_EQ(config.reset_settle_ms, TOUCH_RESET_SETTLE_MS);
  EXPECT_FALSE(config.set_reset);
}

TEST_F(TouchTest, InitResetsThenCreatesDriver)
{
  config_.reset_low_ms = 100;
  config_.reset_settle_ms = 100;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_OK);

  // LOW にして待ち、離して待ってから、I2C の口とドライバを作る（1 tick = 10 ms）
  const Calls expected = {
    "reset(1)",
    "vTaskDelay(10)",
    "reset(0)",
    "vTaskDelay(10)",
    "esp_lcd_new_panel_io_i2c",
    "esp_lcd_touch_new_i2c_cst3xx",
  };
  EXPECT_EQ(fake::state().calls, expected);
  EXPECT_NE(touch.handle(), nullptr);
  EXPECT_EQ(fake::state().panel_ios_alive, 1);
}

TEST_F(TouchTest, ResetWaitsFollowConfig)
{
  config_.reset_low_ms = 50;
  config_.reset_settle_ms = 200;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_OK);

  const Calls & calls = fake::state().calls;
  ASSERT_GE(calls.size(), 4U);
  EXPECT_EQ(calls[1], "vTaskDelay(5)");
  EXPECT_EQ(calls[3], "vTaskDelay(20)");
}

TEST_F(TouchTest, InitWithoutResetFunctionSkipsReset)
{
  config_.set_reset = nullptr;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_OK);

  EXPECT_EQ(
    fake::state().calls, (Calls{"esp_lcd_new_panel_io_i2c", "esp_lcd_touch_new_i2c_cst3xx"}));
  EXPECT_NE(touch.handle(), nullptr);
}

TEST_F(TouchTest, AssertResetFailureStopsInit)
{
  assert_ok_ = false;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_FAIL);

  EXPECT_EQ(fake::state().calls, Calls{"reset(1)"});
  EXPECT_EQ(touch.handle(), nullptr);
}

TEST_F(TouchTest, ReleaseResetFailureStopsInit)
{
  release_ok_ = false;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_FAIL);

  EXPECT_EQ(fake::state().calls, (Calls{"reset(1)", "vTaskDelay(10)", "reset(0)"}));
  EXPECT_EQ(touch.handle(), nullptr);
}

TEST_F(TouchTest, PassesI2cSettings)
{
  config_.i2c_addr = 0x5A;
  config_.i2c_hz = 100000;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_OK);

  const fake::State & s = fake::state();
  EXPECT_EQ(s.panel_io_bus, &bus_);
  EXPECT_EQ(s.panel_io_config.dev_addr, 0x5AU);
  EXPECT_EQ(s.panel_io_config.scl_speed_hz, 100000U);
  // 出荷時ファームウェアと同じ値
  EXPECT_EQ(s.panel_io_config.control_phase_bytes, 1U);
  EXPECT_EQ(s.panel_io_config.dc_bit_offset, 0U);
  EXPECT_EQ(s.panel_io_config.lcd_cmd_bits, 8);
  EXPECT_EQ(s.panel_io_config.lcd_param_bits, 8);
  EXPECT_EQ(s.panel_io_config.flags.disable_control_phase, 1U);
}

TEST_F(TouchTest, PassesTouchSettings)
{
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_OK);

  const esp_lcd_touch_config_t & touch_config = fake::state().touch_config;
  EXPECT_NE(fake::state().touch_io, nullptr);
  EXPECT_EQ(touch_config.x_max, LCD_H_RES);
  EXPECT_EQ(touch_config.y_max, LCD_V_RES);
  // リセットは自分で掛けるので、ドライバにはピンを渡さない
  EXPECT_EQ(touch_config.rst_gpio_num, GPIO_NUM_NC);
  EXPECT_EQ(touch_config.int_gpio_num, TOUCH_INT_PIN);
  EXPECT_EQ(touch_config.levels.reset, 0U);
  EXPECT_EQ(touch_config.levels.interrupt, 0U);
  EXPECT_EQ(touch_config.flags.swap_xy, 0U);
  EXPECT_EQ(touch_config.flags.mirror_x, 1U);
  EXPECT_EQ(touch_config.flags.mirror_y, 1U);
}

TEST_F(TouchTest, PassesOrientationFromConfig)
{
  config_.x_max = 320;
  config_.y_max = 240;
  config_.int_pin = GPIO_NUM_NC;
  config_.swap_xy = true;
  config_.mirror_x = false;
  config_.mirror_y = false;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_OK);

  const esp_lcd_touch_config_t & touch_config = fake::state().touch_config;
  EXPECT_EQ(touch_config.x_max, 320);
  EXPECT_EQ(touch_config.y_max, 240);
  EXPECT_EQ(touch_config.int_gpio_num, GPIO_NUM_NC);
  EXPECT_EQ(touch_config.flags.swap_xy, 1U);
  EXPECT_EQ(touch_config.flags.mirror_x, 0U);
  EXPECT_EQ(touch_config.flags.mirror_y, 0U);
}

TEST_F(TouchTest, IoFailureReturnsErrorAndAllowsRetry)
{
  fake::state().panel_io_result = ESP_ERR_NO_MEM;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_ERR_NO_MEM);
  EXPECT_EQ(fake::CountCalls("esp_lcd_touch_new_i2c_cst3xx"), 0);
  EXPECT_EQ(touch.handle(), nullptr);

  // 失敗したあとは、もう 1 度試せる
  fake::state().panel_io_result = ESP_OK;
  EXPECT_EQ(touch.Init(), ESP_OK);
  EXPECT_NE(touch.handle(), nullptr);
}

TEST_F(TouchTest, DriverFailureReleasesIo)
{
  fake::state().touch_new_result = ESP_ERR_NOT_FOUND;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_ERR_NOT_FOUND);

  EXPECT_EQ(fake::CountCalls("esp_lcd_panel_io_del"), 1);
  EXPECT_EQ(fake::state().panel_ios_alive, 0);
  EXPECT_EQ(touch.handle(), nullptr);
}

TEST_F(TouchTest, NullDriverIsTreatedAsFailure)
{
  fake::state().touch_new_returns_null = true;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_FAIL);

  EXPECT_EQ(fake::state().panel_ios_alive, 0);
  EXPECT_EQ(touch.handle(), nullptr);
}

TEST_F(TouchTest, NullBusIsRejected)
{
  config_.bus = nullptr;
  Touch touch(config_);

  EXPECT_EQ(touch.Init(), ESP_ERR_INVALID_ARG);

  EXPECT_TRUE(fake::state().calls.empty());
}

TEST_F(TouchTest, SecondInitIsRejected)
{
  Touch touch(config_);
  ASSERT_EQ(touch.Init(), ESP_OK);
  fake::state().calls.clear();

  EXPECT_EQ(touch.Init(), ESP_ERR_INVALID_STATE);

  EXPECT_TRUE(fake::state().calls.empty());
  EXPECT_NE(touch.handle(), nullptr);
}

TEST_F(TouchTest, MakeTouchConfigConnectsBoardPower)
{
  BoardPower power;
  power.Init();
  fake::state().calls.clear();

  const TouchConfig config = MakeTouchConfig(power);

  // 作るだけでは、ハードを触らない
  EXPECT_TRUE(fake::state().calls.empty());
  EXPECT_NE(config.bus, nullptr);
  EXPECT_EQ(config.bus, power.bus());
  EXPECT_EQ(config.i2c_addr, TOUCH_I2C_ADDR);
  EXPECT_EQ(config.int_pin, TOUCH_INT_PIN);
  ASSERT_TRUE(config.set_reset);

  // リセットは、IO エキスパンダのタッチのリセットのピンに出る（真で LOW、オープンドレイン）
  const uint16_t bit = static_cast<uint16_t>(1U << IOE1_TOUCH_RST_PIN);
  EXPECT_TRUE(config.set_reset(true));
  EXPECT_EQ(fake::state().ioe1_output_reg & bit, 0);
  EXPECT_NE(fake::state().ioe1_open_drain & bit, 0);
  EXPECT_TRUE(config.set_reset(false));
  EXPECT_NE(fake::state().ioe1_output_reg & bit, 0);

  fake::state().ioe1_fail = {"digitalWrite(" + std::to_string(IOE1_TOUCH_RST_PIN) + ")"};
  EXPECT_FALSE(config.set_reset(true));
}

}  // namespace
