# CoreP4X の電源の初期化とピンの表を rabcl_m5 に入れる（設計）

- 日付: 2026-12-22
- 対象: `rabcl_m5`（新しく作る。CoreP4X の電源の初期化、ピンの表、テスト）と、`gamma_turret_p4x_fw`（自分の `src/` の `BoardPower` とピンの表をやめて、ライブラリのものを使う）
- 前段: gamma_turret_p4x_fw の `docs/superpowers/specs/` の 3 つ（音、起動のロゴ、操作画面）。どれも `board_power.hpp/.cpp` の行き先を「M5Stack 製品向けのライブラリ」としている

---

## 意図

gamma_turret_p4x_fw の `BoardPower` は、M5Stack の製品に載っている IC（電源 IC の M5PM1、IO エキスパンダの M5IOE1）を直接使う。ESP32 一般の処理ではないので rabcl_esp32 には入れず、M5Stack 製品向けのライブラリ rabcl_m5 を作って移す。実機で動いているが、単体テストが 1 つも無いので、移すのに合わせて書く。

## ゴール / 非ゴール

ゴール:

- `BoardPower` と CoreP4X のピンの表が rabcl_m5 にあり、gtest が CI で通る
- gamma_turret_p4x_fw が rabcl_m5 でビルドでき、実機で電源の初期化、音、画面、タッチが動く
- 移す前と後で、動きと、起動の記録の時刻（3.3V を入れるまで）が変わらない
- ほかの M5Stack 製品を足すときに、いまのコードを動かさずに足せる置き方になっている

非ゴール:

- 動きを変えること、機能を足すこと
- `Touch`、`Display`、`UiPort`、ドライバの写し（ST7102、CST3xx）を移すこと。1 つずつ、あとで移す
- CoreP4X 以外の製品に対応すること（置き場所だけ決める）
- M5PM1 / M5IOE1 を、製品に依らない形で包み直すこと（下の「案と選択」）

## 制約

- 共通ライブラリの決まり（handbook の common-lib.md）: gtest を CI で回す。マイコンに依る所は `test/fakes/` の偽物で差し替える。実機でしか確かめられないことは `examples/` に置く。機体に固有の値を入れない
- 起動で待たない。途中で失敗しても止まらない（いまの `BoardPower` と同じ）
- M5PM1 と M5IOE1 のライブラリ（M5Stack 製、MIT）は書き換えない

## 案と選択

### 製品ごとの置き方

M5Stack の製品は、製品ごとに電源の IC と配線が違う。`BoardPower` の中身（どのピンが 3.3V のスイッチか、液晶のリセットをオープンドレインで出すこと、切る順番）は、CoreP4X という 1 つの製品のもの。

- A. 製品ごとにフォルダと名前空間を分ける（`rabcl_m5/corep4x/`、`rabcl_m5::corep4x`）← 採用。別の製品は、隣にフォルダを足す。いまのコードは動かさない
- B. 製品に依らない層（IO エキスパンダのピンを、排他と読み戻しつきで書くクラスなど）を先に切り出し、その上に CoreP4X を載せる。使う製品が 1 つしか無いうちは、どこで切るのが正しいかを確かめられない。2 つめの製品を足すときに、共通だった所を `rabcl_m5/` の直下へ出す

### M5PM1 / M5IOE1 の持ち方

- A. rabcl_m5 が、2 つを自分の submodule として持つ（`third_party/`。版を固定する）。使う側は、rabcl_m5 を submodule で入れて、プロジェクトの `CMakeLists.txt` に `EXTRA_COMPONENT_DIRS` を 1 行足す ← 採用。偽物を合わせた版と、実機で確かめた版が、ライブラリの中で 1 つに決まる。`examples/` も同じものでビルドできる
- B. 使う側が、3 つ（rabcl_m5、M5PM1、M5IOE1）を並べて入れる。版の組み合わせを使う側が決めることになり、ライブラリの例は別に持つ必要がある

A の形でビルドが通ることは、確かめた（2026-12-22。gamma_turret_p4x_fw の写しで、M5IOE1 / M5PM1 を `third_party/` に置き、`EXTRA_COMPONENT_DIRS` を 1 行足して、`corep4x` がビルドできた。大きさは 1,558,918 バイト）。このときは、取得済みの `espressif/i2c_bus` があった。何も無い状態からの取得は、例のビルドで確かめた（下の「結果」）。

### ピンの表をどこまで移すか

- A. CoreP4X という製品の値を全部（I2C、電源 IC、IO エキスパンダのピン、IMU、コーデックと I2S、microSD、液晶、タッチ）← 採用。表を 2 か所に分けない。`Display` や `Touch` をあとで移すときに、表を動かさずに済む
- B. `BoardPower` が使う値だけ。残りはファームウェアに残る

ファームウェアの `board.hpp` に残すのは、ベース基板の側の値（M5-Bus の先に何をつないでいるか。いまは `MARKER_PIN` だけ）。

## 決めたこと

### 置くもの

| ファイル | 内容 |
|---|---|
| `include/rabcl_m5/corep4x/pins.hpp` | CoreP4X のピン、I2C のアドレス、液晶とタッチの設定の値（いまの `board.hpp` から。名前はそのまま、名前空間は `rabcl_m5::corep4x`） |
| `include/rabcl_m5/corep4x/board_power.hpp`、`src/corep4x/board_power.cpp` | `rabcl_m5::corep4x::BoardPower` と `BoardPowerReport`（いまのものと同じ関数、同じ動き） |
| `third_party/M5IOE1`、`third_party/M5PM1` | M5Stack のライブラリ（submodule。いま実機で動いている版: M5IOE1 1.0.9、M5PM1 1.0.7） |
| `test/` | gtest と偽物 |
| `examples/corep4x_power/` | 実機での確認用。初期化して結果を表示し、microSD の検出を 1 秒ごとに表示する |
| `.github/workflows/ci.yml` | PC でのテストと、例のビルド（rabcl_esp32 と同じ形） |
| `README.md`、`LICENSE` | handbook のテンプレートどおり。MIT、`Rabbits Robotics` |

### テスト（`BoardPower`）

- 初期化: I2C のバスを表のピンで作る。IO エキスパンダを表のアドレスで始め、触る前のレジスタを読み、3.3V（L3B）を入れる。電源 IC を始めて、ウォッチドッグを止める。結果が `BoardPowerReport` に入る
- I2C のバスが作れない: ほかを呼ばずに戻る。あとの関数は全部 false
- IO エキスパンダが応答しない: 応答するまでやり直し、回数が記録に入る。1 秒で打ち切り、電源 IC の初期化へ進む。L3B の時刻は −1
- 電源 IC が失敗: IO エキスパンダの側は動く。ウォッチドッグは触らない
- ピンを書く順番: 先に値、あとで出力への切り替え（切り替えた瞬間に逆のレベルを出さない）
- スピーカーのアンプ: 出力への切り替えは最初の 1 回だけ。切り替えに失敗した次の回は、もう 1 度試す
- 液晶の電源を切る: 先にリセットを掛けてから切る。リセットに失敗しても、電源は切って false を返す
- 液晶とタッチのリセット: オープンドレインで、真のとき LOW
- バックライト: 100 を超える値は 100。周波数、デューティ、プッシュプルの順。0 で PWM を止める
- microSD の検出: プルアップを付けてから読む。LOW が「入っている」。読めなければ false
- 排他: どの関数も、成功でも失敗でも、排他を放して戻る。排他が作れなくても動く

### 偽物（`test/fakes/`）

- `M5IOE1.h`、`M5PM1.h`: 使っている関数だけを持つクラス。レジスタの中身を覚え、呼ばれた順番を記録し、テストから失敗を仕込める
- `driver/i2c_master.h`、`driver/gpio.h`、`esp_err.h`、`esp_timer.h`、`freertos/`: rabcl_esp32 の偽物と同じ作り。`vTaskDelay` で偽の時刻が進む（やり直しの打ち切りを確かめるため）

偽物と本物の関数の形がずれていないことは、CI の例のビルド（本物の M5IOE1 / M5PM1 と ESP-IDF でリンクまで通る）で確かめる。

### 見つかった不具合の扱い

テストを書いて見つかった不具合は、移すのとは別のコミットで直す。直す前に、どう直すかを決める。

### 使う側（gamma_turret_p4x_fw）の切り替え

- `components/rabcl_m5` を submodule で足し、`components/M5IOE1`、`components/M5PM1` の submodule をやめる。`CMakeLists.txt` に `EXTRA_COMPONENT_DIRS` を足す
- `src/board_power.hpp/.cpp` を消す。`src/board.hpp` は、ベース基板の側の値だけにする
- `board::` で読んでいる値（7 つのファイル）を、`rabcl_m5::corep4x::` に替える
- README の構成の表を直す

## 確認

PC:

- rabcl_m5 の gtest が通る（手元と CI）
- CI で、例が本物のライブラリでビルドできる

実機（CoreP4X、USB）:

- 例を書き込んで、初期化の結果が成功で出る
- gamma_turret_p4x_fw を、切り替える前と後で書き込み、立ち上げ確認アプリの起動の記録（`b`）で、L3B を入れた時刻を比べる
- 切り替えた後で、起動のロゴ、起動の音声、タッチ、整備のページの音量の調整が動く。IMU の 1 kHz の読み出し（`i 20`）が、切り替える前と変わらない

## 結果

PC（2026-12-22）:

- gtest 37 本が通る。先に、何もしない本体で 30 本が落ちるのを見てから、本体を入れた。何もしない本体でも通った 7 本（false を返すこと、待たないこと、だけを見るもの）は、本体をわざと壊して、落ちるのを見た（応答しても待つ、Init の前でも書く、書き込みの失敗を返さない、読めなくても結果を書く、nullptr を断らない、排他を放さない、排他を取らない）
- `examples/corep4x_power` が、何も取得していない状態からビルドできた（252,524 バイト）。`third_party/` の M5IOE1 / M5PM1 の依存（`espressif/i2c_bus`）は、ESP-IDF のコンポーネント管理が例のフォルダへ取得した
- gamma_turret_p4x_fw の写しを「使う側の切り替え」のとおりに書き換えて、`corep4x`（1,558,916 バイト）と `bringup_test`（1,606,618 バイト）がビルドできた
- ピンの表が使う `hal/spi_types.h` は、ESP-IDF がどのコンポーネントにも渡す `hal` にあるので、`REQUIRES` に `esp_driver_spi` は入れていない

実機: まだ確かめていない。

## 分かっていないこと

- ほかの M5Stack 製品で、M5PM1 / M5IOE1 がどう使われているか（調べていない。2 つめの製品を足すときに、公式の回路図で確かめる）
