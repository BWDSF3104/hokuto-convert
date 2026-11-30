# Architecture（図・現状）

詳細は `docs/ARCHITECTURE.md`。本ファイルは構成図と現状状態のみ。

## 現段階（Phase 00〜05 調査中）の実構成

```mermaid
graph TD
  U[ユーザー: ISO パス / 実装開始指示] --> T[tools/ 解析スクリプト]
  T --> R[research/ 解析成果物]
  R --> D[docs/ 報告・方式選定]
  D --> G[ゲート判定 G1〜G4]
  G -->|合格| P[Phase 06 以降: src/ 未作成]
  G -->|不合格| F[方式 C / D へ分岐]
```

## 目標構成（方式 B 暫定・未実装）

```
Frontend(Win32/D3D11) ─ Input(SDL3) / Render(D3D11) / Audio(SDL3) / Network(GGPO)
        │
Simulation layer  ← GGPO の save/load/step 対象（描画・音声はここに入れない）
   Recompiled guest code(ps2xRecomp) + guest memory/CPU context + deterministic RNG + presentation event queue
        │
Data layer  原作素材 / AI 生成素材（対応表） / 技・判定 DB
```

## 実行時の heap / allocator 層（2026-11-26 確定）

住所・field・診断観測の正典は `docs/ai/reference/guest-heap-allocator-layout.md`。原因分類と修正案は `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md`。

```mermaid
graph TD
  L3[Layer 3 record manager sub_001CEC50 / gp-0x7BB0] -->|func_11F530| L2[Layer 2 game arena allocator func_11F210 / block 0x3088D0]
  L2 -->|func_28FF40 / func_119830| L1[Layer 1 guest dlmalloc func_119CB8 / state 0x2C7ED8]
  L1 -->|sys_alloc func_119A60 → func_11C270 → func_102E60| L0[Layer 0 syscall 0x3E EndOfHeap]
  L0 --> PORT[移植側 System.cpp SetupHeap/EndOfHeap / configureGuestHeap]
```

- 現状の停止点: Layer 1 が `nb=0x1700000` 系要求で `sys_alloc` へ到達せず 0 を返す → Layer 2 の arena base が 0 → free list head が 0 と区別できない → Layer 3 の record manager が生成されない。
- 移植側の不一致: `SetupHeap(size=0xFFFFFFFF)` を `kDefaultGuestHeapEnd = 0x1F00000` に丸め、ゲームの要求終端 `0x1FB1100` を収容できない（KI-20261126-14）。

## 状態

- 実装済みコード: なし（Phase 06 以降は実装開始指示待ち）
- 解析ツール: `tools/analysis/` と `tools/r004/` に恒久スクリプトあり。一覧は `AGENTS.md` §「記録の規約」と実ディレクトリを参照。
- 外部依存: PS2Recomp は `scratch/` に導入済み（生成 C++ はリポジトリ外）。GGPO・PCSX2 は未導入
- 方式: 暫定 B／フォールバック C／追加候補 D（承認待ち）
- **G1 旧 blocker**: heap 確保失敗 / record manager 未生成は解消。移植側上限 `0x02000000` と async callback stack floor `0x01F00000` の分離で `sub_001CDD40` 循環は未観測。技術的根拠の guest dlmalloc host-stub 化は残課題。
- **G1 現行 blocker**: R004 dynamic dispatch の未登録 handler。最新の blocker PC は `docs/ai/current-task.tsv` / `docs/ai/backlog.md` / `docs/ai/reference/r004-dispatch-candidate-loop.md` を参照。
- **性能現況**: 対戦デモ低 FPS が残る。窓別 perf/GS 解析は実施済みで、`alone` 高率・batch primitive 高が観測。重め source/build 実験は許可制。
