# アプローチ根本見直し調査（semantic state抽出・ネイティブ置換・step削減・gate移行・段階移行・可読性・ソース管理棚卸し・設計とprobe計画のみ）

**Status**: 完了
**Date**: 2026-12-17
**Next Action**: ユーザー判断待ち — 最初 probe（post-C1 step 分解再プロファイリング・IOP RPC＋dirty page 分布同梱）の承認／方針転換（semantic state 抽出主軸化等）／ソース管理整備（runner_sources mirror 再同期タイミング・RUNNER_SRCS 拡張・manifest 文書化）／旧禁止「生成済み guest コード変更」の解除範囲 — 自己判断しない。設計正典: `docs/ai/reference/approach-native-rethink-design.md`。

## 意図 / 背景

ユーザー指示（2026-12-17）: 現行アプローチ（エミュレータ基準＋full machine save・step 6.25ms＋save 1.22ms）は一般 rollback 格ゲーの depth 3/7 予算（step+save ≤4/2ms）に届かず、save 側微調整では到達不可（save-redesign §1.3 で確定・save=0 でも depth 1 上限）→ **アプローチ自体を見直す**: (1) semantic state 抽出（一般基準 10-50KB 級へ）(2) サブシステムの native 置換・切り離し (3) step 自体の削減（削れる部分／削れない部分の分解）(4) 決定論担保方法の変更（gate 移行）(5) 段階移行計画（env ゲート並行実装＋A/B・現行方式を壊さない）(6) やらないことの明確化＋候補選定基準の更新（「ネイティブ移植の強みを使うか」）。併せてユーザー確認事項 A（ゲスト↔ランナー データ交換の実態と構造化 state save/load の流用評価）／B（可読性の段階的改善・全体書き直しは費用対効果で不可想定）と、ゲストコード改変の前提となるソース管理棚卸し（改変の差分追跡・再生成再適用・env ゲート・上流分離・manifest）。**調査＋設計のみ（コード変更なし・run なし）**— 採用・方針転換はユーザー判断。

## 調査結果 / 変更内容

- **新規 `reference/approach-native-rethink-design.md`（§0-13・設計正典）**:
  - §2 データ交換実態（確認事項A）: **既存複数チャネルで実在** — 同一プロセス＋共有 rdram（scene enum 0x30bfc1 quad 直読・main.cpp:783-793）／入力注入（pad backend injection mask・ggpo_session.cpp:771-773→1441→ps2_runtime.cpp:7222-7228・frame-locked）／save/load callback（GameState・§12.1 full machine scope）／関数登録（register_functions 507,089 slot＋stub 置換）／state_dump codec（charselect TCP）→ **semantic 抽出は既存チャネル乗車で実装可能**。
  - §3 semantic state 抽出: 特定方法（IR1 乖離 ~360B/6 BSS ページの既存 dump 解析・dirty page 183p/frame 分布 probe・checksum 範囲 bisect・Ghidra symbol 化は要領域のみ・既知構造 record manager 0x2FC4C0 等）＋**漏れ検出器**（semantic hash ∥ full checksum 並行照合・semantic 一致＋full 不一致＝scope 漏れ・移行中 full 維持）＋overlay vs 抽出コピー比較（**hybrid 推奨**: ring/history=抽出コピー・観測/hash=overlay）＋**流用評価**（GGPO callback/ring/checksum/codec/gate 機械は流用・scope 定義/抽出復元/漏れ比較器/フィールド監査は新規）＋効果（full base amortized 408.6→~50-100us/F 見積り・state 7.06→~1-3MB 見積り・dirty marking 917us の縮小余地＝semantic 領域限定 marking は C3 棄却と矛盾しない別機構）＋規模 M-L・リスク中・**確度中**。
  - §4 サブシステム native 置換: C1 前例（遅延評価 0.95ms/F adopted・per-call 固定費主体の発見・C2 構造的 unsafe 却下）＋run7 分解（advanceEeTimers ~2.3ms pre-C1・iopFlush 0.45-1.8ms・dispatch ~10.2K calls timing 未計装・dirty marking 917us 不可避・guest 実行残部 ~3.7-5ms 未分解）＋**post-C1 再プロファイリング未実施＝最初 probe**＋候補別評価（**IOP 分離/gate 最有力**: RPC audio-only は仮説未検証・確度中〜低／guest ホットパス native 置換: profile 依存・unknown／GS frontend・SPU2 step 側: 未計測／codegen 改善: upstream 干渉 risk・低）。
  - §5 step 削減: 削れる（timers 遅延化済・IOP gate・ホットパス・GS frontend）vs 削れない（ctx->pc store・scheduler checkpoint・DMA 状態・RNG/heap・dirty marking 全域）＋到達性: depth 3 に step ≤3.5-3.67ms（-41〜-44%）必要・IOP gate 単独では不足（4.45ms >3.67）→ **ホットパス分解が必須**・depth 7（-75%）は構造的に遠い。
  - §6 gate 移行: 現行（rdram checksum 本番実質ゼロ・drift 0・entry gate hash 0x15adf9999b186a51・cross-run・hash coverage check）→ semantic hash 主軸（KB-MB・per-frame ~us-ms 級）＋移行中 full 正維持＋漏れ検出器＋周期 checksum N=10 バックストップ。規模 S-M・リスク低・確度中。
  - §7 段階移行: Phase 0 probe→1 semantic scope v0＋hash 並行観測→2 semantic save/load A/B→3 IOP gate→4 gate 移行→5 cleanup（任意）・**全機構 env ゲート既定 OFF＝現行 bit-identical**（stall 実装前例踏襲）・probe は stall Phase 1〜4 後（.104 runner 直列）。
  - §8 やらないこと: save 微調整上限実証（最良組合せ ~0.4ms/F → step+save ≈6.65ms ≫ 4.17/2.08ms・save=0 でも depth 1 上限）→ **候補選定基準「ネイティブ移植の強みを使うか」への更新提案**（判断はユーザー）。
  - §9 可読性（確認事項B）: 全体書き直し不可（~2.29M 行・behavior-identical 証明不能・再生成矛盾）→ **段階的**（addr↔意味対応表 docs 層／hand-written 層 struct 切り出し／命名は hand-written 層のみ／ホットパス native 置換）＋挙動不変前提（対応表・命名=bit-identical 想定・切り出し・置換はゲート証明必須）＋生成 parts 手編集禁止（再生成消失 risk）。
  - §10 ソース管理棚卸し: nested repo（346 tracked・clean・HEAD 506d33b・origin=ran-j 上流・**自前 commit local-only＝上流分離保持**・生成物除外・hand-written runner exception tracking）＋main repo（runner_sources 55 files・**stale**: ggpo_session 621/133 行遅れ・main.cpp/ps2_runtime 未反映・generated 17/17 同一 ✓・register_functions 同一 ✓・**iop_* 7 files カバレッジ gap**）＋再生成手順文書化済（ps2recomp-scratch-environment §0.1）＋整備計画（mirror 再同期タイミングはユーザー判断・RUNNER_SRCS 拡張・自前改変 manifest 文書化・register_functions 単一保全点の扱いはユーザー判断）。
  - §11 候補評価まとめ表（probe/semantic/IOP gate/gate 移行/ホットパス/GS・SPU2/可読性/ソース管理 — 効果見込み・規模・決定論リスク・採用確度）。
  - §12 推奨順序: 0 ソース管理整備→1 **最初 probe = post-C1 step 分解再プロファイリング（IOP RPC＋dirty page 分布同梱・run7 observer 再利用・env ゲート）**→2 semantic 領域特定（static＋既存データ・probe と並行可）→3 scope v0＋hash 並行→4 semantic save/load A/B→5 IOP gate→6 gate 移行→7 cleanup。f-1（save 側・save-redesign）は独立並行キュー可・単一キューなら step 分解を先推奨。
  - §13 既存記録との関係＋**旧禁止「生成済み guest コード・ELF・IRX の変更」（R004/R010 調査スコープ記録）と本指示の関係: 禁止の解除範囲はユーザー判断**（未確認のまま確定扱いしない・hand-written 層優先を推奨として記録）。
- **`reference/save-redesign-candidates.md` §1.4 更新（背景数値3件の出典解消・2026-12-17）**: 「dirty tracking ~0.9ms/frame」＝**C3 run8b 実測 917us/frame**（~229K RDRAM write/frame×~4ns・pre-C1・旧「≈0」記録は別期 wall 計測で run8b が現行基準）／「steady ~8.4ms」≈ item2 v3 9.6−C1 0.95≈8.65ms 推定整合／「saveState ~2ms 級」＝item2 v3 save avg 2052us（pre-#2a 歴史的数値・現行 1208-1235us/F）。あわせて候補 a の hook cost 更新（229K 証拠 → ~0.7-2.3ms/F 可能性・損益分岐コスト側寄り）・f 相殺注記の出典解消・相互ポインタ（§6/関連/材料）追加。
- **コード変更なし・run なし**（調査＋設計のみ・実装はユーザー判断後）。

## Verification

- `python tools/analysis/agents_pointer_check.py`（docs 整合チェック・commit 前・結果は commit message に記録）。
- ソース管理事実実物照合: nested repo `git status`/`git log origin/main..HEAD`（clean・506d33b・346 tracked・自前 commit local-only）／main repo `git ls-files runner_sources`（55 files）／mirror vs build tree 行数差（ggpo_session.cpp 621 行・.h 133 行遅れ）／generated 17/17 同一・register_functions.cpp 同一／untracked 291 paths（既存雑多・非ソース）。
- データ交換チャネル実物照合: main.cpp:783-793（scene 直読）／ggpo_session.cpp:771-773・1430-1441（入力注入）／ps2_runtime.cpp:7222-7228（padBackend 消費）／ggpo_session.cpp:951-955（checksum 遅延化）。
- 数値出典: step 6249us（perf task pre 計測1）／save 1208-1235us（r3/rmd_ctl）／run7 分解・run8b 917us・item2 v3 9.6ms・C1 0.95ms（perf task）／REMAINDER_PROF・IR1 乖離（perf-shortfall task）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
