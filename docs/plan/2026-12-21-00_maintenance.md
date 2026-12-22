# Issue #135〜#137 と todo の項目への対応 計画

| 項目 | 内容 |
|---|---|
| 作成日 | 2026-12-21 |
| 最終更新日 | 2026-12-23 |
| 対象 | `develop` (`7d3f873`) |
| ブランチ | `feature/maintenance`。`develop` の `7d3f873` から、ユーザが GitHub で作る (D4) |
| 計画 ID | LIB-02 |
| 計画 Issue | https://github.com/helios-base/librcsc/issues/138 |
| 関連 | Issue: https://github.com/helios-base/librcsc/issues/135 、 https://github.com/helios-base/librcsc/issues/136 、 https://github.com/helios-base/librcsc/issues/137 。`docs/todo.md`。todo の項目の元: `docs/plan/2026-11-24-02_rcg-parser-speedup.md`、`docs/plan/2026-12-16-00_cxx20-migration.md` (LIB-01、https://github.com/helios-base/librcsc/issues/127 )。参照実装: rcssmonitor の `docs/plan/2026-11-11_3d-view.md` の B-9 (パラメータの既定値。develop `0431964`)。利用側の追従 Issue (§4.6): helios-base https://github.com/helios-base/helios-base/issues/51 、helios https://github.com/helios-base/helios/issues/856 、soccerwindow2 https://github.com/helios-base/soccerwindow2/issues/131 |

## Phase と Issue

| Phase | 内容 | 実装の記録 | Issue |
|---|---|---|---|
| 1 | オンラインのクライアントの送り先の修正 (§4.1、D1、S1、S2、S3) | 4.1.2 (2026-12-21) | https://github.com/helios-base/librcsc/issues/139 |
| 2 | `librcsc.so` に入るパスと公開する記号 (§4.2、D1、S4、S5) | 4.2.2 (2026-12-21) | https://github.com/helios-base/librcsc/issues/140 |
| 3 | 所有を生ポインタで受け渡す API の置き換え (§4.3、D1、D4、S6、S7、S8、S9) | 4.3.2 (2026-12-22) | https://github.com/helios-base/librcsc/issues/141 |
| 4 | オプションの複数の値、`gzread_file()`、rcg のパラメータの既定値 (§4.4、D1、D9、S10、S11、S12) | 4.4.2 (2026-12-23) | https://github.com/helios-base/librcsc/issues/142 |
| 5 | 古いファイル、`example/`、doxygen の警告の整理 (§4.5、D1、D4、D10、D11、D12、D13、S13、S14) | 4.5.2 (2026-12-23) | https://github.com/helios-base/librcsc/issues/143 |

## 1. 目的と方針

- Issue #135 (コーチが初期化のポートへ送る)、#136 (`librcsc.so` にソースの木の絶対パスが入る)、#137 (生ポインタで所有を受け取る公開 API) に対応する。
- `docs/todo.md` の項目のうち、このリポジトリの中で対応でき、利用側の追従が要らないか小さいものを、あわせて対応する。対応しない項目は、残すか消すかを決めて、todo.md を整理する (§2.6)。
- todo.md の書き方を、チェックボックスを使う形に改める (D2)。
- 挙動を変えるのは、不具合の修正 (§4.1、§4.4 の `gzread_file()`) と、rcg のパラメータの既定値 (§4.4) に限る。
- 公開 API は、新しい形を足し、古い形に `[[deprecated]]` を付けて残す。古い形は、利用側が追従した後に消す (§8)。(2026-12-22) どこからも使っていない `AbstractPlayerObject::get_minimum_evaluation()`・`get_maximum_evaluation()` は、例外として消した (D6)。

## 2. 現状 (`7d3f873`、2026-12-21 に調べた)

### 2.1 Issue #135: コーチが初期化のポートへ送る

- `UDPSocket::readDatagram( buf, len )` (`rcsc/net/udp_socket.cpp`) は、受け取ったデータグラムごとに、送り先 (`M_peer_address`) を送り元で上書きする。`OnlineClient::sendMessage()` (`rcsc/common/online_client.cpp`) は、この送り先へ送る。初期化の返事を専用のポートから受け取るまでは、送り先は初期化のポートのままである。
- `CoachAgent::handleTimeout()` (`rcsc/coach/coach_agent.cpp`) は、`last_decision_time_ != current_time_` で、`waited_msec >= 20 * slowDownFactor()` なら `action()` を呼ぶ。`last_decision_time_` は (-1, 0)、`current_time_` は (0, 0) で始まり、コーチの `interval_msec` の既定は 20 ms である。このため、サーバの初期化の返事が 20 ms より遅れると、コーチは何も受け取らないうちに `actionImpl()` を動かし、そこで送るコマンドは初期化のポートへ行く。
- rcssserver は、そのコマンドに初期化のポートから `(error only_init_allowed_on_init_port)` を返す。この返事を受け取ると、送り先は初期化のポートのままになる。
- 選手は、`isDecisionTiming()` が sense_body を受け取る前と同期モードで false を返すため、初期化の前には動かない。トレーナーの `handleTimeout()` は `action()` を呼ばない。初期化の前に動くのはコーチだけである。
- コードを読んで得た見立てで、実際の試合ではまだ確かめていない。Phase 1 で確かめる (§4.1)。

### 2.2 Issue #136: `librcsc.so` に入るソースの木のパス

- CMake のビルドでは `__FILE__` が絶対パスになり、strip した `librcsc.so` に、ソースの木のパスを含む文字列が 253 個残る。Autotools のビルドでは 0 個 (Issue #136 の調べ)。
- Issue の案 (`-fmacro-prefix-map=$<TARGET_PROPERTY:SOURCE_DIR>/=`) で 0 個になり、警告 0 件、CTest 23 件が通ることを、Issue の作成時に試している。
- インストールするヘッダ `rcsc/player/free_message.h`・`rcsc/common/free_message_parser.h` は、テンプレートの中で `__FILE__` を使う。利用側のコンパイルで展開されるため、上の変更では直らない。

### 2.3 simdjson の記号

- `librcsc.so` は、simdjson の記号を 172 個公開している。todo.md の記録 (2026-11-25) に、隠す方法を試した結果がある: `simdjson.cpp` だけを `-fvisibility=hidden -fvisibility-inlines-hidden` でコンパイルし、`parser_simdjson.cpp` の `#include "simdjson/simdjson.h"` を `#pragma GCC visibility push(hidden)`・`pop` で囲み、`ParserSimdJSON::Impl` を hidden にすると、0 個になる。
- 利用側は simdjson を直接使っていない。soccerwindow2 は公開 API の `rcsc/rcg/parser_simdjson.h` を使う。`simdjson/simdjson.h` はインストールしない (`noinst_HEADERS`)。

### 2.4 Issue #137: 生ポインタで所有を受け取る公開 API

- 受け取ったオブジェクトを中で `delete` する (`std::shared_ptr` に入れる) 公開 API:
  - 述語と評価関数: `WorldModel::getPlayers( const PlayerPredicate * )` (結果を返す形と `Cont &` に足す形)、`WorldModel::countPlayer( const PlayerPredicate * )`、`AbstractPlayerObject::get_minimum_evaluation()`・`get_maximum_evaluation()`、`PlayerEvaluatorComparator( const PlayerEvaluator * )`、`AndPlayerPredicate`・`OrPlayerPredicate`・`NotPlayerPredicate` のコンストラクタ。`getPlayers()`・`countPlayer()` には `std::shared_ptr< const PlayerPredicate >` を受け取る形もある。
  - `PlayerAgent`: `setArmAction()`、`setNeckAction()`、`setViewAction()`、`setFocusAction()`、`addSayMessage()`、`setIntention()`、`addSayMessageParser()`、`addFreeformMessageParser()`。
- librcsc の中では、述語と評価関数の生ポインタの形を呼んでいない (定義だけ)。
- 利用側の呼び出し (各リポジトリの develop を grep で数えた。`PlayerAgent` の API は、`new` を伴う呼び出しを数え、行をまたぐ呼び出しは数えていない):

| API | helios-base (`b83962d`) | helios (`2f587073`) | soccerwindow2 (`e562fa5`) |
|---|---|---|---|
| `WorldModel::getPlayers( new ... )` | 1 | 4 | 0 |
| `WorldModel::countPlayer( new AndPlayerPredicate( new ..., ... ) )` | 0 | 2 | 0 |
| `new AndPlayerPredicate( new ..., ... )` を helios の `PlayerGraph::setPredicate()` に渡すもの (2026-12-22、Phase 3 で足した) | 0 | 1 | 0 |
| `AbstractPlayerObject::get_minimum_evaluation()`・`get_maximum_evaluation()`、`PlayerEvaluatorComparator` | 0 | 0 | 0 |
| `setNeckAction( new ... )` | 177 | 565 | 0 |
| `setViewAction( new ... )` | 18 | 71 | 0 |
| `setArmAction( new ... )` | 0 | 30 | 0 |
| `setIntention( new ... )` | 8 | 37 | 0 |
| `addSayMessage( new ... )` | 36 | 57 | 0 |
| `addSayMessageParser( new ... )` | 58 | 68 | 0 |
| `addFreeformMessageParser( new ... )` | 1 | 11 | 0 |

- 述語と評価関数の呼び出しの場所: helios-base は `src/player/basic_actions/body_clear_ball2009.cpp` の 1 か所。helios は同じファイルの 1 か所と、`src/player/penalty_shootouts/bhv_savior.cpp` の 4 か所 (`getPlayers` 2、`countPlayer` と `AndPlayerPredicate` 2)、`bhv_savior_penalty_kick.cpp` の 1 か所。(2026-12-22、Phase 3 で訂正) helios は、ほかに `src/player/field_analyzer.cpp` の 1 か所 (`AndPlayerPredicate`) があり、7 か所だった。`AndPlayerPredicate` と `( new` が行をまたぐため、grep で拾えていなかった。Phase 3 で helios をビルドし、`[[deprecated]]` の警告で見つけた (4.3.2)。
- 名前が同じでも librcsc の API ではないもの:
  - helios-base と helios の `body_clear_ball2009.cpp` の `get_minimum_evaluation()` は、無名名前空間で定義した自前の関数である (`const PlayerEvaluator *` を受け取って `delete` する)。(2026-12-22、Phase 3 で訂正) helios の関数は、helios の HEL-01 で、すでに `const PlayerEvaluator &` を受け取る形になっていた。`const PlayerEvaluator *` を受け取るのは helios-base だけである。
  - helios-base の `PredictState::getPlayers( const PlayerPredicate * )` (`src/player/planner/predict_state.h`) は自前の API で、2 か所から呼ばれる。helios の `PredictState` (`src/player/sequence_planner/predict_state.h`) は、すでに `const PlayerPredicate &` で受け取る。
  - helios の `PlayerGraph` は、`std::shared_ptr< const PlayerPredicate >` の形の `getPlayers()` を使う。(2026-12-22、Phase 3 で足した) `PlayerGraph` の `setPredicate( const PlayerPredicate * )` は、生ポインタで所有を受け取る helios 自前の API である。

- ほかに、todo.md の項目 (LIB-01 の D15) の `CoachWorldState` は、選手の配列 `M_all_players` (`CoachPlayerObject::Cont`、生ポインタの配列) を `delete` で持ち、`CoachPlayerObject::clone()` は生ポインタを返す。利用側は `CoachPlayerObject::clone()` を呼んでいない。

### 2.5 rcg のパラメータの既定値

- `rcsc::rcg::ServerParamT`・`PlayerParamT`・`PlayerTypeT` (`rcsc/rcg/types.cpp`) のメンバ初期化子を、rcssmonitor (develop `0431964`) の `rcss/rcg/types.cpp` と比べた。rcssmonitor は B-9 で、既定値を asio 版の rcssserver 19.0.0 に合わせている。
- 値が違うのは、`ServerParamT` 31 (`back_dash_rate`、`stamina_max`、`player_speed_max`、`game_log_version` など)、`PlayerParamT` 8 (`extra_stamina_delta_max`、`new_dash_power_rate_delta_max` など)、`PlayerTypeT` 4 (`dash_power_rate` 0.06 は 0.006 の誤り、`team_far_length` など)。rcssmonitor の記録では 33・8・4 で、式で書いた値など、この比べ方で拾えていないものがあるおそれがある。(2026-12-23、Phase 4 で確かめた) rcssserver (develop `9029fb5`、19.0.0 の後) と比べると、`ServerParamT` は 33 だった。`max_catch_angle`・`min_catch_angle` は、librcsc と rcssmonitor がどちらも 180・-180 で、rcssserver が 90・-90 のため、rcssmonitor と比べる方法では拾えなかった (4.4.2)。
- TCP・WebSocket のパラメータ (#121) と `PlayerTypeT` のノイズの値の書き出し (#122) は、librcsc ではすでに対応している。
- 既定値が効くのは、ログにそのパラメータがないときだけである。

### 2.6 `docs/todo.md` の項目の分類

| 項目 (記録した日) | 分類 | 理由 |
|---|---|---|
| 同じオプションを複数受け付ける (2026-11-28) | 対応 (Phase 4) | |
| soccerwindow2 で `gzread_file()` とメモリの経路に替える (2026-11-24) | 消す | soccerwindow2 の `docs/plan/2026-11-25-00_rcg-load-in-memory.md` で対応した (`src/model/main_data.cpp` が `rcsc::gzread_file()` を使う) |
| simdjson の記号を公開しない (2026-11-24) | 対応 (Phase 2) | |
| ライブ受信の速さ (2026-11-24) | 残す | 今も問題になっていない |
| `rcsc::gzifstream` の速さ (2026-11-24) | 残す | 同上 |
| v1〜v3 のパーサの速さ (2026-11-24) | 残す | 同上 |
| パラメータの既定値 (rcssmonitor の B-9) (2026-11-24) | 対応 (Phase 4) | |
| `example/` の修正 (2026-11-24) | 対応 (Phase 5) | |
| simdjson の On-Demand の CPU を選ぶ手段 (2026-11-25) | 残す | 測り直す条件が来ていない |
| JSON のボールの高さ (2026-11-25) | 残す | サーバの形式が決まっていない |
| `gzread_file()` が通常のファイルでないものを拒む (2026-11-26) | 対応 (Phase 4) | |
| 文字列の解析と書式の置き換え (2026-12-16) | 残す | 回帰テストを用意してから別の計画で行う (LIB-01 の D5) |
| `rcsc/net` の `htons` などを残した (2026-12-16) | 消す | 作業ではなく決定の記録。LIB-01 の D6 に残る |
| C++23 での `std::byteswap` (2026-12-16) | 残す | C++23 に上げていない |
| ビルドに入っていない古いファイル (2026-12-16、2026-12-17) | 対応 (Phase 5) | |
| `static constexpr` にしない `static const` のメンバ (2026-12-16) | 残す | `std::string_view` にすると利用側に関わる。`ViewGridMap` は C++23 が要る |
| 上の項目の補足: `.cpp` に残した調整値と既定値 (2026-12-18) | 消す | 作業ではなく決定の記録。LIB-01 の D19 に残る |
| Boost を使わないようにする (2026-12-16) | 残す | 代わりが要る大きな作業 |
| 公開のマクロを constexpr の配列にする (2026-12-16) | 残す | 利用側と合わせて行う |
| `coach_visual_sensor.cpp` の条件、フォーメーションの CRLF、v1 の `"End"` (2026-12-16) | 完了 (チェックを入れる) | LIB-01 の Phase 3 で対応した |
| 生ポインタで受け渡す公開 API (2026-12-18) | 対応 (Phase 3) | Issue #137 |
| Delaunay の内部構造 (2026-12-18) | 残す | 互いに指し合うグラフ構造で、速さにも関わる |
| `CoachWorldState` の選手の配列と `clone()` (2026-12-18) | 対応 (Phase 3) | |
| doxygen の警告 (2026-12-19) | 一部を対応 (Phase 5) | simdjson を除き、書き誤りを直す。説明のないもの (2176 件) は残す |

## 3. 決定事項

### 3.1 メンテナの決定

| # | 決定 | 決めた日 | いつ決めたか |
|---|---|---|---|
| D1 | Issue #135、#136、#137 に対応し、`docs/todo.md` の項目のうち対応できるものを、あわせて対応する | 2026-12-21 | 計画の依頼 |
| D2 | `docs/todo.md` の項目にチェックボックスを付け、完了した項目にチェックを入れる。古くなった項目は消す。書き方は todo.md の冒頭に書く | 2026-12-21 | 計画の依頼 |
| D3 | todo.md のチェックを入れた項目は、対応した計画の計画 Issue が閉じた後に消す。CLAUDE.md に、todo.md の書き方に従うこと、計画を作るときに項目を見直して対応する項目と消す項目の案を示すこと、作業を終えたら同じコミットでチェックを入れることを書く (CLAUDE.md は Git で管理していないため、このリポジトリのコミットには入らない) | 2026-12-21 | 計画の確認時 |
| D4 | #137 の対象は S6 の案のとおり、述語と評価関数の API と `CoachWorldState` にし、`PlayerAgent` の API は対象外にする。`example/` は S13 の案のとおり、直して CI でビルドする。ブランチは `feature/maintenance` とする | 2026-12-21 | 計画の確認時 |
| D5 | `OnlineClient` が送り先を持つ形 (S2) を保つ。`UDPSocket` も送り先 (`M_peer_address`) を持つため、送り先を 2 か所で持つように見えるが、`rcsc/net` を boost::asio に置き換えるときに解消する。置き換えは対象外とし、`docs/todo.md` に記録する (4.1.2、§8) | 2026-12-21 | Phase 1 の確認の後 |
| D6 | `AbstractPlayerObject::get_minimum_evaluation()`・`get_maximum_evaluation()` は、librcsc の中でも利用側でも使っていないため、参照の形を足さずに、生ポインタの形ごと消す (§1 の「古い形は消さない」の例外。4.3.2) | 2026-12-22 | Phase 3 の実装の後、コミットの前 |
| D7 | `PlayerEvaluator` とその派生クラス、`PlayerEvaluatorComparator` は、名前から用途がわかりにくく、使い勝手も悪いため使われていない。この計画では `[[deprecated]]` を付けるだけにし、後の計画で、述語の生ポインタの形と一緒に消す。この計画の中で消すと、`player_evaluator.h` を読み込むだけの利用側のファイルまでコンパイルできなくなり、この計画の取り込みを利用側の追従に合わせて待たせることになるため。比較器に足した新しい形 (S7 の 2026-12-22 の変更) は取り下げる (4.3.2、§8) | 2026-12-22 | Phase 3 の実装の後、コミットの前 |
| D8 | `CoachWorldState` は、選手をプレイヤー側の `PlayerObject` と同じく値で持つ (`CoachPlayerObject::List`)。S9 の `std::unique_ptr` で持つ形は、利点が小さく、選手を指す一覧が 2 つになるため取り下げる。使われなくなる `CoachPlayerObject::clone()` は消す (4.3.2) | 2026-12-22 | Phase 3 の実装の後、コミットの前 |
| D9 | `std::vector< std::string >` のオプションは、値が現れるたびに後ろに足す。登録の前に入れておいた既定の値は消さずに残す。値を出力するとき (`printValues()`、`printHelp()`) は、カンマで区切って 1 つにする (S10、4.4.2) | 2026-12-23 | Phase 4 の初め |
| D10 | ビルドに入らない古いファイルは、ファイルごとに扱いを決める。`rcsc/coach/clang_manager.*`、`player_change_state.*`、`cycle_data.*`、`soccer_adviser.h`、`rcsc/player/action_types.h`、`ball_state.*`、`rcsc/common/soccer_condition.*`、`rcsc/geom/segment_intersection.*`、`test_qhull_delaunay.cpp`、`test_qhull_voronoi.cpp`、`rcsc/rcsc.h` は消す。`rcsc/player/intercept_simulator_self_v7.*`・`intercept_simulator_self_v13.*` は `obsolete/` に移す。`rcsc/player/player_object_updater.*` は残し、`WorldModel` から選手の照合を分けることとあわせて後で決める (todo.md、§8) | 2026-12-23 | Phase 5 の初め |
| D11 | `example/` の、どの例からも使わないデータのファイル (`sample.out`、`rcssserver-player.conf`、`rcssserver-server.conf`) は消す (4.5.2) | 2026-12-23 | Phase 5 の実装中 |
| D12 | 例を動かして見つけた不具合 (`rcsc::gzfilebuf::close()` が成功しても `nullptr` を返すため、`gzofstream::close()`・`gzifstream::close()` が常に failbit を立てる) は、この Phase で直し、テストを足す (4.5.2) | 2026-12-23 | Phase 5 の実装中 |
| D13 | doxygen の警告は、S14 の 2 種類 (知らないコマンド、引数の説明の誤り) に加え、書き誤りとみなせるもの (コマンドの書式の説明が HTML のタグとみなされるもの、戻り値の説明の重複、`\file` の名前の誤り、解決できないリンク、戻り値のない関数の `\return`、`Doxyfile.in` の古いタグ) をすべて直す。設定に関わる 2 件 (出力の言語、図のノードの数の上限) は残す (todo.md、§8、4.5.2) | 2026-12-23 | Phase 5 の実装中 |

### 3.2 設計上の判断 (Claude)

| # | 判断 | 理由 |
|---|---|---|
| S1 | コーチは、初期化の返事 (`(init ...)`) を受け取るまで、タイムアウトで `action()` と `doCheckBall()` を呼ばない。サーバが落ちたかの判定は今のままにする | #135 のもとの原因 (§2.1)。初期化の前は、陣営も時刻もわからず、送ったコマンドは初期化のポートへ行く |
| S2 | `OnlineClient` は、`connectTo()` で初期化の送り先を覚え、それと違う送り元からデータグラムを受け取ったときだけ、送り先をその送り元に替える。送り先は `OnlineClient` が持ち、`UDPSocket::writeDatagram( data, len, dest )`・`readDatagram( buf, len, &from )` を使う。`UDPSocket` の挙動は変えない | サーバが接続済みのクライアントに初期化のポートから送るのは、誤って届いたメッセージへのエラーだけである。そのエラーで送り先が初期化のポートに戻ると、後のコマンドもすべて断られる。`UDPSocket` は公開のクラスで、ほかの使い方 (モニタなど) に関わらないようにする |
| S3 | #135 は、ローカルの UDP のソケットで、初期化のポートと専用のポートを模したテストで確かめる。あわせて、scratchpad で rcssserver (develop) と helios-base (develop) をビルドし、同期モードの試合を変更の前と後で動かして、コーチのエラーの数を比べる | テストは CI で動かせる。実際の試合は、Issue の再現の条件に合わせる (LIB-01 の D11 と同じやり方) |
| S4 | #136 は、最上位の `CMakeLists.txt` で `-fmacro-prefix-map` を付ける (Issue の案)。ターゲットのディレクトリの外のヘッダが展開する `__FILE__` も相対にするため、ソースの木の最上位の対応も足す (どちらが先に効くかは Phase 2 で確かめる)。公開ヘッダの 2 つは、`__FILE__ << ':' << __LINE__` を、クラスと関数の名前の固定の文字列に替える | Issue の案で、ライブラリの中の `.cpp` は直る。公開ヘッダは利用側でコンパイルされるため、ビルドの設定では直せない。メッセージはすでにクラスの名前を含む |
| S5 | simdjson の記号は、todo.md に記録した方法 (§2.3) で隠す。Autotools では、`simdjson.cpp` を別の convenience library にして、`-fvisibility=hidden -fvisibility-inlines-hidden` を付ける。CMake では、`simdjson.cpp` のソースの属性で同じフラグを付ける | 試して効くことを確かめてある。`#pragma` で囲む包みのファイルは、標準のヘッダを囲みの中で初めて読み込むと、その宣言まで非公開になるため使わない |
| S6 | #137 の対象は、述語と評価関数の API (§2.4 の 1 つ目) と、`CoachWorldState` の所有にする。`PlayerAgent` の `setNeckAction()` などは対象外にし、todo.md に記録する | 述語と評価関数は利用側の呼び出しが 7 か所 ((2026-12-22、Phase 3 で訂正) 8 か所。§2.4) で、追従が小さい。`PlayerAgent` の API は 900 か所を超え、古い形に `[[deprecated]]` を付けると、利用側のビルドが警告で埋まる |
| S7 | 述語と評価関数は、参照で受け取る形を足す: `getPlayers( const PlayerPredicate & )`・`getPlayers( Cont &, const PlayerPredicate & )`・`countPlayer( const PlayerPredicate & )`、`get_minimum_evaluation( const Cont &, const PlayerEvaluator & )`・`get_maximum_evaluation()` も同じ、`PlayerEvaluatorComparator( const PlayerEvaluator & )` (所有しない)。合成の述語は、子を `const PlayerPredicate &` で受け取り、`clone()` で写して持つ。引数の数は可変にする (variadic template を `std::derived_from` で制約し、生ポインタの形と区別する)。生ポインタの形には `[[deprecated]]` を付け、`std::shared_ptr` の形は残す | 述語と評価関数は、呼んでいる間だけ使う小さなオブジェクトで、呼ぶ側は一時オブジェクトを渡せる (`wm.getPlayers( TeammatePlayerPredicate( wm ) )`)。一時オブジェクトは式の終わりまで生きるため、`std::sort` に渡す比較器も所有しなくてよい。`std::shared_ptr` の形は所有がはっきりしている。(2026-12-22、Phase 3 で変えた) `PlayerEvaluatorComparator` は、評価関数を所有しない形にすると、`PlayerEvaluatorComparator comp{ DistFromPosPlayerEvaluator( point ) };` のように名前を付けた比較器が、一時オブジェクトの消えた後に dangling になる。そこで、評価関数のクラスで受け取ってコピーして持つテンプレートのコンストラクタ (`std::derived_from` と `std::copy_constructible` で制約する) と、`PlayerEvaluator::ConstPtr` を受け取るコンストラクタにした。`PlayerEvaluator` には `clone()` がないため、コピーは具体的な型で行う (4.3.2)。(2026-12-22、Phase 3 で変えた) `get_minimum_evaluation()`・`get_maximum_evaluation()` は、参照の形を足さずに消した (D6)。(2026-12-22、Phase 3 で変えた) 評価関数は `PlayerEvaluator` ごと deprecated にしたため (D7)、比較器の新しい形は足さず、上の比較器の変更は取り下げた。S7 で新しい形を足すのは述語だけになった |
| S8 | 利用側の追従は、helios-base と helios に Issue を作る。`[[deprecated]]` の警告が出るだけでビルドは通るため、独立した追従とし、Phase 3 の Issue に blocked by を付ける。soccerwindow2 は使っていないため、Issue を作らない | CLAUDE.md の「他のリポジトリとの関係」の、追従が独立しているとき |
| S9 | `CoachWorldState` は、選手のオブジェクトを `std::vector< std::unique_ptr< CoachPlayerObject > >` で持ち、`CoachPlayerObject::Cont` (生ポインタの配列) は所有しない一覧として残す。`CoachPlayerObject::clone()` は `std::unique_ptr< CoachPlayerObject >` を返す。(2026-12-22、Phase 3 で変えた) D8 で、選手を値で持つ形 (`CoachPlayerObject::List`) にし、`clone()` は消した | `allPlayers()` などの公開 API の型を変えない。`clone()` の戻り値の型は変わるが、利用側は呼んでいない (§2.4) |
| S10 | 同じオプションを複数受け付けるため、`ParamEntity::ValuePtr` に `std::vector< std::string > *` を足す。値は、現れるたびに後ろに足す。コマンドラインと設定ファイルの解析は、どれも `analyze()` を通るため、そのまま使える | todo.md の記録 (2026-11-28) のとおり。利用側の登録の書き方 (`( "name", "", &M_values )`) は変わらない |
| S11 | `gzread_file()` は、開く前に `std::filesystem::is_regular_file()` (`std::error_code` を受け取る形) で通常のファイルかを確かめ、そうでなければ false を返す。読む所で出うる例外 (`std::length_error`、`std::bad_alloc`) も捕まえて false を返す | soccerwindow2 で、ディレクトリを渡すと `std::length_error` が外に出た (todo.md の記録)。大きさを求める前に断れば、ファイルシステムによる違いもなくなる |
| S12 | rcg のパラメータの既定値は、rcssserver (develop) のソース (`serverparam.cpp`、`playerparam.cpp`、`heteroplayer.cpp` など) を正として合わせ、rcssmonitor の B-9 と食い違わないことを確かめる | 既定値の元は rcssserver である。rcssmonitor は同じ構成のパーサで、同じ値に合わせると行き来が楽になる |
| S13 | `example/` は、今の API でビルドできるように直す。CMake にも、既定で切ったオプション `LIBRCSC_BUILD_EXAMPLES` を足し、CI で CMake と Autotools の両方でビルドする | 使い方の例として残す価値がある。CI でビルドしないと、また壊れる |
| S14 | doxygen は、`Doxyfile.in` の `EXCLUDE` に `rcsc/rcg/simdjson` を入れ、知らないコマンド (`\aram` など 64 件) と引数の説明の誤り (125 件) を直す。説明のないもの (2176 件) は残す | 第三者のコードの警告と書き誤りは、機械的に直せる。説明を書くのは別の作業になる |

### 3.3 Phase の初めに決めること

- Phase 1: 実際の試合の本数と条件。Issue #135 では 11 本で 22 のコーチのうち 7 つに起きたため、変更の前と後で 10 本ずつを目安にする。(2026-12-21 に決めた) 試合は前半だけの 200 サイクル (`server::half_time=20`) にし、変更の前で 10 本、後で 30 本動かした。変更の前の発生率が 10% と低かったため、後の本数を増やした (4.1.2)。
- Phase 4: `std::vector< std::string >` のオプションに既定の値があるとき、最初に値が現れたら既定の値を消すか、後ろに足すか。値を出力するとき (`printValue()`) の区切り。(2026-12-23 に決めた) 既定の値を残して後ろに足し、出力はカンマで区切る (D9)。
- Phase 5: ビルドに入らない古いファイル (§4.5) を消すか、`obsolete/` に移すか。(2026-12-23 に決めた) ファイルごとに決めた。消すもの、`obsolete/` に移すもの、残すもの (`player_object_updater.*`) がある (D10)。

## 4. 設計

### 4.1 Phase 1: オンラインのクライアントの送り先の修正

#### 4.1.1 設計

- 初めに、§2.1 の見立てを確かめる。コーチのデバッグのログか一時的な出力で、エラーが出たときに、`actionImpl()` が初期化の返事より前に動いていることを見る。
- `rcsc/coach/coach_agent.cpp`: `handleTimeout()` で、初期化の返事を受け取るまで (`world().ourSide()` が `NEUTRAL` の間) は、`action()` と `doCheckBall()` を呼ばない (S1)。
- `rcsc/common/online_client.h`・`.cpp` (S2):
  - `connectTo()` で、初期化の送り先 (`HostAddress`) と、今の送り先を覚える。
  - `receiveMessage()` は、`readDatagram( buf, len, &from )` で送り元を受け取る。送り元が初期化の送り先と違うときだけ、今の送り先を替える。
  - `sendMessage()` は、`writeDatagram( data, len, 今の送り先 )` で送る。
  - `HostAddress` には比べる演算子がないため、アドレスとポートで比べる (関数を足すかは Phase 1 で決める)。
- 選手とトレーナーも `OnlineClient` を使うため、S2 の修正は全員に効く。
- テスト (S3): `run_test_online_client` (`rcsc/common/test_online_client.cpp`)。127.0.0.1 に、初期化のポートと専用のポートを模した 2 つの `UDPSocket` を作る。
  - 初期化のポートへ送ったコマンドが初期化のポートに届く。専用のポートから返事を受け取った後は、専用のポートに届く。
  - その後、初期化のポートからエラーを受け取っても、次のコマンドは専用のポートに届く (変更の前のコードでは失敗する)。
  - コーチについては、`CoachAgent` を継いだテスト用のクラスで、初期化の返事の前のタイムアウトで `actionImpl()` が呼ばれないことを確かめる。テストの中で `CoachAgent` を組み立てられなければ、実際の試合だけで確かめ、実装の節に書く。
- 実際の試合 (S3): scratchpad で rcssserver (develop) と helios-base (develop) をビルドし、`server::synch_mode=true` で、変更の前と後の librcsc で試合を動かす。コーチが受け取る `(error only_init_allowed_on_init_port)` の数を比べる。
- `RELEASE_NOTES.md` に項目を足す。

#### 4.1.2 実装 (2026-12-21)

- `rcsc/coach/coach_agent.cpp`: `handleTimeout()` は、サーバが落ちたかの判定 (`server_wait_seconds` を超えたとき) の後、`world().ourSide()` が `NEUTRAL` の間は戻る。`doCheckBall()` は、その後に同じ条件 (`server_wait_seconds` を超えたとき) で送る。サーバが落ちたかの判定と、その順は変えていない (S1)。
- `rcsc/common/online_client.h`・`.cpp`: メンバ `M_init_address` (初期化の送り先) と `M_server_address` (今の送り先) を足した。`connectTo()` で両方をソケットの送り先にし、`sendMessage()` は `M_server_address` へ送る。`receiveMessage()` は、送り元が `M_init_address` と違うときだけ、`M_server_address` を送り元に替える (S2)。`UDPSocket` は変えていない。`online_client.h` は `rcsc/net/host_address.h` を読み込む (pimpl の小さなヘッダ)。
- テスト:
  - `run_test_online_client` (`rcsc/common/test_online_client.cpp`、新規): 2 つのテスト。専用のポートからの返事の後のコマンドが専用のポートに届くこと。その後、初期化のポートからエラーを受け取っても、次のコマンドが専用のポートに届くこと。
  - `run_test_coach_agent` (`rcsc/coach/test_coach_agent.cpp`、新規): `CoachAgent` を継いだテスト用のクラスで、127.0.0.1 の UDP のソケットをサーバにする。2 つのテスト。初期化の返事の前のタイムアウト (`use_eye` が on) で、`actionImpl()` が呼ばれず、コマンドも送られないこと。返事の後は `(eye on)` を送り、タイムアウトで `actionImpl()` が呼ばれること。`use_eye` が off のとき、返事の前に `server_wait_seconds` を超えても `check_ball` を送らず、その 2 倍を超えるとサーバをあきらめること。
  - Autotools では、librcsc.la が後でビルドされるため、既存のテストと同じく convenience library を並べてリンクした。
- Phase の中で決めたこと:
  - アドレスとポートの比べには、既存の `HostAddress::equals()` (IPv4 のアドレスとポートを比べる) を使い、関数は足さなかった。
  - コーチのテストは、`rcsc/common` のテストでは `rcsc/coach` の convenience library がまだないため (Autotools)、別のプログラム `run_test_coach_agent` にして `rcsc/coach` に置いた。
  - 試合の条件 (§3.3): 前半だけの 200 サイクル、変更の前 10 本、後 30 本。helios-base のコーチの `interval_msec` は 50 (`coach.conf`) で、初期化の返事が 50 ms より遅れると、最初のタイムアウトで `action()` が動く条件になる。Issue と同じく、コーチがサイクル 0 にチームの画像を送るよう、`start.sh --team-graphic` で起動した。
- コミットの前に確かめたこと (GCC 13.3、CMake 3.28、CppUnit 1.15.1。ビルドと試合は scratchpad で行った):
  - 新しいテストを変更の前のコードで動かし、直す不具合の項目だけが失敗することを確かめた (`run_test_online_client` は 2 つのうち初期化のポートからのエラーの後の項目、`run_test_coach_agent` は 2 つとも)。
  - CMake: 警告 0 件。`ctest` は 25 件すべて通った。
  - Autotools (作業ツリーの写し): コンパイラの警告は 0 件 (前からの libtool の警告 `-version-info` が 8 件)。`make check` は 21 件すべて通った。`make distcheck` (`--enable-unit-test`) が通った。
  - 実際の試合 (rcssserver develop `9029fb5`、helios-base develop `b83962d` を C++20 にした写し。`server::synch_mode=true`、`server::auto_mode=true`): §2.1 の見立てを確かめるため、librcsc の写しにだけ、コーチが初期化の返事の前に `action()` を動かしたら標準エラーに印を出す一時的な行を入れた (リポジトリのファイルは変えていない)。
    - 変更の前 (10 本、20 のコーチ): 2 つのコーチが `(error only_init_allowed_on_init_port)` を 32 個ずつ受け取った (最初に送ったチームの画像の 32 タイル)。その 2 つは、どちらも初期化の返事の前に `action()` を動かしていた。ほかの 18 のコーチは、どちらもなかった。ログの順は、印、チームの画像 32 タイルの送信、エラー 32 個、`(ok eye on)`、次のサイクルからの送信で、Issue の記述と同じだった。§2.1 の見立てのとおりである。
    - 変更の後 (30 本、60 のコーチ): エラーを受け取ったコーチも、初期化の返事の前に `action()` を動かしたコーチもなかった。どの試合もサーバが最後まで進み、60 のコーチすべてが `(ok eye on)` を受け取り、チームの画像を送り終えた。
    - 試合に使ったスクリプトは `.tmp/lib02-p1-game-build.sh`、`.tmp/lib02-p1-game.sh`、`.tmp/lib02-p1-game-check.sh` (Git の管理外)。

### 4.2 Phase 2: `librcsc.so` に入るパスと公開する記号

#### 4.2.1 設計

- `CMakeLists.txt`: 最初の `add_subdirectory` の前に、`check_cxx_compiler_flag( -fmacro-prefix-map=/a=b ... )` で確かめてから、`-fmacro-prefix-map=$<TARGET_PROPERTY:SOURCE_DIR>/=` を付ける (Issue #136 の案)。ソースの木の最上位の対応 (`-fmacro-prefix-map=${PROJECT_SOURCE_DIR}/=`) も足す (S4)。複数の対応が合うときにどれが効くかを試して、順を決める。
- `rcsc/player/free_message.h`・`rcsc/common/free_message_parser.h`: `__FILE__ << ':' << __LINE__` を、`"(FreeMessage::toString) "` のような固定の文字列に替える (S4)。
- simdjson (S5):
  - `rcsc/rcg/parser_simdjson.cpp`: 標準のヘッダを先に読み込み、`#include "simdjson/simdjson.h"` を `#pragma GCC visibility push(hidden)`・`pop` で囲む。`ParserSimdJSON::Impl` に `visibility( "hidden" )` を付ける。
  - `rcsc/rcg/CMakeLists.txt`: `simdjson/simdjson.cpp` に、ソースの属性で `-fvisibility=hidden -fvisibility-inlines-hidden` を付ける。
  - `rcsc/rcg/Makefile.am`: `simdjson/simdjson.cpp` を別の convenience library にしてフラグを付け、`librcsc_rcg.la` に入れる。
  - Clang でも同じ `#pragma` とフラグが使えることを確かめる。
- 新しいスクリプト `test/check_library_contents.sh <ライブラリ> <ソースの木>`:
  - `nm -D --defined-only` で、simdjson の記号を公開していないことを確かめる。
  - strip した写しに、ソースの木のパスを含む文字列がないことを確かめる。
  - CI の CMake と Autotools の job で動かす。手元でも動かせるようにし、`docs/build.md` に使い方を書く。
- `RELEASE_NOTES.md` に項目を足す。

#### 4.2.2 実装 (2026-12-21)

- `CMakeLists.txt`: `check_cxx_compiler_flag( -fmacro-prefix-map=/a=b LIBRCSC_HAVE_MACRO_PREFIX_MAP )` で確かめ、`-fmacro-prefix-map=${PROJECT_SOURCE_DIR}/=` と `-fmacro-prefix-map=$<TARGET_PROPERTY:SOURCE_DIR>/=` を、この順で `rcsc_build_settings` の `INTERFACE` のオプションに足した (S4)。ソースを持つターゲット (ライブラリの部分、ツール、テスト) は、どれも `rcsc_build_settings` をリンクしている。`SOURCE_DIR` は、`rcsc_build_settings` をリンクするターゲットのものになる。`__FILE__` は、たとえば `convex_hull.cpp` (Autotools のビルドと同じ形) になり、ターゲットのディレクトリの外のヘッダは、ソースの木の最上位からのパス (`rcsc/player/free_message.h` など) になる。
- `rcsc/player/free_message.h`・`rcsc/common/free_message_parser.h`: `__FILE__ << ':' << __LINE__` を `"(FreeMessage::toString)"`・`"(FreeMessageParser::parse)"` に替えた (S4)。ほかのインストールするヘッダは `__FILE__` を使っていない。
- simdjson (S5):
  - `rcsc/rcg/parser_simdjson.cpp`: simdjson.h が読み込む標準のヘッダと POSIX のヘッダ (`fcntl.h`、`strings.h`、`sys/mman.h`、`sys/stat.h`) を先に読み込み、`#include "simdjson/simdjson.h"` を `#pragma GCC visibility push(hidden)`・`pop` で囲んだ。`ParserSimdJSON::Impl` に `__attribute__(( visibility( "hidden" ) ))` を付けた。どちらも `__GNUC__` (GCC と Clang) のときだけ。
  - `rcsc/rcg/CMakeLists.txt`: `simdjson/simdjson.cpp` のソースの属性 `COMPILE_OPTIONS` で、GCC と Clang のときに `-fvisibility=hidden -fvisibility-inlines-hidden` を付けた。
  - `rcsc/rcg/Makefile.am`: `simdjson/simdjson.cpp` を convenience library `librcsc_rcg_simdjson.la` にしてフラグを付け、`librcsc_rcg_la_LIBADD` で `librcsc_rcg.la` に入れた。
- 新しいスクリプト `test/check_library_contents.sh <librcsc.so> <SourceDir>`: `nm -D -C --defined-only` の名前に `simdjson::` を含む記号 (simdjson の関数と、simdjson の型を引数に持つ関数) がないこと、`strip -o` した写しの `strings` に、ソースの木のパス (`pwd -L` と `pwd -P` の両方) を含む文字列がないことを確かめる。使い方の誤りは 2、確かめの失敗は 1 を返す。`.github/workflows/build.yml` の CMake の job (`build/rcsc/librcsc.so`) と Autotools の job (`rcsc/.libs/librcsc.so`) で、ビルドの後に動かす。`docs/build.md` に使い方を書いた。
- Phase の中で決めたこと:
  - 2 つの対応の順 (4.2.1): 小さな例で試し、GCC 13.3 は、複数の対応が合うとき後のものを使うことを確かめた。そこで、最上位の対応を先に、ターゲットのディレクトリの対応を後に付けた。古い Clang は長い接頭辞を使い、新しい Clang は GCC と同じく後のものを使うので、この順ならどちらでも同じ結果になる。
  - オプションは、Issue の案の `add_compile_options()` ではなく、librcsc とそのプログラムのビルドの設定を集めた `rcsc_build_settings` に付けた。効く範囲は同じ。
  - `parser_simdjson.cpp` で先に読み込むヘッダは、`g++ -std=c++20 -H` で、この環境で simdjson.h が直接読み込むものを調べて決めた。`#pragma GCC visibility push(hidden)` の中で C や POSIX の関数の宣言を初めて読み込むと、その宣言が hidden になり、`librcsc.so` のリンクが失敗する (黙って変わるのではない)。ほかの環境で simdjson.h が別のヘッダを読み込む場合は、リンクのエラーで気づける。
  - Clang は手元にも CI にもないため、確かめていない (4.2.1 の最後の項目)。`docs/todo.md` に記録した。
- コミットの前に確かめたこと (GCC 13.3、CMake 3.28。ビルドは scratchpad で行った):
  - 新しいスクリプトを変更の前のビルドで動かし、失敗することを確かめた。CMake は simdjson の記号 172 個、ソースの木のパスを含む文字列 253 個 (Issue #136 の数と同じ)。Autotools は simdjson の記号 174 個、パス 0 個。変更の後は、どちらのビルドも 0 個と 0 個になった。
  - 公開する記号を、Phase 1 の時点の CMake のビルドと比べた (`.tmp/lib02-p2-symbols.sh`)。なくなった 178 個は、名前に `simdjson::` を含むもの 158 個、simdjson に同梱の `simdjson_fast_float` 9 個、`ParserSimdJSON::Impl` 2 個とその `std::_Sp_counted_ptr` 7 個、simdjson の中でだけ使う `std::unique_ptr< unsigned char[] >` の 2 個のインライン関数 (利用側はそれぞれ自分の中に持つ)。増えた記号はない。`ParserSimdJSON` の公開の API (コンストラクタ、`parse()`、`parseData()`、`version()`、vtable・typeinfo) は公開されたまま。
  - CMake のビルドの `__FILE__` の文字列は、`abstract_client.cpp` のようなファイルの名前になった (326 個)。
  - CMake: 警告 0 件。`ctest` は 25 件すべて通った。
  - Autotools (作業ツリーの写し): コンパイラの警告は 0 件 (前からの libtool の警告 `-version-info` が 8 件)。`make check` は 21 件すべて通った。`make distcheck` (`--enable-unit-test`) が通った。
  - 利用側: soccerwindow2 (develop `e562fa5`。`ParserSimdJSON` を使う) を、新しい librcsc でビルドできた (警告 0 件)。soccerwindow2 の `ctest` は 29 件すべて通った (rcssserver を要る `monitor_client_live` は、scratchpad の rcssserver を渡して動かした)。

### 4.3 Phase 3: 所有を生ポインタで受け渡す API の置き換え

#### 4.3.1 設計

- `rcsc/player/world_model.h`・`.cpp`: `getPlayers( const PlayerPredicate & )`、`getPlayers( AbstractPlayerObject::Cont &, const PlayerPredicate & )`、`countPlayer( const PlayerPredicate & )` を足す。生ポインタの形は、`std::unique_ptr` で受けてから参照の形を呼ぶようにし、`[[deprecated( "..." )]]` を付ける。メッセージには新しい書き方を書く (S7)。
- `rcsc/player/abstract_player_object.h`・`.cpp`: `get_minimum_evaluation( const Cont &, const PlayerEvaluator & )`・`get_maximum_evaluation()` を足し、生ポインタの形に `[[deprecated]]` を付ける。
- `rcsc/player/player_evaluator.h`: `PlayerEvaluatorComparator( const PlayerEvaluator & )` を足す (所有しない)。生ポインタの形に `[[deprecated]]` を付ける。
- `rcsc/player/player_predicate.h`: `AndPlayerPredicate`・`OrPlayerPredicate` に、2 つ以上の子を `const PlayerPredicate &` で受け取るコンストラクタを、`NotPlayerPredicate` に 1 つの子を受け取るコンストラクタを足す。子は `clone()` で写して持つ。生ポインタのコンストラクタに `[[deprecated]]` を付ける (S7)。
- `rcsc/coach/coach_world_state.h`・`.cpp`、`rcsc/coach/coach_player_object.h`・`.cpp`: S9 のとおり。
- 文書のコメント (「dynamically allocated object」など) を直す。`RELEASE_NOTES.md` に、新しい書き方の例と、古い形を後の版で消すことを書く。
- 利用側への影響は §4.6。

#### 4.3.2 実装 (2026-12-22)

- `rcsc/player/world_model.h`・`.cpp`: `getPlayers( const PlayerPredicate & )`、`getPlayers( AbstractPlayerObject::Cont &, const PlayerPredicate & )`、`countPlayer( const PlayerPredicate & )` を足し、選手を調べるループをこの形だけに置いた。生ポインタの形は `std::unique_ptr< const PlayerPredicate >` で受けて (null なら空・0 を返す。今までと同じ) 参照の形を呼び、`std::shared_ptr` の形も参照の形を呼ぶ。生ポインタの形に `[[deprecated]]` を付けた。
- `rcsc/player/abstract_player_object.h`・`.cpp`: `get_minimum_evaluation()`・`get_maximum_evaluation()` を、生ポインタの形ごと消した (D6)。初めは S7 のとおり参照の形を足したが、コミットの前にユーザが、どこからも使っていないため消すと決めた。そのために読み込んでいた `player_evaluator.h` と `<limits>`、`PlayerEvaluator` の前方宣言も外した。
- `rcsc/player/player_evaluator.h`: `PlayerEvaluator`、派生クラス 6 つ (`AbsYDiffPlayerEvaluator`、`AbsAngleDiffPlayerEvaluator`、`XPosPlayerEvaluator`、`DistFromPosPlayerEvaluator`、`SquaredDistFromPosPlayerEvaluator`、`BallControllableDistancePlayerEvaluator`)、`PlayerEvaluatorComparator` に `[[deprecated]]` を付けた (D7)。メッセージでは、ラムダを `std::ranges::min` や `std::ranges::sort` の射影に使うよう示し、ファイルの先頭のコメントに例を書いた。互いを使うクラスの定義で警告が出ないよう、ヘッダの中は `#pragma GCC diagnostic` で `-Wdeprecated-declarations` を抑えた (`__GNUC__` のときだけ)。メッセージのマクロ `RCSC_PLAYER_EVALUATOR_DEPRECATED` は、ヘッダの終わりで `#undef` する。クラスの中身は変えていない。初めは S7 のとおり比較器に新しい形を足したが、D7 で取り下げた。
- `rcsc/player/player_predicate.h`: `AndPlayerPredicate`・`OrPlayerPredicate` に、2 つ以上の子を `const Predicates & ...` で受け取るテンプレートのコンストラクタを足した (`2 <= sizeof...( Predicates )` と `std::derived_from< Predicates, PlayerPredicate >` で制約する。生ポインタは制約を満たさないため、生ポインタの形と区別される)。`NotPlayerPredicate` に `const PlayerPredicate &` のコンストラクタを足した。子は `clone()` で写して持つ。生ポインタのコンストラクタ (And と Or の 7 つずつ、Not の 1 つ) に `[[deprecated]]` を付けた。メッセージには新しい書き方の例を書いた。
- `rcsc/coach/coach_player_object.h`・`.cpp`: 実体を入れる一覧の型 `using List = std::list< CoachPlayerObject >` を足した (`PlayerObject::List` と同じ形)。どこからも使わなくなった `clone()` を消した (D8)。
- `rcsc/coach/coach_world_state.h`・`.cpp`: 選手のオブジェクトを `CoachPlayerObject::List M_player_instances` に値で持ち、`M_all_players` などは今までどおり生ポインタで参照する一覧にした (S9、D8)。前の状態の選手は、`clone()` ではなくコピー (`push_back( *pp )`) で写す。不正な背番号の選手も、今までどおり `M_all_players` に入れて `M_player_instances` が持つ。デストラクタの `delete` をなくした。`std::list` は、要素を足しても既存の要素が動かないので、生ポインタが壊れない。初めは `std::vector< std::unique_ptr< CoachPlayerObject > >` で持ち、`clone()` が `std::unique_ptr` を返す形にしたが、D8 で変えた。
- librcsc の中では、生ポインタの形を呼んでいない (ビルドの警告 0 件)。
- テスト:
  - `run_test_player_predicate` (`rcsc/player/test_player_predicate.cpp`、新規): `AbstractPlayerObject` を継いだテスト用の選手で、5 つのテスト。一時オブジェクトで作った合成の述語 (2 つと 3 つの And、Or、Not、入れ子、`clone()`) が子の論理の結果になること。合成の述語が子の写しを持ち、渡した述語が壊れた後も使えること。既定の `WorldModel` で、参照と `shared_ptr` の形が述語を `delete` しないこと。生ポインタの形 (警告を抑えて呼ぶ) が今までどおり働き、受け取ったものを `delete` すること (null も含む)。
  - `run_test_coach_world_state` (`rcsc/coach/test_coach_world_state.cpp`、新規): rcg の表示のデータから作った状態で、3 つのテスト。22 人の選手と両チーム。前の状態から写した選手が新しいデータで更新され、前の状態を壊した後も使えること。不正な背番号の選手が `allPlayers()` に残り、チームに入らないこと。
- Phase の中で決めたこと:
  - 比較器の作り (S7 の変更): 所有しない参照の形は、名前を付けた比較器が dangling になるため、初めは評価関数をコピーして持つ形にした。その後、ユーザが `PlayerEvaluator` ごとやめると決め (D7)、この変更は取り下げた。
  - テストの置き場所 (§6): 新しいプログラム `run_test_player_predicate` と `run_test_coach_world_state` にした。
  - 利用側の数の訂正 (§2.4): helios は、`field_analyzer.cpp` の `AndPlayerPredicate` を含めて 7 か所だった。helios の追従 Issue (https://github.com/helios-base/helios/issues/856 ) の本文に、その場所と、helios 自前の `PlayerGraph::setPredicate( const PlayerPredicate * )` を任意で直す項目を足した。helios 自前の `get_minimum_evaluation()` はすでに参照で受け取る形だったため、それを直す任意の項目は本文から外した (§2.4 の訂正)。
  - `get_minimum_evaluation()`・`get_maximum_evaluation()` を消した (D6)。消した後も、利用側 3 つのビルドの結果 (警告の数と場所) は変わらなかった。
  - `PlayerEvaluator` を deprecated にした (D7)。利用側では、helios-base と helios の `body_clear_ball2009.cpp` が使い、`player_evaluator.h` を読み込むだけのファイルが helios-base に 1 個 (`sample_field_evaluator.cpp`)、helios に 6 個 (`sequence_planner+/field_evaluator*.cpp`) ある。追従 Issue (https://github.com/helios-base/helios-base/issues/51 、https://github.com/helios-base/helios/issues/856 ) の本文に、評価関数を距離を直接求める形 (`std::ranges::any_of` など) に置き換えることと、それらの `#include` を消すことを足した。代わりの書き方の例 (`std::ranges::min` と `std::views::transform`、`std::ranges::sort` の射影) は、`.tmp/lib02-p3-evaluator-example.cpp` でコンパイルできることを確かめた。
- コミットの前に確かめたこと (GCC 13.3、CMake 3.28。ビルドは scratchpad で行った):
  - 生ポインタの形を 1 つずつ呼ぶ小さなファイル (`.tmp/lib02-p3-deprecated-check.cpp`) を `-fsyntax-only` でコンパイルし、`[[deprecated]]` の警告が生ポインタの形を呼んだ 9 か所 (入れ子の `new AndPlayerPredicate( new ... )` を含む) と評価関数を使った 3 か所 (`PlayerEvaluatorComparator`、`DistFromPosPlayerEvaluator`、`PlayerEvaluator`) だけに出て、新しい形 (一時オブジェクト、`shared_ptr`、3 つの子の And など) には出ないことを確かめた。`player_evaluator.h` を読み込むだけのファイルでは、警告は 0 件だった。
  - CMake: 警告 0 件。`ctest` は 27 件すべて通った (新しいテスト 2 件を含む)。
  - Autotools (作業ツリーの写し): コンパイラの警告は 0 件 (前からの libtool の警告 `-version-info` が 8 件)。`make check` は 23 件すべて通った。`make distcheck` (`--enable-unit-test`) が通った。新しいテストは、既存のテストと同じく convenience library を並べてリンクした。
  - 利用側 (`.tmp/lib02-p3-downstream.sh`): soccerwindow2 (develop `e562fa5`) は警告 0 件。helios-base (develop `b83962d` を C++20 にした写し) は、`[[deprecated]]` の警告が 3 件 (述語の `body_clear_ball2009.cpp:367`、評価関数の同じファイルの `:65` と `:368`) で、ほかの 5 件は前からのもの。helios (develop `2f587073`) は、`[[deprecated]]` の警告が 11 件 (述語の 7 か所で 9 件: `body_clear_ball2009.cpp:367`、`bhv_savior.cpp` の 4 か所で 6 件、`bhv_savior_penalty_kick.cpp:2717`、`field_analyzer.cpp:1429`。評価関数の 2 件: `body_clear_ball2009.cpp:66`・`:368`) で、ほかの警告はない。3 つともビルドできた。

### 4.4 Phase 4: オプションの複数の値、`gzread_file()`、rcg のパラメータの既定値

#### 4.4.1 設計

- `rcsc/param/param_map.h`・`.cpp` (S10): `ValuePtr` に `std::vector< std::string > *` を足し、`IsSwitch`・`ValueParser`・`PointerCheck`・`ValuePrinter` に対応する。既定の値と出力の区切りは §3.3 で決める。
- `rcsc/gz/gzread_file.cpp` (S11): 通常のファイルかを確かめ、例外を捕まえる。
- `rcsc/rcg/types.cpp` (S12): §2.5 の既定値を、rcssserver (develop) のソースに合わせる。合わせた値の一覧を、実装の節に書く。
- テスト:
  - `run_test_param_map` (`rcsc/param/test_param_map.cpp`、新規): 同じオプションを複数回渡したときの値の並び、設定ファイルとコマンドラインの両方で渡したとき、既存の型のオプションが今までどおり読めること。
  - 既存の `run_test_gzread_file` に足す: ディレクトリを渡すと false を返し、例外を出さないこと。
  - 既存の `run_test_rcg_types` に足す: 合わせた既定値。
- `RELEASE_NOTES.md` に項目を足す。

#### 4.4.2 実装 (2026-12-23)

- `rcsc/param/param_map.h`・`.cpp` (S10、D9): `ParamEntity::ValuePtr` に `std::vector< std::string > *` を足した。`IsSwitch` は false (値を取るオプション)、`ValueParser` は `push_back()` で後ろに足し、`PointerCheck` は null かを確かめ、`ValuePrinter` は値をカンマで区切って書く。登録の書き方は、ほかの型と同じ (`add()( "file", "f", &files, "..." )`)。コマンドラインと設定ファイルは、どちらも `ParamEntity::analyze()` を通るため、両方で渡すと読んだ順に足される。`std::string` などのほかの型は、今までどおり後の値で上書きする。
- `rcsc/gz/gzread_file.cpp`・`.h` (S11): 前の本体を無名の名前空間の `read_regular_file()` にし、`gzread_file()` は次の順で確かめるようにした。
  - `data` が null なら false を返す。
  - `std::filesystem::status()` (`std::error_code` を受け取る形) が失敗するか、パスがなければ、今までと同じ「failed to open」を出して false を返す。
  - 通常のファイルでなければ (`std::filesystem::is_regular_file()`)、「not a regular file」を出し、`data` を変えずに false を返す。大きさを求める前に断るので、ファイルシステムによる違いはなくなる。
  - 読む所で `std::exception` が出たら、メッセージを出し、`data` を空にして false を返す。
  - シンボリックリンクは、`status()` がリンク先を見るため、今までどおり読める。
  - ヘッダの文書に、通常のファイルでないときに false を返すことと、例外を出さないことを書いた。
- `rcsc/rcg/types.cpp` (S12): 次の 45 の既定値を、rcssserver (develop `9029fb5`) に合わせた。`PlayerTypeT` は、rcssserver の `HeteroPlayer::setDefault()` が使う値 (サーバのパラメータと、`team_far_length` はフィールドの対角線の長さ) に合わせた。

| 構造体 | パラメータ | 前の値 | 新しい値 |
|---|---|---|---|
| `ServerParamT` | `player_speed_max` | 1.2 | 1.05 |
| `ServerParamT` | `stamina_max` | 4000.0 | 8000.0 |
| `ServerParamT` | `drop_ball_time` | 200 | 100 |
| `ServerParamT` | `synch_micro_sleep` | 1 | 0 |
| `ServerParamT` | `landmark_file` | (空) | `~/.rcssserver-landmark.xml` |
| `ServerParamT` | `game_log_version` | 4 | 6 |
| `ServerParamT` | `text_log_dir` | `.` | `./` |
| `ServerParamT` | `game_log_dir` | `.` | `./` |
| `ServerParamT` | `log_date_format` | `%Y%m%d%H%M-` | `%Y%m%d%H%M%S-` |
| `ServerParamT` | `tackle_back_dist` | 0.5 | 0.0 |
| `ServerParamT` | `tackle_width` | 1.0 | 1.25 |
| `ServerParamT` | `keepaway_log_dir` | `.` | `./` |
| `ServerParamT` | `pen_before_setup_wait` | 30 | 10 |
| `ServerParamT` | `pen_setup_wait` | 100 | 70 |
| `ServerParamT` | `pen_ready_wait` | 50 | 10 |
| `ServerParamT` | `pen_taken_wait` | 200 | 150 |
| `ServerParamT` | `pen_max_extra_kicks` | 10 | 5 |
| `ServerParamT` | `max_back_tackle_power` | 50.0 | 0.0 |
| `ServerParamT` | `player_speed_max_min` | 0.8 | 0.75 |
| `ServerParamT` | `extra_stamina` | 0.0 | 50.0 |
| `ServerParamT` | `synch_see_offset` | 30 | 0 |
| `ServerParamT` | `extra_half_time` | 300 | 100 |
| `ServerParamT` | `stamina_capacity` | -1.0 | 130600.0 |
| `ServerParamT` | `max_dash_angle` | 0.0 | 180.0 |
| `ServerParamT` | `min_dash_angle` | 0.0 | -180.0 |
| `ServerParamT` | `dash_angle_step` | 90.0 | 1.0 |
| `ServerParamT` | `side_dash_rate` | 0.25 | 0.4 |
| `ServerParamT` | `back_dash_rate` | 0.5 | 0.7 |
| `ServerParamT` | `min_dash_power` | -100.0 | 0.0 |
| `ServerParamT` | `tackle_rand_factor` | 1.0 | 2.0 |
| `ServerParamT` | `golden_goal` | true | false |
| `ServerParamT` | `max_catch_angle` | 180.0 | 90.0 |
| `ServerParamT` | `min_catch_angle` | -180.0 | -90.0 |
| `PlayerParamT` | `player_decay_delta_min` | -0.05 | -0.1 |
| `PlayerParamT` | `extra_stamina_delta_max` | 100.0 | 50.0 |
| `PlayerParamT` | `effort_max_delta_factor` | -0.002 | -0.004 |
| `PlayerParamT` | `effort_min_delta_factor` | -0.002 | -0.004 |
| `PlayerParamT` | `new_dash_power_rate_delta_min` | -0.0005 | -0.0012 |
| `PlayerParamT` | `new_dash_power_rate_delta_max` | 0.0015 | 0.0008 |
| `PlayerParamT` | `catchable_area_l_stretch_min` | 0.0 | 1.0 |
| `PlayerParamT` | `catchable_area_l_stretch_max` | 0.0 | 1.3 |
| `PlayerTypeT` | `player_speed_max` | 1.2 | 1.05 |
| `PlayerTypeT` | `dash_power_rate` | 0.06 | 0.006 |
| `PlayerTypeT` | `extra_stamina` | 0.0 | 50.0 |
| `PlayerTypeT` | `team_far_length` | 60.0 | 125.095963164 |

- テスト:
  - `run_test_param_map` (`rcsc/param/test_param_map.cpp`、新規): 4 つのテスト。`argc`・`argv` から、同じオプションを長い名前、短い名前、`--file=c.rcg` の形で渡すと、その順に並び、ほかの型 (`std::string`、`int`、`double`、`bool`、スイッチ) と位置の引数も今までどおり読めること。`std::string` のオプションを 2 回渡すと、後の値で上書きされること。既定の値が残ること (D9)。設定ファイルとコマンドラインの値が、読んだ順に並ぶこと。`printValues()` と `printHelp()` がカンマで区切って書くこと (D9)。`--name=value` を名前と値に分けるのは `argc`・`argv` を受け取る `CmdLineParser` のコンストラクタだけ (前からの動き) のため、そのテストは `argc`・`argv` で書いた。
  - `run_test_gzread_file` に 2 つ足した (9 つになった): ディレクトリを渡すと、例外を出さずに false を返し、`data` が変わらないこと (`testDirectory`)。シンボリックリンクを通して読めること (`testSymbolicLink`)。
  - `run_test_rcg_types` に `testDefaultValues` を足した (4 つになった): 上の 45 の値。
- Phase の中で決めたこと:
  - オプションの既定の値と出力の区切り (§3.3): ユーザが、既定の値を残して後ろに足し、出力はカンマで区切ると決めた (D9)。
  - 既定値の正 (S12): rcssserver (develop `9029fb5`、19.0.0 の後) のソースから読んだ値を正とし、比べるスクリプト `.tmp/lib02-p4-param-defaults.py` で、librcsc、rcssmonitor (develop `0431964`)、rcssserver の 3 つを並べた。計画の作成時に rcssmonitor と比べた 31 に、`max_catch_angle`・`min_catch_angle` の 2 つを加えた 33 になった (§2.5 の訂正)。rcssmonitor のこの 2 つは 180・-180 のままで、rcssserver と違う。rcssmonitor は別のリポジトリのため、ここでは直さない。
  - `rcsc::ServerParam` (`rcsc/common`) は、すでに rcssserver と同じ値 (`max_catch_angle` 90 なども) だったため、変えていない。
- コミットの前に確かめたこと (GCC 13.3、CMake 3.28。ビルドは scratchpad で行った):
  - 新しい `test_gzread_file.cpp` を、変更の前の librcsc (Phase 3 の時点でインストールしたもの) にリンクして動かした (`.tmp/lib02-p4-gzread-before.sh`)。9 つのうち `testDirectory` だけが失敗した (ext4 で `std::bad_alloc` が外に出た)。`testDefaultValues` も、変更の前の値では失敗した。`run_test_param_map` は、変更の前のコードではコンパイルできない (新しい型を使うため)。
  - 比べるスクリプトで、変更の後の librcsc の値が rcssserver とすべて同じになったことを確かめた (残る違いは、rcssserver のソースの定数の名前と、対角線の長さの桁数だけ)。rcssmonitor との違いは `max_catch_angle`・`min_catch_angle` だけになった。
  - CMake: 警告 0 件。`ctest` は 28 件すべて通った (新しいテスト 1 件を含む)。
  - Autotools (作業ツリーの写し): コンパイラの警告は 0 件 (前からの libtool の警告 `-version-info` が 8 件)。`make check` は 24 件すべて通った。`make distcheck` (`--enable-unit-test`) が通った。
  - 利用側 3 つ (soccerwindow2、helios-base、helios の develop) は、`ParamEntity` と `ValuePtr` を直接使っていない (`git grep` で確かめた)。オプションの登録の書き方は変わらないため、ビルドは確かめていない。

### 4.5 Phase 5: 古いファイル、`example/`、doxygen の警告の整理

#### 4.5.1 設計

- ビルドに入らない古いファイル (todo.md の記録): `rcsc/coach/clang_manager.*`、`player_change_state.*`、`cycle_data.*`、`soccer_adviser.h`、`rcsc/player/player_object_updater.*`、`intercept_simulator_self_v7.*`、`intercept_simulator_self_v13.*`、`action_types.h`、`ball_state.*`、`rcsc/common/soccer_condition.*`、`rcsc/geom/segment_intersection.*`、`test_qhull_delaunay.cpp`、`test_qhull_voronoi.cpp`、`rcsc/rcsc.h`。消すか `obsolete/` に移すかは §3.3 で決める。`rcsc/geom/Makefile.am` のコメントアウトした qhull のテストの行も消す。消す前に、利用側 3 つが読み込んでいないことを確かめる (2026-12-21 に grep で確かめた限りでは、読み込んでいない)。
- `example/` (S13): 今の API (`rcsc::rcg::Parser`、`Handler`、`rcsc::gzifstream` など) で書き直し、`example/Makefile.am` のリンクを `librcsc.la` にする。`example/CMakeLists.txt` を足し、`LIBRCSC_BUILD_EXAMPLES` (既定は OFF) で `add_subdirectory` する。CI の CMake の job でオプションを ON にし、Autotools の job で `--enable-example` を付ける。`docs/build.md` に書く。
- doxygen (S14): `Doxyfile.in` の `EXCLUDE` に `rcsc/rcg/simdjson` を入れる。知らないコマンドと引数の説明の誤りを直す。変更の前と後の警告の数を、実装の節に書く。
- `RELEASE_NOTES.md` に項目を足す。

#### 4.5.2 実装 (2026-12-23)

- 古いファイル (D10):
  - 17 個を消した: `rcsc/coach/clang_manager.h`・`.cpp`、`player_change_state.h`・`.cpp`、`cycle_data.h`・`.cpp`、`soccer_adviser.h`、`rcsc/player/action_types.h`、`ball_state.h`・`.cpp`、`rcsc/common/soccer_condition.h`・`.cpp`、`rcsc/geom/segment_intersection.h`・`.cpp`、`test_qhull_delaunay.cpp`、`test_qhull_voronoi.cpp`、`rcsc/rcsc.h`。`rcsc/geom/Makefile.am` のコメントアウトした qhull のテストの行も消した。
  - `rcsc/player/intercept_simulator_self_v7.h`・`.cpp`、`intercept_simulator_self_v13.h`・`.cpp` を、元の構成のまま `obsolete/rcsc/player/` に移した (`git mv`)。`obsolete/README.md` に、ビルド・インストール・配布をしないことと、移した日、今の版 (`intercept_simulator_self_v17.*`) を書いた。`obsolete/` は Autotools の `SUBDIRS` にも CMake にも入れず、配布物 (tarball) にも入らない。
  - `rcsc/player/player_object_updater.*` は残した。`WorldModel::localizePlayers()` の先頭の、それに切り替える `#if 0` の分岐も残した。ユーザの問いに答えて調べたところ、このファイルは `WorldModel` の照合の切り出しではなく、照合のアルゴリズムが違う 2012 年の試作だった (今の `WorldModel` は見えた選手を決まった順で 1 人ずつ当て、試作は背番号で先に照合してから候補の組を作って当てる)。照合を `WorldModel` から分けることとあわせて、後で決める (todo.md、§8)。
  - 消す前に、利用側 3 つ (soccerwindow2 develop `e562fa5`、helios-base develop `64335e1`、helios develop `2f587073`) がどれも読み込んでいないことを `git grep` で確かめた (`.tmp/lib02-p5-old-files-downstream.sh`)。librcsc の中で触れているのは `ChangeLog` の過去の記録だけだった。
- `example/` (S13、D11):
  - 5 つのプログラムを今の API で書き直した。プログラムの名前は変えていない。
    - `test_result_writer`: `rcsc::gzread_file()` でログをメモリに読み、`rcsc::rcg::Parser::create( data, size )` と `parse( data, size, handler )` で解析し、試合の結果を出す。`ResultWriter` (`result_writer.h`・`.cpp`) は `rcsc::rcg::Handler` の例で、純粋仮想関数を実装し、使わないデータの関数は true を返すだけにした。
    - `test_loader`: `rcsc::gzifstream` で開き、`Parser::create( std::istream & )` と `parse( std::istream &, handler )` で解析し、プレイモードと show の数を出す。
    - `test_gzofstream`・`test_gzifstream`: 引数のファイルに gzip で書く、gzip (または生) のファイルを行ごとに出す。
    - `test_param`: 整数、実数、真偽値、スイッチ、文字列と、Phase 4 の `std::vector< std::string >` のオプションを登録し、カレントディレクトリの `test.conf`・`test.ini` (あれば) とコマンドラインを読んで、値を出す。`test.conf` に `file` を 2 行足した。
  - `example/CMakeLists.txt` を足し、トップの `CMakeLists.txt` にオプション `LIBRCSC_BUILD_EXAMPLES` (既定は OFF) を足して `add_subdirectory( example )` する。configure の出力にもこのオプションを出す。
  - `example/Makefile.am` は、それぞれ `librcsc.la` にリンクする。`test.conf`・`test.ini` を `EXTRA_DIST` に入れた (CMake のファイルは、ほかのディレクトリと同じく配布物に入れない)。
  - CI の CMake の job で `-DLIBRCSC_BUILD_EXAMPLES=ON` を、Autotools の job で `--enable-example` を付け、`make distcheck` の `DISTCHECK_CONFIGURE_FLAGS` にも `--enable-example` を足した。CI では例を動かさず、ビルドだけを確かめる。
  - どの例からも使わない `sample.out`、`rcssserver-player.conf`、`rcssserver-server.conf` を消した (D11)。
  - `docs/build.md` の、CMake のオプションの表と Autotools のオプションの表を直し、「Example programs」の節を足した。
- `rcsc::gzfilebuf::close()` (D12): 成功したら `this` を返すようにした (`std::basic_filebuf::close()` と同じ)。書き出しのモードでバッファがあれば `flushBuf()` で書き、`gzclose()` が `Z_OK` でなければ失敗とする。失敗しても、ファイルとモードは閉じた状態にする。開いていなければ、今までどおり `nullptr` を返す。ヘッダの文書を直した。`gzofstream::close()`・`gzifstream::close()` は、`gzfilebuf::close()` が `nullptr` を返すと failbit を立てる (変えていない)。利用側では、soccerwindow2 が `gzofstream` で rcg を保存するが、`close()` の結果は見ていない。
- doxygen (S14、D13):
  - `Doxyfile.in` の `EXCLUDE` に `@top_srcdir@/rcsc/rcg/simdjson` を入れた。Doxygen 1.9.8 で古いとされる 16 のタグ (`SYMBOL_CACHE_SIZE`、`SHOW_DIRECTORIES`、`HTML_TIMESTAMP`、`CLASS_DIAGRAMS`、`DOT_FONTNAME` など) を、その説明のコメントごと消した。
  - 書き誤りを直した: 知らないコマンド (`\aram`、`\retur`、`\retrun`、`\breif`、`\create`、`\get`、説明の中の `'\r'`・`'\n'`)。`\param` の名前が引数と違うもの、ない引数の `\param`、足りない `\param`。`\retval true, if ...` のカンマ (名前が正しく読まれず、戻り値の説明が重複するとされた)。`\file` の名前の誤り。`#RGB` と `::sendto()` (リンクとみなされた。`\#`、`\::` にした)。戻り値のない `createDefaultData()` の `\return` (`rcsc/formation/obsolete/` の 7 つ)。コマンドの書式の説明 (`<unum>` などが HTML のタグとみなされた) は、`<pre>` を `\verbatim` にし、`<pre>` のない説明 (`player_agent.cpp` の 3 つ、`soccer_math.h` の rcssserver のコードの引用) は `\verbatim` で囲んだ。
  - `rcsc/rcg/serializer_v2.cpp` の `SerializerV2::SerializerV2::serialize` (注入されたクラス名で同じ関数を指す。doxygen が対応する宣言を見つけられなかった) を `SerializerV2::serialize` にした。
  - 警告の数 (`.tmp/lib02-p5-doxygen.sh`、CMake の `doc` ターゲット):

| | 合計 | simdjson | 説明がない (`is not documented`、simdjson を除く) | そのほか |
|---|---|---|---|---|
| Phase 4 のコミット | 2571 | 945 | 1343 | 283 |
| 変更の後 | 1325 | 0 | 1323 | 2 |

  - 変更の前の「そのほか」283 件の内訳は、HTML のタグ 137、`@param` の名前 33、知らないコマンド 30、戻り値の説明の重複 26、足りない `@param` 17、`Doxyfile` の古いタグ 16、`\file` の名前 8、リンク 6、戻り値のない関数の `\return` 7、そのほか 3。残る 2 件は、出力の言語 (`Japanese`) の翻訳が古いことと、`vector_2d.h` を読み込む図のノードの数が上限を超えることで、設定に関わるため残した (D13、todo.md)。説明がないものが 1343 件から 1323 件に減ったのは、古いファイルを消したため。
- テスト: `run_test_gzfstream` (`rcsc/gz/test_gzfstream.cpp`、新規) で 4 つのテスト。開いていないストリームの `close()` が失敗すること (`std::ofstream` と同じ)。`gzfilebuf::close()` が成功したら `this` を、2 度目は `nullptr` を返すこと。`gzofstream` で書いて `close()` しても failbit が立たず、gzip のファイルになり、`gzifstream` と `gzread_file()` で同じデータが読めること。何も書かずに `close()` しても成功し、空のデータが読めること。zlib を使うテストは `HAVE_LIBZ` で囲んだ。
- Phase の中で決めたこと:
  - 古いファイルの扱い (§3.3): ユーザがファイルごとに決めた (D10)。
  - 使わないデータのファイル: ユーザが消すと決めた (D11)。
  - `close()` の不具合: 例の `test_gzofstream` が、ファイルを正しく書いたのに失敗を返したことで見つかった。ユーザが、この Phase で直すと決めた (D12)。
  - doxygen の範囲: S14 の 2 種類のほかにも書き誤りとみなせる警告が多かったため、ユーザに範囲を確かめ、ユーザがすべて直すと決めた (D13)。
- コミットの前に確かめたこと (GCC 13.3、CMake 3.28、Doxygen 1.9.8。ビルドは scratchpad で行った):
  - 新しい `test_gzfstream.cpp` を、変更の前の librcsc (Phase 3 の時点でインストールしたもの) にリンクして動かした (`.tmp/lib02-p5-gzfstream-before.sh`)。4 つのうち、`close()` の成功を確かめる 3 つ (`testFileBufClose`、`testWriteAndRead`、`testCloseEmpty`) が失敗し、`testCloseNotOpened` は通った。
  - CMake (`-DLIBRCSC_BUILD_EXAMPLES=ON`、`.tmp/lib02-p5-cmake.sh`): 警告 0 件。`ctest` は 29 件すべて通った (新しいテスト 1 件を含む)。
  - 例を動かした: `test_gzofstream` で書いたファイルを `test_gzifstream` で読むと 8000 行で、`gzip -dc` の結果と同じだった。`test_result_writer` と `test_loader` は、`rcsc/rcg/test_data` の v5、v6、JSON のログと、v6 を gzip にしたものを読めた。ディレクトリを渡すと、例外を出さずにエラーで終わった。`test_param` は、`test.conf` の `file` の 2 つとコマンドラインの 2 つ (`-f`、`--file`) を順に足し (`a.rcg,b.rcg,c.rcg,d.rcg`)、ほかのオプションは後の値で上書きした。
  - Autotools (作業ツリーの写し、`--enable-unit-test --enable-example`、`.tmp/lib02-p5-autotools.sh`): コンパイラの警告は 0 件。例の 5 つのプログラムができた。`make check` は 25 件すべて通った。`make distcheck` (`--enable-unit-test --enable-example`) が通った。配布物に `obsolete/` は入らず、`example/` には例のソースと `test.conf`・`test.ini` が入った。

### 4.6 利用側への影響

- Phase 1: 挙動の修正だけで、利用側の変更は要らない。コーチは、初期化の返事を受け取る前に `actionImpl()` を呼ばなくなる。
- Phase 2: simdjson の記号を公開しなくなる。利用側は simdjson を直接使っていない (§2.3)。
- Phase 3: 述語と評価関数の生ポインタの形を呼ぶ所で、`[[deprecated]]` の警告が出る (helios-base 1 か所、helios 6 か所の見込み。(2026-12-22、Phase 3 で確かめた) helios は 7 か所で、警告は 9 件。4.3.2)。ビルドは通る。(2026-12-22、D7) `PlayerEvaluator` を使う所でも警告が出る (helios-base と helios の `body_clear_ball2009.cpp` で 2 件ずつ)。`player_evaluator.h` を読み込むだけのファイル (helios-base 1 個、helios 6 個) では警告は出ないが、後の計画で消すと、コンパイルできなくなる。追従 Issue に、それらの `#include` を消すことを足した。`CoachPlayerObject::clone()` の戻り値の型が変わるが、利用側は呼んでいない。(2026-12-22、D8) `clone()` は消した。利用側は呼んでいない。
- Phase 4: (2026-12-23、Phase 4 で確かめた) 利用側 3 つは `ParamEntity` と `ValuePtr` を直接使っておらず、オプションの登録の書き方も変わらない。ログにないパラメータの既定値が rcssserver の値に変わる (4.4.2)。soccerwindow2 の `docs/todo.md` (soccerwindow2 の D18) にある、`--export-range` の繰り返しを受けるために librcsc の `ValuePtr` に型を足す案は、この Phase で使えるようになった。(2026-12-23) soccerwindow2 に `[LIB-02] Follow-up: --export-range を librcsc の ParamMap で受ける` の Issue (https://github.com/helios-base/soccerwindow2/issues/131 ) を作った。任意の改善で独立した追従のため、計画 Issue のサブ Issue にはせず、Phase 4 の Issue に blocked by を付けた。
- Phase 5: (2026-12-23、Phase 5 で確かめた) 消したヘッダと `obsolete/` に移したヘッダは、インストールしておらず、利用側 3 つも読み込んでいない。`gzofstream::close()`・`gzifstream::close()` は、成功したときに failbit を立てなくなる (D12)。soccerwindow2 は `close()` の結果を見ていないため、影響はない (4.5.2)。
- Phase 3・4: `CoachWorldState`、`OnlineClient` (Phase 1)、`ParamEntity` などの並びや、`ValuePtr` を受け取る関数の記号が変わる。LIB-01 の後の librcsc と同じく、利用側は再ビルドする前提とする。SOVERSION は 20 のまま。
- 追従 (S8): helios-base と helios に、`[LIB-02] Follow-up: 述語と評価関数を生ポインタで渡す呼び出しの置き換え` の Issue を作った (helios-base https://github.com/helios-base/helios-base/issues/51 、helios https://github.com/helios-base/helios/issues/856 )。Phase 3 の Issue に blocked by を付けた (計画 Issue のサブ Issue にはしない)。

## 5. Phase

| # | 作業 | 完了条件 |
|---|---|---|
| 1 | オンラインのクライアントの送り先の修正 (§4.1) | `run_test_online_client` が通り、変更の前のコードでは送り先の項目が失敗する。変更の後の試合で、コーチが `(error only_init_allowed_on_init_port)` を受け取らない。すべてのテストが通る |
| 2 | `librcsc.so` に入るパスと公開する記号 (§4.2) | CMake と Autotools の両方で、`test/check_library_contents.sh` が通る (simdjson の記号 0 個、ソースの木のパス 0 個)。CI で同じ確かめが通る。すべてのテストが通る |
| 3 | 所有を生ポインタで受け渡す API の置き換え (§4.3) | 新しい形のテストが通る。librcsc のビルドで警告が 0 件。利用側 3 つが新しい librcsc でビルドでき、`[[deprecated]]` の警告が §2.4 の呼び出しの所だけに出る |
| 4 | オプションの複数の値、`gzread_file()`、rcg のパラメータの既定値 (§4.4) | `run_test_param_map` と、足したテストが通る。変更の前のコードでは、`gzread_file()` のディレクトリの項目が失敗する |
| 5 | 古いファイル、`example/`、doxygen の警告の整理 (§4.5) | CI で `example/` が CMake と Autotools の両方でビルドできる。doxygen の警告から simdjson と書き誤りの分がなくなる。`make distcheck` を含むすべてのテストが通る |

## 6. テスト

- 既存のテスト: CTest (ユニットテスト、`install`、`installed_headers`、`find_package`、`installed_tools`)、`make check`、`make distcheck`。各 Phase で、両方のビルドを警告 0 件で通す。
- 新しいテスト (CppUnit。CMake と Autotools の両方で作り、CI で動かす。`docs/build.md` のテストの一覧に足す):
  - `run_test_online_client` (Phase 1)。(2026-12-21、Phase 1 で足した) `run_test_coach_agent` (Phase 1。4.1.2)。
  - Phase 3 の新しい形のテスト。`WorldModel` を組み立てずに確かめられる範囲 (合成の述語、評価関数、比較器) を、テスト用の述語と評価関数で確かめる。テストの置き場所 (新しいプログラムか、既存のものに足すか) は Phase 3 で決める。(2026-12-22、Phase 3 で決めた) `run_test_player_predicate` (`rcsc/player`、新規) と `run_test_coach_world_state` (`rcsc/coach`、新規) にした (4.3.2)。
  - `run_test_param_map` (Phase 4)。既存の `run_test_gzread_file`・`run_test_rcg_types` に足す (Phase 4)。
  - (2026-12-23、Phase 5 で足した) `run_test_gzfstream` (Phase 5。D12、4.5.2)。
- (2026-12-23、Phase 5 で足した) CI で `example/` の例を CMake と Autotools の両方でビルドする (`make distcheck` を含む)。例は動かさない (4.5.2)。
- 新しいスクリプト: `test/check_library_contents.sh` (Phase 2。CI でも動かす)。
- 新しいテストは、変更の前のコードで動かし、直す不具合の項目だけが失敗することを確かめる (LIB-01 と同じ)。
- 手元の確かめ:
  - 実際の試合 (Phase 1、Phase 3): scratchpad で rcssserver (develop) と helios-base (develop) をビルドして動かす。
  - 利用側のビルド (Phase 3): soccerwindow2、helios-base、helios を scratchpad に写し、一時の prefix にインストールした librcsc でビルドする。元のクローンは変えない。
  - doxygen の警告の数 (Phase 5)。

## 7. 変更するファイル (見込み)

- Phase 1: `rcsc/coach/coach_agent.cpp`、`rcsc/common/online_client.h`・`.cpp`、`rcsc/common/test_online_client.cpp` (新規)、`rcsc/common/CMakeLists.txt`・`Makefile.am`。(2026-12-21、Phase 1 で足した) `rcsc/coach/test_coach_agent.cpp` (新規)、`rcsc/coach/CMakeLists.txt`・`Makefile.am`
- Phase 2: `CMakeLists.txt`、`rcsc/player/free_message.h`、`rcsc/common/free_message_parser.h`、`rcsc/rcg/parser_simdjson.cpp`・`parser_simdjson.h`、`rcsc/rcg/CMakeLists.txt`・`Makefile.am`、`test/check_library_contents.sh` (新規)、`.github/workflows/build.yml`。(2026-12-21、Phase 2 で) `parser_simdjson.h` は変えなかった
- Phase 3: `rcsc/player/world_model.h`・`.cpp`、`rcsc/player/abstract_player_object.h`・`.cpp`、`rcsc/player/player_evaluator.h`、`rcsc/player/player_predicate.h`、`rcsc/coach/coach_world_state.h`・`.cpp`、`rcsc/coach/coach_player_object.h`・`.cpp`、テスト。(2026-12-22、Phase 3 で) テストは `rcsc/player/test_player_predicate.cpp` (新規)、`rcsc/coach/test_coach_world_state.cpp` (新規)、`rcsc/player/CMakeLists.txt`・`Makefile.am`、`rcsc/coach/CMakeLists.txt`・`Makefile.am`
- Phase 4: `rcsc/param/param_map.h`・`.cpp`、`rcsc/param/test_param_map.cpp` (新規)、`rcsc/param/CMakeLists.txt`・`Makefile.am`、`rcsc/gz/gzread_file.cpp`・`test_gzread_file.cpp`、`rcsc/rcg/types.cpp`・`test_types.cpp`。(2026-12-23、Phase 4 で) ほかに `rcsc/gz/gzread_file.h` (文書のコメント)
- Phase 5: 古いファイル (§4.5)、`rcsc/geom/Makefile.am`、`example/*`、`example/CMakeLists.txt` (新規)、`CMakeLists.txt`、`.github/workflows/build.yml`、`Doxyfile.in`、文書のコメントを直すヘッダ。(2026-12-23、Phase 5 で) ほかに `obsolete/README.md` (新規)、`rcsc/gz/gzfstream.h`・`.cpp`、`rcsc/gz/test_gzfstream.cpp` (新規)、`rcsc/gz/CMakeLists.txt`・`Makefile.am`、`rcsc/rcg/serializer_v2.cpp`、文書のコメントを直した `.cpp` (`player_agent.cpp`、`debug_client.cpp`、`coach_debug_client.cpp`、`offline_client.cpp`、`formation_data.cpp`、`role_type.cpp`、`intercept_simulator_self_v17.cpp`)
- 文書: `RELEASE_NOTES.md`、`docs/build.md`、`docs/todo.md`

## 8. 対象外

この章の項目は、`docs/todo.md` にも記録した (2026-12-21)。

- `PlayerAgent` の、生ポインタで所有を受け取る API (`setNeckAction()` など。S6)。
- 述語と評価関数の、生ポインタの形の API を消すこと。利用側 (helios-base、helios) が追従した後に行う。
- doxygen の、説明のないものの警告 (2176 件。S14)。
- §2.6 で「残す」とした todo.md の項目。
- (2026-12-21) `rcsc/net` の boost::asio への置き換え (D5)。置き換えるときは、`OnlineClient` が送り先の endpoint を持ち、S2 の決まりを保つ。`docs/todo.md` にも記録した。
- (2026-12-21) Clang での Phase 2 の確かめ (4.2.2)。Clang が手元にも CI にもない。`docs/todo.md` にも記録した。
- (2026-12-22) `PlayerEvaluator` とその派生クラス、`PlayerEvaluatorComparator` を消すこと (D7)。この計画では `[[deprecated]]` を付けるだけにした。helios-base と helios が追従した後、述語の生ポインタの形と一緒に消す。`docs/todo.md` にも記録した。
- (2026-12-23) 選手の照合を `WorldModel` から分けること、および `rcsc/player/player_object_updater.*` と `WorldModel::localizePlayers()` の `#if 0` の分岐の扱い (D10、4.5.2)。`docs/todo.md` にも記録した。
- (2026-12-23) doxygen の、設定に関わる 2 件の警告 (出力の言語 `Japanese` の翻訳が古いこと、図のノードの数の上限) (D13、4.5.2)。`docs/todo.md` にも記録した。

## 9. 記録

### 2026-12-21: 計画を作成した

- 依頼: Issue #135、#136、#137 に対応し、`docs/todo.md` の項目のうち対応できるものをあわせて対応する (D1)。todo.md の項目にチェックボックスを付け、古くなった項目を消す (D2)。
- #135 は、コードを読み、コーチの `handleTimeout()` が初期化の返事の前に `action()` を呼べることを見つけた (§2.1)。選手とトレーナーは初期化の前に動かない。
- #137 と todo.md の生ポインタの項目について、利用側の呼び出しを数えた (§2.4)。`PlayerAgent` の API は呼び出しが多いため、対象外にする案にした (S6)。
- rcg のパラメータの既定値を rcssmonitor (develop `0431964`) と比べ、45 の値が違うことを確かめた (§2.5)。比べるスクリプトは `.tmp/plan-param-defaults.sh`。
- todo.md の項目を分類した (§2.6)。todo.md を次のとおり書き直した。
  - 冒頭に書き方を書き、項目をチェックボックスのリストにした (D2)。1 つの項目に 1 つの作業を書くことにし、まとめて書いていた生ポインタの 3 つの作業と、doxygen の警告 (この計画で対応する分と、説明のないもの) を、別の項目に分けた。
  - LIB-01 の Phase 3 で対応した 3 つの項目に、チェックを入れた。
  - 古くなった 3 つの項目を消した: soccerwindow2 で `gzread_file()` に替えること (soccerwindow2 で対応した)、`rcsc/net` の `htons` などを残したこと (LIB-01 の D6 に残る決定の記録)、`.cpp` に残した調整値と既定値 (LIB-01 の D19 に残る決定の記録)。
  - この計画で対応する項目に、その旨を書き足した。§8 の項目を足した。
- 計画の確認で、todo.md のチェックを入れた項目を消す時機と、CLAUDE.md に書くことを決めた (D3)。S6・S13 の案とブランチの名前は、案のとおりにした (D4)。
- 確認の後、追従 Issue の本文のために利用側の呼び出しの場所を調べ直し、§2.4 を直した。初めの数には、利用側が自前で定義した同じ名前の関数 (`get_minimum_evaluation()`) と API (helios-base の `PredictState::getPlayers()`) が入っていた。librcsc の生ポインタの形を呼ぶのは、helios-base 1 か所、helios 6 か所である。

この後: ユーザの確認を受けて計画を確定し、計画 ID を振って、計画 Issue、Phase 1〜5 のサブ Issue、helios-base と helios の追従 Issue を作る。Phase 1 は、ユーザの確認を受けてから始める。

### 2026-12-21: 計画を確定した

- 計画 ID を LIB-02 とした (このリポジトリで 2 つ目の計画 Issue)。
- ユーザが GitHub で `feature/maintenance` を `develop` の `7d3f873` から作った。
- 計画 Issue、Phase 1〜5 のサブ Issue、helios-base と helios の追従 Issue を作り、Project に追加した。冒頭の表と「Phase と Issue」の表、§4.6 に書いた。追従 Issue は、Phase 3 の Issue に blocked by を付けた (S8)。

この後: Phase 1 を、ユーザの確認を受けてから始める。

### 2026-12-21: Phase 1 を実装した

- 作業する PC を替えた。新しい PC でも、ブランチは `origin/feature/maintenance` と同じで、GCC・CMake・CppUnit の版は前と同じだった。
- テストを先に書いて変更の前のコードで動かし、直す不具合の項目だけが失敗することを確かめた (4.1.2)。
- コーチが初期化の返事の前にタイムアウトで `action()` と `check_ball` を送らないようにし (S1)、`OnlineClient` が初期化のポートからのメッセージで送り先を戻さないようにした (S2)。テスト `run_test_online_client` と `run_test_coach_agent` を足した。
- scratchpad で rcssserver と helios-base の同期モードの試合を動かした。変更の前は 20 のコーチのうち 2 つがエラーを受け取り、その 2 つだけが初期化の返事の前に `action()` を動かしていた (§2.1 の見立てのとおり)。変更の後は 60 のコーチのどれもエラーを受け取らなかった (§3.3、4.1.2)。
- CMake (警告 0 件、`ctest` 25 件)、Autotools (コンパイラの警告 0 件、`make check` 21 件、`make distcheck`) が通った。

この後: Phase 1 の CI の結果を確かめ、ユーザの確認を受ける。Phase 2 は、ユーザの確認を受けてから始める。

### 2026-12-21: Phase 2 を実装した

- Phase 1 の確認の後、ユーザから、`OnlineClient` と `UDPSocket` が送り先を 2 か所で持つように見えることと、`rcsc/net` を boost::asio に置き換える場合の作りを問われた。asio のソケットは接続しなければ相手を持たず、送り先の endpoint を呼ぶ側が持つ (rcssserver の rcssclient も同じ) ため、`OnlineClient` が送り先を持つ形 (S2) を保ち、重複は置き換えのときに解消することにした (D5)。置き換えを `docs/todo.md` に記録した (§8)。
- 確かめのスクリプト `test/check_library_contents.sh` を先に書き、変更の前のビルドで失敗することを確かめた (4.2.2)。
- CMake のビルドで `-fmacro-prefix-map` を付け、`__FILE__` からソースの木のパスを外した。2 つの対応の順は、小さな例で GCC の動きを確かめて決めた。公開ヘッダ 2 つの `__FILE__` を固定の文字列に替えた (S4)。
- simdjson の記号を、`docs/todo.md` に記録してあった方法で隠した (S5)。`docs/todo.md` の項目にチェックを入れた。Clang では確かめていないことを、`docs/todo.md` に記録した (§8)。
- CI の CMake と Autotools の job で、`test/check_library_contents.sh` を動かすようにした。
- CMake (警告 0 件、`ctest` 25 件)、Autotools (コンパイラの警告 0 件、`make check` 21 件、`make distcheck`)、公開する記号の比べ、soccerwindow2 のビルドと `ctest` 29 件が通った。

この後: Phase 2 の CI の結果を確かめ、ユーザの確認を受ける。Phase 3 は、ユーザの確認を受けてから始める。

### 2026-12-22: Phase 3 を実装した

- 述語を参照で受け取る形を足し、生ポインタの形に `[[deprecated]]` を付けた。合成の述語は子を `clone()` で写して持つ (S7、4.3.2)。
- 比較器 `PlayerEvaluatorComparator` は、所有しない参照の形にすると、名前を付けた比較器が dangling になることがわかったため、初めは評価関数をコピーして持つ形と `shared_ptr` の形にした (S7 に経緯を書き足した)。
- コミットの前の確認で、ユーザが、名前から用途がわかりにくく使い勝手も悪い `PlayerEvaluator` をやめると決めた。この計画では `[[deprecated]]` を付けるだけにし、後の計画で述語の生ポインタの形と一緒に消す (D7)。比較器の新しい形は取り下げ、比較器のテストも外した。追従 Issue に、評価関数の置き換えと `player_evaluator.h` の `#include` を消すことを足した。
- `CoachWorldState` の選手を `std::unique_ptr` で持ち、`CoachPlayerObject::clone()` が `std::unique_ptr` を返すようにした (S9)。
- コミットの前の確認で、ユーザから、`M_all_players` が生ポインタで持てば足りるのではないかと問われた。`std::unique_ptr` の利点 (コンストラクタの途中の例外で漏れないこと、所有が型でわかること) は小さく、選手を指す一覧が 2 つになるため、ユーザが、プレイヤー側の `PlayerObject` と同じく値で持つ形にすると決めた。`CoachPlayerObject::List` (`std::list`) で持ち、使われなくなった `clone()` も、ユーザの判断で消した (D8)。
- テスト `run_test_player_predicate` と `run_test_coach_world_state` を足した。
- コミットの前の確認で、ユーザが、どこからも使っていない `AbstractPlayerObject::get_minimum_evaluation()`・`get_maximum_evaluation()` を消すと決めた (D6)。参照の形を足していたが、生ポインタの形ごと消した。その中で、helios 自前の `get_minimum_evaluation()` はすでに参照で受け取る形だったことがわかり、§2.4 を訂正し、helios の追従 Issue から、それを直す任意の項目を外した。
- 利用側 3 つを新しい librcsc でビルドし、helios に、計画の作成時の数え方で漏れていた呼び出し (`field_analyzer.cpp`) を見つけた。§2.4、S6、§4.6 の数を訂正し、helios の追従 Issue の本文に足した。
- CMake (警告 0 件、`ctest` 27 件)、Autotools (コンパイラの警告 0 件、`make check` 23 件、`make distcheck`)、`[[deprecated]]` の警告の出る場所の確かめ、利用側 3 つのビルドが通った。
- `docs/todo.md` の、生ポインタで受け渡す公開 API と `CoachWorldState` の項目にチェックを入れた。

この後: Phase 3 の CI の結果を確かめ、ユーザの確認を受ける。Phase 4 は、ユーザの確認を受けてから始める。

### 2026-12-23: Phase 4 を実装した

- Phase 4 の初めに、ユーザが、`std::vector< std::string >` のオプションでは既定の値を残して後ろに足し、出力はカンマで区切ると決めた (D9、§3.3)。
- `ParamEntity::ValuePtr` に `std::vector< std::string > *` を足し、同じオプションを何度でも受け付けるようにした (S10、4.4.2)。テスト `run_test_param_map` を足した。
- `gzread_file()` が、通常のファイルでないものを読む前に断り、読む所の例外を捕まえて false を返すようにした (S11)。テストを先に書き、変更の前の librcsc では `testDirectory` だけが失敗することを確かめた (ext4 で `std::bad_alloc`)。
- rcg のパラメータの既定値を、rcssserver (develop `9029fb5`) のソースと比べて 45 の値を合わせた (S12)。rcssmonitor と比べた計画の作成時の数 (31) に、librcsc と rcssmonitor が同じく違っていた `max_catch_angle`・`min_catch_angle` が加わった (§2.5 の訂正)。
- CMake (警告 0 件、`ctest` 28 件)、Autotools (コンパイラの警告 0 件、`make check` 24 件、`make distcheck`) が通った。
- `docs/todo.md` の、同じオプションを複数受け付ける項目、パラメータの既定値の項目、`gzread_file()` の項目にチェックを入れた。

この後: Phase 4 の CI の結果を確かめ、ユーザの確認を受ける。Phase 5 は、ユーザの確認を受けてから始める。Phase 5 の初めに、古いファイルを消すか `obsolete/` に移すかを決める (§3.3)。

### 2026-12-23: soccerwindow2 の追従 Issue を作った

- Phase 4 で、soccerwindow2 の `docs/todo.md` (soccerwindow2 の D18) にある、`--export-range` の繰り返しを `ParamMap` で受ける案が使えるようになったため、ユーザの確認を受けて、soccerwindow2 に追従 Issue (https://github.com/helios-base/soccerwindow2/issues/131 ) を作り、Project に追加した (§4.6)。
- ユーザが、blocked by を付けると soccerwindow2 で先に対応しなければならなくなるかを問い、付くのは soccerwindow2 の Issue の側 (soccerwindow2 が librcsc を待つ) で、この計画の Issue は待たないことを確かめた。任意の改善で独立した追従のため、サブ Issue にはせず、Phase 4 の Issue に blocked by を付けた。#51 と #856 と同じく、Phase の確認でブロックが外れ、develop への取り込みより早いため、本文に、取り込みの後に着手することを書いた。
- この記録と URL は、ユーザの判断で、Phase 5 のコミットに含める。

この後: Phase 4 の CI の結果を確かめ、ユーザの確認を受ける。Phase 5 は、ユーザの確認を受けてから始める。

### 2026-12-23: Phase 5 を実装した

- ユーザが、Phase 4 の CI が通ったら Phase 4 を完了とし、Phase 5 を始めると決めた。CI が通ったため、Phase 5 を始めた。
- Phase 5 の初めに、ビルドに入らない古いファイルの中身と最後の変更を一覧にして示し、ユーザがファイルごとに、消す、`obsolete/` に移す、残すを決めた (D10)。残した `player_object_updater.*` について、ユーザから、`WorldModel` の実装を分ける意図で足したものではないか、そのような分離に意味があるかを問われた。調べると、照合のアルゴリズムが違う試作で、照合を分ければテストと差し替えがしやすくなると答えた。この計画には入れず、todo.md に記録した (§8)。
- `example/` の 5 つの例を今の API で書き直し、CMake と Autotools の両方でビルドできるようにして、CI でビルドする (S13、4.5.2)。使わないデータのファイルは、ユーザの判断で消した (D11)。
- 例の `test_gzofstream` を動かしたところ、ファイルを正しく書いたのに失敗を返し、`gzfilebuf::close()` が成功しても `nullptr` を返す不具合を見つけた。ユーザの判断で、この Phase で直し、テスト `run_test_gzfstream` を足した (D12)。テストを変更の前の librcsc で動かし、`close()` の成功を確かめる 3 つだけが失敗することを確かめた。
- doxygen の警告を数え、S14 の 2 種類のほかにも書き誤りとみなせる警告が多いことを示した。ユーザの判断で、設定に関わる 2 件を除いてすべて直した (D13)。警告は 2571 件から 1325 件 (説明がない 1323 件と設定の 2 件) になった。
- CMake (警告 0 件、`ctest` 29 件、例の 5 つ)、Autotools (コンパイラの警告 0 件、`make check` 25 件、例の 5 つ、`make distcheck`) が通った。
- 前の記録の soccerwindow2 の追従 Issue の URL (冒頭の表、§4.6) も、このコミットに含めた。
- `docs/todo.md` の、`example/` の修正、古いファイル、doxygen の第三者のコードと書き誤りの項目にチェックを入れた。選手の照合の分離と、doxygen の設定の 2 件の項目を足した。

この後: Phase 5 の CI の結果を確かめ、ユーザの確認を受ける。すべての Phase を終えたら、PR の案を示して `develop` に取り込む。
