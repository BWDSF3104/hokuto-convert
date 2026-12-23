# 生成器 pilot の作業分解と工数見積もり（2026-12-23・設計のみ・未着手）

`generator-pilot-file-plan.md` を根拠に、作業段・完了条件・judge 枠の必要回数を分解したもの。工数は目安（人日相当ではなく、作業段の相対規模）。

## 作業段

| 段 | 内容 | ファイル | 完了条件 | judge 枠 |
|---:|---|---|---|---:|
| 0 | 対象関数集合の仕組み（設定・既定は現行発行） | `code_generator.h`／`code_generator.cpp`／`config_manager.cpp` | 対象集合が空のとき全量再生成の差分が 0 件（`generated_equiv_gate`・count drift なし） | 1 回（差分 0 の確認） |
| 1 | Translator／Helper の発行先切り替え（`GPR_*` → `SHADOW_*`・`pc_local` 化） | Translator／Helper 12 ファイル＋`codegen_helpers.h` 集約 | 対象関数のみ `SHADOW_*` 発行・他関数は現行発行と同一 | 0 回（差分検査で担保） |
| 2 | `function_emitter.cpp` 2 パス化＋宣言・ガード発行 | `function_emitter.cpp` | liveness 単体検証 PASS（既存試験変換とのマスク照合）・smoke compile PASS | 1 回（対象関数 1 件の全量再生成） |
| 3 | `control_flow_emitter.cpp` 境界 materialize（direct call・dispatch・return） | `control_flow_emitter.cpp` | B 構成の差分が対象関数 1 件に限られる・harness delta/full PASS・verify mismatch=0 | 1 回 |
| 4 | B 構成の合格判定（step p50 400〜500µs 以上削減・p95 悪化なし・depth 4/8 burst 同方向・再測再現） | — | 合格なら段 5 へ・効果なし／回帰なら中止（対象集合から除外・切り戻し） | 1 回（再測含む） |
| 5 | C 構成のインライン化（ホット direct call 連結） | `control_flow_emitter.cpp` | B 合格が前提・連結対象の差分が対象関数 1 件に限られる・harness delta/full PASS・verify mismatch=0 | 1 回 |
| 6 | C 構成の合格判定 | — | 段 4 と同一基準。合格なら次点群への展開を検討 | 1 回（再測含む） |

## judge 枠の必要回数

- 最小: 段 0（差分 0 確認）＋段 2（B 投入）＋段 3（B 判定）＋段 4（再測）= **4 回**。
- C 構成まで実施する場合: 段 5（C 投入）＋段 6（再測）= **+2 回**（計 6 回）。
- 回帰時の復旧: 対象集合を空に戻す再生成＋judge = **+1 回**。
- 各 judge は `unified-release-ltcg-judge-114`（増分 ~40 分・強制再コンパイル ~74 分）。全量再生成の差し替えはフルビルドに近いため、段 2 以降は強制再コンパイル前提で計画する。

## 工数見積もり（相対規模）

- 段 0: 小（設定追加のみ）。
- 段 1: 中（375 箇所の機械的置換・発行ヘルパー集約が要否の判断点）。
- 段 2: 大（2 パス化＋liveness 計算・主要リファクタ）。
- 段 3: 中（境界発行・post-call 規律の `pc_local` 化）。
- 段 4〜6: 測定・判定のみ（実装なし）。
- 段 5: 中（連結のラベル名前空間化・`return` → `goto done` 置換）。

## 着手条件

- pc-shadow pilot（`sub_002ACB20`）の判定で効果が確認できること（実測改善）。効果なし／回帰の場合は生成器恒久化に着手しない。
- hot cluster 再測定で pilot 対象が確定していること（`hot-cluster-remeasure-plan.md`）。
