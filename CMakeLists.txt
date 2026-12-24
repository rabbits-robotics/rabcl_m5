# M5Stack のライブラリ（M5IOE1、M5PM1）と、製品の IC のドライバの写しは third_party/ にある。
# 使う側のプロジェクトが、EXTRA_COMPONENT_DIRS に third_party/ を足す
idf_component_register(
  SRCS
    src/corep4x/board_power.cpp
    src/corep4x/display.cpp
    src/corep4x/display_ui.cpp
    src/corep4x/touch.cpp
  INCLUDE_DIRS include
  REQUIRES
    M5IOE1 M5PM1 esp_driver_i2c esp_driver_gpio esp_timer
    esp_lcd esp_lcd_st7102 esp_lcd_touch_cst3xx
    esp_lcd_touch esp_lvgl_port lvgl)
