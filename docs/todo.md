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
- [ ] (2026-12-16) 公開のマクロ (`PLAYMODE_STRINGS`、`BALL_STATUS_STRINGS`、`SAY_CHARACTERS`、`CLANG_TYPE_NAMES`) を constexpr の配列にする。利用側が使うため、利用側と合わせて行う。(S10、§8)
- [ ] (2026-12-18) Delaunay の内部構造 (`rcsc/geom/delaunay_triangulation_core.h`・`.cpp` の `Edge`・`Triangle`・四分木) の、生ポインタで持つ所有。互いに指し合うグラフ構造で、速さにも関わる。C++20 への移行の Phase 4 で見送った。(D15、4.4.2)
- [ ] (2026-12-19) doxygen の警告のうち、説明のないもの (`is not documented`) の 2176 件。`ServerParam`・`rcg::ServerParamT` のメンバが多い。文書のコメントを書く作業で、`WARN_IF_UNDOCUMENTED` などの設定とあわせて考える。(4.6.2、§8)
  - (2026-12-23) `docs/plan/2026-12-21-00_maintenance.md` の Phase 5 の後は 1323 件 (simdjson を除き、古いファイルを消した後)。
  - (2026-12-28) `develop` の `55d8094` では 1401 件 (Doxygen 1.9.8)。(`docs/plan/2026-12-28-00_maintenance.md` 2.6)

## Issue #135〜#137 と todo の項目への対応 (`docs/plan/2026-12-21-00_maintenance.md`)

- [ ] (2026-12-21) `PlayerAgent` の、生ポインタで所有を受け取る API (`setArmAction()`、`setNeckAction()`、`setViewAction()`、`setFocusAction()`、`addSayMessage()`、`setIntention()`、`addSayMessageParser()`、`addFreeformMessageParser()`)。helios-base と helios で `new` を伴う呼び出しが 900 か所を超え、古い形に `[[deprecated]]` を付けると、利用側のビルドが警告で埋まるため見送った。所有を移す形 (`std::unique_ptr` で受ける形など) を足すときは、古い形を残すかを含めて、利用側と合わせて決める。(S6、§2.4、§8)
- [x] (2026-12-21) 述語と評価関数の、生ポインタの形の API (`WorldModel::getPlayers( const PlayerPredicate * )` など) を消す。この計画の Phase 3 で `[[deprecated]]` を付ける。helios-base と helios が追従した後に消す。(S7、§8)
  - (2026-12-22) 評価関数の生ポインタの形は、Phase 3 で `AbstractPlayerObject::get_minimum_evaluation()`・`get_maximum_evaluation()` を消し (D6)、`PlayerEvaluatorComparator` は下の `PlayerEvaluator` の項目に含めた。残るのは述語の生ポインタの形 (`WorldModel::getPlayers()`・`countPlayer()`、`AndPlayerPredicate`・`OrPlayerPredicate`・`NotPlayerPredicate` のコンストラクタ) である。下の項目と一緒に行う。
  - (2026-12-28) `docs/plan/2026-12-28-00_maintenance.md` の Phase 4 で対応する。
  - (2026-12-29) `docs/plan/2026-12-28-00_maintenance.md` の Phase 4 で消した。ユーザの決定で、`std::shared_ptr` で受け取る形も消し、述語は参照だけで渡すようにした。ポインタがほかの形でも受け付けられないことを、`run_test_player_predicate` の `static_assert` で確かめる。(D11、4.4.2)
- [x] (2026-12-22) `rcsc/player/player_evaluator.h` (`PlayerEvaluator`、派生クラス 6 つ、`PlayerEvaluatorComparator`) を消す。名前から用途がわかりにくく、使い勝手も悪いため使われていない。この計画の Phase 3 で `[[deprecated]]` を付けた。helios-base と helios の `body_clear_ball2009.cpp` が使い、ほかに `player_evaluator.h` を読み込むだけのファイルが helios-base に 1 個、helios に 6 個ある。それらの追従 (https://github.com/helios-base/helios-base/issues/51 、https://github.com/helios-base/helios/issues/856 ) の後、上の述語の生ポインタの形と一緒に消す。インストールするヘッダの一覧 (`rcsc/player/CMakeLists.txt`・`Makefile.am`) からも外す。(D7、4.3.2、§8)
  - (2026-12-26) helios の追従 (https://github.com/helios-base/helios/issues/856 ) は済んだ。helios-base の追従 (https://github.com/helios-base/helios-base/issues/51 ) が残っている。
  - (2026-12-28) helios-base の追従も済んだ (2026-12-26 に閉じた)。`docs/plan/2026-12-28-00_maintenance.md` の Phase 4 で対応する。
  - (2026-12-29) `docs/plan/2026-12-28-00_maintenance.md` の Phase 4 で、ファイルを消し、インストールするヘッダの一覧から外した。(4.4.2)
- [ ] (2026-12-21) `rcsc/net` を boost::asio に置き換える。置き換えるときは、`OnlineClient` が送り先 (`boost::asio::ip::udp::endpoint`) を持ち、`send_to()`・`receive_from()` で送受信する。初期化のポートからのデータグラムでは送り先を替えない決まり (S2) を保つ。今の `UDPSocket` の、受け取るたびに送り先を送り元で上書きする `readDatagram( buf, len )` と、その送り先へ送る `writeDatagram( data, len )` はなくす。(D5、S2、4.1.2、§8)
  - (2026-12-21) この計画の Phase 1 では、`rcsc/net` の公開 API を変えないため、`OnlineClient` が送り先を持つ形にし、`UDPSocket` の送り先 (`M_peer_address`) は初期化の送り先のまま残した。送り先を 2 か所で持つように見えるが、asio のソケットは接続しなければ相手を持たないため、置き換えれば解消する。受け取るたびに `HostAddress` (pimpl) を確保することもなくなる。
  - (2026-12-21) 参考: rcssserver (develop `9029fb5`) の `src/client.cpp` (rcssclient) は asio で、ソケットを接続せず、送り先の endpoint をクライアントが持つ。ただし、送り元が初期化のポートでも送り先を替える。
- [ ] (2026-12-23) 選手の照合 (見えた選手を記憶の選手に対応付ける処理) を `WorldModel` から分ける。`WorldModel::localizePlayers()`・`checkTeamPlayer()`・`checkUnknownPlayer()` は約 950 行の一続きの処理で、入力と出力がはっきりしているため、分ければ `WorldModel` を組み立てずにテストでき、位置推定 (`Localization`) と同じく差し替えられる。分けるときは、今の実装を挙動を変えずに切り出してテストを足し、照合の後の処理 (幽霊の確認、衝突、聴覚での更新) との境界を決める。ビルドに入っていない `rcsc/player/player_object_updater.*` (2012 年の、照合のアルゴリズムが違う試作) と、`localizePlayers()` の先頭の、それに切り替える `#if 0` の分岐の扱いも、そのときに決める。(D10、§8)
- [x] (2026-12-23) doxygen の設定に関わる 2 件の警告。出力の言語 (`OUTPUT_LANGUAGE = Japanese`) の翻訳が古いこと (Doxygen 1.9.8) と、`vector_2d.h` を読み込む図のノードの数が上限 (`DOT_GRAPH_MAX_NODES = 50`) を超えること。言語を英語にするか、上限を上げるかを決める。(D13、4.5.2)
  - (2026-12-28) 出力の言語を英語にし、上限を 100 にする (`vector_2d.h` の図は 65 個のノード)。`docs/plan/2026-12-28-00_maintenance.md` の Phase 3 で対応する。(S12、2.6)
  - (2026-12-29) `docs/plan/2026-12-28-00_maintenance.md` の Phase 3 で対応した。2 件の警告は出なくなった。(4.3.2)
- [x] (2026-12-21) Clang で librcsc をビルドし、Phase 2 の変更が効くことを確かめる。`-fmacro-prefix-map` の 2 つの対応の順 (古い Clang は長い接頭辞を、新しい Clang は後の対応を使うはず)、`parser_simdjson.cpp` の `#pragma GCC visibility` と `simdjson.cpp` の `-fvisibility=hidden` を、`test/check_library_contents.sh` で確かめる。Clang は手元にも CI にもなく、確かめていない。CI に Clang の job を足すことも考える。(4.2.2)
  - (2026-12-28) Clang 18.1.3 (Ubuntu 24.04) で CMake のビルドを確かめ、`test/check_library_contents.sh` が通った。Clang 17 以前は確かめていない。Clang の警告が 18 か所あった (ユニットテストの 1 か所を含む)。`docs/plan/2026-12-28-00_maintenance.md` の Phase 3 で、警告を直し、CI に Clang の組を足す。(S10、S11、2.5)
  - (2026-12-29) `docs/plan/2026-12-28-00_maintenance.md` の Phase 3 で、警告を直し、CI に Clang の組 (`ubuntu-24.04` の CMake) を足した。`check_library_contents.sh` は CI でも Clang のビルドに対して動く。(4.3.2)

## ヒートマップの形式の読み書きと、Logger・DebugClient からの書き出し (`docs/plan/2026-12-26-00_heatmap.md`)

- [ ] (2026-12-26) `CoachDebugClient` (`rcsc/coach/coach_debug_client.*`) からのヒートマップの書き出し。`DebugClient` とは別の実装で、Issue #148 に含まれないため見送った。メッセージでは、コーチの背番号を 12 とし、`(debug-heatmap 1234,0 (l 12) <本体>)` と書く (D6、F2)。コーチも `Logger::addHeatmap()` は使える。(§8)
- [ ] (2026-12-26) ヒートマップのセルに、除外の理由などの文字列を付けること。ヒートマップで渡すのは数値と番号だけにし、文字列は `Logger::addMessage()` で書くか、番号で `addText()` の行を引くことにして見送った。(§8)

## Issue #158・#161 と todo の項目への対応 (`docs/plan/2026-12-28-00_maintenance.md`)

- [ ] (2026-12-28) `MAX_PROTOCOL_VERSION` (`rcsc/version.h.in`) を 19.0 から 20.0 に上げる。SOVERSION の 20 と合っておらず、19.0 が誤りである。エージェントの初期化で、要求するプロトコルの版の上限を確かめることだけに使う。今の rcssserver (19.0.0 と、20 のリリース前の develop `9029fb5`・master) は、クライアントのプロトコルの版を 19 までしか登録しておらず、版 20 では接続できないため、rcssserver の用意ができてから上げる。上げるときは、コメントに SOVERSION と同じ版にすることを書き、`run_test_coach_agent` に、版 20 で `(version 20)` を付けた初期化のコマンドを送ることと、上限を超える版 (20.1) で初期化に失敗することを確かめるテストを足し、rcssserver に版 20 で接続して確かめる。(D6、D8、S14、§2.7)
