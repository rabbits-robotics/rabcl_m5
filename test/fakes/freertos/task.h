// fake: freertos/task.h（ユニットテスト用。待つ関数と、タスクを作る関数。
// vTaskDelay は、待たずに、偽の時計を進める。xTaskCreate は、関数を覚えるだけで、走らせない。
// 覚えた関数は、テストが fake::RunTasks() で走らせる）
#ifndef FAKES__FREERTOS__TASK_H_
#define FAKES__FREERTOS__TASK_H_

#include <cstdint>

#include "freertos/FreeRTOS.h"

typedef struct FakeTask * TaskHandle_t;
typedef void (* TaskFunction_t)(void *);

void vTaskDelay(TickType_t ticks);
BaseType_t xTaskCreate(
  TaskFunction_t function, const char * name, uint32_t stack_depth, void * arg,
  UBaseType_t priority, TaskHandle_t * handle);
void vTaskDelete(TaskHandle_t task);
// nullptr は、呼んだ側のタスク
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task);
// 見つかるのは、LVGL のタスク（"taskLVGL"。lvgl_port_init のあと）だけ
TaskHandle_t xTaskGetHandle(const char * name);

#endif  // FAKES__FREERTOS__TASK_H_
