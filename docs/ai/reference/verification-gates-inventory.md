# 検証ゲート一覧（実行順・合格基準）

前提ルール: `docs/ai/rules/procedure-safety-checklist.md`（作業分解の記録・投入報告の並行作業明記・precheck 脚本化・同種失敗 2 回目停止）。

生成物切替・既定化・変換投入の共通ゲート。切替・既定化前に `change-verification-scope-rule.md` で検証範囲を導出すること。

## 実行順

1. **静的 precheck**（変換投入時）: spill 監査＋transform precheck＋part 単体スモーク＋等価性差分（`stage2_preconvert_check.ps1` → live コピー後 `smoke_compile_part.ps1`）。
2. **等価性差分ゲート**: `tools/analysis/generated_equiv_gate.py`（関数集合・スタブ集合（`ps2_stubs`＋`ps2_syscalls`）・re-entry case 充足・noinline 件数を hard gate・件数ドリフトは明示理由必須）。
3. **dev precheck**: `ninja_main_dev_noltcg.ps1 -Mode build`（compile-only・`background_build.ps1 start` 経由）。
4. **judge**: `unified-release-ltcg-judge-114`（manifest: vendor head・generated aggregate・flagcheck PASS を確認）。
5. **harness delta**: `rb-harness-114`（1200 frames・`first_mismatch_frame=-1`・`load_failed=false`）。
6. **harness full**: `rb-harness-full-114`（同条件・full save 経路）。
7. **battle 成立ゲート**: `unify-fixed-verify-114`＋`verify_battle_established.py`（両 seat `inBattle=1`・timing `n>0`・checksum 件数 >0）。
8. **judge 決定論**: 同レシピ judge 間 `checksum_seat_compare.py` seat mismatch=0（dev exe との比較は FTZ 差のため無効）。
9. **step 比較**: 2-seat verify の step p50/p95 をベースライン（fixed2: 4,183/4,837µs）と比較（改善方向・悪化時は取り消し）。

## 合格基準の要約

- harness 両モード PASS が必須（delta/full のどちらかだけでは不足）。
- battle 成立は harness では検出できない回帰系統のため 2-seat verify が必須。
- 決定論は同レシピ judge 間のみ有効。
- 等価性ゲートの FAIL は説明不能差分として切替停止条件（ドリフトは `--allow-count-drift` の理由記録が前提）。
- 計測 run は .114（judge 系）・.104 は .104 固有条件のみ。dev exe の性能比較は禁止。

## 関連

- 切替順序: `generated-switch-gate.md`。
- 検証範囲の導出: `change-verification-scope-rule.md`。
- harness 詳細: `tools/rollback_gate/README.md`。
- stage 2 変換チェーン: `stage2-conversion-verification.md`。
