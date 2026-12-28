# dev exe 対戦入り spin の絞り込み（2026-12-29）

**Date**: 2026-12-29

## 実測数値（同一シナリオ: local play・deterministic・target 5000・capture 500-5000 step 250）

| ビルド | vsyncs=1024 時 gif_calls | gif_bytes | 平均/submission | 描画分布 |
|---|---|---|---|---|
| dev（最適化なし） | 700 | 168,784 | 241 B | 描画 4/21（f2500, f3750, f4750, f5000 のみ） |
| /O2 のみ | 698 | 158,462,656 | 227 KB | 描画 17/19（黒 f750, f2000） |
| LTCG のみ | 698 | 158,462,656 | 227 KB | 描画 17/19（黒 f750, f2000） |

- dev は速い（f500→f5000 が 4.19s ≒ 1074 fps 対 LTCG 750 フレーム 1.72s ≒ 436 fps）なのに gif_bytes が 940 倍小さい。速度仮説は数値で不支持。
- Snapshot diag（dev）: lag_us 8-15µs・`vsyncs_at_process` = capture frame・queue_depth=0。提示遅延ではなく、GS へ送られるデータ自体が小さい。
- 対戦入り時 spin: `ld $ra, 0x10($sp)` → `jr $ra` で target=0xab300c（ELF LOAD 範囲 0x100000-0x39b100 の外＝データアドレス）。スタック上の戻り先が破壊されている。

## コード経路

- `gif_bytes` は `gs_pcsx2_backend.cpp:741` で `work.data.size()` から計数。`gif_calls` は非ゼロ qwc の送信回数（:740）。両者は同数なのに bytes が崩れている＝**1 送信あたりのデータサイズの崩れ**。
- 送信元は `PS2Memory::submitGifPacket`（`ps2_memory.cpp:2576`）→ `pcsx2gs::submitGif`。データは DMA チェーン walk（:1701-1789）で作る `chainData` または `p.qwc * 16` バイトの chunk（flush :2298-2359）。
- qwc ヒストグラム計装（`PS2X_DMA_TAG_PROF`・:1704）は bucket 毎 1024 件で出力。/O2 実行では行が現れなかった（出力条件未到達か、exe が計装 commit より古い）。

## 候補（推測は推測と明記）

1. **guest 側 DMA タグ生成の崩れ（推測）**: 未最適化の guest コードが DMA チェーンのタグ（qwc）を小さい値/0 で書いている。chain walk は host 側で最適化非依存の意味だが、タグの書き込み元は guest 側。gif_calls が同数で bytes だけ崩れる現象と整合する。検証: qwc ヒストグラムで dev 実行時に bucket 0/1 が支配的か確認（計装入り新ビルドで実施）。
2. **スタック破壊（推測）**: 未最適化の guest 関数はスタックフレームが大きく、`$ra` の退避位置（0x10($sp)）が別の書き込みで上書きされる。対戦入り spin（データアドレスへの jr）と整合する。/O2 でスタックレイアウトが変わり正常化する。
3. **SPU2/vsync のずれ（未確認）**: `PS2X_SPU2_VSYNC_PROF` の出力は /O2 exe に計装が入っていないため未確認。snapshot diag では vsync 進行は正常（`vsyncs_at_process` = frame）なので、ずれは描画側ではなく音声側に限定される可能性。計装入り Release ビルドで比較する。

## 結論

- 要因は最適化レベル（/O2 のみで描画・GIF 送信量が Release と一致）。mainline 統合は未実施（設計変更・既定化は判断待ち）。qwc 分布と SPU2/vsync の比較は計装入り Release ビルド（`prof-release-ltcg-build-114`）完了後に実施する。
