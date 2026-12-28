# chain walk 早期終了のピンポイント（2026-12-29）

**Date**: 2026-12-29
**計装**: `PS2X_DMA_CHAIN_PROF`（nested repo・既定 OFF・scratch のみ）。同一シナリオ（local play・deterministic・target 5000・capture 500-5000 step 250）。

## dev の終了分岐（2686 回の chain walk・channel 0x1000a000 のみ）

- **全て `exit=id-end id=0`**（`ps2_memory.cpp:1732-1736` の id 0 → endChain）。cap（4096）・stall・out-of-range・translate-exc・irq-tie は 0 件。
- tags: min 3・max 240。chainBytes: min 192・max 533,792・avg 37,242。合計 100,034,064 bytes。
- qwc 分布は bucket 1（qwc 1-15）のみ。bucket 2/3 は出力なし。

## Release との比較

- vsyncs=4096 時: dev `gif_calls=2235 gif_bytes=33,970,688`（平均 15.2 KB/call）対 Release `gif_calls=2202 gif_bytes=929,913,392`（平均 422 KB/call）。呼び出し回数は同数で、1 送信あたりのデータ量が 27 倍違う。
- qwc ヒストグラム: Release は bucket 1 最大 1,217,536・bucket 2 267,264・bucket 3 1024+。dev は bucket 1 最大 61,440 のみ（約 20 分の 1）。
- SPU2/vsync は dev でも lockstep（ずれなし）。

## 判定

- host の chain walk はタグを正しく辿っている。dev では guest が書くタグ列が id=0（END）で 3-240 タグで終わるため chainBuf が小さくなる。**早期終了の分岐は id=0 の endChain で確定**。
- 原因は guest 側の DMA チェーン生成コード（生成 parts）の挙動で、未最適化ではタグ列が短くなる（推測: チェーン構築ループのインデックス/ポインタ進行が最適化に依存）。host 側の修正では直らない。
- 修正案: チェーン生成 guest 関数を特定し、生成コード側でタグ列の構築を最適化非依存にすること。generator・transform・mainline への統合は設計判断であり、本記録では実施しない。scratch 分離での検証は、guest 関数特定後。
- 次の単点切り分け: chain walk 開始直前の guest PC を記録し、タグ列を書く guest 関数を特定する（Ghidra / 生成 parts の静的解析）。推測は推測と明記する。
- 生成 parts は `0x1000A000` を直接参照せず、guest が IO アドレスへ直接書き込む形（メモリ層で捕捉）で DMA を開始するため、静的 grep では関数を特定できない。Kernel/Stubs/GS.cpp の mode 0 送信とは別経路（mode 1 チェーン）。
- 修正は生成 parts の変更（generator 判断）であり、scratch 分離での検証は guest 関数特定後。mainline・generator・transform への統合は実施しない。
