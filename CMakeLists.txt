# M5IOE1 と M5PM1 は third_party/ にある。使う側のプロジェクトが、EXTRA_COMPONENT_DIRS に third_party/ を足す
idf_component_register(
  SRCS
    src/corep4x/board_power.cpp
  INCLUDE_DIRS include
  REQUIRES
    M5IOE1 M5PM1 esp_driver_i2c esp_driver_gpio esp_timer)
