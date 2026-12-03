# クラッシュ調査用 自動キー入力シナリオ段階拡張（2026-12-03）

**Status**: 設計準備済み・未実施  
**Date**: 2026-12-03  
**Scope**: タイトル画面放置／アトラクト観察だけでなく、スタート入力→メニュー遷移→キャラ選択→試合中の基本入力へ段階的に進めるための準備。入力スタックの本格移植は開始しない。

## 目的

- 主線 jump-in cycle のクラッシュ調査で、自動実行がタイトル放置中心になっている問題を進める。
- ただしまず「入力がゲーム側に届いている」ことを Stage 0 で確認する。Stage 0 を通さないまま Stage 1 以降を走らせることはしない。
- 各 Stage は遷移確認が取れた後のみ次へ進む。
- 再現比較用に、可能なら vblank 基準で入力タイミングを固定し、state hash 比較を成立させる。

## 前提として扱う事実

- 現行の host pad backend は `PSPadBackend::readState()` でキーボード入力を受け取っている。
  - `Enter` は `PAD_START` にマップされる。
  - `W/A/S/D` または矢印は方向キー。
  - `Z/X/C/V` は Square/Cross/Circle/Triangle。
  - `Q/E`, `Shift` は L1/R1/L2/R2。
  - `Tab` は Select。
- 入力受領確認には既存の `PS2X_PAD_READ_DIAG=1` で `[padread] calls=... btns=0x... useGamepad=0|1` を観測できる。
- しかし `padread` 観測だけでは、IOP / padman / scePad2 socket を通った本来入力経路が通っている証明にはならない。これは host backend 側の読み取り確認にすぎない。
- Fixer SIO2 / DualShock 2 full stack 移植は判断待ち。本シナリオはそれを始めない。

## Stage 0: 入力受領確認ゲート

Stage 1 以降を許可する条件:

1. ローカル runner 1本、短時間 target-vblank run で実行できる。
2. `PS2X_PAD_FORCE_KEYBOARD=1` と `PS2X_PAD_READ_DIAG=1` を既定 env に追加して有効化できる。
3. Enter 入力中に `[padread]` の `btns` が PAD_START 分だけ変化する。
4. その入力によってタイトル画面のアトラクト／デモからメニュー相当へ遷移したことが log / frame.png / 目視で確認できる。
5. no-input run と input run の `r011_state_hash_compare.py` で、入力開始窓付近に first diff が出る。その分岐を「menu transition」と説明できる。

### 失敗時の扱い

- `[padread]` が 0 件なら、host backend poll 自体が guest 経路へ届いていないため Stage 1 へ進まない。
- `[padread]` の btns は変わるが画面遷移しないなら、入力データは host backend へ届いているが game 側の pad API / request completion へ届いていない可能性が高い。この場合は B1 / input observability 系統へ戻る。
- 画面遷移するが state hash first diff が説明不能なら、入力の偶然効果または FPS timing 混在の可能性。次 run で vblank 窓を固定して再試行する。

## 入力供給方式

### 案 A. Host 外部入力（SendInput / 手動）

- 概要: runner 実行中に Windows 入力または外部スクリプトで Enter / Z / X などを送る。
- 利点: runtime / guest 側変更が少ない。Stage 0 の手動確認に向く。
- 欠点: window focus、host 入力 latency、monitor 周期が混ざり、vblank 基準の完全固定は難しい。
- 用途: Stage 0 の「入力がゲームに届くか」確認、Stage 1 初期手動確認。決定論再現の主手段にはしない。

### 案 B. runtime 内 scenario provider（vblank 固定 synthetic input）

- 概要: `ps2_pad.cpp` または nearby runtime 側に env ゲート付き scenario provider を置き、vblank と key pattern を env で指定する。
- 利点: 同じ入力列を同じ vblank で与えられ、state hash 比較に向く。
- 欠点: 本来の IOP / padman / scePad2 socket 経路を確認しない synthetic 入力である。ゲームが pad data を消費するかは確認できるが、入力 plumbing の完全再現は証明しない。
- 用途: Stage 1 以降の deterministic scenario、クラッシュ／blocker 観察。

推奨: Stage 0 は案 A（または手動）で「入力が届くか」を確認し、Stage 1 以降は案 B で deterministic にする。

## scenario env 文法案（未実装）

```text
PS2X_INPUT_SCENARIO=1
PS2X_INPUT_SCENARIO_TIMING=vblank
PS2X_INPUT_SCENARIO="10000:START:10|12000:START:10|14000:SELECT:5"
```

- 形式: `<start_vblank>:<button>:<duration_vblank>`
- 区切り: `|`
- button 名:
  - `START` → Enter / PAD_START
  - `SELECT` → Tab / PAD_SELECT
  - `UP`, `DOWN`, `LEFT`, `RIGHT`
  - `SQUARE`, `CROSS`, `CIRCLE`, `TRIANGLE`
  - `L1`, `R1`, `L2`, `R2`

この env 文法は実装案であり、確定実装ではない。実装する場合は `PS2X_INPUT_SCENARIO` 既定 off、low-volume、既存 `readState()` へ単点で入れる。

## Stage 1: タイトル → メニュー

前提: Stage 0 合格。

目的:
- 自動 start 入力でタイトルアトラクト／デモから menu / mode select へ進むことを確認する。

入力案:
- `START` を短く複数回。
- 例: `10000:START:10|12000:START:10|14000:START:10`
- 具体的な vblank 窓は、no-input baseline run でタイトル画面が安定する区間を観測してから決める。

到達確認:
- log: 入力開始窓付近で `[padread]` btns change、または scenario provider log。
- frame.png: title / attract から menu相当へ変化。
- state compare: no-input vs Stage1 run first diff が入力窓付近に出る。
- wall / dma / tick: 進行が単なる idle ではなく menu transition として増える。

次の許可条件:
- menu transition が 2 run 以上で再現する。
- crash が Stage 1 入力窓直後でないことを確認できる。

## Stage 2: キャラ選択・モード選択

前提: Stage 1 合格。

目的:
- menu から character select / fight entry 相当まで進む。

入力案（暫定・要画面確認）:
- `SELECT` または `START` で menu entry。
- 方向キーで選択肢移動。
- `START` または `CROSS` で確定。
- 例: `20000:DOWN:10|20100:START:10|21000:CROSS:10`

注意:
- 本作の正確な選択ボタンは未確定。まず Stage 1 後の画面ログ／frame.png で menu cursor 移動を観測して決める。
- 未確定入力による誤選択を Stage 2 失敗と誤認しない。各入力窓に「期待画面状態」を添える。

到達確認:
- frame.png: character select / versus setup 画面。
- state compare: Stage1 vs Stage2 first diff が menu confirm 以降。
- scheduler / dispatch: 新 wall が出る場合は通常 candidate loop へ渡せる形へ記録。

次の許可条件:
- 選択確定後、試合準備画面または loading 相当へ進行したことが確認できる。

## Stage 3: 試合開始後 基本入力

前提: Stage 2 合格。

目的:
- 試合開始後に基本入力を与え、入力後の進行・クラッシュ・blocker の出方を観察する。

入力案:
- 移動: `LEFT` / `RIGHT` / `UP` / `DOWN`
- 攻撃: `SQUARE` / `CROSS` / `CIRCLE` / `TRIANGLE`
- guard 候補: `L1` / `R1`
- 例: `40000:RIGHT:30|40100:SQUARE:20|40200:CIRCLE:20|40300:LEFT:30|40400:CROSS:20`

到達確認:
- frame.png: fighter 姿勢・位置・timer・ゲージ変化。
- log: `[perf]`, dma/gif, missing target, crash PC。
- state compare: no-battle-input Stage2 vs Stage3 battle-input run。first diff が入力窓以降か、入力前既存 wall の継続かを確認。
- heap / callback: `allocFailCount` と callback gap を従来どおり確認。

次の扱い:
- 入力で新 wall が出たら candidate harvest 候補。
- 入力で crash が出る場合は crash investigation 側タスクへ記録。
- 入力が進行に影響しない場合は、入力経路ではなく dispatch / request / GS 側の blocker として扱う。

## 実行順と runner 競合回避

1. 現行 `main_capture_fullenv_18_run2` 終端判定を優先する。active run 中は local runner を増やさない。
2. run18 terminal / harvest 後に、Stage 0 用の短時間 input run を 1 本だけ起動する。
3. Stage 0 失敗なら Stage 1 以降を起動しない。known issue / task へ原因記録。
4. Stage 合格ごとに slug を分ける。例:
   - `main_input_stage0_1_run`
   - `main_input_stage1_1_run`
   - `main_input_stage2_1_run`
   - `main_input_stage3_1_run`
5. 各 run の slug / log / status / dump dir を docs に記録する。
6. runtime scenario provider を実装する場合、まず scratch 実験系統で obj 単位検証または remote 診断で検証し、main scratch 反映は個別判断で行う。

## 単点変更案として報告する入力変更

### Change 1: host scenario provider（main scratch 実験）

- 対象: `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_pad.cpp` 付近。
- 変更: env `PS2X_INPUT_SCENARIO` 指定時だけ `readState()` の `btns` / stick を scenario から合成。
- 目的: vblank 固定自動入力。
- リスク: 本来 pad API 経路を bypass するため、入力解決の証明にはならない。game が pad state を消費するかの確認用。
- 実装可否判断材料: Stage 0 の host 入力確認が成功していること。未成功なら synthetic scenario は「入力 plumbing 問題」を隠すため禁止。

### Change 2: external scenario controller

- 対象: runner 外スクリプト。
- 変更: log の state-hash vblank を監視して host key を送る。
- 目的: runtime 変更を避けつつ Stage 0 / Stage 1 を試す。
- リスク: timing determinism が弱い。window focus / host delay が混ざる。
- 実装可否判断材料: 遷移が複数 run で再現し、state compare の first diff が入力窓と一致するか。

## 禁止・境界

- Fixer SIO2 / DualShock 2 full stack 移植は始めない。
- IOP DMA ch11/ch12、padman / xpadman load 実装へ拡大しない。
- main dispatch tree へ一括入力変更を入れない。
- 主線 jump-in cycle 中に vendor / generated を同時に変更しない。
- Stage 1 以降は Stage 0 合格なしでは起動しない。
