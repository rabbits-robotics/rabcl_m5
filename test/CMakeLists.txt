# rabcl_m5 のホスト側ユニットテスト
#   cmake -S test -B build && cmake --build build && ctest --test-dir build --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(rabcl_m5_test CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

set(RABCL_M5_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_executable(rabcl_m5_test
  ${RABCL_M5_DIR}/src/corep4x/board_power.cpp
  ${RABCL_M5_DIR}/src/corep4x/display.cpp
  ${RABCL_M5_DIR}/src/corep4x/display_ui.cpp
  ${RABCL_M5_DIR}/src/corep4x/touch.cpp
  fakes/fake_state.cpp
  test_board_power.cpp
  test_display.cpp
  test_display_ui.cpp
  test_touch.cpp
)
# fakes を先頭に置き、本物の ESP-IDF と M5Stack のライブラリのヘッダの代わりに差し替える
target_include_directories(rabcl_m5_test PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/fakes
  ${RABCL_M5_DIR}/include
)
target_link_libraries(rabcl_m5_test PRIVATE GTest::gtest_main)

enable_testing()
include(GoogleTest)
gtest_discover_tests(rabcl_m5_test)
