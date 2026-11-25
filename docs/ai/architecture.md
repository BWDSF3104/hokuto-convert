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

## 状態

- 実装済みコード: なし（Phase 06 以降は実装開始指示待ち）
- 解析ツール: 未作成（Phase 01 で `tools/iso-analyzer` から）
- 外部依存: 未取得（PS2Recomp・GGPO・PCSX2 とも未導入）
- 方式: 暫定 B／フォールバック C／追加候補 D（承認待ち）
