# CoreP4X のタッチ、液晶、LVGL の口を rabcl_m5 に入れる（設計）

- 日付: 2026-12-23
- 対象: `rabcl_m5`（`corep4x::Touch`、`corep4x::Display`、`corep4x::UiPort` と、ドライバの写し 2 つ、テスト）と、`gamma_turret_p4x_fw`（自分の `src/` と `components/` のものをやめて、ライブラリのものを使う）
- 前段: `2026-12-22-corep4x-board-power-design.md`（`BoardPower` とピンの表。そこで「1 つずつ、あとで移す」としたもの）

---

## 意図

gamma_turret_p4x_fw に残っている、CoreP4X という製品で決まるコードを rabcl_m5 へ移す。タッチの IC（CST3xx）、液晶のパネル（ST7102、MIPI DSI）、画面の向き（180°）は、製品の中の配線と IC で決まり、機体にもアプリにも依らない。3 つとも実機で動いているが、単体テストが無いので、移すのに合わせて書く。

## ゴール / 非ゴール

ゴール:

- `Touch`、`Display`、`UiPort` と、ドライバの写し（CST3xx、ST7102）が rabcl_m5 にあり、gtest が CI で通る
- gamma_turret_p4x_fw が rabcl_m5 のものでビルドでき、実機で、ロゴ、タッチ、操作画面が動く
- 1 つ移すごとに、ビルド、PC のテスト、実機の確認を通す。動きは変えない

非ゴール:

- 動きを変えること、機能を足すこと
- 操作画面の中身（`Ui`、ページ、設定、起動の絵）を移すこと。アプリの側のもの
- CoreP4X 以外の製品に対応すること

## いまの形

| もの | 行数 | 使うもの | 製品で決まる所 |
|---|---|---|---|
| `Touch`（`src/touch.hpp/.cpp`） | 142 | esp_lcd（I2C の口）、esp_lcd_touch、CST3xx のドライバ | IC、I2C のアドレス、向き（X と Y を反転）、リセットの線が IO エキスパンダの先にあること |
| `Display`（`src/display.hpp/.cpp`） | 367 | esp_lcd（MIPI DSI）、チップの中の LDO、ST7102 のドライバ、PSRAM | パネルの IC、DSI の設定、電源とリセットとバックライトが IO エキスパンダの先にあること、切る順番 |
| `UiPort`（`src/ui_port.hpp/.cpp`） | 174 | LVGL、esp_lvgl_port | 画面を 180° 回すこと、大きさ、バッファを PSRAM に置くこと |
| `components/esp_lcd_touch_cst3xx` | 写し | esp_lcd、esp_lcd_touch | 出荷時ファームウェアに同梱のもの（Apache-2.0） |
| `components/esp_lcd_st7102` | 写し | esp_lcd、cmake_utilities | Espressif 製（Apache-2.0）。出荷時ファームウェアに同梱のもの |

`Touch` と `Display` は、電源とリセットの動かし方を関数（`std::function`）で受け取り、`BoardPower` を知らない。ファームウェアの `display_table.hpp` と `ui_table.hpp` が、ピンの表の値と `BoardPower` の関数を設定に詰めている。

## 案と選択

### 移す順番

`Touch`（+ CST3xx の写し）→ `Display`（+ ST7102 の写し）→ `UiPort` ← 採用。小さいものから。`UiPort` は LVGL が要るので最後にし、下の「LVGL の持ち方」を決めてから移す。1 つごとに、rabcl_m5 のコミット → ファームウェアの切り替え → 実機、まで終える。

### クラスの形

- A. いまの形のまま移す（設定の構造体と、関数で受け取るリセット / 電源）。設定の既定の値は、ピンの表（`pins.hpp`）から取る。`BoardPower` につないだ設定を返す関数（`MakeTouchConfig(BoardPower &)`、`MakeDisplayConfig(BoardPower &)`）を、ライブラリに置く ← 採用
- B. クラスが `BoardPower` を直接持つ（設定を無くす）。使う側は短くなるが、クラスの作りが変わり、テストで電源の偽物まで要る

A なら、中身は名前空間と include 以外そのままで、`BoardPower` のときと同じく diff で確かめられる。ファームウェアに残るのは、起動の絵（`boot_image`）を設定に足す所だけになる。

### ドライバの写しの置き場

`third_party/esp_lcd_touch_cst3xx/`、`third_party/esp_lcd_st7102/` に、ファイルのまま置く（`license.txt` も一緒に）← 採用。どちらも、取得できる元（部品の登録所、単独のリポジトリ）が無いので、submodule にできない。使う側は、`BoardPower` のときに足した `EXTRA_COMPONENT_DIRS` の 1 行のままで拾える。写しは書き換えない。

### LVGL の持ち方（`UiPort`）

`UiPort` を入れると、rabcl_m5 が LVGL（`lvgl/lvgl` 9.5.0）と `espressif/esp_lvgl_port` に依存する。

- A. rabcl_m5 の `idf_component.yml` に 2 つを書く。使う側は何も足さずに済む。画面を使わないファームウェアも、LVGL を取得してビルドする（リンクでは落ちるので、大きさは増えない。最初のビルドが長くなる）← 採用
- B. `UiPort` を、同じリポジトリの中の別のコンポーネントにする。画面を使うファームウェアだけが足す。置き方と使い方が 1 段増える
- C. `UiPort` はファームウェアに残す

CoreP4X は画面が付いた製品で、使うファームウェアは 1 つ。分ける得が出るのは、画面を使わない 2 つめが出てきたときなので、そのときに B にする。LVGL の設定（`CONFIG_LV_*`）は、これまでどおり使う側の `sdkconfig.defaults` に書く（README の「使い方」に、要る設定を書く）。

### 依存の書き方（README の設計方針）

いまの README は「依存するのは、ESP-IDF と、M5Stack のライブラリだけ」。これを「ESP-IDF、Espressif の部品の登録所のコンポーネント、M5Stack のライブラリ、製品の IC のドライバの写し」に直す。自分たちのほかのリポジトリに依存しない、という点は変えない。

## 決めたこと

### 置くもの（1 つめ: タッチ）

| ファイル | 内容 |
|---|---|
| `third_party/esp_lcd_touch_cst3xx/` | ドライバの写し（いまのまま） |
| `include/rabcl_m5/corep4x/touch.hpp`、`src/corep4x/touch.cpp` | `rabcl_m5::corep4x::Touch`、`TouchConfig`、`MakeTouchConfig(BoardPower & power)` |
| `test/test_touch.cpp`、`test/fakes/` | gtest と偽物（`esp_lcd_panel_io.h`、`esp_lcd_touch.h`、`esp_lcd_touch_cst3xx.h`、`esp_log.h`） |
| `examples/corep4x_touch/` | 実機での確認用。タッチの座標を表示する |

テスト（`Touch`）:

- リセット: 掛ける → `reset_low_ms` 待つ → 離す → `reset_settle_ms` 待つ、の順。リセットの関数が空なら、掛けずに進む
- リセットを掛けられない / 離せない: ドライバを作らずに `ESP_FAIL`
- I2C の口: アドレスと速さが設定どおり。作れなければ、そのエラーを返す
- ドライバ: 大きさ、割り込みのピン、向きが設定どおり。リセットのピンは渡さない。作れなければ、I2C の口を放してエラーを返す
- バスが空なら `ESP_ERR_INVALID_ARG`、2 回目の `Init` は `ESP_ERR_INVALID_STATE`、失敗したあとは `handle()` が nullptr
- `MakeTouchConfig`: ピンの表の値と、`BoardPower` のバスが入る

### 2 つめ（液晶）、3 つめ（LVGL の口）

置き方は同じ（`corep4x/display.hpp`、`corep4x/ui_port.hpp`、`third_party/esp_lcd_st7102/`）。テストの項目は、それぞれを始めるときに、この設計書に足す。`Display` は、初期化の順番、途中で失敗したときに放す順番と電源を切る順番、パネルを渡したあとの `Draw` / `Fill` が要点。

### 使う側（gamma_turret_p4x_fw）の切り替え

1 つごとに、`src/` のファイルと `components/` の写しを消し、include と名前を替える。`display_table.hpp` と `ui_table.hpp` は、ライブラリの `Make…Config` を呼んで、アプリの値（起動の絵）だけを足す形にする。README の依存ライブラリの表と設計方針を直す。

## 確認

PC:

- rabcl_m5 の gtest（先に落ちるのを見る）、例のビルド、CI
- 中身が、移す前と名前空間と include 以外同じ（diff）
- gamma_turret_p4x_fw の `corep4x`、`bringup_test` のビルドと、手元の単体テスト

実機（CoreP4X、USB）:

- タッチ: 例で座標が出る。切り替えたファームウェアで、ホームからページを移れる
- 液晶: ロゴが出る。画面が出るまでの時間（`display: ready at … ms`）が、切り替える前と変わらない
- LVGL の口: 操作画面が動く。ホームが出るまでの時間が、切り替える前と変わらない
- IMU の 1 kHz の読み出し（`i 20`）を、切り替える前と後で同じ日に取って比べる

## 結果

### タッチ（2026-12-23）

PC:

- gtest は 16 本を足して、全部で 53 本が通る。先に、何もしない本体で 13 本が落ちるのを見た。何もしない本体でも通った 3 本のうち 2 本は、本体をわざと壊して落ちるのを見た（空のドライバを成功にする、コンストラクタでリセットを掛ける）。残りの 1 本（設定の既定の値）は、ヘッダだけで決まる
- 本体は、gamma_turret_p4x_fw の `touch.cpp` と、include、名前空間、`MakeTouchConfig` を除いて同じ（diff）
- `examples/corep4x_touch` が、何も取得していない状態からビルドできた（264,030 バイト）。写しが使う `espressif/esp_lcd_touch` は、ESP-IDF のコンポーネント管理が取得した
- gamma_turret_p4x_fw の写しを切り替えて、`corep4x` がビルドできた（1,559,124 バイト）

実機（CoreP4X を USB でつないで。USB からのリセットでの起動）:

- 例: タッチの IC が応答して、初期化が成功した。四隅を触って、5 回の押下、座標は x 1〜474、y 3〜462（画面は 480 × 480）。どの隅が (0, 0) かは、この例では確かめていない
- 切り替えた通常のファームウェア（写しから書き込み）: 起動のログで、タッチの準備が 1,717 ms、ホームの表示が 2,601 ms（切り替える前は 1,717 ms、2,591 ms）。ホームから MENU を押して、ページを移れた（人が触って確かめた）

## 分かっていないこと

- `third_party/` の写しが使う `espressif/cmake_utilities` を、何も取得していない状態から解決できるか（`i2c_bus` と `esp_lcd_touch` は解決できた。液晶の例のビルドで確かめる）
- CoreP4X 以外の製品を足すとき、ESP32-P4 だけが対象のドライバ（ST7102）をどう分けるか（2 つめの製品を足すときに決める）
