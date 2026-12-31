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
  - (2026-12-30) `docs/plan/2026-12-30-00_net-asio.md` で、Boost.Asio を使い始める。使うのは `rcsc/common/client_transport_asio.cpp` の 1 ファイルだけにし、インストールしない内部のインターフェース (`ClientTransport`) の後ろに閉じ込めて、標準のネットワーク機能に置き換えられるようにしておく。Boost を使わないようにするには、このファイルの置き換え (下の「rcsc/net の boost::asio への置き換えと TCP 接続」の節の項目) も要る。(S3)
  - (2026-12-31) `librcsc.so` は、ヘッダだけの Boost の記号を公開している (GCC の Release で 458。property_tree と Spirit などのものと、Boost.Asio が使う Boost.System と Boost.Exception のもの)。Boost.Asio の記号は、`docs/plan/2026-12-30-00_net-asio.md` の Phase 3 で隠した。同じプロセスで、別の版の Boost の同じ名前の記号は 1 つにまとめられるので、Boost を自分でも使うプログラムは、librcsc と同じ版の Boost でビルドする必要がある。Boost を使わなくなれば、この制約もなくなる。(D12、D13、4.3.2)
- [ ] (2026-12-16) 公開のマクロ (`PLAYMODE_STRINGS`、`BALL_STATUS_STRINGS`、`SAY_CHARACTERS`、`CLANG_TYPE_NAMES`) を constexpr の配列にする。利用側が使うため、利用側と合わせて行う。(S10、§8)
- [ ] (2026-12-18) Delaunay の内部構造 (`rcsc/geom/delaunay_triangulation_core.h`・`.cpp` の `Edge`・`Triangle`・四分木) の、生ポインタで持つ所有。互いに指し合うグラフ構造で、速さにも関わる。C++20 への移行の Phase 4 で見送った。(D15、4.4.2)
- [ ] (2026-12-19) doxygen の警告のうち、説明のないもの (`is not documented`) の 2176 件。`ServerParam`・`rcg::ServerParamT` のメンバが多い。文書のコメントを書く作業で、`WARN_IF_UNDOCUMENTED` などの設定とあわせて考える。(4.6.2、§8)
  - (2026-12-23) `docs/plan/2026-12-21-00_maintenance.md` の Phase 5 の後は 1323 件 (simdjson を除き、古いファイルを消した後)。
  - (2026-12-28) `develop` の `55d8094` では 1401 件 (Doxygen 1.9.8)。(`docs/plan/2026-12-28-00_maintenance.md` 2.6)

## Issue #135〜#137 と todo の項目への対応 (`docs/plan/2026-12-21-00_maintenance.md`)

- [ ] (2026-12-21) `PlayerAgent` の、生ポインタで所有を受け取る API (`setArmAction()`、`setNeckAction()`、`setViewAction()`、`setFocusAction()`、`addSayMessage()`、`setIntention()`、`addSayMessageParser()`、`addFreeformMessageParser()`)。helios-base と helios で `new` を伴う呼び出しが 900 か所を超え、古い形に `[[deprecated]]` を付けると、利用側のビルドが警告で埋まるため見送った。所有を移す形 (`std::unique_ptr` で受ける形など) を足すときは、古い形を残すかを含めて、利用側と合わせて決める。(S6、§2.4、§8)
- [ ] (2026-12-21) `rcsc/net` を boost::asio に置き換える。置き換えるときは、`OnlineClient` が送り先 (`boost::asio::ip::udp::endpoint`) を持ち、`send_to()`・`receive_from()` で送受信する。初期化のポートからのデータグラムでは送り先を替えない決まり (S2) を保つ。今の `UDPSocket` の、受け取るたびに送り先を送り元で上書きする `readDatagram( buf, len )` と、その送り先へ送る `writeDatagram( data, len )` はなくす。(D5、S2、4.1.2、§8)
  - (2026-12-21) この計画の Phase 1 では、`rcsc/net` の公開 API を変えないため、`OnlineClient` が送り先を持つ形にし、`UDPSocket` の送り先 (`M_peer_address`) は初期化の送り先のまま残した。送り先を 2 か所で持つように見えるが、asio のソケットは接続しなければ相手を持たないため、置き換えれば解消する。受け取るたびに `HostAddress` (pimpl) を確保することもなくなる。
  - (2026-12-21) 参考: rcssserver (develop `9029fb5`) の `src/client.cpp` (rcssclient) は asio で、ソケットを接続せず、送り先の endpoint をクライアントが持つ。ただし、送り元が初期化のポートでも送り先を替える。
  - (2026-12-30) `docs/plan/2026-12-30-00_net-asio.md` の Phase 2〜6 で対応する。設計は、この項目の文と違う。送り先を持つのは `OnlineClient` ではなく、インストールしない内部のインターフェース `ClientTransport` の UDP の実装である。初期化のポートからのデータグラムでは送り先を替えない決まりは、その中で保つ。従来の `rcsc/net` は保険として変えずに残すので、2 引数の `readDatagram()`・`writeDatagram()` は、この計画ではなくさず、その計画書の節の項目に移した。チェックは、Phase 6 のコミットで入れる。(D4、S5、S7、§2.8)
  - (2026-12-31) `docs/plan/2026-12-30-00_net-asio.md` は Phase 4 で終え、`develop` に取り込まないことにした (タグ `net-asio-reference` で残す)。この項目は、その計画では対応しない。TCP の接続は、`develop` から作る新しい計画で、POSIX の実装だけで対応する。この項目の扱いは、その計画で見直す。(D22)
- [ ] (2026-12-23) 選手の照合 (見えた選手を記憶の選手に対応付ける処理) を `WorldModel` から分ける。`WorldModel::localizePlayers()`・`checkTeamPlayer()`・`checkUnknownPlayer()` は約 950 行の一続きの処理で、入力と出力がはっきりしているため、分ければ `WorldModel` を組み立てずにテストでき、位置推定 (`Localization`) と同じく差し替えられる。分けるときは、今の実装を挙動を変えずに切り出してテストを足し、照合の後の処理 (幽霊の確認、衝突、聴覚での更新) との境界を決める。ビルドに入っていない `rcsc/player/player_object_updater.*` (2012 年の、照合のアルゴリズムが違う試作) と、`localizePlayers()` の先頭の、それに切り替える `#if 0` の分岐の扱いも、そのときに決める。(D10、§8)

## ヒートマップの形式の読み書きと、Logger・DebugClient からの書き出し (`docs/plan/2026-12-26-00_heatmap.md`)

- [ ] (2026-12-26) `CoachDebugClient` (`rcsc/coach/coach_debug_client.*`) からのヒートマップの書き出し。`DebugClient` とは別の実装で、Issue #148 に含まれないため見送った。メッセージでは、コーチの背番号を 12 とし、`(debug-heatmap 1234,0 (l 12) <本体>)` と書く (D6、F2)。コーチも `Logger::addHeatmap()` は使える。(§8)
- [ ] (2026-12-26) ヒートマップのセルに、除外の理由などの文字列を付けること。ヒートマップで渡すのは数値と番号だけにし、文字列は `Logger::addMessage()` で書くか、番号で `addText()` の行を引くことにして見送った。(§8)

## Issue #158・#161 と todo の項目への対応 (`docs/plan/2026-12-28-00_maintenance.md`)

- [ ] (2026-12-28) `MAX_PROTOCOL_VERSION` (`rcsc/version.h.in`) を 19.0 から 20.0 に上げる。SOVERSION の 20 と合っておらず、19.0 が誤りである。エージェントの初期化で、要求するプロトコルの版の上限を確かめることだけに使う。今の rcssserver (19.0.0 と、20 のリリース前の develop `9029fb5`・master) は、クライアントのプロトコルの版を 19 までしか登録しておらず、版 20 では接続できないため、rcssserver の用意ができてから上げる。上げるときは、コメントに SOVERSION と同じ版にすることを書き、`run_test_coach_agent` に、版 20 で `(version 20)` を付けた初期化のコマンドを送ることと、上限を超える版 (20.1) で初期化に失敗することを確かめるテストを足し、rcssserver に版 20 で接続して確かめる。(D6、D8、S14、§2.7)

## rcsc/net の boost::asio への置き換えと TCP 接続 (`docs/plan/2026-12-30-00_net-asio.md`)

- [ ] (2026-12-30) 従来の `rcsc/net` と、UDP の実装を切り替える環境変数 `RCSC_NET_BACKEND` を、いつまで残すかを決める。消すときは、`rcsc/net` のソースと 4 つのヘッダのインストール、`rcsc/net` だけのための 10 個の `HAVE_` の確認 (`configure.ac`・`CMakeLists.txt`)、`ClientTransport` の従来の実装と切り替えの仕組みを、合わせて消す。テストの偽のサーバ (`UDPSocket` を使う) も書き直す。(D4、§8)
  - (2026-12-31) POSIX の実装 (従来の実装。値を `legacy` から `posix` に改める) を、保険ではなく、asio の実装と並ぶ正式な実装にした。TCP にも POSIX の実装を作り、`RCSC_NET_BACKEND` は UDP と TCP の両方の実装を選ぶので、切り替えの仕組みは残す。残る作業は `rcsc/net` の扱いで、消すときは、POSIX の UDP の実装 (`rcsc/common/client_transport_posix.cpp`) を、`UDPSocket` を使わずに、TCP の実装と同じく POSIX の呼び出しで書き直す。(D14、D16、S27、§8)
- [ ] (2026-12-30) `rcsc::UDPSocket` の 2 引数の `readDatagram( buf, len )` (受け取るたびに送り先を送り元で上書きする) と `writeDatagram( data, len )` (その送り先へ送る) をなくす。元の「`rcsc/net` を boost::asio に置き換える」の項目から移した。`rcsc/net` を保険として変えずに残すので、この計画では行わない。(D4、S5、§2.8)
- [ ] (2026-12-30) WebSocket での rcssserver への接続。rcssserver 20 は受け付けるが、今は扱わない。(D2、§8)
- [ ] (2026-12-30) Boost.Asio を、標準のネットワーク機能に置き換える。C++26 までは標準にネットワークの機能がなく、その先も asio と同じ API にはならない見込みである。置き換えるのが `rcsc/common/client_transport_asio.cpp` だけで済むようにしてある。(D1、S3、§2.5、§8)
  - (2026-12-31) 置き換えるときは、TCP の実装 (`PosixTCPTransport`、`AsioTCPTransport`) を、Boost を使わない 1 つのクラスにまとめ、実装ごとのソケットのクラス (`PosixStreamSocket`、`AsioStreamSocket`、新しい実装のもの) を渡す形を検討する。Phase 4 の組み替えでは、POSIX の実装の `open()` の中の順と例外の扱いが変わるので見送った。(D21、S32)
- [ ] (2026-12-30) IPv6 での接続。従来の実装も asio の実装も、IPv4 だけに対応する。(§8)
- [ ] (2026-12-30) シグナルハンドラから `OnlineClient::run()` を安全に終わらせる手段。helios-base と helios のシグナルハンドラは、ハンドラの中で `finalize()` と `std::exit()` を呼び、非同期シグナル安全でない。この計画は、asio の実装で今より悪くしないこと (S11) だけを行う。利用側のハンドラの修正と合わせて行う。(§2.7、S11、§8)
- [ ] (2026-12-30) 実際の rcssserver を使うテストを、CI で動かす。今は、実際の試合での確かめを手元だけで行う。(S25、§8)
- [ ] (2026-12-30) `AbstractClient::setCompressionLevel()` が、レベル 9 を受け付けない (`9 <= level` で拒む)。(§2.7、§8)
- [ ] (2026-12-30) `AbstractClient::setCompressionLevel()` のエラーの文で、関数の名前が `setIntervalMsec` になっている。(§2.7、§8)
- [ ] (2026-12-30) `OnlineClient::connectTo()` のエラーの文で、クラスの名前が `OnlineClinet` と綴られている。この計画では、移す行の文を変えない。(§2.7、§8)
- [ ] (2026-12-31) asio の実装で、エージェントの CPU 時間を減らす。同期モードの試合で、従来の実装より約 2% 多かった。データを待つたびに、待ちを登録し直す `epoll_ctl` が 1 回多く、時間切れのたびに、期限の後の `poll()` の `epoll_wait` が 1 回多い。調べる候補は、期限の後に見る回数を減らすこと、`async_wait()` の代わりに受信そのものを非同期にすること (asio は、受信の非同期の操作では、先に読んでみて、読めれば待ちを登録しない見込み。読み込みをハンドラの外で行う決まり (S2) との関係も考える) など。(D10、D13、4.3.2)
- [ ] (2026-12-31) エージェントの 1 行の出力が、同時に動くほかのエージェントの出力と混ざる。`std::cerr << a << b << std::endl` のように、1 行をいくつかの出力の操作に分けて書くので、出力を 1 つのファイルに集めると、行の途中にほかの行が入る (例: コーチの `rcsc/coach/coach_world_model.cpp` の 553 行の `new freeform allowed` の行)。helios-base の `test/run_game.sh` は、これで選手の `finished.` の行を数え損ね、最後まで進んだ試合を失敗とした。1 行を文字列に組み立ててから 1 回で書く形にする。`std::cerr <<` で始まる行は `rcsc/` に約 1000 あるので、まとめて直す方法を決めてから行う。`RCSC_NET_BACKEND` の通知は、Phase 3 で 1 回で書く形にした。(D13、4.3.2)
- [ ] (2026-12-31) サーバのメッセージのトークンを、幅を指定しない `sscanf()` の `%s`・`%[` で、固定の大きさのバッファに読む箇所がある。トークンがバッファより長いと、バッファが溢れる。`rcsc/common/player_type.cpp` の 499 行・516 行 (`name[32]`)、`rcsc/player/body_sensor.cpp` の 373 行 (`attentionto_target[8]`)、`rcsc/trainer/trainer_agent.cpp` の 766 行 (`buf[128]`)・826 行 (`sender[128]`)。rcssserver が送るトークンは、これらより短い。メッセージの長さと接続の方式 (UDP、TCP) には関わらず、この計画の前からある。Phase 4 の初めに、8192 バイトを超えるメッセージのために、固定の大きさのバッファに頼るパーサを調べて見つけた。幅を付ける (例: `%31s`)。(§3.3、4.4.2)
- [ ] (2026-12-31) zlib なしでビルドすると、`rcsc/gz` で、使われない引数の警告 (`-Wunused-parameter`) が 9 件出る。`gzcompressor.cpp` の 69 行・103 行 (`level`)、`gzfstream.cpp` の 122 行 (`path`)・123 行 (`mode`)・124 行 (`level`、`strategy`)・386 行 (`off`)・470 行 (`pos`)・471 行 (`mode`)。この計画の前からある。CI には、zlib なしでビルドする組がない。(D13、4.3.2)
- [ ] (2026-12-31) TCP で接続した試合で、rcssserver のコマンドのログ (`.rcl`) に、いくつかのエージェントの `(bye)` が残らないことがある。試合の終わりに、`(bye)` を送って接続を閉じたエージェントへ、rcssserver がメッセージを送って失敗すると、rcssserver の `TCPConnection::send()` は、届いていたコマンドを読まずに接続を閉じる。rcssserver は、接続が閉じたことを `(bye)` と同じに扱うので、試合には影響しない。対処の候補は、rcssserver で、書き込みに失敗したときに、届いていたコマンドを読んでから閉じること (rcssserver の Issue にする) と、librcsc で、`(bye)` の後に送信の側だけを閉じ、短い上限の間、読み捨ててから閉じること。この計画では、どちらも行わない。(D20、§3.3、4.4.2)
