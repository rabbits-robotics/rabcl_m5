#include "fake_state.hpp"

#include <memory>
#include <stdexcept>

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

struct FakeMutex
{
  bool held = false;
};

namespace
{

fake::State g_state;
i2c_master_bus_t g_bus;
std::vector<std::unique_ptr<FakeMutex>> g_mutexes;

std::string Call(const std::string & name, int a)
{
  return name + "(" + std::to_string(a) + ")";
}

std::string Call(const std::string & name, int a, int b)
{
  return name + "(" + std::to_string(a) + "," + std::to_string(b) + ")";
}

// IO エキスパンダの読み書きの共通の入り口。記録し、排他の取り忘れを数え、仕込まれた失敗を返す
m5ioe1_err_t Ioe1Access(const std::string & record, const std::string & fail_key)
{
  fake::State & s = g_state;
  s.calls.push_back("ioe1." + record);
  if (s.mutexes_created > 0 && s.mutexes_held == 0) {
    ++s.ioe1_unlocked_calls;
  }
  if (!s.ioe1_begun) {
    return M5IOE1_ERR_NOT_INIT;
  }
  if (s.ioe1_fail.count(fail_key) != 0) {
    return s.ioe1_error;
  }
  return M5IOE1_OK;
}

uint16_t Bit(uint8_t pin)
{
  return static_cast<uint16_t>(1U << pin);
}

}  // namespace

namespace fake
{

State & state()
{
  return g_state;
}

void Reset()
{
  g_state = State();
  g_mutexes.clear();
}

int CountCalls(const std::string & prefix)
{
  int count = 0;
  for (const std::string & call : g_state.calls) {
    if (call.compare(0, prefix.size(), prefix) == 0) {
      ++count;
    }
  }
  return count;
}

}  // namespace fake

// ---- esp_timer / FreeRTOS ----

int64_t esp_timer_get_time(void)
{
  return g_state.now_us;
}

void vTaskDelay(TickType_t ticks)
{
  g_state.calls.push_back(Call("vTaskDelay", static_cast<int>(ticks)));
  g_state.now_us += static_cast<int64_t>(ticks) * 1000000 / configTICK_RATE_HZ;
}

SemaphoreHandle_t xSemaphoreCreateMutex(void)
{
  if (g_state.mutex_create_fails) {
    return nullptr;
  }
  ++g_state.mutexes_created;
  g_mutexes.push_back(std::make_unique<FakeMutex>());
  return g_mutexes.back().get();
}

BaseType_t xSemaphoreTake(SemaphoreHandle_t mutex, TickType_t)
{
  if (mutex == nullptr || mutex->held) {
    throw std::logic_error("xSemaphoreTake: null, or taken while held");
  }
  mutex->held = true;
  ++g_state.mutexes_held;
  return pdTRUE;
}

BaseType_t xSemaphoreGive(SemaphoreHandle_t mutex)
{
  if (mutex == nullptr || !mutex->held) {
    throw std::logic_error("xSemaphoreGive: null, or given while not held");
  }
  mutex->held = false;
  --g_state.mutexes_held;
  return pdTRUE;
}

// ---- I2C ----

esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t * config, i2c_master_bus_handle_t * bus)
{
  g_state.calls.push_back("i2c_new_master_bus");
  g_state.bus_config = *config;
  if (g_state.new_bus_result != ESP_OK) {
    return g_state.new_bus_result;
  }
  *bus = &g_bus;
  return ESP_OK;
}

// ---- M5IOE1 ----

m5ioe1_err_t M5IOE1::begin(
  i2c_master_bus_handle_t bus, uint8_t addr, uint32_t speed, m5ioe1_int_mode_t intMode)
{
  fake::State & s = g_state;
  s.calls.push_back("ioe1.begin");
  s.ioe1_bus = bus;
  s.ioe1_addr = addr;
  s.ioe1_speed = speed;
  s.ioe1_int_mode = intMode;
  if (s.ioe1_begin_failures != 0) {
    if (s.ioe1_begin_failures > 0) {
      --s.ioe1_begin_failures;
    }
    s.ioe1_begun = false;
    return s.ioe1_error;
  }
  s.ioe1_begun = true;
  return M5IOE1_OK;
}

void M5IOE1::pinModeWithRes(uint8_t pin, uint8_t mode, m5ioe1_err_t * err)
{
  *err = Ioe1Access(Call("pinMode", pin, mode), Call("pinMode", pin));
  if (*err != M5IOE1_OK) {
    return;
  }
  fake::State & s = g_state;
  // 本物と同じく、OUTPUT はプッシュプルに戻す
  s.ioe1_mode_reg &= static_cast<uint16_t>(~Bit(pin));
  s.ioe1_open_drain &= static_cast<uint16_t>(~Bit(pin));
  s.ioe1_pullup &= static_cast<uint16_t>(~Bit(pin));
  if (mode == OUTPUT || mode == OUTPUT_OPEN_DRAIN) {
    s.ioe1_mode_reg |= Bit(pin);
  }
  if (mode == OUTPUT_OPEN_DRAIN) {
    s.ioe1_open_drain |= Bit(pin);
  }
  if (mode == INPUT_PULLUP) {
    s.ioe1_pullup |= Bit(pin);
  }
}

void M5IOE1::digitalWriteWithRes(uint8_t pin, uint8_t value, m5ioe1_err_t * err)
{
  *err = Ioe1Access(Call("digitalWrite", pin, value), Call("digitalWrite", pin));
  if (*err != M5IOE1_OK) {
    return;
  }
  if (value != LOW) {
    g_state.ioe1_output_reg |= Bit(pin);
  } else {
    g_state.ioe1_output_reg &= static_cast<uint16_t>(~Bit(pin));
  }
}

int M5IOE1::digitalReadWithRes(uint8_t pin, m5ioe1_err_t * err)
{
  *err = Ioe1Access(Call("digitalRead", pin), Call("digitalRead", pin));
  if (*err != M5IOE1_OK) {
    return -1;
  }
  return (g_state.ioe1_input & Bit(pin)) != 0 ? HIGH : LOW;
}

m5ioe1_err_t M5IOE1::setDriveMode(uint8_t pin, uint8_t driveMode)
{
  const m5ioe1_err_t err = Ioe1Access(Call("setDriveMode", pin, driveMode), "setDriveMode");
  if (err == M5IOE1_OK) {
    g_state.drive_mode_pin = pin;
    g_state.drive_mode = driveMode;
  }
  return err;
}

m5ioe1_err_t M5IOE1::setPwmFrequency(uint16_t frequency)
{
  const m5ioe1_err_t err = Ioe1Access(Call("setPwmFrequency", frequency), "setPwmFrequency");
  if (err == M5IOE1_OK) {
    g_state.pwm_frequency = frequency;
  }
  return err;
}

m5ioe1_err_t M5IOE1::setPwmDuty(uint8_t channel, uint8_t duty, bool polarity, bool enable)
{
  const m5ioe1_err_t err = Ioe1Access(Call("setPwmDuty", channel, duty), "setPwmDuty");
  if (err == M5IOE1_OK) {
    g_state.pwm_channel = channel;
    g_state.pwm_duty = duty;
    g_state.pwm_polarity = polarity;
    g_state.pwm_enable = enable;
  }
  return err;
}

m5ioe1_err_t M5IOE1::getModeReg(uint16_t * reg)
{
  g_state.calls.push_back("ioe1.getModeReg");
  if (!g_state.ioe1_begun) {
    return M5IOE1_ERR_NOT_INIT;
  }
  if (g_state.ioe1_fail.count("getModeReg") != 0) {
    return g_state.ioe1_error;
  }
  *reg = g_state.ioe1_mode_reg;
  return M5IOE1_OK;
}

m5ioe1_err_t M5IOE1::getOutputReg(uint16_t * reg)
{
  g_state.calls.push_back("ioe1.getOutputReg");
  if (!g_state.ioe1_begun) {
    return M5IOE1_ERR_NOT_INIT;
  }
  if (g_state.ioe1_fail.count("getOutputReg") != 0) {
    return g_state.ioe1_error;
  }
  *reg = g_state.ioe1_output_reg;
  return M5IOE1_OK;
}

// ---- M5PM1 ----

m5pm1_err_t M5PM1::begin(i2c_master_bus_handle_t bus, uint8_t addr, uint32_t speed)
{
  g_state.calls.push_back("pm1.begin");
  g_state.pm1_bus = bus;
  g_state.pm1_addr = addr;
  g_state.pm1_speed = speed;
  return g_state.pm1_begin_result;
}

m5pm1_err_t M5PM1::wdtSet(uint8_t timeout_sec)
{
  g_state.calls.push_back(Call("pm1.wdtSet", timeout_sec));
  return M5PM1_OK;
}

// ---- esp_lcd（I2C の口）、タッチのドライバ ----

namespace
{

esp_lcd_panel_io_t g_panel_io;
esp_lcd_touch_t g_touch;

}  // namespace

esp_err_t esp_lcd_new_panel_io_i2c(
  i2c_master_bus_handle_t bus, const esp_lcd_panel_io_i2c_config_t * io_config,
  esp_lcd_panel_io_handle_t * ret_io)
{
  g_state.calls.push_back("esp_lcd_new_panel_io_i2c");
  g_state.panel_io_bus = bus;
  g_state.panel_io_config = *io_config;
  if (g_state.panel_io_result != ESP_OK) {
    return g_state.panel_io_result;
  }
  ++g_state.panel_ios_alive;
  *ret_io = &g_panel_io;
  return ESP_OK;
}

esp_err_t esp_lcd_panel_io_del(esp_lcd_panel_io_handle_t)
{
  g_state.calls.push_back("esp_lcd_panel_io_del");
  --g_state.panel_ios_alive;
  return ESP_OK;
}

esp_err_t esp_lcd_touch_new_i2c_cst3xx(
  const esp_lcd_panel_io_handle_t io, const esp_lcd_touch_config_t * config,
  esp_lcd_touch_handle_t * out_touch)
{
  g_state.calls.push_back("esp_lcd_touch_new_i2c_cst3xx");
  g_state.touch_io = io;
  g_state.touch_config = *config;
  if (g_state.touch_new_result != ESP_OK) {
    return g_state.touch_new_result;
  }
  *out_touch = g_state.touch_new_returns_null ? nullptr : &g_touch;
  return ESP_OK;
}
