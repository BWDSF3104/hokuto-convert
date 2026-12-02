# jump-in 一括許可の線引き維持と vendor_fps rebase 承認（2026-12-03 回答）

**Status**: 決定（ユーザー回答）
**Date**: 2026-12-03
**Slug**: 2026-12-03-jumpin-batch-answer-fps-rebase
**Supersedes**: なし（`docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md` を置き換えず、範囲と後続手順を確定させる追加決定）

## 回答の内容

1. **AGENTS.md の導線更新を承認**: §「jump-in 欠落系統の標準手順（要点）」の「**一括再生成・一括登録は禁止**」行は、禁止のルール本体を残したまま、**return stub 型の型限定一括に対する例外ポインタ**（`docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md` の形状条件・手順・退行時の二分探索）を付け加える形へ書き換えた。他の型・一括再生成に対する禁止は有効のまま。
2. **形状外の 138 件は追加判断なし**: 型限定の線引きを維持し、従来通り**単点サイクル**で扱う（一括化しない・追加の承認要求もしない）。
3. **vendor_fps rebase を承認**: FPS 調査用の `scratch/vendor_fps` ツリーへ jump-in 成果を反映する rebase を承認。実行順の計画（run9 判定 → 項目7 入力案 → vendor_fps rebase 実行 → 報告 2 本）どおり進める。

## 実施内容

- AGENTS.md 編集: §jump-in 要点の禁止行に例外ポインタ（型限定・このバッチ限り・形状外は引き続き禁止）を追記。§「実行環境・ビルド運用」のユーザー指示表に 2 行追加（本 decision と batch approval decision への参照）。
- `docs/ai/reference/r004-jump-in-gap-loop.md` §標準手順3 の「機械的な一括再生成・一括登録は禁止」文に例外ポインタを付け、§候補状態表の形状外行を「単点維持（追加判断なし）」へ更新。

## vendor_fps rebase の手順（承認済み・実行待ち）

- 対象: `scratch/vendor_fps/PS2Recomp`（FPS 系統専用・クラッシュ側 `scratch/vendor` へ混入させない）。
- 反映する jump-in 成果: `tools/analysis/r004/candidates/` の単点 7 件（0x1fb510・0x1fb290・0x1fb180・0x1fd3f0・0x1fcee0・0x1fe7f0・0x1fd820）と return stub バッチ 16 件（run9 で検証済みとなった分のみ。棄却行があれば除く）。
- 適用方法: `python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py <candidate> --apply` を vendor_fps ツリーに対して 1 件ずつ（バッチファイルは 1 ファイルで一括）→ audit PASS 確認。vendor_fps 側の GS 診断・本命 GS 変更とは分離したまま。
- 検証: local では run しない（FPS 調査は local runner 禁止）。正典コマンド `pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <profile> -SyncVendorFps` で `.114` remote job に投入し、`fps-pdb-vendor-fps-minimal-off` / `fps-pdb-vendor-fps-pure-unset-off` gate profile で実行結果（FPS・到達点）を取る。remote job-runner script / receiver 自体は変更しない。
