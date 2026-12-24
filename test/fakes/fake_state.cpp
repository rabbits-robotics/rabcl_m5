#include "fake_state.hpp"

#include <cstring>
#include <memory>
#include <stdexcept>

#include "esp_lcd_panel_ops.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

struct FakeMutex
{
  bool held = false;
  bool deleted = false;
};

struct FakeTask
{
  TaskFunction_t function = nullptr;
  void * arg = nullptr;
  bool ran = false;
};

struct ldo_regulator_channel_t
{
  int unused;
};

struct esp_lcd_dsi_bus_t
{
  int unused;
};

namespace
{

fake::State g_state;
i2c_master_bus_t g_bus;
std::vector<std::unique_ptr<FakeMutex>> g_mutexes;
std::vector<std::unique_ptr<FakeTask>> g_tasks;
FakeTask g_lvgl_task;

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
  g_tasks.clear();
}

void RunTasks()
{
  // 走らせている間にタスクが作られてもよいように、添え字で回す
  for (size_t i = 0; i < g_tasks.size(); ++i) {
    if (!g_tasks[i]->ran) {
      g_tasks[i]->ran = true;
      g_tasks[i]->function(g_tasks[i]->arg);
    }
  }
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
  if (mutex == nullptr || mutex->held || mutex->deleted) {
    throw std::logic_error("xSemaphoreTake: null, deleted, or taken while held");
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

void vSemaphoreDelete(SemaphoreHandle_t mutex)
{
  if (mutex == nullptr || mutex->held || mutex->deleted) {
    throw std::logic_error("vSemaphoreDelete: null, deleted twice, or deleted while held");
  }
  mutex->deleted = true;
  ++g_state.mutexes_deleted;
}

BaseType_t xTaskCreate(
  TaskFunction_t function, const char * name, uint32_t stack_depth, void * arg,
  UBaseType_t priority, TaskHandle_t * handle)
{
  g_state.calls.push_back("xTaskCreate");
  if (g_state.task_create_fails) {
    return pdFALSE;
  }
  fake::TaskRecord record;
  record.name = name;
  record.stack_depth = stack_depth;
  record.priority = priority;
  g_state.tasks.push_back(record);
  g_tasks.push_back(std::make_unique<FakeTask>());
  g_tasks.back()->function = function;
  g_tasks.back()->arg = arg;
  if (handle != nullptr) {
    *handle = g_tasks.back().get();
  }
  return pdPASS;
}

void vTaskDelete(TaskHandle_t)
{
  g_state.calls.push_back("vTaskDelete");
}

UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task)
{
  return task == &g_lvgl_task ? g_state.lvgl_stack_high_water : g_state.stack_high_water;
}

TaskHandle_t xTaskGetHandle(const char * name)
{
  const bool found =
    g_state.lvgl_running && !g_state.lvgl_task_missing && std::string(name) == "taskLVGL";
  return found ? &g_lvgl_task : nullptr;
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

// ---- 液晶（チップの中の LDO、MIPI DSI、パネル） ----

namespace
{

ldo_regulator_channel_t g_ldo;
esp_lcd_dsi_bus_t g_dsi_bus;
esp_lcd_panel_io_t g_dbi_io;
esp_lcd_panel_t g_panel;

// 記録して、仕込まれた失敗を返す
esp_err_t LcdCall(const std::string & name, const std::string & record)
{
  g_state.calls.push_back(record);
  const auto found = g_state.lcd_fail.find(name);
  return found != g_state.lcd_fail.end() ? found->second : ESP_OK;
}

esp_err_t LcdCall(const std::string & name)
{
  return LcdCall(name, name);
}

uint16_t PixelAt(const void * data, size_t index)
{
  uint16_t pixel = 0;
  std::memcpy(&pixel, static_cast<const uint8_t *>(data) + index * 2, sizeof(pixel));
  return pixel;
}

}  // namespace

esp_err_t esp_ldo_acquire_channel(
  const esp_ldo_channel_config_t * config, esp_ldo_channel_handle_t * out_handle)
{
  g_state.ldo_config = *config;
  const esp_err_t err = LcdCall("esp_ldo_acquire_channel");
  if (err != ESP_OK) {
    return err;
  }
  ++g_state.ldos_alive;
  *out_handle = &g_ldo;
  return ESP_OK;
}

esp_err_t esp_ldo_release_channel(esp_ldo_channel_handle_t)
{
  g_state.calls.push_back("esp_ldo_release_channel");
  --g_state.ldos_alive;
  return ESP_OK;
}

esp_err_t esp_lcd_new_dsi_bus(
  const esp_lcd_dsi_bus_config_t * bus_config, esp_lcd_dsi_bus_handle_t * ret_bus)
{
  g_state.dsi_bus_config = *bus_config;
  const esp_err_t err = LcdCall("esp_lcd_new_dsi_bus");
  if (err != ESP_OK) {
    return err;
  }
  ++g_state.dsi_buses_alive;
  g_state.dsi_bus = &g_dsi_bus;
  *ret_bus = &g_dsi_bus;
  return ESP_OK;
}

esp_err_t esp_lcd_del_dsi_bus(esp_lcd_dsi_bus_handle_t)
{
  g_state.calls.push_back("esp_lcd_del_dsi_bus");
  --g_state.dsi_buses_alive;
  return ESP_OK;
}

esp_err_t esp_lcd_new_panel_io_dbi(
  esp_lcd_dsi_bus_handle_t bus, const esp_lcd_dbi_io_config_t * io_config,
  esp_lcd_panel_io_handle_t * ret_io)
{
  g_state.dbi_bus = bus;
  g_state.dbi_io_config = *io_config;
  const esp_err_t err = LcdCall("esp_lcd_new_panel_io_dbi");
  if (err != ESP_OK) {
    return err;
  }
  ++g_state.panel_ios_alive;
  g_state.dbi_io = &g_dbi_io;
  *ret_io = &g_dbi_io;
  return ESP_OK;
}

esp_err_t esp_lcd_new_panel_st7102(
  const esp_lcd_panel_io_handle_t io, const esp_lcd_panel_dev_config_t * panel_dev_config,
  esp_lcd_panel_handle_t * ret_panel)
{
  g_state.st7102_io = io;
  g_state.st7102_dev_config = *panel_dev_config;
  if (panel_dev_config->vendor_config != nullptr) {
    g_state.st7102_vendor_config =
      *static_cast<const st7102_vendor_config_t *>(panel_dev_config->vendor_config);
    if (g_state.st7102_vendor_config.mipi_config.dpi_config != nullptr) {
      g_state.st7102_dpi_config = *g_state.st7102_vendor_config.mipi_config.dpi_config;
    }
  }
  const esp_err_t err = LcdCall("esp_lcd_new_panel_st7102");
  if (err != ESP_OK) {
    return err;
  }
  ++g_state.panels_alive;
  g_state.panel = &g_panel;
  *ret_panel = &g_panel;
  return ESP_OK;
}

esp_err_t esp_lcd_panel_reset(esp_lcd_panel_handle_t)
{
  return LcdCall("esp_lcd_panel_reset");
}

esp_err_t esp_lcd_panel_init(esp_lcd_panel_handle_t)
{
  return LcdCall("esp_lcd_panel_init");
}

esp_err_t esp_lcd_panel_disp_on_off(esp_lcd_panel_handle_t, bool on_off)
{
  const esp_err_t err =
    LcdCall("esp_lcd_panel_disp_on_off", Call("esp_lcd_panel_disp_on_off", on_off ? 1 : 0));
  if (err == ESP_OK) {
    g_state.panel_on = on_off;
  }
  return err;
}

esp_err_t esp_lcd_panel_del(esp_lcd_panel_handle_t)
{
  g_state.calls.push_back("esp_lcd_panel_del");
  --g_state.panels_alive;
  return ESP_OK;
}

esp_err_t esp_lcd_dpi_panel_get_frame_buffer(
  esp_lcd_panel_handle_t, uint32_t fb_num, void ** fb0, ...)
{
  g_state.frame_buffer_count = fb_num;
  const esp_err_t err = LcdCall("esp_lcd_dpi_panel_get_frame_buffer");
  if (err != ESP_OK) {
    return err;
  }
  const esp_lcd_video_timing_t & timing = g_state.st7102_dpi_config.video_timing;
  g_state.frame_buffer.assign(static_cast<size_t>(timing.h_size) * timing.v_size * 2, 0);
  *fb0 = g_state.frame_buffer.data();
  return ESP_OK;
}

esp_err_t esp_lcd_panel_draw_bitmap(
  esp_lcd_panel_handle_t panel, int x_start, int y_start, int x_end, int y_end,
  const void * color_data)
{
  fake::DrawRecord record;
  record.panel = panel;
  record.x_start = x_start;
  record.y_start = y_start;
  record.x_end = x_end;
  record.y_end = y_end;
  record.data = color_data;
  record.mutexes_held = g_state.mutexes_held;
  const size_t pixels = static_cast<size_t>(x_end - x_start) * static_cast<size_t>(y_end - y_start);
  if (color_data != nullptr && pixels > 0) {
    record.first_pixel = PixelAt(color_data, 0);
    record.last_pixel = PixelAt(color_data, pixels - 1);
  }
  g_state.draws.push_back(record);
  return LcdCall("esp_lcd_panel_draw_bitmap");
}

// ---- LVGL（esp_lvgl_port） ----

namespace
{

lv_display_t g_lv_display;
lv_indev_t g_lv_indev;

}  // namespace

esp_err_t lvgl_port_init(const lvgl_port_cfg_t * cfg)
{
  g_state.calls.push_back("lvgl_port_init");
  g_state.lvgl_port_config = *cfg;
  g_state.lvgl_running = g_state.lvgl_init_result == ESP_OK;
  return g_state.lvgl_init_result;
}

esp_err_t lvgl_port_deinit(void)
{
  g_state.calls.push_back("lvgl_port_deinit");
  g_state.lvgl_running = false;
  return ESP_OK;
}

bool lvgl_port_lock(uint32_t timeout_ms)
{
  g_state.calls.push_back(Call("lvgl_port_lock", static_cast<int>(timeout_ms)));
  if (g_state.lvgl_lock_fails) {
    return false;
  }
  ++g_state.lvgl_lock_depth;
  return true;
}

void lvgl_port_unlock(void)
{
  if (g_state.lvgl_lock_depth == 0) {
    throw std::logic_error("lvgl_port_unlock: given while not held");
  }
  g_state.calls.push_back("lvgl_port_unlock");
  --g_state.lvgl_lock_depth;
}

lv_display_t * lvgl_port_add_disp_dsi(
  const lvgl_port_display_cfg_t * disp_cfg, const lvgl_port_display_dsi_cfg_t * dsi_cfg)
{
  g_state.calls.push_back("lvgl_port_add_disp_dsi");
  g_state.lvgl_display_config = *disp_cfg;
  g_state.lvgl_dsi_config = *dsi_cfg;
  if (g_state.lvgl_add_display_fails) {
    return nullptr;
  }
  g_state.lvgl_display = &g_lv_display;
  return &g_lv_display;
}

lv_indev_t * lvgl_port_add_touch(const lvgl_port_touch_cfg_t * touch_cfg)
{
  g_state.calls.push_back("lvgl_port_add_touch");
  g_state.lvgl_touch_config = *touch_cfg;
  return g_state.lvgl_add_touch_fails ? nullptr : &g_lv_indev;
}

void lv_display_set_rotation(lv_display_t * disp, lv_display_rotation_t rotation)
{
  g_state.calls.push_back(Call("lv_display_set_rotation", static_cast<int>(rotation)));
  g_state.rotated_display = disp;
  g_state.rotation = rotation;
}
