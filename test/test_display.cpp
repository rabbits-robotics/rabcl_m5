#include "rabcl_m5/corep4x/display.hpp"

#include <cstring>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "fake_state.hpp"
#include "rabcl_m5/corep4x/board_power.hpp"
#include "rabcl_m5/corep4x/pins.hpp"

using rabcl_m5::corep4x::BoardPower;
using rabcl_m5::corep4x::Display;
using rabcl_m5::corep4x::DisplayConfig;
using rabcl_m5::corep4x::DisplayStatus;
using rabcl_m5::corep4x::IOE1_LCD_BL_PWM_CH;
using rabcl_m5::corep4x::IOE1_LCD_PWR_EN_PIN;
using rabcl_m5::corep4x::IOE1_LCD_RST_PIN;
using rabcl_m5::corep4x::LCD_DEFAULT_BACKLIGHT_PERCENT;
using rabcl_m5::corep4x::LCD_DPI_CLOCK_MHZ;
using rabcl_m5::corep4x::LCD_DSI_LANES;
using rabcl_m5::corep4x::LCD_DSI_LANE_MBPS;
using rabcl_m5::corep4x::LCD_HSYNC_BACK;
using rabcl_m5::corep4x::LCD_HSYNC_FRONT;
using rabcl_m5::corep4x::LCD_HSYNC_PULSE;
using rabcl_m5::corep4x::LCD_H_RES;
using rabcl_m5::corep4x::LCD_PHY_LDO_CHANNEL;
using rabcl_m5::corep4x::LCD_PHY_LDO_MV;
using rabcl_m5::corep4x::LCD_RESET_LOW_MS;
using rabcl_m5::corep4x::LCD_RESET_SETTLE_MS;
using rabcl_m5::corep4x::LCD_VSYNC_BACK;
using rabcl_m5::corep4x::LCD_VSYNC_FRONT;
using rabcl_m5::corep4x::LCD_VSYNC_PULSE;
using rabcl_m5::corep4x::LCD_V_RES;
using rabcl_m5::corep4x::MakeDisplayConfig;

namespace
{

using Calls = std::vector<std::string>;

constexpr size_t FRAME_BYTES = static_cast<size_t>(LCD_H_RES) * LCD_V_RES * 2;

class DisplayTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    fake::Reset();
    // 電源、リセット、バックライトの動きを、fake の呼び出しの記録に足す（ドライバとの順番を見るため）
    config_.set_power = [this](bool on) {
        fake::state().calls.push_back(on ? "power(1)" : "power(0)");
        return on ? power_on_ok_ : power_off_ok_;
      };
    config_.set_reset = [this](bool asserted) {
        fake::state().calls.push_back(asserted ? "reset(1)" : "reset(0)");
        return asserted ? assert_ok_ : release_ok_;
      };
    config_.set_backlight = [this](uint8_t percent) {
        fake::state().calls.push_back("backlight(" + std::to_string(percent) + ")");
        return percent == 0 ? backlight_off_ok_ : backlight_on_ok_;
      };
    boot_image_.assign(FRAME_BYTES, 0x5A);
    config_.boot_image = boot_image_.data();
    config_.boot_image_bytes = boot_image_.size();
  }

  // Start() のあと、初期化のタスクを最後まで走らせる
  static void StartAndRun(Display & display)
  {
    ASSERT_EQ(display.Start(), ESP_OK);
    fake::RunTasks();
  }

  // 記録のうち、最後の marker より後ろ
  static Calls CallsAfter(const std::string & marker)
  {
    const Calls & calls = fake::state().calls;
    size_t start = calls.size();
    for (size_t i = calls.size(); i > 0; --i) {
      if (calls[i - 1] == marker) {
        start = i;
        break;
      }
    }
    return Calls(calls.begin() + static_cast<std::ptrdiff_t>(start), calls.end());
  }

  // 失敗を 1 つ仕込む。key は、電源などの関数の記録（"power(1)" など）か、ドライバの関数の名前
  void InjectFailure(const std::string & key)
  {
    if (key == "reset(1)") {
      assert_ok_ = false;
    } else if (key == "power(1)") {
      power_on_ok_ = false;
    } else if (key == "reset(0)") {
      release_ok_ = false;
    } else if (key == "backlight(on)") {
      backlight_on_ok_ = false;
    } else {
      fake::state().lcd_fail[key] = ESP_ERR_TIMEOUT;
    }
  }

  DisplayConfig config_;
  std::vector<uint8_t> boot_image_;
  bool power_on_ok_ = true;
  bool power_off_ok_ = true;
  bool assert_ok_ = true;
  bool release_ok_ = true;
  bool backlight_on_ok_ = true;
  bool backlight_off_ok_ = true;
};

// ---- 設定 ----

TEST_F(DisplayTest, DefaultConfigUsesProductValues)
{
  const DisplayConfig config;

  EXPECT_EQ(config.h_res, LCD_H_RES);
  EXPECT_EQ(config.v_res, LCD_V_RES);
  EXPECT_EQ(config.dsi_lanes, LCD_DSI_LANES);
  EXPECT_EQ(config.dsi_lane_mbps, LCD_DSI_LANE_MBPS);
  EXPECT_EQ(config.dpi_clock_mhz, LCD_DPI_CLOCK_MHZ);
  EXPECT_EQ(config.hsync_pulse, LCD_HSYNC_PULSE);
  EXPECT_EQ(config.hsync_back, LCD_HSYNC_BACK);
  EXPECT_EQ(config.hsync_front, LCD_HSYNC_FRONT);
  EXPECT_EQ(config.vsync_pulse, LCD_VSYNC_PULSE);
  EXPECT_EQ(config.vsync_back, LCD_VSYNC_BACK);
  EXPECT_EQ(config.vsync_front, LCD_VSYNC_FRONT);
  EXPECT_EQ(config.phy_ldo_channel, LCD_PHY_LDO_CHANNEL);
  EXPECT_EQ(config.phy_ldo_mv, LCD_PHY_LDO_MV);
  EXPECT_EQ(config.reset_low_ms, LCD_RESET_LOW_MS);
  EXPECT_EQ(config.reset_settle_ms, LCD_RESET_SETTLE_MS);
  EXPECT_EQ(config.backlight_percent, LCD_DEFAULT_BACKLIGHT_PERCENT);
  EXPECT_EQ(config.boot_image, nullptr);
  EXPECT_EQ(config.boot_image_bytes, 0u);
  EXPECT_FALSE(config.set_power);
  EXPECT_FALSE(config.set_reset);
  EXPECT_FALSE(config.set_backlight);
}

TEST_F(DisplayTest, MakeDisplayConfigConnectsBoardPower)
{
  BoardPower power;
  power.Init();
  fake::state().calls.clear();

  const DisplayConfig config = MakeDisplayConfig(power);

  // 作るだけでは、ハードを触らない
  EXPECT_TRUE(fake::state().calls.empty());
  EXPECT_EQ(config.h_res, LCD_H_RES);
  EXPECT_EQ(config.phy_ldo_channel, LCD_PHY_LDO_CHANNEL);
  // 起動の絵は、使う側が足す
  EXPECT_EQ(config.boot_image, nullptr);
  EXPECT_EQ(config.boot_image_bytes, 0u);
  ASSERT_TRUE(config.set_power);
  ASSERT_TRUE(config.set_reset);
  ASSERT_TRUE(config.set_backlight);

  const uint16_t power_bit = static_cast<uint16_t>(1U << IOE1_LCD_PWR_EN_PIN);
  const uint16_t reset_bit = static_cast<uint16_t>(1U << IOE1_LCD_RST_PIN);

  // 電源は、IO エキスパンダの液晶の電源のピンに出る（真で HIGH）
  EXPECT_TRUE(config.set_power(true));
  EXPECT_NE(fake::state().ioe1_output_reg & power_bit, 0);

  // リセットは、液晶のリセットのピンに出る（真で LOW、オープンドレイン）
  EXPECT_TRUE(config.set_reset(false));
  EXPECT_NE(fake::state().ioe1_output_reg & reset_bit, 0);
  EXPECT_TRUE(config.set_reset(true));
  EXPECT_EQ(fake::state().ioe1_output_reg & reset_bit, 0);
  EXPECT_NE(fake::state().ioe1_open_drain & reset_bit, 0);

  // バックライトは、IO エキスパンダの PWM に出る
  EXPECT_TRUE(config.set_backlight(40));
  EXPECT_EQ(fake::state().pwm_channel, IOE1_LCD_BL_PWM_CH);
  EXPECT_EQ(fake::state().pwm_duty, 40);
  EXPECT_TRUE(fake::state().pwm_enable);

  EXPECT_TRUE(config.set_power(false));
  EXPECT_EQ(fake::state().ioe1_output_reg & power_bit, 0);

  fake::state().ioe1_fail = {"digitalWrite(" + std::to_string(IOE1_LCD_PWR_EN_PIN) + ")"};
  EXPECT_FALSE(config.set_power(true));
  fake::state().ioe1_fail = {"digitalWrite(" + std::to_string(IOE1_LCD_RST_PIN) + ")"};
  EXPECT_FALSE(config.set_reset(true));
  fake::state().ioe1_fail = {"setPwmDuty"};
  EXPECT_FALSE(config.set_backlight(40));
}

// ---- Start ----

TEST_F(DisplayTest, ConstructorDoesNotTouchHardware)
{
  Display display(config_);

  EXPECT_TRUE(fake::state().calls.empty());
  const DisplayStatus status = display.status();
  EXPECT_FALSE(status.ok);
  EXPECT_FALSE(status.failed);
  EXPECT_EQ(status.shown_us, -1);
  EXPECT_EQ(status.stack_free_bytes, 0u);
}

TEST_F(DisplayTest, StartCreatesTaskAndReturnsWithoutTouchingLcd)
{
  Display display(config_);

  EXPECT_EQ(display.Start(), ESP_OK);

  // タスクを作るだけ。液晶には、タスクが走るまで触らない
  EXPECT_EQ(fake::state().calls, Calls({"xTaskCreate"}));
  ASSERT_EQ(fake::state().tasks.size(), 1u);
  EXPECT_EQ(fake::state().tasks[0].name, "display");
  EXPECT_EQ(fake::state().tasks[0].stack_depth, 4096u);
  EXPECT_EQ(fake::state().tasks[0].priority, 1u);
  const DisplayStatus status = display.status();
  EXPECT_FALSE(status.ok);
  EXPECT_FALSE(status.failed);
  EXPECT_EQ(status.shown_us, -1);
  EXPECT_EQ(status.stack_free_bytes, 0u);
}

TEST_F(DisplayTest, SecondStartIsRejected)
{
  Display display(config_);
  ASSERT_EQ(display.Start(), ESP_OK);

  EXPECT_EQ(display.Start(), ESP_ERR_INVALID_STATE);

  EXPECT_EQ(fake::state().tasks.size(), 1u);
  EXPECT_EQ(fake::state().mutexes_created, 1);
}

TEST_F(DisplayTest, StartFailsWhenMutexCannotBeCreated)
{
  fake::state().mutex_create_fails = true;
  Display display(config_);

  EXPECT_EQ(display.Start(), ESP_ERR_NO_MEM);

  EXPECT_TRUE(fake::state().tasks.empty());
  EXPECT_EQ(fake::CountCalls("xTaskCreate"), 0);
}

TEST_F(DisplayTest, StartFailsWhenTaskCannotBeCreatedAndLeavesNoMutex)
{
  fake::state().task_create_fails = true;
  Display display(config_);

  EXPECT_EQ(display.Start(), ESP_ERR_NO_MEM);

  EXPECT_EQ(fake::state().mutexes_created, 1);
  EXPECT_EQ(fake::state().mutexes_deleted, 1);

  // 作れなかったあとは、もう一度始められる
  fake::state().task_create_fails = false;
  EXPECT_EQ(display.Start(), ESP_OK);
  EXPECT_EQ(fake::state().tasks.size(), 1u);
  fake::RunTasks();
  EXPECT_TRUE(display.status().ok);
}

// ---- 初期化 ----

TEST_F(DisplayTest, InitRunsInOrderAndShowsBootImageBeforeBacklight)
{
  Display display(config_);

  StartAndRun(display);

  // 1 tick = 10 ms。リセットは 100 ms 掛けて、離してから 120 ms 待つ
  const Calls expected = {
    "xTaskCreate",
    "backlight(0)",
    "reset(1)",
    "power(1)",
    "vTaskDelay(10)",
    "reset(0)",
    "vTaskDelay(12)",
    "esp_ldo_acquire_channel",
    "esp_lcd_new_dsi_bus",
    "esp_lcd_new_panel_io_dbi",
    "esp_lcd_new_panel_st7102",
    "esp_lcd_panel_reset",
    "esp_lcd_panel_init",
    "esp_lcd_panel_disp_on_off(1)",
    "esp_lcd_dpi_panel_get_frame_buffer",
    "esp_lcd_panel_draw_bitmap",
    "backlight(100)",
    "vTaskDelete",
  };
  EXPECT_EQ(fake::state().calls, expected);
}

TEST_F(DisplayTest, InitUsesConfiguredResetTimes)
{
  config_.reset_low_ms = 50;
  config_.reset_settle_ms = 200;
  Display display(config_);

  StartAndRun(display);

  EXPECT_EQ(fake::CountCalls("vTaskDelay("), 2);
  EXPECT_EQ(fake::CountCalls("vTaskDelay(5)"), 1);
  EXPECT_EQ(fake::CountCalls("vTaskDelay(20)"), 1);
}

TEST_F(DisplayTest, StatusAfterInit)
{
  fake::state().stack_high_water = 1500;
  Display display(config_);

  StartAndRun(display);

  const DisplayStatus status = display.status();
  EXPECT_TRUE(status.ok);
  EXPECT_FALSE(status.failed);
  // バックライトを入れた時刻。待ちは 100 ms + 120 ms
  EXPECT_EQ(status.shown_us, 220000);
  EXPECT_EQ(status.stack_free_bytes, 1500u);
  EXPECT_TRUE(fake::state().panel_on);
}

TEST_F(DisplayTest, InitPassesPhyPowerAndBusSettings)
{
  Display display(config_);

  StartAndRun(display);

  const fake::State & s = fake::state();
  EXPECT_EQ(s.ldo_config.chan_id, LCD_PHY_LDO_CHANNEL);
  EXPECT_EQ(s.ldo_config.voltage_mv, LCD_PHY_LDO_MV);
  EXPECT_EQ(s.dsi_bus_config.bus_id, 0);
  EXPECT_EQ(s.dsi_bus_config.num_data_lanes, LCD_DSI_LANES);
  EXPECT_FLOAT_EQ(s.dsi_bus_config.lane_bit_rate_mbps, static_cast<float>(LCD_DSI_LANE_MBPS));
  // コマンドの口は、作ったバスの上に作る
  ASSERT_NE(s.dsi_bus, nullptr);
  EXPECT_EQ(s.dbi_bus, s.dsi_bus);
  EXPECT_EQ(s.dbi_io_config.virtual_channel, 0);
  EXPECT_EQ(s.dbi_io_config.lcd_cmd_bits, 8);
  EXPECT_EQ(s.dbi_io_config.lcd_param_bits, 8);
}

TEST_F(DisplayTest, InitPassesPanelSettings)
{
  Display display(config_);

  StartAndRun(display);

  const fake::State & s = fake::state();
  ASSERT_NE(s.dbi_io, nullptr);
  EXPECT_EQ(s.st7102_io, s.dbi_io);
  // リセットのピンは渡さない（リセットは、関数で掛ける）
  EXPECT_EQ(s.st7102_dev_config.reset_gpio_num, -1);
  EXPECT_EQ(s.st7102_dev_config.rgb_ele_order, LCD_RGB_ELEMENT_ORDER_RGB);
  EXPECT_EQ(s.st7102_dev_config.bits_per_pixel, 16u);
  ASSERT_NE(s.st7102_dev_config.vendor_config, nullptr);

  // 初期化のコマンドは、ドライバの表を全部、ビデオモードで送る
  EXPECT_EQ(s.st7102_vendor_config.init_cmds, st7102_init_cmds);
  EXPECT_EQ(
    s.st7102_vendor_config.init_cmds_size, sizeof(st7102_init_cmds) / sizeof(st7102_init_cmds[0]));
  EXPECT_FALSE(s.st7102_vendor_config.init_in_command_mode);
  EXPECT_EQ(s.st7102_vendor_config.mipi_config.dsi_bus, s.dsi_bus);
  ASSERT_NE(s.st7102_vendor_config.mipi_config.dpi_config, nullptr);

  const esp_lcd_dpi_panel_config_t & dpi = s.st7102_dpi_config;
  EXPECT_EQ(dpi.virtual_channel, 0);
  EXPECT_EQ(dpi.dpi_clk_src, MIPI_DSI_DPI_CLK_SRC_DEFAULT);
  EXPECT_FLOAT_EQ(dpi.dpi_clock_freq_mhz, static_cast<float>(LCD_DPI_CLOCK_MHZ));
  EXPECT_EQ(dpi.in_color_format, LCD_COLOR_FMT_RGB565);
  EXPECT_EQ(dpi.out_color_format, LCD_COLOR_FMT_RGB565);
  EXPECT_EQ(dpi.num_fbs, 1);
  EXPECT_EQ(dpi.video_timing.h_size, LCD_H_RES);
  EXPECT_EQ(dpi.video_timing.v_size, LCD_V_RES);
  EXPECT_EQ(dpi.video_timing.hsync_pulse_width, LCD_HSYNC_PULSE);
  EXPECT_EQ(dpi.video_timing.hsync_back_porch, LCD_HSYNC_BACK);
  EXPECT_EQ(dpi.video_timing.hsync_front_porch, LCD_HSYNC_FRONT);
  EXPECT_EQ(dpi.video_timing.vsync_pulse_width, LCD_VSYNC_PULSE);
  EXPECT_EQ(dpi.video_timing.vsync_back_porch, LCD_VSYNC_BACK);
  EXPECT_EQ(dpi.video_timing.vsync_front_porch, LCD_VSYNC_FRONT);

  // 画面のバッファは 1 枚
  EXPECT_EQ(s.frame_buffer_count, 1u);
}

TEST_F(DisplayTest, InitUsesConfiguredTimings)
{
  config_.dsi_lanes = 1;
  config_.dsi_lane_mbps = 500;
  config_.dpi_clock_mhz = 30;
  config_.hsync_pulse = 3;
  config_.hsync_back = 41;
  config_.hsync_front = 42;
  config_.vsync_pulse = 5;
  config_.vsync_back = 9;
  config_.vsync_front = 201;
  config_.phy_ldo_channel = 4;
  config_.phy_ldo_mv = 1800;
  Display display(config_);

  StartAndRun(display);

  const fake::State & s = fake::state();
  EXPECT_EQ(s.ldo_config.chan_id, 4);
  EXPECT_EQ(s.ldo_config.voltage_mv, 1800);
  EXPECT_EQ(s.dsi_bus_config.num_data_lanes, 1);
  EXPECT_FLOAT_EQ(s.dsi_bus_config.lane_bit_rate_mbps, 500.0f);
  EXPECT_FLOAT_EQ(s.st7102_dpi_config.dpi_clock_freq_mhz, 30.0f);
  EXPECT_EQ(s.st7102_dpi_config.video_timing.hsync_pulse_width, 3u);
  EXPECT_EQ(s.st7102_dpi_config.video_timing.hsync_back_porch, 41u);
  EXPECT_EQ(s.st7102_dpi_config.video_timing.hsync_front_porch, 42u);
  EXPECT_EQ(s.st7102_dpi_config.video_timing.vsync_pulse_width, 5u);
  EXPECT_EQ(s.st7102_dpi_config.video_timing.vsync_back_porch, 9u);
  EXPECT_EQ(s.st7102_dpi_config.video_timing.vsync_front_porch, 201u);
}

TEST_F(DisplayTest, BootImageIsDrawnFullScreen)
{
  Display display(config_);

  StartAndRun(display);

  ASSERT_EQ(fake::state().draws.size(), 1u);
  const fake::DrawRecord & draw = fake::state().draws[0];
  EXPECT_EQ(draw.panel, fake::state().panel);
  EXPECT_EQ(draw.x_start, 0);
  EXPECT_EQ(draw.y_start, 0);
  EXPECT_EQ(draw.x_end, LCD_H_RES);
  EXPECT_EQ(draw.y_end, LCD_V_RES);
  EXPECT_EQ(draw.data, boot_image_.data());
}

TEST_F(DisplayTest, BootImageOfWrongSizeIsSkippedAndScreenStaysBlack)
{
  config_.boot_image_bytes = FRAME_BYTES - 2;
  Display display(config_);

  StartAndRun(display);

  // 描かずに進む。バックライトは入れる
  EXPECT_TRUE(fake::state().draws.empty());
  EXPECT_TRUE(display.status().ok);
  EXPECT_EQ(fake::CountCalls("backlight(100)"), 1);
}

TEST_F(DisplayTest, NoBootImageIsNotAnError)
{
  config_.boot_image = nullptr;
  config_.boot_image_bytes = 0;
  Display display(config_);

  StartAndRun(display);

  EXPECT_TRUE(fake::state().draws.empty());
  EXPECT_TRUE(display.status().ok);
  EXPECT_EQ(fake::CountCalls("backlight(100)"), 1);
}

TEST_F(DisplayTest, BacklightPercentComesFromConfig)
{
  config_.backlight_percent = 30;
  Display display(config_);

  StartAndRun(display);

  EXPECT_EQ(fake::CountCalls("backlight(30)"), 1);
  EXPECT_EQ(fake::CountCalls("backlight(100)"), 0);
}

TEST_F(DisplayTest, EmptyHooksAreTreatedAsSuccess)
{
  config_.set_power = nullptr;
  config_.set_reset = nullptr;
  config_.set_backlight = nullptr;
  Display display(config_);

  StartAndRun(display);

  EXPECT_TRUE(display.status().ok);
  EXPECT_EQ(fake::CountCalls("esp_lcd_new_panel_st7102"), 1);
  EXPECT_EQ(display.SetBacklight(50), ESP_OK);
}

TEST_F(DisplayTest, InitContinuesWhenBacklightCannotBeTurnedOffFirst)
{
  backlight_off_ok_ = false;
  Display display(config_);

  StartAndRun(display);

  EXPECT_TRUE(display.status().ok);
  EXPECT_FALSE(display.status().failed);
}

// ---- 初期化の途中での失敗 ----

class DisplayFailureTest : public DisplayTest, public ::testing::WithParamInterface<const char *>
{
};

TEST_P(DisplayFailureTest, ReleasesEverythingAndPowersLcdOff)
{
  const std::string key = GetParam();
  InjectFailure(key);
  Display display(config_);

  StartAndRun(display);

  const DisplayStatus status = display.status();
  EXPECT_FALSE(status.ok);
  EXPECT_TRUE(status.failed);
  EXPECT_EQ(status.shown_us, -1);
  EXPECT_EQ(status.stack_free_bytes, 1234u);

  // 作ったものは、残さない
  EXPECT_EQ(fake::state().panels_alive, 0);
  EXPECT_EQ(fake::state().panel_ios_alive, 0);
  EXPECT_EQ(fake::state().dsi_buses_alive, 0);
  EXPECT_EQ(fake::state().ldos_alive, 0);

  // 最後に、バックライトを切り、リセットを掛けてから、電源を切る
  const Calls & calls = fake::state().calls;
  ASSERT_GE(calls.size(), 4u);
  const Calls tail(calls.end() - 4, calls.end());
  EXPECT_EQ(tail, Calls({"backlight(0)", "reset(1)", "power(0)", "vTaskDelete"}));

  // 失敗したあとは、何も描けない
  const size_t draws = fake::state().draws.size();
  EXPECT_EQ(display.Draw(boot_image_.data()), ESP_ERR_INVALID_STATE);
  EXPECT_EQ(display.Fill(0xFFFF), ESP_ERR_INVALID_STATE);
  EXPECT_EQ(display.SetBacklight(50), ESP_ERR_INVALID_STATE);
  EXPECT_EQ(display.TakePanel(), nullptr);
  EXPECT_EQ(fake::state().draws.size(), draws);
}

INSTANTIATE_TEST_SUITE_P(
  EachStep, DisplayFailureTest,
  ::testing::Values(
    "reset(1)", "power(1)", "reset(0)", "esp_ldo_acquire_channel", "esp_lcd_new_dsi_bus",
    "esp_lcd_new_panel_io_dbi", "esp_lcd_new_panel_st7102", "esp_lcd_panel_reset",
    "esp_lcd_panel_init", "esp_lcd_panel_disp_on_off", "esp_lcd_dpi_panel_get_frame_buffer",
    "esp_lcd_panel_draw_bitmap", "backlight(on)"));

TEST_F(DisplayTest, FailureBeforeBacklightNeverTurnsBacklightOn)
{
  InjectFailure("esp_lcd_panel_init");
  Display display(config_);

  StartAndRun(display);

  EXPECT_EQ(fake::CountCalls("backlight(100)"), 0);
  EXPECT_EQ(fake::CountCalls("esp_lcd_panel_disp_on_off"), 0);
}

TEST_F(DisplayTest, LateFailureReleasesInReverseOrder)
{
  InjectFailure("backlight(on)");
  Display display(config_);

  StartAndRun(display);

  // パネル → コマンドの口 → バス → PHY の電源、の順（作った順の逆）
  const Calls expected = {
    "esp_lcd_panel_del",
    "esp_lcd_panel_io_del",
    "esp_lcd_del_dsi_bus",
    "esp_ldo_release_channel",
    "backlight(0)",
    "reset(1)",
    "power(0)",
    "vTaskDelete",
  };
  EXPECT_EQ(CallsAfter("backlight(100)"), expected);
}

TEST_F(DisplayTest, PanelCreationFailureReleasesWhatWasCreated)
{
  InjectFailure("esp_lcd_new_panel_st7102");
  Display display(config_);

  StartAndRun(display);

  const Calls expected = {
    "esp_lcd_panel_io_del",
    "esp_lcd_del_dsi_bus",
    "esp_ldo_release_channel",
    "backlight(0)",
    "reset(1)",
    "power(0)",
    "vTaskDelete",
  };
  EXPECT_EQ(CallsAfter("esp_lcd_new_panel_st7102"), expected);
}

TEST_F(DisplayTest, PhyPowerFailureOnlyPowersLcdOff)
{
  InjectFailure("esp_ldo_acquire_channel");
  Display display(config_);

  StartAndRun(display);

  EXPECT_EQ(
    CallsAfter("esp_ldo_acquire_channel"),
    Calls({"backlight(0)", "reset(1)", "power(0)", "vTaskDelete"}));
}

TEST_F(DisplayTest, PowerIsStillCutWhenResetCannotBeAsserted)
{
  // リセットを離したあとは、掛けられなくなる、という壊れ方。片付けでリセットを掛けられなくても、電源は切る
  bool released = false;
  config_.set_reset = [&released](bool asserted) {
      fake::state().calls.push_back(asserted ? "reset(1)" : "reset(0)");
      if (!asserted) {
        released = true;
        return true;
      }
      return !released;
    };
  InjectFailure("esp_ldo_acquire_channel");
  Display display(config_);

  StartAndRun(display);

  EXPECT_TRUE(display.status().failed);
  EXPECT_EQ(
    CallsAfter("esp_ldo_acquire_channel"),
    Calls({"backlight(0)", "reset(1)", "power(0)", "vTaskDelete"}));
}

// ---- Draw / Fill ----

TEST_F(DisplayTest, DrawBeforeInitIsInvalidState)
{
  Display display(config_);
  const std::vector<uint8_t> image(FRAME_BYTES, 0x11);

  EXPECT_EQ(display.Draw(image.data()), ESP_ERR_INVALID_STATE);
  ASSERT_EQ(display.Start(), ESP_OK);
  EXPECT_EQ(display.Draw(image.data()), ESP_ERR_INVALID_STATE);
  EXPECT_EQ(display.Fill(0x1234), ESP_ERR_INVALID_STATE);

  EXPECT_TRUE(fake::state().draws.empty());
}

TEST_F(DisplayTest, DrawRejectsNull)
{
  Display display(config_);
  StartAndRun(display);
  const size_t draws = fake::state().draws.size();

  EXPECT_EQ(display.Draw(nullptr), ESP_ERR_INVALID_ARG);

  EXPECT_EQ(fake::state().draws.size(), draws);
}

TEST_F(DisplayTest, DrawDrawsFullScreenWhileHoldingMutex)
{
  Display display(config_);
  StartAndRun(display);
  const std::vector<uint8_t> image(FRAME_BYTES, 0x11);

  EXPECT_EQ(display.Draw(image.data()), ESP_OK);

  ASSERT_EQ(fake::state().draws.size(), 2u);  // 起動の絵と、この 1 回
  const fake::DrawRecord & draw = fake::state().draws[1];
  EXPECT_EQ(draw.panel, fake::state().panel);
  EXPECT_EQ(draw.x_start, 0);
  EXPECT_EQ(draw.y_start, 0);
  EXPECT_EQ(draw.x_end, LCD_H_RES);
  EXPECT_EQ(draw.y_end, LCD_V_RES);
  EXPECT_EQ(draw.data, image.data());
  EXPECT_EQ(draw.mutexes_held, 1);
  EXPECT_EQ(fake::state().mutexes_held, 0);
}

TEST_F(DisplayTest, DrawReturnsDriverErrorAndReleasesMutex)
{
  Display display(config_);
  StartAndRun(display);
  const std::vector<uint8_t> image(FRAME_BYTES, 0x11);
  fake::state().lcd_fail["esp_lcd_panel_draw_bitmap"] = ESP_ERR_TIMEOUT;

  EXPECT_EQ(display.Draw(image.data()), ESP_ERR_TIMEOUT);
  EXPECT_EQ(display.Fill(0x1234), ESP_ERR_TIMEOUT);

  EXPECT_EQ(fake::state().mutexes_held, 0);
  // 1 回の失敗では、使えなくならない
  fake::state().lcd_fail.clear();
  EXPECT_EQ(display.Draw(image.data()), ESP_OK);
}

TEST_F(DisplayTest, FillWritesFrameBufferThenDrawsIt)
{
  Display display(config_);
  StartAndRun(display);
  ASSERT_EQ(fake::state().frame_buffer.size(), FRAME_BYTES);

  EXPECT_EQ(display.Fill(0xF81F), ESP_OK);

  // 画面のバッファが、全部その色になっている
  const std::vector<uint8_t> & buffer = fake::state().frame_buffer;
  size_t wrong = 0;
  for (size_t i = 0; i < FRAME_BYTES; i += 2) {
    uint16_t pixel = 0;
    std::memcpy(&pixel, &buffer[i], sizeof(pixel));
    if (pixel != 0xF81F) {
      ++wrong;
    }
  }
  EXPECT_EQ(wrong, 0u);

  // 埋めたあとで、そのバッファを指して描く
  ASSERT_EQ(fake::state().draws.size(), 2u);
  const fake::DrawRecord & draw = fake::state().draws[1];
  EXPECT_EQ(draw.data, buffer.data());
  EXPECT_EQ(draw.x_end, LCD_H_RES);
  EXPECT_EQ(draw.y_end, LCD_V_RES);
  EXPECT_EQ(draw.first_pixel, 0xF81F);
  EXPECT_EQ(draw.last_pixel, 0xF81F);
  EXPECT_EQ(draw.mutexes_held, 1);
  EXPECT_EQ(fake::state().mutexes_held, 0);
}

// ---- SetBacklight ----

TEST_F(DisplayTest, SetBacklightBeforeInitIsInvalidState)
{
  Display display(config_);

  EXPECT_EQ(display.SetBacklight(50), ESP_ERR_INVALID_STATE);

  EXPECT_TRUE(fake::state().calls.empty());
}

TEST_F(DisplayTest, SetBacklightCallsHook)
{
  Display display(config_);
  StartAndRun(display);
  fake::state().calls.clear();

  EXPECT_EQ(display.SetBacklight(35), ESP_OK);

  EXPECT_EQ(fake::state().calls, Calls({"backlight(35)"}));
}

TEST_F(DisplayTest, SetBacklightReturnsFailWhenHookFails)
{
  Display display(config_);
  StartAndRun(display);
  backlight_on_ok_ = false;

  EXPECT_EQ(display.SetBacklight(35), ESP_FAIL);

  // 明るさを変えられなくても、画面は使える
  EXPECT_TRUE(display.status().ok);
}

// ---- TakePanel ----

TEST_F(DisplayTest, TakePanelBeforeInitReturnsNull)
{
  Display display(config_);

  EXPECT_EQ(display.TakePanel(), nullptr);
  ASSERT_EQ(display.Start(), ESP_OK);
  EXPECT_EQ(display.TakePanel(), nullptr);
}

TEST_F(DisplayTest, TakePanelReturnsPanelAndStopsDrawAndFill)
{
  Display display(config_);
  StartAndRun(display);
  const std::vector<uint8_t> image(FRAME_BYTES, 0x11);
  const size_t draws = fake::state().draws.size();
  const std::vector<uint8_t> buffer_before = fake::state().frame_buffer;

  ASSERT_NE(fake::state().panel, nullptr);
  EXPECT_EQ(display.TakePanel(), fake::state().panel);

  // 画面は、渡した先が描く。ここからは描かないし、画面のバッファも書かない
  EXPECT_EQ(display.Draw(image.data()), ESP_ERR_INVALID_STATE);
  EXPECT_EQ(display.Fill(0xFFFF), ESP_ERR_INVALID_STATE);
  EXPECT_EQ(fake::state().draws.size(), draws);
  EXPECT_EQ(fake::state().frame_buffer, buffer_before);
  EXPECT_EQ(fake::state().mutexes_held, 0);

  // バックライトは使える。状態は ok のまま
  EXPECT_EQ(display.SetBacklight(20), ESP_OK);
  EXPECT_TRUE(display.status().ok);
  // パネルは放さない
  EXPECT_EQ(fake::state().panels_alive, 1);
}

}  // namespace
