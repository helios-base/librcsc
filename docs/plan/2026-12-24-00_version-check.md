# 利用側から librcsc の版を確かめる仕組み 計画

| 項目 | 内容 |
|---|---|
| 作成日 | 2026-12-24 |
| 最終更新日 | 2026-12-25 |
| 対象 | `develop` (`3ff0661`) |
| ブランチ | `feature/version-check`。`develop` の `3ff0661` から、ユーザが GitHub で作る |
| 計画 ID | LIB-03 |
| 計画 Issue | https://github.com/helios-base/librcsc/issues/145 |
| 関連 | 利用側: soccerwindow2、helios-base、helios (§2.3、§4.3)。利用側の追従 Issue (§4.3): soccerwindow2 https://github.com/helios-base/soccerwindow2/issues/134 、helios-base https://github.com/helios-base/helios-base/issues/52 、helios https://github.com/helios-base/helios/issues/858 。`docs/todo.md` (§2.4) |

## Phase と Issue

| Phase | 内容 | 実装の記録 | Issue |
|---|---|---|---|
| 1 | 版の番号の仕組み: `VERSION.txt`、ヘッダのマクロ、ビルドの設定 (§4.1、D1、D2、D4、D7、S1〜S5、S9、S11) | 4.1.2 (2026-12-25) | https://github.com/helios-base/librcsc/issues/146 |
| 2 | 版を上げる道具と CI の検査 (§4.2、D3、D5、D8、D9、S1、S6、S7、S8、S9、S11、S12)。版の書式の変更 (D9) を含む | 4.2.2 (2026-12-25) | https://github.com/helios-base/librcsc/issues/147 |

## 1. 目的と方針

- 利用側 (soccerwindow2、helios-base、helios など) が、ビルドのときに librcsc の版を機械的に確かめられるようにする。「ある取り込みの後の librcsc でなければビルドできない」ときに、わかりにくいコンパイルのエラーではなく、必要な版を示すメッセージで止められるようにする (D1)。
- 正式なリリースはしないので、版は日付にする (D2)。ライブラリを変える PR ごとに版を上げる (D3)。版は `VERSION.txt` ファイルの 1 か所に書き、ほかはすべてそこから作る (D4)。
- 版を確かめる主な手段は、インストールするヘッダ `rcsc/version.h` のマクロにする。CMake の `find_package()` の版の指定と、pkg-config の版も、同じ `VERSION.txt` から作る。
- 版を上げる作業は、日付を選んでリリースノートの見出しを直すスクリプトで行い、上げ忘れと版の後退を CI で検出する (S6、S7)。
- 既存の利用側は、変更なしでビルドできるようにする。

## 2. 現状 (`3ff0661`、2026-12-24 に調べた)

### 2.1 版の置き場所と公開の手段

| 置き場所 | 内容 | 使い方 |
|---|---|---|
| `configure.ac` の `AC_INIT` | `2026` | `VERSION`・`PACKAGE_VERSION` (`config.h`、`@VERSION@` の置き換え) |
| `CMakeLists.txt` の `project()` | `2026` | `PROJECT_VERSION`。`VERSION` に入れて、`cmake-config.h.in`・`librcsc.pc.in` などを置き換える |
| `rcsc/util/version.cpp` | `rcsc::version()` が `config.h` の `VERSION` を返す。`copyright()` も同じ値を使う | 実行時 |
| `librcsc.pc` | `Version: 2026` | pkg-config |
| `librcsc-config --version` | `2026` | シェル |
| `librcscConfigVersion.cmake` | `2026`、`AnyNewerVersion` | CMake のビルドだけがインストールする |
| `librcsc.spec.in`、`Doxyfile.in` | `@VERSION@` | RPM、API の文書 |
| `rcsc/version.h` | `MAX_PROTOCOL_VERSION` と、`copyright()`・`version()` の宣言。版のマクロはない | インストールする |

- 版の `2026` は、`897bc90` (2026-11-21) で入れた。`configure.ac` と `CMakeLists.txt` の 2 か所に、互いに合わせて直すよう注意書きがある。
- 版は年だけなので、同じ年の取り込みを区別できない。`config.h` はインストールしないため、利用側のコンパイルで使える版のマクロもない。
- SOVERSION は 20 (`rcsc/Makefile.am` の `-version-info 20:0:0`、`CMakeLists.txt` の `LIBRCSC_SOVERSION`) で、版とは別に管理している。

### 2.2 リリースノートと CI

- `RELEASE_NOTES.md` は、`## Unreleased` の 1 つの節に、日付を付けた項目を足していく形である。
- CI (`.github/workflows/build.yml`) は、`master`・`develop` への push、pull_request、workflow_dispatch で動く。計画の作業中は、作業ブランチで workflow_dispatch を使って動かし、PR は最後の Phase の後に作っている (LIB-02 の例)。

### 2.3 利用側の librcsc の探し方 (各リポジトリの手元の `origin/develop` で調べた)

| リポジトリ | Autotools | CMake |
|---|---|---|
| soccerwindow2 (`e562fa5`) | パスを探して `-I`・`-L` を足し、`AC_CHECK_LIB([rcsc], [main])` | `find_package(librcsc CONFIG QUIET)` (版を指定しない)。見つからなければ `cmake/FindLibrcsc.cmake` |
| helios-base (`b83962d`) | soccerwindow2 と同じ | `find_library()`・`find_path()` |
| helios (`2f587073`) | soccerwindow2 と同じ | soccerwindow2 と同じ |

- どのリポジトリも librcsc の版を確かめていない。soccerwindow2 と helios は、見つけた `librcsc_VERSION` を表示するだけである。`FindLibrcsc.cmake` は版を扱わない。
- 3 つとも、C++20 への移行 (LIB-01) と LIB-02 の後の librcsc を前提にしているが、それを確かめる手段がない。

### 2.4 `docs/todo.md` の項目の見直し

- この計画で対応する項目: なし (版に関わる項目はない)。
- 消す項目 (D6): LIB-02 の計画 Issue (https://github.com/helios-base/librcsc/issues/138 ) が閉じたので、todo.md の書き方に従い、LIB-02 で対応してチェックを入れた 9 個の項目を消す。
  - 「同じオプションを複数受け付ける」の 1 個 (節ごと消す)
  - 「RCG パーサの高速化」の 4 個: simdjson のシンボル、パラメータの既定値、`example/` の修正、`gzread_file()` が通常のファイルでないものを拒むこと
  - 「C++20 への移行」の 4 個: ビルドに入っていない古いファイル、生ポインタで所有を受け渡す公開 API、`CoachWorldState` の選手の配列、doxygen の警告のうち第三者のコードと書き誤りの分
- LIB-01 で対応してチェックを入れた 3 個 (`coach_visual_sensor.cpp`、`formation_parser_v3.cpp` の CRLF、`formation_parser_v1.cpp`) は、LIB-01 の計画 Issue (https://github.com/helios-base/librcsc/issues/127 ) がまだ開いているので残す。
- チェックのない項目に、古くなったものはない。

## 3. 決定事項

### 3.1 メンテナの決定

| # | 決定 | 決めた日 | いつ決めたか |
|---|---|---|---|
| D1 | 利用側が librcsc の版を機械的に確かめられる仕組みを入れる。ある取り込みの後の版でなければビルドできないことを、利用側が知れるようにする | 2026-12-24 | 計画の依頼 |
| D2 | 版は日付にする | 2026-12-24 | 計画の前の相談 |
| D3 | ライブラリを変える PR ごとに版を上げる | 2026-12-24 | 計画の前の相談 |
| D4 | 版は `VERSION` ファイルの 1 か所に書く (ファイルの名前は D7 で `VERSION.txt` に変えた) | 2026-12-24 | 計画の前の相談 |
| D5 | 版を上げる方式は S6・S7 の案のとおり、スクリプト (`bump-version.sh`) と CI の検査にする。同じ日に 2 つ目の版を上げるときは、翌日の日付にする (D9 で、その日の番号を付ける形に変えた)。`RELEASE_NOTES.md` は S8 の案のとおり、版ごとの見出しにし、今の `## Unreleased` の項目を、この計画で上げる最初の版の見出しの下に置く | 2026-12-24 | 計画の確認時 |
| D6 | `docs/todo.md` は §2.4 の案のとおり、LIB-02 でチェックを入れた 9 個の項目を消し、§8 の SOVERSION の項目を足す。追従 Issue は S10 の案のとおり、soccerwindow2、helios-base、helios に作る。ブランチは `feature/version-check` とする | 2026-12-24 | 計画の確認時 |
| D7 | 版を書くファイルの名前を、`VERSION` から `VERSION.txt` に変える。大文字と小文字を区別しないファイルシステムで、C++20 の標準のヘッダ `<version>` と衝突するため (§4.1.2) | 2026-12-25 | Phase 1 のコミットの前 |
| D8 | CLAUDE.md に、版を上げる手順を書く: 作業中の項目は `RELEASE_NOTES.md` の `## Unreleased` に足し、版の見出しは `bump-version.sh` で付ける。ライブラリを変えた計画では、PR の案を示す前に `git fetch origin` と `bump-version.sh` を実行してコミットする | 2026-12-25 | Phase 2 のコミットの前 |
| D9 | 版の書式を `YYYYMMDD.NN` (例: `20261225.01`) にする。日付に、その日の中で何番目の版かを表す 2 桁の番号 (毎日 `01` から) を付け、ピリオドは日付と番号の間だけに置く。整数の版は `YYYYMMDDNN` (例: `2026122501`) になる。翌日の日付にする方法 (D5) では、1 日に複数の版が何日か続くと、版の日付が実際の日付より先に進み続けるため | 2026-12-25 | Phase 2 のコミットの前 |

### 3.2 設計上の判断 (Claude)

| # | 判断 | 理由 |
|---|---|---|
| S1 | 版の書式は、ゼロ埋めした `YYYY.MM.DD` (例: `2026.12.24`、`2027.01.05`) にする。整数の版は、点を取り除いた `YYYYMMDD` (例: `20270105`) にする。**2026-12-25 に変更 (D9)**: 版の書式は `YYYYMMDD.NN`、整数の版は `YYYYMMDDNN` にする。以下の節の書式も、これに合わせて読み替える | 文字列の順と版の順が一致し、整数の版を文字列の操作だけで作れる。月と日を算術で扱わないので、`08`・`09` を 8 進数として誤る問題 (シェルの算術、C の整数リテラル) が起きない。2026-12-24 に確かめた: CMake の `project(VERSION 2026.01.05)` は `01` をそのまま残し、`VERSION_GREATER` は数として比べる (`2026.12.24` は `2026` より新しく、`2027.1.5` は `2026.12.24` より新しい)。pkg-config の `--atleast-version=2026.12.24` は、`2026` を古いと判定し、`2026.12.24` を通す。今の `2026` より新しいと判定されるので、既存の `find_package(librcsc 2026)` などの要求も満たされる。変更の理由と、2026-12-25 に確かめたこと: 番号を付けても、点を取り除くだけで整数の版になり、整数は 32 ビットの `int` に収まる (2147 年まで)。CMake、`find_package()`、pkg-config は、`20261225.02` を `20261225.01` と `20261225` (日付だけ) より新しく、`20261225.03` と `20270105` より古いと判定する。ピリオドのない整数だけの形 (`2026122502`) では、日付だけの要求 `20270105` のほうが小さい数になり、古い librcsc を通してしまうので採らない。`YYYYMMDD.NN` でも、`2027.01.05` のように区切って書いた要求は通ってしまうので、書き方を `docs/build.md` に書く |
| S2 | インストールする `rcsc/version.h` に、整数のマクロ `RCSC_VERSION_NUMBER` (`YYYYMMDD`) と文字列のマクロ `RCSC_VERSION_STRING` (`"YYYY.MM.DD"`) を置く (書式は D9 で変えた。S1)。年・月・日を別々のマクロにはしない | `#if RCSC_VERSION_NUMBER < 20261224` (D9 の後は `2026122501` のような 10 桁) の 1 つの比較で確かめられる。Autotools でも CMake でも同じヘッダがインストールされ、実際にコンパイルに使うヘッダそのものを確かめるので、pkg-config などが別のインストールを見つけるずれも起きない。マクロのない古い librcsc では、未定義のマクロが `#if` で 0 になり、古い版と判定される |
| S3 | `rcsc/version.h` を `rcsc/version.h.in` にし、configure と CMake が `rcsc/version.h` を作る。CMake はビルドのディレクトリに作り、インクルードのパスでソースの木より先に置く。Autotools は `AC_CONFIG_FILES` で作り、`nodist_` のヘッダとしてインストールする。ソースの木で configure したときにできる `rcsc/version.h` は Git で無視する | 版を `VERSION.txt` の 1 か所に置くため (D4)。ソースの木に Autotools が作った古い `rcsc/version.h` があっても、CMake のビルドが自分の作ったものを使うようにする (`config.h` と同じやり方。`CMakeLists.txt` の `rcsc_build_settings`)。Automake の `DEFAULT_INCLUDES` は `-I$(top_builddir)` を `-I$(top_srcdir)` より先に置くので、VPATH のビルド (`make distcheck`) でも作ったものが使われる |
| S4 | configure は `AC_INIT` で `m4_esyscmd_s([cat VERSION.txt])` を使い、`VERSION.txt` を変えたら configure を作り直すよう `CONFIGURE_DEPENDENCIES` に入れる。CMake は `project()` の前に `file(STRINGS)` で読み、`CMAKE_CONFIGURE_DEPENDS` に入れる。どちらも書式 (S1) を確かめ、誤っていればエラーで止める。`VERSION.txt` は配布の tarball に入れる。**2026-12-25 に変更 (Phase 1)**: configure は `m4_esyscmd_s` ではなく `m4_normalize(m4_include([VERSION.txt]))` で読む。`CONFIGURE_DEPENDENCIES` は使わない。CMake は `file(READ)` で読む | 両方のビルドが同じファイルを読む。書式の誤りは、ビルドの初めに見つける。変更の理由: `m4_esyscmd_s` では、`VERSION.txt` だけを変えた後の `make` が、`CONFIGURE_DEPENDENCIES` に入れても、autom4te のキャッシュから古い版の configure を作った。`m4_include` は、Autoconf と Automake が依存するファイルとして扱うので、configure が新しい版で作り直され、`VERSION.txt` が tarball にも自動で入る。`file(READ)` は、2 行以上書いた誤りも見つけられる |
| S5 | `rcsc::version()` と `copyright()` は `RCSC_VERSION_STRING` を使う。`librcsc.pc`、`librcsc-config`、`librcscConfigVersion.cmake` (`AnyNewerVersion` のまま)、`librcsc.spec.in`、`Doxyfile.in` は、今のまま `@VERSION@` などの置き換えで、`VERSION.txt` の版になる。実行時に整数の版を返す関数は足さない。SOVERSION は変えない | ヘッダとライブラリの版が、作りの上で一致する。インストールしたヘッダとライブラリが食い違っていないかは、利用側が `rcsc::version()` と `RCSC_VERSION_STRING` を比べれば確かめられる。関数を足さなければ、ABI は変わらない |
| S6 | 版を上げるスクリプト `bump-version.sh` を最上位に置く。次を行い、コミットはしない: (1) その日の日付 (手元の時刻。`--date` で指定もできる) を新しい版の候補にする。(2) 候補が `develop` の版 (`git show origin/develop:VERSION.txt`。`--base` で指定もできる) 以下なら、`develop` の版の翌日にする (**2026-12-25 に変更 (D9)**: その日の `01` を候補にする。`develop` の版の日付がその日以降なら、`develop` の版の次の番号にする)。(3) `VERSION.txt` を書き換える。(4) `RELEASE_NOTES.md` の見出し `## Unreleased`、またはこのブランチで前に上げた版の見出しを、新しい版の見出しにする。`git fetch` は含めず、スクリプトを使う前に行う | 日付の選び方と書式を間違えない。完全に自動にする方法は採らない: GitHub Actions が取り込みの後に版を上げるコミットを足す方法は、取り込んだコミット自身が古い版のままになり、`develop` に余分なコミットが入り、`GITHUB_TOKEN` のプッシュでは CI が動かない。Actions が PR のブランチに版を上げるコミットを足す方法は、手元のブランチと食い違う。git の履歴から版を作る方法は、`.git` のない tarball では使えず、D4 とも合わない。同じ日に 2 つ目の版を上げるときは、翌日の日付にして、版が必ず増えるようにする (D9 の後は、番号を増やす) |
| S7 | CI の `build.yml` に、版を確かめる job を足す。pull_request と、`master`・`develop` への push で動かし、workflow_dispatch では動かさない。比べる元 (BASE) は、pull_request では checkout した取り込みのコミットの 1 つ目の親、push では push の前のコミットにする。検査は `test/check_version_bump.sh BASE` で行い、次のときに失敗する: `VERSION.txt` が S1 の書式でないか、ありえない日付のとき。BASE の版より小さいとき。ライブラリのファイル (下) が変わったのに、版が BASE の版のままのとき。版を上げたのに `RELEASE_NOTES.md` に `## Unreleased` が残っているとき。BASE に `VERSION.txt` がなければ、版の比較はしない。ライブラリのファイルは、`rcsc/` の下のファイルのうち、テストのソース (`test_*.cpp`、`*_test.cpp`)、テストのデータ (`test/`・`test_data/` の中)、ビルドの設定 (`Makefile.am`、`CMakeLists.txt`) を除くものと、インストールする設定のひな形 (`librcsc.pc.in`、`librcsc-config.in`、`cmake/librcscConfig.cmake.in`) とする (Phase 2 の初めに確かめて決める。§3.3) | 上げ忘れと版の後退を、取り込みの前に検出する。作業中の Phase は workflow_dispatch で CI を動かすので、まだ版を上げていない作業ブランチで失敗しないようにする。2 つの PR が同じ日付に上げると、`VERSION.txt` の変更が同じになって Git の衝突にならず、両方の PR の検査を通りうる。`develop` への push でも検査すれば、その場合も取り込みの後に検出できる。テストだけ、またはビルドの設定だけを変える PR では、版を上げなくてよいようにする |
| S8 | `RELEASE_NOTES.md` は、版ごとの見出し (`## 20261225.01` など。新しい版を上に) にする。作業中の項目は `## Unreleased` に足し、版を上げるときに S6 のスクリプトが見出しを版にする。今の `## Unreleased` の項目 (2026-11-21 からの変更) は、この計画で上げる最初の版の見出しの下に置く。冒頭の説明に、版の付け方と確かめ方を書く | 利用側が「この機能は、どの版から使えるか」を引ける。版 `2026` は日付の版と区別できないので、それまでの変更は、確かめられる最初の版に含める |
| S9 | 文書: `docs/build.md` の「Using librcsc in other programs」に、版の確かめ方 (C++ の `#if`、`configure.ac`、CMake の `find_package()`、pkg-config) を書く (Phase 1)。版の付け方と上げ方 (いつ上げるか、`bump-version.sh`、CI の検査) は、新しい `docs/versioning.md` に書く (Phase 2)。どちらも英語で書く | 利用側の使い方と、メンテナの作業を分ける。既存の文書 (`docs/build.md`、`RELEASE_NOTES.md`) と同じく英語にする |
| S10 | 利用側の追従は、soccerwindow2、helios-base、helios に Issue を作る。内容は、Autotools と CMake で librcsc の版を確かめ、この計画を取り込んだときの版以降を求めること。soccerwindow2 と helios は、`cmake/FindLibrcsc.cmake` がヘッダから版を読み、`find_package()` の版の指定に応えるようにする。今の利用側はそのままビルドできるので、独立した追従とし、Phase 1 の Issue に blocked by を付ける (計画 Issue のサブ Issue にはしない) | CLAUDE.md の「他のリポジトリとの関係」の、追従が独立しているとき。3 つとも LIB-01・LIB-02 の後の librcsc を前提にしているので (§2.3)、確かめる意味がある |
| S11 | テスト: インストールした librcsc の版を確かめる `test/check_installed_version.sh PREFIX SRCDIR` を足す。`VERSION.txt` の値が、ヘッダのマクロ (小さなプログラムをコンパイルして動かす)、`rcsc::version()`、`librcsc-config --version`、pkg-config の版 (pkg-config があるとき) と一致することを確かめる。`./cmake-helper.sh check-version PREFIX` で呼べるようにし、CTest の `installed_version` と、Autotools の CI で使う。`find_package` のテストでは、今の版を指定して見つかること、翌年の版を指定すると見つからないこと (D9 の後は、その日の後の番号と次の日付。§4.2.2)、マクロと `rcsc::version()` が一致することを確かめる。Phase 2 のスクリプトは、一時の Git のリポジトリで動かす `test/test_version_scripts.sh` (CTest の `version_scripts`) で確かめる | 既存の `check-headers`・`check-tools` と同じく、CMake と Autotools のインストールを同じスクリプトで確かめる。スクリプトは、Git の履歴を作って、通る場合と失敗する場合を手元と CI で確かめる |
| S12 | S7 のライブラリのファイルの範囲を、Phase 2 の初めに次のとおり決めた (2026-12-25)。`rcsc/` の下のファイルから、テストのソース (`test_*.cpp`、`*_test.cpp`)、テストのデータ (`test/`・`test_data/` の中)、ビルドの設定 (`Makefile.am`、`CMakeLists.txt`)、ビルドに使わないファイル (`*.txt`、`*.pro`、`LICENSE`) を除く。`librcsc.pc.in`、`librcsc-config.in`、`cmake/librcscConfig.cmake.in` を足す。`rcsc/` の下の知らない種類のファイルは、ライブラリのファイルとみなす | 取り込み済みの 9 個の PR (`897bc90` 〜 `3ff0661`) に当てはめると、版を上げるべき 7 個 (#119、#121、#122、#123、#125、#134、#144) と、文書や `.gitignore` だけを変えた 2 個 (#120、#126) に分かれた。S7 の案との違いは、ビルドに使わないファイルを除いたことだけである。ビルドの設定を含めると、テストを足しただけの PR でも版を上げることになる。その代わり、インストールするヘッダの漏れをビルドの設定だけで直した PR などは検出できないので、`docs/versioning.md` に、そのような変更でも版を上げるように書く。`src/` のツールは、ライブラリを使うプログラムに影響しないので含めない |

### 3.3 Phase の初めに決めること

- Phase 2: S7 のライブラリのファイルの範囲。取り込み済みの PR (`897bc90` 〜 `3ff0661`) の変更に当てはめ、版を上げるべき PR とそうでない PR が分かれることを確かめてから決める。→ S12 のとおり決めた (2026-12-25)。
- Phase 2: CLAUDE.md の「取り込み」に、PR を作る前に `git fetch` と `./bump-version.sh` を行う手順を書くか。CLAUDE.md は Git で管理していないため、このリポジトリのコミットには入らない。→ 書いた (2026-12-25、D8)。

## 4. 設計

### 4.1 Phase 1: 版の番号の仕組み

#### 4.1.1 設計

- `VERSION.txt` (新規): 1 行で版を書く (S1)。Phase 1 では Phase 1 の日付にする。この計画で取り込む版は、Phase 2 で `bump-version.sh` が決める。
- `configure.ac`: `AC_INIT([librcsc], m4_esyscmd_s([cat VERSION.txt]), ...)` にし (実装では `m4_include` に変えた。S4)、版の注意書きを消す。`PACKAGE_VERSION` の書式を確かめ、点を取り除いた `RCSC_VERSION_NUMBER` を `AC_SUBST` する。`AC_CONFIG_FILES` に `rcsc/version.h` を足す (S3、S4)。
- `Makefile.am` (最上位): `VERSION.txt` を `EXTRA_DIST` と `CONFIGURE_DEPENDENCIES` に足す (実装では、`m4_include` にしたので要らなくなった。S4)。
- `CMakeLists.txt`: `project()` の前に `VERSION.txt` を読んで書式を確かめ、`project(librcsc VERSION ...)` に渡す。`CMAKE_CONFIGURE_DEPENDS` に `VERSION.txt` を足す。`RCSC_VERSION_NUMBER` を作り、`rcsc/version.h.in` から `${PROJECT_BINARY_DIR}/rcsc/version.h` を作る。版の注意書きと、`write_basic_package_version_file()` の説明 (年の版) を直す。
- `rcsc/version.h` → `rcsc/version.h.in`: `RCSC_VERSION_NUMBER` と `RCSC_VERSION_STRING` を足す (S2)。`MAX_PROTOCOL_VERSION` と関数の宣言は今のまま。
- `rcsc/Makefile.am`: `version.h` を `librcscinclude_HEADERS` から `nodist_librcscinclude_HEADERS` に移す。
- `rcsc/CMakeLists.txt`: `rcsc` の `BUILD_INTERFACE` のインクルードのパスで、`${PROJECT_BINARY_DIR}` を `${PROJECT_SOURCE_DIR}` より先に置く。`version.h` は、ビルドのディレクトリに作ったものをインストールする。
- `rcsc/util/version.cpp`: `RCSC_VERSION_STRING` を使う (S5)。
- `.gitignore`: `/rcsc/version.h` を足す。
- テスト (S11): `test/check_installed_version.sh` (新規)、`cmake-helper.sh` の `check-version`、CTest の `installed_version`、`test/find_package/` の版の確かめ。CI の Autotools の job で `./cmake-helper.sh check-version` を動かす。
- 文書 (S9): `docs/build.md` に版の確かめ方を書き、年の版の説明を直す。`RELEASE_NOTES.md` に項目を足す。

#### 4.1.2 実装 (2026-12-25)

設計 (§4.1.1) のとおりに実装した。`VERSION.txt` は `2026.12.25` にした (この節は Phase 1 の時点の記録で、書式は `YYYY.MM.DD` である。Phase 2 で D9 の書式に変えた。§4.2.2)。設計から変えたことと、実装で決めたことは次のとおり。

- 版を書くファイルの名前は、`VERSION` ではなく `VERSION.txt` にした (D7)。インクルードのパスにあるディレクトリに `version` という名前のファイルがあると、C++20 の標準のヘッダ `<version>` の代わりに読まれ、コンパイルのエラーになる (手元の GCC で確かめた)。ソースの最上位はインクルードのパスに入っているので、大文字と小文字を区別しないファイルシステム (macOS の既定など) では、`VERSION` が同じ問題を起こす。Linux では起きない。macOS では確かめていない。
- `configure.ac` は `m4_normalize(m4_include([VERSION.txt]))` で版を読む (S4 の変更)。`VERSION.txt` は `make dist` に自動で入り、`VERSION.txt` を変えると `make` が configure を作り直すので、最上位の `Makefile.am` は変えなかった。
- 書式は、月が 01〜12、日が 01〜31 であることまで確かめる。月ごとの日数 (2 月 30 日など) は確かめない。Phase 2 の `check_version_bump.sh` が、ありえない日付を見つける (S7)。
- `cmake-config.h.in` から、使わなくなった `VERSION` のマクロを消した。`rcsc::version()` は `rcsc/version.h` の `RCSC_VERSION_STRING` を使う (S5)。
- `Doxyfile.in` は、ビルドのディレクトリの `rcsc/version.h` を `INPUT` に、ビルドのディレクトリを `INCLUDE_PATH` に足した。`rcsc/version.h.in` は Doxygen の対象にならず、そのままでは `version.h` が API の文書から消えるため。
- `test/check_installed_version.sh` は、S11 の内容に加えて、`rcsc::copyright()` に版が入っていることと、`#if RCSC_VERSION_NUMBER < N` が今の版を通し、次の版を求めると止めることを確かめる。
- `find_package` のテストは、今の版と `2026` を指定して見つかること、翌年の版を指定すると見つからないことを確かめる。
- `docs/build.md` の「Checking the version」には、S9 の 4 つの方法に加えて、CMake でヘッダから版を読む方法 (Autotools でインストールした librcsc には `librcscConfig.cmake` がないため) と、実行時に `rcsc::version()` を比べる方法を書いた。

コミットの前に、手元 (GCC 13.3、CMake 3.28.3、Autoconf 2.71、Automake 1.16.5) で確かめたこと:

- CMake: 警告 0 件。CTest は 30 個すべて通った (`installed_version` を含む)。`uninstall` は、作った `rcsc/version.h` を含むすべてのファイルを消す。
- Autotools: コンパイラの警告は 0 件 (libtool の `-version-info` についての警告 8 件は、この変更の前からあるもの)。`make check` は 25 個すべて通った。`check-headers`、`check-tools`、`check-version`、`make distcheck` が通った。tarball `librcsc-2026.12.25.tar.gz` には `VERSION.txt` と `rcsc/version.h.in` が入り、`rcsc/version.h` は入らない。
- CMake と Autotools のインストールしたファイルの一覧は同じで (`librcscConfig.cmake` などの CMake だけのファイルを除く)、`rcsc/version.h` の内容も同じである。
- 誤った書式 (`2026`、`2027.1.5`、`2026.13.01`、`2026.12.32`、`2026-12-25`、空、2 行) では、cmake も configure も止まる (空のときは autoconf で止まる)。
- `VERSION.txt` を `2027.01.05` に変えると、`cmake --build` と `make` のどちらも設定をやり直し、`rcsc/version.h`、`librcsc.pc`、ライブラリの版が新しくなる。CMake で `rcsc/util` と `rcsc/common` をビルドして調べると、再コンパイルされたのは、`version.h` を読む `version.cpp` と `soccer_agent.cpp` だけだった (ライブラリで `version.h` を読むソースは、ほかに `coach_agent.cpp`、`player_agent.cpp`、`trainer_agent.cpp` の 3 個)。
- ソースの木に古い `rcsc/version.h` があっても、CMake のビルドは自分の作ったものを使う。
- `docs/build.md` に書いた方法は、`3ff0661` の librcsc をすべて拒み、新しい librcsc をすべて通す (Autotools でインストールしたものに `find_package(CONFIG)` が使えないことを除く)。
- 利用側: soccerwindow2 (`08338cb`) と helios (`1571f183`) の develop は、変更なしで、警告 0 件でビルドできた。helios-base の develop (`b83962d`) は C++17 でビルドするため、変更の前の librcsc (`3ff0661`) でも後でも、librcsc のヘッダ (`std::numbers` など) でエラーになる。この計画の変更とは関係ない。写しを C++20 に変えると、変更の前の librcsc でも後でもビルドでき、警告の数 (8 件) も同じだった。

### 4.2 Phase 2: 版を上げる道具と CI の検査

#### 4.2.1 設計

- `bump-version.sh` (新規、S6): `--date YYYY-MM-DD`・`--base REF`・`--help` を受け付ける。選んだ版と、その理由 (その日の最初の版か、`develop` の版の次の番号か) を表示する。
- `test/check_version_bump.sh` (新規、S7): BASE を受け取り、S7 の検査をする。失敗したときは、理由と直し方 (`./bump-version.sh` を実行する、など) を表示する。
- `.github/workflows/build.yml`: 版の job を足す (S7)。BASE のコミットを読めるように、checkout で履歴を取る。
- `test/test_version_scripts.sh` (新規、S11): 一時のディレクトリに Git のリポジトリを作り、2 つのスクリプトの通る場合と失敗する場合を確かめる。CTest の `version_scripts` で動かす。
- `RELEASE_NOTES.md`: 冒頭の説明を書き直す (S8)。最後に `bump-version.sh` を実行し、この計画の版を上げて、`## Unreleased` を版の見出しにする。
- `docs/versioning.md` (新規、S9): 版の書式、いつ上げるか (D3)、上げ方、CI の検査、利用側の確かめ方 (`docs/build.md` への参照)。`docs/build.md` から参照する。

#### 4.2.2 実装 (2026-12-25)

設計 (§4.2.1) のとおりに実装した。実装で決めたことは次のとおり。

- 版の書式を `YYYYMMDD.NN` に変えた (D9、S1)。Phase 1 で入れた `CMakeLists.txt` と `configure.ac` の書式の確かめ、`rcsc/version.h.in` の説明、`find_package` のテスト、`docs/build.md` も直した。`find_package` のテストは、日付だけの要求で見つかることと、その日の後の番号と次の日付の要求では見つからないことを確かめる。`docs/build.md` には、誤って古い librcsc を通す書き方 (`#if` での 8 桁の日付、CMake と pkg-config での `2026.12.25`) を避けるように書いた。
- `test/check_version_bump.sh`
  - 引数は `BASE [HEAD]`。HEAD を省くと、作業ツリーのファイルを調べる (コミットの前にも使える)。
  - 変わったファイルは、ブランチが BASE から分かれたコミット (`git merge-base`) と比べて調べる。版は BASE の今の版と比べる。BASE が先に進んでいても、BASE の側の変更をブランチの変更とみなさない。
  - S7 の検査に加えて、`RELEASE_NOTES.md` に、BASE の版より新しいのに `VERSION.txt` と違う版の見出しがあるときも失敗する。
  - 日付は、月ごとの日数とうるう年まで確かめる。書式だけを確かめる `--format VERSION` を足し、`bump-version.sh` もこれを使う。
- `bump-version.sh`
  - 最後に `test/check_version_bump.sh` を動かし、CI と同じ検査をする。
  - `## Unreleased` と、このブランチで前に上げた版の見出しが両方あるときは、何も変えずに止まり、項目を移すように表示する (項目の並べ直しは人が確かめるほうがよいため)。
  - `## Unreleased` も、前に上げた版の見出しもないときは、版だけを上げ、必要なら項目を足すように表示する。
  - `develop` にブランチへ取り込んでいないコミットがあるときは、警告する。
- `.github/workflows/build.yml` の版の job は `check the version` とした。checkout は、BASE と分かれたコミットを読めるように、履歴をすべて取る (`fetch-depth: 0`)。
- `RELEASE_NOTES.md` の冒頭に、版の付け方、確かめ方と上げ方の文書への参照、最初の版が 2026-11-21 からの変更を含むことを書いた (S8)。`README.md` からも、版の確かめ方に触れた。
- `bump-version.sh` で、この計画の版を `20261225.01` にした。`develop` にはまだ `VERSION.txt` がないので、その日の最初の版になった。取り込みが後の日になるときは、PR を作る前にもう一度実行して日付を直す。

コミットの前に、手元で確かめたこと:

- `test/test_version_scripts.sh`: 126 項目がすべて通った (dash と `bash --posix`)。書式の誤り、次の番号 (`07` から `10` までと、上限の `99`)、同じ版に上げた 2 つのブランチ、BASE に `VERSION.txt` がない場合などを確かめる。
- 取り込み済みの 9 個のコミットに `VERSION.txt` を足した履歴を作り、`check_version_bump.sh` を当てた: 版を上げなければ、S12 の 7 個が失敗し、2 個が通る。
- 版の job の再現: 写しで、この計画の PR、取り込みの後の `develop` への push、その後のライブラリを変える PR (版を上げる前と後)、文書だけの PR に当て、版を上げていない PR だけが失敗した。実際の job は、この計画の PR で初めて動く。
- 書式の変更 (D9): 誤った書式 (`2026.12.25`、`20261225`、`2026122501`、`20261225.1`、`20261225.00`、`20261301.01`、空、2 行など 11 種類) では、cmake も configure も止まる。`VERSION.txt` を `20270105.02` に変えると、`cmake --build` と `make` のどちらも設定をやり直し、ヘッダと `librcsc.pc` の版が新しくなる。`docs/build.md` に書いた方法は、`3ff0661` の librcsc と、版を `20261224.99` に書き換えた librcsc をすべて拒み、CMake でインストールした今の版をすべて通す (`find_package()` に日付だけを指定した場合も含む)。
- CMake: 警告 0 件。CTest は 31 個すべて通った (`version_scripts` を含む)。`check-version` と `uninstall` も通った。
- Autotools: コンパイラの警告は 0 件。`make check` は 25 個すべて通った。`check-version` と `make distcheck` が通った。

### 4.3 利用側への影響

- 既存の利用側は、変更なしでビルドできる。ヘッダの名前と関数は変わらない。版の文字列が `2026` から `YYYYMMDD.NN` に変わるが、soccerwindow2 と helios は `librcsc_VERSION` を表示するだけで、版を数として扱う所はない (§2.3)。`find_package(librcsc 2026 CONFIG)` のような要求は、新しい版でも満たされる (S1)。
- ABI は変わらない (S5)。SOVERSION は 20 のまま。
- 追従 (S10): soccerwindow2、helios-base、helios に、`[LIB-03] Follow-up: librcsc の版を確かめる` の Issue を作った (soccerwindow2 https://github.com/helios-base/soccerwindow2/issues/134 、helios-base https://github.com/helios-base/helios-base/issues/52 、helios https://github.com/helios-base/helios/issues/858 )。独立した追従のため、計画 Issue のサブ Issue にはせず、Phase 1 の Issue に blocked by を付けた。求める版は、この計画を取り込んだときの版で、取り込みの後に計画 Issue に記録する。

## 5. Phase

| # | 作業 | 完了条件 |
|---|---|---|
| 1 | 版の番号の仕組み (§4.1) | CMake と Autotools の両方で、`VERSION.txt` の版が、インストールした `rcsc/version.h` のマクロ、`rcsc::version()`、`librcsc-config --version`、pkg-config に出る。CMake では `find_package()` の版の指定が効く。`VERSION.txt` の書式が誤っていると、configure と cmake が止まる。`make distcheck` を含むすべてのテストが、手元と CI で通る |
| 2 | 版を上げる道具と CI の検査 (§4.2) | `version_scripts` のテストが通る。取り込み済みの履歴に `check_version_bump.sh` を当てた結果が、§3.3 で決めた範囲と合う。`bump-version.sh` でこの計画の版を上げ、`RELEASE_NOTES.md` の見出しを版にした。すべてのテストが、手元と CI で通る |

## 6. テスト

- 既存のテスト: CTest (ユニットテスト、`install`、`installed_headers`、`find_package`、`installed_tools`)、`make check`、`make distcheck`、CI のインストールしたファイルの比較。各 Phase で、両方のビルドを警告 0 件で通す。
- 新しいテスト (S11):
  - `test/check_installed_version.sh` (Phase 1): CTest の `installed_version` と、CI の Autotools の job (`./cmake-helper.sh check-version`)。
  - `find_package` のテストの版の確かめ (Phase 1)。
  - `test/test_version_scripts.sh` (Phase 2): CTest の `version_scripts`。
- CI の版の job (Phase 2): この計画の PR で初めて動く。PR の CI の結果は計画 Issue に記録する。
- 手元の確かめ:
  - `VERSION.txt` の書式を誤らせて、configure と cmake が止まること (Phase 1)。
  - `VERSION.txt` を変えた後の `make` と `cmake --build` で、configure・cmake がやり直され、`rcsc/version.h` が作り直されること (Phase 1)。
  - ソースの木で configure した後に CMake でビルドしても、CMake の作った `rcsc/version.h` が使われること (Phase 1)。
  - 利用側のビルド (Phase 1): soccerwindow2、helios-base、helios を scratchpad に写し、一時の prefix にインストールした librcsc でビルドできること。元のクローンは変えない。
  - 取り込み済みの履歴への `check_version_bump.sh` の当てはめ (Phase 2)。

## 7. 変更するファイル (見込み)

- Phase 1: `VERSION.txt` (新規)、`configure.ac`、`CMakeLists.txt`、`cmake-config.h.in`、`Doxyfile.in`、`rcsc/version.h` → `rcsc/version.h.in`、`rcsc/Makefile.am`、`rcsc/CMakeLists.txt`、`rcsc/util/version.cpp`、`.gitignore`、`cmake-helper.sh`、`test/check_installed_version.sh` (新規)、`test/CMakeLists.txt`、`test/find_package/CMakeLists.txt`・`main.cpp`、`.github/workflows/build.yml`
- Phase 2: `bump-version.sh` (新規)、`test/check_version_bump.sh` (新規)、`test/test_version_scripts.sh` (新規)、`test/CMakeLists.txt`、`.github/workflows/build.yml`、`docs/versioning.md` (新規)、`README.md`、`VERSION.txt`。D9 の書式の変更で、`CMakeLists.txt`、`configure.ac`、`rcsc/version.h.in`、`test/find_package/CMakeLists.txt`
- 文書: `RELEASE_NOTES.md`、`docs/build.md`、`docs/todo.md`

## 8. 対象外

この章の項目のうち、このリポジトリの作業は `docs/todo.md` にも記録した (2026-12-24)。

- 利用側で版を確かめること。各リポジトリの追従 Issue で行う (S10)。
- SOVERSION を上げる規則。LIB-01 と LIB-02 は ABI を変えたが、利用側が再ビルドする前提で 20 のままにした。版を日付にした後も、ABI を変えたときに SOVERSION を上げるかを決める必要がある。`docs/todo.md` に記録した。

## 9. 記録

### 2026-12-24: 計画を作成した

- 依頼: 利用側が librcsc の版を機械的に確かめられる仕組みを入れる (D1)。計画の前の相談で、版を日付にすること (D2)、ライブラリを変える PR ごとに版を上げること (D3)、版を `VERSION` の 1 か所に書くこと (D4) を決めた。
- 版の置き場所と、利用側の librcsc の探し方を調べた (§2.1、§2.3)。利用側は、どれも版を確かめていない。
- 版の書式を決めるため、CMake と pkg-config の振る舞いを確かめた (S1)。CMake は版の先頭の 0 を残し、数として比べる。シェルの算術は `08` をエラーにする。スクリプトは `.tmp/plan-version-format.sh`。
- todo.md の項目を見直した (§2.4)。この計画で対応する項目はない。
- 計画の確認で、版を上げる方式、同じ日の 2 つ目の版の扱い、リリースノートの見出しを決めた (D5)。todo.md の整理、追従 Issue、ブランチの名前は、案のとおりにした (D6)。
- todo.md を整理した (D6): LIB-02 でチェックを入れた 9 個の項目を消し (「同じオプションを複数受け付ける」の節は、項目がなくなったので節ごと消した)、§8 の SOVERSION の項目を、この計画の節に足した。

この後: 計画 ID を振って、計画 Issue、Phase 1・2 のサブ Issue、soccerwindow2・helios-base・helios の追従 Issue を作る。Phase 1 は、ユーザの確認を受けてから始める。

### 2026-12-24: 計画を確定した

- 計画 ID を LIB-03 とした (このリポジトリで 3 つ目の計画 Issue)。
- ユーザが GitHub で `feature/version-check` を `develop` の `3ff0661` から作った。
- 計画 Issue、Phase 1・2 のサブ Issue、soccerwindow2・helios-base・helios の追従 Issue を作り、Project に追加した。冒頭の表と「Phase と Issue」の表、§4.3 に書いた。追従 Issue は、Phase 1 の Issue に blocked by を付けた (S10)。

この後: Phase 1 を、ユーザの確認を受けてから始める。

### 2026-12-25: Phase 1 を実装した

- ユーザが Phase 1 の開始を指示した。`VERSION.txt` から、CMake と Autotools の両方で `rcsc/version.h` の版のマクロを作るようにした (§4.1.2)。
- S4 の `m4_esyscmd_s` は、`VERSION.txt` を変えた後に古い版の configure を作ることがわかったので、`m4_include` に変えた (S4)。最上位の `Makefile.am` の変更は要らなくなった。
- 両方のビルド、すべてのテスト、`make distcheck`、書式の誤り、`VERSION.txt` を変えた後のビルド、利用側の 3 つのリポジトリのビルドを、手元で確かめた (§4.1.2)。helios-base の develop は、変更の前の librcsc でもビルドできない (C++17 のため)。
- 版を書くファイルの名前を `VERSION.txt` に変えることを、ユーザが決めた (D7)。この計画書の設計の章にある名前も直した。名前を変えた後に、両方のビルドとすべてのテスト、書式の誤りと `VERSION.txt` を変えた後のビルドの確かめを、もう一度行った。利用側の 3 つのリポジトリのビルドは、インストールするファイルが説明のコメントのほかは変わらないので、名前を変える前の結果である。
- `docs/build.md` に版の確かめ方を書き、`RELEASE_NOTES.md` に項目を足した。

この後: Phase 2 (版を上げる道具と CI の検査) を、ユーザの確認を受けてから始める。

### 2026-12-25: Phase 2 を実装した

- ユーザが Phase 1 の完了を確認し、Phase 2 の開始を指示した。
- ライブラリのファイルの範囲を、取り込み済みの PR に当てはめて決めた (S12)。
- `bump-version.sh`、`test/check_version_bump.sh`、CI の版の job、CTest の `version_scripts`、`docs/versioning.md` を足し、`RELEASE_NOTES.md` を版ごとの見出しにした (§4.2.2)。
- CLAUDE.md に、版を上げる手順を書いた (D8)。
- ユーザが、同じ日の 2 つ目の版を翌日の日付にすると、1 日に複数の更新が何日か続いたときに不都合があると指摘し、日付と番号の間だけにピリオドを置く書式を決めた (D9)。Phase 1 で入れた書式の確かめも直した。`develop` に取り込む前なので、利用側への影響はない。
- `bump-version.sh` で、この計画の版を `20261225.01` にした。

この後: 計画の PR を作り、`develop` に取り込む。取り込みの後に、利用側が求める版を計画 Issue に記録する (§4.3)。
