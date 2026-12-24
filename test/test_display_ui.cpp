#include "rabcl_m5/corep4x/display_ui.hpp"

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "esp_heap_caps.h"
#include "fake_state.hpp"
#include "rabcl_m5/corep4x/pins.hpp"

using rabcl_m5::corep4x::DisplayUi;
using rabcl_m5::corep4x::DisplayUiConfig;
using rabcl_m5::corep4x::LCD_H_RES;
using rabcl_m5::corep4x::LCD_V_RES;

namespace
{

using Calls = std::vector<std::string>;

class DisplayUiTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    fake::Reset();
    config_.panel = &panel_;
    config_.touch = &touch_;
    build_ = [this]() {
        fake::state().calls.push_back("build");
        lock_depth_in_build_ = fake::state().lvgl_lock_depth;
      };
  }

  esp_lcd_panel_t panel_ = {};
  esp_lcd_touch_t touch_ = {};
  DisplayUiConfig config_;
  std::function<void()> build_;
  int lock_depth_in_build_ = -1;
};

TEST_F(DisplayUiTest, DefaultConfigUsesProductValues)
{
  const DisplayUiConfig config;

  EXPECT_EQ(config.panel, nullptr);
  EXPECT_EQ(config.touch, nullptr);
  EXPECT_EQ(config.h_res, LCD_H_RES);
  EXPECT_EQ(config.v_res, LCD_V_RES);
  EXPECT_EQ(config.task_priority, 1);
  EXPECT_EQ(config.task_core, 1);
  EXPECT_EQ(config.task_stack, 16384u);
}

TEST_F(DisplayUiTest, NothingRunsBeforeStart)
{
  DisplayUi ui;

  EXPECT_FALSE(ui.started());
  EXPECT_FALSE(ui.touch());
  EXPECT_EQ(ui.stack_free_bytes(), 0u);
  // 始める前は、排他を取れない（LVGL の側の排他が、まだ無い）
  EXPECT_FALSE(ui.Lock(10));
  EXPECT_TRUE(fake::state().calls.empty());
}

TEST_F(DisplayUiTest, StartRunsInOrderAndBuildsFirstScreenUnderLock)
{
  DisplayUi ui;

  EXPECT_EQ(ui.Start(config_, build_), ESP_OK);

  // 画面を登録してから最初の画面を作るまで、排他を取ったまま
  const Calls expected = {
    "lvgl_port_init",
    "lvgl_port_lock(0)",
    "lvgl_port_add_disp_dsi",
    "lv_display_set_rotation(2)",
    "lvgl_port_add_touch",
    "build",
    "lvgl_port_unlock",
  };
  EXPECT_EQ(fake::state().calls, expected);
  EXPECT_EQ(lock_depth_in_build_, 1);
  EXPECT_EQ(fake::state().lvgl_lock_depth, 0);
  EXPECT_TRUE(ui.started());
  EXPECT_TRUE(ui.touch());
}

TEST_F(DisplayUiTest, StartPassesTaskSettings)
{
  config_.task_priority = 3;
  config_.task_core = 0;
  config_.task_stack = 20000;
  DisplayUi ui;

  ASSERT_EQ(ui.Start(config_, build_), ESP_OK);

  const lvgl_port_cfg_t & port = fake::state().lvgl_port_config;
  EXPECT_EQ(port.task_priority, 3);
  EXPECT_EQ(port.task_affinity, 0);
  EXPECT_EQ(port.task_stack, 20000);
  EXPECT_EQ(port.task_max_sleep_ms, 500);
  EXPECT_EQ(port.timer_period_ms, 5);
  EXPECT_EQ(port.task_stack_caps, static_cast<unsigned>(MALLOC_CAP_INTERNAL | MALLOC_CAP_DEFAULT));
}

TEST_F(DisplayUiTest, StartRegistersPanelWithTwoFullScreenBuffersInPsram)
{
  config_.h_res = 320;
  config_.v_res = 240;
  DisplayUi ui;

  ASSERT_EQ(ui.Start(config_, build_), ESP_OK);

  const lvgl_port_display_cfg_t & display = fake::state().lvgl_display_config;
  EXPECT_EQ(display.panel_handle, &panel_);
  EXPECT_EQ(display.hres, 320u);
  EXPECT_EQ(display.vres, 240u);
  EXPECT_EQ(display.buffer_size, 320u * 240u);  // 画素の数
  EXPECT_TRUE(display.double_buffer);
  EXPECT_EQ(display.color_format, LV_COLOR_FORMAT_RGB565);
  EXPECT_EQ(display.flags.buff_dma, 1u);
  EXPECT_EQ(display.flags.buff_spiram, 1u);
  EXPECT_EQ(display.flags.sw_rotate, 1u);
  // パネルの画面のバッファは 1 枚なので、LVGL に使わせない
  EXPECT_EQ(fake::state().lvgl_dsi_config.flags.avoid_tearing, 0u);
}

TEST_F(DisplayUiTest, StartRotatesTheRegisteredDisplayBy180Degrees)
{
  DisplayUi ui;

  ASSERT_EQ(ui.Start(config_, build_), ESP_OK);

  ASSERT_NE(fake::state().lvgl_display, nullptr);
  EXPECT_EQ(fake::state().rotated_display, fake::state().lvgl_display);
  EXPECT_EQ(fake::state().rotation, LV_DISPLAY_ROTATION_180);
}

TEST_F(DisplayUiTest, StartRegistersTouchOnTheDisplay)
{
  DisplayUi ui;

  ASSERT_EQ(ui.Start(config_, build_), ESP_OK);

  const lvgl_port_touch_cfg_t & touch = fake::state().lvgl_touch_config;
  EXPECT_EQ(touch.disp, fake::state().lvgl_display);
  EXPECT_EQ(touch.handle, &touch_);
  EXPECT_FLOAT_EQ(touch.scale.x, 1.0f);
  EXPECT_FLOAT_EQ(touch.scale.y, 1.0f);
}

TEST_F(DisplayUiTest, StartsWithoutTouch)
{
  config_.touch = nullptr;
  DisplayUi ui;

  EXPECT_EQ(ui.Start(config_, build_), ESP_OK);

  EXPECT_EQ(fake::CountCalls("lvgl_port_add_touch"), 0);
  EXPECT_EQ(fake::CountCalls("build"), 1);
  EXPECT_TRUE(ui.started());
  EXPECT_FALSE(ui.touch());
}

TEST_F(DisplayUiTest, ContinuesWhenTouchCannotBeRegistered)
{
  fake::state().lvgl_add_touch_fails = true;
  DisplayUi ui;

  EXPECT_EQ(ui.Start(config_, build_), ESP_OK);

  EXPECT_EQ(fake::CountCalls("build"), 1);
  EXPECT_EQ(fake::state().lvgl_lock_depth, 0);
  EXPECT_TRUE(ui.started());
  EXPECT_FALSE(ui.touch());
}

TEST_F(DisplayUiTest, EmptyBuildIsAllowed)
{
  DisplayUi ui;

  EXPECT_EQ(ui.Start(config_, nullptr), ESP_OK);

  EXPECT_TRUE(ui.started());
  EXPECT_EQ(fake::state().lvgl_lock_depth, 0);
}

TEST_F(DisplayUiTest, NullPanelIsRejected)
{
  config_.panel = nullptr;
  DisplayUi ui;

  EXPECT_EQ(ui.Start(config_, build_), ESP_ERR_INVALID_ARG);

  EXPECT_TRUE(fake::state().calls.empty());
  EXPECT_FALSE(ui.started());
}

TEST_F(DisplayUiTest, SecondStartIsRejected)
{
  DisplayUi ui;
  ASSERT_EQ(ui.Start(config_, build_), ESP_OK);
  fake::state().calls.clear();

  EXPECT_EQ(ui.Start(config_, build_), ESP_ERR_INVALID_STATE);

  EXPECT_TRUE(fake::state().calls.empty());
  EXPECT_TRUE(ui.started());
}

TEST_F(DisplayUiTest, InitFailureIsReturnedAndNothingElseRuns)
{
  fake::state().lvgl_init_result = ESP_ERR_NO_MEM;
  DisplayUi ui;

  EXPECT_EQ(ui.Start(config_, build_), ESP_ERR_NO_MEM);

  EXPECT_EQ(fake::state().calls, Calls({"lvgl_port_init"}));
  EXPECT_FALSE(ui.started());
}

TEST_F(DisplayUiTest, LockFailureStopsLvgl)
{
  fake::state().lvgl_lock_fails = true;
  DisplayUi ui;

  EXPECT_EQ(ui.Start(config_, build_), ESP_ERR_TIMEOUT);

  EXPECT_EQ(
    fake::state().calls, Calls({"lvgl_port_init", "lvgl_port_lock(0)", "lvgl_port_deinit"}));
  EXPECT_FALSE(ui.started());
}

TEST_F(DisplayUiTest, DisplayFailureUnlocksThenStopsLvglAndCanBeRetried)
{
  fake::state().lvgl_add_display_fails = true;
  DisplayUi ui;

  EXPECT_EQ(ui.Start(config_, build_), ESP_FAIL);

  const Calls expected = {
    "lvgl_port_init",
    "lvgl_port_lock(0)",
    "lvgl_port_add_disp_dsi",
    "lvgl_port_unlock",
    "lvgl_port_deinit",
  };
  EXPECT_EQ(fake::state().calls, expected);
  EXPECT_FALSE(ui.started());
  EXPECT_FALSE(ui.touch());
  EXPECT_EQ(ui.stack_free_bytes(), 0u);

  // 片付けてあるので、もう一度始められる
  fake::state().lvgl_add_display_fails = false;
  EXPECT_EQ(ui.Start(config_, build_), ESP_OK);
  EXPECT_TRUE(ui.started());
}

TEST_F(DisplayUiTest, LockAndUnlockPassThrough)
{
  DisplayUi ui;
  ASSERT_EQ(ui.Start(config_, build_), ESP_OK);
  fake::state().calls.clear();

  EXPECT_TRUE(ui.Lock(25));
  EXPECT_EQ(fake::state().lvgl_lock_depth, 1);
  ui.Unlock();
  EXPECT_EQ(fake::state().lvgl_lock_depth, 0);
  EXPECT_EQ(fake::state().calls, Calls({"lvgl_port_lock(25)", "lvgl_port_unlock"}));

  fake::state().lvgl_lock_fails = true;
  EXPECT_FALSE(ui.Lock(25));
}

TEST_F(DisplayUiTest, StackFreeBytesIsOfTheLvglTask)
{
  fake::state().stack_high_water = 1111;       // 呼んだ側のタスク
  fake::state().lvgl_stack_high_water = 9000;  // LVGL のタスク
  DisplayUi ui;
  ASSERT_EQ(ui.Start(config_, build_), ESP_OK);

  EXPECT_EQ(ui.stack_free_bytes(), 9000u);

  // タスクが見つからなければ 0
  fake::state().lvgl_task_missing = true;
  EXPECT_EQ(ui.stack_free_bytes(), 0u);
}

}  // namespace
