# 後で対応する作業

計画書で対象外にしたり見送ったりした作業と、後で対応することになった作業を記録する。
各項目には、記録した日付と、元の計画書の節や決定事項の番号を書く。
対応したら、その項目に、対応した計画書や PR を書き添える。

## 同じオプションを複数受け付ける

- (2026-11-28) ValuePtr に std::vector<std::string>* を足し、analyze() で値を足していく形にする。

## RCG パーサの高速化 (`docs/plan/2026-11-24-02_rcg-parser-speedup.md`)

- (2026-11-24) soccerwindow2 で rcg のファイルを読む所を、`rcsc::gzread_file()` とメモリの経路 (`Parser::create( data, size )`・`Parser::parse( data, size, handler )`) に替える。soccerwindow2 の別の計画で行う。今の `gzifstream` と `parse( std::istream & )` のままでも解析は速くなるが、`gzifstream` での展開の遅さは残る。(§8)
  - (2026-11-25) 試しのビルドで測った: `MainData::openRCG()` を替えるだけで、ログを開く時間が JSON で約 115 → 54 ms、ULG5 で約 96 → 48 ms、ULG6 で約 77 → 41 ms になる (rcssmonitor と同じ水準)。(§4.7.2)
- (2026-11-24) simdjson のシンボルを `librcsc.so` から公開しないようにする。librcsc を使うプログラムが別の版の simdjson を使うと、ぶつかるおそれがある。(§8)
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
- (2026-11-24) ライブ受信 (`ParserSimdJSON::parseData()`、`ParserV4::parseLine()`) の速さ。1 パケットずつの解析で、今は問題にならないため見送った。(§8)
- (2026-11-24) `rcsc::gzifstream` 自体の速さ (8192 バイトのバッファなど)。(§8)
- (2026-11-24) v1〜v3 (バイナリ) のパーサの速さ。(§8)
- (2026-11-24) パラメータの既定値を rcssserver に合わせる見直し (rcssmonitor の PR #65 の B-9)。(§8)
- (2026-11-24) `example/` の修正。古いライブラリ名や、ないヘッダ (`rcsc/rcg/factory.h` など) を使っていて、ビルドできない。(§8。`docs/plan/2026-11-21_boost-cmake-maintenance.md` にも記録がある)
- (2026-11-25) simdjson の On-Demand の対象の CPU を選ぶ手段 (CMake・configure のオプション) は、測って差がなかったため設けなかった。JSON の解析がさらに速くなり、SIMD が効く部分の割合が増えたら、測り直す。(S14、§4.2.2)
- (2026-11-25) JSON の show のボールの高さ (`ball.z`) と鉛直方向の速さ (`ball.vz`) を読むこと。rcssmonitor は、計画中の 2.5 次元のシミュレータのために `BallT` に `z_`・`vz_` を足して読んでいるが、今のサーバもログもその値を書かず、キーの名前も仮のため見送った。サーバの形式が決まったら、`rcsc::rcg::BallT` に足し、読み込みと書き出し (`serializer_json` など) を直す。今は知らないキーとして飛ばす。(D9、§4.6)
- (2026-11-26) `rcsc::gzread_file()` が、通常のファイルでないもの (ディレクトリなど) を拒むようにする。`read_raw()` は `seekg( 0, end )` と `tellg()` で大きさを求めて `std::string::resize()` するため、ext4 のディレクトリでは `tellg()` がとても大きな値を返し、`std::length_error` が `gzread_file()` の外に出る (tmpfs では `tellg()` が -1 になり、false を返す)。soccerwindow2 の PR #99 の CI (テスト `rcg_loading`) で見つかり、soccerwindow2 では `gzread_file()` を try/catch で囲んで守った (soccerwindow2 の `docs/plan/2026-11-25-00_rcg-load-in-memory.md` D14)。直すときは、`stat()` (または `std::filesystem::is_regular_file()`) で通常のファイルかを確かめる、`tellg()` の値を確かめる、例外を捕まえて false を返す、などを考え、`run_test_gzread_file` にディレクトリの場合を加える。(S16、§4.3)

## C++20 への移行 (`docs/plan/2026-12-16-00_cxx20-migration.md`)

- (2026-12-16) 文字列の解析と書式を標準の機能に置き換える: `sscanf`・`strtol`・`strtod`・`atoi` など (約 280 か所。サーバのメッセージ、rcg、フォーメーションの解析) → `std::from_chars`、`snprintf` など (約 70 か所) → `std::format`。Logger の printf 形式の公開 API (`dlog.addText()` など) も含む。空白や `+` の扱いなどで解析の結果が変わりやすく、解析の速さにも関わるため、回帰テストを用意してから別の計画で行う。`rcsc/rcg/parser_v4.cpp` の sscanf の書式と引数の型の不一致 (`-Wpedantic` で 13 件。`%hd` に `UInt16 *`、`%x` に `int *`) も、そのときに直す。(D5、§2.2、§8)
- (2026-12-16) `rcsc/net` のソケット API (`sockaddr_in` のポート番号など) の `htons` などは、`std::endian` に置き換えずに残した。ソケット API のために `<arpa/inet.h>` などがどのみち要るため。(D6、§8)
- (2026-12-16) C++23 に上げたら、`rcsc::rcg::byteswap16()`・`byteswap32()` (`rcsc/rcg/detail/byteorder.h`) を `std::byteswap` に替える。(S3、§8)
- (2026-12-16) ビルドに入っていない古いファイルを消すか、`obsolete/` に移す。C++17 でもコンパイルできない: `rcsc/coach/clang_manager.cpp`、`rcsc/coach/player_change_state.cpp`、`rcsc/coach/cycle_data.cpp`、`rcsc/player/player_object_updater.cpp`、`rcsc/player/intercept_simulator_self_v7.cpp`、`rcsc/player/intercept_simulator_self_v13.cpp`、`rcsc/geom/test_qhull_delaunay.cpp`、`rcsc/geom/test_qhull_voronoi.cpp`。(§2.2、§8)
  - (2026-12-17) ビルドにもインストールにも入らないヘッダもある: 上のファイルのヘッダ (`clang_manager.h`、`cycle_data.h`、`player_change_state.h`、`player_object_updater.h`、`intercept_simulator_self_v7.h`、`intercept_simulator_self_v13.h`) のほかに、`rcsc/coach/soccer_adviser.h`、`rcsc/common/soccer_condition.h`、`rcsc/geom/segment_intersection.h`、`rcsc/player/action_types.h`、`rcsc/player/ball_state.h`、`rcsc/rcsc.h`。このうち `soccer_condition.cpp`、`segment_intersection.cpp`、`ball_state.cpp` は、`.cpp` もビルドに入っていない。C++20 への移行の Phase 4 で、ビルドの依存関係から置き換えの範囲を求めたときに見つけた。(4.4.2)
- (2026-12-16) C++20 への移行の計画で `static constexpr` にしない `static const` のメンバ。`std::string` の 14 (`ServerParam` の `DEFAULT_TEAM_L_START` など、`FormationDT::NAME`、`FormationStatic::NAME`) は、`std::string_view` にすれば constexpr にできるが、型が変わり、利用側の使い方に関わる。`ViewGridMap` の 6 (`PITCH_MAX_X`、`PITCH_MAX_Y`、`PITCH_LENGTH`、`PITCH_WIDTH`、`GRID_X_SIZE`、`GRID_Y_SIZE`) は `std::ceil` で計算するため、C++23 に上げたら constexpr にできる。`Vector2D::INVALIDATED` は、クラスの中では型が完成していないため残す。(S16、§8)
  - (2026-12-18) C++20 への移行の Phase 5 で、`static constexpr` にするのを、もともとクラスの中で値を書いていたもの、定義や約束で決まる値、番兵の値の 79 個に絞った。librcsc の実装で決めた調整値 13 (`EPSILON` などのしきい値、`Segment2D::CALC_ERROR`、`FormationData` の `PRECISION`・`MAX_DATA_SIZE`・`NEAR_DIST_THR`、`WorldModel::MAX_RECORD`、`ViewGridMap` の `GRID_LENGTH`・`GRID_RADIUS`) と、rcssserver の既定値 226 (`ServerParam` の 197、`PlayerParam` の 29) は、意図して `.cpp` で定めるまま残した。ヘッダに書くと、値を変えたときにそのヘッダを読むすべてのコードの再コンパイルが要り、値が利用側のバイナリに埋め込まれて、ライブラリだけを更新したときにライブラリと食い違うため。これらを `constexpr` にするときは、この点を考え直す。(D19、4.5.2、§8)
- (2026-12-16) Boost を使わないようにする。`boost/property_tree` (JSON と INI の読み込み) と Boost.Spirit Classic (`rcsc/clang/clang_parser.cpp`) の代わりが要る。(§2.7、§8)
  - (2026-12-18) Spirit Classic を置き換えるときは、`clang_parser.cpp` の解析用のスタック (`Item` の共用体に生ポインタで持つトークンや条件など) も、所有がはっきりする形 (`std::variant` とスマートポインタなど) にする。C++20 への移行の Phase 4 では、Spirit と一体のため見送った。(D15、4.4.2)
- (2026-12-16) 公開のマクロ (`PLAYMODE_STRINGS`、`BALL_STATUS_STRINGS`、`SAY_CHARACTERS`、`CLANG_TYPE_NAMES`) を constexpr の配列にする。利用側が使うため、利用側と合わせて行う。(S10、§8)
- (2026-12-16) `rcsc/coach/coach_visual_sensor.cpp` の `parseV7()`・`parseV6()` の先頭の比較は、条件が逆になっている (`"(see_global "` で始まらないときに 12 文字読み飛ばす)。`"(see_global "` のメッセージは `else if` の側で 9 文字読み飛ばされるが、その後で `)` を探して読み飛ばすため、結果は同じになっている。C++20 への移行の Phase 3 では、挙動を変えないため条件の意味を保った。直すときは、`(ok look ` の場合も含めて、読み飛ばす長さが合うことをテストで確かめる。(4.3.2)
  - (2026-12-16) 対応した: C++20 への移行の Phase 3 で、条件を正し、知らないメッセージを読まないようにした。テスト `run_test_coach_visual_sensor` を足した。(D13、4.3.2)
- (2026-12-16) `rcsc/formation/formation_parser_v3.cpp` は、CRLF の行のファイルを読めない。`"End Roles"` と `"End"` の行を `!=` で比べるため、行の末尾の `\r` で失敗する (`"End Samples"` の行は、C++20 への移行の Phase 3 で `starts_with()` にしたので受け付ける)。直すときは、ほかの版のパーサも含めて、行の末尾の `\r` の扱いをそろえ、テストで確かめる。(4.3.2、D12)
  - (2026-12-16) 対応した: C++20 への移行の Phase 3 で、テキストのパーサ (v1、v2、v3、static、CSV) のすべてが、行の末尾の `\r` を取り除く `rcsc::detail::getline()` (`rcsc/formation/detail/getline.h`) で行を読むようにした。`run_test_formation` に CRLF のテストを足した。(D13、S19、4.3.2)
- (2026-12-16) `rcsc/formation/formation_parser_v1.cpp` の `parseData()` は、`"End"` の行を読むと学習 (`train()`) をせずに `true` を返す。`"End"` のある v1 のファイルは、データが 0 件のフォーメーションになり、位置が無効になる (`"End"` がなければ、ファイルの終わりで学習する)。直すときは、`"End"` で繰り返しを抜けて学習するようにし、`run_test_formation` の `FormationParserLineEndingTest::testV1` で、データを書いたとおりの値と比べる。(4.3.2)
  - (2026-12-16) 対応した: C++20 への移行の Phase 3 で、`"End"` で繰り返しを抜けて学習するようにした。`testV1` で、`"End"` がある場合とない場合のデータを比べる。(D14、4.3.2)
- (2026-12-18) 生ポインタで持つ所有のうち、C++20 への移行の Phase 4 で見送ったもの (D15、4.4.2):
  - 所有を生ポインタで受け渡す公開 API。`WorldModel::getPlayers()`・`countPlayer()` などは、受け取った `const PlayerPredicate *` を中で `delete` する。`AbstractPlayerObject` の `PlayerEvaluator *` も同じ。helios-base と helios は `getPlayers( new TeammatePlayerPredicate( ... ) )` のように呼んでいるので、`std::unique_ptr` などで受ける形に変えるときは、利用側の追従 Issue を伴う別の計画にする。
  - Delaunay の内部構造 (`rcsc/geom/delaunay_triangulation_core.h`・`.cpp` の `Edge`・`Triangle`・四分木)。互いに指し合うグラフ構造で、速さにも関わる。
  - `CoachWorldState` の選手の配列 (`M_all_players` を `delete` する) と、生ポインタを返す `CoachPlayerObject::clone()`。
- (2026-12-19) API の文書 (`make doc`、`./cmake-helper.sh doc`) を作ると、doxygen が 2536 件の警告を出す (Doxygen 1.9.8)。説明のないもの (`is not documented`) が 2176 件で、`ServerParam`・`rcg::ServerParamT` のメンバが多い。第三者のコードの simdjson (`rcsc/rcg/simdjson/`) から 965 件出ている。ほかに、知らないコマンド 64 件 (`@error`、`\param` の書き誤りの `\aram` など)、引数の説明に関わるもの 125 件がある。文書のコメントを直す作業で、C++20 への移行の Phase 6 (ビルドの検査の整理と `doc` ターゲットの追加) では扱わなかった。直すときは、simdjson を `Doxyfile.in` の `EXCLUDE` に入れるか、`WARN_IF_UNDOCUMENTED` などの設定とあわせて考える。(4.6.2、§8)
