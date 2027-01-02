# 選手の照合の分離と差し替え 計画

| 項目 | 内容 |
|---|---|
| 作成日 | 2027-01-01 |
| 最終更新日 | 2027-01-02 |
| 対象 | `develop` (`2dce2f7`、版 `20270101.03`) |
| ブランチ | `feature/player-matcher` (`develop` の `2dce2f7` から) |
| 計画 ID | LIB-08 |
| 計画 Issue | https://github.com/helios-base/librcsc/issues/186 |
| 関連 | 元の項目: `docs/todo.md` の「選手の照合を `WorldModel` から分ける」(2026-12-23)。それを見送った計画: `docs/plan/2026-12-21-00_maintenance.md` (LIB-02、https://github.com/helios-base/librcsc/issues/138 ) の D10、4.5.2、§8。helios の追従 Issue: https://github.com/helios-base/helios/issues/869 |

この計画書では、次の語を使う。

- 見えた選手: 視覚メッセージ (see) に含まれる選手。位置推定 (`rcsc::Localization`) で、フィールドの座標に直したもの。
- 聞いた選手: 味方の声で位置が伝えられた選手。`rcsc::AudioMemory` に入っている。
- 記憶の選手: `WorldModel` が持つ 3 つのリスト (味方、敵、所属のわからない選手) の `PlayerObject`。自分は含まない。
- 照合: 見えた選手や聞いた選手のそれぞれが、記憶のどの選手か (または、新しい選手か) を決めること。見えた選手の照合を視覚の照合、聞いた選手の照合を聴覚の照合と呼ぶ。
- 確かめ用のコード: この計画を作るときに、リポジトリの外で作って動かしたもの。結果は 10 章に書く。

## Phase と Issue

| Phase | 内容 | 実装の記録 | Issue |
|---|---|---|---|
| 1 | 今の照合の結果を固定するテストを足す。ライブラリは変えない (§4.1、S10) | 4.1.2 (2027-01-02) | https://github.com/helios-base/librcsc/issues/187 |
| 2 | 照合の周りの不具合 B1〜B10 を直す (§4.2、D5、D7、D10、D14、S9、S18、S19) | 4.2.2 (2027-01-02) | https://github.com/helios-base/librcsc/issues/188 |
| 3 | 視覚の照合を、挙動を変えずに `PlayerMatcherDefault` に切り出す (§4.3、D1、D4、S1〜S8、S11、S12) | 4.3.2 (2027-01-02) | https://github.com/helios-base/librcsc/issues/189 |
| 4 | 聴覚の照合を、挙動を変えずに `PlayerMatcherDefault` に切り出す (§4.4、D8、D15、D16、S14〜S17、S20) | 4.4.2 (2027-01-02) | https://github.com/helios-base/librcsc/issues/190 |
| 5 | `WorldModel::setPlayerMatcher()` を公開し、利用者の照合で差し替えられるようにする (§4.5、D2、D12、S3、S6)。背番号の範囲の不具合 B11 を直す (D17、S21) | 4.5.2 (2027-01-02) | https://github.com/helios-base/librcsc/issues/191 |

## 1. 目的と方針

- 視覚と聴覚の照合を、`WorldModel` から独立したクラスに分ける (D1、D8)。手で組んだ選手のリストで、照合だけをテストできるようにする。
- 利用者が、照合のアルゴリズムを自分の実装に置き換えられるようにする (D2)。置き換え方は、位置推定 (`WorldModel::setLocalization()`) とボールの捕捉の予測 (`WorldModel::setInterceptSimulator()`) に揃える。
- 利用者に任せるのは、対応の決定だけにする (D3、S1)。選手の更新、生成、削除は `WorldModel` が行うので、利用者の照合に誤りがあっても、`WorldModel` の中は壊れない。
- この計画で行うのは、分離と移植だけである。今まで動いていたものは、明らかな不具合を除いて変えずに移す (D9)。照合を呼ぶ時点も変えない (D11)。何も設定しない利用者から見た結果が変わるのは、2.4 の不具合 B1〜B11 の影響を受けていた場合と、S20 の場面だけである。
- テスト、不具合の修正、視覚の切り出し、聴覚の切り出し、公開の順に進める。
- PR は、すべての Phase の後に 1 つ作る。PR の前に `./bump-version.sh` で版を上げる (`docs/versioning.md`)。

## 2. 現状 (`2dce2f7`、2027-01-01 と 2027-01-02 に調べた)

### 2.1 照合の前後の流れ

**視覚** (see が届いた直後)。`WorldModel::updateAfterSee()` は、自分とボールの位置推定の後に `localizePlayers()` を呼ぶ。`localizePlayers()` と、そこから呼ぶ `checkTeamPlayer()`・`checkUnknownPlayer()` は、`rcsc/player/world_model.cpp` の 2720〜3660 行にある。次の 3 つの仕事が混ざっている。

1. 見えた選手の位置推定 (`Localization::localizePlayer()`)。
2. 照合と、その結果の適用。見えた選手を 1 人ずつ処理し、記憶の選手に当たれば `updateBySee()` で更新して一時のリストへ移し、当たらなければ `PlayerObject` を新しく作る。
3. 人数の制限。味方 10 人、敵 11 人を超えた分を、確かさの低い順に消す。全体が 25 人を超えた分は、所属不明のリストから消す (いま見えた選手は消さないので、25 人を超えて残ることがある)。

その後、`updateAfterSee()` が `updatePlayerType()` (選手のタイプの設定) と、`checkGhost()` (見えるはずなのに見えない選手の確認。自分の位置の古さが 10 以下で、視界の質が high のときだけ) を呼ぶ。

次の場合は、視覚の照合を行わない: 自分の位置か顔の向きが有効でない。同じサイクルに fullstate のメッセージで更新した。同じサイクルの 2 回目の視覚メッセージである。

**聴覚** (行動を決める直前)。`WorldModel::updateJustBeforeDecision()` は、`updateGoalieByHear()` (1567〜1717 行) と `updatePlayerByHear()` (1723〜1921 行) を、この順に呼ぶ。どちらも、聞いた選手を 1 人ずつ照合し、`updateByHear()` で更新するか、新しく作る。その後に、選手とボールの距離の計算、タイプの設定、衝突、オフサイドラインなどの計算が続く。同じサイクルに fullstate のメッセージで更新したときと、そのサイクルに聞いた情報がないときは、行わない。

今の rcssserver では、声 (hear) はサイクルの始めに、see はその後に届く。したがって、視覚の照合が先、聴覚の照合が後になる。

### 2.2 今の照合の決まり

**視覚**

- 見えた選手を、次の順に 1 人ずつ処理する。組の中では近い順である。先に処理した選手が記憶の選手を取るので、この順は結果に影響する。
  1. 敵 (背番号あり)、2. 敵 (背番号なし)、3. 味方 (背番号あり)、4. 味方 (背番号なし)、5. 所属のわからない選手
- 所属と背番号が見えていて、同じ所属に同じ背番号の記憶の選手がいれば、距離を確かめずに、その選手とする。
- それ以外は、動ける距離の中で最も近い記憶の選手とする。背番号が食い違う同じ所属の選手は除く。比べる組み合わせは、次の 5 つである。
  - 所属の見えた選手と、(1) 同じ所属の選手、(2) 所属不明の選手
  - 所属の見えない選手と、(3) 味方、(4) 敵、(5) 所属不明の選手
- 動ける距離は、`選手のタイプの realSpeedMax() × (1 + player_rand) × 使う位置の古さ [サイクル] + 1.0 + 見えた距離の誤差 × 2.0` である。記憶の位置には、見た位置と聞いた位置の新しいほうを使い、聞いた位置を使うときは 2.0 m を足す。
- 所属が見えていない選手は、対応した記憶の選手がいたリストの所属になる。味方と敵の間の対応は作らない。

照合を決める処理は、先に処理した選手の更新の結果に依存しない。見えた選手どうしの関わりは、「記憶の選手がすでに取られているか」だけである。このため、すべての対応を先に決め、後でまとめて適用しても、同じ結果になる (10 章で確かめた)。

**聴覚**

| | ゴールキーパーとして聞いた敵 (`updateGoalieByHear()`) | 背番号で聞いた選手 (`updatePlayerByHear()`) |
|---|---|---|
| 複数の報告 | 位置と体の向きを平均し、1 人として扱う | 聞いた順に 1 つずつ処理する |
| 距離を確かめない対応 | 敵のリストで、ゴールキーパーの印のある最初の選手。その選手の位置と体の向きがいま見えていれば、何も更新しない | 同じ所属で、同じ背番号の選手 |
| それがないとき | 背番号のない敵と、所属不明の選手のうち、最も近い選手。相手のペナルティエリアの中の選手に限る | 背番号のない同じ所属の選手と、所属不明の選手のうち、最も近い選手 |
| 距離の上限 | 位置の古さ × `default_player_speed_max` + 自分からの距離 × 0.06 | 位置の古さ × 1.2 + 自分からの距離 × 0.06 |
| どれもないとき | 新しい敵を作る | 新しい選手を作る |

- 距離が等しいときは、先に比べた選手にする (所属のわかるリストが先、所属不明のリストが後)。視覚の照合 (2.3 の Q2) とは違う。
- 自分からの距離には、前に行動を決めたときの値を使う。
- 背番号で聞いた選手には、ゴールキーパーの照合の結果を反映したリストを使う。このため、2 つの照合を 1 回にまとめると、結果が変わる場合がある。

### 2.3 今の照合の癖

書き誤りか、意図したものかがわからない点が 4 つある。この計画では、動作を変えない (D9)。行番号は `rcsc/player/world_model.cpp` のものである。

| # | 癖 | 場所 | この計画での扱い |
|---|---|---|---|
| Q1 | 見た位置と聞いた位置の古さが等しいとき、所属の見えない選手と味方の組 (3) だけ、聞いた位置を使う (`<=`)。ほかの 4 つの組は、見た位置を使う (`<`)。この形が入った 2011-06 より前の 2009-06 から、味方はほかの選手の位置も声で伝えるようになっており、「聞いた位置は、喋った本人の位置である」という前提は成り立たない | 3453 行と、3168・3228・3394・3512 行 | 今のまま移す。喋った本人の位置を強く信頼することは、todo.md に記録する (§8) |
| Q2 | 最も近い距離が、2 つ以上のリストで完全に等しいと、どちらにも対応させず、新しい選手を作る | 3284・3306・3569・3590・3612 行 | 今のまま移す |
| Q3 | 距離の上限が `10.0 * 10.0` (3137・3138 行) と `100.0` (3374〜3376 行) で、2 乗していない距離と比べている。10 m のつもりだったと思われるが、100 m として働く。普段は動ける距離のほうが短いので、影響しない | 左に書いた行 | `100.0` と書く (値は同じ)。上限の調整は todo.md に記録する (§8) |
| Q4 | 所属不明のリストの選手とは、背番号の食い違いを確かめない | 3220〜3276 行 | 今のまま移す。見直しは todo.md に記録する (§8) |

### 2.4 照合の近くにある不具合

どれも前からあるもので、切り出しとは別の問題である。B1〜B4 と B8 は、照合を差し替えると起きやすくなるか、利用者への約束に関わる。B5〜B7 と B10 は、選手の情報の誤りである。B9 は、B3 の原因の 1 つが、照合の外にも及ぶものである。B9 と B10 は、B1〜B8 を直す間に見つけた。B11 は、Phase 4 の確かめの間に見つけた。B1〜B10 は Phase 2 で、B11 は Phase 5 で直す (D5、D7、D10、D14、D17)。行番号は、断りがなければ `rcsc/player/world_model.cpp` のものである。

| # | 不具合 |
|---|---|
| B1 | 選手を確かさの順に並べる `PlayerPtrAccuracySorter` (281 行) が、ゴールキーパーどうしの比較で、どちらが先でも真を返す。1 つのチームのリストに、ゴールキーパーが 2 人以上いて、選手が 17 人以上になると、並び方によっては `std::sort()` が範囲の外を読む (GCC では、異常終了と、終わらないループの両方を確かめた)。今の照合ではまれだが、対応をあまり作らない照合では起きやすい |
| B2 | 見えた選手から作った `PlayerObject` の、`card()` と `lastSeenMoveAccuracy()` の値が初期化されない (`abstract_player_object.cpp` の 88 行のコンストラクタ)。`lastSeenMove()` も、もう 1 つのコンストラクタの `INVALIDATED` ではなく、(0, 0) になる |
| B3 | fullstate で作った選手は、次に行動を決めるまで `playerTypePtr()` が null である。登録のないタイプの選手は、いつも null である。その選手と距離を比べる視覚メッセージが届くと、照合が null を参照して異常終了する |
| B4 | 行動を決めた後に、同じサイクルの視覚メッセージが届き、ボールを蹴れる選手が消えると、次の `update()` (779〜791 行) が、消えた選手を読む。選手を消すのは、`checkGhost()` と人数の制限である。今の照合では、乱数で作った試合のこの場面の 0.2 % で起きた。対応をあまり作らない照合では、約 20 % で起きた |
| B5 | `updateGoalieByHear()` は、所属不明の選手を敵のゴールキーパーと判断しても、敵のリストへ移さない。所属不明のリストに、敵の所属を持つ選手が残り、`theirPlayer()` や `getTheirGoalie()` で見つからない |
| B6 | `update()` (823 行) と `updateAfterFullstate()` (1277 行) は、`PlayerObject::id()` の番号を 0 に戻す。fullstate では選手が残るので、2 人の選手が同じ番号になることがある。番号は、すべての `WorldModel` が共有する静的な変数で作るので、ほかの `WorldModel` (`debug_fullstate` を使うときの `M_fullstate_worldmodel`) の更新も、`M_worldmodel` の番号に影響する |
| B7 | `PlayerObject::update()` が `M_seen_vel_count` を増やさない。`seenVelCount()` は、速度を 1 度見た後は、何サイクル経っても 0 のままである |
| B8 | 行動を決めた後に fullstate のメッセージが届くと、`updateAfterFullstate()` (1278 行) が、所属不明の選手を消す。ボールを蹴れる選手がその中にいると、B4 と同じく、次の `update()` が消えた選手を読む。同じメッセージで新しく作った選手が同じアドレスに置かれて、別の選手を蹴れる選手と間違えることもある (20 m 先の敵になる例を確かめた) |
| B9 | 選手のタイプが `PlayerTypeSet` に登録されていないと、`AbstractPlayerObject::setPlayerType()` (`abstract_player_object.cpp` の 131 行) が `playerTypePtr()` を null にする。行動を決めるときに、`updateTheirDefenseLine()` (4598 行)、`updatePlayersCollision()` (1061〜1091 行)、`estimateMaybeKickableTeammate()` (4209 行)、`updateLastKicker()` (5139 行) が null を参照して、異常終了する。サーバの `player_type` のメッセージが届かなかったタイプが使われると起きる |
| B10 | 見えた選手から `PlayerObject` を作るコンストラクタ (`player_object.cpp` の 72 行) が、見えた速度を `vel()` と `velCount()` だけに入れる。`seenVel()` は (0, 0)、`seenVelCount()` は 1000 のままになる。`updateBySee()` は、4 つとも設定する |
| B11 | 1〜11 以外の背番号を確かめずに、選手に入れる。行動を決めるときの `updatePlayerStateCache()` (3903・3914 行) と、過去の状態を作る `WorldState` (`world_state.cpp` の 87・99 行) は、`Unum_Unknown` でなければ、背番号を大きさ 12 の配列の添字に使う。12 以上や -2 以下では、配列の範囲の外に書く。0 では、`ourPlayer()` と `theirPlayer()` が、範囲の外の番号に対して、null ではなくその選手を返す。背番号は、利用者の `Localization` が付けた値か、視覚メッセージの値 (`visual_sensor.cpp` の 824 行) である。サーバは 1〜11 だけを送るので、標準の位置推定では起きない |

ほかに、人数の制限の `total_count > 25` (3050 行) に、古いコメント `//11 * 2 - 1 )` が残っている。1.2.1 までの上限 21 の式で、1.3.0 で上限だけが 25 になった。

### 2.5 差し替えの前例

| | `Localization` | `InterceptSimulatorSelf` |
|---|---|---|
| 設定 | `WorldModel::setLocalization( std::shared_ptr )` | `WorldModel::setInterceptSimulator( std::shared_ptr )` |
| 既定を作る所 | `PlayerAgent::initImpl()` | `InterceptTable` のコンストラクタ |
| null を渡したとき | `WorldModel::init()` が失敗する | 既定に戻る |
| 引数 | `const WorldModel &` と、見えた情報 | `const WorldModel &` と、予測の上限 |

`Localization` は、利用者が自分の `initImpl()` で、`PlayerAgent::initImpl()` を呼んだ後に設定することを想定している。コンストラクタで設定すると、後で呼ばれる `PlayerAgent::initImpl()` が既定で上書きする。

`LocalizationDefault` は、作るときに `ServerParam` の `goal_width` を読む (`rcsc/player/object_table.cpp` の 72 行)。`initImpl()` はサーバへ接続する前に動くので、サーバの値は反映されない。サーバの値を使うには、`handleServerParam()` の中で `setLocalization()` を呼ぶ (D12)。既定の作り方は、todo.md に記録する (§8)。

### 2.6 使われていない 2012 年の試作

`rcsc/player/player_object_updater.h`・`.cpp` は、別のアルゴリズムを試した 2012 年のコードで、ビルドに入っていない。`localizePlayers()` の先頭の `#if 0` が、これに切り替える。`.cpp` は、`localizePlayer()` の引数が今の `Localization` と合わず、文法の誤りもあるので、コンパイルできない。`#if 0` の分岐も、ヘッダを読み込んでおらず、有効にしてもコンパイルできない。

### 2.7 `docs/todo.md` の項目の見直し

| 項目 | 判断 | 理由 |
|---|---|---|
| 選手の照合を `WorldModel` から分ける (2026-12-23) | 対応する (Phase 1〜5)。この計画書と Phase を書き足し、チェックは Phase 5 のコミットで入れる | この計画の対象である |
| チェック済みの 2 項目 (`PlayerAgent` などの所有を受け取る API、`clone()` の戻り値) | 消した (2027-01-02) | 対応した Issue (https://github.com/helios-base/librcsc/issues/182 、https://github.com/helios-base/librcsc/issues/184 ) が閉じている |
| ほかの項目 | 残す | この計画と関わらない |

足す項目は §8 に書く。

## 3. 決定事項

### 3.1 メンテナの決定

| # | 決定 | 決めた日 | いつ決めたか |
|---|---|---|---|
| D1 | 選手の照合を `WorldModel` から切り分ける | 2027-01-01 | 計画の依頼 |
| D2 | 照合のアルゴリズムを、利用者が独自の実装に置き換えられるようにする | 2027-01-01 | 計画の依頼 |
| D3 | 差し替えられる範囲は、対応の決定だけにする。更新や削除は、別のモジュールとして考える | 2027-01-01 | 計画の確認 |
| D4 | 2012 年の試作 `player_object_updater.h`・`.cpp` を削除する | 2027-01-01 | 計画の確認 |
| D5 | B1〜B4 を、この計画で直す | 2027-01-01 | 計画の確認 |
| D6 | 名前は `PlayerMatcher`、`PlayerMatcherDefault`、`setPlayerMatcher()` とする | 2027-01-01 | 計画の確認 |
| D7 | B5、B6、B7 を、この計画で直す。人数の制限の選び方は todo.md に残し、誤ったコメントだけを直す | 2027-01-01 | 計画の確認 |
| D8 | 聴覚の照合の分離も、この計画に入れる | 2027-01-01 | 計画の確認 |
| D9 | この計画では、`PlayerMatcher` への分離と移植だけを行う。今まで動いていたものは、明らかな不具合を除いて、極力変えずに移す。Q1〜Q4 の見直しや、喋った本人の位置を強く信頼する工夫など、アルゴリズムの改良は、別の計画で行う | 2027-01-02 | 計画の確認 |
| D10 | B8 を、この計画で直す | 2027-01-02 | 計画の確認 |
| D11 | 見た情報と聞いた情報を、意思決定の直前にまとめて統合する仕組みは、別の計画にする | 2027-01-02 | 計画の確認 |
| D12 | `setLocalization()` は、`initImpl()` で設定する想定のままにする。サーバの値を使うときは `handleServerParam()` から呼ぶのが正しいので、これを todo.md に書く | 2027-01-02 | 計画の確認 |
| D13 | B7 の修正で影響を受ける helios の条件の見直しを、helios の追従 Issue にする | 2027-01-02 | 計画の確認 |
| D14 | B1〜B8 を直す間に見つけた 3 つの問題のうち、B9 と B10 を、この計画で直す。背番号の推定が、聞いたゴールキーパーの `goalie()` を false に戻す問題は、todo.md に残す | 2027-01-02 | Phase 2 の途中 (B8 を直した後) |
| D15 | 聴覚の照合の結果が今と変わる場面 (3.3) を受け入れる。`Localization` が所属の見えない選手に背番号を付け、その選手が見えたサイクルに 2 つ以上の報告を聞いた場合に限る | 2027-01-02 | Phase 4 の初め |
| D16 | 聴覚の照合の前に既定のタイプを設定することで、結果が変わる場面 (S20) を受け入れる | 2027-01-02 | Phase 4 の実装の後 |
| D17 | B11 を、この計画の Phase 5 で直す | 2027-01-02 | Phase 5 の初め |

### 3.2 設計上の判断 (Claude)

| # | 判断 | 理由 |
|---|---|---|
| S1 | 差し替えられるのは、対応の決定だけにする。位置推定、選手の更新 (`updateBySee()`、`updateByHear()`)、リストの間の移動、生成、人数の制限、タイプの設定、幽霊の確認は、`WorldModel` が行う | 依頼は照合のアルゴリズムの置き換えで、これで足りる。3 つのリストを利用者に渡す形 (2012 年の試作の形) とも比べた。位置の平滑化や独自の削除もできるが、利用者が更新、移動、生成の順と、`WorldModel` が持つポインタの決まりを守る必要がある。広い範囲の差し替えは、後から別のインターフェースとして足せる。初めに広く公開すると、後で狭めることはできない |
| S2 | 視覚の照合の 1 回の呼び出し (`matchSeen()`) に、見えた選手の全員と、記憶の選手の全員を渡す。結果は、見えた選手の番号と記憶の選手の番号の組で受け取る | 1 人ずつ渡す形では、全体で最もよい組み合わせを求めるアルゴリズムを書けない。ポインタや新しい `PlayerObject` で返す形では、知らないポインタや重複の確かめが要り、`PlayerObject::id()` の番号も変わる |
| S3 | 結果は `Assignment` クラスに `assign()` で記録する。範囲の外の番号、すでに組のある選手、味方と敵の組は受け付けず、false を返して数える。`WorldModel` は、受け付けなかった組があれば、1 回の呼び出しにつき 1 行だけ `std::cerr` に出す。受け付けた組は使う | `Assignment` は正しい組だけを持つので、`WorldModel` は、適用する前に結果を確かめなくてよい。利用者は、`canAssign()` で先に確かめられる。1 組ごとに出すと、1 回で数百行になることがある。味方と敵の組を作らないのは、今と同じである。後から許すことはできるが、後から禁じると利用者が壊れる |
| S4 | 視覚の照合の結果の適用は、見えた選手の順に、1 つのループで行う。対応があれば `updateBySee()` で更新して要素を移し、なければ作る。リストの要素はコピーしない | 更新と生成を分けると、リストの順が変わり、後の処理 (距離が等しいときの選び方など) の結果が変わる。行動を決めた後に視覚メッセージが届くと、ほかのメンバが要素へのポインタを持っているので、要素の場所も変えられない |
| S5 | 照合の関数の最初の引数で、`const WorldModel &` を渡す。既定の照合は、これを使わない | `Localization` と `InterceptSimulatorSelf` に揃える。時刻、ボール、試合の状態、聴覚の情報を使う照合を書ける。後から引数を足すと、利用者の実装がコンパイルできなくなる。既定の照合が使うのは入力と `ServerParam` だけなので、テストでは、初期化していない `WorldModel` を渡せばよい。呼び出しの時点で空の値と古い値は、ヘッダのコメントに書く (4.3.1) |
| S6 | `WorldModel::setPlayerMatcher( std::shared_ptr< PlayerMatcher > )` で設定する。既定 (`PlayerMatcherDefault`) は、`WorldModel` のコンストラクタが作る。null を渡すと、既定に戻る。`WorldModel::init()` と `PlayerAgent` は変えない | 引数の型は、`WorldModel` のほかの設定 (`setLocalization()`、`setInterceptSimulator()`、`setAudioMemory()`) に揃える。既定を `WorldModel` が作れば、利用者は、エージェントのコンストラクタでも `initImpl()` でも設定できる (2.5)。照合を行うのは `M_worldmodel` だけで、`M_fullstate_worldmodel` への設定は要らない |
| S7 | 既定の視覚の照合は、今と同じく、見えた選手を順に 1 回だけ見る。似た 5 つのループは、1 つの関数にまとめる。利用者が部品として使えるように、`assign_same_unum()` (同じ背番号の組を作る) と `movable_distance()` (動ける距離の中なら距離、外なら無限大を返す) を、公開の静的関数にする | 背番号の組を先にすべて作る形は、`Localization` が背番号を書き換える場合に、今と違う結果になる (10 章)。部品がないと、利用者は 4 つの定数と式を写すことになる。距離の計算だけを仮想関数にして、利用者に上書きさせる形は採らない。距離が等しいと新しい選手を作る決まり (Q2) と、背番号の組では距離を使わないことが、上書きする利用者に伝わりにくいためである。後から足すことはできる |
| S8 | 2.3 の 4 つの癖は、そのまま残す (D9)。コードのコメントとテストで、残していることを示す | 一緒に直すと、「挙動が変わらない」ことを、前後の比較で確かめられなくなる |
| S9 | B1〜B10 を、切り出しの前に直す。直し方は 4.2.1 に書く | B1、B4、B8 を残すと、正しい使い方の差し替えで、エージェントが止まったり、解放したメモリを読んだりする。B2 を直すと、切り出しの前後で、選手のすべての値を比べられる。B3 を直すと、`playerTypePtr()` が null でないことを、利用者に約束できる。B5 を直すと、所属不明のリストの選手が所属を持たないので、利用者への説明が簡単になる。B6 を直すと、状態を持つ照合が `id()` で選手を見分けられる |
| S10 | 今の挙動を固定するテストを、ライブラリを変える前に足し、後の Phase では期待する値を変えない。位置推定には、決まった座標を返すテスト用の `Localization` を使う | 修正と切り出しの前後で同じテストが通ることが、挙動が変わらないことの根拠になる。不具合 B1〜B10 に関わる場面は、このテストに入れず、Phase 2 で別のケースとして足す。`LocalizationDefault` は、自分の位置の推定に乱数を使い、その値が GCC と Clang で違うので、期待する値に使えない |
| S11 | すべての見えた選手の位置推定を先に済ませ、その後で照合する | 照合に全員を 1 回で渡すために要る。利用者の `Localization` が `localizePlayer()` の中で `teammateObjects()` などを読むと、今は処理の途中のリストが見え、分けた後は完全なリストが見える。`LocalizationDefault` と helios の `LocalizationPFilter` は読まない。リリースノートに書く。(2027-01-02、Phase 3) B3 のタイプの設定も、位置推定の後になった。fullstate で作った選手の `playerTypePtr()` は、次に行動を決めるまで、`localizePlayer()` の中では null のことがある (`playerTypePtr()` のコメントのとおり)。これもリリースノートに書く |
| S12 | 見えた選手の所属は、`Localization::PlayerT::side_` に入れて渡す。`WorldModel` が、`localizePlayer()` の後に設定する | `side_` は今もあるが、ビルドされるコードには、使う所がない。新しい型が要らない。後に設定すれば、利用者の `Localization` が書いた値に影響されない |
| S13 | 状態を持つ照合のための `reset()` は、設けない。聴覚の照合の差し替えも設けないとしていたが、2027-01-02 に、設けることに変えた (D8、S14〜S17) | `reset()` は、使う人がまだいない。既定の実装を持つ仮想関数は、後から足しても利用者は壊れない |
| S14 | 聴覚の照合 (`matchHeard()`) にも、聞いた選手をまとめて渡し、視覚の照合と同じ `Assignment` で結果を受け取る。`WorldModel` は、ゴールキーパーとして聞いた敵、背番号で聞いた選手の順に、別々に呼ぶ | 1 人ずつ渡す形も作って比べた。コードの量はほぼ同じで、まとめて渡すほうが、聞いた選手の全員を見て決められ、視覚の照合と同じ書き方になる。2 つを 1 回にまとめないのは、結果が変わる場合があるためである (2.2) |
| S15 | `matchSeen()` と `matchHeard()` の両方を純粋仮想関数にし、既定の実装は、両方とも `PlayerMatcherDefault` に置く。片方だけを差し替える利用者は、`PlayerMatcherDefault` を継承する | 「抽象クラスには実装がなく、既定は `PlayerMatcherDefault` にある」という 1 つの決まりで済む。片方だけに既定の実装を持たせると、どちらを書けばよいかがわかりにくい |
| S16 | 照合の関数が呼ばれる時点と、1 サイクルに呼ばれる回数は、約束しない。ヘッダのコメントにも、そう書く | 意思決定の直前に統合する仕組み (D11) を後で作ると、`matchSeen()` を呼ぶ時点が変わる。初めから約束しなければ、利用者の実装は壊れない |
| S17 | ゴールキーパーの報告の平均、同じ背番号の複数の報告の扱い、いま見えているゴールキーパーを更新しない決まりは、`WorldModel` に残す。`matchHeard()` には、1 人の選手につき 1 つの要素を渡す | 対応の決定ではなく、更新の決まりである。1 人に 2 つの要素があると、片方を「すでに組のある選手」として断ることになる |
| S18 | `PlayerObject::reset_player_count()` は、公開のまま残し、ライブラリからは呼ばない。ヘッダのコメントに、テスト用と書く | 番号を決まった値から始められるので、テストで `id()` を比べられる |
| S19 | 登録のないタイプの代わりに、味方と敵のどちらでも、既定のタイプ (`Hetero_Default`) を使う。`setPlayerType()` の 1 か所で決める (B9) | 既定のタイプは、いつも登録されている。1 か所で決めれば、null を参照する 4 つの関数と、聴覚で設定する所を、まとめて直せる。`theirPlayerType()` は、敵の登録のないタイプに `Hetero_Unknown` のタイプを返すので、`theirPlayer()` の `playerTypePtr()` とは `id()` が違う。ただし、`Hetero_Unknown` のタイプが最も速いタイプになるのは、すべてのタイプが登録されたときである。`player_type` のメッセージが届かなかったときは、既定のタイプの写しのままなので、能力の値は同じである。このため、合わせない |
| S20 | 聴覚の照合の前にも、タイプのない記憶の選手に、既定のタイプを設定する (4.3.1 の `collectMemoryPlayers()` を使う)。 | `matchHeard()` でも、`playerTypePtr()` が null でないことを利用者に約束できる (S9)。切り出しの前は設定しなかったので、次の場面だけで、敵がボールを蹴れるかどうかの判定が変わることがある: fullstate で作られた選手がいて、そのサイクルに行動を決めず、次のサイクルに視覚メッセージが届かず、誰かの位置を聞いた。この判定は、タイプがなければ距離の余裕を使わず、タイプがあれば使う。視覚メッセージが届いた場合は、B3 の修正から、既定のタイプで判定している。fullstate を送る設定のサーバでだけ起きる |
| S21 | 背番号の範囲は、位置推定の結果を受け取る `localizeSeenPlayers()` の 1 か所で確かめる。1〜11 と `Unum_Unknown` 以外は `Unum_Unknown` に変え、選手は捨てない。視覚メッセージ 1 回につき 1 行だけ `std::cerr` に出す (B11) | 背番号のもう 2 つの入り口 (聴覚と fullstate) は、前から範囲を確かめている。配列に書く 2 か所で確かめるより、入り口で確かめるほうが、利用者の照合にも正しい範囲の背番号を渡せる。位置は正しいので、選手を捨てる必要はない。`Localization` が、番号の見えない選手のすべてに 0 を入れるような誤りでは、1 人ごとに出すと、1 サイクルに 20 行を超えることがある |

### 3.3 Phase の初めに決めること

| Phase | 決めること | 案 |
|---|---|---|
| 4 | 4.4.1 の設計で、結果が今と変わる場面を受け入れるか。`Localization` が、所属の見えない選手に背番号を付け、その選手が見えたサイクルに 2 つ以上の報告を聞いた場合だけ変わる。次の 2 つの例では、`Localization` が (20, 0) の所属不明の選手に 1 番を付ける。(1) 敵の 5 番を (20, 0) に、敵の 1 番を (40, 0) に聞く。今は、5 番の報告を反映した選手が 1 番のまま敵になり、次の報告は「同じ 1 番」としてその選手に反映される。4.4.1 の設計では、2 つの報告の対応を先に決めるので、1 番の選手がもう 1 人できる。(2) 敵の 5 番を (20, 0) に 2 回聞く。今は、最初の報告を反映した選手が 1 番のまま敵になり、次の報告に対応する選手がないので、5 番の選手がもう 1 人できる。4.4.1 の設計では、2 つの報告を 1 つの要素にまとめるので (S17)、できない。`LocalizationDefault` と helios の `LocalizationPFilter` は、背番号を付けない | 受け入れる。今の結果にも、5 番と聞いた選手が 1 番になる誤りがあり、正しい対応はどちらの形でも得られない。同じ結果にするには、1 人ずつ反映してから次を照合する必要があり、聞いた選手の全員を見て決める照合を書けなくなる (S14)。**受け入れることに決めた (D15)** |

## 4. 設計

### 4.1 Phase 1: 今の挙動を固定するテスト

#### 4.1.1 設計

- `rcsc/player/test_world_model_players.cpp` (`run_test_world_model_players`) を足す。公開の API だけを使う。ケースは、6.1 の Phase 1 の行のものである。
- 場面は、1 行の文字列で書く。結果も、`WorldModel` が持つ選手を 1 行の文字列にして比べる。例:

  ```cpp
  // 1 サイクル目に、背番号の見えない敵を (20, 0) に見る。2 サイクル目に、2.59 m か 2.61 m 離れた所に見る
  { "o(20,0) | o(22.59,0)", "o#1(22.59,0)" },
  { "o(20,0) | o(22.61,0)", "o#1(20,0)s1 o#2(22.61,0)" },
  // 1 サイクル目に、味方の 3 番と敵の 5 番を見る。2 サイクル目に、2 人の位置を聞く (16 は敵の 5 番)
  { "t3(40,0) o5(30,0) | h3(-30,20) h16(-30,-20)", "t3#2(-30,20)s1h0 o5#1(-30,-20)s1h0" },
  ```

  `|` はサイクルの区切り、`t`・`o`・`u` は味方・敵・所属の見えない選手、`h` は聞いた選手である。結果では、`#` の後が `id()`、`s` と `h` の後が、見た位置と聞いた位置の古さである (いま見えた `s0` と、聞いていない `h` は省く)。`id()` で、記憶のどの選手に対応したか、新しく作られたかがわかる。
- 文字列を解釈して `WorldModel` に渡すクラスと、テスト用の `Localization` は、`rcsc/player/detail/test_player_scene.h` に置く (インストールしない。`Makefile.am` の `noinst_HEADERS` に足す)。Phase 2〜5 のテストも使う。
  - テスト用の `Localization` は、`see` の距離と方向の数値を、そのまま自分からの相対座標として読む (距離は 100 を足して渡す。視覚メッセージの距離は負にできないため)。位置推定の誤差が入らないので、しきい値のすぐ内側と外側や、距離が等しい場合を、正確に作れる。
  - ボールの位置も返す。ボールの位置が有効でないと、行動を決めるときの選手の更新が行われないためである。
- 進め方
  1. 各ケースの初めに、`PlayerObject::reset_player_count()` を呼ぶ。`WorldModel` は、1 つずつ順に作る (`id()` の番号を共有するため)。
  2. `updateGameMode()` で PlayOn にする (BeforeKickOff では、`update()` が選手をすべて消す)。
  3. `sense_body` と `see` の文字列を `BodySensor` と `VisualSensor` に読ませ、`updateAfterSenseBody()` と `updateAfterSee()` を呼ぶ。`ActionEffector` は、空の `PlayerAgent` の派生クラスから取る (`run_test_debug_client` と同じ)。
  4. 聞いた情報は、`setAudioMemory()` で渡した `AudioMemory` に書き、`updateJustBeforeDecision()` で反映する。
- `docs/build.md` のテストの一覧に足す。一覧から漏れている `run_test_player_agent` の行も足す。

#### 4.1.2 実装 (2027-01-02)

- `run_test_world_model_players` を足した。ケースは 33 個である。計画を作ったときの 25 個に、`testSeenPlayerRand`、`testSeenValues`、`testSeenLocalization`、`testSeenObject`、`testHeardBody`、`testHeardType`、`testHeardGuessedNumber`、`testKickable` の 8 個を足し、初めからあるケースの場面も増やした (6.1)。25 個のケースでは見つからない変更を探し、後の Phase で書き換える処理に関わるものを選んだ。
- 計画から決めたこと
  - 各ケースの初めに `PlayerTypeSet::instance().clear()` を呼び、既定のタイプだけにする。背番号のない敵と、所属不明の選手には、最も速いタイプが使われるので、タイプを生成したままにすると、動ける距離の上限が変わる。タイプの要るケースだけ、`generate( 5 )` で生成する。
  - 行動を決めるときは、`updateJustBeforeDecision()` の後に `updateJustAfterDecision()` も呼ぶ (`PlayerAgent` と同じ)。
  - 場面の文字列の単語は、正規表現で確かめ、誤りがあれば例外を投げる。同じサイクルの 2 回目の視覚メッセージは、`see` と書いて始める。書き誤りで、別の場面を確かめてしまうのを防ぐためである。
  - 聞いた選手の体の向きを書けるようにした (`h16(20,0,30)`、`hg(48,0,30)`)。
  - 人数の制限の場面では、確かさの等しい選手が残る境目に来ないようにした。`std::sort()` は、等しい要素の順を決めていないためである。
- 確かめたこと (コンパイラは GCC 13.3 と Clang 18.1.3)
  - ライブラリのソースに差分はない。
  - CMake のビルドは GCC と Clang で警告 0 件で、CTest が 41 件中 41 件通った。Autotools (GCC) も警告 0 件で、`make check` と `make distcheck` が 35 件中 35 件通った。`test_player_scene.h` はインストールされない。
  - 33 個のケースは、1 つずつ別のプロセスで動かしても、逆の順に動かしても通る。
  - 計画を作ったときの確かめ用のコード (B1〜B8 の修正と、2 つの照合の切り出しを含む) でも、期待する値を変えずに 33 個が通る。
  - 6.2 の 1 の確かめでは、計画を作ったときの 105 種類の変更を、すべて見つけた。さらに 349 種類を試し、280 種類を見つけた。見つけなかった 69 種類は、次のとおりである。

    | 数 | 変更 | 扱い |
    |---|---|---|
    | 30 | 結果が変わらないもの。B2 か B5 の場面か、同じサイクルに 2 回行動を決めたときだけ変わるものを含む | 足さない。B2 と B5 の場面は Phase 2 で足す |
    | 34 | 照合の前後の処理: 衝突、止まった時計、幽霊の細かい条件、背番号とゴールキーパーの推定、キックオフとゴールの後の消去、カードの値、fullstate のタイプとカード、前のサイクルに蹴れた選手、`seeTime()`、位置推定に失敗したときのタイプの設定 | 足さない。この計画では変えない処理である |
    | 2 | 距離の上限 100 m (Q3) を外したもの | Phase 3 の M3 で確かめる |
    | 3 | `Localization` が所属の見えない選手に背番号を付ける場合だけ変わるもの | 足さない。Phase 4 の初めに決める (3.3) |

  - AddressSanitizer と UndefinedBehaviorSanitizer を付けると、報告は B2 の `card()` の未初期化の値だけで、33 個が通る。

### 4.2 Phase 2: 照合の周りの不具合の修正

#### 4.2.1 設計

B1〜B10 を、1 つずつ別のコミットで直す。それぞれ、直した動作を確かめるケース (6.1) と、リリースノートの項目を足す。

- B1: `PlayerPtrAccuracySorter` で、ゴールキーパーかどうかが違うときだけ、ゴールキーパーを先にする。ゴールキーパーどうしは、ほかの選手と同じ決まりで比べる。
- B2: 3 つのメンバを、もう 1 つのコンストラクタと同じ値 (`NO_CARD`、`INVALIDATED`、1000) で初期化する。
- B3: 照合の直前に、`playerTypePtr()` が null の選手に、`Hetero_Default` のタイプを設定する。`updateBySee()` がタイプのない選手に使う値と同じなので、変わるのは、今は異常終了する場合だけである。`updateAfterFullstate()` の最後で `updatePlayerType()` を呼ぶ案は、ボールを蹴れる選手の判定が変わるので採らない (10 章)。
- B4: `M_kickable_teammate` と `M_kickable_opponent` が、3 つのリストのどの要素も指していなければ、null に戻す private の関数 `clearRemovedKickablePlayers()` を足し、`updateAfterSee()` の最後で呼ぶ (ポインタの値だけを比べ、中は読まない)。`checkGhost()` と人数の制限のどちらで消えた場合も、1 か所で扱える。次のサイクルでは、前のサイクルに蹴れる選手がいなかったものとして扱う。
- B5: 選んだ選手が所属不明のリストにいたら、`splice()` で敵のリストの最後へ移す (`updatePlayerByHear()` と同じ)。タイプは、すでに知っているゴールキーパー、選んだ選手、新しく作った選手の 3 つの経路のすべてで、`updatePlayerType()` と同じ決まり (背番号がわかれば `M_their_player_type`、わからなければ `Hetero_Unknown`) で設定する。設定しないと、そのサイクルのボールを蹴れる選手の判定 (`updatePlayerStateCache()`) が、前のタイプで行われ、その結果を使う `ballReachStep()` も変わる。
- B6: `reset_player_count()` の呼び出しを、2 か所 (823 行と 1277 行) とも消す。番号は増え続け、`int` の上限に達したときだけ 1 に戻る。
- B7: `PlayerObject::update()` に、`M_seen_vel_count = std::min( 1000, M_seen_vel_count + 1 );` を足す。
- B8: `updateAfterFullstate()` で所属不明の選手を消した直後に、`clearRemovedKickablePlayers()` を呼ぶ。新しい選手を作る前に確かめるので、同じアドレスに置かれた別の選手と間違えない。
- B9: `AbstractPlayerObject::setPlayerType()` で、タイプが登録されていなければ、`Hetero_Default` のタイプを設定する (S19)。タイプが登録されていれば、何も変わらない。B3 の、照合の直前の設定は残す (fullstate で作った選手は、まだ `setPlayerType()` が呼ばれていない)。
- B10: コンストラクタで、見えた速度を `M_seen_vel` と `M_seen_vel_count` にも入れる (`updateBySee()` と同じ)。
- 人数の制限の古いコメント `//11 * 2 - 1 )` は、B1 のコミットで消す。

#### 4.2.2 実装 (2027-01-02)

4.2.1 のとおりに直し、それぞれに、`run_test_world_model_players` のケースと、リリースノートの項目を足した。計画から決めたことと、確かめたことだけを書く。

- B1: `testManyGoalies` では、人数のほかに、ゴールキーパーがほかの選手より先に消されないことと、ゴールキーパーどうしもほかの選手と同じ決まりで比べることを確かめる。直す前のライブラリでは、`std::sort()` が終わらない。
- B2: `lastSeenMove()` の値は (0, 0) から `INVALIDATED` に変わる。helios-base と helios に、この値を読む所はない。
- B3: fullstate で作った選手は、次に行動を決めるときにタイプが入るので、null が使われるのは照合だけである。登録のないタイプの選手は、行動を決めるときにも null が使われるので、B3 を直しただけでは、そこで異常終了した (敵が見えなくなると、`updateTheirDefenseLine()` が落ちることを確かめた)。照合の外の問題なので、`docs/todo.md` に記録し、その後に B9 で直した (D14)。
- B4: `testLostKickable` では、蹴れる味方と敵のうち片方だけが消えたときに、残ったほうが変わらないことも確かめる。
- B5: `testHeardGoalieOfUnknownPlayers` では、知っているゴールキーパー、背番号のない敵、所属不明の選手、新しい選手の 4 つの場合に、そのサイクルに変わったタイプで、ボールを蹴れる選手が決まることも確かめる。敵のリストへ移した選手は、背番号の推定 (`estimateUnknownPlayerUnum()`) の対象になる。推定は、ゴールキーパーに背番号を付けるときに `goalie()` を false に戻すことがあり、次にゴールキーパーとして聞くと、同じ場所に 2 人目の敵ができる。聴覚で新しく作ったゴールキーパーでは前から起きるもので、条件が狭いので、変えずに `docs/todo.md` に記録した (D14)。
- B6: 番号は、`PlayerObject` の private の静的関数 `next_id()` で作る。`id()` のコメントに、選手が `WorldModel` にいる間は変わらず、別の選手に使い回されないことを書いた。
- B7: B7 を直しただけでは、初めて見えた選手は、速度が見えても、`seenVel()` が (0, 0)、`seenVelCount()` が 1000 のままだった (`PlayerObject` のコンストラクタが設定していなかった)。B7 とは別に前からあるもので、`docs/todo.md` に記録し、その後に B10 で直した (D14)。
- B8: `testLostKickableByFullstate` では、新しい選手が敵の場合と味方の場合を確かめる。
- B9: 登録のないタイプの場面を、B3 の `testNoPlayerType` から、新しいケース `testUnregisteredType` へ移した。期待する値は、タイプが null の印 (`?`) のないものに変わった。視覚の照合に加えて、行動を決めるときに前は異常終了した場面 (`updateTheirDefenseLine()` と `estimateMaybeKickableTeammate()`) と、聞いた選手を確かめる。`playerTypePtr()` のコメントに、null になる場合を書いた。
- B10: `testNewPlayerVelocity` では、速度が見えた新しい選手の `seenVel()`、`seenVelCount()`、`velCount()` が、前から記憶にいて速度が見えた選手と同じになることと、速度が見えなければ今までの値のままであることを確かめる。この修正で、捕球の予測が変わることがある (4.6)。予測が、何サイクル前に見た速度でも使うことは、前から記憶にいた選手にも前からある癖なので、変えずに `docs/todo.md` に記録した。

B1〜B8 をすべて直した後に、次のことを確かめた (コンパイラは 4.1.2 と同じ)。

| 確かめたこと | 結果 |
|---|---|
| テスト | Phase 1 の 33 個のケースは、期待する値を変えずに通る。足した 8 個のケースは、直す前のライブラリではすべて失敗し、直した後に通る |
| ビルド | CMake は GCC と Clang で警告 0 件、CTest が 41 件中 41 件。Autotools (GCC) も警告 0 件で、`make check` と `make distcheck` が 35 件中 35 件。1 つずつ直した 8 つの段階のそれぞれでも、GCC で警告 0 件で、その段階までのケースが通る |
| サニタイザ | AddressSanitizer と UndefinedBehaviorSanitizer の報告は 0 件 (Phase 1 で出ていた `card()` の報告もなくなった) |
| 修正を 1 か所ずつ元へ戻した 34 種類の変更 | 33 種類を見つけた。残りの 1 つは、B3 で所属不明の選手を調べないもので、所属不明の選手にはいつも登録のあるタイプが入るので、結果が変わらない |
| 乱数で作った試合の、隣どうしの段階の比較 (6.2 の 2。32 種類の条件で、段階ごとに 768,000 サイクル) | B1、B2、B6、B7、B8 の前後では差 0 件。B3 の前は、fullstate の後に行動を決めない条件で異常終了し、後は最後まで進む。B4 では 23 サイクル、B5 では 2,750 サイクルに差があり、どれも修正の対象の場面だった |
| 実際の試合の再生 (6.2 の 2。10 章の 6 試合の 121 のログ、74,125 回の決定) | 差は 1 回だけで、B5 によるもの。聞いて新しく作った敵のゴールキーパーのタイプが、ボールを蹴れる選手の推定より先に入るようになり、`maybeKickableOpponent()` がそのゴールキーパーを返すようになった。捕球の予測、蹴れる選手、ラインには差がない |
| doxygen | ライブラリの警告は増えない |

B9 と B10 を足した後に、次のことを確かめた。

| 確かめたこと | 結果 |
|---|---|
| テスト | Phase 1 の 33 個のケースは、期待する値を変えずに通る。足した 2 個のケースは、直す前のライブラリで失敗し、直した後に通る |
| ビルド | CMake は GCC と Clang で警告 0 件、CTest が 41 件中 41 件。Autotools (GCC) も警告 0 件で、`make check` と `make distcheck` が 35 件中 35 件。B9 だけを足した段階でも、GCC で警告 0 件で、42 個のケースが通る |
| サニタイザ | AddressSanitizer と UndefinedBehaviorSanitizer の報告は 0 件 |
| 修正を 1 か所ずつ元へ戻した変更 (B1〜B8 の 34 種類と、B9・B10 の 7 種類) | 40 種類を見つけた。残りの 1 つは、上の表と同じもの |
| 乱数で作った試合の比較 (32 種類の条件で、段階ごとに 192,000 サイクル) | B9 の前後では差 0 件。B10 の前後では、`seenVel()` と `seenVelCount()` を除いて、3,286 サイクルに差がある |
| 実際の試合の再生 (上の表と同じ 74,125 回の決定) | B9 の前後では差 0 件。B10 の前後では、`seenVel()` と `seenVelCount()` を除くと、差があるのは 201 回の決定の `ballReachStep()` (延べ 210 人) だけで、どれも 1 サイクルの違い。このうち 10 回では、味方か敵の最短の捕球のサイクル数も変わる |
| doxygen | ライブラリの警告は増えない |

### 4.3 Phase 3: 視覚の照合の切り出し

#### 4.3.1 設計

ファイル (ヘッダはどちらもインストールする):

| ファイル | 内容 |
|---|---|
| `rcsc/player/player_matcher.h`・`.cpp` | 抽象クラス `PlayerMatcher` と、入力と結果の型 |
| `rcsc/player/player_matcher_default.h`・`.cpp` | 今のアルゴリズムの `PlayerMatcherDefault` |

```cpp
// player_matcher.h
class WorldModel;

/*!
  \class PlayerMatcher
  \brief abstract class that decides which remembered player each seen or heard player is.

  The functions only decide the pairs. WorldModel localizes the seen players before them,
  and updates, creates and removes the player objects after them. The player that has no
  pair becomes a new player object.

  Derive from PlayerMatcherDefault to replace only one of the two functions.
  The functions must not depend on when or how many times they are called in a cycle.
*/
class PlayerMatcher {
public:

    /*!
      \struct MemoryPlayer
      \brief remembered player. self is not included.
    */
    struct MemoryPlayer {
        //! side of the list that has the player. NEUTRAL means that the team is unknown.
        SideID side_;
        //! never null, and playerTypePtr() is never null. valid only during the function call.
        const PlayerObject * player_;
    };

    /*!
      \struct SeenInput
      \brief seen players to be matched
    */
    struct SeenInput {
        SideID our_side_ = NEUTRAL; //!< LEFT or RIGHT
        //! localized seen players. side_ is the seen side, or NEUTRAL.
        //! order: opponents with the uniform number, opponents without it, teammates with it,
        //! teammates without it, and the players of the unknown team. the nearest first in each group.
        std::vector< Localization::PlayerT > seen_;
        //! teammates, opponents, and the players of the unknown team.
        //! can be more than 10 teammates and 11 opponents.
        std::vector< MemoryPlayer > memory_;
    };

    /*!
      \class Assignment
      \brief pairs decided by the matcher. This class always has a valid result.
    */
    class Assignment {
    public:
        //! the value that means no remembered player
        static constexpr std::size_t NOT_ASSIGNED = static_cast< std::size_t >( -1 );

        explicit
        Assignment( const SeenInput & input ); // keeps no reference to input. copy is deleted.

        // index: index of SeenInput::seen_ (or HeardInput::heard_. 4.4.1)

        // false if an index is out of range, one of the two players already has a pair,
        // or the pair is a teammate and an opponent.
        bool canAssign( const std::size_t index,
                        const std::size_t memory_index ) const;

        // returns false and changes no pair if canAssign() is false. WorldModel reports the number of them.
        bool assign( const std::size_t index,
                     const std::size_t memory_index );

        bool isAssigned( const std::size_t index ) const; // the seen player has a pair
        bool isUsed( const std::size_t memory_index ) const; // the remembered player has a pair
        std::size_t memoryIndex( const std::size_t index ) const; // or NOT_ASSIGNED
        std::size_t rejectedCount() const;
    };

    virtual
    ~PlayerMatcher() = default;

    virtual
    void matchSeen( const WorldModel & wm,
                    const SeenInput & input,
                    Assignment & assignment ) = 0;

protected:
    PlayerMatcher() = default; // copy is deleted, as in Localization
};
```

```cpp
// player_matcher_default.h
class PlayerMatcherDefault
    : public PlayerMatcher {
public:
    //! the distance of a pair that cannot be the same player
    static constexpr double IMPOSSIBLE = std::numeric_limits< double >::infinity();

    PlayerMatcherDefault() = default;

    // The pairs already in assignment are kept.
    void matchSeen( const WorldModel & wm,
                    const SeenInput & input,
                    Assignment & assignment ) override;

    // assign all the pairs of the same side and the same uniform number. The distance is not checked.
    static
    void assign_same_unum( const SeenInput & input,
                           Assignment & assignment );

    // distance [m] from the last seen or heard position, or IMPOSSIBLE if
    // - the player cannot have moved so far, or the distance is 100 m or more,
    // - the pair is a teammate and an opponent, or
    // - the two players are in the same team and their uniform numbers are different.
    //   (The uniform number is not compared with the players of the unknown team.)
    // It does not check if the players already have a pair: use Assignment::canAssign().
    // The indexes must be in the range.
    static
    double movable_distance( const SeenInput & input,
                             const std::size_t seen_index,
                             const std::size_t memory_index );
};
```

`WorldModel` は、private の `std::shared_ptr< PlayerMatcher >` を持ち、コンストラクタで `PlayerMatcherDefault` を作る (S6)。`WorldModel::localizePlayers()` は、次の 4 つになる。下の 3 つは、新しい private の関数である。

1. 自分の位置と顔の向きを確かめる (今と同じ)。
2. `localizeSeenPlayers()`: 見えた選手を 2.2 の順に位置推定し、失敗した選手を除き、所属を入れる (S11、S12)。
3. `updateSeenPlayers()`: `SeenInput` を作り、`matchSeen()` を呼び、結果を適用する (S3、S4)。
   - 記憶の選手と、その要素のイテレータは、private の関数 `collectMemoryPlayers()` で集める。B3 のタイプの設定も、ここで行う。Phase 4 の聴覚の照合でも使う。
   - `matchSeen()` の間は、`std::shared_ptr` の写しを持つ。照合が中で `setPlayerMatcher()` を呼んでも、実行中の照合は消えない。
   - B3 のタイプの設定のほかは、`matchSeen()` が戻るまで、選手とリストに何も書かない。このため、`matchSeen()` が例外を投げても、選手のリストは変わらない。例外は捕まえない。
   - 適用する所属は、見えた所属とし、見えていなければ、対応した記憶の選手がいたリストの所属とする。
4. `removeOverflowPlayers()`: 人数の制限 (今の 2975〜3076 行を、そのまま移す)。

- `updateAfterSee()` と、その後の `updatePlayerType()`、`checkGhost()` は変えない。
- 既定の照合の 4 つの定数 (距離の上限 100.0、自分の位置の誤差 1.0、聞いた位置の誤差 2.0、見えた距離の誤差の倍率 2.0) は、`player_matcher_default.cpp` に置く。浮動小数点の計算の順は変えない。
- 消すもの: `checkTeamPlayer()`、`checkUnknownPlayer()`、`#if 0` の分岐、`player_object_updater.h`・`.cpp` (D4)。
- デバッグ出力 (`DEBUG_PRINT_PLAYER_UPDATE`。普段は無効): 照合の結果の出力を、`matchSeen()` の後に 1 か所だけ置く。差し替えた照合でも使える。距離の詳しい出力は、既定の照合の `.cpp` に置く。
- `world_model.h` の前方宣言の書き誤り (`InterceptSimualtorSelf`) を、この Phase で直す。
- この Phase では、`setPlayerMatcher()` はまだ足さない。受け付けなかった組の出力、例外、照合の中での差し替えは、設定の関数がないと起こせないので、Phase 5 の U6〜U8 で確かめる。
- テスト: `rcsc/player/test_player_matcher.cpp` (`run_test_player_matcher`) を足す。手で組んだ選手で、`Assignment` と `PlayerMatcherDefault` を直接確かめる (6.1 の M1〜M7)。

**照合の関数の決まり** (`player_matcher.h` のコメントに書く)

- 呼ばれる時点と、1 サイクルに呼ばれる回数は、約束しない (S16)。状態を持つ照合は、呼ばれた回数ではなく `wm.time()` を使う。
- 組になった選手の所属と背番号は、見えたものになる。見えなければ、記憶の選手のものを保つ。
- 組にならなかった選手は、新しい選手になる。人数の制限で、すぐに消えることがある。
- `PlayerObject::id()` は、`WorldModel` がその選手を持つ間は変わらず、別の選手に再び使われない (B6 の修正の後)。状態を持つ照合は、これで選手を見分けられる。
- 記憶の選手のうち 2 人が、同じ背番号を持つことがある。
- `movable_distance()` は、`Localization::PlayerT::dist_error_` を使う。`Localization` も差し替えるときは、これを設定する (`player_matcher_default.h` のコメントに書く)。
- 照合の関数の中で読める `WorldModel` の値は、次のとおりである。

| 状態 | 値 |
|---|---|
| 使える | `self()` と `ball()` の `pos()` と `vel()`、`self()` の `body()`・`neck()`・`face()` (有効とは限らないので、`posValid()` などを確かめる。`matchHeard()` は、自分の位置が有効でないときも呼ばれる)、`time()`、`gameMode()`、`ourSide()`、`theirSide()`、`ourPlayerType()`、`theirPlayerType()`、`getState()` (前のサイクルまで) |
| 選手にまだ反映されていないことがある | `audioMemory()` の聞いた情報。使うときは、`playerTime()` と `goalieTime()` を `wm.time()` と比べ、そのサイクルのものかどうかを確かめる |
| 前に行動を決めたときの値が入っている | オフサイドラインなどの各ライン。選手とボールと自分の間の距離・向き (`distFromSelf()`、`distFromBall()`、`angleFromSelf()` など) と `ballReachStep()`。そのサイクルにボールが見えていないときの、`ball()` の `rpos()`。`self()` の `isKickable()` と、捕球やタックルの確率。距離と相対位置は、`pos()` から計算する |
| 使わない | ほかの選手を返す関数と、探す関数。`teammates()`、`opponentsFromBall()`、`allPlayers()`、`ourPlayer()`、`getTheirGoalie()`、`getPlayers()`、`getOpponentNearestTo()`、ボールを蹴れる選手など (空のことも、前に決めたときの選手が入っていることもある。記憶の選手は `input.memory_` から読む)。`interceptTable()` (消えた選手へのポインタを持つことがある) |

#### 4.3.2 実装 (2027-01-02)

4.3.1 のとおりに切り出した。`world_model.cpp` は 5,835 行から 5,256 行になった。計画から決めたことと、確かめたことだけを書く。

- 計画から決めたこと
  - `removeOverflowPlayers()` は、元の処理をそのまま移し、デバッグ出力の関数名だけを変えた。
  - `localizePlayer()` に失敗した選手のデバッグ出力は、5 か所に分かれていたものを 1 か所にまとめた。
  - リストは、所属から `playerList()` で選ぶ。`ourSide()` が決まっていること (`init()` の後であること) を前提にする。`init()` の前は、切り出しの前も、行動を決めるときに配列の範囲の外へ書くので、使えない。
  - `movable_distance()` は、距離が NaN のときも `IMPOSSIBLE` を返す。今の照合でも、NaN の選手はどの選手にも対応しない。
  - 照合の関数の中で読める `WorldModel` の値の表 (4.3.1) を、実際の値を読んで確かめ、直した。そのサイクルにボールが見えていないときの `ball().rpos()` は、前に行動を決めたときの値である。`rposValid()` は true のままなので、それでは見分けられない。`getTheirGoalie()` などの、ほかの選手を探す関数も、使わない関数に入れた。
  - S11 の違いをリリースノートに書くのは、計画のとおり Phase 5 とする。
- `run_test_player_matcher` を足した。ケースは 10 個で、6.1 の M1〜M7 に当たる。
- 確かめたこと (コンパイラは 4.1.2 と同じ)

| 確かめたこと | 結果 |
|---|---|
| テスト | `run_test_world_model_players` の 43 個のケースは、変えずに通る。足した 10 個のケースも通る |
| ビルド | CMake は GCC と Clang で警告 0 件、CTest が 42 件中 42 件。Autotools (GCC) も警告 0 件で、`make check` と `make distcheck` が 36 件中 36 件。2 つのヘッダはインストールされる。デバッグ出力を有効にしても、警告 0 件でビルドできる |
| 乱数で作った試合の、切り出しの前後の比較 (6.2 の 2。32 種類の条件で、230,400 サイクル) | 選手のすべての値で、差 0 件 |
| 実際の試合の再生の比較 (4.2.2 と同じ 121 のログ、74,125 回の決定) | 選手のすべての値、捕球の予測、蹴れる選手、ラインで、差 0 件 |
| 切り出す前の 2 つの関数の写しとの比較 (乱数で作ったリスト 100,000 組、見えた選手 750,738 人) | 対応がすべて同じ |
| 切り出したコードの条件を 1 か所ずつ変えた 85 種類の変更 | 82 種類を見つけた。残りの 3 つのうち 2 つは、既定の照合では結果が変わらない (記憶の選手を渡す順と、所属不明の新しい選手を入れる位置)。渡す順は、Phase 5 の U2 で確かめる。もう 1 つは、範囲の外の番号を 1 つだけ受け付けるもので、AddressSanitizer を付けると見つかる |
| サニタイザ | AddressSanitizer と UndefinedBehaviorSanitizer の報告は 0 件 (2 つのテスト) |
| `updateAfterSee()` の時間 (選手 21 人、20,000 サイクル) | 前が 63〜78 µs、後が 61〜80 µs で、差は見えない。1 回のメモリの確保は、4 回から 26 回に増えた |
| doxygen | ライブラリの警告は 3 件減った |

### 4.4 Phase 4: 聴覚の照合の切り出し

#### 4.4.1 設計

`PlayerMatcher` に、次のものを足す。

```cpp
// player_matcher.h (class PlayerMatcher)

/*!
  \struct HeardPlayer
  \brief player reported by the voice of the teammates
*/
struct HeardPlayer {
    SideID side_; //!< LEFT or RIGHT
    int unum_; //!< uniform number. Unum_Unknown is possible only if goalie_ is true.
    bool goalie_; //!< true if the player was reported as the opponent goalie
    Vector2D pos_; //!< heard position
    double body_; //!< heard body angle [deg], or -360 if it was not reported
};

/*!
  \struct HeardInput
  \brief heard players to be matched
*/
struct HeardInput {
    //! one element for each player. The first report if a uniform number was reported
    //! several times, and the average if the goalie was reported several times.
    std::vector< HeardPlayer > heard_;
    //! the same as SeenInput::memory_
    std::vector< MemoryPlayer > memory_;
};

// class Assignment
explicit
Assignment( const HeardInput & input );

/*!
  The opponent goalie reported as the goalie, and the players reported with the
  uniform number can be given in different calls.
*/
virtual
void matchHeard( const WorldModel & wm,
                 const HeardInput & input,
                 Assignment & assignment ) = 0;
```

- `PlayerMatcherDefault::matchHeard()` は、2.2 の聴覚の決まりを、聞いた選手の順に 1 人ずつ使う。先に作った組は保つ。3 つの定数 (1000.0、1.2、0.06) は、`player_matcher_default.cpp` に置く。
- `WorldModel::updateGoalieByHear()` と `updatePlayerByHear()` は、`AudioMemory` から聞いた選手を集めるところだけを残す。報告の平均、不正な背番号の確かめ、自分についての報告を除くことは、今と同じである。集めた後は、どちらも新しい private の関数 `updateHeardPlayers()` を呼ぶ。
- `updateHeardPlayers()` は、次の順に行う。
  1. 同じ背番号の報告を 1 つの要素にまとめて、`HeardInput` を作る (S17)。
  2. `matchHeard()` を呼ぶ。`std::shared_ptr` の写し、例外、受け付けなかった組の扱いは、視覚の照合と同じである。
  3. 対応した選手を、所属不明のリストから移すか、新しく作る。
  4. すべての報告を、聞いた順に `updateByHear()` で反映し、タイプを設定する。いま見えているゴールキーパーは、更新しない。
- 呼ぶ時点は変えない。`updateJustBeforeDecision()` が、ゴールキーパー、背番号で聞いた選手の順に呼ぶ。
- すべての対応を先に決め、同じ背番号の報告を 1 つの要素にまとめるので、`Localization` が所属の見えない選手に背番号を付ける場合に、今と違う結果になることがある (3.3、D15)。
- テスト: `run_test_player_matcher` に、`matchHeard()` を直接確かめるケースを足す (6.1 の M8〜M10)。

#### 4.4.2 実装 (2027-01-02)

4.4.1 のとおりに切り出した。`world_model.cpp` は 5,256 行から 5,142 行になった。計画から決めたことと、確かめたことだけを書く。

- 計画から決めたこと
  - いま見えているので更新しないゴールキーパーは、敵のリストにいる選手に限る。所属不明のリストから移した選手は、いま見えていても更新する。切り出しの前と同じである。更新しないと、敵のリストにいるのに `side()` が `NEUTRAL` のままになる。標準の位置推定では起きない。
  - タイプのない記憶の選手に既定のタイプを設定することで、結果が変わる場面が 1 つある (S20)。この場面も受け入れることに決めた (D16)。
  - 受け付けなかった組の出力は、視覚の照合と同じ 1 つの関数 (`print_rejected_pairs()`) にまとめた。
  - 2 つの関数に分かれていたデバッグ出力は、`updateHeardPlayers()` の 1 か所にまとめた。
- `run_test_player_matcher` に 8 個のケース (M8〜M10)、`run_test_world_model_players` に 3 個のケースを足した (6.1)。前からある 43 個のケースは変えていない。足した 3 個のうち、切り出しの前のライブラリで失敗するのは、D15 の `testHeardSeveralGuessedNumber` だけである。
- 確かめたこと (コンパイラは 4.1.2 と同じ)

| 確かめたこと | 結果 |
|---|---|
| テスト | `run_test_world_model_players` の 46 個、`run_test_player_matcher` の 18 個のケースが通る |
| ビルド | CMake は GCC と Clang で警告 0 件、CTest が 42 件中 42 件。Autotools (GCC) も警告 0 件で、`make check` と `make distcheck` が 36 件中 36 件。デバッグ出力を有効にしても、警告 0 件でビルドできる |
| 乱数で作った試合の、切り出しの前後の比較 (6.2 の 2。32 種類の条件で、230,400 サイクル) | 選手のすべての値で、差 0 件 |
| 実際の試合の再生の比較 (4.2.2 と同じ 121 のログ、74,125 回の決定) | 選手のすべての値、捕球の予測、蹴れる選手、ラインで、差 0 件 |
| D15 の場面の比較 (`Localization` が背番号を付ける 11 種類の条件で、9,600 サイクルずつ) | 条件によって 0〜304 サイクルに差がある。報告を 1 つずつ照合して反映するように変えると、どの条件でも差 0 件になる。差の原因は D15 の場面だけである |
| S20 の場面の比較 (fullstate の後に行動を決めないことがある 4 種類の条件で、30,000 サイクルずつ) | 2 種類で 4 サイクルずつに差がある。選手の値は同じで、`kickableOpponent()` と `maybeKickableOpponent()` の判定だけが違う。タイプを設定しないように変えると、差 0 件になる |
| 切り出したコードの条件を 1 か所ずつ変えた 82 種類の変更 | 80 種類を見つけた。残りの 2 つは、結果が変わらない。すでに組のある聞いた選手を飛ばすこと (飛ばさなくても `canAssign()` が断る) と、いま見えているゴールキーパーの位置の確かめ (体の向きが見えていれば、位置も見えている) である。視覚の照合の 85 種類 (4.3.2) は、83 種類を見つける。記憶の選手を渡す順の変更も、聴覚のケースで見つかるようになった |
| サニタイザ | AddressSanitizer と UndefinedBehaviorSanitizer の報告は 0 件 (2 つのテスト) |
| `updateJustBeforeDecision()` の時間 (選手 21 人、聞いた選手 5 人、10,000 サイクルを 3 回) | 前が 8.2 µs、後が 8.8〜9.1 µs。1 回のメモリの確保は、44 回から 76 回に増えた。何も聞いていないサイクルでは、変わらない |
| doxygen | ライブラリの警告は増えていない |

### 4.5 Phase 5: 差し替えの公開

#### 4.5.1 設計

```cpp
// world_model.h (public)
/*!
  \brief set the matching algorithm between the seen or heard players and the remembered players.
  \param matcher pointer to the matcher instance. if null, the default (PlayerMatcherDefault) is set.

  This can be called in the constructor or in initImpl() of the agent.
  Set it to PlayerAgent::M_worldmodel. The world model for fullstate does not use it.
*/
void setPlayerMatcher( std::shared_ptr< PlayerMatcher > matcher );
```

利用者の照合の例。視覚の照合だけを差し替え、近い組から順に対応させる (既定は、見えた選手の順に 1 人ずつ対応させる)。`PlayerMatcher` のクラスのコメントにも、この例を置く。

```cpp
class ShortestPairFirstMatcher
    : public rcsc::PlayerMatcherDefault { // matchHeard() is not changed
public:
    void matchSeen( const rcsc::WorldModel &,
                    const SeenInput & input,
                    Assignment & assignment ) override
      {
          struct Pair {
              double dist_;
              std::size_t seen_;
              std::size_t memory_;
          };

          assign_same_unum( input, assignment );

          std::vector< Pair > pairs;
          for ( std::size_t s = 0; s < input.seen_.size(); ++s )
          {
              for ( std::size_t m = 0; m < input.memory_.size(); ++m )
              {
                  const double dist = movable_distance( input, s, m );
                  if ( assignment.canAssign( s, m )
                       && dist < IMPOSSIBLE )
                  {
                      pairs.push_back( { dist, s, m } );
                  }
              }
          }

          std::stable_sort( pairs.begin(), pairs.end(),
                            []( const Pair & lhs, const Pair & rhs ) { return lhs.dist_ < rhs.dist_; } );

          for ( const Pair & p : pairs )
          {
              if ( assignment.canAssign( p.seen_, p.memory_ ) )
              {
                  assignment.assign( p.seen_, p.memory_ );
              }
          }
      }
};

// in initImpl() of the agent
M_worldmodel.setPlayerMatcher( std::make_shared< ShortestPairFirstMatcher >() );
```

既定の照合の一部だけを変えるときは、自分で決めた組を先に `assign()` してから、`PlayerMatcherDefault::matchSeen()` や `PlayerMatcherDefault::matchHeard()` を呼ぶ。

**誤った使い方のときの動作** (`matchSeen()` と `matchHeard()` で同じ)

| 場合 | 動作 |
|---|---|
| 範囲の外の番号、すでに組のある選手、味方と敵の組 | `assign()` が false を返す。`WorldModel` が、チーム名、背番号、時刻、数を 1 行で `std::cerr` に出す。ほかの組は使う |
| 1 つも組を作らない | 見えた選手や聞いた選手は、すべて新しい選手になる。次の視覚メッセージで、人数の制限がかかる |
| 例外を投げる | 捕まえない。その呼び出しでは、選手のリストは変わらない |
| `setPlayerMatcher( nullptr )` | 既定に戻る |
| 照合の関数の中で `setPlayerMatcher()` を呼ぶ | 次の呼び出しから、新しい照合を使う |

- `WorldModel::setLocalization()` のコメントに、`initImpl()` で設定することと、サーバの値を使うときは `handleServerParam()` から呼ぶことを書く (D12)。動作は変えない。
- B11 の修正 (D17、S21): `localizeSeenPlayers()` が、1〜11 以外の背番号を `Unum_Unknown` に変える。`Localization::PlayerT::unum_` のコメントに、値の範囲を書く。差し替えの公開とは別のコミットにする。
- テスト: `run_test_player_matcher` に、`WorldModel` を通した差し替えのケースを足す (6.1 の U1〜U10)。
- リリースノート: 新しいクラスと設定の関数、例の場所、S11・D15・S20 の違い、利用側のビルドし直しを書く。

#### 4.5.2 実装 (2027-01-02)

計画から決めたことと、確かめたことだけを書く。

- B11: `run_test_world_model_players` に `testIllegalNumber` を足した。`Localization` が付けた 0、12、99、-2、1000000 と、視覚メッセージの 0 と 12 が、背番号のない選手として扱われることを確かめる。直す前のライブラリでは失敗する。範囲の外に書く前に失敗するように、配列の範囲の中に書く 0 を最初に確かめる。
- `setPlayerMatcher()` は、4.5.1 のとおりに足した。`M_player_matcher` は null にならない。
- `PlayerMatcher` のクラスのコメントには、4.5.1 の例のほかに、誤った使い方のときの動作と、既定の一部だけを変える方法も書いた。`run_test_player_matcher` は、コメントと同じ例のクラスを使う。
- `run_test_player_matcher` に 10 個のケース (U1〜U10) を足した。`run_test_world_model_players` と同じ、文字列で書く場面を使う (`rcsc/player/detail/test_player_scene.h`)。`std::cerr` の出力を確かめるクラス `CerrCapture` も、このヘッダに足した。
- 確かめたこと (コンパイラは 4.1.2 と同じ)

| 確かめたこと | 結果 |
|---|---|
| テスト | `run_test_world_model_players` の 47 個、`run_test_player_matcher` の 28 個のケースが通る。前からある 46 個と 18 個は、変えていない |
| ビルド | CMake は GCC と Clang で警告 0 件、CTest が 42 件中 42 件。Autotools (GCC) も警告 0 件で、`make check` と `make distcheck` が 36 件中 36 件。デバッグ出力を有効にしても、警告 0 件でビルドできる |
| 足したコードを 1 か所ずつ変えた 27 種類の変更 (B11 が 13 種類、差し替えが 14 種類) | すべて見つけた。視覚の照合の 85 種類 (4.3.2) と、聴覚の照合の 82 種類 (4.4.2) で見つかる数は、83 と 80 のまま変わらない |
| サニタイザ | AddressSanitizer と UndefinedBehaviorSanitizer の報告は 0 件 (2 つのテスト) |
| 乱数で作った試合の、Phase 4 との比較 (6.2 の 2。32 種類の条件で、230,400 サイクル) | 選手のすべての値で、差 0 件 |
| 実際の試合の再生の、Phase 4 との比較 (4.2.2 と同じ 121 のログ、74,125 回の決定) | 選手のすべての値、捕球の予測、蹴れる選手、ラインで、差 0 件 |
| 利用側のビルド | helios-base (`08cd912`)、helios (`189915fa`)、soccerwindow2 (`eb8e5d2`) の `develop` が、ソースを変えずに、警告 0 件でビルドできる |
| 実際の試合 (6.2 の 3。同期モード、6,000 サイクル、helios-base どうし) | 既定の照合の試合と、左のチームの 11 人が `PlayerMatcher` のコメントの例を使う試合が、どちらも最後まで進み、helios-base の `test/run_game.sh` の確かめを通る。不正な組、不正な背番号、エラーの出力はない |
| doxygen | ライブラリの警告は増えていない |

### 4.6 利用側への影響

- helios-base、helios、soccerwindow2 のソースの変更は要らない。切り出す関数は private で、`PlayerObjectUpdater` を使うコードはない。soccerwindow2 は `rcsc/player` を使わない。
- `WorldModel` のメンバが増え、`WorldModel` と `PlayerAgent` の大きさが変わるので、利用側はビルドし直す。
- B5、B6、B7、B9、B10 の修正で、読める値が変わる。
  - 所属不明だった敵のゴールキーパーが、聴覚で分かったサイクルから `opponentObjects()` の要素になり、`getTheirGoalie()` と、背番号がわかれば `theirPlayer()` で見つかる (`opponents()` は所属不明の選手を含むので、前から要素だった)。10 章で再生した 6 試合では、この場面は 1 度もなかった。
  - `PlayerObject::id()` は、試合を通して増え続ける。
  - 選手の `seenVelCount()` は、速度を見てから経ったサイクルの数になる (B7)。この修正では、librcsc の捕球の予測 (`rcsc/player/intercept_simulator_player.cpp` の 71 行) は、再生した 74,125 回の決定で、1 度も変わらなかった。helios は、パスの受け手の速度を決める条件 `seenVelCount() == 0` が、速度を 1 度見た選手にはいつも成り立つことを前提にしている (`generator_pass2023.cpp` の 113・163 行と、`generator_pass2026.cpp` の 114・164 行)。調べた試合の記録では、条件が成り立つ受け手が、1,890 人中 1,871 人から 621 人に減る (B10 の前に測った値)。条件の見直しは、追従 Issue で行う (D13)。
  - 登録のないタイプの選手の `playerTypePtr()` は、null ではなく、既定のタイプになる (B9)。
  - 初めて見えた選手の速度が見えると、`seenVel()` はその速度、`seenVelCount()` は 0 になる (B10)。再生した 6 試合では、`seenVelCount() == 0` の選手が、延べ 1,398,537 人中 258,938 人から 270,052 人に増える。捕球の予測が変わるのは、その選手が後で見えたときに、速度が見えず、位置の差からも求められない場合である。このとき `vel()` は (0, 0) に戻る。予測に使う速度は、(0, 0) から、前に見えた速度 `seenVel()` に変わる (前から記憶にいた選手と同じ)。helios-base と helios にも、同じ式で速度を選ぶ所がある (helios-base の `strict_check_pass_generator.cpp` の 107 行、helios の `generator_pass2026.cpp` の 96 行など)。
- 1〜11 以外の背番号を付ける `Localization` では、その選手の `unum()` が `Unum_Unknown` になる (B11)。標準の `LocalizationDefault` と helios の `LocalizationPFilter` は、視覚メッセージの背番号をそのまま使うので、変わらない。
- 聴覚の照合の切り出しで結果が変わることがあるのは、D15 と S20 の 2 つの場面だけである。標準の位置推定で、fullstate を使わない試合では、どちらも起きない。
- 視覚メッセージ 1 回につき、`localizePlayers()` の時間が約 4 マイクロ秒増える (見えた選手 10 人で 2.5 → 5.8、21 人で 2.8 → 6.9。GCC、確かめ用のコード)。1 サイクルの 100 ミリ秒に対して小さいので、速くする工夫はしない。
- 追従 Issue は、https://github.com/helios-base/helios/issues/869 の 1 つである。追従は独立しているので、計画 Issue のサブ Issue にはせず、B7 を直す Phase 2 の Issue を blocked by に設定する。計画 ID が決まったら、タイトルの先頭に付ける。

## 5. Phase

| # | 作業 | 完了条件 |
|---|---|---|
| 1 | `run_test_world_model_players` を足す (4.1.1) | ライブラリのソースに差分がない。6.1 の Phase 1 のケースが、今のライブラリで通る。6.2 の 1 の確かめで、変えたライブラリのそれぞれで、テストが失敗する (4.1.2 の表のものを除く)。CTest が 41 件、`make check` が 35 件 |
| 2 | B1〜B10 の修正と、古いコメントの削除 (4.2.1) | Phase 1 のケースが、期待する値を変えずに通る。足した 10 個のケースが、直す前のライブラリで失敗し、直した後に通る。6.2 の 2 の比較で、B1〜B10 の影響を受けない場合に差がない。リリースノートに 10 個の項目がある |
| 3 | 視覚の照合の切り出し、M1〜M7、古い関数と 2012 年の試作の削除 (4.3.1) | 前の Phase のケースが、期待する値を変えずに通る。6.2 の 2 の比較で、選手のすべての値に差がない。`world_model.cpp` に `checkTeamPlayer` と `checkUnknownPlayer` が残っていない。CTest が 42 件、`make check` が 36 件 |
| 4 | 聴覚の照合の切り出し、M8〜M10 (4.4.1) | 前の Phase のケースが、期待する値を変えずに通る。6.2 の 2 の比較で、選手のすべての値に差がない (D15 と S20 の場面を除く) |
| 5 | `setPlayerMatcher()`、例のコメント、U1〜U10、リリースノート、todo.md、B11 の修正 (4.5.1) | U1〜U10 が通る。B11 のケースが、直す前のライブラリで失敗し、直した後に通る。2 つのテストで AddressSanitizer と UndefinedBehaviorSanitizer の報告がない (手元)。helios-base、helios、soccerwindow2 の `develop` が、ソースを変えずに警告 0 件でビルドできる。6.2 の 3 の試合が、最後まで進む |

- すべての Phase に共通の完了条件
  - CMake (GCC と Clang) と Autotools (GCC) で、警告 0 件でビルドできる。手元で、CTest、`make check`、`make distcheck` が通る。CI は、workflow_dispatch で作業ブランチに対して動かす (結果は Issue に記録する)。
  - 足した公開のクラスと関数に説明があり、doxygen の警告が増えない。
- テストの件数は見込みである (`2dce2f7` では、CTest が 40 件、`make check` が 34 件)。

## 6. テスト

### 6.1 CI と手元で動かすテスト

`run_test_world_model_players` (「5 つの組み合わせ」は 2.2 の (1)〜(5) を指す):

| Phase | ケース | 内容 |
|---|---|---|
| 1 | `testSeenNumber` | 同じ背番号は、離れていても同じ選手になる。背番号が食い違う選手や、別のチームの選手には対応しない。背番号が見えないときは、記憶の背番号を保つ |
| 1 | `testSeenDistance`、`testSeenDistanceOfType` | 動ける距離のすぐ内側と外側 (5 つの組み合わせ。経過サイクルが 1 と、それより長い場合)。10 m より遠くても対応する (Q3)。選手のタイプの速さを使う |
| 1 | `testSeenHeardPosition` | 聞いた位置が、見た位置より新しい、同じ、古い (Q1) |
| 1 | `testSeenTie` | 2 つのリストで距離が等しいと、新しい選手を作る (Q2)。1 つのリストの中では、先の選手になる |
| 1 | `testSeenSide` | 所属不明の選手が、味方か敵になる。所属の見えない選手が、対応した選手の所属になる。`id()` は変わらない |
| 1 | `testSeenOrder` | 見えた選手を処理する順 |
| 1 | `testSeenList` | 新しい選手の `id()` と、リストの順 |
| 1 | `testSeenOverflow` | 人数の制限: 人数と、残る選手の `id()` |
| 1 | `testSeenFailure` | 位置推定に失敗した選手を除く。自分の位置か向きが一度も有効になっていないときは、何も変わらない |
| 1 | `testSeenGuessedNumber` | 背番号を書き換える `Localization`。見えた選手の順に 1 人ずつ処理する (S7)。所属不明の選手とは、背番号の食い違いを確かめない (Q4) |
| 1 | `testSeenTypeAndGhost` | 照合の後の、タイプの設定と、幽霊の確認 |
| 1 | `testSeenPlayerRand` | 動ける距離に、サーバの `player_rand` を使う |
| 1 | `testSeenValues` | 位置推定で得た速度、体と顔の向き、腕、キック、タックルが、その選手だけに入る |
| 1 | `testSeenLocalization` | `localizePlayer()` に渡す値。自分とボールの位置は、先に求まっている |
| 1 | `testSeenObject` | 照合で `PlayerObject` をコピーしない。行動を決めた後に視覚メッセージが届いても、`allPlayers()`、`teammates()`、`opponents()` は、次に行動を決めるまで変わらない (S4) |
| 1 | `testHeardNumber` | 同じ背番号は、距離を確かめない。別の背番号や、別のチームの選手には対応しない |
| 1 | `testHeardDistance` | 距離の上限のすぐ内側と外側 |
| 1 | `testHeardList` | 所属不明の選手が、そのチームのリストの最後へ移る。距離が等しいと、所属のわかる選手が先になる |
| 1 | `testHeardSeveral` | 同じ選手についての複数の報告。ゴールキーパーの報告の平均 |
| 1 | `testHeardGoalie`、`testHeardGoalieArea` | 知っているゴールキーパー、いま見えているゴールキーパー、ペナルティエリアの境界、距離の上限。背番号で聞いた選手より先に処理する |
| 1 | `testHeardIgnored` | 自分についての報告、前のサイクルの報告、不正な背番号 |
| 1 | `testHeardBody` | 聞いた体の向き。ゴールキーパーは報告の平均、背番号で聞いた選手は、体の向きのある最初の報告になる |
| 1 | `testHeardType` | 背番号で聞いた選手のタイプを、ボールを蹴れる選手の判定の前に設定する (ゴールキーパーとして聞いた敵は、B5 を直すまで設定されないので、`testHeardGoalieOfUnknownPlayers` で確かめる) |
| 1 | `testHeardGuessedNumber` | 所属不明の選手に `Localization` が付けた背番号は、聴覚の照合に使わない |
| 1 | `testRightSide` | 右側のチームでも、同じ結果になる |
| 1 | `testOrder` | メッセージの届く順を入れ替えても、今、同じ結果になる場面 |
| 1 | `testHeardBall` | 聞いたボールの位置は、視覚の照合の後の選手の位置を使って選ぶ |
| 1 | `testLateSee` | 行動を決めた後に届く視覚メッセージ |
| 1 | `testNoDecision` | 行動を決めないサイクル。見えた選手は反映され、聞いた選手は反映されない |
| 1 | `testCardAndFullstate` | カードを受けた選手と、fullstate のサイクル |
| 1 | `testKickable` | ボールを蹴れる選手が、行動を決めた後の視覚メッセージと fullstate で変わらない (その選手が残る場合)。判定に使うタイプ |
| 2 | `testManyGoalies` | ゴールキーパーが 2 人以上いて、選手が 17 人以上のとき、人数の制限が正しく終わる (B1) |
| 2 | `testNewPlayer` | 見えた選手から作った選手の `card()`、`lastSeenMove()`、`lastSeenMoveAccuracy()` (B2) |
| 2 | `testNoPlayerType` | fullstate の後に行動を決めずに届いた視覚メッセージ (B3) |
| 2 | `testLostKickable` | 行動を決めた後の視覚メッセージで、蹴れる選手が消える。`checkGhost()` で消えた場合と、人数の制限で消えた場合 (B4) |
| 2 | `testHeardGoalieOfUnknownPlayers` | 所属不明の選手をゴールキーパーとして聞くと、敵のリストへ移る。`theirPlayer()`、`getTheirGoalie()`、タイプ (B5) |
| 2 | `testId` | `id()` が、fullstate の後も、別の `WorldModel` を更新した後も、重ならない (B6) |
| 2 | `testSeenVelCount` | `seenVelCount()` が、サイクルごとに 1 増える (B7) |
| 2 | `testLostKickableByFullstate` | 行動を決めた後の fullstate で、蹴れる選手が消えると、`kickableOpponent()` が null になる (B8) |
| 2 | `testUnregisteredType` | 登録のないタイプの選手に、既定のタイプが使われる。視覚の照合、行動の決定、聞いた選手 (B9) |
| 2 | `testNewPlayerVelocity` | 初めて見えた選手の速度が、`seenVel()` と `seenVelCount()` にも入る (B10) |
| 4 | `testHeardSeveralGuessedNumber` | `Localization` が背番号を付けた選手の、同じサイクルの複数の報告 (3.3 の 2 つの例。D15) |
| 4 | `testHeardGuessedGoalie` | いま見えているので更新しないのは、敵のリストにいるゴールキーパーだけである。`Localization` がゴールキーパーとした所属不明の選手は、更新して敵のリストへ移す |
| 4 | `testHeardTypeOfNumber` | 蹴れる選手の判定に使うタイプ。背番号で聞いた選手は聞いた番号、ゴールキーパーは残った番号のタイプになる |
| 5 | `testIllegalNumber` | 1〜11 以外の背番号は、`Unum_Unknown` になる。`Localization` が付けた場合と、視覚メッセージにある場合。エラーの行は、視覚メッセージ 1 回につき 1 行だけ出る (B11) |

`run_test_player_matcher`:

| # | Phase | 内容 |
|---|---|---|
| M1、M2 | 3 | `Assignment`: 範囲の外の番号、すでに組のある見えた選手、すでに組のある記憶の選手、味方と敵の組の 4 つで、組が変わらず、数が増える (`testAssignment`、`testAssignmentOutOfRange`) |
| M3 | 3 | `assign_same_unum()` と `movable_distance()`。距離の上限 100 m のすぐ内側と外側を含む (Q3) (`testSameUnum`、`testMovableDistance`、`testMovableDistanceOfPair`) |
| M4〜M6 | 3 | 手で組んだ選手での `PlayerMatcherDefault::matchSeen()`: 動ける距離、見た位置と聞いた位置、等しい距離のうち、`WorldModel` を通すと作りにくいもの (無効な位置、カウントが 1000 など)。見えた選手を 1 人ずつ処理する順も含む (`testSeenHeardPosition`、`testInvalidPosition`、`testTie`、`testOrder`) |
| M7 | 3 | 先に作った組を保つ (`testKeepPairs`) |
| M8、M9 | 4 | 手で組んだ選手での `PlayerMatcherDefault::matchHeard()`: 背番号で聞いた選手と、ゴールキーパーとして聞いた敵。聞いた選手から作る `Assignment` と、聞いた選手を 1 人ずつ処理する順も含む (`testHeardAssignment`、`testHeardNumber`、`testHeardDistance`、`testHeardGoalie`、`testHeardGoalieDistance`、`testHeardTie`、`testHeardOrder`) |
| M10 | 4 | `matchHeard()` でも、先に作った組を保つ (`testKeepHeardPairs`) |
| U1 | 5 | 自分の位置が有効でないときは、`matchSeen()` が呼ばれず、`matchHeard()` は呼ばれる (聴覚の照合は、今も自分の位置を確かめない)。fullstate の後は、どちらも呼ばれない。何も聞いていないときは、`matchHeard()` が呼ばれない (`testCalls`) |
| U2 | 5 | `SeenInput` と `HeardInput` の内容: 順、所属、タイプが null でないこと、同じ背番号の報告が 1 つの要素になること、1〜11 以外の背番号が渡らないこと (B11) (`testInputs`) |
| U3 | 5 | エージェントのコンストラクタと `initImpl()` のどちらで設定しても使われる。null で既定に戻る (`testSetByAgent`) |
| U4 | 5 | 4.5.1 の例の照合の結果が使われ、既定と違う対応になる (`testExample`) |
| U5 | 5 | 一部の組を先に作り、残りを既定に任せる (`matchSeen()` と `matchHeard()`) (`testPartialMatcher`) |
| U6 | 5 | すべての組み合わせを `assign()` する照合。エラーの行は、1 回の呼び出しにつき 1 行だけ出る (`testIllegalPairs`) |
| U7 | 5 | 例外を投げる照合。選手のリストが変わらない (`testException`) |
| U8 | 5 | 照合の関数の中で、照合を差し替える (`testReplaceInCall`) |
| U9 | 5 | 組を 1 つも作らない照合で、毎回ゴールキーパーが見え、行動を決めた後にも視覚メッセージが届く場合に、止まらない (`testNoPair`) |
| U10 | 5 | `matchHeard()` だけを差し替えると、視覚の照合は既定のままになる (`testReplaceHeardOnly`) |

ケースを作るときの注意 (確かめ用のコードでわかったこと):

- `testManyGoalies`: 範囲の外を読むのは、ゴールキーパーの 2 人が、並べる前のリストの 1 番目、中央 (n/2)、最後 (0 から数える) のうちの 2 か所にいるときだけである。30 人のうちのゴールキーパーの人数を 2 から 30 まで変えると、この条件を含む。
- `testLostKickableByFullstate`: 「蹴れる選手がリストの中にいる」ことだけを確かめると、今のライブラリでも通る。新しい選手が同じアドレスに置かれるためである。null になることを確かめる。
- 直す前のライブラリでは、B1 のケースは終わらず (GCC)、B3 のケースは異常終了する。
- UndefinedBehaviorSanitizer を付けたライブラリでは、B2 を直すまで、Phase 1 のケースでも `card()` の未初期化の値が報告される。
- 2 つのテストは、`rcsc::test::start_watchdog()` (`rcsc/common/detail/test_support.h`、120 秒) で自分を止め、CTest では `TIMEOUT 180` を付ける。`make check` には時間の上限がないためである。

### 6.2 手元だけで行う確かめ

コミットはせず、結果を実装の節に記録する。

1. ソースを一時的に変える確かめ (Phase 1): 視覚と聴覚の照合の条件、定数、処理の順、リストの順、人数の制限を、場所ごとに 1 つずつ変え、テストが失敗することを確かめる。終わったら元へ戻し、差分がないことを確かめる。
2. 前後のライブラリの比較 (Phase 2〜4): 同じコンパイラでビルドした 2 つのライブラリに、同じ入力を与え、選手のすべての値を、ビット単位で比べる。Phase 2 の前後では、B2 の 3 つの値、`id()`、`seenVelCount()` を除く (B10 の前後では、`seenVel()` も除く)。入力は次の 2 つである。
   - 乱数で作った試合 (種は固定)。距離が等しくなりやすい格子の上の位置、聴覚 (同じ選手の複数の報告、ゴールキーパー、不正な背番号)、カード、タイプの変更、fullstate、行動を決めた後の視覚メッセージ、左右の両方の側、背番号を書き換える `Localization` を含める。相手のペナルティエリアの近くで聞いたゴールキーパーと、所属不明の選手が視野の外に残る向きも入れる (入れないと、Q1、Q4、聴覚の照合の一部を通らない)。短い試合を多く使う。
   - 実際の試合を記録したオフラインのログ (`--offline_logging`) の再生。選手の声 (say) を含む試合を使う。
3. 実際の試合 (Phase 5): 同期モードで 1 試合ずつ、既定の照合と、4.5.1 の例の照合で動かす。

### 6.3 ユーザが手元で動かす方法

- CMake: `ctest --test-dir build --output-on-failure -R 'world_model_players|player_matcher'`。Autotools: `make check`。

## 7. 変更するファイル (見込み)

| Phase | ファイル |
|---|---|
| 計画の作成 | `docs/plan/2027-01-01-00_player-matcher.md` (新規)、`docs/todo.md` |
| 1 | `rcsc/player/test_world_model_players.cpp`、`rcsc/player/detail/test_player_scene.h` (ここまで新規)、`rcsc/player/CMakeLists.txt`、`rcsc/player/Makefile.am`、`docs/build.md` |
| 2 | `rcsc/player/world_model.h`・`.cpp`、`rcsc/player/player_object.h`・`.cpp`、`rcsc/player/abstract_player_object.h`・`.cpp`、`rcsc/player/test_world_model_players.cpp`、`RELEASE_NOTES.md`、`docs/todo.md` |
| 3 | `rcsc/player/player_matcher.h`・`.cpp`、`rcsc/player/player_matcher_default.h`・`.cpp`、`rcsc/player/test_player_matcher.cpp` (ここまで新規)、`rcsc/player/world_model.h`・`.cpp`、`rcsc/player/player_object_updater.h`・`.cpp` (削除)、`rcsc/player/CMakeLists.txt`、`rcsc/player/Makefile.am`、`docs/build.md`、`docs/todo.md` |
| 4 | `rcsc/player/player_matcher.h`・`.cpp`、`rcsc/player/player_matcher_default.h`・`.cpp`、`rcsc/player/world_model.h`・`.cpp`、`rcsc/player/test_player_matcher.cpp`、`rcsc/player/test_world_model_players.cpp`、`rcsc/player/detail/test_player_scene.h`、`docs/build.md`、`docs/todo.md` |
| 5 | `rcsc/player/world_model.h`・`.cpp`、`rcsc/player/localization.h` (コメントだけ)、`rcsc/player/player_matcher.h`、`rcsc/player/test_player_matcher.cpp`、`rcsc/player/test_world_model_players.cpp`、`rcsc/player/detail/test_player_scene.h`、`docs/build.md`、`RELEASE_NOTES.md`、`docs/todo.md` |
| 取り込みの前 | `VERSION.txt`、`RELEASE_NOTES.md` (`./bump-version.sh`) |

- どの Phase でも、この計画書を、実装と同じコミットで更新する。
- 変えないもの: `Localization` (値の範囲のコメントを除く)、`LocalizationDefault`、`AudioMemory`、`PlayerAgent`。

## 8. 対象外

次のものは、この計画では行わず、`docs/todo.md` に記録する。

1. 見た情報と聞いた情報を、意思決定の直前にまとめて反映し、メッセージの届く順序に左右されないようにする仕組み (D11)。
2. 喋った本人の位置を強く信頼すること (Q1)。
3. 見えた選手と聞いた選手を合わせて照合すること。
4. 照合の距離の上限を 10〜20 m に下げること (Q3)。
5. 所属不明の選手とも、背番号の食い違いを確かめること (Q4)。
6. 聴覚で新しく作った敵のゴールキーパーが、同じサイクルに聞いた、約 61 m 先までの別の敵に置き換わること。
7. 敵のゴールキーパーを、先に背番号で、後でゴールキーパーとして聞くと、同じ背番号の敵が 2 人になること。
8. ゴールキーパーの複数の報告の体の向きを、角度の数値のまま平均すること。
9. 人数の制限が、いま見えた背番号のない選手より、見えていない背番号のある選手を残すこと (D7)。
10. 位置推定の既定を、`server_param` を受け取った後に作ること。今は接続の前に作るので、サーバの `goal_width` が、ゴールポストの旗の座標に反映されない (2.5、D12)。
11. 背番号の推定が、聞いたゴールキーパーの `goalie()` を false に戻すこと。直すと、ゴールキーパーの推定の全体が変わる (D14)。
12. 捕球の予測が、選手の速度がわからないときに、何サイクル前に見た速度でも使うこと (4.2.2 の B10)。

次のものは、行わず、todo にも記録しない。

- 選手の位置の平滑化や独自の削除など、更新そのものの差し替え (D3)。別のアルゴリズムの照合を librcsc に入れること。

## 9. リスク

| # | リスク | 対処 |
|---|---|---|
| 1 | 切り出しで、気づかずに挙動が変わる | 先に書いたテスト (Phase 1) と、前後のライブラリの比較 (6.2 の 2) で確かめる。乱数だけでは癖の違いを見落とすことがあるので、手で作ったケースと合わせる。テストが癖の違いを見つけられることも、先に確かめる (6.2 の 1) |
| 2 | 公開したインターフェースが後で足りなくなり、利用者の実装を壊す変更が要る | 入力の構造体のメンバと、既定の実装を持つ仮想関数は、後から足しても、利用者のソースは壊れない。足すと壊れる照合の関数の引数は、初めから `WorldModel` を含める (S5)。呼ぶ時点は約束しない (S16) |
| 3 | 利用者の照合が、空の値や古い値を使う | 照合の関数の決まりをヘッダのコメントに書く (4.3.1)。記憶の選手は入力の構造体で渡す |
| 4 | 不具合の修正で、利用側の判断が変わる | 変わる値を 4.6 とリリースノートに書く。判断が変わることがわかっている helios の条件は、追従 Issue で見直す (D13) |

## 10. 記録

### 2027-01-01: 計画の案を作成した

- 照合の前後の処理、差し替えの前例、2012 年の試作、利用側の 3 つのリポジトリの使い方を読み、設計の案を 3 つ比べた: 対応の決定だけを任せる形、同じ形で距離の計算を上書きできるようにした形、3 つのリストを渡して更新まで任せる形。1 つ目を基に、`WorldModel` を渡すこと (S5) と、部品の静的関数 (S7) を足した。
- 視覚の照合の切り出しと B1〜B4 の修正を、リポジトリの外で実装して確かめた (確かめ用のコード)。リポジトリには入れていない。コンパイラは GCC 13.3 と Clang 18.1.3 である。

| 確かめたこと | 結果 |
|---|---|
| 切り出した形 (B1〜B4 の修正を含む) と今のライブラリの比較 (6.2 の 2 の、乱数で作った試合) | GCC で 601,078 サイクル、Clang で 192,224 サイクルで、差 0 件 (B2 の 3 つの値を除く) |
| 背番号の組を先にすべて作る形 (S7) | `Localization` が背番号を書き換えない試合では差 0 件。書き換える試合では、すべての種で差が出た |
| fullstate の後に `updatePlayerType()` を呼ぶ案 (B3) | ボールを蹴れる選手の判定が、1 回だけの場面の 40 件中 28 件、乱数の試合の 6000 サイクル中 6〜11 サイクルで変わった |
| B1、B3、B4 の再現 | 今のライブラリで、B1 は異常終了と終わらないループ、B3 は異常終了、B4 は AddressSanitizer の報告になった。直した後は、どれも起きなかった |
| B4 の頻度 | 行動を決めた後に視覚メッセージが届き、蹴れる選手がいた場面のうち、その選手が消えた割合は、既定で 1575 回中 3 回、組を 1 つも作らない照合で 1405 回中 296 回 |
| 誤った使い方 (4.5.1 の表) の、視覚の照合 | 表のとおりに動き、AddressSanitizer と UndefinedBehaviorSanitizer の報告はなかった |
| 実際の試合 (helios-base、22 人) | 同期モードで、既定の照合と、4.5.1 の例の照合 (片方のチーム) で 1 試合ずつ (999 サイクル)、通常モードで、既定の照合で 1 試合 (299 サイクル) を動かし、どれも正常に終わった。例の照合は、既定と、視覚メッセージ 6,232 回中 89 回で違う対応になった |

- `docs/todo.md` を見直した (2.7)。

### 2027-01-02: 範囲を決め、計画書を書き直した

- D3〜D13 を決めた。初めの案から、聴覚の照合の分離 (Phase 4) と、B5〜B8 の修正を足した。
- 初めの案で決めることとして挙げた 4 つ (差し替えの範囲、2012 年の試作、B1〜B4 の修正、名前) は、案のとおりに決まった (D3〜D6)。
- Q1〜Q4 の影響を、helios-base の 10 試合と helios の 3 試合の記録で測った。結果は、todo.md の項目に書いた。この計画では、どれも変えない (D9)。
- 修正 (B1〜B8)、視覚の照合の切り出し、聴覚の照合の切り出しを合わせた形を、リポジトリの外で実装して確かめた。リポジトリには入れていない。

| 確かめたこと | 結果 |
|---|---|
| 聴覚の照合の切り出しの前後の比較 (乱数で作った試合) | 24 種類の条件の 288,336 サイクル、1,177,616 件の報告で、選手のすべての値に差 0 件 |
| 今のライブラリと、全部を合わせた形の比較 (実際の試合の再生) | helios-base の 5 試合と helios の 1 試合の、121 のログの 74,125 回の決定で、`id()` と `seenVelCount()` を除いて差 0 件。捕球の予測 (自分、味方、敵の最短のサイクル数と選手) も差 0 件 |
| Phase 1 の 25 個のケース | 今のライブラリと、全部を合わせた形の両方で、同じ期待する値で通った |
| 今のライブラリの照合を 1 か所ずつ変えた 105 個の版 | 25 個のケースが、すべて見つけた |
| Phase 2 の 8 個のケース | 全部を合わせた形で通った。今のライブラリでは、B2 と B4〜B8 の 6 個が失敗した (B1 と B3 は、異常終了するので動かしていない) |
| 聴覚の照合を差し替えたときの動作 (4.5.1 の表) | 表のとおりに動いた |
| AddressSanitizer と UndefinedBehaviorSanitizer | テストと、8 種類の条件の乱数の試合 (24,000 サイクル) で、報告 0 件 |
| ビルドとテスト | GCC と Clang で警告 0 件。CTest が 42 件中 42 件 (GCC) |
| Autotools | 警告 0 件 (GCC)。`make check` が 36 件中 36 件。`make distcheck` は動かしていない |
| 利用側のビルド | helios-base (`08cd912`)、helios (`189915f`)、soccerwindow2 (`eb8e5d2`) が、ソースを変えずに、警告 0 件、エラー 0 件でビルドできた (GCC) |

- 確かめる途中で、B5 の直し方を 1 つ直した。すでに知っているゴールキーパーの背番号が、聴覚で変わるときも、タイプを設定する。設定しないと、そのサイクルのボールを蹴れる選手の判定が、前の背番号のタイプで行われ、`ballReachStep()` も変わる。乱数の試合で見つけた。
- 確かめていないこと: CI と macOS。全部を合わせた形での実際の試合 (記録の再生だけを行った)。
- helios に、B7 の修正の追従 Issue を作った (https://github.com/helios-base/helios/issues/869 )。
- `docs/todo.md` の元の項目に、この計画書と Phase を書き足し、§8 の 10 項目を足した。チェック済みの 2 項目は、対応した Issue が閉じているので消した (2.7)。
- 計画の内容を確定し、計画 ID を LIB-08 とした。
- この後: Phase 1 (今の挙動を固定するテスト)。

### 2027-01-02: Phase 1 を実装した

- 今の照合の結果を固定するテスト `run_test_world_model_players` (33 ケース) を足した。実装したことと確かめたことは、4.1.2 に書いた。
- テストを作る間に見つけた、計画書の誤りと不足を直した。
  - U1 (6.1) と、照合の関数の中で読める値の表 (4.3.1): 聴覚の照合は、自分の位置が有効でないときも行われる。`matchHeard()` も呼ばれるので、利用者は `posValid()` などを確かめる必要がある。
  - 4.4.1 の設計では、`Localization` が所属の見えない選手に背番号を付ける場合に、結果が今と変わることがある。確かめ用のコードの、聴覚の照合の切り出しの前後を比べると、背番号を付ける条件を含む 9 通りの試合 (3,607 サイクルずつ) のうち 3 通りで、26〜60 サイクルに差があった。付けない 12 通りでは、差 0 件だった。受け入れるかどうかを、Phase 4 の初めに決める (3.3)。
  - B5 (4.2.1): タイプを設定しないことの影響は、まずボールを蹴れる選手の判定に出る。`ballReachStep()` が変わるのは、その結果を使うためである。
  - B2 を直すまで、UndefinedBehaviorSanitizer の報告が出る (6.1)。
- 確かめていないこと: macOS。
- この後: Phase 2 (照合の周りの不具合の修正)。

### 2027-01-02: Phase 2 を実装した

- B1〜B8 を、1 つずつ別のコミットで直し、ケースを 8 個足した。実装したことと確かめたことは、4.2.2 に書いた。
- 作る間に見つけた、前からある問題を 3 つ、`docs/todo.md` に記録した。どれも照合の外か、条件の狭いものなので、この計画では直さない。
  - 登録のないタイプの選手がいると、行動を決めるときに異常終了する (B3)。
  - 背番号の推定が、聞いたゴールキーパーの `goalie()` を false に戻す (B5)。
  - 初めて見えた選手の速度が、`seenVel()` と `seenVelCount()` に入らない (B7)。
- 計画書の誤りを直した。
  - 4.6: 所属不明のゴールキーパーは、直す前から `opponents()` の要素である。変わるのは `opponentObjects()`、`getTheirGoalie()`、`theirPlayer()` である。
  - 6.1 の注意: 直す前のライブラリで、B1 のケースは異常終了せず、終わらない。
- 確かめていないこと: macOS。修正した形での実際の試合 (記録の再生だけを行った)。
- この後: Phase 3 (視覚の照合の切り出し)。

### 2027-01-02: Phase 2 に B9 と B10 を足した

- B1〜B8 を直す間に記録した 3 つの問題を見直し、登録のないタイプ (B9) と、初めて見えた選手の速度 (B10) を、Phase 2 で直すことにした (D14)。1 つずつ別のコミットで直し、ケースを 2 個足した。実装したことと確かめたことは、4.2.2 に書いた。
- 背番号の推定が、聞いたゴールキーパーの `goalie()` を false に戻す問題は、`docs/todo.md` に残した。2 つの直し方を試作し、6 試合の記録の再生で比べた。どちらも、ゴールキーパーの推定の全体を変える。結果は、todo.md の項目に書いた。
- B10 を確かめる間に、捕球の予測が、何サイクル前に見た速度でも使うことがわかった。前からある癖で、照合の外のことなので、`docs/todo.md` に記録した (§8)。
- B1〜B8 の確かめの記録で、修正を元へ戻した変更の数を 1 つ少なく数えていたので、直した (4.2.2 の表)。
- 確かめていないこと: macOS。修正した形での実際の試合 (記録の再生だけを行った)。
- この後: Phase 3 (視覚の照合の切り出し)。

### 2027-01-02: Phase 3 を実装した

- 視覚の照合を、挙動を変えずに `PlayerMatcherDefault` へ切り出し、2012 年の試作を消した。実装したことと確かめたことは、4.3.2 に書いた。切り出しの前後で、選手のすべての値に差はなかった。
- 照合の関数の中で読める `WorldModel` の値の表 (4.3.1) を直した。計画の表では、`ball()` の向きと相対位置が、使える値に読めた。
- S11 に、B3 のタイプの設定が位置推定の後になったことを書き足した。影響を受けるのは、fullstate の後に行動を決めず、`localizePlayer()` の中で記憶の選手のタイプを読む `Localization` だけで、調べた利用側にはない。
- `docs/todo.md` の、喋った本人の位置の項目と、人数の制限の項目で、関数の名前を切り出した後のものに直した。
- 確かめていないこと: macOS。切り出した形での実際の試合 (記録の再生だけを行った。Phase 5 で行う)。
- この後: Phase 4 (聴覚の照合の切り出し)。初めに、3.3 のことを決める。

### 2027-01-02: Phase 4 を実装した

- 3.3 の場面を受け入れることに決め (D15)、聴覚の照合を `PlayerMatcherDefault::matchHeard()` へ切り出した。実装したことと確かめたことは、4.4.2 に書いた。
- 切り出しの前後で結果が変わるのは、D15 の場面と、比較で見つけた S20 の場面だけである。2 つの原因を取り除いた形では、どの条件でも差がないことを確かめた。S20 の場面も受け入れることに決めた (D16)。3.3 に書いていなかったので、Phase 4 の完了条件 (§5) に書き足した。
- `docs/todo.md` の、聴覚の照合の 2 つの項目で、指す関数を切り出した先に直した。`world_model.cpp` の行番号を書いていた 2 つの項目では、行番号を消した。
- 確かめていないこと: macOS。切り出した形での実際の試合 (記録の再生だけを行った。Phase 5 で行う)。
- この後: Phase 5 (`setPlayerMatcher()` の公開)。

### 2027-01-02: Phase 5 を実装した

- `WorldModel::setPlayerMatcher()` を公開し、利用者の照合で差し替えられるようにした。実装したことと確かめたことは、4.5.2 に書いた。
- 背番号の範囲の不具合 (B11) を、この Phase で直すことに決めた (D17)。差し替えの公開とは別のコミットで直した。
- `docs/todo.md` の元の項目 (選手の照合を `WorldModel` から分ける) にチェックを入れた。`setLocalization()` の使い方をコメントに書いたので、位置推定の既定の項目の記述も直した。
- 確かめていないこと: macOS。fullstate を使う設定での実際の試合。
- この後: 取り込みの準備 (`./bump-version.sh`、PR の案)。

### 2027-01-02: 版を付けた

- `develop` に新しいコミットはなかった (`2dce2f7` のまま)。`./bump-version.sh` で、この計画の版を `20270102.01` にした。`PlayerMatcher` と `setPlayerMatcher()` を使うプログラムが求める版は、この番号になる。
- 版を変えた後に、手元で確かめた。CMake (GCC) で警告 0 件、CTest 42 件が通った。Autotools (GCC) で警告 0 件、`make check` 36 件、`make distcheck` 36 件、`test/check_config_macros.sh` が通った。CI の版の検査 (`test/check_version_bump.sh origin/develop`) も通った (ライブラリのファイルの変更は 14 個)。
- この版の librcsc で、利用側の `develop` を Release でビルドした。helios-base (`08cd912`)、helios (`189915fa`)、soccerwindow2 (`eb8e5d2`) のどれも、ソースを変えずに警告 0 件でビルドできた (4.6)。
- §1 の、結果が変わる場合の説明に、計画の後から決めた B11 と S20 を足した。
- この後: PR を作り、`develop` に取り込む。
