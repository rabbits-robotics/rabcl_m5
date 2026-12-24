cmake_minimum_required(VERSION 3.16.0)
# 親ディレクトリ（rabcl_m5 本体）と、その中の M5Stack のライブラリを、コンポーネントとして拾う
# （PlatformIO は src/ を EXTRA_COMPONENT_DIRS で渡してくるので、上書きせず追加する）
list(APPEND EXTRA_COMPONENT_DIRS
  "${CMAKE_CURRENT_LIST_DIR}/../.."
  "${CMAKE_CURRENT_LIST_DIR}/../../third_party")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(corep4x_display_ui)
