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

### 置くもの（2 つめ: 液晶）

| ファイル | 内容 |
|---|---|
| `third_party/esp_lcd_st7102/` | ドライバの写し（いまのまま） |
| `include/rabcl_m5/corep4x/display.hpp`、`src/corep4x/display.cpp` | `rabcl_m5::corep4x::Display`、`DisplayConfig`、`DisplayStatus`、`MakeDisplayConfig(BoardPower & power)` |
| `test/test_display.cpp`、`test/fakes/` | gtest と偽物（`esp_check.h`、`esp_ldo_regulator.h`、`esp_lcd_mipi_dsi.h`、`esp_lcd_panel_ops.h`、`esp_lcd_panel_vendor.h`、`esp_lcd_st7102.h`、タスクを作る関数） |
| `examples/corep4x_display/` | 実機での確認用。色を順に塗る |

`MakeDisplayConfig` は、`BoardPower` の液晶の電源、リセット、バックライトにつないだ設定を返す。起動の絵（`boot_image`）は空のままで、使う側が足す。設定の既定の値は、ピンの表から取る。

偽物のタスク: `xTaskCreate` は、関数を覚えるだけで、すぐ戻る。テストが `fake::RunTasks()` を呼ぶと、覚えた関数を走らせる。`Start()` が待たずに戻ることと、初期化の中身を、分けて見られる。

テスト（`Display`）:

- `Start`: タスクを 1 つ作って、すぐ戻る（液晶には触らない）。2 回目は `ESP_ERR_INVALID_STATE`。排他かタスクを作れなければ `ESP_ERR_NO_MEM` で、排他を残さない
- 初期化の順番: バックライトを切る → リセットを掛ける → 電源を入れる → `reset_low_ms` 待つ → リセットを離す → `reset_settle_ms` 待つ → PHY の電源 → DSI のバス → コマンドの口 → パネル → パネルのリセット、初期化、表示オン → 画面のバッファ → 起動の絵 → バックライトを入れる
- ドライバへ渡す値: PHY の電源のチャンネルと電圧、DSI のレーンの数と速さ、DPI のクロックとタイミング、色の形式（RGB565）、初期化のコマンドの表、リセットのピンは渡さない（-1）
- 起動の絵: 大きさが合えば、バックライトを入れる前に描く。合わなければ描かずに進む（黒のまま）。空でも進む
- 終わったあとの状態: `ok`、`shown_us`（バックライトを入れた時刻）、`stack_free_bytes`
- 電源、リセット、バックライトの関数が空でも、成功として進む。最初にバックライトを切れなくても、進む
- 途中で失敗（電源、リセット、PHY の電源、バス、口、パネル、パネルのリセット / 初期化 / 表示オン、バッファ、起動の絵、バックライト）: 作ったものを、作った順の逆に放す → バックライトを切る → リセットを掛ける → 電源を切る。`failed` になり、`Draw` などは `ESP_ERR_INVALID_STATE`
- `Draw`: 画面全体を、渡されたバッファで描く。排他を取っている間に描く。ドライバのエラーをそのまま返す。空のポインタは `ESP_ERR_INVALID_ARG`、初期化の前は `ESP_ERR_INVALID_STATE`
- `Fill`: 画面のバッファを 1 色で埋めてから、そのバッファを指して描く
- `SetBacklight`: 関数を呼ぶ。できなければ `ESP_FAIL`。初期化の前は `ESP_ERR_INVALID_STATE`
- `TakePanel`: パネルを返す。そのあとの `Draw` と `Fill` は `ESP_ERR_INVALID_STATE` で、描かない。`SetBacklight` は使える。初期化の前は nullptr
- `MakeDisplayConfig`: ピンの表の値が入り、3 つの関数が `BoardPower` につながる。起動の絵は空

### 置くもの（3 つめ: 画面の UI の土台）

クラスの名前は、`UiPort` から `DisplayUi` に変える。「Port」は通信の口に読め、画面の UI のものだと伝わらないため。ボタンやページを持たないことは、ヘッダの先頭に書く。この設計書のほかの所の `UiPort` は、移す前の名前。

| ファイル | 内容 |
|---|---|
| `include/rabcl_m5/corep4x/display_ui.hpp`、`src/corep4x/display_ui.cpp` | `rabcl_m5::corep4x::DisplayUi`、`DisplayUiConfig` |
| `idf_component.yml` | `lvgl/lvgl`、`espressif/esp_lvgl_port`、`espressif/esp_lcd_touch`（上の「LVGL の持ち方」の A） |
| `test/test_display_ui.cpp`、`test/fakes/` | gtest と偽物（`lvgl.h`、`esp_lvgl_port.h`、`esp_heap_caps.h`） |
| `examples/corep4x_display_ui/` | 実機での確認用。向きの分かる文字と、押した回数を数えるボタンを出す |

`BoardPower` には触らないので、`Make…Config` は作らない。パネルは `Display::TakePanel()`、タッチは `Touch::handle()` を、使う側が設定に入れる。

テスト（`DisplayUi`）:

- 順番: LVGL を始める → 排他を取る → 画面を登録する → 180° 回す → タッチを登録する → `build` を呼ぶ（排他を取ったまま）→ 排他を放す
- 渡す値: タスクの優先度、コア、スタック。画面の大きさ、画面 1 枚ぶんのバッファを 2 枚、PSRAM、RGB565。タッチは、登録した画面につなぐ
- タッチが無い / 登録できない: タッチなしで続ける。`build` が空でも進む
- 失敗: パネルが空なら `ESP_ERR_INVALID_ARG`、2 回目は `ESP_ERR_INVALID_STATE`。LVGL を始められなければ、そのエラー。排他を取れない、画面を登録できないときは、LVGL を止める。止めたあとは、もう一度始められる
- `Lock` は、始める前は取れない。`stack_free_bytes` は、LVGL のタスクのもので、始める前は 0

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

### 液晶（2026-12-23）

PC:

- gtest は 47 本を足して、全部で 100 本が通る。先に、何もしない本体で 44 本が落ちるのを見た。何もしない本体でも通った 3 本のうち 2 本は、本体をわざと壊して落ちるのを見た（パネルの初期化の失敗を無視する、`TakePanel` が初期化の前でも進む）。残りの 1 本（設定の既定の値）は、ヘッダだけで決まる
- ほかに、本体を 10 通りに壊して、どれもテストが落ちるのを見た（放す順番を入れ替える、パネルを渡した印を付けない、タスクを作れなかったときに排他を消さない、リセットのピンに 0 を渡す、片付けでリセットを掛けない、起動の絵の大きさを確かめない、`Draw` が排他を取らない、最初にバックライトを切らない、失敗しても片付けない、色の形式を設定しない）
- 本体は、gamma_turret_p4x_fw の `display.cpp` と、include、名前空間、`MakeDisplayConfig` を除いて同じ（diff）
- `examples/corep4x_display` が、何も取得していない状態からビルドできた（314,074 バイト）。ST7102 の写しが使う `espressif/cmake_utilities` は、ESP-IDF のコンポーネント管理が取得した
- gamma_turret_p4x_fw の写しを切り替えて、`corep4x`（1,559,172 バイト）と `bringup_test` がビルドできた。使う側の関数は、名前を `MakeDisplayConfigWithBootImage` に変えた（同じ名前のままだと、ライブラリの `MakeDisplayConfig` と、引数の型の名前空間から見つかる分とで、呼び分けられなくなる）

実機（CoreP4X を USB でつないで。USB からのリセットでの起動。切り替える前と後を、同じ日に取った）:

- 例: 初期化が成功した（`Start()` から、バックライトを入れるまで 722 ms。スタックの空きは 1,844 バイト）。4 つの色の絵の `Draw` と、色ごとの `Fill` が成功を返した。画面の色は、目で見ていない
- 立ち上げ確認アプリ（写しから書き込み）: 画面の準備は 951 ms（切り替える前も 951 ms）。3.3V を入れるまで 60,874 µs、電源の初期化の終わりまで 115,593 µs（前は 60,845 µs、115,580 µs）。初期化のタスクのスタックの空きは 1,960 バイト
- IMU の 1 kHz の読み出し（20 秒）: 19,999 回、I2C のエラー 0、取りこぼし 0、周期 991〜1009 µs、読み出しは平均 512.9 µs、最大 517 µs（前は 19,999 回、0、0、997〜1004 µs、512.8 µs、517 µs）
- 通常のファームウェア（写しから書き込み）: 画面の準備が 968〜971 ms、ホームの表示が 2,600〜2,612 ms（3 回）。切り替える前は 956〜957 ms、2,591 ms（2 回）で、11〜14 ms 遅い。本体のコードは同じで、立ち上げ確認アプリでは差が無い。初期化の中の待ちは 10 ms 刻みなので、タスクが始まる時点が少しずれて 1 刻みぶん動いた、と見ているが、確かめてはいない。タッチのときも、写しからのビルドではホームが 10 ms 遅く、切り替えたあとの元の場所でのビルドでは元の値に戻った

切り替えたあとの、元の場所でのビルド（実機）: 画面の準備が 956〜958 ms、ホームの表示が 2,590〜2,591 ms（3 回）で、切り替える前と同じ。ロゴからホームへ移る動作は、写しからのビルドを人が見て確かめた。

### 画面の UI の土台（2026-12-23）

PC:

- gtest は 17 本を足して、全部で 117 本が通る。先に、何もしない本体で 15 本が落ちるのを見た。何もしない本体でも通った 2 本のうち 1 本は、本体をわざと壊して落ちるのを見た（始める前でも排他を取りに行く）。残りの 1 本（設定の既定の値）は、ヘッダだけで決まる
- ほかに、本体を 7 通りに壊して、どれもテストが落ちるのを見た（スタックの空きを読まない、画面を回さない、排他を放してから `build` を呼ぶ、画面を登録できないときに排他を放さない、排他を取れないときに LVGL を止めない、バッファを PSRAM に置かない、バッファを 1 枚にする）
- 本体は、gamma_turret_p4x_fw の `ui_port.cpp` と、include、名前空間、クラスの名前、ログの名前（`ui_port` → `display_ui`）を除いて同じ（diff）
- `examples/corep4x_display_ui` が、何も取得していない状態からビルドできた（676,362 バイト）。LVGL と `esp_lvgl_port` は、ESP-IDF のコンポーネント管理が取得した
- gamma_turret_p4x_fw の写しを切り替えて、`corep4x`（1,559,158 バイト）と `bringup_test`（1,606,834 バイト）がビルドできた

実機（CoreP4X を USB でつないで。USB からのリセットでの起動）:

- 例: 液晶、タッチ、LVGL が始まった（LVGL のタスクのスタックの空きは 12,732 バイト）。別のタスクから排他を取って、2 秒ごとに文字を書き換えられた。画面の向きとボタンは、目で見ていない
- 立ち上げ確認アプリ（写しから書き込み）: 画面の準備は 951 ms（切り替える前も 951 ms）。IMU の 1 kHz の読み出し（20 秒）は 19,999 回、I2C のエラー 0、取りこぼし 0、周期 997〜1003 µs、読み出しは平均 513.7 µs、最大 521 µs（前は 991〜1009 µs、512.9 µs、517 µs）
- 通常のファームウェア（写しから書き込み）: 画面の準備が 959〜970 ms、ホームの表示が 2,591〜2,612 ms（3 回）。1 回は切り替える前と同じ値で、2 回は約 10 ms 遅い

## 分かっていないこと

- 通常のファームウェアで、画面の準備が約 10 ms 遅れることがある理由。写しからのビルドに限らず、`DisplayUi` に切り替えたあとの元の場所でのビルドでも、3 回のうち 2 回で出た（画面の準備 956〜968 ms、ホームの表示 2,590〜2,601 ms）。画面の準備は LVGL を始める前に終わるので、`DisplayUi` の処理の時間ではない。初期化の中の待ちが 10 ms 刻みなので、1 刻みぶんのずれと見ているが、確かめていない
- CoreP4X 以外の製品を足すとき、ESP32-P4 だけが対象のドライバ（ST7102）をどう分けるか（2 つめの製品を足すときに決める）
