# 既存 evidence 検証の欠落一覧（2026-12-28 更新）

**Date**: 2026-12-28
**Decision**: 既存 evidence の検証経路に残る欠落を実物で確認し、解消済み／未解消を分けて記録する。未解消の欠落がある evidence は checkpoint／promotion 対象にしない。

## 解消済み

1. **runOnly profile の同期欠落** — runOnly は `background_build_remote.ps1` が同期しないため、.114 メインの `scratch/runs/vs2p/asset_vs2p_charselect_p2.bin` が欠け、`hist_current_ggpo_livegen_114` が run exit 2 で即時失敗した。asset（SHA256 `10B085E0…99E15`）と evidence 脚本 5 件を .114 メインへ手動同期し、retry `hist_current_ggpo_livegen_114_r2` で検証した。以後の runOnly 投入前に asset／脚本の存在と hash を確認する。
2. **生成物 live 出自の未検証** — `scratch/vendor_unified` の生成物 17 parts は陳腐化（part_000 `CA416D12…`）で、live import（`677606D4…`）と全件不一致だった。`prelaunch_check.ps1` に live 出自検証（check 7）を追加し、テスト 8 件 PASS で確認した。`vendor/new-ggpo` の live 生成物で置き換え済み（`--require-live` diffs=0）。
3. **checkpoint 手順の単一入口欠落** — `tools/run/checkpoint_fix.ps1` を追加し、gate → DryRun → 登録 → verify → promotion を 1 回で実行できる形にした。visual_record は直接画像確認の記録として手作成する。

## 未解消

1. **r2 evidence のローカル回収未実施** — `hist_current_ggpo_livegen_114_r2` は .114 `C:\Build\jobs\` にのみ存在し、ローカル `evidence/` への copy と artifact index 再生成が未実施（表示 FAIL のため checkpoint 対象外）。
2. **20日 historical rebuild の blocker 記録未更新** — `KI-20261226-20th-source-generated-missing.md` は live 生成物による再ビルドで実質回避済みだが、記録自体は未更新。
3. **checkpoint_register の generated archive 出典** — archive は `scratch/vendor_unified` から取得する。live 置き換え後の archive が live 生成物であることを、次回 checkpoint 固定時に `check_generated_origin.py --require-live` で確認する。

## 2026-12-28 追記（runOnly sync 欠落・未解消）

6. **runOnly profile は tools を sync しない** — `background_build_remote.ps1` は `runOnly` 時 `Invoke-Sync` をスキップするため、.114 の `ggpo_battle_evidence_run.ps1` が古い版のままとなり r4 が `-FrameDelay` 未対応で exit 1 した。投入前に変更した script を .114 へ手動同期し、再投入して running を確認した。恒久対策: runOnly 投入前に script 同期と relay profiles 同期を行う（`KI-20261228-remote-launcher-unknown-profile-misreport.md` と同種）。

## 2026-12-28 追記（厳密 bracket・未解消）

5. **r3 bracket の厳密性不足** — gate の緩い判定（loaded 前後になればよい・seat2 は真空 PASS）のため、r3 は post-session depth 4・8 の直前直後 bracket を証拠化していない（seat1 最大 depth 2・seat2 post-session rollback 無し）。checkpoint 有効範囲は表示正常・session・inBattle・depth <= 2 bracket に限定。gate は厳密化済み（`loaded-1`＋再実行パス／`lastSaved+1`・depth >= 4 と >= 8 必須）。depth 4・8 証拠は r4（FrameDelay 8・6400-6800 毎フレーム capture）で取得中。詳細: `decisions/2026-12-28-r3-bracket-strictness-scope-correction.md`。

## 2026-12-28 追記（解消済み）

1. **bracket 判定の pre-session rollback 誤判定** — `visual_gate_check.ps1` が session 前の rollback（loaded ≤ E）まで bracket 対象にしていたため、表示正常 evidence が gate FAIL になっていた。session 後イベントに限定するよう修正し、r3 evidence は gate PASS になった。
2. **run_binding 生成欠落** — `ggpo_battle_evidence_run.ps1` が run_binding を生成せず、checkpoint 登録が不可能だった。生成を追加し、r3 で登録・verify・promotion PASS を確認した。
3. **checkpoint_fix の gate 再実行による binding 破壊** — gate PASS 時は再実行をスキップするよう修正した。
4. **visual_record 未作成** — r3 について main session が contact sheet 全 34 タイル＋個別 capture を直接確認し `visual_record.json` を作成した。promotion は PASS。
