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

- [x] (2026-12-21) `PlayerAgent` の、生ポインタで所有を受け取る API (`setArmAction()`、`setNeckAction()`、`setViewAction()`、`setFocusAction()`、`addSayMessage()`、`setIntention()`、`addSayMessageParser()`、`addFreeformMessageParser()`)。helios-base と helios で `new` を伴う呼び出しが 900 か所を超え、古い形に `[[deprecated]]` を付けると、利用側のビルドが警告で埋まるため見送った。所有を移す形 (`std::unique_ptr` で受ける形など) を足すときは、古い形を残すかを含めて、利用側と合わせて決める。(S6、§2.4、§8)
  - (2027-01-01) 計画書を作らずに対応した。`std::unique_ptr` で受ける形を足し、古い形に `[[deprecated]]` を付けた。`ActionEffector`、`CoachAgent`、CLang の同じ種類の API も合わせて変えた。残した作業は「所有を受け取る API の `std::unique_ptr` への移行」に書く。
- [ ] (2026-12-23) 選手の照合 (見えた選手を記憶の選手に対応付ける処理) を `WorldModel` から分ける。`WorldModel::localizePlayers()`・`checkTeamPlayer()`・`checkUnknownPlayer()` は約 950 行の一続きの処理で、入力と出力がはっきりしているため、分ければ `WorldModel` を組み立てずにテストでき、位置推定 (`Localization`) と同じく差し替えられる。分けるときは、今の実装を挙動を変えずに切り出してテストを足し、照合の後の処理 (幽霊の確認、衝突、聴覚での更新) との境界を決める。ビルドに入っていない `rcsc/player/player_object_updater.*` (2012 年の、照合のアルゴリズムが違う試作) と、`localizePlayers()` の先頭の、それに切り替える `#if 0` の分岐の扱いも、そのときに決める。(D10、§8)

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
- [x] (2027-01-01) `ArmAction`・`NeckAction`・`ViewAction`・`FocusAction` の `clone()` の戻り値を `std::unique_ptr` にする。仮想関数の戻り値の型は派生クラスと一緒にしか変えられず、変えると helios-base と helios の派生クラスがすべてコンパイルできなくなるため、見送った。利用側と合わせて行う。それまでは、`std::unique_ptr< NeckAction >( neck->clone() )` のように包んで渡す。
  - (2027-01-01) 計画書を作らずに、別の形で対応した。`clone()` の戻り値を変えると、librcsc の利用者の派生クラスがコンパイルできなくなるので、`clone()` は生ポインタのまま残して `[[deprecated]]` を付け、`std::unique_ptr` を返す仮想関数 `copy()` を足した。既定の実装は互いを呼ぶので、`clone()` だけを持つ派生クラスもそのまま動く。
- [ ] (2027-01-01) `ArmAction`・`NeckAction`・`ViewAction`・`FocusAction` の、`[[deprecated]]` を付けた `clone()` を消し、`copy()` を純粋仮想にする。helios-base と helios の派生クラスが `copy()` に移った後に行う。それまでは、どちらも持たない派生クラスがコンパイルエラーにならず、呼ぶと終わらない再帰になる。
- [ ] (2027-01-01) `ArmAction`・`NeckAction`・`ViewAction`・`FocusAction` の複製の関数の名前を、`copy()` から `clone()` に戻す。`std::unique_ptr` を返す `clone()` を足し、`copy()` を deprecated にする。`copy()` は、生ポインタを返す今の `clone()` と並べて置くための名前である。戻すと、スマートポインタを返す `PlayerPredicate::clone()` (`rcsc/player/player_predicate.h`) と名前が揃う。上の項目で生ポインタの `clone()` を消した後に行う。生ポインタの `clone()` が残っている派生クラスは、戻り値の型が合わずコンパイルできなくなるので、利用側に残っていないことを確かめてから行う。
- [ ] (2027-01-01) `CoachInterceptPredictor::predictReachStep()` (`rcsc/coach/coach_intercept_predictor.cpp` の 152 行) の範囲外の読み出しを直す。選手がボールの進む線の近くにいると、`predictMinStep()` が負の値を返し、`M_ball_cache[-1]` などを読む。UndefinedBehaviorSanitizer を付けた `run_test_coach_world_state` で見つけた。上の変更とは関係なく、前からある。行番号は `7e91acd` のもの。
