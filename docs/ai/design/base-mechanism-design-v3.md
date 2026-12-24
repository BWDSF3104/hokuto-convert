# ベース仕組み徹底 設計書 v3（再レビュー待ち・実装は未確定）

v1（`b3957300`）・v2（`37aa2e84`）・暗転追補 v2.1
（`b0ac3e32`）のレビュー結果（承認不可・P0 全件「一部塞がれた」）
への改訂版。方向性は承認済み。**P0・P1 の実装は本改訂版の
再レビュー承認後とする。** 実装ドラフトは v1 形のまま凍結。

適用範囲: `.104` への新規ジョブ投入のみ控える（本セッションでは
解除済み）。`.114` のジョブ・調査・記録は通常どおり継続。

原則: **減らすのは判別力のない重複だけ。判別力のある確認は
減らさない。** 負担は確認を減らすのでなく、機械化して
速くすることで解く。条件が実装できない項目は軽減せず
フルゲートのままにする。

## 拒否テスト一覧（受け入れ条件・先に固定）

各テストは下記の設計要素で拒否される。実装後のテストスイートは
この一覧を全て含むこと。

- 偽造スタンプ（slug のみ・引数変更後） -> §1 スタンプ結合
- 89.9% 黒＋10.1% 白を全領域に分散 -> §5 点種別プロファイル
  （色数・黒画素率・平均の複合）
- 偽 transition 宣言（定常点に遷移を偽装） -> §10
  イベント紐付け
- 古い receipt の再利用 -> §8 receipt の run ID・ハッシュ結合
- 台帳巻き戻し（エントリ削除） -> §9 外部信頼起点
- 別 run の証拠混入 -> §2 run ID・`run_binding` 再照合
- 同一画像の使い回し（seat 間・点間） -> §6
  使い回し禁止
- 直接投入（スタンプなし） -> §1 実行レベル拒否
- build kind の prelaunch 省略試行 -> §1 省略不可
- 暗転から回復しない run -> §10 回復確認
- diagnostic PASS の昇格試行 -> §6（§6 昇格境界）
- demo 証拠の battle 登録 -> §7 肯定証拠

## 1. 全投入経路の制御とスタンプの信頼境界（P0-1）

- 入口は `launch_job.ps1` 1 本（local）＋ remote モード
  （`.114`・profile 方式）。直接 `background_build.ps1 start`
  ／`background_build_remote.ps1` の呼び出しは実行レベルで
  拒否する。
- スタンプは slug だけを結合しない。スタンプ内容:
  slug・run ID・kind・脚本実体の SHA256・引数の正規化
  JSON の SHA256・profile 名・host・SourceDir／BuildDir の
  正規化絶対パス・発行時刻・有効期限（10 分）・nonce。
  `background_build.ps1 start`／`background_build_remote.ps1`
  はスタンプ実在・slug／run ID／内容ハッシュ一致・期限内・
  単回使用（使用時に消費）を確認し、1 つでも欠ければ
  起動せず終了コード非ゼロで拒否する。
- **脅威モデル（保証範囲を正直に書く）**: 本機構が防ぐ
  対象は (a) 事故的な迂回（直接投入の忘れ・古い証拠の
  再利用・引数変更後の古いスタンプ使用）である。
  **同一ユーザー権限を持つエージェントによる意図的な
  偽造は、同一ユーザー構成では原理的に防げない。**
  意図的偽造は「防ぐ」のではなく、スタンプ発行・投入
  記録との照合で**検知**する対象とする。防げないものを
  防げると書かない。
- 記録の完全性: `launch_job` は投入呼び出しの**前**に
  START イベントを `docs/ai/launch-attempts.jsonl` へ
  同期書き込み（ディスク flush 付き）し、書き込みに
  失敗したら投入しない。ACCEPTED（start 返却後）も記録。
  終端は `background_build` の完了フック
  （`launch_terminal_hook.ps1`）が TERMINAL を追記する。
  異常終了の検出は `launch_audit.ps1` が START 記録と
  `.status` ファイルを突き合わせ、TTL 超過の TERMINAL
  欠落を FAIL とする。
- `-Kind build` では prelaunch を省略できない:
  `prelaunch_check.ps1` 呼び出しは分岐なしで必須とし、
  build kind で `-SourceDir`／`-BuildDir` 未指定なら止める。
  省略スイッチは設けない。
- パス・slug は正規化した実体で検査する（絶対化・
  大文字小文字区別なし・区切り文字統一）。slug 予約は
  排他的原子作成（`FileMode.CreateNew`）で
  `docs/ai/launch-reservations/<slug>.json` を発行し、
  既存なら止める。evidence slug もディレクトリ作成の
  原子性で排他化する。
- remote モードの検証: 正本ミラー
  `tools/build/profiles/relay-profiles.json` から profile
  を取得し、コマンド脚本のパース・`prelaunch_check`
  （profile の SourceDir/BuildDir）・ローカル slug 検査・
  remote 側 `jobs/<slug>` の未使用検査を実施してから
  `background_build_remote.ps1 -Detached` へ委譲する。
  ホストゲート（`precheck-114`）と profile 実在性は
  launcher 内実装をそのまま使う。

## 2. .114 remote の同期後同一性（P0-2）

同期後同一性確認は投入後の手順にしない。投入前の
前提条件とする: `launch_job`（remote モード）が同期
対象の生成 parts・脚本・register のハッシュ一覧を
ジョブメタとして送信し、`.114` 側の job-runner が
**同期直後・configure／build の前に**実体ハッシュを
照合する。不一致ならジョブを開始せず終了コード非ゼロ
で止める。ローカル側の `verify_sync_identity.ps1` は
投入後の二重確認として残すが、主判定は remote 側の
開始前照合とする。

## 3. run 識別と証拠結合（P0-4）

- run ID: `<slug>-<session_id>`。session_id は **96 bit**
  （24 桁 hex）で、現行 48 bit 案は採用しない。
  manifest・両 seat ログの LogPrefix・`run_summary.json`
  ・`gate_result.json`・台帳エントリに同一 run ID を
  埋め込む。
- `run_binding.json` は `run_summary.json` を含め、
  manifest・両 seat ログ・全キャプチャ・exe・
  `gate_result.json`・アーカイブ実体の SHA256 と
  run ID を列挙する。binding 自体の真正性は
  binding 内部の `binding_hash`（正規化 JSON の
  SHA256・自身を除く）で担保し、検査時は binding
  ファイルを信用せず**ファイル実体から binding を
  再導出して比較**する。証拠と binding の両方を
  差し替えても、再導出比較で不一致になる。
- 検査と使用の間の差し替え（TOCTOU）: 昇格・タグは
  検査直後に binding を再照合し、receipt に binding
  ハッシュを刻む。検査と使用の間に同一ユーザー権限で
  差し替えられることは §1 の脅威モデルどおり
  「検知対象」（receipt 照合の不整合）であり、
  原理的防止は保証しない。
- アーカイブとの確定順序: アーカイブ実体のハッシュ
  検証が完了してから `archive_manifest.json` を
  原子的に書き、台帳登録は `archive_manifest.json`
  の実在を必須とする。`run_binding.json` は
  `archive_manifest.json` のハッシュを含む。
- `run_summary` の PASS 単独を信頼しない: ゲートは
  ファイル実体から再判定する。

## 4. 画面ゲートの誤通過対策と点種別プロファイル（P0-5）

判定は輝度平均・色数・黒画素率・分散・ヒストグラム
（8 階級）・領域別統計（4 象限＋中央）を全キャプチャに
計算し、`png_stats` へ記録する。

分布材料（既存キャプチャ 2,549 点・実測）:

- 黒／ほぼ黒: 平均 0〜1.98・色数 1〜12・黒画素率
  0.9 以上（38 点）。
- タイトル／メニュー（f4500・f6000）: 平均 22.07〜
  22.24・色数 175〜3,430・黒画素率最大 0.8287。
- 対戦中定常: 平均 21.67〜24.8・色数 3,430+・
  黒画素率 0.48〜0.54。
- フェード中盤（遷移点）: 平均 13.54・色数 319・
  黒画素率 0.327。

点種別プロファイル（閾値は分布の分離根拠付き）:

- **タイトル／メニュー**: 黒画素率 < 0.9・色数 >= 100・
  平均 >= 10（正常最大 0.8287 との分離）。
- **対戦中定常**: 黒画素率 < 0.7・色数 >= 1,000・
  平均 >= 15（正常最大 0.5416・色数 3,430+ との分離）。
- **最終フレーム**: 対戦中定常と同じ閾値・暗転許容なし。
- **遷移点**: §10 の許容条件のみ。統計閾値は
  フェード中盤（平均 13.54・黒画素率 0.327）を
  正常として通すため、遷移点には平均 >= 10・
  黒画素率 < 0.9 の緩い上限のみ適用する。

89.9% 黒＋10.1% 白の全領域分散例（平均約 25.8・
黒画素率 0.899・色数 2）は、タイトルでも対戦中でも
色数条件で拒否される。黒画素率のみの判定では通過
し得るため、複合条件を必須とする。

adversarial fixture（実装後のテスト）: 96% 黒＋4% 白・
89.9% 黒分散・単色暗転・暗色ノイズ・小 UI のみ・
正常グラデーション（PASS）。各 fixture の合否を
閾値確定の根拠として記録する。

## 5. キャプチャのイベント結合（P0-6）

- キャプチャ計画はイベントで宣言する（メニュー遷移・
  両 seat の対戦入り・実際の rollback イベント・
  loop end・終了時点）。
- rollback イベントの結合: SeatLog のイベント
  フレーム F に対して、**前**キャプチャ（F-40 < t <= F）
  と**後**キャプチャ（F < t <= F+40）の両方が
  seat 別に存在すること。±40 の根拠: GGPO の最大
  予測深度は 8 フレーム（`GGPO_MAX_PREDICTION_FRAMES`）
  で、40 はその 5 倍の余裕。キャプチャ間隔 20 フレーム
  のブラケット設計と整合する。
- 使い回し禁止: 別 run のファイル混入は §3 の結合で
  拒否する。同一 run 内で、**発散入力の開始フレーム
  以降**に同一ハッシュのキャプチャが両 seat で
  出現したら拒否する（発散前は両 seat が同一状態の
  ため同一ハッシュが正常）。seat 内の重複ファイル名
  はファイルシステムで不可能なため、期待集合との
  差集合（欠落・未登録混入）を拒否条件とする。
- 段階 2（ランナーイベントキャプチャ）は別ゲート。
  段階 1 の後付け結合が実測で不足した場合は
  段階 2 へ移行する判断を記録する。

## 6. ルート判定の肯定証拠仕様（P0-7）

証拠は `{source: ファイルパス, seat, run_id, order: ログ行順序}`
で記録し、判定は出所・seat・run ID・順序・矛盾条件を
全て満たす場合のみ行う。

- battle の肯定証拠（全て必須）: session established
  （両 seat・同一 run ID）・`[ggpo:rollback]` 1 行以上
  （両 seat）・loop end `inBattle=1`・対戦キャプチャ・
  GGPO 接続イベント（`[ggpo:event] code=1001/1002`）。
- demo の肯定証拠: manifest の `route=demo` 明示＋
  単一ランナー証拠（R013 meta の `reason=target-vblank`・
  `frame_source`）＋デモ／タイトル画面のキャプチャ。
  demo 証拠は GGPO ログから独立して成立しなければ
  ならない（GGPO 証拠の不在を証明にしない）。
- 矛盾条件（いずれも拒否）: session established が
  片 seat のみ・`inBattle=0`・rollback があるのに
  session established が無い・run ID の不一致・
  順序の逆転（loop end が session established より前）。
  不明・部分証拠も拒否する。

## 7. 昇格境界と receipt（P0-6 / P1）

- `gate_result.json` には `gate_profile`
  （`diagnostic`／`full`）・`run_id`・対象ハッシュ
  （manifest・exe）を必須化する。`diagnostic` は
  キャプチャ存在＋黒判定のみで、昇格に使えない。
- `promotion_check.ps1` は次を全て必須とする:
  route=battle・`gate_profile=full`・
  `checkpoint_verify` の実行（ハッシュ・台帳チェーン・
  結合の再照合）・`run_binding.json` の再照合・
  アーカイブ実在。1 つでも欠ければ止まり、
  `promotion_receipt.json` を発行しない。
- receipt の発行主体は `promotion_check` のみ。
  receipt は run ID・`gate_result` ハッシュ・
  binding ハッシュ・verify 結果ハッシュ・台帳エントリ
  ハッシュ・claim・commit を結合する。古い receipt の
  再利用は run ID／ハッシュ不一致で拒否される。
- 強制範囲: `checkpoint_tag.ps1` と既定化記録脚本
  `record_claim.ps1` は receipt と commit 一致を
  必須とする。**直接の git 操作（receipt なしで
  手動コミットする）による迂回は技術的には防げない
  ため保証範囲外**とし、レビュー観点として検知する
  と明記する。

## 8. 台帳チェーンの外部信頼起点（P1）

- エントリに `prev_hash` と `entry_hash`（正規化 JSON
  の SHA256・genesis は固定値）を連結し、書き込みは
  ロックファイル＋一時ファイル原子置換で排他的に
  行う。`checkpoint_verify` がチェーンを再計算する。
- チェーン単独では巻き戻し（エントリ削除）が
  検出できないため、信頼起点は **git にコミットされた
  台帳先頭ハッシュ** `docs/ai/checkpoints/ledger-head.json`
  とする。登録ごとに先頭ハッシュを更新してコミットし、
  `checkpoint_verify` はチェーン先頭とコミット済み
  先頭ハッシュの一致を必須とする。巻き戻しは
  コミット済み先頭との不一致で検出される。

## 9. アーカイブの原子性・保証範囲・複製（P1）

- 確定順序: `archive/.staging/` へコピー -> 実体を
  ハッシュ検証 -> 検証通過後に `archive/generated/`
  へ原子的にリネーム -> `archive_manifest.json` を
  原子的に書き確定。検証に失敗したら staging を
  破棄し登録を止める。
- 保証範囲: **生成 parts＋register のみ**。exe は
  アーカイブしない。復元は「アーカイブ実体から
  直接」または「ソースコミットから再生成して
  アーカイブハッシュと照合」のいずれか。再生成功は
  保証ではなく実証事項として記録する。
- 単一環境リスク: `archive_manifest.json` のハッシュ
  一式は台帳に記録し、台帳先頭ハッシュは git に
  コミットする。parts 実体は `.104` の `evidence/`
  にのみ置くため単一環境依存は残る（明示）。
  二重保管は `.114` の relay share
  （`\\192.168.2.114\Build\relay\archives\<slug>\`）
  への複製を設計判断として残す（実装はレビュー後）。
- 保持: gate PASS battle のみ最大 3 件。削除は明示
  承認のもと `kilo-safe-rmdir` のみ（自動削除なし）。

## 10. 暗転許容（v2.1 追補の確定仕様）（P0-10）

許容する遷移は列挙で固定する: nav の START 押下
（メニュー -> キャラ選択・キャラ選択 -> 対戦入り）と
session established のフェードインのみ。遷移元と
遷移先の定常点は両方とも非暗でなければならない。

- 連続 2 点の単位は**キャプチャ点**（フレームでない）。
  120 フレームの根拠: START 押下の保持時間は
  75 フレームで、フェードはその保持内に完了する
  ため、120 は保持時間＋キャプチャ間隔 20 の余裕。
- 回復までの最大距離: 遷移点の直後の定常点
  （次の宣言済み定常点）。回復点が欠落・暗い場合は
  不合格。
- battle_entry の分類: session established フレーム
  以内〜+40 フレームのキャプチャは遷移点、
  +40 超は対戦中定常（暗転許容なし）。
- 最終フレームと対戦中定常は暗転許容の対象外。
- 敵対的テスト（実装後）: 偽 transition 宣言
  （遷移イベントのログ行が無いのに暗い定常点を
  遷移点とする）・遷移先が暗い・連続 3 点の暗い
  遷移点・battle_entry 定常点が暗い・回復点欠落。
  正常な暗転を含む run が合格することと併せて
  実証する。

## 11. 使い捨て脚本のハッシュ識別（P1）

2 回目は内容ハッシュで同一性を識別する:
`docs/ai/tmp-script-registry.json` に投入済み
tmp 脚本の SHA256 を記録し、同一ハッシュの 2 回目
投入は `tools/` 相当の登録＋テストが無い場合は
拒否する。限界: 1 バイトでも編集すれば別ハッシュ
になるため、内容がほぼ同じでも「初回扱い」になる。
ハッシュは同一性の機械的識別であり、意図の同一性
までは保証しない（明示）。

## 12. 負担の end-to-end 実測範囲と合格基準

- 範囲: 投入（launch_job preflight＋prelaunch）から
  昇格判定（ゲート＋`checkpoint_verify`＋
  `promotion_check`）まで。run の壁時間は別枠で記録。
- 実測済み（2026-12-24）: launch_job DryRun 0.94 秒・
  prelaunch 2.19 秒・ゲート（30 PNG）2.54 秒。
  run（target 9000）は 62 秒。
- 合格基準: preflight＋ゲートの合計 10 秒未満。
  目視対象は seat 別に menu・battle_entry・
  rollback_before・rollback_after・final の 5 点
  （計 10 点）。残りは機械統計のみ。
- E2E の完全な実測は実装中でもよいが、範囲と
  合格基準は本書で先に固定する。
