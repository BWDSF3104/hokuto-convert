# save 根本的に安くする設計調査（内訳確定・候補a〜g評価・probe計画・判断はユーザーのまま）

**Status**: 完了
**Date**: 2026-12-17
**Next Action**: 完了（設計 reference＋probe 計画まで・コード変更なし）。**ユーザー判断待ち**: probe 承認（推奨順序 1 件目 f-1 owned transition flag・`reference/save-redesign-candidates.md` §4-§5）／採用・既定化・実装開始はユーザー判断（自己判断しない）。stall Phase 1〜4 の実行とは独立（本タスクは md のみ・非干渉）。

## 意図 / 背景

ユーザー指示（2026-12-17）: save が高すぎるため根本的に安くする設計を調査・設計。stall 検証 Phase 1〜4 を妨げない並行作業（調査・設計文書のみ・コード変更なし）。背景（一般基準）: 一般的な rollback 格ゲーは state 10〜50KB・step+save ~2ms/frame 以下（depth 7）〜~4ms/frame 以下（depth 3）・再実行バースト 16.67ms 予算内。現行は .104 online steady ~8.4ms/frame・saveState ~2ms 級・state MB 級・depth 1 がやっと予算内・depth 3〜7 でカクつく。remainder delta は net≈0 で非既定化確定（dirty flag 粒度が粗く skip 希少が原因）。対象: (1) save 費用の現行内訳を最新実測で確定＋目標予算（save 単体 ≤0.5ms・step+save ≤4ms depth3／≤2ms depth7）の到達可能性、(2) 根本候補 a〜g（CoW/逆delta化・非同期snapshot・save頻度削減+resim補償・resim中間save省略・state削減・dirty粒度細分化・棄却済み案再確認）の比較評価、(3) 各候補に「save削減見込み／load・resim副作用／メモリ影響／実装規模／決定論リスク／採用確度」＋推奨順序＋最初の probe 1 件、(4) step 側律速の明記＋save=0 時の depth 上限計算。判断（採用・既定化）はユーザー判断のまま・設計と probe 計画まで。整合チェック＋commit/push 同時。

## 調査結果 / 変更内容

**設計正典: `docs/ai/reference/save-redesign-candidates.md`（新規作成・本 task の調査結果は同 document に集成）**。要点:

1. **save 内訳確定（§1.1・現行 exe dc20313・battle・N=10 delta 主体）**: save 合計 1208-1235us/F = saveDelta amortized 807.6us/F（rdram dirty copy 0.75MB/~123us＋remainder 6.307MB/~680us（iopSubsystem 90%: iop.ram 2MB volatile＋owned 2MB static＋spu2.ram 2MB volatile＋他 ~0.3MB）＋collect/metadata ~76us）＋saveFull amortized 408.6us/F（rdram full 32MB copy ~3.2-3.3ms・implied ~9.9GB/s＋remainder）。checksum 2413-2451us は診断 run のみ・本番は遅延化実質ゼロ（ggpo_session.cpp:951-955）。alloc/sync/metadata 無視できる（ring warm slot・single executor・no locks）。step 6249us/F（C1 adopted 後）。
2. **目標予算到達性（§1.3・burst モデル (D+1)×(step+save) ≤16.67ms）**: 現行 7.47ms → depth 1 のみ（D=1: 14.9ms ぎり／D=2: 22.4ms ✗・ユーザー観測と一致）。**save 単体 ≤0.5ms は組合せで境界的到達可**（f-1+e-1+e-2 → delta ~325us/F・full amortized ~355us/F = ~680us/F で未達 → N=60（amortized 58us/F）または a（full 消滅）で ~380-400us/F）。**step+save ≤4ms（depth3）／≤2ms（depth7）は save 設計単独では到達不可**（step ≤3.67/1.58ms が必要・-41%/-75%）。
3. **候補評価（§2・a〜g・各 6 項目付き）**: 採用確度 — f-1（owned transition flag）**中**（basis 最強: owned static 0/3000・変更 ~5-10 行・resim-safe 設計済・前回失敗原因を直接修正）＞ e-1（spu2.ram 省略）**低〜中**（IRQ 解決済・未確定 3 件は probe 必須）＞ d（resim 中間 save 省略）**低**（互換性未検証だが probe コスト最安: GGPO ソース読解＋既存 itrace 解析）＞ e-2（iop.ram ページ差分化）**低**／a（CoW）**低**（hook cost 未計測・経路網羅性未確認・ただし full 消滅の構造的価値）／c（keyframe）**低**（library 改変必須＋stall 増幅）／b（非同期 snapshot）**低**（benefit が a と重複・single executor 原則緊張）。
4. **step 律速＋save=0 上限（§3）**: save=0 でも (D+1)×6.25 ≤16.67 → **depth 1 が上限**（D=2: 18.75ms ✗）。depth 3〜7 は step 側対策なしには到達不可。burst 超過→peer-wait→oscillation（stall）連鎖は推測（Phase 3 結果待ち）。
5. **推奨順序（§4・ユーザー依頼による明示的推奨）**: f-1 → e-1 → d（並行可・コード変更不要）→ e-2 → a → c → b（非推奨）。**最初の probe 1 件 = f-1**（§5 に検証設計: skip 発火率計測＋counter A/B（.104・sample ≥2）＋.114 決定論ゲート＋判定基準事前固定）。
6. **棄却済み案再確認（§2-g）**: 圧縮／並列 memcpy／coalescing／EE・IOP 並列／VirtualProtect は棄却理由成立→対象外。**チェックポイント間引きは候補 c に統合**（14.5% 損益分岐の導出根拠が記録になく・現行 RB rate ~0.57%/frame は下回る→字面上棄却理由不成立だが実体は c の library 障壁）。**dirty 粒度変更（kGuestDispatchCycles）は f と別物**（当該棄却は checkpoint/dispatch 粒度・f は dirty tracking 粒度・射程外）。
7. **ユーザー背景数値の検証注記（§1.4・確定と書かない）**: 「dirty tracking ~0.9ms/frame」は記録未発見 — 記録済実測は rdram dirty marking **≈0**（Overhead A/B ratio 0.9871・ggpo-rollback-design §TIMING）→ 出典要検証・f の相殺は marking≈0 と 0.9ms の両ケース併記（f-1 は rdram marking を増やさないため相殺小さい）。「steady ~8.4ms」も記録未発見（実測成分合算 ~7.47ms＋その他 ~0.9ms の推定整合・要検証）。「saveState ~2ms 級」は内訳 §1.1 を正（saveState copy ~1354us・checksum 別項目）。
8. **既存決定との関係（§6）**: f-1 は remainder delta 非既定化決定（skip 希少が原因）の前提を変える設計だが決定 itself は覆さない — owned skip 有効性再評価は再計測＋ユーザー判断。

**変更ファイル**: `docs/ai/reference/save-redesign-candidates.md`（新規）／本 task file／`docs/ai/backlog.md`（P1 判断待ち集約に新項目ポインタ）。コード変更なし・run なし・stall Phase 1〜4 非干渉（md のみ）。

## Verification

- コード変更なし・run なし（調査・設計のみ・stall Phase 1〜4 非干渉）。
- ドキュメント整合チェック: `python tools/analysis/agents_pointer_check.py`（commit 前実行・結果は commit message に記録）。
- 数値の出典: save 内訳・RB rate・REMAINDER_PROF・marking Overhead A/B は既存実測記録（perf-shortfall task／ggpo-rollback-design §TIMING）を参照し、試算と実測を区別して記載（reference §1.4 の検証注記遵守）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
