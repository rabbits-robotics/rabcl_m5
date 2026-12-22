// fake: freertos/task.h（ユニットテスト用。待つ関数だけ。待たずに、偽の時計を進める）
#ifndef FAKES__FREERTOS__TASK_H_
#define FAKES__FREERTOS__TASK_H_

#include "freertos/FreeRTOS.h"

void vTaskDelay(TickType_t ticks);

#endif  // FAKES__FREERTOS__TASK_H_
