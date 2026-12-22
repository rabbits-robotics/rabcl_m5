# CoreP4X の電源の初期化とピンの表を rabcl_m5 に入れる（計画）

- 日付: 2026-12-22
- 設計: `docs/superpowers/specs/2026-12-22-corep4x-board-power-design.md`
- 進め方: テストを先に書き、落ちるのを見てから本体を入れる。動きは変えない

## 1. ライブラリの土台

- `LICENSE`（MIT、`Rabbits Robotics`）、`.gitignore`
- `third_party/M5IOE1`（1.0.9）、`third_party/M5PM1`（1.0.7）を submodule で足す
- `CMakeLists.txt`（ESP-IDF のコンポーネント。`REQUIRES` に M5IOE1、M5PM1、esp_driver_i2c、esp_driver_gpio、esp_timer）

## 2. ピンの表と `BoardPower`（PC のテスト）

- `include/rabcl_m5/corep4x/pins.hpp`: 製品の値をそのまま移す。名前空間は `rabcl_m5::corep4x`
- `include/rabcl_m5/corep4x/board_power.hpp`: 関数はいまと同じ
- `test/fakes/`: `M5IOE1.h`、`M5PM1.h`、`driver/gpio.h`、`driver/i2c_master.h`、`driver/i2c_types.h`、`hal/spi_types.h`、`esp_err.h`、`esp_timer.h`、`freertos/FreeRTOS.h`、`freertos/task.h`、`freertos/semphr.h`、`fake_state.hpp/.cpp`（レジスタの中身、呼ばれた順番の記録、失敗の仕込み、偽の時計、排他の取り忘れの検出）
- `test/test_board_power.cpp`: 設計書の「テスト（`BoardPower`）」の項目
- 空の `src/corep4x/board_power.cpp`（何もせず false を返す）でテストが落ちるのを見る → 本体を入れて通す
- 回し方: `cmake -S test -B build -G Ninja && cmake --build build && ctest --test-dir build --output-on-failure`

## 3. 例と CI

- `examples/corep4x_power/`: `platformio.ini`、`boards/m5stack-corep4x.json`、`sdkconfig.defaults`、`CMakeLists.txt`、`src/`。初期化の結果を表示し、microSD の検出を 1 秒ごとに表示する
- 手元で `pio run -d examples/corep4x_power` が通ること（何も取得していない状態から、M5IOE1 / M5PM1 の依存が解決されること）
- `.github/workflows/ci.yml`: PC のテストと、例のビルド（submodule を取得する）

## 4. 使う側の切り替え

- `components/rabcl_m5` を足し、`components/M5IOE1`、`components/M5PM1` をやめる。`CMakeLists.txt` に `EXTRA_COMPONENT_DIRS` を足す
- `src/board_power.hpp/.cpp` を消し、`src/board.hpp` はベース基板の側の値だけにする。`board::` を `rabcl_m5::corep4x::` に替える
- `corep4x`、`bringup_test` のビルドと、手元の単体テストが通ること
- README の構成の表を直す

## 5. 実機での確認

- 例を書き込んで、初期化の結果を見る
- 切り替える前と後のファームウェアで、起動の記録（`b`）の L3B の時刻を比べる
- 切り替えた後で、起動のロゴ、音声、タッチ、音量の調整、IMU の読み出し（`i 20`）を見る
- 結果を設計書に書き、README の例の表の「実機での確認」を直す
