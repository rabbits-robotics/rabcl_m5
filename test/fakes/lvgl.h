// fake: lvgl.h（ユニットテスト用。画面と入力の型と、画面の向きを決める関数だけ）
#ifndef FAKES__LVGL_H_
#define FAKES__LVGL_H_

struct lv_display_t
{
  int unused;
};

struct lv_indev_t
{
  int unused;
};

// 0 を、設定していないことの印にする
typedef enum
{
  LV_COLOR_FORMAT_UNKNOWN = 0,
  LV_COLOR_FORMAT_RGB565 = 0x12,
} lv_color_format_t;

typedef enum
{
  LV_DISPLAY_ROTATION_0 = 0,
  LV_DISPLAY_ROTATION_90,
  LV_DISPLAY_ROTATION_180,
  LV_DISPLAY_ROTATION_270,
} lv_display_rotation_t;

void lv_display_set_rotation(lv_display_t * disp, lv_display_rotation_t rotation);

#endif  // FAKES__LVGL_H_
