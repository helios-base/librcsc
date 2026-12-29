# Issue #158・#161 と todo の項目への対応 計画

| 項目 | 内容 |
|---|---|
| 作成日 | 2026-12-28 |
| 最終更新日 | 2026-12-29 |
| 対象 | `develop` (`55d8094`、版 `20261227.01`) |
| ブランチ | `feature/maintenance`。`develop` の `55d8094` から、ユーザが GitHub で作った (D7)。LIB-02 と同じ名前だが、LIB-02 のブランチは GitHub と手元のどちらにも残っていない |
| 計画 ID | LIB-05 |
| 計画 Issue | https://github.com/helios-base/librcsc/issues/162 |
| 関連 | 対応する Issue: https://github.com/helios-base/librcsc/issues/158 、 https://github.com/helios-base/librcsc/issues/161 。`docs/todo.md` (§2.4)。todo の項目の元: `docs/plan/2026-12-21-00_maintenance.md` (LIB-02、https://github.com/helios-base/librcsc/issues/138 )、`docs/plan/2026-12-16-00_cxx20-migration.md` (LIB-01、https://github.com/helios-base/librcsc/issues/127 )、`docs/plan/2026-12-24-00_version-check.md` (LIB-03、https://github.com/helios-base/librcsc/issues/145 )。利用側の追従 (済み): helios-base https://github.com/helios-base/helios-base/issues/51 、helios https://github.com/helios-base/helios/issues/856 。#158 を見つけた作業: https://github.com/helios-base/soccerwindow2/issues/137 。Phase 5 の追従 Issue: soccerwindow2 https://github.com/helios-base/soccerwindow2/issues/144 、helios-base https://github.com/helios-base/helios-base/issues/55 、helios https://github.com/helios-base/helios/issues/859 |

## Phase と Issue

| Phase | 内容 | 実装の記録 | Issue |
|---|---|---|---|
| 1 | CTest の `find_package` が別の librcsc を読み込まないようにする (§4.1、Issue #161、S1、S2、S3) | 4.1.2 (2026-12-28) | https://github.com/helios-base/librcsc/issues/163 |
| 2 | `GradationColorProvider::convertToColor()` の範囲の外の読み出し (§4.2、Issue #158、D4、S4、S5、S6) | 4.2.2 (2026-12-29) | https://github.com/helios-base/librcsc/issues/164 |
| 3 | Clang でのビルド、doxygen の設定、SOVERSION の規則 (§4.3、D2、D3、D5、D10、S10〜S13) | 4.3.2 (2026-12-29) | https://github.com/helios-base/librcsc/issues/165 |
| 4 | 述語の生ポインタの形と `PlayerEvaluator` を消す (§4.4、D11、S7、S8、S9、S19) | 4.4.2 (2026-12-29) | https://github.com/helios-base/librcsc/issues/166 |
| 5 | 実行時に読み込んだ librcsc の版を確かめる関数 (§4.5、D9、D12、S15〜S18) | 4.5.2 (2026-12-29) | https://github.com/helios-base/librcsc/issues/167 |

## 1. 目的と方針

- Issue #161 (CTest の `find_package` が、`LD_LIBRARY_PATH` にある別の librcsc を読み込む) と、Issue #158 (`GradationColorProvider::convertToColor()` が、値 1.0 で色の並びの範囲の外を読む) に対応する (D1)。
- `docs/todo.md` の項目のうち、今の時点で対応でき、この計画で無理なくまとめられるものに対応する (D1)。すべての項目に対応する必要はない。対応しない項目は、残すか消すかを決めて、todo.md を整理する (§2.4)。
- 利用側 (helios-base、helios) の追従が済んだので、LIB-02 で `[[deprecated]]` を付けた、述語の生ポインタの形と `PlayerEvaluator` を消す (§2.3)。
- ユーザが作業 PC に doxygen と Clang を入れたので、todo の doxygen の設定と、Clang でのビルドの確かめにも対応する (D2)。
- SOVERSION の規則は決まっていたので (D3)、todo の項目を消し、規則を文書に書く。`MAX_PROTOCOL_VERSION` の 19.0 は SOVERSION の 20 と合わず誤りだが (D6)、今の rcssserver は版 20 を受け付けないので、この計画では直さず、rcssserver の用意ができてから上げる (D8)。
- 挙動を変えるのは、不具合の修正 (§4.2、§4.3 の `XpmTile::height()`) と、deprecated の API を消すこと (§4.4) に限る。
- テストの土台の修正 (Phase 1) を先にし、利用側に影響する API の削除 (Phase 4) を最後にする (S1)。
- 利用側のプログラムが、実行時に読み込んだ librcsc の版が、ビルドに使ったヘッダの版と同じかを確かめられるように、`rcsc/version.h` にインライン関数を足す (Phase 5、D9)。利用側で使うのは、追従 Issue の作業とする (S18)。
- PR は、すべての Phase の後に 1 つ作る。PR の前に `./bump-version.sh` で版を上げる (`docs/versioning.md`)。

## 2. 現状 (`55d8094`、2026-12-28 に調べた)

### 2.1 Issue #161: CTest の `find_package` と `LD_LIBRARY_PATH`

- `test/BuildTestProject.cmake` は、テストのプロジェクトを設定・ビルドし、`RUN` に指定したプログラムを動かす。`installed_headers` (`RUN` なし) と `find_package` (`RUN=find_package_test`) が使う。プログラムを動かすときに `LD_LIBRARY_PATH` を外していない。
- ほかのテストの対策は次のとおり (Issue #161 の表)。

| テスト | 対策 |
|---|---|
| 単体テスト (CMake) | `CMakeLists.txt` の `librcsc_set_unit_test_environment()` で、`LD_LIBRARY_PATH` をビルドしたライブラリの場所にする |
| `installed_tools` | `test/CheckInstalledTools.cmake` で、`LD_LIBRARY_PATH` と `DYLD_LIBRARY_PATH` を外す |
| `installed_version` | `test/check_installed_version.sh` で、`env -u LD_LIBRARY_PATH` で動かす |
| `find_package` | なし |

- `test/find_package/main.cpp` は、`rcsc::version()` を、ヘッダの `RCSC_VERSION_STRING` と、期待する版 (`EXPECTED_VERSION`) と比べる。読み込んだライブラリの場所は確かめないので、同じ版の別の librcsc を読み込んでも通る。
- CMake のビルドは、共有ライブラリだけを作る (`rcsc/CMakeLists.txt` の `add_library(rcsc SHARED ...)`)。
- Claude のサンドボックスの中では、`LD_LIBRARY_PATH` に入っている `~/local/lib` と `~/.local/lib` が見えないため、Issue の現象はそのままでは起きない (§2.8)。確かめるときは、版の違う librcsc を scratchpad にインストールし、`LD_LIBRARY_PATH` をそこに向ける。

### 2.2 Issue #158: `GradationColorProvider::convertToColor()`

- `rcsc/color/gradation_color_provider.cpp` は、区間の番号 `n` を `std::clamp( static_cast< int >( value / rate_split_width ), 0, n_color_range )` で求め、`M_colors[ n + 1 ]` を読む。`n` の上限が 1 つ大きい (Issue #158 の原因)。
- そのほかに、値を `int` に変換するときのあふれがある。値が `int` の範囲を超えると (1e10、無限大、NaN)、`static_cast< int >` が未定義の動作になる。`std::clamp` は NaN をそのまま返すので、NaN の値は色の成分まで NaN のまま伝わり、`RGBColor::red8bit()` などの `int` への変換でも未定義の動作になる。
- 今の動作を、`.tmp/plan-color-probe.sh` (GCC 13.3) で確かめた。UBSan は `-fsanitize=undefined,float-cast-overflow`。

| 値 | `ThermoColorProvider` | `GrayScaleProvider` | 検出 |
|---|---|---|---|
| 0.0〜0.999 | 正しい | 正しい | — |
| 1.0、`nextafter( 1.0, 2.0 )` | `#FF0000` (正しい色だが、範囲の外を読む) | `#FFFFFF` (同じ) | `_GLIBCXX_ASSERTIONS` で `operator[]` の検査が止める |
| 1.5、2.0 | `#000000` (範囲の外の値) | `#808080`、成分 `7.2e-322` など (範囲の外の値) | 同上 |
| 1e10、+inf | `#0000FF` (x86-64 では変換の結果が負になり、`n` が 0、割合が 1 になって、2 つ目の色) | `#FFFFFF` (同じ理由で、偶然に正しい) | UBSan: `5e+10 is outside the range of representable values of type 'int'` |
| -0.5、-2.0 | `#000000` (正しい) | `#000000` (正しい) | — |
| -1e10、-inf | `#000000` | `#000000` | 1e10 と同じ行 (UBSan は同じ場所を 1 回だけ報告する) |
| NaN | 成分が NaN、`name()` は `#000000` | 同じ | UBSan: `rgb_color.cpp` の `to_8bit()` で `nan is outside the range ...` |

- 利用側: helios が `ThermoColorProvider` を 7 個のファイルで使う (手元の `develop`、`1571f183`)。そのうち 6 個は `( v - min ) / ( max - min )` の形の値を渡すので、最大の要素はちょうど 1.0 になる。範囲が 0 のときに 1.0 に置き換えるのは `field_analyzer.cpp` だけで、ほかの 5 個は、すべての値が同じなら NaN (0/0) を渡す。soccerwindow2 (`2b7332a`) は使っていない (`heatmap_color_map.cpp` のコメントで触れるだけ)。helios-base (手元のクローン) も使っていない。
- テスト: `rcsc/color/thermo_color_test.cpp` は、0.0 から 0.999 までの色を PostScript で出力するプログラムで、テストとしては動かしていない (CMake は `BUILD_TESTING`、Autotools は `UNIT_TEST` のときにビルドだけする)。

### 2.3 述語の生ポインタの形と `PlayerEvaluator`

- LIB-02 の Phase 3 で `[[deprecated]]` を付けた (LIB-02 の S7、D7)。残っているのは次のとおり。
  - `rcsc/player/player_predicate.h`: 生ポインタで子を受け取るコンストラクタ。`AndPlayerPredicate` と `OrPlayerPredicate` に 7 つずつ (子が 2〜8 個)、`NotPlayerPredicate` に 1 つ。どれもヘッダの中で定義している。
  - `rcsc/player/world_model.h`・`.cpp`: `getPlayers( const PlayerPredicate * )`、`getPlayers( AbstractPlayerObject::Cont &, const PlayerPredicate * )`、`countPlayer( const PlayerPredicate * )`。`librcsc.so` の記号である。
  - `rcsc/player/player_evaluator.h` (328 行、ヘッダだけ): `PlayerEvaluator`、派生クラス 6 つ、`PlayerEvaluatorComparator`。インストールするヘッダの一覧 (`rcsc/player/CMakeLists.txt`・`Makefile.am`) に入っている。librcsc の中で読み込むファイルはない。
  - `rcsc/player/test_player_predicate.cpp`: deprecated の形を確かめる `testDeprecatedComposite` と `testDeprecatedWorldModel`。
- 参照で受け取る形と、`std::shared_ptr` で受け取る形は残す (LIB-02 の S7)。
- 利用側の追従は済んだ。
  - helios-base: https://github.com/helios-base/helios-base/issues/51 が 2026-12-26 に閉じた (https://github.com/helios-base/helios-base/pull/53 、`develop` の `f2cd69c`)。librcsc `20261226.01` で、`[[deprecated]]` を含む警告が 0 件であることを確かめてある。GitHub の `develop` は `44de499`。手元のクローンの `origin/develop` は `0ca18c2` で、取り込みより古い。
  - helios: https://github.com/helios-base/helios/issues/856 が 2026-12-24 に閉じた。手元の `develop` (`1571f183`) に、生ポインタの形の呼び出しと `player_evaluator.h` はない。
  - soccerwindow2 (`2b7332a`): 述語も評価関数も使っていない。

### 2.4 `docs/todo.md` の項目の見直し

| 項目 | 判断 | 理由 |
|---|---|---|
| ライブ受信の速さ (2026-11-24) | 残す | 今も問題になっていない |
| `rcsc::gzifstream` の速さ (2026-11-24) | 残す | 同上。測定が要る別の作業 |
| v1〜v3 のパーサの速さ (2026-11-24) | 残す | 同上 |
| simdjson の On-Demand の CPU を選ぶ手段 (2026-11-25) | 残す | 測り直す条件が来ていない |
| JSON のボールの高さ (2026-11-25) | 残す | サーバの形式が決まっていない |
| 文字列の解析と書式の置き換え (2026-12-16) | 残す | 回帰テストを用意してから別の計画で行う |
| C++23 での `std::byteswap` (2026-12-16) | 残す | C++23 に上げていない |
| `static constexpr` にしない `static const` のメンバ (2026-12-16) | 残す | 利用側に関わる。`ViewGridMap` は C++23 が要る |
| Boost を使わないようにする (2026-12-16) | 残す | 代わりが要る大きな作業 |
| 公開のマクロを constexpr の配列にする (2026-12-16) | 残す | 利用側と合わせて行う |
| `coach_visual_sensor.cpp` の条件、フォーメーションの CRLF、v1 の `"End"` (2026-12-16、チェック済み) | 消す | LIB-01 の計画 Issue (https://github.com/helios-base/librcsc/issues/127 ) が 2026-12-26 に閉じた |
| Delaunay の内部構造 (2026-12-18) | 残す | 互いに指し合うグラフ構造で、速さにも関わる |
| doxygen の説明のない警告 (2026-12-19) | 残す | 文書のコメントを書く大きな作業。今の件数を書き足す (§2.6) |
| `PlayerAgent` の生ポインタの API (2026-12-21) | 残す | 利用側の 900 か所を超える呼び出しに関わる |
| 述語の生ポインタの形を消す (2026-12-21) | 対応 (Phase 4) | 利用側の追従が済んだ (§2.3) |
| `player_evaluator.h` を消す (2026-12-22) | 対応 (Phase 4) | 同上 |
| `rcsc/net` を boost::asio に置き換える (2026-12-21) | 残す | 大きな作業 |
| 選手の照合を `WorldModel` から分ける (2026-12-23) | 残す | 大きな作業 |
| doxygen の設定に関わる 2 件の警告 (2026-12-23) | 対応 (Phase 3) | ユーザが作業 PC に doxygen を入れ、確かめられるようになった (D2、§2.6) |
| Clang でのビルドの確かめ (2026-12-21) | 対応 (Phase 3) | ユーザが作業 PC に Clang を入れ、手元で確かめられるようになった。確かめは済み、Clang の警告を直して、CI に Clang の job を足す (D2、§2.5) |
| SOVERSION を上げる規則 (2026-12-24) | 消す | 規則はすでに決まっていた。SOVERSION は rcssserver のプロトコルの版に対応させており (`c16a24f`)、librcsc の変更では変えない (D3、§2.7)。規則は Phase 3 で文書に書く (S13) |
| `CoachDebugClient` からのヒートマップ (2026-12-26) | 残す | 新しい機能で、求めている利用者がまだいない |
| ヒートマップのセルの文字列 (2026-12-26) | 残す | 見送った決定のまま |

- 書き足す項目
  - 「述語の生ポインタの形」と「`player_evaluator.h`」の 2 項目に、この計画の Phase 4 で対応することを書く。
  - 「doxygen の設定に関わる 2 件の警告」と「Clang でのビルドの確かめ」の 2 項目に、この計画の Phase 3 で対応することを書く。「Clang でのビルドの確かめ」には、§2.5 の確かめの結果も書く。
  - 「doxygen の説明のない警告」に、今の件数 (1401 件) を書く。
- 消す項目: LIB-01 でチェックを入れた 3 項目と、SOVERSION の項目。SOVERSION の項目を消すと「利用側から librcsc の版を確かめる仕組み」の節に項目がなくなるので、節ごと消す。
- 足す項目: `MAX_PROTOCOL_VERSION` を 20.0 に上げること (D8)。この計画の節を作って足す。

### 2.5 Clang でのビルド

`.tmp/plan-clang-doxygen-probe.sh` で、Clang 18.1.3 (Ubuntu 24.04) を使い、scratchpad で CMake のビルドを確かめた。

- 作業 PC の Clang は GCC 14 の場所を選ぶが、`libstdc++-14-dev` が入っていないため (`libgcc-14-dev` だけが入っている)、そのままでは C++ のプログラムをリンクできない (`-lstdc++` が見つからない)。`--gcc-install-dir=/usr/lib/gcc/x86_64-linux-gnu/13` を付けて確かめた。
- ビルドは通った。Clang の警告は、ライブラリとツールで 17 か所、ユニットテストで 1 か所の、計 18 か所あった (GCC では 0 件)。

| 警告 | 場所 |
|---|---|
| `-Wunused-but-set-variable` (数えるだけで使わない変数) | `rcsc/coach/coach_audio_sensor.cpp`、`rcsc/common/player_type.cpp`、`rcsc/formation/formation_parser_v2.cpp`・`v3.cpp`、`rcsc/param/conf_file_parser.cpp`・`ini_parser.cpp`・`rcss_param_parser.cpp`、`rcsc/player/intercept_simulator_self_v17.cpp` (8 か所)、`rcsc/geom/test_voronoi_diagram.cpp` (ユニットテスト、1 か所) |
| `-Wunused-function` | `rcsc/player/view_grid_map.cpp` の `grid_x_index()`・`grid_y_index()`・`grid_center()` (3 か所) |
| `-Wunused-private-field` | `rcsc/common/team_graphic.h` の `XpmTile::M_height` (公開ヘッダ)。`XpmTile::height()` が `M_height` ではなく `M_width` を返す不具合のため。タイルは 8×8 なので、今は同じ値になる |
| `-Wmismatched-tags` | `rcsc/gz/gzcompressor.cpp` の 2 つの `Impl` (`struct` で宣言し、`class` で定義している) (2 か所) |
| `-Wdeprecated-copy` | `rcsc/player/ball_object.h` の `BallObject` (公開ヘッダ)。コピー代入だけを `= default` で宣言している |
| `-Winconsistent-missing-override` | `src/rcgverconv.cpp` の `handleShow()`、`src/resultprinter.cpp` の `handleEOF()` (ツール) (2 か所) |

- `test/check_library_contents.sh` は通った。simdjson の記号を公開せず、ソースの木のパスも入っていない。LIB-02 の Phase 2 の設定 (`-fmacro-prefix-map`、`#pragma GCC visibility`、`-fvisibility=hidden`) は、Clang 18 でも効く。これで todo の確かめは済んだ。Clang 17 以前は確かめていない。
- 初めの確かめでは、作業 PC に CppUnit がなく (§2.8)、ユニットテストが作られず CTest は 6 個だった。そのうち、テストのプロジェクトをコンパイルする 3 個 (`installed_headers`、`find_package`、`installed_version`) は、`--gcc-install-dir` がテストのプロジェクトに渡らず、libstdc++ を見つけられずに失敗した。librcsc の問題ではない。
- ユーザが `libcppunit-dev` と `libstdc++-14-dev` を入れた後に、`--gcc-install-dir` を付けずに確かめ直した。CTest は、ユニットテストを含む 35 個すべてが通った。ユニットテストが作られたことで、上の表のユニットテストの警告 1 か所が見つかった。

### 2.6 doxygen の警告

`.tmp/plan-clang-doxygen-probe.sh` で、Doxygen 1.9.8 と Graphviz 2.43.0 を使い、CMake の `doc` の target を動かした。

- 警告は 1403 件で、そのうち説明のないもの (`is not documented`) が 1401 件だった (todo の 2026-12-23 の記録では 1323 件)。
- 設定に関わる警告は、todo のとおりの 2 件だった。
  - `The selected output language "japanese" has not been updated since release 1.8.15.  As a result some sentences may appear in English.` (`Doxyfile.in` の `OUTPUT_LANGUAGE = Japanese`)
  - `Included by graph for 'vector_2d.h' not generated, too many nodes (65), threshold is 50.` (`DOT_GRAPH_MAX_NODES = 50`)
- CI では、文書を作っていない。

### 2.7 SOVERSION

- `c16a24f` (2020-08-22、「ライブラリのSOバージョンをサーバのプロトコルバージョンに対応させる変更」) で、SOVERSION を rcssserver のプロトコルの版に対応させた。`8440779` (2026-07-11) で 20 にした。`docs/plan/2026-11-24-02_rcg-parser-speedup.md` の S4 も、この規則で 20 のままにした。
- 規則を書いた所は、`CMakeLists.txt` の `LIBRCSC_SOVERSION` の `# protocol version` のコメントだけである。`docs/versioning.md` は「SOVERSION は版と関係しない」とだけ書く。`rcsc/Makefile.am` の `-version-info` の下には、libtool の一般の手順 (インターフェースを変えたら CURRENT を上げる、など) のコメントが残っていて、この規則と合わない。
- LIB-03 (`docs/plan/2026-12-24-00_version-check.md` §8) は、この規則を知らずに、ABI を変えたときに SOVERSION を上げる規則を決める項目を todo に足した。
- `rcsc/version.h.in` の `MAX_PROTOCOL_VERSION` は 19.0 で、SOVERSION の 20 と合っていない。ユーザによれば、19.0 が誤りである (D6)。v19 のプロトコルに対応した `17eda40` (2024-03-25) で 19.0 になった。
- `MAX_PROTOCOL_VERSION` は、エージェントの初期化で、要求するプロトコルの版の上限を確かめることだけに使う (`rcsc/player/player_agent.cpp`、`rcsc/coach/coach_agent.cpp`、`rcsc/trainer/trainer_agent.cpp`)。上限を超える版を指定すると、`Unsupported client version` を出して初期化に失敗する。版の既定値は 15 で、上限を変えても、19 以下の版の動作は変わらない。
- rcssserver 20 は、まだ正式にリリースされていない。develop (`9029fb5`) と master の、クライアントのプロトコルの版の登録 (`serializer*.cpp`、`initsender*.cpp` の `autoReg()`) は 19 までで、版 20 は登録していない (`.tmp/plan-rcssserver-versions.sh`、GitHub の API で読んだ)。今の rcssserver に版 20 で接続すると、サーバが送る側の部品を見つけられず、接続できないはずである。develop の `NEWS` の 20.0.0 の節にも、プロトコルの版 20 の記述はない。

### 2.8 作業 PC とサンドボックス

- 2026-12-28 の初めは、作業 PC に CppUnit (`libcppunit-dev`) が入っておらず (dpkg にも pkg-config にもない)、手元では CMake と Autotools のユニットテストが作られなかった。作業 PC の Clang で C++ のプログラムをリンクするには `libstdc++-14-dev` が要った (§2.5)。どちらも、ユーザが 2026-12-28 に入れた (CppUnit 1.15.1)。
- Claude のサンドボックスの中では、ホームディレクトリのうち許可した場所しか見えない。`LD_LIBRARY_PATH` の `~/local/lib` と `~/.local/lib` も、そこに入れたライブラリやヘッダも見えない。

### 2.9 利用側の、librcsc の版の確かめ (2026-12-29 に調べた)

- 利用側のプログラムも、#161 と同じく、`LD_LIBRARY_PATH` にある別の librcsc を読み込みうる。SOVERSION は 20 のままなので (D3)、動的リンカは版の違う `librcsc.so.20` を区別しない。足りない記号があれば起動のときにエラーになるが、クラスの大きさなどが変わっていると (例: `20261227.01` の `rcsc::Heatmap`)、エラーにならずに誤動作しうる。
  - soccerwindow2 (`develop` の `2b7332a`): librcsc の場所を RUNPATH に記録するが、`LD_LIBRARY_PATH` が先に探される。
  - helios-base (`develop` の `44de499`) と helios (`develop` の `1571f183`): `start.sh` が、ビルドに使った librcsc の場所を `LD_LIBRARY_PATH` の先頭に置く。プログラムを直接動かすと、そのときの `LD_LIBRARY_PATH` による。
- LIB-03 で、ビルドのときの確かめ (`RCSC_VERSION_NUMBER`、`find_package(librcsc <版>)` など) と、実行のときの `rcsc::version()` を用意した。`docs/build.md` の「Checking the version」は、`rcsc::version()` が `RCSC_VERSION_STRING` と違えば、別の版のヘッダでコンパイルしたことになると書くだけで、確かめ方の例はない。
- 利用側の使い方: soccerwindow2 と helios-base は、`configure.ac` の `#if RCSC_VERSION_NUMBER` と CMake の `find_package(librcsc <版>)` で、ビルドのときに版を確かめる。helios は、CMake の `find_package(librcsc CONFIG QUIET ...)` に版を指定しておらず、`configure.ac` にも版の確かめはない。3 つとも、実行のときには版を確かめていない (`rcsc::version()` を呼んでいない)。
- `rcsc::version()` は、2012 年の fork (`fc6032b`) のときから `rcsc/util/version.cpp` にある。ライブラリの中の文字列リテラル `RCSC_VERSION_STRING` を返す。
- `test/check_installed_version.sh` (`installed_version` のテストと、CI の Autotools の `cmake-helper.sh check-version`) は、インストールしたヘッダとライブラリでプログラムをコンパイルし、`RCSC_VERSION_STRING` と `rcsc::version()` がそれぞれ `VERSION.txt` の版であることを確かめる。`test/find_package/main.cpp` も、`rcsc::version()` と `RCSC_VERSION_STRING` を `std::strcmp` で比べる。
- helios-base の手元のクローンは、`develop` と `origin/develop` が GitHub の `develop` (`44de499`) まで更新されていた (§3.3)。

## 3. 決定事項

### 3.1 メンテナの決定

| # | 決定 | 決めた日 | いつ決めたか |
|---|---|---|---|
| D1 | Issue #158 と #161 に対応し、`docs/todo.md` の項目のうち同時に対応できるものも、あわせて対応する。todo のすべてに今の時点で対応する必要はない | 2026-12-28 | 計画の依頼 |
| D2 | ユーザが作業 PC に doxygen と Clang を入れた。todo の「doxygen の設定に関わる 2 件の警告」と「Clang でのビルドの確かめ」に、この計画で対応する | 2026-12-28 | 計画の確認 |
| D3 | SOVERSION は rcssserver のプロトコルの版に対応させている。librcsc の仕様の変更では変えない。todo の SOVERSION の項目は消す | 2026-12-28 | 計画の確認 |
| D4 | S5 (`RGBColor` の NaN) を Phase 2 に含める | 2026-12-28 | 計画の確認 |
| D5 | doxygen の設定は S12 の案のとおりにする | 2026-12-28 | 計画の確認 |
| D6 | SOVERSION は 20 で、`MAX_PROTOCOL_VERSION` の 19.0 が誤りである。ただし、rcssserver 20 はまだ正式にリリースされていないので、完全なテストはできない | 2026-12-28 | 計画の確認 |
| D7 | ブランチは `feature/maintenance` とする。`docs/todo.md` は §2.4 のとおりに直す | 2026-12-28 | 計画の確認 |
| D8 | `MAX_PROTOCOL_VERSION` は、この計画では直さない (S14 は採らない)。rcssserver の側で版 20 の用意ができてから上げる。todo に記録する | 2026-12-28 | 計画の確定 |
| D9 | Phase 5 を足し、実行時に読み込んだ librcsc の版が、ビルドに使ったヘッダの版と同じかを確かめるインライン関数を `rcsc/version.h` に足す。Phase 1 は librcsc 自身のテストの修正で、利用側 (soccerwindow2、helios-base、helios) で要るのは、実行時の確かめである | 2026-12-29 | Phase 1 の後 |
| D10 | CI に Clang の組を足す (S11 のとおり)。ユーザが、CI の時間が延びるなら Clang の CI を省きたいと問い、組は並んで動くので、全体の待ち時間はほとんど延びないこと (Phase 2 の CI では、最も長い Autotools の job が 1.8 分、CMake の job が 0.6〜0.8 分) を見て、足すと決めた | 2026-12-29 | Phase 3 の初め |
| D11 | 述語をポインタで渡す形を、`std::shared_ptr` の形も含めてすべて消し、述語は参照だけで渡すようにする (S7 の「`std::shared_ptr` の形は残す」を変える)。ユーザは、利用側に残っていた、`std::shared_ptr` で述語を渡す呼び出しも消した。helios-base は自身の `PredictState::getPlayers()` (https://github.com/helios-base/helios-base/pull/56 、`develop` の `80f8f9e`)、helios は `PlayerGraph::updateNode()` (https://github.com/helios-base/helios/pull/861 、`develop` の `9196de4`)。利用側の追従 Issue は作らない | 2026-12-29 | Phase 4 の実装の後、コミットの前 |
| D12 | 実行時に、読み込んだ librcsc が特定の版以降であることを確かめる関数は足さない。版の下限は、ビルドのときに確かめる (`#if RCSC_VERSION_NUMBER`、`find_package(librcsc <版>)`、pkg-config)。ユーザが、完全な一致のほかに下限を確かめる関数も要るかを問い、SOVERSION が版で変わらず ABI が版の間で変わりうるので、実行時に新しい版を受け入れるのは安全でないこと (S16)、ビルドのときにヘッダの下限を、実行時に一致を確かめれば、読み込んだライブラリも下限以上になることを見て、足さないと決めた。`docs/build.md` に、実行時に新しい版を受け入れない理由を書く | 2026-12-29 | Phase 5 の実装の後、コミットの前 |

### 3.2 設計上の判断 (Claude)

| # | 判断 | 理由 |
|---|---|---|
| S1 | Phase は、#161 (テスト)、#158 (色)、Clang・doxygen・SOVERSION の規則 (ビルドと版の設定)、deprecated の API を消す作業の順にする | 手元の `LD_LIBRARY_PATH` に前の版の librcsc がある環境では、#161 を直すまで、版を上げた後の `find_package` のテストが失敗する。テストの土台を先に直せば、後の Phase の確かめに使える。Clang の CI の job を先に足せば、Phase 4 の確かめにも使える。利用側に影響する削除は最後にし、前の Phase と分けて確かめる。(2026-12-29: D9 で足した Phase 5 は、Phase 1〜4 と関わらないので、サブ Issue の番号を変えないように最後に置いた) |
| S2 | `test/BuildTestProject.cmake` は、`RUN` のプログラムを動かす直前に、`LD_LIBRARY_PATH` と `DYLD_LIBRARY_PATH` を外す (Issue の案)。テストのプロジェクトの設定とビルドでは外さない | 手元に入れたコンパイラなどが、動くために `LD_LIBRARY_PATH` を要ることがある。外す変数は `CheckInstalledTools.cmake` と同じにする |
| S3 | `find_package` のテストのプログラムが、`rcsc::version()` を含む共有ライブラリのパスを `dladdr()` で調べ、`find_package()` が見つけたライブラリ (`$<TARGET_FILE:librcsc::rcsc>`) と、実体のパス (`std::filesystem::canonical()`) で比べる。違えば失敗する。`dladdr()` のために `${CMAKE_DL_LIBS}` をリンクする。(2026-12-28、Phase 1: `dladdr()` には、関数のアドレスではなく、`rcsc::version()` が返す文字列のアドレスを渡した。4.1.2) | 今のテストは版しか比べないので、同じ版の別の librcsc を読み込んでも通る (§2.1、Issue #161 の 2 つ目の現象)。変数を外しても、記録したライブラリの場所 (RUNPATH) が誤っていれば、システムのディレクトリの librcsc を読み込みうる。場所を比べれば、どちらもテストが検出する。CMake のビルドは共有ライブラリだけを作るので、`dladdr()` は必ず librcsc のファイルを返す。古い glibc では `dladdr()` に libdl が要る |
| S4 | `convertToColor()` は、初めに値を [0.0, 1.0] に収める。NaN は 0.0 とみなす。区間の番号 `n` の上限を `n_color_range - 1` にする (Issue の案)。割合 `rate` の式は今のままにする | Issue の案 (`n` の上限だけを直す) では、1e10・無限大・NaN で `int` へのあふれが残る (§2.2)。値を先に収めれば、`int` に変換する値は 0 から `n_color_range` 程度に限られる。NaN を最初の色にするのは、0 以下の値と同じ扱いで、helios がすべて同じ値で 0/0 を渡すときに (§2.2)、決まった色を返すため。`rate` の式を変えなければ、[0.0, 1.0) の値の色は今と同じになる |
| S5 | `RGBColor` のコンストラクタは、成分と alpha の NaN を 0.0 にする (今は `std::clamp` のため NaN のまま持つ) | NaN の成分は、`red8bit()` などの `int` への変換で未定義の動作になる (§2.2)。S4 の後も、`setAlpha()` に NaN を渡すと、`blend()` を通じて alpha が NaN になる。コンストラクタで直せば、`RGBColor` を作るすべての道で防げる |
| S6 | テストは CppUnit の `run_test_color_provider` (`rcsc/color/test_color_provider.cpp`、新規) にする。テストのプログラムには librcsc をリンクせず、`rcsc/color` のソースを `_GLIBCXX_ASSERTIONS` を付けて直接コンパイルする。CMake の CTest と Autotools の `make check` の両方で動かす | 値 1.0 では、範囲の外から読んだ色に掛ける割合が 0 なので、色を比べるだけでは検出できないことがある (§2.2)。ソースを検査付きでコンパイルすれば、ライブラリのビルドの設定によらず、範囲の外の読み出しでテストが必ず止まる。`rcsc/color` のソースは、ほかのディレクトリに依存しない。Autotools の `thermo_color_test` も、ソースを直接コンパイルしている。`_GLIBCXX_ASSERTIONS` は libstdc++ のマクロで、ほかの標準ライブラリでは効かないが、害もない |
| S7 | Phase 4 で消すのは、§2.3 の生ポインタの形 (コンストラクタ 15 個と `WorldModel` の関数 3 つ) と `player_evaluator.h` の全体と、それらを確かめるテストにする。参照で受け取る形と `std::shared_ptr` の形は残す。(2026-12-29、Phase 4: D11 により、`std::shared_ptr` の形と、`ExistNearPlayerPlayerPredicate` の `PlayerPredicate::ConstPtr` を受け取るコンストラクタも消した。S19) | LIB-02 の S7・D7 で決めたとおり、利用側の追従の後に消す。残す形は、LIB-02 で足した置き換え先である |
| S8 | 消した形を呼ぶコードが、ほかの形に暗黙に変換されて通らないことを、`run_test_player_predicate` の `static_assert` (`std::is_constructible_v` と requires 式) で確かめる | 生ポインタは、`std::shared_ptr` の explicit なコンストラクタには渡らないので、コンパイルのエラーになるはずである。それをテストで固定し、所有を受け取る呼び出しが、気付かないうちに別の形で通るようになるのを防ぐ |
| S9 | Phase 4 の追従 Issue は作らない。Phase 4 では、soccerwindow2、helios-base、helios の `develop` を scratchpad に写し、変えた librcsc でビルドできることを確かめる。(2026-12-29、Phase 4: D11 で消す形を使う呼び出しは、ユーザが helios-base と helios で直したので、追従 Issue は作らないままにする) | helios-base と helios は追従が済み、soccerwindow2 は使っていない (§2.3)。元のクローンは変えない |
| S10 | Clang の警告の 18 か所 (§2.5) を直し、Clang でも警告 0 件にする。使わない変数と関数は消す。`XpmTile::height()` は `M_height` を返すように直す。`gzcompressor.cpp` は宣言と定義の `struct`・`class` をそろえる。`BallObject` はコピーコンストラクタも `= default` で宣言する。ツールの 2 か所には `override` を付ける | CI の Clang の job (S11) で、新しい警告に気付けるように、GCC と同じく 0 件にする。2 か所は公開ヘッダで、利用側を Clang でビルドしたときにも出る。`XpmTile::height()` は不具合で、タイルが 8×8 でなくなると誤った値を返す |
| S11 | CI に、`ubuntu-24.04` の CMake のビルドを Clang で行う組を足す。`clang` と、Clang が選ぶ GCC の libstdc++ (`libstdc++-14-dev`) を入れ、ユニットテスト、インストールのテスト、`check_library_contents.sh` を動かす。Autotools と `ubuntu-26.04` は GCC だけにする。CMake と Autotools のインストールしたファイルの比較は、GCC の組だけで行う | CMake のビルドで、todo の確かめ (`check_library_contents.sh`) が CI でも続けて行える。組を増やしすぎると CI の時間が延びる。Ubuntu 24.04 の Clang は GCC 14 の場所を選ぶので、libstdc++ がないと作業 PC と同じくリンクできない (§2.5)。インストールしたファイルはコンパイラで変わらない |
| S12 | `Doxyfile.in` の `OUTPUT_LANGUAGE` を `English` にし、`DOT_GRAPH_MAX_NODES` を 100 にする | 文書のコメントは英語で書いている。日本語の翻訳は Doxygen 1.8.15 から更新されておらず、一部の文はすでに英語になる。`vector_2d.h` を読み込むファイルの図は 65 個のノードで、上限の 50 を超える (§2.6)。100 にすれば、今の図が描け、読み込むファイルが少し増えても収まる |
| S13 | SOVERSION の規則 (D3) を `docs/versioning.md` に書く。`CMakeLists.txt` と `rcsc/Makefile.am` のコメントも規則に合わせ、`rcsc/Makefile.am` の libtool の一般の手順のコメントは消す | 規則が、コミットのメッセージと短いコメントにしかなく、LIB-03 で規則を決める項目を誤って足した (§2.7)。libtool の手順のコメントは、規則と合わない |
| S14 | `MAX_PROTOCOL_VERSION` を 20.0 にする (D6)。`rcsc/version.h.in` のコメントに、SOVERSION と同じ版にすることを書き、`docs/versioning.md` の SOVERSION の説明からも触れる。`run_test_coach_agent` に、版 20 を指定したコーチが `(version 20)` を付けた初期化のコマンドを送ることと、上限を超える版 (20.1) で初期化に失敗することを確かめるテストを足す。rcssserver に接続して版 20 を確かめることはしない | 上限を変えても、19 以下の版の動作は変わらない (§2.7)。今の rcssserver は版 20 を登録していないので、接続しての確かめはできない (D6)。ローカルの UDP のソケットをサーバに見立てた既存のテストなら、librcsc の側の受け付けと送るコマンドを確かめられる。選手とトレーナの検査は、コーチと同じ式なので、テストはコーチだけにする。(2026-12-28: D8 により採らない。この計画では直さず、todo に記録した。テストの案は todo の項目に残した) |
| S15 | `rcsc/version.h` に、インライン関数 `rcsc::check_library_version()` を足す。`rcsc::version()` と `RCSC_VERSION_STRING` を `std::strcmp` で比べ、同じなら true を返す。そのために `rcsc/version.h` で `<cstring>` を読み込む。メッセージを出すか、プログラムを止めるかは、呼ぶ側が決める | インライン関数なら、`RCSC_VERSION_STRING` は呼ぶ側をコンパイルしたヘッダの版になり、`rcsc::version()` は実行時に読み込んだライブラリの版を返す。ライブラリの中で定義すると、どちらもライブラリ自身の版になり、いつも true になる。呼ぶのは `rcsc::version()` だけで、これは 2012 年からライブラリにあるので (§2.9)、古い librcsc を読み込んでも動いて false を返す。新しい記号をライブラリに足す形では、古い librcsc を読み込んだときに、記号がないというわかりにくいエラーで起動できない。伝え方は、GUI の soccerwindow2 とコマンドラインのエージェントで違う。`<iostream>` などを読み込まずに済む |
| S16 | 版の大小ではなく、一致を確かめる | SOVERSION は変えず (D3)、ABI は版の間で変わりうる。新しい librcsc でも、ヘッダと版が違えば安全とは限らない (§2.9) |
| S17 | テスト: `test/check_installed_version.sh` で、インストールした librcsc では true を返すことと、`rcsc::version()` だけを定義した偽の `librcsc.so.<SOVERSION>` を `LD_LIBRARY_PATH` で読み込ませると false を返すことを確かめる。偽のライブラリの確かめは、ライブラリが `librcsc.so` (ELF) のときだけ行う。`test/find_package/main.cpp` の `std::strcmp` での比べを、この関数に置き換える | `check_installed_version.sh` は、CMake の CTest と CI の Autotools の両方で動くので、両方のインストールで、利用側と同じ使い方で確かめられる。偽のライブラリは、利用側で起きる問題 (`LD_LIBRARY_PATH` の別の `librcsc.so.20` を読み込む) と同じ形で、false の場合を自動で確かめられる。前の版の librcsc を作るより軽い。macOS の dylib は名前の決まりが違い、CI でも確かめられないので行わない |
| S18 | 利用側で使うことは、soccerwindow2、helios-base、helios の追従 Issue で行う。追従は独立した改善なので、Phase 5 の Issue に blocked by を付けるだけにし、計画 Issue のサブ Issue にはしない | この関数を使うかどうか、問題をどう伝えるかは、利用側のリポジトリの作業である (CLAUDE.md の「他のリポジトリとの関係」)。librcsc の変更は追加だけで、追従しなくても利用側は壊れない |
| S19 | D11 で消すのは、`WorldModel::getPlayers()`・`countPlayer()` の `std::shared_ptr< const PlayerPredicate >` の形 (3 つ) と、`NotPlayerPredicate( ConstPtr )` とする。`NotPlayerPredicate::clone()` は、参照のコンストラクタで子の述語を複製する。`ExistNearPlayerPlayerPredicate` のコンストラクタは、`ConstPtr` の代わりに `const PlayerPredicate &` を受け取り、`clone()` で複製を持つ。`PlayerPredicate::Ptr`・`ConstPtr` の型と、`clone()` が `Ptr` を返すことは変えない (2026-12-29、Phase 4) | `NotPlayerPredicate( ConstPtr )` は `clone()` が使っていたが、子の述語の複製は軽く、非公開のコンストラクタを残すより単純になる。`ExistNearPlayerPlayerPredicate` は述語を受け取るほかの唯一のクラスで、消すだけでは作れなくなるので、合成の述語と同じく参照で受け取る形にする。`clone()` は、述語を複製して持つための仕組みで、述語を渡す形ではない。ユーザが D11 の呼び出しを直した後の利用側の `develop` は、どれも消す形と `ExistNearPlayerPlayerPredicate` を使っていない (4.4.2) |

### 3.3 Phase の初めに決めること

- Phase 1 の前: ユーザが作業 PC に `libcppunit-dev` を入れるか。→ 入れた (2026-12-28、§2.8)。
- Phase 3 の前: 手元の Clang のビルドのために、ユーザが作業 PC に `libstdc++-14-dev` を入れるか。→ 入れた (2026-12-28、§2.8)。
- Phase 4: helios-base のビルドの確かめに使う版。手元のクローンの `origin/develop` (`0ca18c2`) は、追従の取り込み (`f2cd69c`) より古い。ユーザが手元のクローンを更新するか、scratchpad に GitHub から clone するかを決める。→ 手元のクローンが GitHub の `develop` (`44de499`) まで更新されていた (2026-12-29 に確かめた、§2.9)。手元のクローンを scratchpad に写して使う。

## 4. 設計

### 4.1 Phase 1: CTest の `find_package` が別の librcsc を読み込まないようにする

#### 4.1.1 設計

- `test/BuildTestProject.cmake`: `if(RUN)` の中で、プログラムを動かす前に `unset(ENV{LD_LIBRARY_PATH})`・`unset(ENV{DYLD_LIBRARY_PATH})` を置く (S2)。冒頭の説明に、変数を外す理由を書く。
- `test/find_package/main.cpp`: `LIBRCSC_EXPECTED_LIBRARY` が定義されていれば、`dladdr()` で `rcsc::version` を含むファイルを調べ、そのファイルと `LIBRCSC_EXPECTED_LIBRARY` の実体のパスを比べる。違えば、両方のパスを出して失敗する (S3)。
- `test/find_package/CMakeLists.txt`: `LIBRCSC_EXPECTED_LIBRARY="$<TARGET_FILE:librcsc::rcsc>"` を定義し、`${CMAKE_DL_LIBS}` をリンクする。冒頭の説明を直す。
- `test/CMakeLists.txt`: 冒頭の `find_package` の説明に、読み込むライブラリを確かめることを足す。
- 文書: `docs/build.md` のテストの一覧の `find_package` の行と、`LD_LIBRARY_PATH` についての説明を直す。`RELEASE_NOTES.md` の `## Unreleased` に項目を足す。
- 確かめ方: `develop` の木を scratchpad に写し (`git archive`)、`VERSION.txt` だけを前の版に変えてビルドし、scratchpad の prefix にインストールする。また、今の木のビルドを、テスト用とは別の prefix にもインストールする (同じ版の別の librcsc)。`LD_LIBRARY_PATH` をそれぞれに向けて `ctest -R find_package` を動かし、直す前と後の結果を比べる。直す前は、版の違う場合に失敗し、同じ版の場合に通ってしまうはずである。直した後は、どちらでも通り、テスト用に入れたライブラリを読み込む。S3 の確かめだけを入れて S2 を入れない場合に、同じ版の場合が失敗することも確かめる (S3 が検出できることの確かめ)。

#### 4.1.2 実装 (2026-12-28)

- `test/BuildTestProject.cmake`: `if(RUN)` の中で、プログラムを動かす直前に `LD_LIBRARY_PATH` と `DYLD_LIBRARY_PATH` を外した (S2)。冒頭の説明に、外す理由と、設定とビルドでは外さない理由を書いた。
- `test/find_package/main.cpp`: `LIBRCSC_EXPECTED_LIBRARY` が定義されていれば、`check_loaded_library()` で、読み込んだ librcsc のファイルと `LIBRCSC_EXPECTED_LIBRARY` を、`std::filesystem::canonical()` の実体のパスで比べる (S3)。違えば両方のパスを出して失敗する。版の比べより先に確かめるので、別の librcsc を読み込んだときは、版が違っても、ファイルの違いとして報告する。
  - 計画から決めたこと: `dladdr()` には、`rcsc::version()` の関数のアドレスではなく、`rcsc::version()` が返す文字列 (ライブラリの中の文字列リテラル) のアドレスを渡した。PIE でないプログラムでは、関数のアドレスが、プログラムの中の PLT の項目のアドレスになりうるため。
- `test/find_package/CMakeLists.txt`: `LIBRCSC_EXPECTED_LIBRARY="$<TARGET_FILE:librcsc::rcsc>"` を定義し、`${CMAKE_DL_LIBS}` をリンクした。`$<TARGET_FILE:...>` は、インストールしたライブラリの実体 (`librcsc.so.20.0.0`) を指す。
- `test/CMakeLists.txt`: 冒頭の `find_package` の説明に、`LD_LIBRARY_PATH` を外して動かし、インストールした librcsc を読み込むことを確かめると書き足した。
- 文書: `docs/build.md` のテストの一覧の `find_package` の行を直し、インストールのテスト (`find_package`、`installed_tools`、`installed_version`) が `LD_LIBRARY_PATH` を外してプログラムを動かすことを書き足した。`RELEASE_NOTES.md` に `## Unreleased` を作り、項目を足した。
- 確かめたこと (`.tmp/phase1-check.sh`、GCC 13.3.0、CMake 3.28.3、scratchpad)。前の版の librcsc として、`HEAD` の `VERSION.txt` を `20261226.02` に変えたものを、同じ版の別の librcsc として `HEAD` (`20261227.01`) を、それぞれ scratchpad の prefix にインストールし、`LD_LIBRARY_PATH` をそこに向けた。

| ビルド | `LD_LIBRARY_PATH` | `find_package` の結果 |
|---|---|---|
| 直す前 (`HEAD`) | 前の版 | 失敗 (`the version of the library 20261226.02 differs from that of the header files 20261227.01`。Issue #161 と同じ) |
| 直す前 (`HEAD`) | 同じ版の別の librcsc | 通る。ただし `ldd` では、その別の librcsc を読み込んでいた (Issue #161 の 2 つ目の現象) |
| 直す前 (`HEAD`) | なし | 通る |
| 直した後 | 前の版、同じ版の別の librcsc、なし | どれも通り、テスト用に入れた `test-install/lib/librcsc.so.20.0.0` を読み込んだ |

- S2 を入れず S3 だけの場合の確かめとして、直した後の `find_package_test` を、`LD_LIBRARY_PATH` を付けて直接動かした。前の版と同じ版の別の librcsc のどちらでも、読み込んだファイルの違いを報告して失敗した (S3 が検出できる)。`LD_LIBRARY_PATH` を外すと通った。
- 直した後のビルドで、`LD_LIBRARY_PATH` を前の版に向けて CTest の 35 個すべてが通った。Autotools の `make check` (ユニットテストを含む) は 29 個すべてが通った。どちらも、コンパイラの警告は 0 件だった (Autotools のビルドでは、libtool の `-version-info` を convenience library で無視するという警告が 8 件出るが、Phase 1 で変えていない `rcsc/Makefile.am` のもので、コンパイラの警告ではない)。
- Autotools の配布物 (`EXTRA_DIST`) には `test/` が入っていないので、Phase 1 の変更は Autotools のビルドに影響しない。

### 4.2 Phase 2: `GradationColorProvider::convertToColor()` の範囲の外の読み出し

#### 4.2.1 設計

- `rcsc/color/gradation_color_provider.cpp`: `convertToColor()` を次の形にする (S4)。

```cpp
// NaN is treated as 0.0, and the value is clamped to [0.0, 1.0]
const double v = ( 0.0 < value ? std::min( value, 1.0 ) : 0.0 );
const int n_color_range = n_colors - 1;
const double rate_split_width = 1.0 / n_color_range;
const int n = std::min( static_cast< int >( v / rate_split_width ), n_color_range - 1 );
const double rate = std::clamp( ( v - rate_split_width * n ) * n_color_range, 0.0, 1.0 );
```

- `rcsc/color/gradation_color_provider.h`: `convertToColor()` の説明に、範囲の外の値と NaN の扱いを書く。今の説明は `/*` で始まり doxygen に入らないので、`/*!` にする。
- `rcsc/color/rgb_color.cpp`: コンストラクタで、成分と alpha を [0.0, 1.0] に収めるときに、NaN を 0.0 にする (S5、D4)。`rcsc/color/rgb_color.h` のコンストラクタの説明にも書く。
- テスト (S6): `rcsc/color/test_color_provider.cpp` (新規)。`ThermoColorProvider` と `GrayScaleProvider` で次を確かめる。
  - 0.0 と、色の境目 (k / (色の数 - 1)) で、その色になる。区間の中ほどで、両側の色を混ぜた色になる。
  - 1.0、`nextafter( 1.0, 2.0 )`、1.5、2.0、1e10、+inf で、最後の色になる。
  - 負の値、-1e10、-inf、NaN で、最初の色になる。
  - `setAlpha()` の値が、色の alpha になる。
  - `RGBColor` のコンストラクタに NaN を渡すと 0.0 になり、`name()` が決まった値を返す。
- `rcsc/color/CMakeLists.txt`・`Makefile.am`: `run_test_color_provider` を足す。ソースを直接コンパイルし、`_GLIBCXX_ASSERTIONS` を定義する (S6)。
- `thermo_color_test.cpp` は変えない。直す前と後で、このプログラムの出力 (0.0 から 0.999 までの色) が同じであることを確かめ、[0.0, 1.0) の色が変わらないことの確かめに使う。
- 直す前のソースで、新しいテストが失敗する (値 1.0 で止まる) ことを確かめる。
- 文書: `docs/build.md` のテストの一覧に `run_test_color_provider` を足す。`RELEASE_NOTES.md` の `## Unreleased` に項目を足す。

#### 4.2.2 実装 (2026-12-29)

- `rcsc/color/gradation_color_provider.cpp`: `convertToColor()` を 4.2.1 の形にした (S4)。値を `int` に変換する前に [0.0, 1.0] に収め、NaN は 0.0 とする。区間の番号の上限を `n_color_range - 1` にした。理由をコメントに書いた。
  - 計画から決めたこと: 値を収める式は、4.2.1 の `( 0.0 < value ? std::min( value, 1.0 ) : 0.0 )` ではなく、`( std::isnan( value ) ? 0.0 : std::clamp( value, 0.0, 1.0 ) )` にした。ユーザが、4.2.1 の書き方は読みにくいと示したため。`std::max( 0.0, std::min( value, 1.0 ) )` も NaN を 0.0 にするが、それは引数の順による (`std::min()` と `std::max()` は、比べが偽なら 1 つ目の引数を返す) ので、NaN の扱いを `std::isnan()` で明示した。`std::clamp()` は NaN をそのまま返す。`RGBColor` の `clamp_component()` も同じ形にした。
- `rcsc/color/gradation_color_provider.h`: `convertToColor()` の説明を `/*!` にし、範囲の外の値と NaN の扱いを書いた。
- `rcsc/color/rgb_color.cpp`: 無名名前空間に `clamp_component()` を足し、コンストラクタで成分と alpha を [0.0, 1.0] に収め、NaN を 0.0 にした (S5)。`rcsc/color/rgb_color.h` のコンストラクタの説明を `/*!` にし、そのことを書いた。
- `rcsc/color/test_color_provider.cpp` (新規、S6): 次の 6 つのテスト。色は、成分ごとに 1e-9 の誤差で比べ、範囲の外の値では `name()` も比べる。
  - `testBoundaries`: `ThermoColorProvider` と `GrayScaleProvider` で、k / (色の数 - 1) で k 番目の色になる (0.0 と 1.0 を含む)。
  - `testMiddle`: 区間の中ほどで、両端の色の平均になる。
  - `testGreaterThanOne`: 1.0、`nextafter( 1.0, 2.0 )`、1.5、2.0、1e10、+inf で最後の色になる。
  - `testLessThanZeroAndNaN`: 0.0、-0.0、`nextafter( 0.0, -1.0 )`、-0.5、-2.0、-1e10、-inf、NaN で最初の色になる。
  - `testAlpha`: コンストラクタと `setAlpha()` の alpha が色の alpha になる (範囲の外の値でも)。`setAlpha()` に NaN を渡すと、色の alpha は 0.0 になる。
  - `testRGBColor`: `RGBColor` の成分が [0.0, 1.0] に収まり、NaN が 0.0 になる。`blend()` の割合が NaN でも、決まった色になる。
- `rcsc/color/CMakeLists.txt`・`Makefile.am`: `run_test_color_provider` を足した。`rcsc/color` の 4 つのソースを直接コンパイルし、`_GLIBCXX_ASSERTIONS` を定義する。librcsc にはリンクしない。
- 文書: `docs/build.md` のテストの一覧に `run_test_color_provider` を足した。`RELEASE_NOTES.md` に 2 項目を足した。
- 確かめたこと (`.tmp/phase2-check.sh`、GCC 13.3.0、Clang 18.1.3、CMake 3.28.3、CppUnit 1.15.1、scratchpad):
  - 直す前のソース (`HEAD` の `rcsc/color` の 4 つのファイル) で新しいテストを動かすと、`_GLIBCXX_ASSERTIONS` の版は、`testBoundaries` の値 1.0 で `operator[]` の検査に止められた (`Assertion '__n < this->size()' failed`)。UBSan の版 (`_GLIBCXX_ASSERTIONS` なし) は、`testGreaterThanOne`、`testLessThanZeroAndNaN`、`testAlpha`、`testRGBColor` の 4 つが失敗し、`gradation_color_provider.cpp` の `int` への変換のあふれ (`-5e+10 is outside the range of representable values of type 'int'`) が報告された。
  - 直した後は、`_GLIBCXX_ASSERTIONS` の版 (GCC と Clang) と、UBSan の版 (`-fno-sanitize-recover=all`) の、どれも 6 つのテストが通った。UBSan の報告はなかった。GCC と Clang のどちらでも、テストのコンパイルの警告は 0 件だった。
  - `thermo_color_test` の出力 (0.0 から 0.999 までの色、8994 行) は、直す前と後で同じだった。
  - CMake のビルド (GCC) の警告は 0 件で、CTest の 36 個 (`run_test_color_provider` を含む) がすべて通った。Autotools の `make check` の 30 個 (同じ) がすべて通り、コンパイラの警告は 0 件だった。`make distcheck` も通った。

### 4.3 Phase 3: Clang でのビルド、doxygen の設定、SOVERSION の規則

#### 4.3.1 設計

- Clang の警告 (S10): §2.5 の 18 か所を直す。
  - 数えるだけで使わない変数 (ユニットテストの 1 か所を含めて 9 か所) は、数をほかで使っていないことを確かめてから消す。
  - `rcsc/player/view_grid_map.cpp`: 使わない 3 つの関数を消す。
  - `rcsc/common/team_graphic.h`: `XpmTile::height()` が `M_height` を返すようにする。
  - `rcsc/gz/gzcompressor.cpp`: `Impl` の宣言と定義の `struct`・`class` をそろえる (ヘッダの宣言に合わせる)。
  - `rcsc/player/ball_object.h`: コピーコンストラクタを `= default` で宣言する。
  - `src/rcgverconv.cpp`・`src/resultprinter.cpp`: `override` を付ける。
- CI (S11): `.github/workflows/build.yml` の build の job の matrix に `compiler` を足し、`include` で `ubuntu-24.04` / `cmake` / `clang` の組だけを足す。job の名前、パッケージと ccache のキャッシュの鍵、ログとインストールしたファイルの一覧の成果物の名前に `compiler` を入れる。Clang の組では `CXX=clang++` にし、`clang` と `libstdc++-14-dev` を入れ、`clang++ --version` を表示する。インストールしたファイルの一覧は、GCC の組だけが上げる。
- doxygen (S12): `Doxyfile.in` の `OUTPUT_LANGUAGE` と `DOT_GRAPH_MAX_NODES` を変え、その近くに理由を書く。
- SOVERSION (S13): `docs/versioning.md` の SOVERSION の行を、規則の説明に直す (rcssserver のプロトコルの版に対応させ、librcsc の変更では変えない。ABI は版の間で変わりうるので、librcsc を新しくしたら、使うプログラムを作り直す)。`CMakeLists.txt` の `LIBRCSC_SOVERSION` と `rcsc/Makefile.am` の `-version-info` のコメントから、`docs/versioning.md` を指す。`rcsc/Makefile.am` の libtool の一般の手順のコメントを消す。
- プロトコルの版: `rcsc/version.h.in` の `MAX_PROTOCOL_VERSION` は変えない (D8)。
- 文書: `docs/build.md` に、Clang でのビルドの注意 (Ubuntu 24.04 では、Clang が選ぶ GCC の libstdc++ が要る) を書く。`RELEASE_NOTES.md` の `## Unreleased` に、`XpmTile::height()` の修正、Clang の警告、CI の Clang の組、doxygen の設定を書く。
- `docs/todo.md`: 「doxygen の設定に関わる 2 件の警告」と「Clang でのビルドの確かめ」の 2 項目にチェックを入れる。
- 確かめ方: Clang (手元) で、警告 0 件、すべてのテスト、`check_library_contents.sh`。GCC で、警告 0 件とすべてのテスト。`make doc` (Autotools) と `doc` の target (CMake) で、設定に関わる 2 件の警告が出ず、`vector_2d.h` の図が作られる。CI の Clang の組が通る。

#### 4.3.2 実装 (2026-12-29)

- Clang の警告 (S10): §2.5 の 18 か所を直した。
  - 数えるだけで使わない変数のうち、ほかで使っていない 5 か所を消した: `coach_audio_sensor.cpp` の `n_parsed`、`player_type.cpp` の `n_param` (コメントにした出力の行も消した)、`formation_parser_v2.cpp`・`v3.cpp` の `parseDataHeader()` の `n_line`、`intercept_simulator_self_v17.cpp` の `simulateOmniDashAny()` の `success_count` (同じファイルのほかの関数の `success_count` は使っているので変えていない)。
  - 計画から決めたこと: `conf_file_parser.cpp`・`ini_parser.cpp`・`rcss_param_parser.cpp` の `n_params` と、`test_voronoi_diagram.cpp` の `n_points` は、`DEBUG`・`DEBUG_PRINT` を定義したときの出力で使うので、消さずに `[[maybe_unused]]` を付けた。4.3.1 の「数をほかで使っていないことを確かめてから消す」で、ほかで使っていた場合にあたる。
  - `view_grid_map.cpp`: `grid_x_index()`・`grid_y_index()` と、番号から中心を返す `grid_center( int )` を消した。コンストラクタが使う `grid_center( int, int )` は残した。
  - `team_graphic.h`: `XpmTile::height()` が `M_height` を返すようにした。
  - `gzcompressor.cpp`: `GZCompressor::Impl` と `GZDecompressor::Impl` を、ヘッダの宣言と同じく `struct` で定義した。メンバの公開・非公開は、明示した `private:`・`public:` のままで変わらない。
  - `ball_object.h`: コピーコンストラクタを `= default` で宣言し、コメントにしていた `= delete` の宣言を消した。
  - `src/rcgverconv.cpp` の `handleShow()` と `src/resultprinter.cpp` の `handleEOF()` に `override` を付けた。
- CI (S11、D10): `.github/workflows/build.yml` の matrix に `compiler: [ gcc ]` を足し、`include` で `ubuntu-24.04` / `cmake` / `clang` の組を足した。job の環境変数 `CXX` を、Clang の組では `clang++`、GCC の組では空にした (CMake と configure は、空の `CXX` を使わない)。Clang の組では `clang` と `libstdc++-14-dev` を入れ、`update-ccache-symlinks` で `/usr/lib/ccache` の `clang++` のリンクを作り直し、`clang++ --version` を表示する。job の名前、パッケージと ccache のキャッシュの鍵、成果物の名前に `compiler` を入れた。インストールしたファイルの一覧は GCC の組だけが上げ、`compare` の job は `-cmake-gcc` と `-autotools-gcc` の一覧を比べる。`develop` と `master` には、job の名前で指定した必須のチェックがない (GitHub の API で確かめた) ので、名前を変えても影響はない。
- doxygen (S12): `Doxyfile.in` の `OUTPUT_LANGUAGE` を `English`、`DOT_GRAPH_MAX_NODES` を 100 にし、それぞれに理由のコメントを書いた。
- SOVERSION (S13): `docs/versioning.md` に「SOVERSION」の節を足した (rcssserver のプロトコルの版であること、librcsc の変更では変えないこと、ABI は版の間で変わりうるので利用側を作り直すこと、同じ SOVERSION の別の librcsc を読み込みうること、変えるときの 2 か所)。`CMakeLists.txt` の `LIBRCSC_SOVERSION` と `rcsc/Makefile.am` の `-version-info` のコメントから、その節を指した。`rcsc/Makefile.am` の libtool の一般の手順のコメントを消した。
- 文書: `docs/build.md` に、Clang でのビルドの手順と注意 (Clang が選ぶ GCC の libstdc++、Autotools の `-pthread` の警告)、CI の Clang の組を書き、文書の生成の節の警告の説明を直した。`RELEASE_NOTES.md` に 3 項目 (`XpmTile::height()`、Clang の警告と CI、doxygen の設定) を足した。`docs/todo.md` の 2 項目にチェックを入れた。
- 確かめたこと (`.tmp/phase3-check.sh`、GCC 13.3.0、Clang 18.1.3、CMake 3.28.3、Doxygen 1.9.8、Graphviz 2.43.0、CppUnit 1.15.1、scratchpad):
  - CMake (Clang、例のプログラムを含む): 警告 0 件。`check_cxx_standard.sh`、`check_library_contents.sh` が通り、CTest の 36 個がすべて通った。
  - CMake (GCC、例のプログラムを含む): 警告 0 件。同じく `check_cxx_standard.sh`、`check_library_contents.sh`、CTest の 36 個が通った。
  - doxygen (CMake の `doc` の target と Autotools の `make doc`): 警告は 1406 件で、すべて説明のないもの (`is not documented`) だった。設定に関わる 2 件の警告は出ず、`vector_2d.h` を読み込むファイルの図 (`vector__2d_8h__dep__incl.png`) が作られ、文書は英語 (`Main Page`) になった。§2.6 の 1401 件からの差は、Phase 2 で足した `test_color_provider.cpp` の 9 件と、Phase 2 で説明を `/*!` にした `convertToColor()` と `RGBColor` のコンストラクタの 4 件の減りで、Phase 3 の変更による差はない。
  - Autotools (GCC、例のプログラムを含む): 警告 0 件。`make check` の 30 個がすべて通り、`make distcheck` も通った。ライブラリは `librcsc.so.20.0.0` で、CMake と同じ。
  - Autotools (Clang、`CXX="ccache clang++"`): ソースのコンパイルの警告は 0 件で、`make check` の 30 個がすべて通った。libtool が `librcsc.la` を `-nostdlib` でリンクするため、`clang++: warning: argument unused during compilation: '-pthread'` が 1 件出た。リンクされたライブラリ (`readelf -d` の `NEEDED`) は GCC のビルドと同じで、害はないので直さず、`docs/build.md` に書いた。CI では Autotools を Clang でビルドしない (S11)。

### 4.4 Phase 4: 述語の生ポインタの形と `PlayerEvaluator` を消す

#### 4.4.1 設計

- `rcsc/player/player_predicate.h`: `AndPlayerPredicate`・`OrPlayerPredicate`・`NotPlayerPredicate` の、生ポインタで受け取るコンストラクタ (15 個) を消す (S7)。消した形に触れる説明を直す。
- `rcsc/player/world_model.h`・`.cpp`: `getPlayers()`・`countPlayer()` の生ポインタの形 (3 つ) を消す (S7)。
- `rcsc/player/player_evaluator.h`: ファイルを消す。`rcsc/player/CMakeLists.txt`・`Makefile.am` のインストールするヘッダの一覧から外す。
- `rcsc/player/test_player_predicate.cpp`: `testDeprecatedComposite` と `testDeprecatedWorldModel` を消し、消した形が受け付けられないことを `static_assert` で確かめる (S8)。冒頭の説明を直す。
- 文書: `docs/build.md` のテストの一覧の `run_test_player_predicate` の行を直す。`RELEASE_NOTES.md` の `## Unreleased` に、消したことと置き換え方を書く。前の版をインストールした場所に上書きでインストールすると、古い `rcsc/player/player_evaluator.h` が残るので、消すように書く。
- `docs/todo.md`: 「述語の生ポインタの形」と「`player_evaluator.h`」の 2 項目にチェックを入れる。
- 確かめ方: インストールしたファイルに `player_evaluator.h` がないこと (CMake と Autotools)。soccerwindow2、helios-base、helios の `develop` を scratchpad に写し、一時の prefix にインストールした librcsc でビルドし、変更の前の librcsc と比べて、ビルドが通り、警告が増えないこと (S9、§3.3)。
- (2026-12-29、実装の後に D11 で足した) `std::shared_ptr` で述語を渡す形も消す。`WorldModel` の 3 つの関数の `std::shared_ptr< const PlayerPredicate >` の形と、`NotPlayerPredicate( ConstPtr )` を消し、`ExistNearPlayerPlayerPredicate` のコンストラクタを参照で受け取る形に変える (S19)。テストの `static_assert` で、`PlayerPredicate::ConstPtr` と `PlayerPredicate::Ptr` を受け付けないことも確かめる。

#### 4.4.2 実装 (2026-12-29)

- `rcsc/player/player_predicate.h`:
  - `AndPlayerPredicate`・`OrPlayerPredicate` の生ポインタのコンストラクタ (7 つずつ) と、`NotPlayerPredicate` の 1 つを消した (S7)。2012 年の fork のときから、生ポインタのコンストラクタの前に置かれていた `// XXX: implicit_shared_ptr` のコメントも消した。消した形に触れる説明は、ほかに残っていない。
  - D11 により、`NotPlayerPredicate( ConstPtr )` を消し、`NotPlayerPredicate::clone()` は参照のコンストラクタ (`*M_predicate`) で作るようにした。`ExistNearPlayerPlayerPredicate` のコンストラクタは、`ConstPtr` の代わりに `const PlayerPredicate &` を受け取り、`clone()` で複製を持つようにした。`ExistNearPlayerPlayerPredicate::clone()` も、参照のコンストラクタで作る (S19)。
- `rcsc/player/world_model.h`・`.cpp`: `getPlayers()` の 2 つと `countPlayer()` の、`const PlayerPredicate *` の形 (3 つ、S7) と `std::shared_ptr< const PlayerPredicate >` の形 (3 つ、D11、S19) を消した。`const PlayerPredicate &` の形だけが残る。
- `rcsc/player/player_evaluator.h`: ファイルを消し、`rcsc/player/CMakeLists.txt`・`Makefile.am` のインストールするヘッダの一覧から外した。
- `rcsc/player/test_player_predicate.cpp`: `testDeprecatedComposite` と `testDeprecatedWorldModel` を消し、`static_assert` を足した (S8)。冒頭の説明を直した。
  - 述語を受け取るクラス (合成の述語と `ExistNearPlayerPlayerPredicate`) は `std::is_constructible_v` で、`const PlayerPredicate *`、派生クラスのポインタ (`new` で作ったものと同じ型)、`PlayerPredicate::ConstPtr`・`Ptr` を受け付けないことを確かめる。`WorldModel` の 3 つの関数は、requires 式の変数テンプレート (`get_players_accepts` など) で、同じ 4 つの型を受け付けないことを確かめる。requires 式は、テンプレートの外では、満たされない要件がコンパイルのエラーになるため。
  - 計画から決めたこと: 残した形 (参照) を受け付けることも、同じ方法で確かめる。関数の名前の誤りなどで、ポインタの確かめが誤って通るのを防ぐため。`static_assert` は、受け付けないことを確かめる 25 個と、受け付けることを確かめる 7 個の、計 32 個になった。
  - `testComposite` で `NotPlayerPredicate` の `clone()` も確かめるようにした。`testWorldModel` から `std::shared_ptr` で渡す確かめを消した。`testExistNearPlayer` を足し、`ExistNearPlayerPlayerPredicate` が、渡した述語の複製を持つこと (渡した述語は呼び出し側だけが壊す)、一時オブジェクトを渡せること、`clone()` を確かめる。既定のコンストラクタの `WorldModel` には選手がいないので、結果はどれも false になる。
  - 使わなくなった `using rcsc::XCoordinateForwardPlayerPredicate;` を消した。
- 文書: `docs/build.md` のテストの一覧の `run_test_player_predicate` の行を直した。`RELEASE_NOTES.md` に 2 項目 (述語を参照だけで渡すことと置き換え方、`player_evaluator.h` と上書きでインストールしたときに残るファイル) を足した。`docs/todo.md` の 2 項目にチェックを入れた。
- 確かめたこと (`.tmp/phase4-check.sh`、GCC 13.3.0、Clang 18.1.3、CMake 3.28.3、scratchpad):
  - 変更の前 (`HEAD`、Phase 3 のコミット) と後の librcsc を CMake (GCC) でビルドし、それぞれ一時の prefix にインストールした。どちらも警告は 0 件だった。インストールしたファイルの違いは `include/rcsc/player/player_evaluator.h` の 1 個だけだった (184 個と 183 個)。
  - 変更の後の librcsc: GCC と Clang の CMake のビルドで、警告 0 件、CTest の 36 個がすべて通った。Autotools では、警告 0 件、`make check` の 30 個がすべて通り、`make install` で `player_evaluator.h` がインストールされず、`make distcheck` も通った。
  - 新しい `test_player_predicate.cpp` を変更の前のヘッダでコンパイルすると、32 個の `static_assert` のうち 23 個が失敗した。受け付けないことを確かめる 25 個のうち 22 個 (消した形のすべて) と、`ExistNearPlayerPlayerPredicate` が参照を受け付けることを確かめる 1 個である。残りの 3 個 (`AndPlayerPredicate`・`OrPlayerPredicate` に `ConstPtr` を、`ExistNearPlayerPlayerPredicate` に生ポインタを渡す形) は、変更の前から受け付けられない。ほかのエラーは、`testExistNearPlayer` が参照で作る 2 か所だけだった。変更の後のヘッダでは、`-W -Wall` で警告もなくコンパイルできた。
  - soccerwindow2 (`develop` の `2b7332a`)、helios-base (`80f8f9e`)、helios (`9196de4`) を、手元のクローンから `git archive` で scratchpad に写し、変更の前と後の librcsc でビルドした。どれも、`librcscConfig.cmake` で一時の prefix の librcsc を見つけ、ビルドが通り、警告はどちらの librcsc でも 0 件だった。helios-base と helios は、ユーザが D11 の呼び出しを直した後の版である (D11)。直す前の helios (`1571f183`) は、変更の後の librcsc では `PlayerGraph::updateNode()` の 1 か所 (`std::shared_ptr` を `getPlayers()` に渡す) がコンパイルできなかった。

### 4.5 Phase 5: 実行時に読み込んだ librcsc の版を確かめる関数

#### 4.5.1 設計

- `rcsc/version.h.in`: `<cstring>` を読み込み、`namespace rcsc` にインライン関数 `check_library_version()` を足す (S15、S16)。

```cpp
inline
bool
check_library_version()
{
    return std::strcmp( version(), RCSC_VERSION_STRING ) == 0;
}
```

  - 説明 (doxygen) に、インライン関数なので `RCSC_VERSION_STRING` は呼ぶ側をコンパイルしたヘッダの版になること、`LD_LIBRARY_PATH` の別の librcsc などを検出できること、呼ぶ側の例 (`main()` の初めで呼び、false ならメッセージを出して終わる) を書く。`RCSC_VERSION_STRING` と `version()` の説明からも、この関数を指す。
- `test/check_installed_version.sh` (S17):
  - 今の `version.cpp` に、`rcsc::check_library_version()` の結果を出す行を足し、`yes` であることを確かめる。
  - インストールしたライブラリが `librcsc.so` のときは、`rcsc::version()` だけを定義し、ほかの版の文字列を返す偽のライブラリを、作業のディレクトリに `librcsc.so.<SOVERSION>` (インストールしたライブラリの `librcsc.so.<数>` の名前) として作る。`rcsc::check_library_version()` だけを呼ぶプログラムを、インストールしたライブラリにリンクしてコンパイルし、`LD_LIBRARY_PATH` を偽のライブラリの場所にして動かし、false を返すことを確かめる。`librcsc.dylib` のときは、この確かめを飛ばしたと出す。
  - 冒頭の説明に、この 2 つの確かめを書き足す。
- `test/find_package/main.cpp`: `rcsc::version()` と `RCSC_VERSION_STRING` の `std::strcmp` での比べを、`rcsc::check_library_version()` に置き換える。メッセージは変えない。
- 文書: `docs/build.md` の「Checking the version」に、実行のときの確かめの例 (ビルドのときに、この関数を足した版以上を要求し、`main()` の初めで呼ぶ) を書く。関数を足した版は、PR の前に `./bump-version.sh` で決まるので、`RELEASE_NOTES.md` の項目の見出しの版を見るように書き、版の数は書かない。`LD_LIBRARY_PATH` の節からも、この確かめを指す。テストの一覧の `installed_version` の行を直す。`RELEASE_NOTES.md` の `## Unreleased` に項目を足す。
- 確かめ方: CMake の CTest (`installed_version`、`find_package`、`installed_headers` を含む) と、Autotools の `make check` と、Autotools でインストールしたものへの `cmake-helper.sh check-version`。手元では、Phase 1 と同じく前の版の librcsc を `LD_LIBRARY_PATH` に入れ、この関数を呼ぶ小さなプログラムが false を返すこと、同じ版の別の librcsc では true を返すことも確かめる。

#### 4.5.2 実装 (2026-12-29)

- `rcsc/version.h.in`: `<cstring>` を読み込み、`rcsc::version()` の宣言の後に、インライン関数 `rcsc::check_library_version()` を足した (S15、S16)。説明には、インライン関数なので `RCSC_VERSION_STRING` が呼ぶ側のヘッダの版になること、SOVERSION が版で変わらないので別の librcsc を読み込みうること、`main()` の初めで呼ぶ例、この関数のない古い librcsc も検出できることを書いた。`RCSC_VERSION_STRING` と `version()` の説明から、この関数を指した。
- `test/check_installed_version.sh` (S17):
  - インストールした librcsc にリンクしたプログラムで、`rcsc::check_library_version()` が `yes` を返すことを確かめる行を足した。
  - 偽のライブラリの確かめを足した。`rcsc::version()` だけを定義し、`19700101.01` を返す偽のライブラリを作業のディレクトリに作り、`rcsc::version()` と `rcsc::check_library_version()` だけを呼ぶプログラムを、インストールしたライブラリにリンクしてコンパイルする。`LD_LIBRARY_PATH` を偽のライブラリの場所にして動かし、`rcsc::version()` が偽の版を返すこと (偽のライブラリを読み込んだこと) と、`rcsc::check_library_version()` が `no` を返すことを確かめる。
  - 計画から決めたこと: 偽のライブラリの名前は、インストールしたライブラリの SONAME を `readelf -d` で読んで決める。インストールの場所に、古い SOVERSION のファイル (`librcsc.so.19` など) が残っていることがあり、ファイルの名前からは、プログラムが読み込む名前を決められないため。`readelf` がなければ、この確かめを飛ばしたと出す (Ubuntu では、コンパイラが依存する binutils に含まれる)。`librcsc.so` でない (ELF でない) ときも飛ばす。
  - 計画から決めたこと: 偽のライブラリを読み込ませるプログラムには、ライブラリの場所を記録しない (`-rpath` を付けない)。リンカが `DT_RPATH` を書くと、`LD_LIBRARY_PATH` より先に探され、偽のライブラリが読み込まれないため。プログラムが `rcsc::version()` のほかの関数を呼ぶと、偽のライブラリにない記号で起動できないので (手元でコンパイルしたプログラムにも `BIND_NOW` が付いていた)、2 つの関数だけを呼ぶ。`readelf` は `LC_ALL=C` で動かす (手元の `readelf` は日本語で出力した)。
  - 冒頭の説明に、この 2 つの確かめを書き足した。
- `test/find_package/main.cpp`: `rcsc::version()` と `RCSC_VERSION_STRING` の `std::strcmp` での比べを、`rcsc::check_library_version()` に置き換えた。メッセージは変えていない。`<cstring>` は、`LIBRCSC_EXPECTED_VERSION` の比べに使うので残した。
- 文書: `docs/build.md` の「Checking the version」に、実行のときの確かめの説明と例を書いた。関数を足した版は、`RELEASE_NOTES.md` でこの関数を説明する項目の版を見るように書き、版の数は書いていない。D12 により、実行時に新しい版を受け入れない理由も書いた。「LD_LIBRARY_PATH」の節と、テストの一覧の `installed_version` の行を直した。計画から決めたこと: `docs/versioning.md` の「SOVERSION」の節の、別の librcsc を読み込みうるという項目からも、この関数を指した。`RELEASE_NOTES.md` に項目を足した。
- 確かめたこと (`.tmp/phase5-check.sh`、GCC 13.3.0、Clang 18.1.3、CMake 3.28.3、binutils 2.42、scratchpad):
  - CMake の GCC と Clang のビルドで、警告 0 件、CTest の 36 個がすべて通った。`installed_version` は、`rcsc::check_library_version()` が、インストールした librcsc では `yes`、偽の `librcsc.so.20` (`19700101.01`) では `no` を返すことを確かめた。
  - Autotools: 警告 0 件、`make check` の 30 個が通った。`make install` でインストールしたものへの `cmake-helper.sh check-version` は、偽の `librcsc.so.20` の確かめを含めて通った。`make distcheck` も通った。
  - `docs/build.md` の例と同じプログラムを、変更の後の librcsc (`20261227.01`) で `-W -Wall -Wextra` で警告なくコンパイルし、ライブラリの場所を記録して動かした。`LD_LIBRARY_PATH` がなければ通り、前の版 (`VERSION.txt` を `20261226.02` に変えた `HEAD`) の librcsc を `LD_LIBRARY_PATH` に入れると、`librcsc 20261226.02 is loaded, but this program is compiled with librcsc 20261227.01` を出して終了の状態 1 で終わった。同じ版の別の librcsc (`HEAD`) では通った。
  - 新しい `check_installed_version.sh` は、`HEAD` の librcsc のインストール (`rcsc/version.h` にこの関数がない) では、コンパイルのエラーで失敗した。
  - doxygen: 生成した `rcsc/version.h` に警告はなく、`check_library_version()` の説明が作られた。警告は 1390 件で、すべて説明のないもの (`is not documented`) だった。

### 4.6 利用側への影響

- Phase 1: テストだけの変更で、影響はない。
- Phase 2: [0.0, 1.0) の値の色は変わらない。1.0 は、丸めの誤差を除いて今と同じ色 (最後の色) を返す。1.0 を超える値、負の大きな値、無限大、NaN は、未定義の動作だったものが、最後の色か最初の色になる。helios の 5 個のファイルは、すべての値が同じときに NaN を渡すが (§2.2)、最初の色になる。公開 API と ABI は変わらない。
- Phase 3: `XpmTile::height()` が高さを返すようになる (今のタイルでは値は変わらない)。公開ヘッダの `team_graphic.h` と `ball_object.h` の Clang の警告が、利用側のビルドでも出なくなる。公開 API は変わらない。
- Phase 4: 消した形を呼ぶコードは、コンパイルできなくなる。helios-base と helios は追従が済み、soccerwindow2 は使っていない (§2.3)。`WorldModel` の 3 つの関数の記号がなくなるので、ABI が変わる。SOVERSION は変えない (D3)。追従 Issue は作らない (S9)。(2026-12-29: D11 により、`std::shared_ptr` で述語を渡す形も消し、`WorldModel` の記号は 6 つなくなる。`ExistNearPlayerPlayerPredicate` に `ConstPtr` を渡すコードもコンパイルできなくなる。helios-base と helios に残っていた呼び出しは、ユーザが直した。直した後の利用側の `develop` は、どれも使っていない。追従 Issue は作らない。4.4.2)
- Phase 5: 公開ヘッダ `rcsc/version.h` に、インライン関数が 1 つ増え、`<cstring>` を読み込むようになる。ライブラリの記号は変わらない。使うには、この関数を足した版以上の librcsc が要る。soccerwindow2、helios-base、helios で使う作業は、それぞれの追従 Issue (https://github.com/helios-base/soccerwindow2/issues/144 、https://github.com/helios-base/helios-base/issues/55 、https://github.com/helios-base/helios/issues/859 。どれも Phase 5 の Issue に blocked by を付けた) で行う (S18)。追従しなくても、利用側のビルドと動作は変わらない。

## 5. Phase

| # | 作業 | 完了条件 |
|---|---|---|
| 1 | CTest の `find_package` が別の librcsc を読み込まないようにする (§4.1) | `LD_LIBRARY_PATH` に版の違う librcsc か、同じ版の別の librcsc がある環境で、`find_package` が通り、テスト用に入れたライブラリを読み込んでいることを、テストが確かめる。CMake と Autotools のすべてのテストが、手元と CI で通る |
| 2 | `GradationColorProvider::convertToColor()` の範囲の外の読み出し (§4.2) | `run_test_color_provider` で、1.0 以上の値と +inf で最後の色、0 以下の値と -inf と NaN で最初の色が返ること、`RGBColor` が NaN を 0.0 にすることを確かめる。直す前のソースでは、このテストが失敗する。`thermo_color_test` の出力が変わらない。CMake と Autotools のすべてのテストが、手元と CI で通る |
| 3 | Clang でのビルド、doxygen の設定、SOVERSION の規則 (§4.3) | Clang と GCC の両方で、警告 0 件でビルドでき、すべてのテストと `check_library_contents.sh` が通る。doxygen の設定に関わる 2 件の警告が出ない。SOVERSION の規則を `docs/versioning.md` に書く。CI の Clang の組を含め、CMake と Autotools のすべてのテストが、手元と CI で通る |
| 4 | 述語の生ポインタの形と `PlayerEvaluator` を消す (§4.4) | 消した形が受け付けられないことを、テストの `static_assert` で確かめる。インストールしたファイルに `player_evaluator.h` がない。soccerwindow2、helios-base、helios の `develop` が、変えた librcsc でビルドでき、警告が増えない。CMake と Autotools のすべてのテストと `make distcheck` が、手元と CI で通る |
| 5 | 実行時に読み込んだ librcsc の版を確かめる関数 (§4.5) | `rcsc::check_library_version()` が、インストールした librcsc では true を返し、版の違う librcsc を `LD_LIBRARY_PATH` で読み込ませると false を返すことを、`installed_version` のテスト (CMake の CTest と、CI の Autotools の `check-version`) で確かめる。`find_package` のテストがこの関数を使う。CMake と Autotools のすべてのテストが、手元と CI で通る |

## 6. テスト

- 新しいテスト: `run_test_color_provider` (Phase 2)。CMake の CTest と、Autotools の `make check` の両方で動かす。
- 直すテスト: `find_package` (Phase 1、Phase 5)、`run_test_player_predicate` (Phase 4)、`installed_version` (`test/check_installed_version.sh`、Phase 5)。
- 新しい CI の組: `ubuntu-24.04` の CMake のビルドを Clang で行う (Phase 3)。
- 既存のテスト: CTest、`make check`、`make distcheck`。各 Phase で、両方のビルドを警告 0 件で通す。Phase 3 からは、Clang でも警告 0 件で通す。
- CI は、各 Phase で workflow_dispatch を使って作業ブランチで動かす。版の job (`check the version`) は、PR で動く。
- 手元の確かめ: 版の違う librcsc と同じ版の別の librcsc を使った `find_package` (Phase 1)、直す前のソースでの `run_test_color_provider` と `thermo_color_test` の出力の比較 (Phase 2)、Clang のビルドと doxygen の警告 (Phase 3)、利用側の 3 つのリポジトリのビルド (Phase 4)。ユニットテストを手元で動かすには、作業 PC に CppUnit が要る (§3.3)。

## 7. 変更するファイル (見込み)

- Phase 1: `test/BuildTestProject.cmake`、`test/find_package/CMakeLists.txt`・`main.cpp`、`test/CMakeLists.txt`
- Phase 2: `rcsc/color/gradation_color_provider.h`・`.cpp`、`rcsc/color/rgb_color.h`・`.cpp`、`rcsc/color/test_color_provider.cpp` (新規)、`rcsc/color/CMakeLists.txt`・`Makefile.am`
- Phase 3: §2.5 の警告の `rcsc/` の 12 個のファイル (`rcsc/coach/coach_audio_sensor.cpp`、`rcsc/common/player_type.cpp`・`team_graphic.h`、`rcsc/formation/formation_parser_v2.cpp`・`v3.cpp`、`rcsc/gz/gzcompressor.cpp`、`rcsc/param/conf_file_parser.cpp`・`ini_parser.cpp`・`rcss_param_parser.cpp`、`rcsc/player/ball_object.h`・`intercept_simulator_self_v17.cpp`・`view_grid_map.cpp`)、`rcsc/geom/test_voronoi_diagram.cpp`、`src/rcgverconv.cpp`・`src/resultprinter.cpp`、`.github/workflows/build.yml`、`Doxyfile.in`、`CMakeLists.txt`、`rcsc/Makefile.am`、`docs/versioning.md`
- Phase 4: `rcsc/player/player_predicate.h`、`rcsc/player/world_model.h`・`.cpp`、`rcsc/player/player_evaluator.h` (削除)、`rcsc/player/test_player_predicate.cpp`、`rcsc/player/CMakeLists.txt`・`Makefile.am`
- Phase 5: `rcsc/version.h.in`、`test/check_installed_version.sh`、`test/find_package/main.cpp`
- 文書: `RELEASE_NOTES.md`、`docs/build.md`、`docs/todo.md`
- PR の前: `VERSION.txt` (`./bump-version.sh`)、`RELEASE_NOTES.md`

## 8. 対象外

- §2.4 で「残す」とした todo の項目。どれも `docs/todo.md` に記録してある。
- `thermo_color_test` を、色を確かめるテストにすること。PostScript を出力するプログラムのまま残し、色の確かめは `run_test_color_provider` で行う。
- helios の 5 個のファイルが、すべての値が同じときに 0/0 を渡すこと。helios の計算の側の問題で、Phase 2 の後は最初の色になり、未定義の動作ではなくなる。helios に Issue は作らない。
- Clang 17 以前、Apple Clang、libc++ でのビルド。CI に組を増やすと時間が延び、手元でも確かめられない。
- CI で API の文書を作ること。設定に関わる警告は Phase 3 の手元の確かめで見る。説明のない警告は、todo の項目のまま残す。
- soccerwindow2、helios-base、helios で `rcsc::check_library_version()` を使うこと。それぞれのリポジトリの追従 Issue で行う (S18)。
- 実行時に、同じ版の別のビルドの librcsc を区別すること。利用側には、版が同じなら問題にならない。librcsc のテストでは、Phase 1 で `find_package` のテストが確かめる。
- `MAX_PROTOCOL_VERSION` を 20.0 に上げること (D8)。rcssserver 20 は正式にリリースされておらず、develop も版 20 を登録していないので (§2.7、D6)、rcssserver の用意ができてから上げる。`docs/todo.md` に記録した。rcssserver が版 20 を登録するのは、rcssserver のリポジトリの作業である。

## 9. 未決事項

- なし。S14 は D8 で決めた (2026-12-28)。

## 10. 記録

### 2026-12-28: 計画の案を作成した

- 依頼: Issue #158 と #161 に対応し、todo.md の項目のうち同時に対応できるものも、あわせて対応する (D1)。
- Issue #161 の対象の `test/BuildTestProject.cmake` と `find_package` のテストを調べた (§2.1)。今のテストは、同じ版の別の librcsc を読み込んでも通ることがわかった。
- Issue #158 の今の動作を、UBSan と `_GLIBCXX_ASSERTIONS` で確かめた (§2.2、`.tmp/plan-color-probe.sh`)。1.0 を超える値と無限大・NaN で、範囲の外の読み出しのほかに、`int` へのあふれがある。helios の 5 個のファイルが、すべての値が同じときに NaN を渡す。
- todo.md の項目を見直した (§2.4)。LIB-02 の追従 (helios-base、helios) が済んだので、述語の生ポインタの形と `player_evaluator.h` を消す項目に対応する。LIB-01 の計画 Issue が閉じたので、LIB-01 でチェックを入れた 3 項目を消す案にした。

### 2026-12-28: todo の項目の選び方を見直した

- ユーザが作業 PC に doxygen と Clang を入れ、todo の 2 項目に対応することにした (D2)。Clang でのビルドと doxygen を scratchpad で確かめた (§2.5、§2.6、`.tmp/plan-clang-doxygen-probe.sh`)。Clang 18 でもライブラリの中身の検査は通り、警告が 17 か所あった。その 1 つは `XpmTile::height()` の不具合だった。doxygen の設定に関わる警告は、todo のとおりの 2 件だった。
- ユーザが、SOVERSION は rcssserver のプロトコルの版に対応させていて、librcsc の仕様の変更では変わらないと示した (D3)。todo の SOVERSION の項目は消し、規則を文書に書く (S13)。
- ユーザが、S5 を Phase 2 に含めると決めた (D4)。
- Clang と doxygen、SOVERSION の説明を Phase 3 にし、deprecated の API を消す作業を Phase 4 にした (S1)。
- 計画書のファイル名を、`2026-12-28-00_maintenance-2.md` から `2026-12-28-00_maintenance.md` に変えた。LIB-02 の計画書とは日付で区別できる。ブランチの名前の案も `feature/maintenance` に変えた。
- 作業 PC に CppUnit がなく、手元ではユニットテストが作られないことがわかった (§2.8)。

この後: ユーザが未決事項 (§9) を決める。その後に、todo.md を直し、計画 ID を振って、計画 Issue と Phase 1〜4 のサブ Issue の案を示す。

### 2026-12-28: 未決事項を決め、todo.md を直した

- ユーザが作業 PC に `libcppunit-dev` と `libstdc++-14-dev` を入れた (§2.8)。Clang での確かめをやり直し、`--gcc-install-dir` なしで、ユニットテストを含む CTest の 35 個すべてが通った。ユニットテストの Clang の警告が 1 か所増え、計 18 か所になった (§2.5)。
- ユーザが、doxygen の設定を S12 の案のとおりにすると決めた (D5)。
- ユーザが、SOVERSION は 20 で、`MAX_PROTOCOL_VERSION` の 19.0 が誤りであると示した。rcssserver 20 は正式にリリースされておらず、完全なテストはできない (D6)。`MAX_PROTOCOL_VERSION` の使われ方と、rcssserver の develop と master が登録するプロトコルの版を調べた (§2.7)。どちらも 19 までだった。Phase 3 で 20.0 に直し、librcsc の側をテストで確かめる案にした (S14、§9)。
- ユーザが、ブランチの名前と todo.md の直し方を案のとおりにすると決めた (D7)。todo.md を §2.4 のとおりに直した。LIB-01 でチェックを入れた 3 項目と、SOVERSION の項目を消し (「利用側から librcsc の版を確かめる仕組み」の節は、項目がなくなったので節ごと消した)、この計画で対応する 4 項目と、doxygen の説明のない警告の項目に書き足した。

この後: S14 を確かめた後に、計画 ID を振って、計画 Issue と Phase 1〜4 のサブ Issue を作る。

### 2026-12-28: 計画を確定した

- ユーザが、`MAX_PROTOCOL_VERSION` はこの計画では直さず、rcssserver の側で版 20 の用意ができてから上げると決めた (D8)。S14 は採らない。Phase 3 から `MAX_PROTOCOL_VERSION` と `run_test_coach_agent` の作業を外し、Phase 3 の名前を「Clang でのビルド、doxygen の設定、SOVERSION の規則」に変えた (§4.3、§4.5、§5〜§8)。未決事項 (§9) はなくなった。
- `docs/todo.md` に、この計画の節を作り、`MAX_PROTOCOL_VERSION` を 20.0 に上げる項目を足した。上げるときのテストの案 (S14) も、その項目に書いた (§2.4)。
- 計画 ID を LIB-05 とし、計画 Issue と Phase 1〜4 のサブ Issue を作った (冒頭の表、「Phase と Issue」の表)。ユーザが、`develop` の `55d8094` から `feature/maintenance` を作った (D7)。

この後: ユーザの確認を受けてから、Phase 1 を始める。

### 2026-12-28: Phase 1 を実装した

- ユーザの確認を受けて、Phase 1 を始めた。
- `test/BuildTestProject.cmake` で、プログラムを動かす直前に `LD_LIBRARY_PATH` と `DYLD_LIBRARY_PATH` を外し (S2)、`find_package` のテストのプログラムが、読み込んだ librcsc のファイルを `dladdr()` で確かめるようにした (S3)。`dladdr()` には、`rcsc::version()` が返す文字列のアドレスを渡した (4.1.2)。
- 前の版の librcsc と、同じ版の別の librcsc を scratchpad にインストールして、直す前と後の `find_package` を比べた。直す前は、前の版で失敗し、同じ版の別の librcsc では、そのライブラリを読み込んだまま通った。直した後は、どちらでも通り、テスト用に入れたライブラリを読み込んだ。S3 だけでも、別の librcsc を検出できた (4.1.2)。
- CTest の 35 個と、Autotools の `make check` の 29 個が、すべて通った。

この後: Phase 1 をプッシュし、CI を workflow_dispatch で動かす。ユーザの確認を受けてから、Phase 2 を始める。

### 2026-12-29: Phase 5 を足した

- ユーザが、Phase 1 で直したのは librcsc 自身のテストで、利用側 (soccerwindow2、helios) で要るのは、実行時に正しい版の librcsc を使っているかの確かめだと示した。利用側の版の確かめ方を調べた (§2.9)。利用側も `LD_LIBRARY_PATH` の別の librcsc を読み込みうるが、実行時に版を確かめている所はなかった。
- ユーザが、その確かめのためのインライン関数を `rcsc/version.h` に足す Phase を、この計画に足すと決めた (D9)。Phase 5 とし、設計を §4.5 に書いた (S15〜S18)。利用側で使うことは、追従 Issue で行う (S18)。
- 節の番号を変えた: 4.5 (利用側への影響) → 4.6。2026-12-28 の記録の「§4.5」は、旧の番号である。
- helios-base の手元のクローンが、GitHub の `develop` (`44de499`) まで更新されていたので、§3.3 の Phase 4 の項目に書き足した。
- ユーザが、関数名を `rcsc::check_library_version()` とすることを確かめた (S15)。
- Phase 5 のサブ Issue と、soccerwindow2、helios-base、helios の追従 Issue を作り、追従 Issue に Phase 5 の Issue の blocked by を付けた (冒頭の表、「Phase と Issue」の表、§4.6)。

この後: Phase 1 の完了をユーザが確かめた後、ユーザの確認を受けてから Phase 2 を始める。

### 2026-12-29: Phase 2 を実装した

- ユーザが Phase 1 の完了を確かめ、Phase 2 を始めると決めた。
- `GradationColorProvider::convertToColor()` で、値を初めに [0.0, 1.0] に収め (NaN は 0.0)、区間の番号の上限を直した (S4)。`RGBColor` のコンストラクタで、NaN を 0.0 にした (S5)。ユーザの指摘で、値を収める式を `std::isnan()` と `std::clamp()` で書いた (4.2.2)。
- テスト `run_test_color_provider` を足した。`rcsc/color` のソースを `_GLIBCXX_ASSERTIONS` を付けて直接コンパイルする (S6)。直す前のソースでは値 1.0 で止まり、直した後は、GCC と Clang と UBSan のどれでも通った (4.2.2)。
- `thermo_color_test` の出力が変わらないことを確かめた。CTest の 36 個、`make check` の 30 個、`make distcheck` が通った。

この後: Phase 2 をプッシュし、CI を workflow_dispatch で動かす。ユーザの確認を受けてから、Phase 3 を始める。

### 2026-12-29: Phase 3 を実装した

- ユーザが Phase 2 の完了を確かめ、Phase 3 を始めると決めた。ユーザが、CI の時間が延びるなら Clang の CI を省きたいと問い、待ち時間はほとんど延びないことを見て、足すと決めた (D10)。
- Clang の警告の 18 か所を直した (S10)。数えるだけの変数のうち、デバッグの出力で使う 4 か所は `[[maybe_unused]]` を付けて残した (4.3.2)。`XpmTile::height()` の不具合を直した。
- CI に `ubuntu-24.04` / `cmake` / `clang` の組を足した (S11)。`Doxyfile.in` の 2 つの設定を変えた (S12)。SOVERSION の規則を `docs/versioning.md` に書いた (S13)。todo の 2 項目にチェックを入れた。
- 手元で、CMake の Clang と GCC、Autotools の GCC で警告 0 件、CTest の 36 個と `make check` の 30 個、`check_library_contents.sh`、`make distcheck` が通った。doxygen の設定に関わる警告は出なくなった。Autotools を Clang でビルドすると、libtool のリンクで `-pthread` の警告が 1 件出るが、害はないので `docs/build.md` に書いた (4.3.2)。

この後: Phase 3 をプッシュし、CI を workflow_dispatch で動かす。ユーザの確認を受けてから、Phase 4 を始める。

### 2026-12-29: Phase 4 を実装した

- ユーザが Phase 3 の完了を確かめ、Phase 4 を始めると決めた。
- 述語の生ポインタの形 (コンストラクタ 15 個と `WorldModel` の関数 3 つ) と `rcsc/player/player_evaluator.h` を消した (S7)。
- 実装の後、ユーザが、`std::shared_ptr` の形も含めて、述語をポインタで渡す形をすべて消すと決めた (D11)。helios-base と helios に残っていた `std::shared_ptr` で渡す呼び出しは、ユーザが直して取り込んだ。`WorldModel` の `std::shared_ptr` の形 3 つと `NotPlayerPredicate( ConstPtr )` を消し、`ExistNearPlayerPlayerPredicate` を参照で受け取るようにした (S19)。
- `run_test_player_predicate` で、ポインタ (生ポインタと `std::shared_ptr`) がどの形でも受け付けられないことと、参照を受け付けることを `static_assert` で確かめるようにした (S8、4.4.2)。
- 手元で、CMake の GCC と Clang、Autotools で警告 0 件、CTest の 36 個と `make check` の 30 個、`make distcheck` が通った。インストールしたファイルに `player_evaluator.h` はなかった。新しいテストは、変更の前のヘッダでは、消した形を受け付けないことを確かめる 22 個の `static_assert` が失敗した。soccerwindow2 と、ユーザが直した後の helios-base、helios の `develop` は、変更の前と後のどちらの librcsc でも、警告 0 件でビルドできた (S9)。

この後: Phase 4 をプッシュし、CI を workflow_dispatch で動かす。ユーザの確認を受けてから、Phase 5 を始める。

### 2026-12-29: Phase 5 を実装した

- ユーザが Phase 4 の完了を確かめ、Phase 5 を始めると決めた。
- `rcsc/version.h` にインライン関数 `rcsc::check_library_version()` を足した (S15、S16)。`test/check_installed_version.sh` で、インストールした librcsc では true を返すことと、インストールしたライブラリの SONAME で作った偽のライブラリを `LD_LIBRARY_PATH` で読み込ませると false を返すことを確かめるようにした。`test/find_package/main.cpp` の版の比べを、この関数に置き換えた (S17、4.5.2)。
- `docs/build.md` に実行のときの確かめの説明と例を書き、`docs/versioning.md` の SOVERSION の節からも指した。`RELEASE_NOTES.md` に項目を足した。
- 実装の後、ユーザが、実行時に版の下限を確かめる関数は足さないと決めた (D12)。`docs/build.md` の「Checking the version」に、この関数は一致を確かめること、実行時に新しい版を受け入れない理由、下限はビルドのときに確かめれば読み込んだ librcsc も下限以上になることを書いた。
- 手元で、CMake の GCC と Clang、Autotools で警告 0 件、CTest の 36 個と `make check` の 30 個、Autotools のインストールへの `check-version`、`make distcheck` が通った。例のプログラムは、前の版の librcsc を `LD_LIBRARY_PATH` に入れるとメッセージを出して止まり、同じ版の別の librcsc では通った (4.5.2)。

この後: Phase 5 をプッシュし、CI を workflow_dispatch で動かす。ユーザの確認を受けてから、`git fetch origin` と `./bump-version.sh` で版を上げ、PR の案を示す。

### 2026-12-29: 版を付けた

- ユーザが Phase 5 の完了を確認し、取り込みの準備を指示した。
- `git fetch origin` の後、`develop` に新しいコミットはなかった (`55d8094` のまま)。`./bump-version.sh` で、この計画の版を `20261229.01` にした。`rcsc::check_library_version()` を使うプログラムが求める版は、この番号になる (§4.5)。
- 版を変えた後に、手元で確かめた (`.tmp/bump-check.sh`)。CMake (GCC) で警告 0 件、CTest の 36 個が通った。Autotools で警告 0 件、`make check` の 30 個、インストールしたものへの `check-version`、`make distcheck` が通った。CI の版の検査 (`test/check_version_bump.sh origin/develop`) も通った (ライブラリのファイルの変更は 21 個)。

この後: PR を作り、`develop` に取り込む。取り込みの後に、`rcsc::check_library_version()` を足した版を、利用側の追従 Issue (§4.6) に知らせる。
