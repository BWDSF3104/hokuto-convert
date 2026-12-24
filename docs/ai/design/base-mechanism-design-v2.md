# ベース仕組み徹底 設計書 v2（レビュー待ち・実装は未確定）

v1（`b3957300`）のレビュー結果「現状では承認不可」への改訂版。
方向性（画面ゲート、全キャプチャ統計、battle/demo 区別、
生成物アーカイブ）は維持する。**P0・P1 の実装は本改訂版の
レビュー承認後とする。** 作業ツリーの実装ドラフトは v1 形の
まま凍結し、本書の形に差し替える。

適用範囲（訂正済み）: `.104` への新規ジョブ投入のみ控える。
`.114` のジョブ・調査・記録は通常どおり継続し、全体保留に
しない。`.114` 投入は投入前ホストゲートを通す。

原則: **減らすのは判別力のない重複だけ。判別力のある確認は
減らさない。** 負担は確認を減らすのでなく、機械化して
速くすることで解く。条件が実装できない項目は軽減せず
フルゲートのままにする。

## 1. 全投入経路の制御（P0-1）

- 入口は `tools/run/launch_job.ps1` 1 本（local）＋
  remote モード（`.114`・profile 方式）。直接
  `background_build.ps1 start`／`background_build_remote.ps1`
  の呼び出しは実行レベルで拒否する。
- 実行レベル拒否の仕組み（Common_Operations 側の変更要・
  別リポジトリのテスト付き）:
  `background_build.ps1 start` は preflight スタンプ
  `scratch/launch-stamps/<slug>.json`（`launch_job` が
  検証通過後に発行・単回使用・有効期限 10 分）を必須とし、
  スタンプが無い・期限切れ・slug 不一致なら起動せず
  終了コード非ゼロで拒否する。`background_build_remote.ps1`
  も同様に remote スタンプを要求する。
- 記録は成功・失敗とも全て `docs/ai/launch-attempts.jsonl`
  に追記する（slug・script/profile・kind・検証結果・
  投入時刻・終了コード）。拒否だけの記録は迂回検知に
  ならないため、投入成功後も最終状態を追記する。
- `-Kind build` では prelaunch を省略できない:
  `prelaunch_check.ps1` の呼び出しを分岐なしで必須化し、
  build kind で `-SourceDir`／`-BuildDir` が未指定なら
  投入を止める（省略スイッチは設けない）。
- パス・slug は正規化した実体で検査する:
  `GetFullPath`／`Resolve-Path` で絶対化・大文字小文字を
  区別しない比較・区切り文字の統一。slug 予約は排他的
  原子作成（`FileMode.CreateNew`）で
  `docs/ai/launch-reservations/<slug>.json` を発行し、
  既存なら投入を止める。evidence slug もディレクトリ
  作成の原子性で排他化する。
- remote モードの検証: 正本ミラー
  `tools/build/profiles/relay-profiles.json` から profile
  を取得し、コマンド脚本のパース・`prelaunch_check`
  （profile の SourceDir/BuildDir）・ローカル slug 検査・
  remote 側 `jobs/<slug>` の未使用検査を実施してから
  `background_build_remote.ps1 -Detached` へ委譲する。
  ホストゲート（`precheck-114`）と profile 実在性は
  launcher 内実装をそのまま使い、重複させない。
  同期後同一性（`verify_sync_identity.ps1`）は投入後の
  必須手順として記録に残す（自動化はレビューで判断）。

## 2. run 識別と証拠結合（P0-2）

- run ID: `<slug>-<session_id>`（session_id は起動時に
  生成する 12 桁 hex）。manifest・両 seat ログの
  LogPrefix・`run_summary.json`・`gate_result.json`・
  台帳エントリに同一 run ID を埋め込む。
- 証拠結合: ゲート実行時に `run_binding.json` を発行し、
  manifest・両 seat ログ・全キャプチャ・exe・
  `gate_result.json`・アーカイブ実体の SHA256 と
  run ID を列挙する。昇格・タグ・照合のたびに
  `run_binding.json` を再照合し、ファイルの差し替え・
  run ID 不一致・`gate_result.json` の生成時刻が
  `run_summary.json` より古い場合は拒否する。
- `run_summary` の PASS 単独を信頼しない: ゲートは
  ファイル実体から再判定し、台帳登録・昇格は
  `run_binding.json` の再照合を必須とする。

## 3. 画面ゲートの誤通過対策（P0-3）

判定は輝度平均・色数だけにしない。以下を全キャプチャに
計算し、`png_stats` へ記録する: 輝度平均・分散・色数・
**黒画素率**（輝度 < 8 の割合）・輝度ヒストグラム
（8 階級）・**領域別統計**（4 象限＋中央の輝度平均と
黒画素率）。

分布材料（既存キャプチャ 2,549 点・2026-12-24 実測）:

- 黒／ほぼ黒: 平均 0〜1.98・黒画素率 0.9 以上（38 点）。
- 正常の最暗: 平均 13.54（フェード中・色数 319・
  黒画素率 0.327）。対戦画面は平均 21.67 以上・
  黒画素率 0.48〜0.54（暗いステージ背景のため）。
- 正常の黒画素率最大: 0.8287（タイトル・色数 175）。

閾値案（レビューで確定）:

- 黒画素率 **>= 0.9** で FAIL（96% 黒＋4% 白の
  部分黒は 0.96 で捕捉。正常最大 0.8287 と分離）。
- 輝度平均 **< 5** で FAIL。
- 平均 < 20 かつ色数 <= 16 で FAIL（単色暗転）。
- 4 象限中 3 つ以上で黒画素率 >= 0.9 で FAIL
  （小 UI のみ表示）。
- 分散は単独判定に使わない（正常最暗 66・ほぼ黒最大
  311 と重なるため補助指標のみ）。

adversarial fixture で拒否を実証する（実装後のテスト）:
96% 黒＋4% 白・単色暗転・暗色ノイズ・小 UI のみ・
正常グラデーション（PASS）。輝度平均のみの判定では
96% 黒＋4% 白（平均 10.2）が誤通過することを
テストコメントに明記する。

## 4. キャプチャのイベント基準化（P0-4）

- 固定フレーム番号を主根拠にしない。キャプチャ計画は
  イベントで宣言する: メニュー遷移・両 seat の対戦入り
  （session established）・実際の rollback イベント
  （`[ggpo:rollback]`・SeatLog のフレーム）の直前直後・
  loop end・終了時点。
- 段階 1（ランナー変更なし）: 密なブラケットキャプチャ
  を取り、ゲートがログのイベントフレームと照合して
  「イベント ±40 フレーム以内にキャプチャがあるか」を
  検証する（後付け結合）。
- 段階 2（ランナー変更・別ゲート）: rollback イベント
  発生時の即時キャプチャ。段階 1 の検証を置き換える。
- 期待スキーマ: manifest のキャプチャ計画から期待
  ファイル集合を導出し、両 seat × 必須点の全組み合わせ
  を照合する。欠落・重複・未登録ファイルの混入は
  いずれも拒否する。

## 5. ルート判定の肯定証拠（P0-5）

- battle の肯定証拠（全て必須）: session established
  （両 seat）・`[ggpo:rollback]` 1 行以上・loop end
  `inBattle=1`・対戦キャプチャ・GGPO 接続イベント
  （`[ggpo:event] code=1001/1002`）。
- demo の肯定証拠: manifest の `route=demo` 明示＋
  単一ランナー証拠（R013 meta の `frame_source`・
  `reason=target-vblank` 等）＋デモ／タイトル画面の
  キャプチャ。**GGPO 証拠の不在を demo の証明にしない。**
- 不明・矛盾・部分証拠（例: session established のみ・
  `inBattle=0`）は拒否する。自己申告の route 値だけでは
  登録できない。

## 6. 昇格境界の機械化（P0-6）

- `gate_result.json` には `gate_profile`
  （`diagnostic`／`full`）・`run_id`・対象ハッシュ
  （manifest・exe）を必須化する。
- 段階分け: `diagnostic` はキャプチャ存在＋黒判定
  のみ（診断用）。`full` は §3・§4 の全条件。
  diagnostic の PASS は昇格に使えない。
- `promotion_check.ps1` は次を全て必須とする:
  route=battle・`gate_profile=full`・`checkpoint_verify`
  の実行（ハッシュ・台帳チェーン・結合の再照合）・
  `run_binding.json` の再照合。1 つでも欠ければ
  終了コード非ゼロで止まり、`promotion_receipt.json` を
  発行しない。receipt なしでは既定化・性能主張・
  復旧タグへ進めない（タグ脚本も receipt と
  commit 一致を確認してから作成・push する）。

## 7. P1

- 台帳の改ざん検出: エントリに `prev_hash` と
  `entry_hash`（エントリ本体の正規化 JSON の SHA256）
  を連結し、書き込みはロックファイル＋一時ファイル
  原子置換で排他的に行う。`checkpoint_verify` が
  チェーンを再計算し、切れ・改ざんで拒否する。
- アーカイブ: コピー後に実体をハッシュ検証し、
  検証通過してから `archive_manifest.json` を原子的に
  書き確定する。復元の保証範囲は **生成 parts＋
  register のみ**（exe は同梱しない。exe はソース
  コミットから再ビルドし、生成物ハッシュで照合する）。
  保持は gate PASS battle のみ最大 3 件。単一環境
  保管を避けるため、台帳にはアーカイブのハッシュ一式
  を記録し、生成物はソースコミットから再生成可能な
  ことを保証範囲に明記する（アーカイブは高速パス）。
  削除は明示承認のもと `kilo-safe-rmdir` のみ。
- 使い捨て脚本: 2 回目は内容ハッシュで同一性を識別し、
  `tools/` 相当の登録＋テストが無い場合に 2 回目投入を
  拒否する（レジストリ `docs/ai/tmp-script-registry.json`
  にハッシュを記録）。
- 負担は end-to-end 実測で示す: 事前検証（launch_job
  DryRun 0.94 秒・prelaunch 2.19 秒）＋run（target 9000
  で 62 秒）＋ゲート（30 PNG で 2.54 秒）。目視対象は
  seat 別に定義する: seat あたり menu・battle_entry・
  rollback_before・rollback_after・final の 5 点
  （計 10 点）。残りは機械統計のみ。

## 8. レビュー後に確定させる事項

- §1 のスタンプ方式の詳細（有効期限・単回使用の実装箇所）。
- §3 の閾値確定（黒画素率 0.9・平均 5・色数 16）。
- §4 段階 2（ランナーイベントキャプチャ）の要否。
- アーカイブ保持 3 件の容量上限（≒300 MB）。
