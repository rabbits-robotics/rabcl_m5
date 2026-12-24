# rabcl_m5
[![CI](https://github.com/rabbits-robotics/rabcl_m5/actions/workflows/ci.yml/badge.svg)](https://github.com/rabbits-robotics/rabcl_m5/actions/workflows/ci.yml)

Rabbits Common Library for M5Stack。M5Stack の製品（本体）の中の配線と IC に依る処理（製品のピンの表、電源の初期化、周辺回路の電源とリセット、液晶とタッチの初期化、画面の UI を動かす LVGL のつなぎ込み）を、各ファームウェアから同じ形で使えるようにする ESP-IDF コンポーネント。
ESP-IDF 5.5（PlatformIO + [pioarduino](https://github.com/pioarduino/platform-espressif32)）で使う。

## 構成

| ディレクトリ | 内容 |
|---|---|
| `include/rabcl_m5/製品名/` / `src/製品名/` | ライブラリ本体（下の表）。製品ごとに、ディレクトリと名前空間（`rabcl_m5::製品名`）を分ける |
| `third_party/` | M5Stack のライブラリ（[M5PM1](https://github.com/m5stack/M5PM1)、[M5IOE1](https://github.com/m5stack/M5IOE1)）。submodule で版を固定している。製品の IC のドライバの写し（`esp_lcd_touch_cst3xx`、`esp_lcd_st7102`。製品の出荷時ファームウェアに同梱のもの、Apache-2.0）も、ここに置く |
| `examples/` | 実機での動作確認用のプロジェクト |
| `test/` | gtest。`test/fakes/` に ESP-IDF / FreeRTOS / M5Stack のライブラリの偽ヘッダ |
| `docs/` | 設計判断の記録 |

| クラス | 包むもの | 役割 |
|---|---|---|
| `corep4x::BoardPower` | M5IOE1（IO エキスパンダ）、M5PM1（電源 IC）、esp_driver_i2c | 本体の I2C のバスを作り、周辺回路の 3.3V を入れ、電源 IC を初期化する。音の電源、スピーカーのアンプ、液晶の電源とリセットとバックライト、タッチのリセットを入り切りし、microSD の検出を読む。別々のタスクから同時に呼べる |
| `corep4x::Display` | esp_lcd（MIPI DSI）、チップの中の LDO、液晶のパネルの IC（ST7102）のドライバ | タスクを 1 つ作って液晶を初期化し、起動の絵を描いてからバックライトを入れる。画面全体を描く、1 色で塗る、パネルを別の描画の仕組みへ渡す。途中で失敗したら、作ったものを放して液晶の電源を切る。`MakeDisplayConfig` が、`BoardPower` の液晶の電源、リセット、バックライトにつないだ設定を返す |
| `corep4x::DisplayUi` | LVGL、esp_lvgl_port | 画面の UI を動かす土台。LVGL を始めて、`Display` のパネルと `Touch` のドライバにつなぎ、製品の向きに合わせて 180° 回す。ほかのタスクから LVGL を触るときの排他も持つ。ボタンやページは持たず、使う側が作る |
| `corep4x::Touch` | esp_lcd（I2C の口）、esp_lcd_touch、タッチの IC（CST3xx）のドライバ | タッチのリセットを掛けて、ドライバを作る。`MakeTouchConfig` が、`BoardPower` の I2C のバスとリセットにつないだ設定を返す |
| `corep4x/pins.hpp`（定数） | — | 製品のピン、I2C のアドレス、液晶とタッチの設定の値の表。出どころは、製品の回路図と、出荷時ファームウェアのピン定義。ハードウェアに触らない |

## 使い方

### ファームウェアから

`components/rabcl_m5` に submodule として入れる。M5Stack のライブラリは、このリポジトリの submodule なので、一緒に取得する。

```bash
git submodule add https://github.com/rabbits-robotics/rabcl_m5.git components/rabcl_m5
git submodule update --init --recursive
```

プロジェクトの `CMakeLists.txt` で、M5Stack のライブラリの場所を足す（`include(...project.cmake)` より前）。`src/CMakeLists.txt` の `REQUIRES` には `rabcl_m5` を足す。

```cmake
list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/components/rabcl_m5/third_party")
```

```cpp
#include "rabcl_m5/corep4x/board_power.hpp"

static rabcl_m5::corep4x::BoardPower power;
const rabcl_m5::corep4x::BoardPowerReport report = power.Init();
if (report.l3b_on_us < 0) {
  // 周辺回路の 3.3V を入れられなかった。Init は止まらないので、続けるかはここで決める
}

i2c_master_bus_handle_t bus = power.bus();  // 本体の I2C。IMU やコーデックは、このバスに足す
power.SetAudioPower(true);                  // コーデックの電源
```

- `Init()` を呼ぶまで、M5-Bus の 3.3V は出ない。3.3V を使う周辺（UART のプルアップなど）は、`Init()` のあとに初期化する
- `Init()` は待たない。IO エキスパンダが応答しないときだけ、応答するまでやり直す（1 秒で打ち切る）
- `BoardPower` の液晶とタッチのリセットは、掛ける・離すだけを行う。前後の待ちは、呼ぶ側（`Display`、`Touch`）が入れる
- `Display` は、画面のバッファを PSRAM に置く。使う側の `sdkconfig.defaults` に `CONFIG_SPIRAM=y` が要る。`Start()` は待たずに戻り、初期化（1 秒弱）はタスクの中で進む。終わったかは `status()` で見る
- `DisplayUi` は、`Display::TakePanel()` のパネルと、`Touch::handle()` のドライバを設定に入れて始める。最初の画面は、`Start()` に渡す関数の中で作る。描画のバッファも PSRAM に置く。LVGL の設定（`CONFIG_LV_*`、`CONFIG_LVGL_PORT_*`）は、使う側の `sdkconfig.defaults` に書く。動かして確かめた設定は `examples/corep4x_display_ui/sdkconfig.defaults` にある
- LVGL は、画面を使わないファームウェアでも取得とビルドの対象になる。初回のビルドはネットワークが要り、時間が延びる

## ビルド・テスト

ユニットテストは実機なしで動く。`test/fakes/` の偽ヘッダをインクルードパスの先頭にして、ライブラリ本体をそのままビルドする。

```bash
cmake -S test -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

cmake と C++17 のコンパイラが要る。Windows では、cmake と ninja は PlatformIO が入れたもの（`~/.platformio/packages/tool-cmake`、`tool-ninja`）を使え、コンパイラは MinGW の g++ で通る（`cmake -S test -B build -G Ninja`）。初回は googletest を取得するのでネットワークが要る。CI でも同じコマンドを回している。

本物のライブラリと配線を通した確認は `examples/` で行う。

| 例 | 内容 | 実機での確認 |
|---|---|---|
| `examples/corep4x_power` | 電源を初期化して結果を表示し、microSD の検出を 1 秒ごとに表示する。そのフォルダで `pio run -t upload` して書き込む | している（USB からのリセットでの起動。電源の入れ直しでは見ていない） |
| `examples/corep4x_touch` | タッチを初期化して、触っている間の座標と、これまでに触った範囲を表示する | している（四隅を触って、座標の範囲を見た。向きは、この例では見ていない） |
| `examples/corep4x_display` | 液晶を初期化して、4 つの色に分けた絵を 1 回描き、そのあと 1 秒ごとに画面全体を塗る色を変える | している（初期化と描画が成功を返すのを、出力で見た。画面の色は、目で見ていない） |
| `examples/corep4x_display_ui` | LVGL を始めて、向きの分かる文字と、押した回数を数えるボタンを出す | している（LVGL とタッチが始まるのを、出力で見た。画面の向きとボタンは、目で見ていない） |

## 設計方針

- 入れるのは、M5Stack の製品の中の配線と IC に依るもの（製品のピンの表、電源の入れ方、リセットの出し方）。同じ製品を使うなら、どのファームウェアでも同じになるため
- M5Stack の製品でなくても使えるもの（マイコンに依らない計算、ESP-IDF の周辺機器ドライバを包むだけのクラス）は入れない。M5Stack の製品を使わないファームウェアが、このライブラリを入れずに済むようにするため
- 依存するのは、ESP-IDF、Espressif の部品の登録所のコンポーネント、M5Stack のライブラリ、製品の IC のドライバの写しだけにする。このライブラリだけで取得してビルドできるようにするため。ほかのクラスへ渡すもの（電源の入り切りなど）は、使う側が関数でつなぐ
- 製品ごとにフォルダと名前空間を分ける。電源の IC と配線が製品ごとに違うため。製品を足すときは、フォルダを足し、ほかの製品のコードは動かさない
- 製品に依らない層は、先に作らない。2 つ以上の製品で同じになった所を、あとから `rabcl_m5/` の直下へ出す。使う製品が 1 つのうちは、どこで切るのが正しいかを確かめられないため
- ピンの表には、出どころ（公式の回路図、出荷時ファームウェア）を書く。実機で確かめた値は、そう書く
- 起動で待たない。途中で失敗しても止まらず、結果を返す。電源が入ってからすぐ動き出せるようにし、失敗したときに続けるかは、使う側が決めるため
- 機体固有の値は持たない。製品の外につないだもの（ベース基板のピン、M5-Bus の先の回路）と、アプリの中身（何を表示し、いつ鳴らすか）も持たない。機体をまたいで使うため
- M5Stack のライブラリは書き換えず、submodule で版を固定する。偽ヘッダを合わせた版と、実機で確かめた版を、1 つにそろえるため
- クラスを足すときは、ユニットテストとセットにする。偽の IC はレジスタの中身を覚え、呼ばれた順番を記録するので、初期化の順番や失敗したときの動きを、実機なしで確認できる

設計の経緯は [docs/](./docs/) にある。

## ライセンス

MIT。[LICENSE](./LICENSE) を参照。
