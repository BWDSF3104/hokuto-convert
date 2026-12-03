# FPS perf 窓比較設計（2026-12-03 その6）

## 目的

full register rebase で得た FPS 窓の実測を、従来 gate（`fps_rebase_gate_1`〜`fps_rebase_gate_3`）および `fps_full_rebase_gate_1` と比較し、「壁除去」「dispatch 進行」「GS 律速」「host presentation/pacing」を切り分ける。

この設計は FPS 次工程の gate 選定に使う。main jump-in 系統の判定には使わない。DriveReview Stage3 項目5 は前提にしない。

## 比較ログ

同一 remote profile `fps-dev-noltcg-ninja`、同一 boot path `scratch/extracted/SLPM_666.60`、同一 run env:

- `PS2X_CALLBACK_STACK_DIAG=1`
- `PS2X_PERF_LOG=1`
- `PS2X_GS_STATS=1`
- `PS2X_R004_DIAG_STOP=1`
- `PS2X_STATE_HASH=100`
- `PS2X_GUEST_HEAP_GUARD=0`
- `PS2X_SCHED_DETERMINISTIC=1`

取得済み logs:

| 対象 | 壁・状態 | local log |
|---|---|---|
| `fps_rebase_gate_1` | 終端壁 `0x1fc4c0` | `scratch/relay_artifacts/fps_rebase_gate_1/run.log` |
| `fps_rebase_gate_2` | 終端壁 `0x1ff3d0` | `scratch/relay_artifacts/fps_rebase_gate_2/run.log` |
| `fps_rebase_gate_3` | 終端壁 `0x1ff1a0` | `scratch/relay_artifacts/fps_rebase_gate_3/run.log` |
| `fps_full_rebase_gate_1` | 早期 stop。旧壁 `0x1ff1a0` 不通過・`vsync=25282` まで進行 | `scratch/relay_artifacts/fps_full_rebase_gate_1/run.log` |
| `fps_full_rebase_gate_2` | 進行中。`0x2275d0` FPS 反映後 | remote `C:\Build\jobs\fps_full_rebase_gate_2\run.log` → 取得予定 `scratch/relay_artifacts/fps_full_rebase_gate_2/run.log` |

## 比較区間の揃え方

### 主比較窓: `demo:9000-13700`

- gate_1〜3 は壁停止が 13600 級なので、full rebase 以降と同じ対戦区間窓として使う。
- 1000 vblank 単位で最低限この window を比較する:
  - `9000-9999`
  - `10000-10999`
  - `11000-11999`
  - `12000-12999`
  - `13000-13999`
- 生成コマンド:

```text
python tools/analysis/ps2_perf_window_report.py --log <run.log> --out scratch/ps2_perf_window_<slug>.md --range demo:9000-13700
```

### 補足窓

full rebase 以降だけ取得できる後方区間:

- `battle:13000-25300`
- `late:22000-25300`

gate_1〜3 との直接比較には使えないが、full rebase が単なる初期壁除去でなく後方進行を拡張したかの確認に使う。

### 除外窓

- `0-8999` は起動・Catch-up・初期黒画面混在が強く、FPS 改善/退行の主判定にしない。
- stall 直前の log 停止位置は run ごとに揺れるため、壁停止の有無とは別に perf サンプル数で有効性を判断する。

## 使用する指標

### 進行・壁判定

- `missing-target` 行数と target PC。
- 旧壁 `0x1fc4c0` / `0x1ff3d0` / `0x1ff1a0` / `0x1e3050` / `0x2275d0` の出現有無。
- `Game thread returned` または remote stop 時点の最大 `vsync`。
- `[run:tick]` の `dma` / `gif` / `tick`（main 側の jump-in 前進判定では必須、FPS 窓比較では補助）。

### FPS 指標

- `perf_samples`: 比較窓内の `[perf]` 行数。
- `guest_avg`: guest vblanks/s の平均。
- `host_avg`, `host_min`, `host_max`, `host_p5`, `host_p50`, `host_p95`。
- `high`: `host_fps >= 55` のサンプル数。
- `low`: `host_fps < 15` のサンプル数。
- `black_max`: 連続黒画面の最大。
- `audio_avg`, `underruns`: 音声 pacing と host loop の関係補助。

### GS 指標

- `Mpx/s box`, `inside`, `written`, `texsamples`。
- `gs-thread time`: `tracked`, `untracked`, `serialBatch`, `alone`, `upload`, `transfer`, `clut`, `capture`, `submitOther`, `idle`。
- `batches tracked/s`, `untracked/s`, `prims/batch`, `boxpx/batch`。
- `flush_transfer`, `flush_capture`, `flush_idle`。
- `[frame:upload]` 頻度（既存 perf report に含まれない場合は別集計で補助）。

## 前進／退行の判定基準

### gate として有効

- 主比較窓 `9000-13700` で `perf_samples >= 30`。
- 旧壁 PC が `missing-target` として再出現しない。
- `allocFailCount=0`、heap guard 異常が観測されない。
- run が remote 側で `running` / `done` / `stopped` のいずれかで、終了要因が説明できる。

### 前進

以下を満たすとき前進とみなす。

- 壁 PC が消失、またはより後方へ移動している。
- 主比較窓の `host_avg` が従来 control から **1.0 fps 以上**改善している。
- または主比較窓の `guest_avg` が **1.0 以上**改善し、`low` 数が有意に減っている。
- または GS dominant time（`upload` / `transfer` / `untracked` / `serialBatch` / `flush_transfer`）のいずれかが **2 ポイント以上**減り、`host_avg` が下げていない。

### 退行

以下を 1 つでも満たすなら退行候補。

- 旧壁が再出現、または wall PC が前方へ後退。
- 主比較窓の `host_avg` が **1.0 fps 以上**低下。
- 主比較窓の `low` 数が大幅に増加（例: control 比 +10 サンプル）。
- GS `upload` / `transfer` / `untracked` / `serialBatch` / `flush_transfer` の支配率が悪化し、`host_avg` 低下を伴う。

### 効果なし

- 主比較窓の `host_avg` 差が ±0.5 fps 以内、かつ GS dominant time 差が ±2 ポイント以内なら「dispatch 進行だけの変更は FPS 窓に効果なし」と扱う。
- gate_1〜3 の `demo host_avg=11.3` が揃っている現状では、±0.5 は実測 variation とみなす。

## 現時点の比較結果（full rebase 前後）

主比較窓 `demo:9000-13700` の実測:

| gate | samples | guest_avg | host_avg | low | high | untracked/s | upload% | flush_transfer |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `fps_rebase_gate_1` | 52 | 17.7 | 11.3 | 39 | 0 | 434.23 | 13.0 | 2388.7 |
| `fps_rebase_gate_2` | 53 | 17.6 | 11.3 | 37 | 0 | 420.38 | 12.8 | 2358.0 |
| `fps_rebase_gate_3` | 53 | 17.4 | 11.3 | 38 | 0 | 422.59 | 12.8 | 2353.5 |
| `fps_full_rebase_gate_1` | 52 | 17.7 | 11.3 | 37 | 0 | 432.63 | 13.0 | 2386.0 |

1000-vblank 窓の `host_avg` もほぼ同一:

- `9000-9999`: gate1-3/full とも約 `8.7-8.9`
- `10000-10999`: gate1-3/full とも約 `8.6-8.8`
- `11000-11999`: gate1-3/full とも約 `10.6-10.7`
- `12000-12999`: gate1-3/full とも約 `16.2-16.6`
- `13000-13999`: gate1-3/full とも約 `16.0-16.7`

### 現時点の結論

- full register rebase は壁除去・後方進行には成功したが、`9000-13700` 対戦区間の FPS は gate_1〜3 と同一（`host_avg=11.3`、`high=0`）。
- dispatch 系統の進行だけでは FPS 窓は改善しない。
- 低 FPS は `alone` 型ではなく `untracked` batch 高率、`upload` 約 13%、`flush_transfer` 約 2350-2400/s の混在型として安定して現れている。
- 次 gate は壁取り除き後の window control を確定するため、`fps_full_rebase_gate_2` を perf 窓取得として使う。

## 次 gate 計画

### 直近 gate（投入済み）

- `fps_full_rebase_gate_2`
  - 目的: main 側で追加した `0x2275d0` を FPS vendor へ複写後の壁・perf 窓確認。
  - 条件充足: remote status/log 確認、旧壁消失、`demo:9000-13700` で perf samples 30 件以上。
  - 充足なら remote stop、run.log 取得、perf window report 生成。

### その次の gate 候補

- `fps_window_compare_gate_1`
  - 目的: `fps_full_rebase_gate_2` と gate_1〜3/full_1 を同一窓で比較し、`0x2275d0` 反映が FPS 窓を悪化させていないことを control として確定する。
  - source 変更: 無（vendor_fps full rebase 現状態のみ）。
  - ただし `fps_full_rebase_gate_2` の log が同一窓で十分に揃うなら、この control gate は同一 job で代替でき、新規 job は不要。

### 効果候補が出る場合の次 gate

`fps_full_rebase_gate_2` でも FPS 窓が改善しない場合、次 gate は GS host presentation / texture upload / batch flush の診断分離に寄せる。

候補（設計のみ。実装は別途判断）:

- `fps_upload_hoist_diag_1`: GS batch 分割要因のうち `upload` / `CLUT` / `transfer` が primitive batch 前に hoist できるか、既存 flush counters と gs-thread time で測る。
- `fps_presentation_diag_1`: host frame copy / UpdateTexture / raylib pacing の寄与を測る diagnostic gate。`PS2X_HOST_TARGET_FPS=1000` 系は使わない。FPS を見かけ向上させる source 変更ではなく、計測分離専用にする。

## 報告の形

perf 窓比較報告には最低限次を含める:

1. gate 一覧と remote status。
2. 壁 PC 出現表。
3. `demo:9000-13700` 窓表。
4. 1000-vblank 窓表。
5. GS dominant time 変化表。
6. 前進／退行／効果なしの判定。
7. 次の gate が必要か、必要なら何を 1 変数だけ変えた gate か。
