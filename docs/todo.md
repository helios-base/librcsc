# 後で対応する作業

計画書で対象外にしたり見送ったりした作業と、後で対応することになった作業を記録する。

## 書き方

- 項目は、チェックボックスのリスト (`- [ ]`) で書く。記録した日付と、元の計画書の節や決定事項の番号を書く。
- 1 つの項目には 1 つの作業を書く。別の作業は、別の項目にする。
- 調べたことや経緯は、項目の下に、字下げしたチェックボックスのないリストで、日付を付けて書き足す。
- 計画で対応することになったら、その計画書と Phase を書き足す。チェックはまだ入れない。
- 対応を終えたら、チェックを入れ (`- [x]`)、対応した計画書の節を書き足す。チェックは、対応した作業と同じコミットで入れる。
- チェックを入れた項目は、対応した計画の計画 Issue が閉じた後、todo.md を整理するときに消す。経緯は計画書と Issue に残る。
- 古くなった項目 (ほかの所で対応したもの、状況が変わって要らなくなったもの、作業ではなく決定の記録になっているもの) は消す。消した理由は、そのコミットの計画書の記録 (計画書がなければコミットメッセージ) に書く。

## 同じオプションを複数受け付ける

- [x] (2026-11-28) ValuePtr に std::vector<std::string>* を足し、analyze() で値を足していく形にする。
  - (2026-12-21) `docs/plan/2026-12-21-00_maintenance.md` の Phase 4 で対応する。(S10、§4.4)
  - (2026-12-23) 対応した: `docs/plan/2026-12-21-00_maintenance.md` の Phase 4 で、同じオプションを何度でも受け付け、値を後ろに足していく形にした。表示はカンマで区切って 1 つにする。(S10、D9、4.4.2)

## RCG パーサの高速化 (`docs/plan/2026-11-24-02_rcg-parser-speedup.md`)

- [x] (2026-11-24) simdjson のシンボルを `librcsc.so` から公開しないようにする。librcsc を使うプログラムが別の版の simdjson を使うと、ぶつかるおそれがある。(§8)
  - (2026-11-25) 調べた方法。develop (`4291244`) の写しで試し、効くことを確かめた (リポジトリは変えていない)。
    - 今の状態: `librcsc.so` は約 4,800 個のシンボルを公開していて、そのうち 172 個が simdjson のもの (`simdjson::get_active_implementation()`、各 CPU 向けの `dom_parser_implementation`、vtable・typeinfo など)。Linux では `simdjson.h` の `SIMDJSON_DLLIMPORTEXPORT` は空で、simdjson は公開の範囲を指定していない。
    - 方法:
      1. `simdjson.cpp` だけを `-fvisibility=hidden -fvisibility-inlines-hidden` でコンパイルする。
      2. `parser_simdjson.cpp` で、標準のヘッダを先に読み込み、`#include "simdjson/simdjson.h"` を `#pragma GCC visibility push(hidden)` と `#pragma GCC visibility pop` で囲む (標準のヘッダを囲みの中で初めて読み込むと、その宣言まで非公開になるため)。
      3. `ParserSimdJSON::Impl` を `struct __attribute__(( visibility( "hidden" ) )) ParserSimdJSON::Impl` とする。中に simdjson の型を持つので、そうしないと GCC が `-Wattributes` の警告 (`declared with greater visibility than the type of its field`) を出す。
    - 結果 (CMake、GCC 13.3): 公開する simdjson のシンボルは 0 個になった (全体では 4,820 → 4,624 個)。`ParserSimdJSON` の公開の API (コンストラクタ、`parse()`、`parseData()`) は公開されたまま。ビルドの警告は 0 で、`ctest` の 19 個 (インストールしたヘッダ、`find_package`、インストールしたツールのテストを含む) はすべて通った。
    - 実際に入れるときに要ること:
      - Autotools: Automake では、ライブラリの中の 1 つのファイルだけにフラグを付けられない。`simdjson.cpp` を別の convenience library (`librcsc_rcg.la` に入れる) にして、そこに `-fvisibility=hidden` を付けるか、`#pragma` で囲んで `simdjson/simdjson.cpp` を読み込む包みのファイルを作るかを選ぶ。
      - 確かめる仕組み: `nm -D --defined-only librcsc.so` に simdjson のシンボルがないことを、テストか CI で確かめる。
      - Clang でも同じ `#pragma` とフラグが使える。GCC 15 でも警告が出ないかを CI で確かめる。
  - (2026-12-21) `docs/plan/2026-12-21-00_maintenance.md` の Phase 2 で対応する。(S5、§4.2)
  - (2026-12-21) 対応した: `docs/plan/2026-12-21-00_maintenance.md` の Phase 2 で、上の方法で隠した。Autotools は `simdjson.cpp` を別の convenience library (`librcsc_rcg_simdjson.la`) にした。`test/check_library_contents.sh` で、公開する simdjson の記号がないことを CI で確かめる。Clang では確かめていない (下の項目)。(S5、4.2.2)
- [ ] (2026-11-24) ライブ受信 (`ParserSimdJSON::parseData()`、`ParserV4::parseLine()`) の速さ。1 パケットずつの解析で、今は問題にならないため見送った。(§8)
- [ ] (2026-11-24) `rcsc::gzifstream` 自体の速さ (8192 バイトのバッファなど)。(§8)
- [ ] (2026-11-24) v1〜v3 (バイナリ) のパーサの速さ。(§8)
- [x] (2026-11-24) パラメータの既定値を rcssserver に合わせる見直し (rcssmonitor の PR #65 の B-9)。(§8)
  - (2026-12-21) `docs/plan/2026-12-21-00_maintenance.md` の Phase 4 で対応する。rcssmonitor (develop `0431964`) と比べ、`ServerParamT` 31、`PlayerParamT` 8、`PlayerTypeT` 4 の値が違った。(S12、§2.5、§4.4)
  - (2026-12-23) 対応した: `docs/plan/2026-12-21-00_maintenance.md` の Phase 4 で、`rcsc::rcg` の `ServerParamT` 33、`PlayerParamT` 8、`PlayerTypeT` 4 の既定値を rcssserver (develop `9029fb5`) に合わせた。(S12、4.4.2)
- [x] (2026-11-24) `example/` の修正。古いライブラリ名や、ないヘッダ (`rcsc/rcg/factory.h` など) を使っていて、ビルドできない。(§8。`docs/plan/2026-11-21_boost-cmake-maintenance.md` にも記録がある)
  - (2026-12-21) `docs/plan/2026-12-21-00_maintenance.md` の Phase 5 で対応する。(S13、§4.5)
  - (2026-12-23) 対応した: `docs/plan/2026-12-21-00_maintenance.md` の Phase 5 で、5 つの例を今の API で書き直し、CMake (`LIBRCSC_BUILD_EXAMPLES`) と Autotools (`--enable-example`) でビルドできるようにした。CI でビルドする。使わないデータのファイルは消した。(S13、D11、4.5.2)
- [ ] (2026-11-25) simdjson の On-Demand の対象の CPU を選ぶ手段 (CMake・configure のオプション) は、測って差がなかったため設けなかった。JSON の解析がさらに速くなり、SIMD が効く部分の割合が増えたら、測り直す。(S14、§4.2.2)
- [ ] (2026-11-25) JSON の show のボールの高さ (`ball.z`) と鉛直方向の速さ (`ball.vz`) を読むこと。rcssmonitor は、計画中の 2.5 次元のシミュレータのために `BallT` に `z_`・`vz_` を足して読んでいるが、今のサーバもログもその値を書かず、キーの名前も仮のため見送った。サーバの形式が決まったら、`rcsc::rcg::BallT` に足し、読み込みと書き出し (`serializer_json` など) を直す。今は知らないキーとして飛ばす。(D9、§4.6)
- [x] (2026-11-26) `rcsc::gzread_file()` が、通常のファイルでないもの (ディレクトリなど) を拒むようにする。`read_raw()` は `seekg( 0, end )` と `tellg()` で大きさを求めて `std::string::resize()` するため、ext4 のディレクトリでは `tellg()` がとても大きな値を返し、`std::length_error` が `gzread_file()` の外に出る (tmpfs では `tellg()` が -1 になり、false を返す)。soccerwindow2 の PR #99 の CI (テスト `rcg_loading`) で見つかり、soccerwindow2 では `gzread_file()` を try/catch で囲んで守った (soccerwindow2 の `docs/plan/2026-11-25-00_rcg-load-in-memory.md` D14)。直すときは、`stat()` (または `std::filesystem::is_regular_file()`) で通常のファイルかを確かめる、`tellg()` の値を確かめる、例外を捕まえて false を返す、などを考え、`run_test_gzread_file` にディレクトリの場合を加える。(S16、§4.3)
  - (2026-12-21) `docs/plan/2026-12-21-00_maintenance.md` の Phase 4 で対応する。(S11、§4.4)
  - (2026-12-23) 対応した: `docs/plan/2026-12-21-00_maintenance.md` の Phase 4 で、`std::filesystem::status()` で通常のファイルかを確かめ、読み込みの例外を捕まえて false を返すようにした。`run_test_gzread_file` にディレクトリとシンボリックリンクの場合を加えた。(S11、4.4.2)

## C++20 への移行 (`docs/plan/2026-12-16-00_cxx20-migration.md`)

- [ ] (2026-12-16) 文字列の解析と書式を標準の機能に置き換える: `sscanf`・`strtol`・`strtod`・`atoi` など (約 280 か所。サーバのメッセージ、rcg、フォーメーションの解析) → `std::from_chars`、`snprintf` など (約 70 か所) → `std::format`。Logger の printf 形式の公開 API (`dlog.addText()` など) も含む。空白や `+` の扱いなどで解析の結果が変わりやすく、解析の速さにも関わるため、回帰テストを用意してから別の計画で行う。`rcsc/rcg/parser_v4.cpp` の sscanf の書式と引数の型の不一致 (`-Wpedantic` で 13 件。`%hd` に `UInt16 *`、`%x` に `int *`) も、そのときに直す。(D5、§2.2、§8)
- [ ] (2026-12-16) C++23 に上げたら、`rcsc::rcg::byteswap16()`・`byteswap32()` (`rcsc/rcg/detail/byteorder.h`) を `std::byteswap` に替える。(S3、§8)
- [x] (2026-12-16) ビルドに入っていない古いファイルを消すか、`obsolete/` に移す。C++17 でもコンパイルできない: `rcsc/coach/clang_manager.cpp`、`rcsc/coach/player_change_state.cpp`、`rcsc/coach/cycle_data.cpp`、`rcsc/player/player_object_updater.cpp`、`rcsc/player/intercept_simulator_self_v7.cpp`、`rcsc/player/intercept_simulator_self_v13.cpp`、`rcsc/geom/test_qhull_delaunay.cpp`、`rcsc/geom/test_qhull_voronoi.cpp`。(§2.2、§8)
  - (2026-12-17) ビルドにもインストールにも入らないヘッダもある: 上のファイルのヘッダ (`clang_manager.h`、`cycle_data.h`、`player_change_state.h`、`player_object_updater.h`、`intercept_simulator_self_v7.h`、`intercept_simulator_self_v13.h`) のほかに、`rcsc/coach/soccer_adviser.h`、`rcsc/common/soccer_condition.h`、`rcsc/geom/segment_intersection.h`、`rcsc/player/action_types.h`、`rcsc/player/ball_state.h`、`rcsc/rcsc.h`。このうち `soccer_condition.cpp`、`segment_intersection.cpp`、`ball_state.cpp` は、`.cpp` もビルドに入っていない。C++20 への移行の Phase 4 で、ビルドの依存関係から置き換えの範囲を求めたときに見つけた。(4.4.2)
  - (2026-12-21) `docs/plan/2026-12-21-00_maintenance.md` の Phase 5 で対応する。消すか移すかは Phase 5 の初めに決める。(§3.3、§4.5)
  - (2026-12-23) 対応した: `docs/plan/2026-12-21-00_maintenance.md` の Phase 5 で、ファイルごとに決めた (D10)。`intercept_simulator_self_v7.*`・`intercept_simulator_self_v13.*` は `obsolete/` に移し、`player_object_updater.*` は残して別の項目にした (下の「Issue #135〜#137 と todo の項目への対応」の節)。ほかは消した。(4.5.2)
- [ ] (2026-12-16) C++20 への移行の計画で `static constexpr` にしない `static const` のメンバ。`std::string` の 14 (`ServerParam` の `DEFAULT_TEAM_L_START` など、`FormationDT::NAME`、`FormationStatic::NAME`) は、`std::string_view` にすれば constexpr にできるが、型が変わり、利用側の使い方に関わる。`ViewGridMap` の 6 (`PITCH_MAX_X`、`PITCH_MAX_Y`、`PITCH_LENGTH`、`PITCH_WIDTH`、`GRID_X_SIZE`、`GRID_Y_SIZE`) は `std::ceil` で計算するため、C++23 に上げたら constexpr にできる。`Vector2D::INVALIDATED` は、クラスの中では型が完成していないため残す。(S16、§8)
- [ ] (2026-12-16) Boost を使わないようにする。`boost/property_tree` (JSON と INI の読み込み) と Boost.Spirit Classic (`rcsc/clang/clang_parser.cpp`) の代わりが要る。(§2.7、§8)
  - (2026-12-18) Spirit Classic を置き換えるときは、`clang_parser.cpp` の解析用のスタック (`Item` の共用体に生ポインタで持つトークンや条件など) も、所有がはっきりする形 (`std::variant` とスマートポインタなど) にする。C++20 への移行の Phase 4 では、Spirit と一体のため見送った。(D15、4.4.2)
- [ ] (2026-12-16) 公開のマクロ (`PLAYMODE_STRINGS`、`BALL_STATUS_STRINGS`、`SAY_CHARACTERS`、`CLANG_TYPE_NAMES`) を constexpr の配列にする。利用側が使うため、利用側と合わせて行う。(S10、§8)
- [x] (2026-12-16) `rcsc/coach/coach_visual_sensor.cpp` の `parseV7()`・`parseV6()` の先頭の比較は、条件が逆になっている (`"(see_global "` で始まらないときに 12 文字読み飛ばす)。`"(see_global "` のメッセージは `else if` の側で 9 文字読み飛ばされるが、その後で `)` を探して読み飛ばすため、結果は同じになっている。C++20 への移行の Phase 3 では、挙動を変えないため条件の意味を保った。直すときは、`(ok look ` の場合も含めて、読み飛ばす長さが合うことをテストで確かめる。(4.3.2)
  - (2026-12-16) 対応した: C++20 への移行の Phase 3 で、条件を正し、知らないメッセージを読まないようにした。テスト `run_test_coach_visual_sensor` を足した。(D13、4.3.2)
- [x] (2026-12-16) `rcsc/formation/formation_parser_v3.cpp` は、CRLF の行のファイルを読めない。`"End Roles"` と `"End"` の行を `!=` で比べるため、行の末尾の `\r` で失敗する (`"End Samples"` の行は、C++20 への移行の Phase 3 で `starts_with()` にしたので受け付ける)。直すときは、ほかの版のパーサも含めて、行の末尾の `\r` の扱いをそろえ、テストで確かめる。(4.3.2、D12)
  - (2026-12-16) 対応した: C++20 への移行の Phase 3 で、テキストのパーサ (v1、v2、v3、static、CSV) のすべてが、行の末尾の `\r` を取り除く `rcsc::detail::getline()` (`rcsc/formation/detail/getline.h`) で行を読むようにした。`run_test_formation` に CRLF のテストを足した。(D13、S19、4.3.2)
- [x] (2026-12-16) `rcsc/formation/formation_parser_v1.cpp` の `parseData()` は、`"End"` の行を読むと学習 (`train()`) をせずに `true` を返す。`"End"` のある v1 のファイルは、データが 0 件のフォーメーションになり、位置が無効になる (`"End"` がなければ、ファイルの終わりで学習する)。直すときは、`"End"` で繰り返しを抜けて学習するようにし、`run_test_formation` の `FormationParserLineEndingTest::testV1` で、データを書いたとおりの値と比べる。(4.3.2)
  - (2026-12-16) 対応した: C++20 への移行の Phase 3 で、`"End"` で繰り返しを抜けて学習するようにした。`testV1` で、`"End"` がある場合とない場合のデータを比べる。(D14、4.3.2)
- [x] (2026-12-18) 生ポインタで所有を受け渡す公開 API。`WorldModel::getPlayers()`・`countPlayer()` などは、受け取った `const PlayerPredicate *` を中で `delete` する。`AbstractPlayerObject` の `PlayerEvaluator *` も同じ。helios-base と helios は `getPlayers( new TeammatePlayerPredicate( ... ) )` のように呼んでいるので、`std::unique_ptr` などで受ける形に変えるときは、利用側の追従 Issue を伴う別の計画にする。C++20 への移行の Phase 4 で見送った。(D15、4.4.2)
  - (2026-12-21) Issue https://github.com/helios-base/librcsc/issues/137 にした。`docs/plan/2026-12-21-00_maintenance.md` の Phase 3 で、述語と評価関数の API を対応する。`PlayerAgent` の API は、下の別の項目にした。(S6、S7、§4.3)
  - (2026-12-22) 対応した: `docs/plan/2026-12-21-00_maintenance.md` の Phase 3 で、述語と評価関数を参照で受け取る形 (比較器は評価関数をコピーして持つ形) を足し、生ポインタの形に `[[deprecated]]` を付けた。どこからも使っていない `AbstractPlayerObject::get_minimum_evaluation()`・`get_maximum_evaluation()` は消した。生ポインタの形を消すことは、下の別の項目にした。(S7、D6、4.3.2)
- [ ] (2026-12-18) Delaunay の内部構造 (`rcsc/geom/delaunay_triangulation_core.h`・`.cpp` の `Edge`・`Triangle`・四分木) の、生ポインタで持つ所有。互いに指し合うグラフ構造で、速さにも関わる。C++20 への移行の Phase 4 で見送った。(D15、4.4.2)
- [x] (2026-12-18) `CoachWorldState` の選手の配列 (`M_all_players` を `delete` する) と、生ポインタを返す `CoachPlayerObject::clone()`。C++20 への移行の Phase 4 で見送った。(D15、4.4.2)
  - (2026-12-21) `docs/plan/2026-12-21-00_maintenance.md` の Phase 3 で対応する。(S9、§4.3)
  - (2026-12-22) 対応した: `docs/plan/2026-12-21-00_maintenance.md` の Phase 3 で、選手をプレイヤー側の `PlayerObject` と同じく値で持つ形 (`CoachPlayerObject::List`) にし、使われなくなった `CoachPlayerObject::clone()` を消した。(S9、D8、4.3.2)
- [x] (2026-12-19) API の文書 (`make doc`、`./cmake-helper.sh doc`) の doxygen の警告のうち、第三者のコードと書き誤りの分。Doxygen 1.9.8 で 2536 件の警告が出て、第三者のコードの simdjson (`rcsc/rcg/simdjson/`) から 965 件、知らないコマンド (`@error`、`\param` の書き誤りの `\aram` など) が 64 件、引数の説明に関わるものが 125 件ある。simdjson は `Doxyfile.in` の `EXCLUDE` に入れることを考える。C++20 への移行の Phase 6 (ビルドの検査の整理と `doc` ターゲットの追加) では扱わなかった。(4.6.2、§8)
  - (2026-12-21) `docs/plan/2026-12-21-00_maintenance.md` の Phase 5 で対応する。説明のないものの警告は、下の別の項目にした。(S14、§4.5)
  - (2026-12-23) 対応した: `docs/plan/2026-12-21-00_maintenance.md` の Phase 5 で、simdjson を `EXCLUDE` に入れ、書き誤り (知らないコマンド、引数の名前、HTML のタグとみなされる書式、戻り値の説明の重複、`\file` の名前など) をすべて直し、`Doxyfile.in` の古いタグを消した。警告は 2571 件から 1325 件になった。設定に関わる 2 件は、下の別の項目にした。(S14、D13、4.5.2)
- [ ] (2026-12-19) doxygen の警告のうち、説明のないもの (`is not documented`) の 2176 件。`ServerParam`・`rcg::ServerParamT` のメンバが多い。文書のコメントを書く作業で、`WARN_IF_UNDOCUMENTED` などの設定とあわせて考える。(4.6.2、§8)
  - (2026-12-23) `docs/plan/2026-12-21-00_maintenance.md` の Phase 5 の後は 1323 件 (simdjson を除き、古いファイルを消した後)。

## Issue #135〜#137 と todo の項目への対応 (`docs/plan/2026-12-21-00_maintenance.md`)

- [ ] (2026-12-21) `PlayerAgent` の、生ポインタで所有を受け取る API (`setArmAction()`、`setNeckAction()`、`setViewAction()`、`setFocusAction()`、`addSayMessage()`、`setIntention()`、`addSayMessageParser()`、`addFreeformMessageParser()`)。helios-base と helios で `new` を伴う呼び出しが 900 か所を超え、古い形に `[[deprecated]]` を付けると、利用側のビルドが警告で埋まるため見送った。所有を移す形 (`std::unique_ptr` で受ける形など) を足すときは、古い形を残すかを含めて、利用側と合わせて決める。(S6、§2.4、§8)
- [ ] (2026-12-21) 述語と評価関数の、生ポインタの形の API (`WorldModel::getPlayers( const PlayerPredicate * )` など) を消す。この計画の Phase 3 で `[[deprecated]]` を付ける。helios-base と helios が追従した後に消す。(S7、§8)
  - (2026-12-22) 評価関数の生ポインタの形は、Phase 3 で `AbstractPlayerObject::get_minimum_evaluation()`・`get_maximum_evaluation()` を消し (D6)、`PlayerEvaluatorComparator` は下の `PlayerEvaluator` の項目に含めた。残るのは述語の生ポインタの形 (`WorldModel::getPlayers()`・`countPlayer()`、`AndPlayerPredicate`・`OrPlayerPredicate`・`NotPlayerPredicate` のコンストラクタ) である。下の項目と一緒に行う。
- [ ] (2026-12-22) `rcsc/player/player_evaluator.h` (`PlayerEvaluator`、派生クラス 6 つ、`PlayerEvaluatorComparator`) を消す。名前から用途がわかりにくく、使い勝手も悪いため使われていない。この計画の Phase 3 で `[[deprecated]]` を付けた。helios-base と helios の `body_clear_ball2009.cpp` が使い、ほかに `player_evaluator.h` を読み込むだけのファイルが helios-base に 1 個、helios に 6 個ある。それらの追従 (https://github.com/helios-base/helios-base/issues/51 、https://github.com/helios-base/helios/issues/856 ) の後、上の述語の生ポインタの形と一緒に消す。インストールするヘッダの一覧 (`rcsc/player/CMakeLists.txt`・`Makefile.am`) からも外す。(D7、4.3.2、§8)
- [ ] (2026-12-21) `rcsc/net` を boost::asio に置き換える。置き換えるときは、`OnlineClient` が送り先 (`boost::asio::ip::udp::endpoint`) を持ち、`send_to()`・`receive_from()` で送受信する。初期化のポートからのデータグラムでは送り先を替えない決まり (S2) を保つ。今の `UDPSocket` の、受け取るたびに送り先を送り元で上書きする `readDatagram( buf, len )` と、その送り先へ送る `writeDatagram( data, len )` はなくす。(D5、S2、4.1.2、§8)
  - (2026-12-21) この計画の Phase 1 では、`rcsc/net` の公開 API を変えないため、`OnlineClient` が送り先を持つ形にし、`UDPSocket` の送り先 (`M_peer_address`) は初期化の送り先のまま残した。送り先を 2 か所で持つように見えるが、asio のソケットは接続しなければ相手を持たないため、置き換えれば解消する。受け取るたびに `HostAddress` (pimpl) を確保することもなくなる。
  - (2026-12-21) 参考: rcssserver (develop `9029fb5`) の `src/client.cpp` (rcssclient) は asio で、ソケットを接続せず、送り先の endpoint をクライアントが持つ。ただし、送り元が初期化のポートでも送り先を替える。
- [ ] (2026-12-23) 選手の照合 (見えた選手を記憶の選手に対応付ける処理) を `WorldModel` から分ける。`WorldModel::localizePlayers()`・`checkTeamPlayer()`・`checkUnknownPlayer()` は約 950 行の一続きの処理で、入力と出力がはっきりしているため、分ければ `WorldModel` を組み立てずにテストでき、位置推定 (`Localization`) と同じく差し替えられる。分けるときは、今の実装を挙動を変えずに切り出してテストを足し、照合の後の処理 (幽霊の確認、衝突、聴覚での更新) との境界を決める。ビルドに入っていない `rcsc/player/player_object_updater.*` (2012 年の、照合のアルゴリズムが違う試作) と、`localizePlayers()` の先頭の、それに切り替える `#if 0` の分岐の扱いも、そのときに決める。(D10、§8)
- [ ] (2026-12-23) doxygen の設定に関わる 2 件の警告。出力の言語 (`OUTPUT_LANGUAGE = Japanese`) の翻訳が古いこと (Doxygen 1.9.8) と、`vector_2d.h` を読み込む図のノードの数が上限 (`DOT_GRAPH_MAX_NODES = 50`) を超えること。言語を英語にするか、上限を上げるかを決める。(D13、4.5.2)
- [ ] (2026-12-21) Clang で librcsc をビルドし、Phase 2 の変更が効くことを確かめる。`-fmacro-prefix-map` の 2 つの対応の順 (古い Clang は長い接頭辞を、新しい Clang は後の対応を使うはず)、`parser_simdjson.cpp` の `#pragma GCC visibility` と `simdjson.cpp` の `-fvisibility=hidden` を、`test/check_library_contents.sh` で確かめる。Clang は手元にも CI にもなく、確かめていない。CI に Clang の job を足すことも考える。(4.2.2)
