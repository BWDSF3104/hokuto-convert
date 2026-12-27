# deltapages full モード frame 32 mismatch 静的切り分け（2026-12-28）

**Date**: 2026-12-28
**現象**: `rb-harness-deltapages-full-114`（Delta=0・BaseDiff）で `first_mismatch_frame=32`。BaseDiff 単独でも同じ。baseline full（BaseDiff 無し）は PASS。delta モード（Delta=1）は PASS。

## 構造（コード実査）

- harness の `rbSave`（`main.cpp:543-563`）は Delta=0 で全フレーム base save とし、`rbBaseDiffCount` の parity で full／baseDiff を交互に選ぶ（`fullAnchor = (rbBaseDiffCount++ % 2) == 0`）。`rbLoad` は最後の full anchor を loadState で復元し、以降の baseDiff を `loadStateBaseDiff` で逐次適用する（`main.cpp:573-600`）。
- `saveState` の baseDiff branch（`ps2_runtime.cpp:7000-7031`）は `g_ps2RdramDirtyBitmapBase` の union を read-only で収集し、bitmap を消費しない（full base branch `7076-7080` は re-base する）。
- `loadStateBaseDiff`（`ps2_runtime.cpp:7905`）は current rdram == previous base 前提で dirty ページだけを上書きし、適用後に base bitmap を re-base する（`7933-7935`）。
- excursion 中の `rbSave`（`main.cpp:624-628`）は誤入力フレームも ring に保存し、`rbBaseDiffCount` を進める。rollback 後の re-step は `rbSave` で上書きする（`642-648`）。

## 原因候補（静的・未確定）

1. **parity 汚染**: excursion の `rbSave` が `rbBaseDiffCount` を進めるため、rollback 後の re-step では forward pass と full／baseDiff の割り当てがずれる。frame 31 の baseDiff payload が forward pass のものと一致しない可能性（最も有力）。
2. **union の意味ずれ**: baseDiff save は「最後の full base 以降の union」だが、rollback restore 後の re-step では base bitmap が load 時に re-base されるため、次の baseDiff save の union 基準が forward pass とずれる。
3. **remainder**: baseDiff branch は `saveStateRemainder` を呼ぶが、`loadStateBaseDiff` の `applyRemainder` 既定 true で全 remainder を復元する。Delta=0 の chain では各 step 後に remainder が復元され直すため、frame 31 の remainder が forward pass と違う可能性は低い。
4. **fallback 判定**: `rdramDirtyData.size() == rdramDirtyPages.size() * 4096` の不一致時は fallback 計数で apply を飛ばす（`7940-7944`）。`load_failed=false` のため発生していない可能性が高い。

## 切り分け手順（measure 完了後）

1. 診断計装（診断のみ・既定 OFF）: `loadStateBaseDiff` 適用前後で rdram hash を取る（`[rb-harness]` 拡張）し、frame 31 restore の時点で乖離するか、re-step frame 32 で乖離するかを分ける。
2. `rbBaseDiffCount` の parity を excursion 前後でログ化し、frame 31 save が forward pass と同じ種別（full／baseDiff）かを確認する。
3. どちらでもなければ、baseDiff payload のページ集合を load 時 differ 集合（probe 方式）と比較し、union 欠落ページを特定する。
4. 修正は guest コード（native-first 承認範囲）だが、再ビルド＋judge＋両モード再検証が必須。delta モード（production）は PASS のため、full モード修正までは `PS2X_LOAD_DELTA_PAGES` の既定化・full モード性能主張を停止する。
