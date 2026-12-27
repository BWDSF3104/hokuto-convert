# 表示回復後のcheckpoint固定手順（既存スクリプトで実行）

**Date**: 2026-12-27
**Decision**: 表示回復（GGPO battle routeで最終・対戦定常点が正常）を確認したevidenceのみを対象にする。既定ON・性能主張更新はしない。

## 単一入口（2026-12-28 追加）

直接画像確認で表示正常と確認した後、次を 1 回で実行する（内部で既存スクリプトを順序実行し、失敗で即停止）:

```
pwsh -NoProfile -File tools/run/checkpoint_fix.ps1 -EvidenceDir <evidence> -ExpectedRunId <manifest run_id>
```

- `visual_record.json` が無い場合は登録まで完了し、promotion は exit 2 で停止する。visual_record は直接画像確認の記録として手作成し、再実行で promotion_check まで進む。
- 既存スクリプト単独での実行手順は以下（`checkpoint_fix.ps1` と同内容）。

## 手順（既存スクリプトのみ）

1. `pwsh -NoProfile -File tools/run/visual_gate_check.ps1 -EvidenceDir <evidence>` でverdict PASSを確認する。FAILならcheckpoint登録しない。
2. `pwsh -NoProfile -File tools/run/checkpoint_register.ps1 -EvidenceDir <evidence> -DryRun` で登録内容（ledger entry・generated archive対象）を確認する。
3. DryRunで問題なければ `checkpoint_register.ps1 -EvidenceDir <evidence>` を実行する。gate PASS・manifest/run_summary/gate_result必須・slug重複拒否・generated archiveは新only（上書きしない）で、失敗時はexit 1。
4. `pwsh -NoProfile -File tools/run/checkpoint_verify.ps1 -Slug <slug>` でledger entryを検証する。
5. visual_recordを作成し、`pwsh -NoProfile -File tools/run/promotion_check.ps1 -EvidenceDir <evidence>` でpromotion条件（gate PASS・ledger照合・visual_selection全pointのhash照合）を確認する。
6. 正常commit・artifact hash・capture保存は、ledger entry（manifest/exe/gate hash・per-capture hash）と `<EvidenceDir>/archive/generated/` で保持する。captureは上書きしない。

## 対象外

- visual gate FAILのevidence（18日reacquire2はrollback bracket FAILのため対象外）。
- 表示回復前の検証run（両レバーOFF・単独レバー）はcheckpoint登録しない。表示回復の判定はメインセッションでの直接画像確認を経て行う。
