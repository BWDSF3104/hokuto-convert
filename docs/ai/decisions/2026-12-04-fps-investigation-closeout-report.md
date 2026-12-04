# FPS 調査完了棚卸し報告（2026-12-04）

**Date**: 2026-12-04
**Status**: 採用（FPS 側調査のクローズ報告）
**Related**:
- `docs/ai/tasks/2026-12-03-gpu-gs-feasibility-investigation.md`
- `docs/ai/tasks/2026-12-04-gpu-gs-authoritative-backend-candidate-f.md`
- `docs/ai/decisions/2026-12-03-drivereview-v3-final-report.md`
- `docs/ai/decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md`
- `docs/ai/decisions/2026-12-04-gpu-gs-authoritative-backend-candidate-f-approved.md`
- `docs/ai/decisions/2026-12-04-gpu-candidate-f-stage1-pass-main-integration-gate.md`
- `docs/ai/decisions/2026-12-04-fps-gpu-display-image-tee-design.md`
- `docs/ai/decisions/2026-12-04-run-only-measurement-route.md`

## 1. 結論

FPS 側調査は、候補 F の remote overlay で battle-side host tick/sec 60 を確認した時点でクローズできる。

ただし、これは main dispatch tree への統合完了ではない。候補 F は `scratch/vendor_fps` / `.114` remote 側での合格であり、main 側 PCSX2GS backend 統合は main wall 側の診断結果が確定するまで保留する。

現在の FPS 調査の結論:

- 本命の FPS 改善候補は候補 F: GPU authoritative GS backend。
- CPU GS 微調整系統は候補 F 前の基準では目標未達。
- GPU display tee だけの候補 B は速度不採用。
- CPU authoritative 維持は安全側 control として残す。
- main 統合は候補 F の remote 合格だけでは行わず、同一 main dispatch tree での backend hook A/B が必要。

## 2. 数値サマリ

### CPU GS 基準 control

- DriveReview v3 fixed control:
  - `fps_full_rebase_gate_2`: demo `9000..13700 host_avg=11.35`
  - `fps_v3_minimal_ltoff_1`: demo `9000..13700 host_avg=11.3`
  - 以後の固定 control は LTO OFF / ninja deterministic を基準にする。

- candidate F control stage2 target23300:
  - remote `fps_gpu_authoritative_control_stage2_23300_1`
  - meta: `vblank=23300`, `host_tick=9739`, `elapsed_s=847.135`
  - perf: demo `11.4`, battle `11.5`, common `11.5`

### 候補 B display tee

- remote control2 vs candidate:
  - state compare: vblank `100..13700` `DETERMINISTIC`
  - visual: `frame.png` SHA256 一致
  - candidate perf: demo `11.6`, common `11.6`
  - wall: candidate `517.048s`, control `517.502s`, `-0.09%`
  - 判定: `+10%` 未満、`+25%` 遠い。不採用。

### 候補 F candidate GPU authoritative

- stage1 target13700 clean pass:
  - `fps_gpu_candidate_worker_unlock_diag_1`
  - `buildExit=0 runExit=0 exit=0`
  - meta: `vblank=13700`, `host_tick=2190`, `elapsed_s=36.4867`
  - host tick/sec 約 `60`
  - state compare vs control: vblank `100..13700` `DETERMINISTIC`
  - visual: `RADH vs THOUTHER` 実写画面

- stage2 battle-side run-only:
  - target9000: `host_tick=1056`, `elapsed_s=17.5846`
  - target13700: `host_tick=2224`, `elapsed_s=37.0512`
  - target23300: `host_tick=3535`, `elapsed_s=58.9014`
  - derived host tick/sec:
    - demo `9000..13700`: `60.000`
    - battle `13700..23300`: `60.000`
    - common `100..23300`: `60.016`
  - state compare vs control target23300: vblank `100..23300` `DETERMINISTIC`

- stage2 normal candidate target23300:
  - remote `fps_gpu_candidate_stage2_23300_2`
  - meta: `vblank=23300`, `host_tick=3496`, `elapsed_s=58.2514`
  - overall host tick/sec: `59.98`
  - `[perf]` 窓ログなし。window 単位は run-only target metas から導出した。

## 3. 採用した項目

### 3.1 候補 F: GPU authoritative GS backend

**判定**: FPS 改善候補として採用。remote 線では clean pass。

**根拠**:
- PCSX2GS adapter が remote `.114` で動作し、demo / battle 窓で host tick/sec 60 を維持。
- state hash が control と `DETERMINISTIC`。
- visual frame が実写画面として正しい。
- scheduler VBlank で `vsync(regs)` を供給し、`submitGifPacket()` 前で raw GIF を GPU backend へ供給する seam が機能した。

**統合範囲**:
- 採用は remote FPS 線のみ。
- main dispatch tree への統合は未実施。
- 統合判断ゲートは `docs/ai/decisions/2026-12-04-gpu-candidate-f-stage1-pass-main-integration-gate.md` を正典とする。

### 3.2 CPU frontend authoritative 維持

**判定**: 採用。guest semantics の安全側として必須。

**保持対象**:
- CSR の SIGNAL / FINISH / FIELD 更新
- IMR / INTC 割り込み経路
- SIGLBLID
- DMAC `D_STAT`, CHCR, TADR, GIF_STAT FQC
- VBlank tick, vsync callback, thread wakeup
- local-to-host / StoreImage が実際に起きた場合の guest RAM write-back

**理由**:
- 候補 F が速いからといって、GPU backend の完了タイミングを guest 可視 event deadline へ漏らしてはいけない。
- gate3 / gate4 で SIGNAL / FINISH / LABEL write と CSR / SIGLBLID / EXT read、local-to-host readback が 0 だったことは、CPU authority 維持のリスク低さを支持する。

### 3.3 readback / raw tap 診断

**判定**: 診断用として採用。速度改善項目としては採用しない。

**実測**:
- `fps_gpu_readback_cumulative_gate_3`:
  - raw tap total `32,118,528`
  - `packed=20,754,707`, `reglist=2,341,496`, `image=9,022,325`, `disabled=0`
  - authority final `total=9,046,016`, `trxdir=9,046,016`, `signal=finish=label=0`
  - readback summary 0
- `fps_gpu_readback_counter_gate_4`:
  - raw bytes full: `packed=1,735,956,704`, `reglist=294,771,200`, `image=22,440,373,952`
  - authority `total=9,005,280`, `t0=8,981,058`, `t1=0`, `t2=24,222`
  - readback / local-to-host / StoreImage 0
  - perf: demo `11.18`, battle `11.76`, common `11.26`

**意味**:
- GPU authoritative への readback risk は観測区間では低い。
- ただし全シーン保証ではない。main 統合時は readback non-zero detector を将来必須監視として残す。

### 3.4 PCSX2GS adapter thread split / worker unlock 修正

**判定**: 候補 F の安定化実装として採用。remote 線のみ。

**根拠**:
- PCSX2GS open を caller thread prep と worker thread open に分離。
- worker loop exit 前に mutex lock を解放し、adapter shutdown join の deadlock を解消。
- `fps_gpu_candidate_worker_unlock_diag_1` で `exit=0` / target dump 成功。

### 3.5 run-only 軽量計測ルート

**判定**: FPS 計測手順として採用。

**根拠**:
- build job 側の runner race を回避し、既存 binary だけで remote run を完結できる。
- `fps_gpu_candidate_runonly_stage1_1` が `exit=0` / dump 10 点で clean pass。
- battle-side 60 確認は run-only route で行われた。

### 3.6 GPU candidate F 用の 60 成功ライン

**判定**: 採用。従来の `host_avg +25%` 段階基準より優先する。

**根拠**:
- `docs/ai/decisions/2026-12-04-gpu-gs-authoritative-backend-candidate-f-approved.md` が、その26 の `host_avg +10%` 未満打ち切りを supersede し、perf window で `host_avg 60` 到達を成否ラインとするユーザー指示を記録している。

## 4. 不採用・統合見送り項目

### 4.1 DriveReview v3 Step2: CPU GS bounds batching

**判定**: 不採用。main dispatch tree へ統合しない。

**根拠**:
- LTO OFF deterministic control 基準で demo `host_avg` が `11.3` 前後。control と同水準。
- LTO ON / PDB family は速いが、vblank3800 の RAM 分岐を伴い main integration admission gate 不通過。
- 小変更 A/B は v3 目的では追加投入しない。

**候補 F 後の扱い**:
- 再評価対象外。候補 F が CPU raster を GPU backend へ逃がす系統として 60 へ到達したため、CPU GS raster batching 自体を FPS 本命として再投入する根拠は薄い。
- ただし candidate F を main 統合しなかった場合の CPU fallback 最適化としてのみ、別ゲートで再評価可能性がある。

### 4.2 候補 A: CPU authoritative 維持

**判定**: 安全側 control として維持。FPS 改善候補としては採用しない。

**候補 F 後の扱い**:
- main 統合判断の基準 control として必要。
- candidate F が main 側で速くならない場合にだけ、CPU GS 系統の再検討材料として残る。

### 4.3 候補 B: IMAGE path display-only tee

**判定**: 不採用。候補 F 後も再評価しない。

**根拠**:
- state / visual は安全。
- speed だけが `demo host_avg 11.6` vs control `11.4`、common `11.6` vs `11.6`。
- `+10%` 未満。

**候補 F 後の扱い**:
- 候補 B が示したのは「CPU authority 維持のまま GPU consumer を増やしても速くならない」こと。
- 候補 F の合格は「GPU authoritative として raster を置換する必要がある」ことを示す。
- 候補 B 単独の拡大再投入は不要。

### 4.4 候補 C: packed / reglist display-only tee

**判定**: 当面不採用。候補 F 後も単独再評価しない。

**根拠**:
- byte 総量が image より大幅に小さい。
- packed / reglist は状態・描画命令解釈の影響が大きい。
- candidate F full GPU authoritative は raw GIF supply 全体を GPU 側へ供給する形を採り、この内訳を単独 tee で分割する必要を示していない。

### 4.5 候補 D: TRXDIR authority を GPU 側へ移す

**判定**: 不採用。候補 F 後も再評価しない。

**根拠**:
- gate3 / gate4 で `t1=0`, `signal=finish=label=0`。
- 候補 F は CPU frontend authority を維持したまま合格した。
- guest 可視 GS control packet を GPU 側へ移す必然性がない。

**例外**:
- 将来 full scene で CSR / SIGNAL / FINISH / LABEL / SIGLBLID readback が non-zero になった場合は、readback adapter / CPU fallback の議論として再評価する。

### 4.6 候補 E: readback adapter 先行実装

**判定**: 当面不採用。候補 F 後も即時実装しない。

**根拠**:
- 観測区間で `StoreImage`, `localToHost`, CSR / SIGLBLID / EXT read, EXT write が 0。
- 不要な `readFifo()` 相当同期経路を hot path に追加する理由がない。

**将来条件**:
- readback non-zero 検出時、または main 統合後の別シーンで readback 痕跡が出たときだけ投入する。

### 4.7 CPU GS async/thread/host pacing 系

**判定**: 旧 CPU GS 時代の実験として不採用。候補 F 導入により FPS 手段としては再評価しない。

| 項目 | 旧結果 | 判定 | candidate F 後の扱い |
|---|---:|---|---|
| `debug UI off` | aligned host_avg 改善なし | 不採用 | 候補 F は CPU host presentation を抑える別系統。再評価不要。 |
| `PS2X_GS_ASYNC=0` | aligned host_avg `14.0` で小改善、`black_max=31`、GS stats 消失 | 不採用 | raster を game thread へ戻す形。候補 F は async GPU worker で visual/state clean。再評価不要。 |
| `PS2X_GS_THREADS=4` | aligned host_avg `13.0`、改善なし | 不採用 | CPU backend worker tuning。GPU authoritative 線では主要因ではない。 |
| `PS2X_GS_THREADS=8` | aligned host_avg `12.7`、改善なし | 不採用 | CPU backend worker tuning。GPU authoritative 線では主要因ではない。 |
| `PS2X_HOST_TARGET_FPS=1000` | host loop 数字は大きく改善、guest進行保証なし | FPS gate として廃止 | 候補 F 60 達成により FPS gate 再投入不要。main crash 調査の高速化テスト設定は別枠で限定的に扱える。 |

## 5. 方法論として採用した項目

### 5.1 fixed control と perf window

- 比較は同一 LTO OFF deterministic control と同一 perf window で行う。
- 基本窓:
  - `demo:9000..13700`
  - `battle:13700..23300` または旧 `13000..25300`
  - `common:100..23300`
- `host_avg` / host tick/sec を主指標にする。`alone` 率などの代理指標で FPS 効果ありとしない。

### 5.2 state compare 必須

- `python tools/analysis/r011_state_hash_compare.py` で common vblank 範囲の `DETERMINISTIC` を確認する。
- first diff ゼロは候補採用の必須条件。

### 5.3 visual gate 必須

- `frame.png` または画面確認で黒転落・表示崩れ・意図しない進行退行を確認する。
- candidate B では SHA256 一致で visual gate 確認した。
- candidate F では target dump の `frame.png` を visual evidence とした。

### 5.4 FPS gate early stop

- 到達区間 perf サンプルが揃い、壁通過証跡が確認できた時点で remote stop する。
- 壁到達点そのものを比較する main jump-in 判定とは区別する。

### 5.5 remote run-only measurement

- FPS stage2 以降の perf 計測は run-only profiles を既定とする。
- build 変更を伴う実験だけ build profile を使う。

## 6. CPU GS 時代に不採用とした項目の再評価結論

候補 F が remote 線で合格したことで、CPU GS 時代に却下した項目の多くは「候補 F が代替した」と判断できる。

再評価を推奨しない項目:

- `debug UI off`
- `PS2X_GS_ASYNC=0`
- `PS2X_GS_THREADS=4`
- `PS2X_GS_THREADS=8`
- `PS2X_HOST_TARGET_FPS=1000` を FPS 改善 gate として復活させること
- Step2 CPU GS bounds batching を FPS 本命として再投入すること
- 候補 B display tee の単独再拡大
- 候補 C packed / reglist tee の単独再投入
- 候補 D TRXDIR authority GPU 化
- 候補 E readback adapter の先行実装

再評価条件を残す項目:

- 候補 F を main dispatch tree へ統合しなかった場合:
  - CPU fallback 系統の最適化として Step2 小変更を別ゲートで再評価する可能性。
- 候補 F 統合後または future full scene で readback / signal / finish / label / CSR / SIGLBLID / EXT read が non-zero になった場合:
  - readback adapter / CPU fallback を再評価する。

## 7. FPS 調査の残存課題

FPS 調査としてクローズするが、main 線には以下が残る。

1. main dispatch tree への PCSX2GS backend hook 統合可否。
2. main wall 側の `0x28a1b4` / RPC pump / target diagnostic 確定。
3. main 統合時の CPU backend / GPU backend A/B:
   - 同一 main dispatch tree、同一候補状態。
   - `PS2X_GS_BACKEND` と `PS2X_GS_AUTHORITATIVE` だけを変える。
   - state compare `DETERMINISTIC`。
   - clean exit。
   - host tick/sec 60 維持。
   - frame visual 維持。
4. readback future monitor:
   - 観測区間は zero だが、main 統合後や full scene で非 0 が出たら即時 CPU fallback / adapter 判断へ移る。

## 8. Memory Bank 更新

- `docs/ai/tasks/2026-12-03-gpu-gs-feasibility-investigation.md` は候補 B 不採用確定、候補 A control 復帰、候補 F 系統への引き継ぎ完了としてクローズする。
- `docs/ai/tasks/2026-12-04-gpu-gs-authoritative-backend-candidate-f.md` は FPS 調査完了、main 統合保留へ更新する。
- `current-task.tsv` の FPS 行は、候補 F 統合判断待ちの実態へ更新する。
