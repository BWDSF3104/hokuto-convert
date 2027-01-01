# 表示回復後のcheckpoint固定とvisual mechanical gate強制化（実装案）

**Date**: 2026-12-27
**Decision**: 既存スクリプトへの組み込みで実装する。既定ON化・性能主張更新はしない。表示回復（GGPO battle routeで最終・対戦定常点が正常）を確認するまでcheckpoint固定もpromotionも行わない。

## 既存基盤（実物確認）

- `tools/run/checkpoint_register.ps1`：gate PASS・manifest/run_summary/gate_result必須・slug重複拒否・generated_partsを `<EvidenceDir>/archive/generated/` へ新only保存・route kindはrunner metadataから導出。
- `tools/run/checkpoint_verify.ps1`・`checkpoint_tag.ps1`・`docs/ai/checkpoints/ledger.json` 存在。
- `tools/run/promotion_check.ps1`：gate_result verdict PASS・ledger entryのmanifest_sha256照合・visual_recordがvisual_selection全pointをカバー・capture hash照合を要求。
- `tools/run/ggpo_battle_evidence_run.ps1` はfinalize後に `visual_gate_check.ps1` を呼ぶが、checkpoint_register/promotion_checkへの接続はない。

## 実装案（既存スクリプトへの組み込み）

1. **finalize連動**（`ggpo_battle_evidence_run.ps1` のggpo分岐末尾）:
   - `visual_gate_check.ps1` がPASSの場合のみ、`checkpoint_register.ps1 -EvidenceDir $evidenceDir` を自動実行する。FAIL時は登録しない（現行の拒否条件と一致）。
   - 登録失敗はrun全体をFAILにする（promotion条件4と同等のfail-closed）。
2. **capture保存の固定**: evidence dirは既存のまま保持し、artifact index（`refresh_artifact_index.ps1`）で索引化する。checkpoint_registerのgenerated archiveと合わせて、exe hash・manifest hash・capture hashをledgerに残す。captureの再生成・上書きはしない。
3. **promotion強制**: `promotion_check.ps1` を既定ONにせず、promotion実行時に必須呼び出しとして位置づける。ledger登録済みでgate PASSでも、visual_record未作成のままpromotionしない（promotion_checkが拒否する）。
4. **暗転許容は入れない**: 本案では暗転許容を導入しない。将来入れる場合は遷移紐付き・継続上限・回復確認のセットで、最終／対戦定常点は許容対象外とする（visual_gate_checkのblack_ratio判定を緩めない）。

## テスト

- `tools/run/tests/test_ggpo_battle_evidence_run.ps1`：gate PASS fixtureでcheckpoint_registerが呼ばれること、gate FAIL fixtureで呼ばれないことを確認する。
- `tools/run/tests/test_promotion_check.ps1`：visual_record欠落時の拒否を既存ケースで確認済みであることを前提に、checkpoint_registerの新only archive挙動を追加ケースで確認する。

## 残り（2026-12-28）

- checkpoint自動登録は `ggpo_battle_evidence_run.ps1` に実装済み（gate PASSかつrun_binding有りの場合のみ）。
- visual gateのcapture件数一致検証は実装済み。
- 残りはpromotion実行時のみ: `promotion_check.ps1` がgate PASS・ledger照合・visual_selection全pointのhash照合を強制する。promotion前にはvisual_recordを作成する。

## 適用条件

- 20日両レバーOFF検証でGGPO表示が回復した場合のみ、該当evidenceをcheckpoint登録する。18日reacquire2はvisual gate FAIL（rollback bracket）のため登録対象外。
