// fake: esp_heap_caps.h（ユニットテスト用。確保する場所の印だけ。値は本物に合わせる）
#ifndef FAKES__ESP_HEAP_CAPS_H_
#define FAKES__ESP_HEAP_CAPS_H_

#define MALLOC_CAP_SPIRAM (1 << 10)
#define MALLOC_CAP_INTERNAL (1 << 11)
#define MALLOC_CAP_DEFAULT (1 << 12)

#endif  // FAKES__ESP_HEAP_CAPS_H_
