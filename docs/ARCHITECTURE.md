# ARCHITECTURE（暫定・Phase 05 確定まで暫定扱い）

選定根拠は `docs/RESEARCH_RESULTS.md` §9 と `docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md`。**Phase 06 以降の実装はユーザーの実装開始指示まで行わない。**

## 暫定方式 B の層構造

```
[Frontend (Win32/D3D11)]
   ├─ Input  (SDL3)      → 8方向 + A/B/C/D/E（弱P/強P/弱K/強K/ブースト）を guest 入力へ
   ├─ Render (D3D11)     ← GS 置換層。原作座標系（640×448 基準）→ 表示解像度へ変換
   ├─ Audio  (SDL3)      ← SPU2 置換層
   └─ Network(GGPO)      ← 入力同期・ロールバック制御
              │
              ▼
[Simulation layer]  ← ここだけ GGPO の save/load/step 対象
   ├─ Recompiled guest code (ps2xRecomp 生成 C++)
   ├─ ps2xRuntime 相当の guest memory / CPU context / syscall dispatch
   ├─ Deterministic RNG（guest newlib 互換・状態保存）
   └─ Presentation event queue（演出・SE は「発生した」記録のみ保存）
              │
              ▼
[Data layer]  高解像度素材（AI 生成）・原作素材・技/判定 DB（JSON/バイナリ）
```

## 原則

1. **simulation と presentation の完全分離**。GGPO の save/load は simulation 層のみ。描画・音声は再実行しない（副作用にしない）。
2. **内部座標系は原作座標系で固定**。表示解像度（1920×1080 / 2560×1440 / 3840×2160）を変えても当たり判定・フレーム進行を変えない。本作の既定内部解像度は **640×448**（R008）。640×480 化は表示領域の拡大であり、可視領域変化は「カメラ/クロップ」として simulation 外で扱う。
3. **固定 60FPS・1 フレーム step**。headless（描画なし）で step できること。
4. **状態は直列化可能**。guest RAM・CPU context・RNG 状態・演出イベントを保存対象とし、保存漏れは desync 検出テストで発見する。
5. **AI 推論は対戦中に行わない**。素材生成はオフラインの前処理。失敗した素材は原作画像へ戻せる対応表を持つ。

## 方式フォールバック

- G1/G2 不合格 → 方式 C（ロジック再実装）。層構造は同じ（recompiled guest code の位置を自作 simulation が置き換える）。
- 方式 D（PCSX2 上ロールバック）は G4 の結果で可否。採用にはユーザー承認が必要。

## 技術スタック（暫定）

| 領域 | 選定 | 状態 |
|---|---|---|
| 言語 | C++20（PS2Recomp 統合基準） | 仕様書 C++23 案は Phase 06 で見直し |
| ビルド | CMake 3.20+ / Ninja / MSVC | PS2Recomp と一致 |
| 再コンパイル | ran-j/PS2Recomp（GPL-3.0） | 適合性測定中（R004） |
| 静的解析 | Ghidra + Capstone | PS2Recomp 推奨手順に一致 |
| 原作基準 | PCSX2（Debugger 経由で観測） | 未導入 |
| 描画 | Direct3D 11（GS 置換層） | 暫定 |
| 入力/音声 | SDL3 / SDL3 Audio | 暫定 |
| ネット | GGPO（pond3r/ggpo・MIT）＋ UDP/P2P（必要時リレー） | 第一候補 |
| テスト | GoogleTest ＋ ps2x_tests ＋ 決定論性テスト | 未整備 |
| データ | JSON（技・判定 DB）／バイナリ（素材） | 未整備 |

## 外部依存の管理

PS2Recomp・GGPO・SDL3 等は `vendor/` に submodule または pinned archive で置き、**ライセンス・バージョン・コミット SHA・加えた変更**を `docs/ai/reference/external-input-paths.md` と `docs/RECOMPATIBILITY.md` に記録する。原作 ISO・BIOS・抽出素材・生成された guest 派生コードはコミットしない。
