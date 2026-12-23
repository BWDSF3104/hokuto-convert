# 等価性ゲートの pilot 適用手順（2026-12-23・設計のみ・未実施）

生成器レベル pilot（A 現行／B 常駐＋PC ローカル／C B＋連結）の等価性ゲートを、既存の後段変換ゲートへの対応付けで文書化する。判定分岐: `generator-level-pilot-verdict-branch.md`。測定契約: `measurement-contract.md`。

## 対応付け

| 既存ゲート（後段変換） | 生成器レベル pilot での対応 |
|---|---|
| 説明不能差分 0（`generated_equiv_gate.py`・ハードゲート） | 全量再生成の差分検査: ハードゲート（関数集合・stub 集合・re-entry case・noinline 数）＋ count drift の明示理由で差分を記録。後段変換と生成器発行の差分は発行順序・空白・コメントの差に限られることを確認する |
| `audit_shadow_spill.py`（spill 監査・violations=0） | 生成器側 liveness の単体検証: live-out マスクを `apply_gpr_shadow.py` が発行した spill マスク（採用済みの stage 2 関数 5 件）との差分比較で確認し、同一のマスクが出ることを担保する（`audit_shadow_spill.py` はマスク自体を出力しないため、照合対象は変換発行結果とする） |
| `transform_precheck.py`（括弧バランス・影シンボル照合） | 生成器発行後の `smoke_compile_part.ps1`（実再コンパイル）で担保する（括弧バランス・シンボル解決はコンパイルで検出） |
| `stage2_preconvert_check.ps1`（spill 監査＋precheck＋等価性差分） | 上記の全量差分検査＋単体検証＋smoke compile の合成で担保する |
| harness 両モード（`rb-harness-114`／`rb-harness-full-114`） | 変更なし: A/B/C を同一 judge レシピ・同一 harness レシピで測る。dev exe での性能比較は禁止 |
| battle 成立・mismatch=0（2-seat verify） | 変更なし: `unify_verify_114.ps1`（投入版 VendorPrefix／GeneratedHash／Tag）で battle 成立・決定論 mismatch=0 を確認 |

## 手順（1 件ずつ・固定順序）

1. **対象関数集合に追加**: 生成器設定に pilot 対象関数名を 1 件追加する（既定は現行発行）。生成器変更自体は残してもよいが、対象集合が空のときは現行発行と同一になることを差分検査で担保する。
2. **全量再生成**: 同一入力 ELF から全 17 parts を再生成する。
3. **差分検査**: `generated_equiv_gate.py`（現行 live 基準）でハードゲート違反が 0 件であることを確認し、count drift の理由を記録する。対象関数 1 件の差分に限られることを差分確認する。
4. **liveness 単体検証**: 生成器側の live-out マスクと `audit_shadow_spill.py` の判定結果を照合する。
5. **smoke compile**: `smoke_compile_part.ps1 -Part <NNN>`（実再コンパイル確認）。
6. **dev precheck**: `background_build.ps1 start` → `ninja_main_dev_noltcg.ps1 -Mode build`。
7. **force-rebuild → judge**: `force-rebuild-part0NN-114` → `unified-release-ltcg-judge-114`（manifest の vendor/generated/flagcheck・exe 更新日時/サイズを確認）。
8. **harness delta/full** → **2-seat verify**（battle 成立・決定論 mismatch=0）。
9. **合格判定**: step p50 で 400〜500µs 以上削減（または 10% 以上）、p95 悪化なし、depth 4／8 burst 同方向、再測で再現（`measurement-contract.md`）。中止条件: 100µs 未満の改善、p95／burst 悪化、spill 相殺。

## 記録先

- 差分検査の結果（ハードゲート・count drift の理由）は task ファイルに §6.17x として記録し commit+push する。
- A/B/C の実測値を `measurement-contract.md` の形式（p50／p95／burst 分離・save full/delta 分離）で記録する。
