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

## RCG パーサの高速化 (`docs/plan/2026-11-24-02_rcg-parser-speedup.md`)

- [ ] (2026-11-24) ライブ受信 (`ParserSimdJSON::parseData()`、`ParserV4::parseLine()`) の速さ。1 パケットずつの解析で、今は問題にならないため見送った。(§8)
- [ ] (2026-11-24) `rcsc::gzifstream` 自体の速さ (8192 バイトのバッファなど)。(§8)
- [ ] (2026-11-24) v1〜v3 (バイナリ) のパーサの速さ。(§8)
- [ ] (2026-11-25) simdjson の On-Demand の対象の CPU を選ぶ手段 (CMake・configure のオプション) は、測って差がなかったため設けなかった。JSON の解析がさらに速くなり、SIMD が効く部分の割合が増えたら、測り直す。(S14、§4.2.2)
- [ ] (2026-11-25) JSON の show のボールの高さ (`ball.z`) と鉛直方向の速さ (`ball.vz`) を読むこと。rcssmonitor は、計画中の 2.5 次元のシミュレータのために `BallT` に `z_`・`vz_` を足して読んでいるが、今のサーバもログもその値を書かず、キーの名前も仮のため見送った。サーバの形式が決まったら、`rcsc::rcg::BallT` に足し、読み込みと書き出し (`serializer_json` など) を直す。今は知らないキーとして飛ばす。(D9、§4.6)

## C++20 への移行 (`docs/plan/2026-12-16-00_cxx20-migration.md`)

- [ ] (2026-12-16) 文字列の解析と書式を標準の機能に置き換える: `sscanf`・`strtol`・`strtod`・`atoi` など (約 280 か所。サーバのメッセージ、rcg、フォーメーションの解析) → `std::from_chars`、`snprintf` など (約 70 か所) → `std::format`。Logger の printf 形式の公開 API (`dlog.addText()` など) も含む。空白や `+` の扱いなどで解析の結果が変わりやすく、解析の速さにも関わるため、回帰テストを用意してから別の計画で行う。`rcsc/rcg/parser_v4.cpp` の sscanf の書式と引数の型の不一致 (`-Wpedantic` で 13 件。`%hd` に `UInt16 *`、`%x` に `int *`) も、そのときに直す。(D5、§2.2、§8)
- [ ] (2026-12-16) C++23 に上げたら、`rcsc::rcg::byteswap16()`・`byteswap32()` (`rcsc/rcg/detail/byteorder.h`) を `std::byteswap` に替える。(S3、§8)
- [ ] (2026-12-16) C++20 への移行の計画で `static constexpr` にしない `static const` のメンバ。`std::string` の 14 (`ServerParam` の `DEFAULT_TEAM_L_START` など、`FormationDT::NAME`、`FormationStatic::NAME`) は、`std::string_view` にすれば constexpr にできるが、型が変わり、利用側の使い方に関わる。`ViewGridMap` の 6 (`PITCH_MAX_X`、`PITCH_MAX_Y`、`PITCH_LENGTH`、`PITCH_WIDTH`、`GRID_X_SIZE`、`GRID_Y_SIZE`) は `std::ceil` で計算するため、C++23 に上げたら constexpr にできる。`Vector2D::INVALIDATED` は、クラスの中では型が完成していないため残す。(S16、§8)
- [ ] (2026-12-16) Boost を使わないようにする。`boost/property_tree` (JSON と INI の読み込み) と Boost.Spirit Classic (`rcsc/clang/clang_parser.cpp`) の代わりが要る。(§2.7、§8)
  - (2026-12-18) Spirit Classic を置き換えるときは、`clang_parser.cpp` の解析用のスタック (`Item` の共用体に生ポインタで持つトークンや条件など) も、所有がはっきりする形 (`std::variant` とスマートポインタなど) にする。C++20 への移行の Phase 4 では、Spirit と一体のため見送った。(D15、4.4.2)
  - (2026-12-31) `librcsc.so` は、ヘッダだけの Boost (property_tree、Spirit など) の記号を公開している。同じプロセスで、別の版の Boost の同じ名前の記号は 1 つにまとめられるので、Boost を自分でも使うプログラムは、librcsc と同じ版の Boost でビルドする必要がある。Boost を使わなくなれば、この制約もなくなる。(`docs/plan/2026-12-31-00_tcp-posix.md` 2.6)
- [ ] (2026-12-16) 公開のマクロ (`PLAYMODE_STRINGS`、`BALL_STATUS_STRINGS`、`SAY_CHARACTERS`、`CLANG_TYPE_NAMES`) を constexpr の配列にする。利用側が使うため、利用側と合わせて行う。(S10、§8)
- [ ] (2026-12-18) Delaunay の内部構造 (`rcsc/geom/delaunay_triangulation_core.h`・`.cpp` の `Edge`・`Triangle`・四分木) の、生ポインタで持つ所有。互いに指し合うグラフ構造で、速さにも関わる。C++20 への移行の Phase 4 で見送った。(D15、4.4.2)
- [ ] (2026-12-19) doxygen の警告のうち、説明のないもの (`is not documented`) の 2176 件。`ServerParam`・`rcg::ServerParamT` のメンバが多い。文書のコメントを書く作業で、`WARN_IF_UNDOCUMENTED` などの設定とあわせて考える。(4.6.2、§8)
  - (2026-12-23) `docs/plan/2026-12-21-00_maintenance.md` の Phase 5 の後は 1323 件 (simdjson を除き、古いファイルを消した後)。
  - (2026-12-28) `develop` の `55d8094` では 1401 件 (Doxygen 1.9.8)。(`docs/plan/2026-12-28-00_maintenance.md` 2.6)

## Issue #135〜#137 と todo の項目への対応 (`docs/plan/2026-12-21-00_maintenance.md`)

- [x] (2026-12-23) 選手の照合 (見えた選手を記憶の選手に対応付ける処理) を `WorldModel` から分ける。`WorldModel::localizePlayers()`・`checkTeamPlayer()`・`checkUnknownPlayer()` は約 950 行の一続きの処理で、入力と出力がはっきりしているため、分ければ `WorldModel` を組み立てずにテストでき、位置推定 (`Localization`) と同じく差し替えられる。分けるときは、今の実装を挙動を変えずに切り出してテストを足し、照合の後の処理 (幽霊の確認、衝突、聴覚での更新) との境界を決める。ビルドに入っていない `rcsc/player/player_object_updater.*` (2012 年の、照合のアルゴリズムが違う試作) と、`localizePlayers()` の先頭の、それに切り替える `#if 0` の分岐の扱いも、そのときに決める。(D10、§8)
  - (2027-01-01) `docs/plan/2027-01-01-00_player-matcher.md` の Phase 1〜5 で対応する。
  - (2027-01-02) 対応した。視覚と聴覚の照合を `PlayerMatcherDefault` に切り出し、`WorldModel::setPlayerMatcher()` で差し替えられるようにした。2012 年の試作と `#if 0` の分岐は消した。(同じ計画書の 4.3.2、4.4.2、4.5.2)

## ヒートマップの形式の読み書きと、Logger・DebugClient からの書き出し (`docs/plan/2026-12-26-00_heatmap.md`)

- [ ] (2026-12-26) `CoachDebugClient` (`rcsc/coach/coach_debug_client.*`) からのヒートマップの書き出し。`DebugClient` とは別の実装で、Issue #148 に含まれないため見送った。メッセージでは、コーチの背番号を 12 とし、`(debug-heatmap 1234,0 (l 12) <本体>)` と書く (D6、F2)。コーチも `Logger::addHeatmap()` は使える。(§8)
- [ ] (2026-12-26) ヒートマップのセルに、除外の理由などの文字列を付けること。ヒートマップで渡すのは数値と番号だけにし、文字列は `Logger::addMessage()` で書くか、番号で `addText()` の行を引くことにして見送った。(§8)

## Issue #158・#161 と todo の項目への対応 (`docs/plan/2026-12-28-00_maintenance.md`)

- [ ] (2026-12-28) `MAX_PROTOCOL_VERSION` (`rcsc/version.h.in`) を 19.0 から 20.0 に上げる。SOVERSION の 20 と合っておらず、19.0 が誤りである。エージェントの初期化で、要求するプロトコルの版の上限を確かめることだけに使う。今の rcssserver (19.0.0 と、20 のリリース前の develop `9029fb5`・master) は、クライアントのプロトコルの版を 19 までしか登録しておらず、版 20 では接続できないため、rcssserver の用意ができてから上げる。上げるときは、コメントに SOVERSION と同じ版にすることを書き、`run_test_coach_agent` に、版 20 で `(version 20)` を付けた初期化のコマンドを送ることと、上限を超える版 (20.1) で初期化に失敗することを確かめるテストを足し、rcssserver に版 20 で接続して確かめる。(D6、D8、S14、§2.7)

## rcssserver への TCP 接続 (`docs/plan/2026-12-31-00_tcp-posix.md`)

- [ ] (2026-12-31) サーバのメッセージのトークンを、幅を指定しない `sscanf()` の `%s` で、固定の大きさのバッファに読む箇所を直す。トークンがバッファより長いと、バッファが溢れる。`rcsc/common/player_type.cpp` の `PlayerType::parseV8()` の 2 か所 (499 行・516 行。`name[32]`)、`rcsc/trainer/trainer_agent.cpp` の `TrainerAgent::Impl::analyzeCycle()` (759 行。`buf[128]`) と `analyzeHear()` (819 行。`sender[128]`)。行番号は `a29e97a` のもの。rcssserver が送るトークンは、これらより短い。幅を付ける (例: `%31s`)。(2.6、§8)
- [ ] (2026-12-31) エージェントの 1 行の出力が、同時に動くほかのエージェントの出力と混ざらないようにする。`std::cerr << a << b << std::endl` のように、1 行をいくつかの出力の操作に分けて書くので、出力を 1 つのファイルに集めると、行の途中にほかの行が入る (例: `rcsc/coach/coach_world_model.cpp` の 553〜555 行の `new freeform allowed` の行)。helios-base の `test/run_game.sh` は、これで選手の `finished.` の行を数え損ね、最後まで進んだ試合を失敗とすることがあった (LIB-06 の 4.3.2)。1 行を文字列に組み立ててから 1 回で書く形にする。`std::cerr <<` で始まる行は `rcsc/` に約 1000 あるので、まとめて直す方法を決めてから行う。(S8、§8)
- [ ] (2026-12-31) WebSocket での接続。`OnlineClient` の中の UDP と TCP の分岐と、同じ形で足せる。内部のインターフェースと実装のクラスに組み替えるかどうかは、足すときに決める。`rcsc::TCPSocket` は、そのまま使える。(S1、S2、D10、§8)
- [ ] (2026-12-31) IPv6 での接続。UDP も TCP も、名前を IPv4 だけで解決する。(S4、§8)
- [ ] (2026-12-31) シグナルハンドラから `OnlineClient::run()` を安全に終える手段。helios-base と helios のハンドラは、ハンドラの中で `agent.finalize()` (`(bye)` の送信を含む) と `std::exit()` を呼ぶ。利用側のハンドラの修正と合わせて行う。(2.3、S5、§8)
- [ ] (2026-12-31) 実際の rcssserver を使うテストを CI で動かす。今の CI のテストは、テストの中の偽のサーバを使う。実際の試合は、手元だけで確かめている。(6.3、§8)
- [ ] (2026-12-31) `AbstractClient::setCompressionLevel()` (`rcsc/common/abstract_client.cpp`) が、zlib の最大のレベルの 9 を受け付けない (`9 <= level` で拒む)。(§8)
- [ ] (2026-12-31) エラーの文にある関数の名前の誤りを直す。`rcsc/common/abstract_client.cpp` の `setCompressionLevel()` の中の `setIntervalMsec` (106 行) と、`rcsc/common/online_client.cpp` の `connectTo()` の `OnlineClinet` (153 行)。行番号は `a29e97a` のもの。(§8)
- [ ] (2026-12-31) 試合の終わりに、rcssserver のコマンドのログ (`.rcl`) に、いくつかのエージェントの `(bye)` が残らないことがある (UDP でも TCP でも起きる。4.3.2)。`(bye)` を送って終わったエージェントへ rcssserver がメッセージを送ると、rcssserver は、書き込みか読み込みの失敗 (UDP では `ECONNREFUSED`) を見て、届いていた `(bye)` を読まずに接続を閉じるためである。rcssserver は、接続が閉じたことを `(bye)` と同じに扱うので、試合には影響しない。対処の候補は、rcssserver で、届いていたコマンドを読んでから閉じること (rcssserver の Issue にする) と、librcsc の TCP で、`(bye)` の後に送信の側だけを閉じ、短い上限の間、読み捨ててから閉じること。(D6、§8)
- [ ] (2026-12-31) zlib なしでビルドすると、`rcsc/gz` の `gzcompressor.cpp` と `gzfstream.cpp` で、使われない引数の警告 (`-Wunused-parameter`) が出る (LIB-06 で確かめたときは 9 件)。CI には、zlib なしでビルドする組がない。(2.6、§8)
- [ ] (2026-12-31) 待機を `select()` と説明するヘッダのコメントを直す。この計画の Phase 2 で `poll()` に替えるときに直すのは、`rcsc/common/online_client.h` だけである。残るのは、`rcsc/common/abstract_client.h` (60 行・110 行・150 行)、`rcsc/common/soccer_agent.h` (167 行)、`rcsc/coach/coach_agent.h` (301 行)、`rcsc/coach/coach_config.h` (64 行)、`rcsc/trainer/trainer_agent.h` (292 行)、`rcsc/trainer/trainer_config.h` (59 行)。行番号は `a29e97a` のもの。(4.2.1、§8)
- [ ] (2026-12-31) UDP で、0〜65535 の範囲の外のポートを、失敗にする。今の `UDPSocket` のコンストラクタは 16 ビットに切り詰めるので、`--port 70000` と書くと、何も知らせずに 4464 番へ送る。TCP では、この計画の Phase 3 から失敗になる。エージェントのほかに、`DebugClient` と `CoachDebugClient` の動作も変わる。(S4、S15、§8)

## 所有を受け取る API の `std::unique_ptr` への移行 (計画書なし)

- [ ] (2027-01-01) 生ポインタで所有を受け取る古い形 (`[[deprecated]]` を付けた 18 個。`PlayerAgent` の 8、`ActionEffector` の 1、`CoachAgent` の 2、CLang の 7) を消す。helios-base と helios が `std::unique_ptr` の形に移った後に行う。消すと、`setIntention( nullptr )` は `std::unique_ptr` の形を呼ぶようになるので、`rcsc/player/player_agent.h` の `setIntention()` のコメントと、古い形のテスト (`testDeprecated` で始まるもの) も直す。
- [ ] (2027-01-01) `ArmAction`・`NeckAction`・`ViewAction`・`FocusAction` の、`[[deprecated]]` を付けた `clone()` を消し、`copy()` を純粋仮想にする。helios-base と helios の派生クラスが `copy()` に移った後に行う。それまでは、どちらも持たない派生クラスがコンパイルエラーにならず、呼ぶと終わらない再帰になる。
- [ ] (2027-01-01) `ArmAction`・`NeckAction`・`ViewAction`・`FocusAction` の複製の関数の名前を、`copy()` から `clone()` に戻す。`std::unique_ptr` を返す `clone()` を足し、`copy()` を deprecated にする。`copy()` は、生ポインタを返す今の `clone()` と並べて置くための名前である。戻すと、スマートポインタを返す `PlayerPredicate::clone()` (`rcsc/player/player_predicate.h`) と名前が揃う。上の項目で生ポインタの `clone()` を消した後に行う。生ポインタの `clone()` が残っている派生クラスは、戻り値の型が合わずコンパイルできなくなるので、利用側に残っていないことを確かめてから行う。
- [ ] (2027-01-01) `CoachInterceptPredictor::predictReachStep()` (`rcsc/coach/coach_intercept_predictor.cpp` の 152 行) の範囲外の読み出しを直す。選手がボールの進む線の近くにいると、`predictMinStep()` が負の値を返し、`M_ball_cache[-1]` などを読む。UndefinedBehaviorSanitizer を付けた `run_test_coach_world_state` で見つけた。`clone()` を deprecated にした変更とは関係なく、前からある。行番号は `7e91acd` のもの。

## 選手の照合の分離と差し替え (`docs/plan/2027-01-01-00_player-matcher.md`)

行番号は `2dce2f7` のもの。

- [ ] (2027-01-02) 見た情報と聞いた情報を、意思決定の直前にまとめて選手の記憶に反映し、メッセージの届く順序に結果が左右されないようにする。今は、視覚の照合を see が届いた直後 (`WorldModel::updateAfterSee()`) に、聴覚の照合を意思決定の直前 (`updateJustBeforeDecision()`) に行う。今の rcssserver は、hear をサイクルの始めに送るが、これは今の仕様にすぎず、非同期に届くようになる可能性がある。UDP では、届く順序も保証されない。視覚の照合も意思決定の直前に移し、照合のアルゴリズムの工夫 (下の、見えた選手と聞いた選手を合わせた照合など) と合わせて、別の計画で行う。(§8)
  - (2027-01-02) 視覚の照合を移すだけの試作では、今の到着順 (hear が先、see が後) の試合の記録で、結果が今と完全に一致した。追加したのは約 110 行である。
  - (2027-01-02) 合わせて決めること: (1) 通常のモードでは、see が届くとすぐに意思決定を始めるので、その後に届いた hear は使われず、次のサイクルには古い情報として無視される。(2) `PlayerAgent::Impl::updateCurrentTime()` は、遅れて届いた前のサイクルのメッセージで、時刻を前に戻す。(3) see が届いてから意思決定までの間に選手のリストを読む利用者には、前の状態が見える。(4) 意思決定をしないサイクルや、リストを変えるほかの関数 (`update()`、`updateAfterFullstate()`、`setCard()`、`setOurPlayerType()`、`setTheirPlayerType()`、`updatePlayer()`) の前にも、まだ反映していない情報を反映する必要がある。
- [ ] (2027-01-02) 選手の状態を、意思決定の直前に 1 サイクルに 1 回、前の状態から作り直す形にする。上の、見た情報と聞いた情報をまとめて反映する仕組みの土台とし、同じ計画で行う。今の `WorldModel` は、`PlayerObject` を `std::list` に持ち続け、メッセージが届くたびに書き換える。リストの要素へのポインタを、`M_kickable_opponent`、`M_all_players`、`M_our_players_array`、`InterceptTable` などが持つので、要素はコピーできず、`splice()` でつなぎ替えている。前の状態から、1 サイクル進める、見た情報を反映する、聞いた情報を反映する、ポインタの表などを作る、の順に新しい状態を作り、できた状態は次に作り直すまで変えないようにする。(D11)
  - (2027-01-02) 選手を 1 本の `std::vector< PlayerObject >` に持ち、所属は `side()` だけで表すことも、合わせて行う。今は所属を、`side()` と、味方・敵・所属不明の 3 つのリストの両方で表すので、所属がわかるたびにリストの間で移す必要があり、同じループを 3 回ずつ書いている (`updatePlayersCollision()` など)。
  - (2027-01-02) この形にすると起きなくなる不具合: 消えた選手へのポインタを次のサイクルに読むこと (B4、B8)。所属を 1 か所で表せば、敵のゴールキーパーが所属不明のリストに残ること (B5) も起きなくなる。
  - (2027-01-02) 簡単にならないところ: 前の値を引き継ぐ処理 (`PlayerObject::updateBySee()` など) は残る。位置の差から速度を求めるところや、背番号とタックルのカウントに、前の値が要る。新しい選手は、前の選手をコピーして、観測で上書きして作る。
  - (2027-01-02) 前例と効率: コーチの `CoachWorldState` は、前の状態の選手をコピーして更新する形になっている。プレイヤーでも、`WorldState` が毎サイクル全選手をコピーしている。`PlayerObject` は 288 バイトで、25 人分で約 7 KB である。かかる時間は測っていない。
  - (2027-01-02) 合わせて決めること: (1) 意思決定の後に届いた see は、ためておき、次に状態を作るときに、1 サイクル進める前に反映する。(2) 選手のポインタが有効な期間を決めて、コメントに書く。helios の `DefenseSystem::get_blocker2022()` と `get_blocker2023()` は、ポインタを同じサイクルの間 static 変数に持つ。(3) 同じ選手の `id()` は引き継ぐ。`WorldState` が、蹴れる選手を `id()` で探す。(4) `teammateObjects()`、`opponentObjects()`、`unknownPlayerObjects()` の戻り値の型が変わる。helios-base と helios の `develop` では使っていない。helios の作業中のブランチ `feature/player-belief` では、`belief_input_builder.cpp` の 3 か所の範囲 for で使う。リストを 1 本にすると、所属ごとの一覧を別に作る必要がある。
- [ ] (2027-01-02) 選手の照合と位置の更新で、喋った本人の位置を強く信頼する。今は、味方の位置を誰が話したかを区別しない。位置を話した選手の番号は `AudioMemory::Player` の `sender_` にあるので、`PlayerObject` に、最後に聞いた位置が本人の報告かどうかを覚えさせれば区別できる。照合で使う位置を選ぶところ (`PlayerMatcherDefault::movable_distance()`) と、聞いた位置で `pos()` を置き換える条件 (`PlayerObject::updateByHear()`) の両方を見直す。今の照合は、所属不明に見えた選手と記憶の味方を比べるときだけ、見た位置と聞いた位置が同じ古さなら聞いた位置を使う。この条件も、そのときに見直す。(2.3 の Q1)
  - (2027-01-02) helios-base の 10 試合の記録で測った位置の誤差の平均: 本人の報告 0.36 m、ほかの味方の報告 0.69 m、敵の報告 0.73 m。距離によらずほぼ一定である。見た味方の位置は、10 m 未満 0.21 m、10〜20 m 0.40 m、20〜30 m 0.63 m、30〜40 m 0.88 m、40 m 以上 1.40 m。本人の報告は、10 m より遠い味方では、見た位置と同じか、より正確である。10 m より近い味方では、見た位置のほうが正確である。helios の 3 試合でも、ほぼ同じ値だった。
  - (2027-01-02) 照合で同じ古さのときに本人の報告だけを使う形にしても、効果は小さい。背番号の示す位置が 5 m 以上ずれる味方は 1.3 % 減る (helios-base の 10 試合)。本人かどうかを区別せずに、記憶の味方との比較をすべて `<=` にすると 3.8 % 減る。したがって、位置の正確さだけでは、照合への効果を説明できない。位置の更新への効果は、まだ測っていない。
- [ ] (2027-01-02) 見えた選手と聞いた選手を合わせて照合する。背番号の見えない選手の番号を、同じサイクルに聞いた位置から決められる。今は、見えた選手を先に照合し、聞いた情報は後から当てはめる。
  - (2027-01-02) 試合の記録で、所属だけが見えた選手の番号を誤る割合は、試作した照合では、helios-base の 4 試合で 4.98 % から 3.82 %、helios の 3 試合で 3.48 % から 1.97 % に減った。聴覚の照合を視覚の照合より先に行うだけでも、4.11 % と 2.17 % に減る。
- [ ] (2027-01-02) 照合の距離の上限を 10〜20 m に下げるかどうかを、試合で測って決める。今の上限は 100 m で、試合の記録では一度も効いていない。1.2.1 までは 10 m の意味だった。(2.3 の Q3)
  - (2027-01-02) helios-base の 10 試合の記録で 10 m にすると、誤った組は 16 % 減るが、同じ選手の重複が 74 % 増える。20 m では、3 % 減り、6 % 増える。helios の記録では、増減の様子が違うので、両方で測る。
- [ ] (2027-01-02) 背番号の見えた選手を、所属不明の記憶の選手と比べるときも、背番号の食い違いを確かめる。今は、同じ所属の記憶の選手と比べるときだけ確かめる。標準の位置推定では、所属不明の選手が背番号を持つことはないので、試合の結果は変わらず、規則が単純になる。(2.3 の Q4)
- [ ] (2027-01-02) 聴覚で新しく作った敵のゴールキーパーが、同じサイクルに聞いた、約 61 m 先までの別の敵に置き換わることを直す。聴覚の照合 (`rcsc/player/player_matcher_default.cpp` の `find_nearest_to_heard()`) の距離の上限は `distFromSelf()` に比例し、新しく作った選手の `distFromSelf()` は 1000 なので、上限が 61.2 m になる。ゴールキーパーの背番号がわからないときだけ起きる。調べた試合の記録では、起きていない。
- [ ] (2027-01-02) 敵のゴールキーパーを、先に背番号で聞き、後でゴールキーパーとして聞くと、同じ背番号の敵が 2 人になることを直す。聴覚の照合 (`rcsc/player/player_matcher_default.cpp` の `find_heard_player()` と `find_nearest_to_heard()`) は、ゴールキーパーの印のある敵、背番号のない敵、所属不明の選手だけを探し、ゴールキーパーの背番号を持つ敵を探さない。
- [ ] (2027-01-02) `WorldModel::updateGoalieByHear()` が、複数の報告の体の向きを、角度の数値のまま平均することを直す (`rcsc/player/world_model.cpp`)。170 度と -170 度の平均が、180 度ではなく 0 度になる。調べた試合の記録では、1 サイクルに 2 つの報告が届いたことはない。
- [ ] (2027-01-01) 人数の制限 (`WorldModel::removeOverflowPlayers()`) の、消す選手の選び方を見直す。いま見えた背番号のない選手より、見えていない背番号のある選手を残す。(§8)
- [x] (2027-01-02) 選手のタイプが `PlayerTypeSet` に登録されていないと、行動を決めるときに異常終了することを直す。`updatePlayerType()` が `playerTypePtr()` を null にし、`updateTheirDefenseLine()` (`rcsc/player/world_model.cpp` の 4598 行)、`updatePlayersCollision()` (1061〜1091 行)、`estimateMaybeKickableTeammate()` (4209 行)、`updateLastKicker()` (5139 行) が、null を確かめずに読む。捕球の予測 (`rcsc/player/intercept_simulator_player.cpp` の 205 行) は、確かめている。サーバの `player_type` のメッセージが届かなかったタイプが使われると起きる。`AbstractPlayerObject::setPlayerType()` で、登録のないタイプの代わりに既定のタイプを設定すれば、まとめて直せる。視覚の照合だけは、この計画の Phase 2 で直した。(4.2.2 の B3)
  - (2027-01-02) この計画の Phase 2 で、上に書いた方法で直した。(D14、4.2.2 の B9)
- [ ] (2027-01-02) `WorldModel::estimateUnknownPlayerUnum()` (`rcsc/player/world_model.cpp`) が、聞いた敵のゴールキーパーに残りの背番号を付けるときに、`goalie()` を false に戻すことを直す。ゴールキーパーかどうかを、`unum == M_their_goalie_unum` だけで決めるためである。次のサイクルにまたゴールキーパーとして聞くと、同じ場所に 2 人目の敵ができる。ゴールキーパーの背番号がわからず、味方 10 人が記憶にいて、ほかの敵 10 人の背番号がわかり、ゴールラインの近くに別の選手もいるときだけ起きる。(4.2.2 の B5、D14、§8)
  - (2027-01-02) 試合の記録 (6 試合、74,125 回の決定) で、背番号のないゴールキーパーと、背番号のある別の敵が、1.5 m 以内にいたのは 11 回だった。B5 の修正の前後で変わらない。
  - (2027-01-02) 直し方を 2 つ試した。どちらも、聞いたゴールキーパーだけでなく、位置から推定したゴールキーパー (`estimateTheirGoalie()`) の扱いも変えるので、不具合の修正では済まない。ゴールキーパーの推定の全体を見直すときに、合わせて直す。
    - 印を残して背番号を付ける: `getTheirGoalie()` の結果が、27 % の決定で変わる。ほとんどは、背番号のない敵が、正しい 1 番になる改善である。ただし、1 つの試合で、179 回の決定で 5 番をゴールキーパーと誤った。推定した背番号は `M_their_goalie_unum` に入るので、本当のゴールキーパーを見るまで、誤りが残る。
    - ゴールキーパーの印がある選手には、背番号を付けない: `getTheirGoalie()` の結果が、2.0 % の決定で変わる。ゴールキーパーから 1.5 m 以内に別の敵がいる回数は、164 回から 285 回に増える。
- [x] (2027-01-02) 初めて見えた選手の速度が見えたとき、`PlayerObject::seenVel()` と `seenVelCount()` にも入れるかどうかを決める。見えた選手から作るコンストラクタ (`rcsc/player/player_object.cpp` の 72 行) は、`vel()` と `velCount()` だけを設定し、`seenVel()` は (0, 0)、`seenVelCount()` は 1000 のままになる。次に速度が見えるか、位置の差から速度を求めるまで、この値が残る。(4.2.2 の B7)
  - (2027-01-02) 入れることにし、この計画の Phase 2 で直した。(D14、4.2.2 の B10)
- [ ] (2027-01-02) 捕球の予測で、古い `seenVel()` を使わないようにするかどうかを、試合で測って決める。選手が見えても、速度が見えず、位置の差からも求められないと、`vel()` は (0, 0)、`velCount()` は 1000 になる。このとき `get_vel()` (`rcsc/player/intercept_simulator_player.cpp` の 71 行) は、何サイクル前のものでも `seenVel()` を使う。helios-base と helios にも、同じ式で速度を選ぶ所がある (helios-base の `strict_check_pass_generator.cpp` の 107 行、helios の `generator_pass2026.cpp` の 96 行など)。(4.2.2 の B10、§8)
  - (2027-01-02) 試合の記録 (6 試合、74,125 回の決定) では、B10 の修正の前に、`velCount()` が 1000 の選手が延べ 483,572 人いた。そのうち 290,300 人は、前に見た速度を持ち、180,379 人の速度は 21 サイクル以上前のものだった。B10 の修正で、初めて見えたときの速度だけを持つ選手が加わり、290,300 人は 294,662 人になる。
- [ ] (2027-01-02) 位置推定 (`Localization`) を、`server_param` を受け取った後に作る。`LocalizationDefault` は、作るときに `ObjectTable::createLandmarkMap()` (`rcsc/player/object_table.cpp` の 72 行) で `ServerParam::goalHalfWidth()` を読み、ゴールポストの 4 本の旗の座標を決める。今は、サーバへ接続する前の `PlayerAgent::initImpl()` (`rcsc/player/player_agent.cpp` の 852・853 行) で作るので、サーバが `goal_width` を変えても、既定値の 14.02 のままになる。フィールドとペナルティエリアの大きさは librcsc の中の定数なので、影響するのは `goal_width` だけである。(2.5、§8)
  - (2027-01-02) 利用者は、`handleServerParam()` の中で `setLocalization()` を呼べばよい。`handleServerParam()` は `server_param` を読み込んだ直後に呼ばれるので、今のままでも動く。このことは、この計画の Phase 5 で、`WorldModel::setLocalization()` のコメントに書いた。
  - (2027-01-02) 既定の `LocalizationDefault` は、`PlayerAgent::Impl::analyzeServerParam()` で、`handleServerParam()` を呼ぶ前 (2088 行の前) に作る。ただし、`server_param` は init の返事の後に届き、`WorldModel::init()` (`rcsc/player/world_model.cpp` の 399 行) は、位置推定が null だと失敗する。移すだけでは接続できなくなるので、この確かめも直す。利用者が `initImpl()` で設定したものを、既定で上書きしないようにもする。
  - (2027-01-02) helios の `LocalizationPFilter` も、`ObjectTable` をメンバに持つので、同じ影響を受ける。
