#include "rabcl_m5/corep4x/board_power.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "fake_state.hpp"
#include "rabcl_m5/corep4x/pins.hpp"

using rabcl_m5::corep4x::BoardPower;
using rabcl_m5::corep4x::BoardPowerReport;
using rabcl_m5::corep4x::I2C_PORT;
using rabcl_m5::corep4x::I2C_SCL_PIN;
using rabcl_m5::corep4x::I2C_SDA_PIN;
using rabcl_m5::corep4x::IOE1_AUDIO_PWR_EN_PIN;
using rabcl_m5::corep4x::IOE1_I2C_ADDR;
using rabcl_m5::corep4x::IOE1_I2C_HZ;
using rabcl_m5::corep4x::IOE1_L3B_EN_PIN;
using rabcl_m5::corep4x::IOE1_LCD_BL_PWM_CH;
using rabcl_m5::corep4x::IOE1_LCD_BL_PWM_PIN;
using rabcl_m5::corep4x::IOE1_LCD_PWR_EN_PIN;
using rabcl_m5::corep4x::IOE1_LCD_RST_PIN;
using rabcl_m5::corep4x::IOE1_SD_DETECT_PIN;
using rabcl_m5::corep4x::IOE1_SPK_PWR_EN_PIN;
using rabcl_m5::corep4x::IOE1_TOUCH_RST_PIN;
using rabcl_m5::corep4x::LCD_BL_PWM_HZ;
using rabcl_m5::corep4x::PM1_I2C_ADDR;
using rabcl_m5::corep4x::PM1_I2C_HZ;

namespace
{

using Calls = std::vector<std::string>;

// fake が記録する文字列
std::string Write(uint8_t pin, int value)
{
  return "ioe1.digitalWrite(" + std::to_string(pin) + "," + std::to_string(value) + ")";
}

std::string Mode(uint8_t pin, int mode)
{
  return "ioe1.pinMode(" + std::to_string(pin) + "," + std::to_string(mode) + ")";
}

std::string Read(uint8_t pin)
{
  return "ioe1.digitalRead(" + std::to_string(pin) + ")";
}

// 失敗を仕込むときの名前
std::string WriteOf(uint8_t pin)
{
  return "digitalWrite(" + std::to_string(pin) + ")";
}

std::string ModeOf(uint8_t pin)
{
  return "pinMode(" + std::to_string(pin) + ")";
}

std::string ReadOf(uint8_t pin)
{
  return "digitalRead(" + std::to_string(pin) + ")";
}

uint16_t Bit(uint8_t pin)
{
  return static_cast<uint16_t>(1U << pin);
}

class BoardPowerTest : public ::testing::Test
{
protected:
  void SetUp() override
  {
    fake::Reset();
  }

  // Init を済ませて、そこまでの呼び出しの記録を消す
  void InitAndClearCalls()
  {
    const BoardPowerReport report = power_.Init();
    ASSERT_EQ(report.ioe1_err, 0);
    ASSERT_EQ(report.pm1_err, 0);
    fake::state().calls.clear();
  }

  // 記録を取り出して、消す
  Calls TakeCalls()
  {
    Calls calls = fake::state().calls;
    fake::state().calls.clear();
    return calls;
  }

  BoardPower power_;
};

// ---- Init ----

TEST_F(BoardPowerTest, InitCreatesBusWithProductPins)
{
  const BoardPowerReport report = power_.Init();

  EXPECT_EQ(report.i2c_err, ESP_OK);
  EXPECT_NE(power_.bus(), nullptr);
  const i2c_master_bus_config_t & config = fake::state().bus_config;
  EXPECT_EQ(config.i2c_port, I2C_PORT);
  EXPECT_EQ(config.sda_io_num, I2C_SDA_PIN);
  EXPECT_EQ(config.scl_io_num, I2C_SCL_PIN);
  EXPECT_EQ(config.clk_source, I2C_CLK_SRC_DEFAULT);
  EXPECT_EQ(config.glitch_ignore_cnt, 7);
  EXPECT_EQ(config.flags.enable_internal_pullup, 1U);
}

TEST_F(BoardPowerTest, InitRunsStepsInOrder)
{
  power_.Init();

  // バス、IO エキスパンダ、触る前のレジスタ、L3B（値を書いてから出力に切り替える）、電源 IC、ウォッチドッグの停止
  const Calls expected = {
    "i2c_new_master_bus",
    "ioe1.begin",
    "ioe1.getModeReg",
    "ioe1.getOutputReg",
    Write(IOE1_L3B_EN_PIN, HIGH),
    Mode(IOE1_L3B_EN_PIN, OUTPUT),
    "pm1.begin",
    "pm1.wdtSet(0)",
  };
  EXPECT_EQ(fake::state().calls, expected);
}

TEST_F(BoardPowerTest, InitPassesAddressesToLibraries)
{
  power_.Init();

  const fake::State & s = fake::state();
  EXPECT_EQ(s.ioe1_bus, power_.bus());
  EXPECT_EQ(s.ioe1_addr, IOE1_I2C_ADDR);
  EXPECT_EQ(s.ioe1_speed, IOE1_I2C_HZ);
  EXPECT_EQ(s.ioe1_int_mode, M5IOE1_INT_MODE_DISABLED);
  EXPECT_EQ(s.pm1_bus, power_.bus());
  EXPECT_EQ(s.pm1_addr, PM1_I2C_ADDR);
  EXPECT_EQ(s.pm1_speed, PM1_I2C_HZ);
}

TEST_F(BoardPowerTest, InitReportsResult)
{
  fake::state().now_us = 5000;
  fake::state().ioe1_mode_reg = 0x0123;
  fake::state().ioe1_output_reg = 0x0456;

  const BoardPowerReport report = power_.Init();

  EXPECT_EQ(report.i2c_err, ESP_OK);
  EXPECT_EQ(report.ioe1_err, 0);
  EXPECT_EQ(report.ioe1_attempts, 1U);
  EXPECT_EQ(report.pm1_err, 0);
  EXPECT_EQ(report.ioe1_mode_before, 0x0123);
  EXPECT_EQ(report.ioe1_output_before, 0x0456);
  EXPECT_EQ(report.l3b_on_us, 5000);
  EXPECT_EQ(report.done_us, 5000);
  EXPECT_TRUE(power_.ioe1_ok());
  EXPECT_TRUE(power_.pm1_ok());
  // L3B が出力で HIGH になり、ほかのビットは変わらない
  EXPECT_EQ(fake::state().ioe1_mode_reg, 0x0123 | Bit(IOE1_L3B_EN_PIN));
  EXPECT_EQ(fake::state().ioe1_output_reg, 0x0456 | Bit(IOE1_L3B_EN_PIN));
}

TEST_F(BoardPowerTest, InitStopsWhenBusFails)
{
  fake::state().new_bus_result = ESP_FAIL;
  fake::state().now_us = 700;

  const BoardPowerReport report = power_.Init();

  EXPECT_EQ(report.i2c_err, ESP_FAIL);
  EXPECT_EQ(report.ioe1_err, BoardPowerReport::NOT_RUN);
  EXPECT_EQ(report.ioe1_attempts, 0U);
  EXPECT_EQ(report.pm1_err, BoardPowerReport::NOT_RUN);
  EXPECT_EQ(report.ioe1_mode_before, 0xFFFF);
  EXPECT_EQ(report.ioe1_output_before, 0xFFFF);
  EXPECT_EQ(report.l3b_on_us, -1);
  EXPECT_EQ(report.done_us, 700);
  EXPECT_EQ(power_.bus(), nullptr);
  EXPECT_FALSE(power_.ioe1_ok());
  EXPECT_FALSE(power_.pm1_ok());
  EXPECT_EQ(fake::state().calls, Calls{"i2c_new_master_bus"});
  EXPECT_FALSE(power_.SetL3b(true));
}

TEST_F(BoardPowerTest, InitRetriesIoExpanderUntilItAnswers)
{
  fake::state().ioe1_begin_failures = 3;

  const BoardPowerReport report = power_.Init();

  EXPECT_EQ(report.ioe1_err, 0);
  EXPECT_EQ(report.ioe1_attempts, 4U);
  EXPECT_EQ(fake::CountCalls("ioe1.begin"), 4);
  // やり直しの間は 1 tick ずつ待つ。応答したあとは待たない
  EXPECT_EQ(fake::CountCalls("vTaskDelay(1)"), 3);
  EXPECT_EQ(fake::CountCalls("vTaskDelay"), 3);
  EXPECT_EQ(report.l3b_on_us, 30000);
  EXPECT_TRUE(power_.ioe1_ok());
  EXPECT_NE(fake::state().ioe1_output_reg & Bit(IOE1_L3B_EN_PIN), 0);
}

TEST_F(BoardPowerTest, InitDoesNotWaitWhenIoExpanderAnswersAtOnce)
{
  const BoardPowerReport report = power_.Init();

  EXPECT_EQ(fake::CountCalls("vTaskDelay"), 0);
  EXPECT_EQ(report.done_us, 0);
}

TEST_F(BoardPowerTest, InitGivesUpOnIoExpanderAfterOneSecond)
{
  fake::state().ioe1_begin_failures = -1;
  fake::state().ioe1_error = M5IOE1_ERR_I2C_COMM;

  const BoardPowerReport report = power_.Init();

  EXPECT_EQ(report.ioe1_err, static_cast<int>(M5IOE1_ERR_I2C_COMM));
  EXPECT_GT(report.ioe1_attempts, 1U);
  EXPECT_EQ(static_cast<int>(report.ioe1_attempts), fake::CountCalls("ioe1.begin"));
  EXPECT_GE(report.done_us, 1000000);
  EXPECT_LT(report.done_us, 1100000);
  EXPECT_FALSE(power_.ioe1_ok());
  EXPECT_EQ(report.ioe1_mode_before, 0xFFFF);
  EXPECT_EQ(report.ioe1_output_before, 0xFFFF);
  EXPECT_EQ(report.l3b_on_us, -1);
  EXPECT_EQ(fake::CountCalls("ioe1.digitalWrite"), 0);
  // 電源 IC は、IO エキスパンダが応答しなくても初期化する
  EXPECT_EQ(report.pm1_err, 0);
  EXPECT_TRUE(power_.pm1_ok());
  EXPECT_EQ(fake::CountCalls("pm1.wdtSet(0)"), 1);
  EXPECT_FALSE(power_.SetL3b(true));
}

TEST_F(BoardPowerTest, InitKeepsIoExpanderWhenPowerIcFails)
{
  fake::state().pm1_begin_result = M5PM1_ERR_I2C_COMM;

  const BoardPowerReport report = power_.Init();

  EXPECT_EQ(report.pm1_err, static_cast<int>(M5PM1_ERR_I2C_COMM));
  EXPECT_FALSE(power_.pm1_ok());
  EXPECT_EQ(fake::CountCalls("pm1.wdtSet"), 0);
  EXPECT_EQ(report.ioe1_err, 0);
  EXPECT_TRUE(power_.ioe1_ok());
  EXPECT_EQ(report.l3b_on_us, 0);
  EXPECT_TRUE(power_.SetAudioPower(true));
}

TEST_F(BoardPowerTest, InitReportsUnreadRegistersAsAllOnes)
{
  fake::state().ioe1_mode_reg = 0x0123;
  fake::state().ioe1_output_reg = 0x0456;
  fake::state().ioe1_fail = {"getModeReg", "getOutputReg"};

  const BoardPowerReport report = power_.Init();

  EXPECT_EQ(report.ioe1_mode_before, 0xFFFF);
  EXPECT_EQ(report.ioe1_output_before, 0xFFFF);
  // レジスタが読めなくても、L3B は入れる
  EXPECT_EQ(report.l3b_on_us, 0);
  EXPECT_NE(fake::state().ioe1_output_reg & Bit(IOE1_L3B_EN_PIN), 0);
}

TEST_F(BoardPowerTest, InitReportsL3bFailure)
{
  fake::state().ioe1_fail = {WriteOf(IOE1_L3B_EN_PIN)};

  const BoardPowerReport report = power_.Init();

  EXPECT_EQ(report.ioe1_err, 0);
  EXPECT_TRUE(power_.ioe1_ok());
  EXPECT_EQ(report.l3b_on_us, -1);
  EXPECT_EQ(report.pm1_err, 0);
  EXPECT_EQ(fake::CountCalls("pm1.wdtSet(0)"), 1);
}

TEST_F(BoardPowerTest, InitTwiceCreatesOneMutex)
{
  power_.Init();
  power_.Init();

  EXPECT_EQ(fake::state().mutexes_created, 1);
}

// ---- ピンの入り切り ----

TEST_F(BoardPowerTest, SettersBeforeInitReturnFalse)
{
  bool inserted = true;

  EXPECT_FALSE(power_.SetL3b(true));
  EXPECT_FALSE(power_.SetAudioPower(true));
  EXPECT_FALSE(power_.SetSpeakerAmp(true));
  EXPECT_FALSE(power_.SetLcdPower(true));
  EXPECT_FALSE(power_.SetLcdPower(false));
  EXPECT_FALSE(power_.SetLcdReset(true));
  EXPECT_FALSE(power_.SetBacklight(50));
  EXPECT_FALSE(power_.SetTouchReset(true));
  EXPECT_FALSE(power_.ReadSdDetect(&inserted));
  EXPECT_TRUE(inserted);
  EXPECT_TRUE(fake::state().calls.empty());
}

TEST_F(BoardPowerTest, WritesValueBeforeSwitchingToOutput)
{
  InitAndClearCalls();

  // 切り替えた瞬間に逆のレベルを出さないよう、値が先
  EXPECT_TRUE(power_.SetAudioPower(true));
  EXPECT_EQ(
    TakeCalls(),
    (Calls{Write(IOE1_AUDIO_PWR_EN_PIN, HIGH), Mode(IOE1_AUDIO_PWR_EN_PIN, OUTPUT)}));
  EXPECT_NE(fake::state().ioe1_output_reg & Bit(IOE1_AUDIO_PWR_EN_PIN), 0);
  EXPECT_NE(fake::state().ioe1_mode_reg & Bit(IOE1_AUDIO_PWR_EN_PIN), 0);
  EXPECT_EQ(fake::state().ioe1_open_drain & Bit(IOE1_AUDIO_PWR_EN_PIN), 0);

  // 2 回目も、出力への切り替えをやり直す
  EXPECT_TRUE(power_.SetAudioPower(false));
  EXPECT_EQ(
    TakeCalls(),
    (Calls{Write(IOE1_AUDIO_PWR_EN_PIN, LOW), Mode(IOE1_AUDIO_PWR_EN_PIN, OUTPUT)}));
  EXPECT_EQ(fake::state().ioe1_output_reg & Bit(IOE1_AUDIO_PWR_EN_PIN), 0);
}

TEST_F(BoardPowerTest, SetL3bWritesL3bPin)
{
  InitAndClearCalls();

  EXPECT_TRUE(power_.SetL3b(false));
  EXPECT_EQ(TakeCalls(), (Calls{Write(IOE1_L3B_EN_PIN, LOW), Mode(IOE1_L3B_EN_PIN, OUTPUT)}));
  EXPECT_EQ(fake::state().ioe1_output_reg & Bit(IOE1_L3B_EN_PIN), 0);

  EXPECT_TRUE(power_.SetL3b(true));
  EXPECT_NE(fake::state().ioe1_output_reg & Bit(IOE1_L3B_EN_PIN), 0);
}

TEST_F(BoardPowerTest, WriteFailureSkipsOutputSwitch)
{
  InitAndClearCalls();
  fake::state().ioe1_fail = {WriteOf(IOE1_AUDIO_PWR_EN_PIN)};

  EXPECT_FALSE(power_.SetAudioPower(true));
  EXPECT_EQ(TakeCalls(), Calls{Write(IOE1_AUDIO_PWR_EN_PIN, HIGH)});
}

TEST_F(BoardPowerTest, OutputSwitchFailureReturnsFalse)
{
  InitAndClearCalls();
  fake::state().ioe1_fail = {ModeOf(IOE1_AUDIO_PWR_EN_PIN)};

  EXPECT_FALSE(power_.SetAudioPower(true));
}

TEST_F(BoardPowerTest, SpeakerAmpSwitchesToOutputOnlyOnce)
{
  InitAndClearCalls();

  EXPECT_TRUE(power_.SetSpeakerAmp(true));
  EXPECT_EQ(
    TakeCalls(), (Calls{Write(IOE1_SPK_PWR_EN_PIN, HIGH), Mode(IOE1_SPK_PWR_EN_PIN, OUTPUT)}));

  // 鳴らすたびに呼ばれるので、2 回目からは値を書くだけ
  EXPECT_TRUE(power_.SetSpeakerAmp(false));
  EXPECT_EQ(TakeCalls(), Calls{Write(IOE1_SPK_PWR_EN_PIN, LOW)});
  EXPECT_TRUE(power_.SetSpeakerAmp(true));
  EXPECT_EQ(TakeCalls(), Calls{Write(IOE1_SPK_PWR_EN_PIN, HIGH)});
  EXPECT_NE(fake::state().ioe1_output_reg & Bit(IOE1_SPK_PWR_EN_PIN), 0);
}

TEST_F(BoardPowerTest, SpeakerAmpRetriesOutputSwitchAfterFailure)
{
  InitAndClearCalls();
  fake::state().ioe1_fail = {ModeOf(IOE1_SPK_PWR_EN_PIN)};
  EXPECT_FALSE(power_.SetSpeakerAmp(true));
  fake::state().ioe1_fail.clear();
  TakeCalls();

  // 切り替えに失敗したピンは、次に呼ばれたときに切り替え直す
  EXPECT_TRUE(power_.SetSpeakerAmp(true));
  EXPECT_EQ(
    TakeCalls(), (Calls{Write(IOE1_SPK_PWR_EN_PIN, HIGH), Mode(IOE1_SPK_PWR_EN_PIN, OUTPUT)}));
  EXPECT_TRUE(power_.SetSpeakerAmp(false));
  EXPECT_EQ(TakeCalls(), Calls{Write(IOE1_SPK_PWR_EN_PIN, LOW)});
}

// ---- 液晶とタッチ ----

TEST_F(BoardPowerTest, LcdPowerOnWritesPowerPin)
{
  InitAndClearCalls();

  EXPECT_TRUE(power_.SetLcdPower(true));
  EXPECT_EQ(
    TakeCalls(), (Calls{Write(IOE1_LCD_PWR_EN_PIN, HIGH), Mode(IOE1_LCD_PWR_EN_PIN, OUTPUT)}));
}

TEST_F(BoardPowerTest, LcdPowerOffAssertsResetFirst)
{
  InitAndClearCalls();
  ASSERT_TRUE(power_.SetLcdPower(true));
  ASSERT_TRUE(power_.SetLcdReset(false));
  TakeCalls();

  // リセットを HIGH のまま電源を切ると、リセットの線から液晶へ電流が回り込む
  EXPECT_TRUE(power_.SetLcdPower(false));
  const Calls expected = {
    Write(IOE1_LCD_RST_PIN, LOW),
    Mode(IOE1_LCD_RST_PIN, OUTPUT_OPEN_DRAIN),
    Write(IOE1_LCD_PWR_EN_PIN, LOW),
    Mode(IOE1_LCD_PWR_EN_PIN, OUTPUT),
  };
  EXPECT_EQ(TakeCalls(), expected);
  EXPECT_EQ(fake::state().ioe1_output_reg & Bit(IOE1_LCD_RST_PIN), 0);
  EXPECT_EQ(fake::state().ioe1_output_reg & Bit(IOE1_LCD_PWR_EN_PIN), 0);
}

TEST_F(BoardPowerTest, LcdPowerOffStillCutsPowerWhenResetFails)
{
  InitAndClearCalls();
  ASSERT_TRUE(power_.SetLcdPower(true));
  fake::state().ioe1_fail = {WriteOf(IOE1_LCD_RST_PIN)};

  EXPECT_FALSE(power_.SetLcdPower(false));
  EXPECT_EQ(fake::state().ioe1_output_reg & Bit(IOE1_LCD_PWR_EN_PIN), 0);
}

TEST_F(BoardPowerTest, LcdPowerOffFailsWhenPowerPinFails)
{
  InitAndClearCalls();
  ASSERT_TRUE(power_.SetLcdPower(true));
  fake::state().ioe1_fail = {WriteOf(IOE1_LCD_PWR_EN_PIN)};

  EXPECT_FALSE(power_.SetLcdPower(false));
  // リセットは掛かっている
  EXPECT_EQ(fake::state().ioe1_output_reg & Bit(IOE1_LCD_RST_PIN), 0);
  EXPECT_NE(fake::state().ioe1_mode_reg & Bit(IOE1_LCD_RST_PIN), 0);
}

TEST_F(BoardPowerTest, LcdResetDrivesOpenDrain)
{
  InitAndClearCalls();

  // 真でリセット（LOW）
  EXPECT_TRUE(power_.SetLcdReset(true));
  EXPECT_EQ(
    TakeCalls(),
    (Calls{Write(IOE1_LCD_RST_PIN, LOW), Mode(IOE1_LCD_RST_PIN, OUTPUT_OPEN_DRAIN)}));
  EXPECT_EQ(fake::state().ioe1_output_reg & Bit(IOE1_LCD_RST_PIN), 0);
  EXPECT_NE(fake::state().ioe1_mode_reg & Bit(IOE1_LCD_RST_PIN), 0);
  EXPECT_NE(fake::state().ioe1_open_drain & Bit(IOE1_LCD_RST_PIN), 0);

  EXPECT_TRUE(power_.SetLcdReset(false));
  EXPECT_EQ(
    TakeCalls(),
    (Calls{Write(IOE1_LCD_RST_PIN, HIGH), Mode(IOE1_LCD_RST_PIN, OUTPUT_OPEN_DRAIN)}));
  EXPECT_NE(fake::state().ioe1_output_reg & Bit(IOE1_LCD_RST_PIN), 0);
  EXPECT_NE(fake::state().ioe1_open_drain & Bit(IOE1_LCD_RST_PIN), 0);
}

TEST_F(BoardPowerTest, TouchResetDrivesOpenDrain)
{
  InitAndClearCalls();

  EXPECT_TRUE(power_.SetTouchReset(true));
  EXPECT_EQ(
    TakeCalls(),
    (Calls{Write(IOE1_TOUCH_RST_PIN, LOW), Mode(IOE1_TOUCH_RST_PIN, OUTPUT_OPEN_DRAIN)}));
  EXPECT_EQ(fake::state().ioe1_output_reg & Bit(IOE1_TOUCH_RST_PIN), 0);
  EXPECT_NE(fake::state().ioe1_open_drain & Bit(IOE1_TOUCH_RST_PIN), 0);

  EXPECT_TRUE(power_.SetTouchReset(false));
  EXPECT_EQ(
    TakeCalls(),
    (Calls{Write(IOE1_TOUCH_RST_PIN, HIGH), Mode(IOE1_TOUCH_RST_PIN, OUTPUT_OPEN_DRAIN)}));
  EXPECT_NE(fake::state().ioe1_output_reg & Bit(IOE1_TOUCH_RST_PIN), 0);
  EXPECT_NE(fake::state().ioe1_open_drain & Bit(IOE1_TOUCH_RST_PIN), 0);
}

TEST_F(BoardPowerTest, ResetFailureReturnsFalse)
{
  InitAndClearCalls();
  fake::state().ioe1_fail = {ModeOf(IOE1_LCD_RST_PIN), WriteOf(IOE1_TOUCH_RST_PIN)};

  EXPECT_FALSE(power_.SetLcdReset(true));
  EXPECT_FALSE(power_.SetTouchReset(true));
}

// ---- バックライト ----

TEST_F(BoardPowerTest, BacklightSetsFrequencyDutyThenPushPull)
{
  InitAndClearCalls();

  EXPECT_TRUE(power_.SetBacklight(60));

  const Calls expected = {
    "ioe1.setPwmFrequency(" + std::to_string(LCD_BL_PWM_HZ) + ")",
    "ioe1.setPwmDuty(" + std::to_string(IOE1_LCD_BL_PWM_CH) + ",60)",
    "ioe1.setDriveMode(" + std::to_string(IOE1_LCD_BL_PWM_PIN) + "," +
    std::to_string(M5IOE1_DRIVE_PUSHPULL) + ")",
  };
  EXPECT_EQ(TakeCalls(), expected);
  const fake::State & s = fake::state();
  EXPECT_EQ(s.pwm_frequency, LCD_BL_PWM_HZ);
  EXPECT_EQ(s.pwm_channel, IOE1_LCD_BL_PWM_CH);
  EXPECT_EQ(s.pwm_duty, 60);
  EXPECT_FALSE(s.pwm_polarity);
  EXPECT_TRUE(s.pwm_enable);
  EXPECT_EQ(s.drive_mode_pin, IOE1_LCD_BL_PWM_PIN);
  EXPECT_EQ(s.drive_mode, M5IOE1_DRIVE_PUSHPULL);
}

TEST_F(BoardPowerTest, BacklightClampsTo100)
{
  InitAndClearCalls();

  EXPECT_TRUE(power_.SetBacklight(200));

  EXPECT_EQ(fake::state().pwm_duty, 100);
  EXPECT_TRUE(fake::state().pwm_enable);
}

TEST_F(BoardPowerTest, BacklightZeroStopsPwm)
{
  InitAndClearCalls();
  ASSERT_TRUE(power_.SetBacklight(80));

  EXPECT_TRUE(power_.SetBacklight(0));

  EXPECT_EQ(fake::state().pwm_duty, 0);
  EXPECT_FALSE(fake::state().pwm_enable);
}

TEST_F(BoardPowerTest, BacklightStopsAtFirstFailure)
{
  InitAndClearCalls();

  fake::state().ioe1_fail = {"setPwmFrequency"};
  EXPECT_FALSE(power_.SetBacklight(50));
  EXPECT_EQ(fake::CountCalls("ioe1.setPwmDuty"), 0);
  EXPECT_EQ(fake::CountCalls("ioe1.setDriveMode"), 0);
  TakeCalls();

  fake::state().ioe1_fail = {"setPwmDuty"};
  EXPECT_FALSE(power_.SetBacklight(50));
  EXPECT_EQ(fake::CountCalls("ioe1.setPwmFrequency"), 1);
  EXPECT_EQ(fake::CountCalls("ioe1.setDriveMode"), 0);
  TakeCalls();

  fake::state().ioe1_fail = {"setDriveMode"};
  EXPECT_FALSE(power_.SetBacklight(50));
  EXPECT_EQ(fake::CountCalls("ioe1.setPwmDuty"), 1);
}

// ---- microSD の検出 ----

TEST_F(BoardPowerTest, SdDetectReadsLowAsInserted)
{
  InitAndClearCalls();
  fake::state().ioe1_input = static_cast<uint16_t>(~Bit(IOE1_SD_DETECT_PIN));
  bool inserted = false;

  EXPECT_TRUE(power_.ReadSdDetect(&inserted));

  EXPECT_TRUE(inserted);
  // カードが無いときにピンが浮かないよう、プルアップを付けてから読む
  EXPECT_EQ(
    TakeCalls(), (Calls{Mode(IOE1_SD_DETECT_PIN, INPUT_PULLUP), Read(IOE1_SD_DETECT_PIN)}));
  EXPECT_NE(fake::state().ioe1_pullup & Bit(IOE1_SD_DETECT_PIN), 0);
  EXPECT_EQ(fake::state().ioe1_mode_reg & Bit(IOE1_SD_DETECT_PIN), 0);
}

TEST_F(BoardPowerTest, SdDetectReadsHighAsNotInserted)
{
  InitAndClearCalls();
  fake::state().ioe1_input = Bit(IOE1_SD_DETECT_PIN);
  bool inserted = true;

  EXPECT_TRUE(power_.ReadSdDetect(&inserted));

  EXPECT_FALSE(inserted);
}

TEST_F(BoardPowerTest, SdDetectRejectsNull)
{
  InitAndClearCalls();

  EXPECT_FALSE(power_.ReadSdDetect(nullptr));
  EXPECT_TRUE(fake::state().calls.empty());
}

TEST_F(BoardPowerTest, SdDetectFailureLeavesResultUntouched)
{
  InitAndClearCalls();
  fake::state().ioe1_input = 0;
  bool inserted = false;

  fake::state().ioe1_fail = {ModeOf(IOE1_SD_DETECT_PIN)};
  EXPECT_FALSE(power_.ReadSdDetect(&inserted));
  EXPECT_FALSE(inserted);
  EXPECT_EQ(fake::CountCalls("ioe1.digitalRead"), 0);

  fake::state().ioe1_fail = {ReadOf(IOE1_SD_DETECT_PIN)};
  EXPECT_FALSE(power_.ReadSdDetect(&inserted));
  EXPECT_FALSE(inserted);
}

// ---- 排他 ----

TEST_F(BoardPowerTest, HoldsMutexDuringIoExpanderAccess)
{
  InitAndClearCalls();
  bool inserted = false;

  EXPECT_TRUE(power_.SetL3b(true));
  EXPECT_TRUE(power_.SetAudioPower(true));
  EXPECT_TRUE(power_.SetSpeakerAmp(true));
  EXPECT_TRUE(power_.SetLcdPower(true));
  EXPECT_TRUE(power_.SetLcdReset(false));
  EXPECT_TRUE(power_.SetBacklight(100));
  EXPECT_TRUE(power_.SetTouchReset(false));
  EXPECT_TRUE(power_.ReadSdDetect(&inserted));
  EXPECT_TRUE(power_.SetLcdPower(false));

  EXPECT_EQ(fake::state().mutexes_created, 1);
  // Init の中の L3B の書き込みも含めて、取らずに触った回数
  EXPECT_EQ(fake::state().ioe1_unlocked_calls, 0);
  EXPECT_EQ(fake::state().mutexes_held, 0);
}

TEST_F(BoardPowerTest, ReleasesMutexAfterFailures)
{
  InitAndClearCalls();
  bool inserted = false;
  fake::state().ioe1_fail = {
    WriteOf(IOE1_L3B_EN_PIN), ModeOf(IOE1_AUDIO_PWR_EN_PIN), WriteOf(IOE1_SPK_PWR_EN_PIN),
    WriteOf(IOE1_LCD_PWR_EN_PIN), WriteOf(IOE1_LCD_RST_PIN), WriteOf(IOE1_TOUCH_RST_PIN),
    ModeOf(IOE1_SD_DETECT_PIN), "setPwmFrequency",
  };

  // 取ったまま抜けると、次の呼び出しで fake が例外を投げる
  EXPECT_FALSE(power_.SetL3b(true));
  EXPECT_FALSE(power_.SetAudioPower(true));
  EXPECT_FALSE(power_.SetSpeakerAmp(true));
  EXPECT_FALSE(power_.SetLcdPower(true));
  EXPECT_FALSE(power_.SetLcdPower(false));
  EXPECT_FALSE(power_.SetLcdReset(true));
  EXPECT_FALSE(power_.SetBacklight(50));
  EXPECT_FALSE(power_.SetTouchReset(true));
  EXPECT_FALSE(power_.ReadSdDetect(&inserted));

  EXPECT_EQ(fake::state().mutexes_held, 0);
  EXPECT_EQ(fake::state().ioe1_unlocked_calls, 0);
}

TEST_F(BoardPowerTest, WorksWithoutMutex)
{
  fake::state().mutex_create_fails = true;
  bool inserted = false;

  // 排他が作れなくても、起動を止めない
  const BoardPowerReport report = power_.Init();

  EXPECT_EQ(report.l3b_on_us, 0);
  EXPECT_EQ(fake::state().mutexes_created, 0);
  EXPECT_TRUE(power_.SetAudioPower(true));
  EXPECT_TRUE(power_.SetLcdReset(true));
  EXPECT_TRUE(power_.SetBacklight(30));
  EXPECT_TRUE(power_.ReadSdDetect(&inserted));
  EXPECT_NE(fake::state().ioe1_output_reg & Bit(IOE1_AUDIO_PWR_EN_PIN), 0);
}

}  // namespace
