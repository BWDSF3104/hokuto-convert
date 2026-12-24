# Handover: KI-20261224-01 黒化を従来方式で確認・relay 区切り（2026-12-24）

## 1. 状況

- HEAD `4a0642cb`（branch `experiment/r010-callback-stack-isolation`）。
- KI-20261224-01（対戦遷移後の黒化）の原因は未特定だが、
  「採取アーティファクトか」は従来方式で否定済み。
  GS 表示バッファ自体が黒（ホストループ・GGPO step 両方で再現）。
- 判定用 exe は canonical release_ltcg（`ef3a601` ビルド・
  58,844,160 B）。sidecar manifest は nested HEAD `ea776c2`
  を記録しているが実バイナリは `ef3a601` 由来の注意点あり。
- 実行中のジョブなし（`capture_xcheck_104j` はユーザー指示で
  stop 済み、`r013_dump_check_104b` は完了・exit 0）。

## 2. 完了した作業

- キャプチャ方式の特定: 12/20 正常確認（f8000 タイマー 71）
  ＝オンライン capture（`PS2X_ONLINE_CAPTURE_FRAMES` →
  `pcsx2gs::snapshot`・step 境界）、12/6 対戦 frame.png ＝
  R013 dump（ホストループ・`PS2X_R013_TARGET_VBLANK`・
  `read_local(display1)` 直読み・target 13700 で対戦画像）。
  方式は変更していない。
- PrintWindow／CopyFromScreen ウィンドウ突き合わせ
  （104a-104j）はユーザー指示で中止。判定には未使用。
- `tools/rollback_gate/r013_dump_check_104.ps1` を新規作成し
  `r013_dump_check_104b`（exit 0・6m31s）で実行:
  target 8000 はロゴ表示（108,496 B）、target 13700 は
  純黒 2,328 B。詳細は KI-20261224-01「キャプチャ方式の
  確認」節・タスク §6.224。
- env-cut 範囲は閉鎖済み（`ki_envcut_alloff_104`:
  IOP_DELTA／FINAL_REMAINDER／IOP_FINAL 全 OFF でも
  f7900 純黒・scene trace・step p50 同一）。
- `d09ce14` 混在ビルド（手書き旧＋生成物現行）1-5 は全棄却。
  手書き＋生成物の混在ビルドは禁止（ユーザー指示）。
- prelaunch 機械検証 `tools/build/prelaunch_check.ps1`
  （`vs_main_release_ltcg.ps1` に接続・6/6 テスト PASS）・
  長期利用脚本の `tools/` 移行・恒常ルール
  `docs/ai/rules/script-management-and-prelaunch-check.md`
  は完了（`e3ddc52b`）。

## 3. 残タスク・次手

1. 全コミット単位の再生成 bisect（次セッションの主線）:
   HEAD 再生成忠実度を先に検証（`docs/ai/tmp/recomp_head_wt`
   は `ea776c2` detached・`/source-charset:utf-8` 行のみ
   削除済み・未ビルド）→ `ps2_recomp` 再生成 →
   `tools/analysis/split_parts.py` →
   `tools/analysis/generated_equiv_gate.py` で live 生成物と
   照合。忠実度が取れれば `d09ce14..ef3a601` の生成器
   差分（shadow 段 1-3・direct-call・noinline・pc-store
   omit・checkpointDue direct）を 1 コミットずつ切り分ける。
   既知の忠実度リスク: stage 0 再生成で cases 67312 vs
   live 68251（-939）・166 件の未説明差分。
2. nested `ea776c2` judge（rollback capture 搭載）→ 画面確認
   ゲート（メニュー・対戦中・最終フレーム＋ロールバック
   前後・depth 4/8）を通してから既定化・性能主張の更新。
3. `PS2X_LOAD_DELTA_PAGES` は既定 OFF のまま。対戦表示の
   画面確認が取れるまで既定化しない。

## 4. 重要な決定・制約

- キャプチャは従来方式のみ（オンライン capture／R013 dump）。
  PrintWindow 等の新方式で試行錯誤しない。
- 手書き＋生成物の混在ビルド禁止。bisect は全コミット単位
  （その時代の生成物、またはその時点での再生成）。
- precheck は廃止・judge 直行。ビルドは
  `background_build.ps1 start` 経由のみ・同期待ち禁止。
- AGENTS.md はセッション中の頻繁な編集を避け、relay 区切りで
  一括更新する（prompt キャッシュ無効化対策）。
- GS は GPU authoritative のみ（CPU GS フォールバック禁止）。
- .114 録画プロセス（EpgDataCap_Bon・Amatsukaze・x264*・
  x265*）には絶対に触らない。ホストゲート PASS 時のみ使用。
- 削除は `kilo-safe-remove`／`kilo-safe-rmdir` のみ。
  `current-task.tsv` は `task_manager` のみで更新。
- nested `scratch/vendor_unified/PS2Recomp` は local-commit
  のみ・push 禁止。ソースコメントは英語。

## 5. 画面確認ゲート（必須・ユーザー指示）

- 既定化／成果物切替のゲートは 3 点の画像判定必須:
  メニュー（tick ≥4250）・対戦中（tick ≥9000）・最終フレーム。
  対戦中は depth ≥4 のロールバック前後（pre／load／post）
  も必須（depth 4 と 8 の両方）。checksum 一致だけでは
  正常としない。純黒 PNG は 2,328 B・非黒判定は >10,000 B。
- 機械判定は `tools/rollback_gate/visual_gate_report.ps1`
  （`PENDING-IMAGE-REVIEW` が残る限り未完了）。

## 6. 脚本管理

- 長期利用脚本は `docs/ai/tmp/` に置かない。`tools/` 正規
  置き場＋自動テスト必須＋引数・既定値・fail-fast 挙動を
  ヘッダに明記。恒常ルール:
  `docs/ai/rules/script-management-and-prelaunch-check.md`。
- 投入前機械検証は `tools/build/prelaunch_check.ps1`
  （6 項目・fail-fast・C++ 事前コンパイル復活なし）。

## 7. 既定化・性能主張の禁止条件

- KI-20261224-01 が未解決（対戦表示が画面確認ゲートで
  正常と確認されていない）の間、`PS2X_LOAD_DELTA_PAGES`
  の既定化・性能主張の更新は行わない。

## 8. 未コミット・要注意事項

- 既存の未コミット変更（今回の作業では触っていない）:
  `AGENTS.md`、`docs/ai/rules/precheck-sync-execution.md`、
  `tools/rollback_gate/rdram_anchor_diag_verify_114.ps1`、
  未追跡の旧 watch ファイル等多数。relay commit には
  含めていない。AGENTS.md の更新は次セッションで区切り時に
  一括対応すること。
- `tools/rollback_gate/capture_xcheck_104.ps1` は旧ログ
  削除修正済みだが PrintWindow 系のため今後の判定には
  使わない（R013 dump が従来方式の正規手段）。

## 9. 入口ファイル

- `docs/ai/current-task.tsv`（アクティブタスク・next_action）
- `docs/ai/tasks/2026-12-19-native-first-audit-replan-step-reduction.md`
  （§6.224 まで）
- `docs/ai/known-issues/KI-20261224-01-battle-transition-blackout-114-judge.md`
- `docs/ai/reference/semantic-implementation-design.md`
- `docs/ai/reference/visual-gate-procedure.md`
- `docs/ai/reference/generator-unification-procedure.md`
- `docs/ai/reference/baseskip-post-judge-runbook.md`
