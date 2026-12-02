# review table 再生成（包含関係ベース bulk 再付着）への方針転換（2026-12-02）

**Supersedes 関係**: `docs/ai/decisions/2026-12-02-review-giant-head-selfloop-table-reattachment.md` の「head→gap 一括置換禁止（1 件ずつのみ）」運用規定を、**table 再生成に限り supersede** する。per-entry candidate loop の記録・機構（audit・apply・検出手順）自体は有効なまま、review 系統の当面の進め方を本方針に切り替える。

## 指示（ユーザー 2026-12-02）

- 止点を 1 件ずつ直す追跡を終了し、判定ゲート 1 回に集中する。
- `register_functions.cpp` を、分割 body の実際の境界に基づき「各 entry がそのアドレスを実際に含む body」を指すよう再生成する。巨大領域（0x1cc430..0x2900c7）内部 entry の head（`FUN_001cc430`）参照を生成側で解消する。
- 根拠は生成物の宣言（`// Address: lo - hi`）の包含関係から機械的に取る。推測による付け替えは行わない。
- header prototype を再生成に合わせて揃える（gap 系 prototype 欠落を含む）。
- 検証は 1 回だけ: ビルド＋採取 run 1 回。到達 vblank・描画の有無（dma/gif/gsw）・止点を現状（vblank 214・止点 0x27e7f8・描画なし）と並べて報告し、継続可否はユーザーが判定する。次の壁の追跡は行わない。
- 既存の単点修正（0x11f570 登録・0x2900c0 gap 再付着・0x27e7f8 再付着）は再生成に取り込まれる想定。取り込まれず失われる場合は報告に明記する。
- 報告に再生成方法と、向き先が変わる entry 件数を含める。

## 実装方針

- 恒久スクリプト `tools/r004/pipeline/r004_regen_dispatch_table_from_bodies.py`:
  - generated 本体（`ps2_recompiled_functions_part_*.cpp` と `FUN_*.cpp` overlay）から `// Function:` + `// Address: lo - hi` + `void sym(` を宣言そのままに収集。
  - 既存 table 行（`g_ps2RecompiledFunctionTable[idx] = sym; // addr`）ごとに、addr を含む body のうち **最小 span** の body へ付け替える（同 span 複数= ambiguous は現行 sym が候補内なら維持、いなければ lo 最小）。候補無しは現行 sym を維持し `unresolved` として計上・報告。
  - 変更無い行は構造そのまま（行順序・idx・addr コメント不変）。dry レポートで統計を出してから `--apply`。
- prototype 同期: 新 table の向く sym が header に無ければ、body 定義行から prototype を生成し header 末尾（`#endif` 前）に追記。既存 prototype は削除しない。
- 検証ゲート: 再生成 → heavy（`background_build_heavy.ps1 -AutoRunCommand` で採取 run 自動起動）→ 採取 1 回 → 3 項目比較報告。

## 受理する構造的事実

- 領域重複（巨大 overlay body と split body の同アドレス包含）は最小 span 選択で決定論的に解決される。`RANGE_OVERLAP` 系警告の扱い（`decisions/2026-12-02-giant-overlay-range-overlap-handling.md`）は再生成後も table slot 権威の原則として維持する。
