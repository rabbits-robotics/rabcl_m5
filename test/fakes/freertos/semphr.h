// fake: freertos/semphr.h（ユニットテスト用。ミューテックスだけ。待ちはしない。
// 取ったまま取り直す、取っていないのに放す、取ったまま消す、のどれも、テストを失敗にする（std::logic_error を投げる））
#ifndef FAKES__FREERTOS__SEMPHR_H_
#define FAKES__FREERTOS__SEMPHR_H_

#include "freertos/FreeRTOS.h"

typedef struct FakeMutex * SemaphoreHandle_t;

SemaphoreHandle_t xSemaphoreCreateMutex(void);
BaseType_t xSemaphoreTake(SemaphoreHandle_t mutex, TickType_t ticks_to_wait);
BaseType_t xSemaphoreGive(SemaphoreHandle_t mutex);
void vSemaphoreDelete(SemaphoreHandle_t mutex);

#endif  // FAKES__FREERTOS__SEMPHR_H_
