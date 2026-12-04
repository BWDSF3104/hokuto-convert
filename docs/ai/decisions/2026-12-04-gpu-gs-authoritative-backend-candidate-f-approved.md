# GPU GS authoritative backend candidate F 実施（2026-12-04）

**Date**: 2026-12-04  
**Status**: 採用（ユーザー指示）  
**Supersedes**: その26 の `host_avg +10%` 未満で GS 派生案を打ち切る判断。FPS 改善が 60 張り付きにならなければプロジェクトを継続しないという新たな成否ラインを優先する。  
**Related**:
- `docs/ai/decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md`
- `docs/ai/decisions/2026-12-04-fps-gpu-display-image-tee-design.md`
- `docs/ai/tasks/2026-12-04-gpu-gs-authoritative-backend-candidate-f.md`

## ユーザー判断

- 候補 F、つまり GPU authoritative GS backend を実施する。
- 目標は perf window（demo / battle）で `host_avg 60` 張り付き。
- 従来の `+25%` 段階基準は廃止。60 到達が成否ライン。
- 実装と計測は FPS 線（`.114` remote、`scratch/vendor_fps`）で進め、主線 jump-in 単点サイクルと並行させる。

## 技術方針

### 1. 決定論境界

- guest 可視な GS 意味論は CPU scheduler / CPU GS frontend 側に残す。
- 保持対象:
  - CSR の SIGNAL / FINISH / FIELD 更新
  - IMR / INTC 割り込み経路
  - SIGLBLID
  - DMAC `D_STAT`、CHCR、TADR、GIF_STAT FQC
  - VBlank tick、vsync callback、thread wakeup
  - local-to-host / StoreImage が実際に起きた場合の guest RAM への書き戻し
- GPU backend の完了タイミングを guest state へ伝播しない。
- GPU draw、GPU present、GPU queue backpressure を guest 側の event deadline 選択へ漏らさない。

### 2. backend 切替

- `scratch/vendor_fps` だけで CPU backend と GPU backend を切り替える。
- env 既定:
  - `PS2X_GS_BACKEND=cpu`
  - `PS2X_GS_AUTHORITATIVE=cpu`
- GPU candidate F 投入時:
  - `PS2X_GS_BACKEND=pcsx2`
  - `PS2X_GS_AUTHORITATIVE=1`
  - 必要に応じて `PS2X_PCSX2GS_DLL`、`PS2X_PCSX2GS_SCALE`、`PS2X_PCSX2GS_OPTIONS`、`PS2X_PCSX2GS_VSYNC` を指定。
- main dispatch tree `scratch/vendor` へは visual / state / perf gate 完了まで入れない。

### 3. Fixer型 adapter を起点とする

- 既存資産の推奨 seam: `PS2Memory::submitGifPacket()` 直前の path-tagged raw GIF supply。
- 理由:
  - PCSX2 GS は raw GIF stream + qword count を食べる。
  - 現行 `GSRasterBackend` は decoded primitive / upload 用で、Fixer の `gif(data, qwc)` と階層が違う。
  - VIF1 DIRECT、VU1 XGKICK、GIF PATH3 を単一の supply seam で拾える。
- native GIF shortcut は GPU authoritative 時に無効化する。
  - `tryProcessNativeGifImageUploadChain`
  - `tryProcessNativeGifPackedChain`
  - これらを残すと `submitGifPacket()` を飛ばして GPU supply が飛ぶ。

### 4. CPU frontend の役割

- GPU backend active 時は CPU raster を抑制する。
- CPU frontend は packet parsing と guest 可視 bookkeeping を維持する。
- `FINISH` で GPU present 完了を待つ経路は作らない。CPU 側の CSR bit 更新だけを guest 可視の完了証拠にする。
- readback / local-to-host が 0 の観測区間では readFifo adapter を省略可。非 0 が出たら CPU fallback または `read_local()` / `read_fifo()` 相当を追加する。

## 実装段階

### Stage 0: 設計確定

- candidate F の seam、env、backend 切替、決定論境界、失敗時の fallback をこの decision に固定する。
- 既存資産:
  - その19 decision の CPU/GPU 切替可能な backend 構成
  - Fixer clone の `pcsx2gs_api.h` と `dod_pcsx2_gs` 型 adapter
  - gate3/gate4 の readback/local-to-host/StoreImage 0 実測

### Stage 1: 最小プロトタイプで描画到達

- adapter skeleton を `scratch/vendor_fps` に追加。
- DLL 未取得時または open 失敗時は CPU backend へ fallback。
- GIF supply:
  - `submitGifPacket()` 前で `pcsx2gs::gif(path, data, bytes)` を呼ぶ。
  - PATH1 / PATH2 / PATH3 の path-tagged supply を優先。
- VSync supply:
  - scheduler VBlankStart で `GSRegisters` を `Pcsx2GsPrivRegs` 相当へ変換して `vsync(regs)` を呼ぶ。
- CPU presentation:
  - GPU backend active 時は host frame copy / texture upload を止める。
- ゲート:
  - compile / link 成功
  - fallback log を確認
  - DLL がある remote で visual frame が壊れないこと

### Stage 2: perf window 計測

- control:
  - 現行 CPU authoritative ninja LTO OFF control。
- candidate:
  - GPU authoritative adapter active。
- 窓:
  - `demo:9000-13700`
  - `battle:13000-25300`
  - `common:100-23300`
- 必須観測:
  - state compare `DETERMINISTIC`
  - `[gpu-authority-summary]`
  - `[gpu-local-to-host-summary]` / readback non-zero detector
  - `host_avg` by window
  - `frame.png` visual
  - `allocFailCount=0`
  - scheduler deadline に GPU wait が混ざっていないこと
- 成功ライン:
  - demo / battle で `host_avg 60` 張り付き。

## 60fps 未達時の扱い

- Stage 1 で DLL / shader staging が不足なら、それは実装失敗ではなく環境不足として記録し、staging 案を報告する。
- Stage 2 で DLL active なのに demo / battle が 60 に届かない場合:
  - CPU frontend parse、native shortcut 無効化、host presentation 停止、GPU queue backpressure、scheduler pacing を個別に測定する。
  - 原因候補ごとの小変更 A/B を行う。
- 60fps への見込みが立たない段階があれば、その時点の実測と理由を添えてユーザーへ判断依頼を出す。
