# 自動操作シナリオ設定記録（System B 観測 run / 状態検出）

**Status**: 記録のみ（ドキュメント新規作成。コード変更・ビルド・runner 実行・git 操作は未実施）
**Date**: 2026-12-08
**Scope**: System B（guest RAM からのゲーム状態検出 → 自動操作コントローラ設計 → 自動観測 run／状態検出）の入力シナリオ設定・観測 run 起動・解析手順の記録。設計の正典は `docs/ai/reference/jump-in-auto-operation-design.md`（以下「設計書」）、本ファイルはその観測 run 運用と scenario 機構の実装事実の記録。
**読み方の約束**: 「確定」はコード引用・文档引用・実測に基づく事実、「推測」は明示した推論。

---

## 1. 目的と現状

### 1.1 System B の目標

- guest RAM からゲーム状態（シーン/モード）を検出する → 状態に応じた自動操作コントローラを設計する → 自動観測 run／状態検出を実現する（設計書 §3・§4）。
- PCSX2 手動プレイテストは自律的に不能のため、状態検出は自動化可能（log / RAM / frame 差分ベース）でなければならない（設計書 §1）。

### 1.2 RAM diff 結果要約（2026-12-08・確定）

既存観測 run の rdram.bin（32MB guest RAM）を `docs/ai/tmp/rdram_scene_diff.py`（4KB block diff＋3-way enum 抽出）で比較し、`docs/ai/tmp/rdram_candidate_check.py` で同一 scene 安定性を検証（詳細: 設計書 §5「RAM diff」subsection）。

**主力候補: `0x30bfc1` stride-0x10 enum（0x30bfc1 / 0x30bfd1 / 0x30bfe1 / 0x30bff1 の 4 entry・同値）**:

- 値: attract=0 / charselect=1 / charselect+RIGHT=1 / battle=2 → シーン進行 enum（0=attract・1=charselect・2=battle）の可能性。
- 同一 scene で安定（charselect_1 == dir_1 で値一致）。検証候補 16/16 が同一 scene 安定。
- stride 0x10（16 byte）× 4 entry が同値 → struct 配列または 4 slot の scene state の可能性（推測）。
- rdram.bin offset == guest address（RAM base 0・32MB）前提。AGENTS.md の guest アドレス（allocator 0x3088D0 等）と整合。

**他の安定候補**（scene 依存・エンコーディングは各々異なる・設計書 §5 一覧）:
`0x30c141` 系（0/2/2/11）・`0x30c22f` 系（0/7/7/3）・`0x2fc11c`（1/6/6/3）・`0x2fc120`（2/7/7/5）・`0x30892e`（13/8/8/1・allocator 近傍）・`0x367360`（0/1/1/0・ELF 領域）・`0x1e500ec`（0/0/0/1・high RAM）。

**未確定**: 試行 scene は 3 種のみ（attract/charselect/battle）。`0x30bfc1` の書き込み元・読取り元の Ghidra 確認未実施。scene handler table `0x2F9140` との対応未確認。frame.png とのクロスチェック未実施。vblank 横断の安定性未確認（各 dump は診断 stop 時 1 点）。

### 1.3 実施済み観測 run と結果（2026-12-08・.104 ローカル・確定）

`scratch/runs/observe_*`（rdram.bin 32MB + frame.png 640x478 + dump 一式）。診断計装の dump ハング（StackWalk64/dbghelp）は context-only 版に修正済み（observe_baseline_1 は rdram.bin 0 bytes = ハング時の残骸・KI-20261208-37 系統。observe_baseline_2 で dump 完走検証）。

| run | 入力（scenario） | target | 観測状態（frame.png・ground truth） | 停止 vblank |
|---|---|---|---|---|
| observe_baseline_2 | なし | 5000 | アトラクト（キャラ紹介デモ「THOUTHHER」）vblank 0-5014 安定・gameCpuMs 進行 | 5014 |
| observe_charselect_1 | START×3（1500/2500/3500・duration 75） | 5000 | キャラ選択/VS 画面（KENSHIRO・技一覧・"STAGE 1/PLAYER 1/PUSH START"） | 5010 |
| observe_start_1 | START 連打（script 自動生成 200 entry・300 間隔・target 8000 まで実効 ~27 回） | 8000 | 対戦シーン（KENSHIRO vs RAOH）＋ポーズメニュー（RETURN/KEY CONFIG/COMMAND LIST/EXIT） | 8008 |
| observe_dir_1 | START×3 + RIGHT@4200（duration 150） | 5000 | charselect と同一画面・**RIGHT でキャラ変化なし**（背景アニメのみ差） | 5008 |
| observe_circle_1 | CIRCLE@1500:150（注入窓 1518-1653・parse entries=1 invalid=0・mask 0xdfff 確認） | 5000 | **タイトル画面**（北斗の拳ロゴ＋著作権表示）。baseline_2（デモ）と frame 差があるが dump vblank（5011 vs 5014）がタイトル→デモ遷移 ~5012 をまたぐため交絡 → **CIRCLE@1518（タイトル画中）は視覚的 no-op**・0x30bfc1=0（両 run）。副次候補差（0x2fc11c=0vs1・0x2fc120=1vs2・0x30892e=14vs13）はサブフェーズ差と整合。**attract 序列 = タイトル ~0-5012 → キャラデモ ~5012-** の新観察 | 5011 |
| observe_circle_select_1 | START×3（1500/2500/3500・duration 75）+ CIRCLE@4200:150（注入窓 4202-4352・mask 0xdfff・parse entries=4 invalid=0） | 5000 | **charselect 画面のまま不変**（KENSHIRO 選択・"STAGE 1/PLAYER 1/PUSH START"・技一覧表示）→ **charselect での CIRCLE も no-op**。RAM 候補 11 オフセットすべて charselect_1 と一致（同一 scene 安定性 3 点目）。画面の "PUSH START" 表示＋observe_start_1（START 連打→対戦=2）と整合: charselect の進行／確定入力 = START | 5012 |

**確定した事実**:
- scenario 入力はゲームに届く（START が認識され進行・ポーズメニュー open）。入力配送 chain は Phase 1 で確立（§2.7）。
- START 進行深度: 約 3 回 → キャラ選択/VS、連打（27）→ 対戦。対戦中の START = ポーズメニュー。
- 確定／進行ボタン: CIRCLE はタイトル（observe_circle_1）と charselect（observe_circle_select_1）で両方 no-op。charselect 画面に "PUSH START" 表示＋START 連打で対戦進行（observe_start_1）→ 観測済み画面での確定／進行入力 = START。
- vblank 窓（部分）: アトラクト 0-5014 安定・キャラ選択 ~5000（START 3 回）・対戦 ~8000（連打）。

**未観測（残課題）**: 方向移動量（RIGHT 非反映の理由 = 誤画面 or 誤タイミングか不明）・〇（Circle）のタイトル／charselect 以外の画面（ポーズ menu 等）・versus P1/P2・アーケード構造。詳細は §6。

---

## 2. 入力シナリオの機構（scenario provider）

### 2.1 コード位置と環境変数（確定・コード引用）

実装: `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_pad.cpp`（`PSPadBackend`）。

- **`PS2X_INPUT_SCENARIO`**: シナリオ pattern 文字列。空/未設定なら scenario 無効（`parseScenario()` :128-136）。
- **`PS2X_INPUT_SCENARIO_TIMING`**: `"vblank"` または未設定のみ受け付け。其他の値は `[input-scenario] status=unsupported_timing` を出して scenario 無効（:138-144）。未設定 = vblank アンカー（既定動作）。
- **`PS2X_PAD_READ_DIAG=1`**: `[padread]` ログ出力ゲート（`logRead()` :253-282）。
- **`PS2X_INPUT_DIAG=1`**: IOP 側 `[input-diag:ds2_poll]` 等のゲート（`iop_sio2.cpp:508-516`・cap 100000 slot）。
- **`PS2X_PAD_FORCE_KEYBOARD=1`**: HID backend を無効化し keyboard 経路へ（:326 の `m_forceKeyboard`）。

シナリオ指定形式は **JSON ではなく env 文字列**（コロン/パイプ区切り・§2.2）。ファイル指定は存在しない。

### 2.2 シナリオ指定形式（確定・`parseScenario()` :146-216）

```text
PS2X_INPUT_SCENARIO="<start_vblank>:<BUTTON>:<duration_vblank>|<start_vblank>:<BUTTON>:<duration_vblank>|..."
```

- エントリ形式 `<start_vblank>:<button>:<duration_vblank>`・区切り `|`。前後の `"` は自動除去（:147-151）。
- button 名は固定識別子 16 種（`scenarioButtonMask()` :35-70）: `UP` `DOWN` `LEFT` `RIGHT` `START` `SELECT` `L3` `R3` `SQUARE` `CROSS` `CIRCLE` `TRIANGLE` `L1` `R1` `L2` `R2`。不明な button 名はそのエントリを skip（invalid カウント・parse 継続 :190-195）。
- **`duration_vblank` が 0 は parse 全体を打ち切り**（invalid + break :182-187）。duration は 1 以上必須。
- parse 結果はログ `[input-scenario] status=parse pattern=... entries=N invalid=N`（:211-214）。run 起動後はこの行で entries/invalid を確認する。

### 2.3 マスク semantics（確定・`updateScenario()` :223-246）

- ボタンは **active-low**: 既定 `0xFFFF`（全離し）。押下中エントリは該当 bit をクリア（`nextMask &= ~item.buttonMask` :231）。
- 同一 vblank に重なる複数エントリは OR 合成（複数同時押し表現可）。
- 窓判定は `startVblank <= m_currentVblank < startVblank + durationVblank`（:228-229）。
- マスク変化はログ `[input-scenario] status=change vblank=... old_mask=0x... new_mask=0x... buttons=...`・cap `kScenarioLogMax = 4096`（:218-221・旧 32 から増設: 2026-12-06 課題#4 で「注入 16 回で停止」は誤診（ログ上限）と訂正済み）。
- guest への配送レイアウト（`readState()` :441-446）: `data[2] = btns & 0xFF`（low）・`data[3] = btns >> 8`（high）・`data[4..7] = stick center 0x80`。

### 2.4 vblank アンカーとタイミング粒度（確定・コード＋実測換算）

- scenario の基準 vblank は `m_currentVblank` で、**更新単一箇所が `ps2_runtime.cpp:4728` の R013 サンプブロック内**（`m_padBackend.setCurrentVblank(curVblank)`・host loop の `PS2X_R013_STALL_SAMPLE_TICKS` 回ごと（既定 120））。
- つまり **scenario 窓は「サンプリングされた vblank 値」に対して評価され、per-vblank 分解能ではない**。窓境界の実効粒度 = サンプル間隔。
- サンプル間隔 120 host loop tick は scene 負荷で vblank 換算が変わる（推測・観測 run 実測から): charselect ~7 vblank（84480 tick / 5010 vblank）・attract ~15・battle ~4（230760 tick / 8008 vblank）。
- 一方 **押下の捕捉は guest の poll 頻度が律速**: 実測 2003 sio2 poll / 60000 vblank（port0/1 交互・入力線 task `input_sema4_diag_1` 記録）≈ ~30 vblank/poll。duration 75 の押下窓は捕捉実績あり（mash run で buttons=0xf7ff 検知 532-542 件・同 task 記録）。**duration は poll 間隔（~30 vblank）超を推奨**（推測・実績に基づく指針）。

### 2.5 ポート別入力の現状と制限（確定・`ps2_pad.cpp:320-353` 引用）

```cpp
if (m_scenarioEnabled)
{
    updateScenario();
    btns = scenarioButtons();
    source = "scenario";
}
else if (m_hidEnabled && !m_forceKeyboard && m_hidBackend)
{
    ...
    if (m_hidBackend->readController(port, btns, rx, ry, lx, ly, identity, controllerCount))
    { source = "hid"; ... }
    else if (port > 0)
    {
        // No physical controller is mapped to this port (e.g. P2 with only
        // one pad attached). Report it idle/disconnected for this port and
        // do NOT fall through to the raylib gamepad/keyboard path below: ...
        source = "disconnected";
    }
}
```

- **scenario は単一マスク**: `readState(port, ...)` の `port` 引数を scenario 経路は参照せず、全ポート同一 `btns` を返す（:320-325）。→ **versus の P1/P2 独立入力は現状未対応**（P2 にも P1 と同一シナリオが mirror 配送される）。
- scenario は HID/keyboard より優先（:320 の分岐が先）。
- HID 経路（:326-353）は port 対応（`readController(port, ...)`）。P2 に物理コントローラ非接続時は `disconnected` を返し P1→P2 mirror を回避（:344-352・コメント引用）。
- ブリッジ側（`iop_sio2.cpp:472-494`）は poll された port を `m_host->readPadState(port, ...)` へ中継（:479-483 コメント: 以前は port が hardcoded 0 で P2 が P1 入力を mirror していた。HID 経路では backend が port 1 を「device 無し」と報告し P2 は idle 応答）。ただし scenario 経路は port を無視するため、**scenario 使用時は P1/P2 同入力 mirror が残る**。
- per-port scenario 拡張案（設計書 §8・未実装）: `PS2X_INPUT_SCENARIO_P1` / `PS2X_INPUT_SCENARIO_P2`、または port 前置記法（`P1:10000:START:10|P2:10000:CROSS:10`）。`readState(port, ...)` で port 対応マスクを返すよう拡張し、既存単一マスク経路は後方互換として残す（提案のみ・実装は設計確定後のユーザー指示待ち）。

### 2.6 診断とログ cap（確定）

- `[padread]`: `PS2X_PAD_READ_DIAG=1` 時のみ。変化時または 256 read ごと・**cap 128 行**（`logRead()` :259-268）。`source=scenario` / `source=hid` / `source=keyboard` / `source=disconnected`・`btns`/`pressed`（active-low 反転値）・`port`/`slot`/`vblank`/`read`/`controllers` 付き。
- `[input-scenario] status=change`: cap 4096（§2.3）。
- `[input-diag:ds2_poll] cmd=0x42 mode=0x.. buttons=0x.. host=N caller=0x..`: `PS2X_INPUT_DIAG=1` 時・cap 100000（`iop_sio2.cpp:508-516`）。
- `[pad-map] status=loaded source=file:runner_config/controller_map.ini bound=16/16`: コントローラマップ読込。**`runner_config/controller_map.ini`（env `PS2X_CONTROLLER_MAP` で上書き可）は HID/gamepad 経路の binding であり、scenario button 名には影響しない**（scenario は固定識別子・確定）。

### 2.7 入力配送 chain（Phase 1 確立・確定）

scenario/HID 入力がゲームに届く経路（入力線 task `docs/ai/tasks/2026-12-04-input-line-controller-114.md` 2026-12-06 23:0x「フェーズ1 完了」・統合ツリー `vendor_unified` に着地済み）:

1. guest SIO2 0x42 poll → `IopDualShock2::transfer`（`iop_sio2.cpp:464`・`case 0x42: poll`）→ `pollData()`。
2. `pollData` → `m_host->readPadState(port, buttons, analog)`（`iop_sio2.cpp:483`）→ `PS2IopHostAdapter::readPadState`（`ps2_iop_host.cpp:525`）→ `PSPadBackend::readState`（scenario/HID/keyboard 合成・§2.1-2.3）。
3. ボタンは DS2 応答フレーム（`[mode, 0x5A, btn_lo, btn_hi, ...]`・active-low）として guest へ。
4. Phase 1 確定要素: reply 保護（ctrl start 書き込みでの fifoOut クリア抑止＝応答消費復旧）＋ jump-in 3 件登録（0x1e0ea0 / 0x1e0e90 / 0x1e0e80・REGISTER_BLOCK_ENTRY）で run 60000 vblank 完走・missing-target ゼロ・**対戦画面（KENSHIRO vs RAOH）への START 反応確認**。
5. 観測 run（§1.3）は本 chain 上で scenario 入力がゲームを進行させることを実測で確認（2026-12-08）。

---

## 3. 観測 run の起動方法

### 3.1 正典 runner（確定）

- **全 run は `tools/analysis/r004/unified_line_run.ps1` を通す**（正典 rule: `docs/ai/rules/unified-line-runner-canonical.md`・run 単独スクリプト禁止・新条件はスイッチ追加）。
- exe: `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`・ELF 引数 `scratch/extracted/SLPM_666.60`（ISO/BIOS 入力パスは `docs/ai/reference/external-input-paths.md` 参照・観測 run は抽出済み ELF を直接読む）。
- `-RunName <name>`: 出力を集約 — dump `scratch/runs/<name>/`・ログ `scratch/runs/<name>/<name>.log`・GS cache `scratch/runs/<name>/gs_cache`。明示 `-DumpDir` / `-LogFile` / `-CacheDir` が派生値より優先。
- script 共通 env（両 line）: GPU authoritative（`PS2X_GS_BACKEND=pcsx2`・`PS2X_GS_AUTHORITATIVE=1`・DLL/resources）＋ `PS2X_GUEST_HEAP_GUARD=0`・`PS2X_SCHED_DETERMINISTIC=1`＋ `PS2X_R013_DUMP_DIR`・`PS2X_R013_TARGET_VBLANK`（`-TargetVblank`）。
- **`-Line main`**: stall ネット既定 ON（`PS2X_R013_STALL_DUMP=1`・samples 20×120）・TARGET 既定 1000000。**`PS2X_INPUT_SCENARIO` は設定も unset もしない → 呼び出し側 env を継承**（カスタム scenario は呼び出しシェルで `$env:PS2X_INPUT_SCENARIO` を設定してから起動する）。
- **`-Line input`**: script が `PS2X_INPUT_SCENARIO` を自動生成（`100:START:75` を 300 間隔で 59800 まで = 200 entry・:213-216）→ 外部 env は上書きされる。TARGET 既定 60000。stall ネット既定 OFF。`-Diag` で `PS2X_INPUT_DIAG` / `PS2X_PAD_READ_DIAG` / `PS2X_PERF_LOG` / `PS2X_GS_STATS` / `PS2X_R004_DIAG_STOP` / `PS2X_R013_STALL_SAMPLE_TICKS=1` を追加（:218-225）。
- scenario の vblank アンカー用サンプルは `(r013StallDump || r013FastForwardQuiet)` 時のみ実施（`ps2_runtime.cpp:4725`）。target 設定 run は両 line ともサンプル有効 = scenario 動作確認済み。

### 3.2 起動コマンド例（観測 run の再現・log ヘッダ/meta/scenario parse 行から再構成）

実コマンド行は記録されていない（log ヘッダは line/run/dump/target/optins のみ・scenario は parse 行から確定）。等価な再現形:

```powershell
# attract（無入力 baseline）
pwsh -NoProfile -File tools/analysis/r004/unified_line_run.ps1 -Line main -TargetVblank 5000 -RunName observe_baseline_2

# charselect（START×3・外部 env 経由の scenario）
$env:PS2X_INPUT_SCENARIO = "1500:START:75|2500:START:75|3500:START:75"
pwsh -NoProfile -File tools/analysis/r004/unified_line_run.ps1 -Line main -TargetVblank 5000 -RunName observe_charselect_1
Remove-Item Env:PS2X_INPUT_SCENARIO   # 後続 run への継承防止

# battle（START 連打・-Line input 自動生成 scenario を target 8000 で使用）
pwsh -NoProfile -File tools/analysis/r004/unified_line_run.ps1 -Line input -TargetVblank 8000 -RunName observe_start_1

# charselect + RIGHT（方向入力の試行）
$env:PS2X_INPUT_SCENARIO = "1500:START:75|2500:START:75|3500:START:75|4200:RIGHT:150"
pwsh -NoProfile -File tools/analysis/r004/unified_line_run.ps1 -Line main -TargetVblank 5000 -RunName observe_dir_1
Remove-Item Env:PS2X_INPUT_SCENARIO
```

各 log 先頭の `unified_line_run: line=... run=... target_vblank=... optins=[...]` ヘッダと `[input-scenario] status=parse` 行で起動条件を確認する（§1.3 の表はこれらと meta.txt から確定）。

**運用制約（AGENTS.md）**: ローカル `ps2EntryRunner.exe` は同時に 1 本。ストールは確率的で短 run は完走率が高いため、ストール時は再投入する（設計書 §5 前提訂正・KI-20261208-37 は長時間 run の前提条件）。**.114 リモート job（gsfix_build ビルド中）には触れない**。

### 3.3 dump 成果物一覧（確定・observe_baseline_2 実測）

`scratch/runs/<RunName>/` 直下（11 ファイル + ログ）:

- `rdram.bin` — 32MB guest RAM（33,554,432 bytes・`PS2_RAM_SIZE`・offset == guest address）
- `frame.png` — 640x478・ground truth 画面（source は meta.txt `post_capture` 行: 観測 run はいずれも `gs-read-local:display1`）
- `meta.txt` — `reason=target-vblank` / 停止 vblank / pc / dma・gif カウント / env（stall・samples・target）/ post_capture 行
- `ee_context.txt` / `scheduler.txt` / `gs_registers.txt` / `gp_watch.txt` / `iop_ram.bin`（2MB）/ `iop_state.txt` / `tick_ring.txt` / `all_thread_stacks.txt`（context-only StackWalk64・dump phase 内で最初に書き込み）
- `<RunName>.log` — runner 出力（`-LogFile` 振り分け・run ディレクトリ内）

### 3.4 rdram capture タイミング（確定・コード引用）

- **rdram.bin は run につき 1 回だけ** dump される: `r013DumpState` ラムダは `r013Dumped` フラグで one-shot ガード（`ps2_runtime.cpp:4190-4198`）。rdram 書き込みは :4552-4563（`m_memory.getRDRAM()` を `PS2_RAM_SIZE` 分 `dir / "rdram.bin"` へ）。
- トリガ（同一 one-shot 経路）: `target-vblank` 到達（:4785-4787）/ `stall`（進捗カウンタ DMA/GIF/GS/VIF が N サンプル連続変化なし・:4762-4774）/ `vblank-stall`（vblank 凍結 3N サンプル・:4780-4783）/ watchdog dump（:4091-4119）。
- **per-vblank 定期 dump は存在しない** → 同一 scene の vblank 横断安定性は未検証（§6）。
- frame.png は状態/dump ファイル全書き込み後に捕獲（2026-12-08 hardening・r088_stall_instr_3: :4457-4462・4679-4688。GS read ハングが state ファイルを阻止しない順序）。source 優先: upload（捕完済み frame）→ gs-read-local → pcsx2-snapshot。
- observe_baseline_1 は rdram.bin 0 bytes（dump ハング残骸・KI-20261208-37 系統・context-only 修正で baseline_2 が完走）。

---

## 4. シーン映射計画表

`0x30bfc1` 値は §1.2 の 4-dump 実測（attract/charselect/charselect+RIGHT/battle）。準備度: **ready** = scenario 設定が既知で再観測可能 / **blocked** = 機構的・情報的な障壁あり。

| シーン | 必要入力 | 準備度 | 検証方法 | 0x30bfc1 値 |
|---|---|---|---|---|
| アトラクト（title/デモ） | なし（放置） | **ready**（observe_baseline_2 実測済み） | frame.png「THOUTHHER」デモ目視 + rdram diff | 0 |
| キャラセレクト（charselect/VS 画面） | START×3 @1500/2500/3500・duration 75 | **ready**（observe_charselect_1 実測済み。方向移動は未計測。CIRCLE no-op 実測 observe_circle_select_1・確定／進行 = START（画面 "PUSH START"）） | frame.png「KENSHIRO / STAGE 1/PLAYER 1/PUSH START」+ diff | 1 |
| 対戦（versus scene） | START 連打（~27 回・300 間隔・duration 75） | **ready**（observe_start_1 実測済み。対戦中入力は未検証） | frame.png「KENSHIRO vs RAOH」+ timer/体力 | 2 |
| ポーズメニュー | 対戦中に START（incidental 観測） | **部分 ready**（observe_start_1 frame で一度観測。専用 run と独立 scene 値は未確認。0x30bfc1=2 はポーズメニュー表示中に dump された 1 点 → overlay が値を変えない可能性あり〔推測・1 点観測〕） | frame.png「RETURN/KEY CONFIG/COMMAND LIST/EXIT」+ 専用 run diff | 未独立映射 |
| 対戦 P1/P2 個別 | per-port scenario が必要 | **blocked** — scenario 単一マスク制限（ps2_pad.cpp:320-325）。per-port 拡張は未実装（設計書 §8 案のみ）。game 側が 2 ポートを読み runtime が両方配送かも未確定 | per-port 拡張実装後に P2 駆動 run で反映確認 | 不明 |
| アーケード | menu からアーケードへの path 未確認 | **blocked** — 構造未観測（stage 数・遷移条件・到達 path とも未確定・設計書 §10 #4） | path 確定後の観測 run + 状態検出器プロファイリング | 不明 |
| その他発見され得るシーン（メモリーカード確認 / intro / エンディング等） | 不明 | **未観測**（rdram diff 対象外。intro/切り絵は入力線 task 記録でfps 側 run の窓に観測歴はあるが本 run 系列では未対象） | 該当 scene 到達 run の取得後 diff + frame.png 目視 | 不明 |

---

## 5. 今後の観測 run 手順（step-by-step）

1. **scenario 設計**: §4 表から対象 scene の入力を決定。形式 `<start_vblank>:<BUTTON>:<duration>|...`（§2.2）。duration は guest poll 間隔（~30 vblank 実測）超を推奨。窓境界粒度はサンプル間隔（scene 負荷で ~4-15 vblank・推測 §2.4）を考慮。確定／進行ボタン: CIRCLE はタイトル（observe_circle_1）と charselect（observe_circle_select_1）で実測 no-op、charselect 画面は "PUSH START" 表示＋START 連打進行（observe_start_1）→ 観測済み画面での確定／進行入力 = START（入力線 task の 〇第一候補指示は実測により supersede。ポーズ menu 等の CIRCLE は未計測）。
2. **run 起動**: 呼び出しシェルで `$env:PS2X_INPUT_SCENARIO = "<pattern>"` を設定 → `pwsh -NoProfile -File tools/analysis/r004/unified_line_run.ps1 -Line main -TargetVblank <N> -RunName <slug>`（§3.2）。無入力 baseline は env 未設定。起動後、log 先頭の `[input-scenario] status=parse ... entries=N invalid=0` と `unified_line_run:` ヘッダで条件を確認。`[input-scenario] status=change` 行で注入窓を確認（cap 4096）。
3. **採取確認**: `scratch/runs/<slug>/` に rdram.bin（33,554,432 bytes）・frame.png（640x478）・meta.txt（`reason=target-vblank`）等 11 ファイルを確認（§3.3）。meta の post_capture 行で frame source を確認。rdram.bin 0 bytes なら dump ハング（KI-20261208-37 系統）→ 再投入。
4. **ground truth クロスチェック**: frame.png を local read（vision）で確認し scene を確定（設計書 §4 検証要件: 状態検出は frame.png と必ずクロスチェック）。
5. **RAM 解析**: `docs/ai/tmp/rdram_scene_diff.py`（SCENES リスト）・`rdram_candidate_check.py`（DUMPS/OFFSETS リスト）は**ハードコード → 新 run 追加時はリストを更新して実行**（tmp スクリプトは使い捨て枠・7 日でアーカイブ対象。恒久の候補記録は設計書 §5 と本ファイル）。実行: `python docs/ai/tmp/rdram_scene_diff.py` → 出力 `rdram_scene_diff_out.txt`。`0x30bfc1`（byte at offset 0x30bfc1）と候補表の値を読み、新 scene の enum 値を記録。
6. **安定性チェック**: 同一 scene 2 点（vblank の異なる dump）で値一致を確認（charselect_1 vs dir_1 の手法）。vblank 横断安定性は未検証のため、可能なら同一 scene・異なる target vblank の run を 2 本取得して比較。
7. **記録**: 新 scene 値・enum 拡張・窓情報を設計書 §5/§10（恒久 reference）へ追記。run ごとの状態記録（task/backlog 側）は canonical `task_manager` と `docs/ai/current-task.tsv` で管理（tsv 直接編集禁止）。

---

## 6. 未計測項目リスト

- **メニュー方向入力のタイミング・移動量**: charselect/VS 画面（KENSHIRO/PUSH START）で RIGHT@4200 duration 150 がキャラを変えない（observe_dir_1 実測）。誤画面（非インタラクティブ）か誤タイミングか不明。インタラクティブメニュー（ポーズメニュー・キャラグリッド）での方向移動は未実測。
- **〇（Circle）確定**: observe_circle_1（CIRCLE@1500:150・タイトル画中）と observe_circle_select_1（CIRCLE@4202:150・charselect 画中・注入窓 4202-4352）で両方 **no-op**（frame 不変・RAM 候補 11 オフセットが charselect baseline と一致）。ポーズ menu 等其他画面での CIRCLE は未計測。観測済み画面での確定／進行ボタン = START（画面 "PUSH START"＋observe_start_1）。あわせて **attract 序列のタイトル→キャラデモ遷移 ~5012** を新観察（dump タイミング交絡の排除に有効: 遷移窓を避けた target での run）。
- **対戦 P1/P2 個別入力**: blocked（scenario 単一マスク・§2.5）。per-port 拡張未実装。
- **アーケード構造**: stage 数・遷移条件・到達 path とも未観測（設計書 §10 #4）。
- **vblank 跨ぎ安定性**: rdram は diagnostic stop 時 1 回 dump のみ（§3.4）。同一 scene 2 点（charselect_1 vs dir_1）で安定は確認したが、vblank を跨ぐ安定性は未検証。
- **0x30bfc1 の write source**: Ghidra 未検証（scene state 変数かどうか・scene handler table 0x2F9140 との対応も未確認）。
- **ポーズメニューの独立 scene 値**: 対戦 dump に incidental 観測のみ。専用 run 未取得。
- **状態分類の閾値**: 設計書 §10 #5（カウンタ/RAM のどの値で状態を切り分けるか）未確定。
- **state hash 比較**: 観測 run 系列では `r011_state_hash_compare.py` による input run vs baseline の first diff 未実施（Stage 0-3 設計の到達確認項目）。
- **runner 安定性（長時間 run）**: KI-20261208-37（EDEADLK stall・par4 診断計装で throw 点/block 点確定中）。短 run は再投入で対応可能だが、長時間の自動操作 run の前提条件。
- **scenario 短 duration の捕捉率**: duration を poll 間隔（~30 vblank）未満にした場合の捕捉率は未実測（§2.4 の指針は実績に基づく推測）。

---

## 7. 参照

読み取り調査で参照した文書・コード・データ（2026-12-08）:

- `docs/ai/reference/jump-in-auto-operation-design.md` — 設計書正典（§5 観測結果・RAM diff・§8 versus・§10 未確定事項）
- `docs/ai/reference/auto-op-controller-design-v1.md` — 自動操作コントローラ設計 v1（実測 3 シーン限定・推奨 Option A runner 側 closed-loop・attract v1 挙動 = A（厳格観測のみ・2026-12-08 ユーザー確認）・2026-12-08 作成）
- `docs/ai/decisions/2026-12-03-crash-auto-input-scenario-stages.md` — Stage 0-3 入力設計（env 文法案の由来）
- `docs/ai/tasks/2026-12-04-crash-auto-input-scenario.md` — 自動入力シナリオ task（Stage 0-3 設計済み・run 未実施）
- `docs/ai/tasks/2026-12-04-input-line-controller-114.md` — 入力線決着（Phase 1 完了: reply 保護＋jump-in 3 件・60000 vblank 完走・対戦画面反応確認・CIRCLE 第一候補指示・poll 間隔実測）
- `docs/ai/rules/unified-line-runner-canonical.md` — 正典ランナー方針（全 run は unified_line_run.ps1・RunName 集約）
- `docs/ai/reference/external-input-paths.md` — ISO/BIOS 入力パス
- `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_pad.cpp` — scenario provider（:35-70 button mask・:128-216 parse・:223-246 update・:284-353 readState/port・:441-446 data layout）
- `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` — R013 dump/sample（:4190-4198 one-shot guard・:4552-4563 rdram.bin・:4725-4728 setCurrentVblank・:4762-4787 トリガ・:4679-4688 post_capture）
- `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_iop_host.cpp:525` — `PS2IopHostAdapter::readPadState` ブリッジ
- `scratch/vendor_unified/PS2Recomp/ps2xIOP/src/emulator/core/iop_sio2.cpp:464-517` — `IopDualShock2::transfer`/`pollData`（port routing・ds2_poll 診断）
- `tools/analysis/r004/unified_line_run.ps1` — runner wrapper（param・env・-Line input 自動 scenario・RunName 派生）
- `docs/ai/tmp/rdram_scene_diff.py` / `rdram_candidate_check.py` / `rdram_scene_diff_out.txt` — RAM diff スクリプトと出力（実在確認済み・tmp 枠・7 日アーカイブ対象）
- `runner_config/controller_map.ini` — HID/gamepad binding（scenario とは独立）
- `scratch/runs/observe_baseline_2|charselect_1|start_1|dir_1` — meta.txt / log ヘッダ / scenario parse 行（起動条件の再構成根拠）
- `docs/ai/known-issues/KI-20261208-37-stall-dump-gs-read-hang-deadlk-exception.md` — dump ハング/EDEADLK stall（参照のみ）