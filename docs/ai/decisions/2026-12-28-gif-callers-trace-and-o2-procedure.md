# GIF 送信呼び出し元の追跡と /O2 比較手順（2026-12-28）

**Date**: 2026-12-28

## 追跡結果（コード実物）

- `gif_calls` は worker の `m_api->gif` 呼び出し回数、`gif_bytes` は `qwc * 16` の合計（`gs_pcsx2_backend.cpp:720-730`）。
- gif_calls がほぼ同一で gif_bytes だけ桁違いに小さい → 1 回あたりの qwc（転送量）が崩れている。
- 転送量は guest が DMA レジスタ（`channelBase + 0x20` の qwc）と DMA タグ（`tagQwc = tag & 0xFFFF`、`ps2_memory.cpp:1703`）に書いた値で決まる。runtime は guest の値に従って chainBuf を構築する。
- 崩れる箇所は guest 側のタグ/レジスタ書き込み（recompiled guest コード）に残る。runtime 側のゲートは無条件。

## 候補（推測・根拠付き）

1. **guest のタグ書き込み分岐（推測）**: 最適化で挙動が変わる読み取り（未初期化・競合・タイミング依存）が guest の DMA タグ生成に効き、qwc が 0 や小さい値になる。
2. **guest pacing（推測）**: `processDueDeadlines` の分岐で guest が GIF DMA を開始しない。決定論 OFF では step() precondition で実行できないため直接検証は未実施。

## /O2 比較手順（先行記録）

- 同一シナリオ（local play・deterministic・target 5000・capture 500-5000 step 250）で /O2 のみビルドを実行し、vsyncs=1024 時点の `gif_bytes` と描画分布を dev／LTCG／Release と比較する。
- 判定基準: /O2 で正常なら最適化レベルが要因（LTCG 要否の切り分けが進む）。/O2 でも黒なら最適化全般か別の要因か、次に測る単点を記録する。
