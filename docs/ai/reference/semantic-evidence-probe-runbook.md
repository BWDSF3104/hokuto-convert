# semantic 証拠 run ＋ 性能 probe Runbook（E1-E4 ／ P2→P1→P3）

**Status**: E1-E4 証拠 run 実施済（2026-12-18・.104 ninja dev・承認済）。判定: E1 PRE-RUN（p64/t10 は spawn から乖離・別フィールド）／E2 SUCCESS（tb[0x30BA48] は f=66 guest 書き込み・state-load 4400 で再書き込みなし）／E3 SUCCESS 部分（timer A/B は 8/168 のみ・mixed gating）／E4 SUCCESS（type_sig 一定＋state_sig 14（player,act）群安定→template static・**scheme (b) 再導出の前提を確認・(b) 実用化を支持**・全面未検証・bone 再導出 rollback test 完了・PASS（2026-12-18・条件2 充足））。決定論ゲート DETERMINISTIC（87/87 全 field 一致）。**バッファ化修正**: per-frame cerr 律速を実証（OFF 対照 72x・ON 42 秒/8700 frame・旧予測 73 分）— 証拠行を ostringstream 集約・60 frame ごとに flush（§1.3 計装・main.cpp 配置）。性能 probe（P2→P1→P3）は 2026-12-18 承認済（§2.0a ユーザー決定: 主線確定・評価基準 online step ms/F＋ノートPC級 60fps・自律進行・build .114 優先／run .104 only）。（履歴: 作成 2026-12-18・当初は設計・計画のみ＝実施承認待ちの粒度文書）
**出典**: semantic task `2026-12-17-semantic-state-extraction-probe.md` 後続6項目設計（項目1-2）＋後続6項目裏取り／監査節／`2026-12-17-post-c1-step-prof-probe.md` 項目3・項目5・Task4／`reference/semantic-state-mapping.md` 補足 14x/14y／ソース照合 2026-12-18（§3 証拠一覧）。

## 0. 共通制約（全 run 適用）

- **ユーザー承認が前提**。本 runbookはいずれも実施判断はユーザーに属する（自己判断で実行しない）。
- **.104 runner 直列**（local runner simultaneous 1 本）。実行中 runner/build の有無を事前確認（exe ロック・容量）。
- **.114 使用前 precheck 必須**: スクリプトは **.114 上で SSH 経由実行**（canonical＝`tools/run/check_remote_host_state.ps1`・.114 展開コピー＝`C:\Build\relay\check_remote_host_state.ps1`）: `ssh -i C:\Users\fujim\.ssh\kilo_build_relay -o BatchMode=yes fujim@192.168.2.114 "powershell -NoProfile -ExecutionPolicy Bypass -File C:\Build\relay\check_remote_host_state.ps1"`。** .104 ローカルで canonical path を実行すると .114 ではなく .104 自身を確認する**（2026-12-18 実測: local 実行で host=DESKTOP-2FQON5Q が返った・旧記載の無印 local 実行は誤）。**recording-active（FAIL）→ .114 不使用**（.104 で実行 or 延期）。録画プロセス（`EpgDataCap_Bon`・`AmatsukazeGUI`）には**絶対に接触しない**。.114 使用前は稼働ジョブ・空き容量・exe/データ同一性確認を省略しない（AGENTS 並行使用方針 2026-12-16）。
  - **直近実績**: 2026-12-18 05:49 JST precheck PASS → 06:01 JST **FAIL**（EpgDataCap_Bon ×4 recording-active・verdict=DELAY-OR-RUN-ON-104）→ 実施時は都度再 precheck。
- **判定 exe 非上書き**: 判定 exe = `scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe`（正典 wrapper `tools/build/vs_main_release_ltcg.ps1`）。証拠/probe build はこの baseline を壊さない（**判断点 D1** §4）。
- **計装はすべて env ゲート・既定 OFF・OFF 時 inert**（pattern: `stepDeepEnabled()` cached getenv `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_frame_prof.h:140-144`／`ScopedNs` inert 同:36-49）。**roll back＝計装除去**（恒久変更なし）。判定 run は env OFF で無影響。
- **生成 guest コード（parts/register_functions）不変**。計装は runner/runtime 層（hand-written）のみ。
- **build はすべて `background_build.ps1 start` 経由**（フォアグラウンド直呼び禁止・AGENTS 2026-12-11）。完了は `bg-build-notify` 通知駆動（同期待ちしない）。build 起動時 pid・開始時刻・ログ・成果物状態を記録。
- **vendor ツリー変更 → nested repo commit**（release build の clean gate `vs_main_release_ltcg.ps1:36-44` は未コミット vendor diff を build 前拒否・post-c1:42 実績 bf3d4ce）。ninja dev ツリーの gate 状態は実施時確認。
- **決定論ゲート**: `PS2X_STATE_HASH=100`（`EeScheduler.cpp:44`・ramHash/ctxHash `EeScheduler.cpp:1133-1154`・launcher 既定 100 `launcher_win32.cpp:331`）。ON/OFF 比較は**同一ツリー・同一入力・同一 target**で state hash 一致必須（nonimpedance ゲート）。
- **perf 判定は .104 のみ**（.114 は ~2x 速度差＋stall 非再現で生産 baseline と比較不能・post-c1:11）。**性能 probe（P2/P1/P3）は .104 only**。E1-E4（非性能観測）は .114 適用可。

## 1. E1-E4 証拠 run（semantic state runtime 証拠取得）

### 1.1 目的（4 証拠を単一 run で同時判定）

- **E1** rec+0x64 乖離原因: spawn 後、rec+0x64（P1 0x01E514A4／P2 0x01E51590）を変更する writer はどれか、or type table +0x10（`*(type_entry+0x10)`）が変化するか。
- **E2** type table base `[0x30BA48]` 書き込み元: いつ／誰が書くか（init or state load）。
- **E3** timer A/B walk gating: walk 中に tick を block する timer（>0）は slot +0xF2（A）/+0x10C（B）のどれか。
- **E4** template static 性: type table＋state table template が static／再構築可能か（scheme(b) 成立条件）。

### 1.2 事前確認チェックリスト（承認後・実行前）

- [ ] ユーザー承認（実施判断）。
- [ ] route 決定: .104 local（既定）or .114（precheck PASS 必須・§0 実績参照）。
- [ ] .104 runner 空き（実行中 runner/build なし・exe ロック解除）。
- [ ] 入力スクリプト存在: P1 `docs\ai\tmp\step2_14q_p1.txt`（v5 シナリオ・5 entries・内容 §1.4 inline・tmp archive 後も再作成可）。P2 env 文字列 §1.4。
- [ ] asset 存在: `scratch\runs\vs2p\asset_charselect_vs2p_p2.bin`（charselect VS 2P・default StateLoadAt **800**・ユーザー決定 2026-12-20・sweep 8点で最速合格確認。4200 は 2026-12-19 までの既定＝歴史記録。旧 asset_4400_vs2p_p2.bin は title 状態 snapshot＝過去 run 用・判定 run の既定にしない）。
- [ ] ISO 引数: `scratch/extracted/SLPM_666.60`（external-input-paths 正典）。
- [ ] build ツリー決定（D2・§4）: 既定 = ninja dev ツリー増分（証拠 run は非性能 → dev exe 可・dev exe は性能比較禁止のみ）。
- [ ] GS backend env（v5 recipe 踏襲・§1.4・CPU GS 禁止 AGENTS 2026-12-11）。

### 1.3 build（承認後・実施手順）

1. 計装実装（code change・承認後）:
   - (a) cached env bool `PS2X_SEMANTIC_EVIDENCE`（`stepDeepEnabled()` pattern・`ps2_frame_prof.h` 配置・OFF 時 inert）。
   - (b) **E1/E2/E3/E4 sampling ブロック** = `main.cpp` localplay loop（`main.cpp:691-770`・`PS2X_LOCAL_PLAY=1` モード 373/388）内で `runtime.step()`（755-759）の**直後**・frame 境界に挿入。guest 読取は `lpRdram` pointer 経由（**state load 時 740 で refresh 済の値を使う**）。
   - (c) **KI-42 write-trace facility はコード変更不要**（既存・env ゲート済み）: gate `ps2_rdram_write_trace.cpp:298`（`PS2X_RDRAM_WRITE_TRACE`）／range `:306`（`PS2X_RDRAM_WRITE_TRACE_RANGE`・hex guest rdram offset inclusive-exclusive・header `ps2_rdram_write_trace.h:12-14`）／start `ps2_memory.cpp:390`（rdram 確保後＝game init 前・最早期から計装可）／dump は exit path 結線済 `main.cpp:367/2742/2943/2964`（`std::_Exit` 前 flush）。
2. vendor nested commit（release route の場合・clean gate）→ ninja route は gate 確認。
3. build: `background_build.ps1 start <slug>_evbuild -Command "pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build"`（増分 ~2-5 分・通知駆動で完了受領）。
4. build 成功実確認（manifest・exe 更新日時/サイズ・ログ末尾 exit:0）。

### 1.4 run（v5 recipe 踏襲・inline で再実行可能）

**env（v5 実績 recipe・`docs/ai/tmp/step2_localplay_test_run_v5.ps1` 由来）**:

```text
PS2X_LOCAL_PLAY=1                      # main.cpp:373/388・localplay step loop
PS2X_SCHED_DETERMINISTIC=1
PS2X_GS_BACKEND=pcsx2                 # GPU 必須（CPU GS 禁止 AGENTS 2026-12-11）
PS2X_GS_AUTHORITATIVE=1
PS2X_PCSX2GS_DLL=<root>\scratch\build\pcsx2gs\Release\pcsx2gs.dll
PS2X_PCSX2GS_RESOURCES=<root>\scratch\vendor_unified\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources
PS2X_PCSX2GS_CACHE=<scratch run dir>\gs_cache
PS2X_PCSX2GS_VSYNC=0
PS2X_ONLINE_INPUT_FILE=<root>\docs\ai\tmp\step2_14q_p1.txt
PS2X_ONLINE_INPUT_P2=4500:4540@START|8300:8315@UP
PS2X_ONLINE_INPUT_LOG=1
PS2X_ONLINE_SCENE_TRACE=1
PS2X_LOCAL_TARGET_FRAMES=8700         # battle(5501 entry)+walk(6500)+jump(8200) 窓
PS2X_STATE_LOAD_AT=4400               # v5 recipe は state load 使用（E2 load 書き込み捕捉に好都合）
PS2X_STATE_LOAD_PATH=<root>\scratch\runs\vs2p\asset_charselect_vs2p_p2.bin
PS2X_ONLINE_TICK_US=2000
PS2X_STATE_HASH=100                   # 決定論ゲート
PS2X_SEMANTIC_EVIDENCE=1              # 新計装（本 runbook §1.3）
# オプション（E2 who・static page）:
PS2X_RDRAM_WRITE_TRACE=1
PS2X_RDRAM_WRITE_TRACE_RANGE=0x30ba48-0x30ba4c
```

**P1 入力ファイル内容（`step2_14q_p1.txt`・tmp archive 後はこれで作成）**:

```text
3000:3075@DOWN|4500:4540@START|6500:6650@RIGHT|7100:7130@SQUARE|8200:8215@UP
```

**投入**: `tools/run/launch_runner.ps1 -ExePath <tree>\ps2EntryRunner.exe -Arguments "scratch/extracted/SLPM_666.60" -TimeoutMs 900000 -LogPrefix <slug>` を `background_build.ps1 start <slug>_evrun -Command ...` で包む（run job・通知駆動）。dump/capture は証拠 run では**不要**（stderr log のみ・IO 削減）；state_sig 対照用 dump は任意（7000/7160 等）。

**E1 KI-42 rec page trace は既定 OFF**（訂正 C1・§1.5）: rec page 0x01E51000 は P1/P2 record＋per-frame hot field（X/prevX/velX/Y/prevY/velY）共有 → page 粒度 trap は heavy。**sampling-first**（onset frame＋which side）で十分；「who」trace が必要になれば D2（window 配線）で短窓実行。

**sampling ログ形式（stderr・~8700 frame × E3 行 ≈ 0.7MB/run）**:

```text
[ev1] f=<frame> p64_P1=0x<v> p64_P2=0x<v> t10_P1=0x<v> t10_P2=0x<v>   # per-frame or 1/61・t10=*(type_entry[0/1]+0x10)
[ev2] f=<frame> tb=0x<v>                                              # [0x30BA48] per-frame 変化検出
[ev3] f=<frame> s0A=<v> s0B=<v> s1A=<v> s1B=<v> p1act=<v> p1tick=<v> p2act=<v> p2tick=<v>  # per-frame・slot=[0x2FC508]/[0x2FC50C]→+0xF2/+0x10C・rec act=+0x12 tick=+0x5C
[ev4] f=<frame> p1act=<v> p2act=<v> tsig=0x<hash> ssig_P1=0x<hash> ssig_P2=0x<hash>  # per-frame or 1/61・tsig=type_entry[0/1] key/sub/sub_act head・ssig_P1/P2=+0x68 指先 head 64B（per-player・+0x68 entry は action 由来 (mapping:827) のため (player,act) で grouping）
```

**[2026-12-18 補正（項目3・第二批拡張）]**: [ev4] は act field＋per-player ssig を含む（単一 ssig＋act 無しでは (player,act) 群での安定性判定が不可だったため）。機械判定プロトタイプ = **`tools/analysis/e1_e4_log_analyze.py`**（合成 fixture 自己テスト `--selftest` **34/34 PASS**・第四批異常系拡張: 重複 frame 行／順序逆転／壊れ行／空ログ／E2 ev-only→INDETERMINATE 或 caveat・§1.5・境界ケース含む: 1/61 sampling（E1/E4 sparse）・欠落行（gapped onset・E3 all-gapped→INDETERMINATE）・run 途中開始（mid-start PRE-RUN/onset）・state-load 相関境界（ok=0 非相関・行順独立・隣接 frame））。判定ロジック: E1 = live（p64≠0 ∧ t10≠0）frame の乖離 onset＋変更側（PRE-RUN 分岐: 初 live frame で既に乖離 → snapshot/load 側）／E2 = tb 変化 frame（[ev2] 行に RIP は含まない・「who」は KI-42 aggregation table を /MAP symbolize）＋`[state-load] frame=` 相関／E3 = tick stall（連続 frame で tick delta=0）∧ timer>0 相関・slot↔player mapping は両 mapping（s0↔P1／s0↔P2）を相関から推定（mapping:785 rec+0x0E=slot idx P1=0/P2=1 で確定済・analyzer は検証として再推定）／E4 = tsig 一定 ∧ ssig が同一 (player,act) 群内で stable。
**env 名／ログ接頭辞衝突チェック（2026-12-18 静的 grep・照合済）**: `PS2X_SEMANTIC_EVIDENCE`／`PS2X_SEMANTIC_STATE`／`PS2X_STEP_PHASE_PROF`・`[ev1]`〜`[ev4]` は **ソース未使用＝衝突なし**。既存接頭辞 `[state-load]`（main.cpp:741/745・online 2350/2360）・`[step-deep]`（ps2_frame_prof.cpp:320/337）・`[step-prof]`（同:220）・`[scene-trace]`/`[rdram-dump]`/`[input:script]`/`[local]`/`[online]` は存在し `[ev*]` と衝突なし。analyzer の `[state-load]` regex は ok=1 のみ照合（ok=0 行は非相関・fixture 済）。

### 1.5 証拠・成功／失敗判定（E 毎）

- **E1**: sampling で乖離 onset frame＋変更側（rec+0x64 側 or type_entry+0x10 側）を特定。live = p64≠0 ∧ t10≠0（spawn 前有効性ヒューリスティック）。
  - 成功: onset＋側特定。type10 側変化 → E2 writer を追跡（E2 と連動）。rec64 側変化 → KI-42 rec page trace（D2・短窓）or rec+0x64 struct content trace へ拡張。
  - **PRE-RUN 分岐**: 初 live frame で既に乖離 → 乖離は run 前（state load snapshot 内）に既存 → snapshot content と live init を比較（E2 load 側）。
  - 失敗: 全 live frame で p64==t10（RUN-CONSISTENT）→ 乖離は dump/state-load 経路由来（本 run と構成が異なる）※ dump 実測: rec+0x64=0x00AB0CAC vs `*(type_entry[0]+0x10)`=0x002E4860（乖離は 7000 で既に存在・14x）。
- **E2**: sampling（[ev2]）で変化 frame（いつ）。**[ev2] 行に RIP は含まない** — 「誰」は KI-42 RANGE trace の aggregation table（(page, RIP module offset)・linker /MAP で offline symbolize・header:22-23）。
  - 成功: timing＋writer 特定。writer = host loadState memcpy → timing = `[state-load] frame=` log（`main.cpp:741`・analyzer が相関判定・**v5 recipe は STATE_LOAD_AT=4400 使用済 → load 書き込みが本命候補**）；writer = guest init 関数 → init phase。
  - 失敗: run 内書込なし（NO-WRITE）→ cold boot run +1（+~10-15 分）or state load trace。
- **E3**: timer A/B >0 が tick stall frame（連続 frame で tick delta=0）と相関 → gating 特定。**player↔slot mapping は mapping:785 で確定済（record+0x0E = slot idx・P1=0／P2=1 → s0↔P1・s1↔P2）** — analyzer は仍た両 mapping を相関から推定して検証（verdict_e3・不一致なら mapping 見直し）。
  - 成功: 相関確立（walk 区間 6500-6650 等で timer>0 観測・mapping 報告）。
  - 失敗: stall 全 frame timer=0 → gating は timer A/B でない（+0x254 counter／FUN_001b6650 gate へ拡張・mapping Task3）。
- **E4**: template 署名が battle 中 stable → scheme(b) template 条件支持。判定 = **tsig 一定 ∧ ssig が同一 (player, act) 群内で stable**（+0x68 entry は action 由来 mapping:827 → act 無しでは群判定不可・[ev4] に act field 含む・2026-12-18 補正）。
  - 成功: tsig constant＋ssig per-(player,act) stable（state 遷移・variant 別 に安定）。失敗: tsig 変化 → type table 動的；ssig が同一 (player,act) 内で変化 → template 動的（scheme(b) 崩壊 → scheme(a) 側へ）。
  - 注: ssig の +0x68 指先 head = state table head 領域（template・P1/P2 先頭 4 値同一を .104/.114 検証済 2026-12-18・per-player ssig_P1/ssig_P2 として計装）。群が single-sample のみ → INDETERMINATE（安定性証拠不足・walk/act 多様性の多い窓で実施）。
- **入力異常系の扱い（第四批項目3・analyzer `integrity_check`＋selftest・2026-12-18）**: 不正入力では誤判定ではなく **INDETERMINATE へフォールバック**する —
  - (i) **重複 frame 行**（同一証拠内で同じ f が再出現）→ INDETERMINATE「data integrity: N duplicate frame rows」。
  - (ii) **frame 順序逆転**（f が減少。gap は合法＝1/61 sampling は frame を飛ばすがあるが、順序逆転は不正）→ INDETERMINATE「N frame-order reversals」。
  - (iii) **壊れた行**（[evN] マーカーはあるが RX parse 失敗＝field 欠落・数値でない値）→ INDETERMINATE「N corrupted/unparseable rows」（parse 不可行を黙ってスキップせず整合性違反として扱う）。
  - (iv) **空ログ** → 各 E「INDETERMINATE: no [evN] lines」。
  - (v) **E2 ev 行のみ（[state-load] 行なし）** → tb 変化ありなら SUCCESS(mid-run) だが **caveat 付与**（「no [state-load] rows — load-writer 独立未確認。run が StateLoadAt 使用ならログ完全性を確認。cold-boot run は無しで合法」）＝黙 assumption にしない。
  - (vi) **property/fuzz（第五批項目3・2026-12-18 追加）**: `fuzz_test()`（固定 seed 20261218・80 iteration）がランダム合成ログ（ev1〜ev4 混成）に行順シャッフル／重複／欠落／壊れ行（RX 失敗）／極端値（0／0xFFFFFFFF）の 5 種 mutation を適用し、2 property を検証: **(P1) analyze()はいかなる入力でも例外を投げない（実測 crashes=0）**；**(P2) `integrity_check` が某 key に flag（重複／逆転／壊れ）を立てたら該 key 判定は必ず INDETERMINATE（実測 violations=0・SUCCESS/FAIL/PRE-RUN/RUN-CONSISTENT への誤判定なし）**。実測: mutation 298 回（shuffle:80／dup:40／drop:33／corrupt:29／extreme:36）・integrity-cases 187（全→INDETERMINATE）・extreme-cases 36（全 parse 可・crash なし）・判定文字列は有効集合 {SUCCESS, FAIL, PRE-RUN, RUN-CONSISTENT, NO-WRITE, INDETERMINATE} に常に収束。
  - いずれも `--selftest` 合成 fixture で覆盖（第四批: 重複／順序逆転／壊れ行 non-hex＋欠落／空ログ×4／E2 ev-only caveat＝既存 22＋新規 12＝**34/34 維持**；第五批: fuzz property (vi) 追加）→ **selftest ALL PASS（34/34 ＋ fuzz property）**。

**決定論ゲート**: `PS2X_SEMANTIC_EVIDENCE` OFF の同一ツリー baseline run（同入力同 target）state hash が ON run と一致必須。不一致 → 計装が実行に影響（使用前に fix・証拠run は判定に使わない）。

### 1.6 切り戻し・所要時間

- **roll back** = 計装除去（env 既定 OFF → 判定 run 無影響・SAVE_PROFILE/STEP_DEEP 同方針・judgment build 前に除去）。
- **所要（.104 ninja dev route）**: build ~2-5 分＋証拠 run ~1-2 分（8700 frame・v5 実測 wall_s=51・dev exe）＋ゲート run ~1-2 分＋解析 ~10-20 分 = **~15-30 分**。E2 cold boot 追加時 +~10-15 分。**release LTCG route**（証拠を判定 exe で取りたい場合・非必須）: build ~15-30 分（post-c1:42 実績）→ 合計 ~25-45 分。**.114 route（optional）**: +~15-25 分（recipe build＋exe/データ同一性確認＋precheck）。

### 1.7 全面 static 確認（E4 extension・coverage run・設計＋判定基準 事前固定・2026-12-18・第一批はユーザー指示により投入済）

**目的**: E4（seed run 2026-12-18・§1）は v5 入力の **14（player, act）群のみ**（idle／walk／攻撃(SQUARE)／jump(press/air/land)／entry／hit-react）で template static 性を検証した — **全面（全 action）未検証**。本節は coverage を対戦到達可能な全 action class 面へ広げる設計＋判定基準を事前固定する（結果を見てから物差しを動かさない）。**field 意味確定／実装着手は範囲外（ユーザー判断。scheme 採用は 2026-12-18 決定済: scheme (b) 本命採用（条件付き）— 本節の検証は採用確定条件1）**。既存計装（`PS2X_SEMANTIC_EVIDENCE` env 既定 OFF・バッファ化済・main.cpp ev block）は変更しない — 新規計装なし。

**分母（action space・静的列挙済）**: action id = rec+0x12（u16・mapping:831）／action table = `*(type_sub+0x40+action*4)`（type_sub=*(type_entry+0x34)・mapping:829/876）／**bounds = 231（P1）／243（P2）**（type_sub+0x10・mapping:876・.104≡.114）→ action id space は per-player ~0..231／0..243 規模。既知 id 対応: idle=0／press=8／air=9／land=11／entry=97(P1)/231(P2)（mapping:831）＋seed 観測: walk=21／攻撃(SQUARE)=103／hit-react(P2)=41。**入力シナリオによる全 id 網羅は非現実的**（~230/240 id の大半はキャラ固有/稀状態（必殺技・被打状態・stage gimmick 等）で網羅的なコマンド入力を要する）→ **目標＝対戦シナリオで到達可能な全 action class**（全 id ではない）。coverage 率＝観測 distinct id / bounds は報告のみ（合否ゲートではない）。

**取得方法（3 系統・すべて既存機構）**:
1. **入力シナリオ（主）**: frame-tagged 入力スクリプト（`PS2X_ONLINE_INPUT_FILE`＋`PS2X_ONLINE_INPUT_P2` inline・§1.4 と同一形式）。シナリオマトリクス（第一批 C1-C5）は seed v5 recipe 同一（preamble `3000:3075@DOWN|4500:4540@START`・state load 4400・target ≤9200（round timer 余裕）／KO 回避（攻撃数上限）／**全シナリオ入力は entry 後 ≥6200**（14g/14h entry 前 stall 教訓））。
   - **Seed（v5・確立済）**: idle／walk(RIGHT→21)／攻撃(SQUARE→103)／jump(8/9/11)／entry(97/231)／hit-react(P2 41) — 14 群。
   - **C1 攻撃スイープ（P1）**: 接近＋SQUARE/CROSS/TRIANGLE/CIRCLE/ simult 押し（SQUARE+CROSS=ヘヴィーストライク・TRIANGLE+CIRCLE=バニシングストライク）単発 7100/7400/7700/8000/8300/8600（30f hold）→ 各攻撃 id＋P2 hit-react variant。入力 `docs/ai/tmp/semev_covC1_p1.txt`（`3000:3075@DOWN|4500:4540@START|6500:6650@RIGHT|7100:7130@SQUARE|7400:7430@CROSS|7700:7730@TRIANGLE|8000:8030@CIRCLE|8300:8330@SQUARE+CROSS|8600:8630@TRIANGLE+CIRCLE`・target 9200・P2=`4500:4540@START`）。
   - **C2 移動スイープ（P1）**: RIGHT walk／LEFT walk（逆走）／DOWN crouch hold（150f）／UP jump／LEFT+UP（方向ジャンプ）→ 逆走/crouch/jump variant id。入力 `semev_covC2_p1.txt`（`3000:3075@DOWN|4500:4540@START|6200:6350@RIGHT|6600:6750@LEFT|7000:7150@DOWN|7400:7415@UP|7800:7815@LEFT+UP`・target 8600・P2=START）。
   - **C4 guard＋被弾（E9 確立 pattern T-10..T+50）**: P1 SQUARE/TRIANGLE＋P2 RIGHT hold（後方方向保持）→ guard id（存在すれば）。入力 `semev_covC4_p1.txt`（`3000:3075@DOWN|4500:4540@START|6500:6650@RIGHT|7100:7130@SQUARE|7600:7630@TRIANGLE`・target 8400・P2=`4500:4540@START|7090:7150@RIGHT|7590:7650@RIGHT`）。
   - **C3 P2 ミラー（P2 行動・P1 idle）**: P2 LEFT 接近／SQUARE（P1 被弾→P1 hit-react）／DOWN crouch／UP jump／RIGHT 逆走 → P2 側 id＋P1 hit-react。入力 `semev_covC3_p1.txt`（preamble のみ・target 8600・P2=`4500:4540@START|6300:6450@LEFT|6800:6830@SQUARE|7200:7350@DOWN|7600:7615@UP|7900:7930@RIGHT`）。
   - **C5 コマンド技（CAL 確立コマンド・CAL タイミング: 方向 5f interval＋ボタン 10f hold）**: 天破の構え（214+C）／秘孔・醒鋭孔（236+C）／ヘヴィーストライク／グレイブシュート → 必殺技 id。入力 `semev_covC5_p1.txt`（接近＋コマンド窓 7000/7300/7600/7900・target 8800・P2=START）。
   - **到達不能（gap 記録）**: ブースト dash（ゲージ <100%・S5 未確認・長期 charge 列要）／投げ／ノックダウン／wakeup（コマンド未脚本化）／挑発／stage gimmick。
2. **act 列挙（検証側）**: 全 coverage run の ev4 行から (player, act) 群の和集合＝観測集合。bounds との coverage 率報告＋既知 id 対応との整合検証（idle/press/air/land/entry）。
3. **state-load 活用（secondary・第一批は不使用）**: 他 state asset なら即不同的な対戦状態を提供可能 — 現行は asset_4400_vs2p_p2.bin のみ（title 状態 snapshot・14s 節）→ 追加 asset 不在・拡張路として予約。**〔2026-12-19 訂正〕charselect VS 2P asset（asset_charselect_vs2p_p2.bin・dump 4200）が利用可能であり、current 既定（probe wrapper 既定 StateLoadAt 4200・ユーザー訂正 2026-12-19）。〔2026-12-20 訂正〕既定 StateLoadAt は **800** へ変更（ユーザー決定 2026-12-20・sweep 8点実測で最速合格・task §6.14/§6.16）。**

**判定基準（事前固定・E4 verdict 拡張）**:
- 各 coverage run（ON log）: 既存 `e1_e4_log_analyze.py` の E4 verdict（tsig 一定 ∧ ssig 群内 stable ∧ 非全 single-sample）— analyzer 変更なし。
- **cumulative（run 横断和集合）**: (i) tsig が全 run で一定（type table static・全面）；(ii) **各 (player, act) 群の ssig distinct=1**（single-sample 群は INDETERMINATE 保留として列挙・stable 計上しない）；(iii) coverage 報告＝観測 distinct id / bounds（P1/P2 別）＋action class checklist（walk／crouch／jump variants／攻撃種／guard／hit-react／必殺技の到達状況）。
- **成功（全面 static 確認成立）**: (i)+(ii) 全充足 かつ 対戦到達可能 action class の全覆盖（class gap なし）→ **scheme (b) template static 前提が全面で成立**（scheme (b) 本命採用（条件付き）は 2026-12-18 決定済・本検証は採用確定条件1）。
- **失敗/部分**: 群内 ssig 変化 → template dynamic → (b) 崩壊（scheme(a) 側・反証として記録）；一部 class 到達不能 → coverage gap 記録（失敗ではない・補完路＝C5 拡張／E10 型 charge／他 asset）。
- **決定論ゲート（全 run 必須）**: ON/OFF（同入力同 target）state hash 一致（`tools/analysis/r011_state_hash_compare.py`・DETERMINISTIC）— いずれかのペア不一致 → 該当 run 無効（証拠に使わない）。

**実行形態**: `.104` localplay（seed recipe 同一・ninja dev exe・判定 exe 非上書き）— runner 直列 — chain wrapper `docs/ai/tmp/semev_cov_chain.ps1`（各シナリオ ON→OFF 直列・最初の非ゼロ exit で停止）— `background_build.ps1 start` 投入・通知駆動。録画非接触。**第一批（C1/C2/C4/C3/C5 × ON/OFF＝10 run）は 2026-12-18 のユーザー指示により承認済 sampling run として投入**（semev_cov_chain・結果は semantic task 検証準備節に記録）。

**所要**: run 1 本 ~60-70s（target 8400-9200・seed 実測 42-60s）× 2（ON/OFF）× シナリオ数＋解析 ~10 分 → 第一批 5 シナリオ ≈ **15-20 分**。

**第一批結果（2026-12-18 完了）**: 10/10 run exit 0（09:13-09:21 JST・elapsed 9分10秒・成果物 mtime/size 確認済）。**E4 SUCCESS 6/6**（SEED＋C1-C5・tsig 一定 `0xf74a92d4`・cumulative 54 群 ssig stable・single-sample 1 群 P2 act=81 保留計上）。**決定論ゲート 5/5 DETERMINISTIC**（C1-C5 ON/OFF・`fields_first_diff={}`・全 30 field 一致）。coverage P1 24/231=**10.4%**／P2 30/243=**12.3%**（class gap 残: ブースト dash／投げ／ノックダウン／wakeup／挑発／stage gimmick＋未観測キャラ固有 id）。C2 E3 FAIL＝phase 駆動 stall 再解析と整合（E3 は (b) 核心前提でなく E4 が核心）。**基準照合判定: (i)(ii)＋ゲート充足・class gap 残 → 「全面 static 確認成立」は未充足（部分）**。scheme (b) 本命採用（条件付き）決定済（2026-12-18）— 採用確定条件＝全面確認（本節・部分充足）＋rollback test（完了・PASS 2026-12-18・harness 実装済 89bc332・verdict=PASS・条件2 充足）。詳細: semantic task 検証準備節「第一批 coverage run 結果」＋検証結果節＋`decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`。

**第二批結果（2026-12-18 完了）**: C6-C9 × ON/OFF＝8 run exit 0（09:33-09:45 JST・成果物 mtime/size 実確認）。**E4 SUCCESS 4/4**（C6 10 群／C7 16／C8 10／C9 22・0 single-sample・tsig 一定）＋決定論ゲート 4/4 DETERMINISTIC＋E3 C6 FAIL＝phase 駆動 stall 再解析と整合（E4 が核心）。**class 到達証拠**: ブースト dash 到達（P1 act **30** f7202-7249・R1 直後・CAL i9 <100% 無発動対照と整合）／ノックダウン到達（P2 既存 id 連鎖 71→77→79→94→96→0・f7018-7138・新 id 無し）／**wakeup 証拠不足**（P2 f7138 既に復帰・押し 7300/7500 は復帰後・C10 候補＝94/96 窓 f7106-7137 内押し）／挑発 試行済・帰属証拠なし（4 ボタン＝既存 151・R1+R2＝新 id 102 も挑発帰属不能）／C9 三コマンド全到達（闘気 158・飛衛拳 161+162・龍撃虎 156）／投げ・stage gimmick 未試行（文書なし）。累計 coverage P1 **30/231＝13.0%**／P2 **32/243＝13.2%**。入力（inline・tmp archive 後再作成可）: C6＝`3000:3075@DOWN|4500:4540@START|6200:6350@RIGHT|`＋構え×12（b=6400+60k・k=0..11: `b:b+5@DOWN|b+5:b+10@DOWN+LEFT|b+10:b+15@LEFT|b+15:b+25@TRIANGLE`）＋`|7200:7210@R1`・target 7800・P2=START；C7＝`3000:3075@DOWN|4500:4540@START|6500:6650@RIGHT|7000:7010@SQUARE+TRIANGLE`・target 8000・P2=`4500:4540@START|7300:7310@SQUARE|7500:7510@CROSS`；C8＝`3000:3075@DOWN|4500:4540@START|7000:7030@SQUARE+CROSS+TRIANGLE+CIRCLE|7300:7330@R1+R2`・target 7900・P2=START；C9＝`3000:3075@DOWN|4500:4540@START|6500:6650@RIGHT|7000:7005@DOWN|7005:7010@DOWN+RIGHT|7010:7015@RIGHT|7015:7025@SQUARE|7300:7305@RIGHT|7305:7310@DOWN|7310:7315@DOWN+RIGHT|7315:7325@CROSS|7600:7605@DOWN|7605:7610@DOWN+LEFT|7610:7615@LEFT|7615:7625@SQUARE`・target 8200・P2=START。

**静的 table 列挙（条件1 全 id 側補完・2026-12-18 完了）**: `tools/analysis/semantic_action_table_enumerate.py`（read-only・鎖 tb[0x30BA48]→type_entry→type_sub(+0x34)→bounds(i16 +0x10)→entry(u32 +0x40+id*4)）— 全 231(P1)/243(P2) id entry 有効ポインタ＋frame 間不変（changed=0）＋**4 run 横断 byte-identical**（v5≡step2_Ph≡step2_J1≡vs2p_rddump・同一キャラ P1(0,0)/P2(1,1)）＋rec+0x70 直接照合全 MATCH（v5 21/21＋Ph 23/23＋J1 16/16＋vs2p 1/1 各 player・mapping:838 解消）＋**.114 cross-host IDENTICAL**（precheck PASS・SSH 正攻法・dump 736MB 転送・diffs=0）。列挙不能: v3/14h dump（sub=0／rec base 不一致）＋他キャラ構成（dump 不在）。**判定: 条件1 static 側充足**・runtime 側（class coverage 13.0/13.2%・wakeup/挑発/投げ/stage gimmick 証拠不足）＋scope 裁定ユーザー待ち。詳細: semantic task 検証準備節。

## 2. 性能 probe P2→P1→P3（post-c1 項目3 推奨順序・**実施承認 2026-12-18**）

### 2.0a ユーザー決定 2026-12-18（主線確定＋実施規則・本 probe の運用正典）

- **順序・評価基準**: P2→P1→P3。評価基準＝**online step の ms/frame ＋ ロールバック再実行バースト（load＋depth 再実行＋新規 frame）≤16.67ms ＋ depth 分布 ＋ p95/p99・予算超過率**（**定常60fps維持＝必要条件・参考換算で十分条件ではない** — 目標は「ロールバック実行してもカクつかない速度」・現行基準の正典: `decisions/2026-12-19-perf-goal-rollback-stutter-free.md`・旧表現「ノートPC級 60fps 維持」は superseded）。現状前提（**~8.0 ms/frame・dispatch+idle ~4.8 ms 支配的**）は**現在の既定（semantic 新形式）構成で再確認**する — probe run が step ms/F＋dispatch/idle 内訳（P1）を計測し直す。
- **自律進行**: 測定・検証・解析は判断待ちにせず自律進行。判断を仰ぐのは**方針・既定化・優先順位の変更、範囲拡大、運用影響（Strata 停止等）に限る**。
- **測定規律**: 測定条件を固定し、**対照・真の指標・事前閾値・ばらつきを明示**。単 run の net を信頼せず、必要な反復を行う（§2.5 再 run 条件 RC1-6）。
- **候補の扱い**: **シングルにしか効果のない案は主候補にせず、保留候補として保持**。
- **build/run 経路**: 長時間 build は高速事前チェックを先（§2.0・2026-12-18 標準手順）。**build 経路は .114 優先**（heavy build 移管・.104 Strata 停止回避）；**Strata 停止が必要な場合のみ事前に数値付きで確認**。build/run 完了を blocking wait・ポーリングで待たず、通知待ちの間は並行作業（記録・解析・次工程準備）へ進む。**probe run（perf 判定）は .104 only**（§2.0・.114 は ~2x 速度差で生産 baseline と比較不能）。
- **計装**: probe 計装は **env ゲート＋決定論ゲートを通し、既定挙動を変えない**（§2.0 env ゲート・state hash ON/OFF）。**既定化が必要な変更は別判断**（ユーザーへ戻す）。

### 2.0 共通

- **.104 only**（perf 判定 .104 のみ・§0）。battle 窓条件: **asset 4400 vs2p・target 22000・loopback 2seat**（post-c1:11）。
- env gate `PS2X_STEP_PHASE_PROF=1` 既定 OFF・inert（post-c1:82）。roll back = 計装除去。
- **build = release LTCG**（perf 妥当性・dev exe は性能比較禁止 2026-12-01 rule）→ **D1**（§4: 判定 exe 別出力 vs release ツリー増分上書き・env OFF inert 保証・past practice post-c1:42 = release ツリー）。
- **nonimpedance ゲート**: state hash＋demo host_avg A/B（AGENTS FPS rule）；P1 overhead <1-3%（rdtsc batch＋1/61 sampling）。
- **正規化不変条件**: sum(phases)+idle == step（**実測 step 基準・runごと**）。歴史的参照値 6.249 ms/F（post-c1:84）は **superseded** — 新 semantic 構成の実測 step（2026-12-18 probe: 6.485 ms/F・phase 合計 6.422 と残差 −0.063 で整合）と乖離するため per-run 実測へ更新（decision `2026-12-18-probe-verdict-dispatch-mainline` §1・ユーザー決定 2026-12-18）。§2.5 の「6.249」参照は実測 step 基準で読み替える（width 超過の解釈は同 decision §2: 当面 point 値・精密 width 要時のみ再 run）。
- 所要/probe: build ~15-30 分＋run 2×~270s（ON/OFF ゲート・22000 frame）＋解析 ~10-20 分 = **~30-55 分**。
- 現行 band（着弾地点）: dispatch+idle ∈ [3.61,5.31]（width 1.70）・transfer+GS 0.909 whole-run（battle width 0.303）・iopFlush ∈ [0,0.708]（量子化）・RPC 0.035（post-c1:92）。

### 2.1 P2 — transfer+GS battle split（最安・最初）

- **目的**: transfer+GS battle point 解決（[0.909,1.212]→point・boot バイアス除去・width 0.303 ≈ 0.35 shortfall の 86%）。
- **挿入**: frame_prof counter の **battle-entry snapshot**（`markStepDeepBattleEntry` `main.cpp:2280`／SaveProfileSnapshot 既存 pattern 踏襲・battle entry で gVifGifNs/gGsCallerNs cumulative を snapshot・dump は battle delta 報告・**新規 timing 不要**）。
- **成功**: battle-only point 値取得。R_battle≈0.909 → boot バイアス最小；≈1.212 → boot 優位（R_battle≥R_boot 仮定検証）。
- **反証**（post-c1:96）: battle transfer+GS≈0.909 なら P2 補正は最小。

### 2.2 P1 — dispatch vs idle 分割（primary 帰属・二番目）

- **目的**: dispatch+idle band 1.70 → dispatch point＋idle point（width→~0）。0.35 shortfall 帰属 primary（dispatch+idle 支配的 4.5-4.9＝step の 57-85%）。
- **挿入**: **EE scheduler frame loop**（`m_eeScheduler->run()`・`PS2Runtime::run()`@4485→4529 呼出経路・`EeScheduler.cpp`）＋ **`dispatchGuestBranch`（`ps2_runtime.cpp:1926`）** phase 境界。rdtsc batch/sub-step＋1/61 sampling。
- **注意**: `ps2_runtime.cpp:7799` は **runGapTest STEP 決定論 loop であり main loop ではない**（post-c1:83 訂正・挿入箇所誤り防止）。
- **リスク**: 中（scheduling 影響可能性）→ nonimpedance ゲート必須（overhead <1-3%）。
- **成功**: dispatch/idle point 解決 ∧ 正規化（sum+idle==6.249）成立。**反証**: shortfall が idle 側 → 帰属変化（idle 最適化・dispatch ではない）。

### 2.3 P3 — iopFlush ns 分解（refinement・最後）

- **目的**: iopFlush 量子化 [0,0.708]→point（width 0.708>0.35 → iopFlush 精度が要れば帰属を mask 可能）。
- **挿入**: 既存 **[step-prof] iopFlush sampled 1/61 µs**（`ps2_frame_prof.cpp:206-221`・post-c1:18）の **ns 精化**。
- **成功**: iopFlush point。**反証**: point ≠ 0.4-0.5 見積り → shortfall は他項に在る。

### 2.4 最小組合せ

- **P1+P2**（P2 = transfer+GS boot バイアス補正・P1 = 支配的 dispatch/idle 分割 primary）。**P3 は iopFlush 精度が要れば推奨**（優先低・point 見積り 0.4-0.5 使用可・小項）。

### 2.5 判定基準 事前固定（第四批項目4・2026-12-18・「何が測れたら成功か」の数値事前固定・実施は別判断）

**shortfall 基準**: ~0.35 ms/F（性能残 bound の帰属対象）。P2 transfer+GS bound width 0.303 ≈ 0.35 の 86%（§2.1）→ P2 未解決なら transfer+GS 単独で shortfall の大半を mask 可能。帰属分解像閾値＝各 phase の残存不確実性を 0.35 の十分小さい割合いに（P2 ≤0.05＝14%／P1 ≤0.10＝29%／P3 ≤0.02＝6%）。

**P2 成功基準（transfer+GS battle point）**:
- 判定: battle-entry snapshot で transfer+GS battle-only point。残存 width ≤0.05 ms/F（whole-run [0.909,1.212] width 0.303 → ≤0.05・~84% 縮小）。
- 理由: 0.303≈0.35 の 86% → point 化しない transfer+GS は shortfall を mask。≤0.05＝0.35 の 14% → transfer+GS 寄与が判定可能（shortfall を説明するか）。
- 正規化: sum(phases)+idle==6.249（残差 ≤0.05）。
- 反証/分岐: battle point ≈0.909±0.05 → boot バイアス最小（battle≈whole-run）→ shortfall は transfer+GS 由来でない（P1 dispatch/idle へ）。≈1.212±0.05 → boot 汚染だった（battle transfer+GS 高位）。

**P1 成功基準（dispatch/idle point・primary 帰属）**:
- 判定: dispatch point＋idle point。各残存不確実性 ≤0.10 ms/F（band [3.61,5.31] width 1.70 → 各 component ≤0.10・~94% 縮小）。
- 理由: dispatch+idle＝step の 57-85%（支配的）。≤0.10＝0.35 の 29% → shortfall を dispatch 側／idle 側に帰属可能。
- 正規化: sum(phases)+idle==6.249（残差 ≤0.05）。
- 反証/分岐: idle_point≥0.35 → shortfall 全額 idle 側（帰属＝idle 最適化・dispatchでない）。dispatch_point≥0.35 → dispatch 帰属。両方 <0.35 → shortfall 分散（P2/P3 併用で帰属）。
- sampling overhead: rdtsc batch＋1/61 → overhead ≤3% of step（≤0.19 ms/F）・目標 ≤1%（≤0.06）。>3% → 計測無効（より lighter sampling へ再計装）。

**P3 成功基準（iopFlush point・refinement）**:
- 判定: iopFlush point（ns 精度）。残存不確実性 ≤0.02 ms/F（量子化 [0,0.708] width 0.708 → ≤0.02・~97% 縮小）。
- 理由: 0.708>0.35 → iopFlush 単独で shortfall を mask 可能 → ns 精度要。≤0.02＝0.35 の 6%。
- 反証/分岐: point≈0.4-0.5（見積り）→ 確認・shortfall は他項へ。point<0.1 → iopFlush 寄与 negligible（dispatch/idle へ）。point>0.5 → iopFlush 主要 contributor。

**sampling overhead 上限（全 probe 共通）**: ≤3% of step 6.249 ms/F（≤0.19 ms/F）・目標 ≤1%（≤0.06 ms/F）。超過 → probe が計測を邪魔 → 無効 → 再計装（lighter sampling 例 1/128）or sampling 除去。nonimpedance ゲート: state hash＋demo host_avg A/B（§2.0）。

**再 run 要否の判定条件（いずれか → 再 run）**:
1. state hash 不一致（決定論ゲート FAIL）→ 計装 fix 後再 run。
2. sampling overhead >3% of step → lighter 再計装＋再 run。
3. 正規化違反: sum(phases)+idle != 6.249（残差 >0.05）→ fix/再 run。
4. サンプル不足: point 残存不確実性 > 閾値（P2 ≤0.05／P1 ≤0.10／P3 ≤0.02）→ サンプル増（窓延長/N 増）＋再 run。
5. battle 窓未達: inBattle=0 or battle_frames 不足（~16495 未満）→ 正しいシナリオ（asset 4400 vs2p・target 22000）で再 run。
6. point が物理 bound 外（負時間／sum>step）→ 無効 → 再 run/fix。

**P4（vifgif sub-split）— 既存ログから不可（第四批項目4 確認）**:
- 既存 probe ログの frame_prof は **単一行 cumulative**（`[step-deep] frame_prof vifgif_ns=17564332000 gscaller_ns=2425124400 (cumulative)`・probe log line 34285）。vifgif_ns は単一集約 counter（gVifGifNs）— **GIF/VIF/DMA sub-component 内訳なし・per-frame/battle 粒度なし**。
- c1b1 ログに frame_prof 行なし。ログの timing field は avg_ns（rpc_top）／avg_us（iopFlush）／total_ns（rpc）／vifgif_ns（frame_prof）／save-prof component（read/write/query/vblank）のみ → vifgif sub-split データなし。
- **結論: P4 は既存ログから不可** — GIF/VIF/DMA sub-counter＋battle-entry snapshot（P2 相当の新規計装）が要る。スクリプト化しない（元データなし）。vifgif の battle/boot split（P4 がこれを指す場合）は P2 と同機構（P2 は transfer+GS 合計）。
- **第五批項目4（設計のみ・実装/probe/既定化なし・2026-12-18）**: GIF/VIF/DMA sub-counter 最小計装設計を semantic task §後続6項目（第五批）項目4 に記録 — 挿入箇所＝既存 `PS2X_PROF_VIFGIF`（`ps2_frame_prof.h:213`・ScopedNs `:36` depth guard）site を分類 routing（`ps2_memory.cpp` DMA→gDmaNs／`ps2_vif1_interpreter.cpp` VIF→gVifNs／GIF 境界→gGifNs・per-component depth guard・gVifGifNs は合計維持）／集計粒度＝cumulative＋per-frame delta（`ps2_runtime.cpp:4731` 相当）＋battle-entry snapshot（`main.cpp:2280` 相当・P2 と同機構）／overhead 見積り <1%（目標）〜<3%（上限・同一 nowNs 読取・routing のみ）／env `PS2X_PERF_VIFGIF_SUB` 既定 OFF（inert）／決定論ゲート read-only（state hash ON==OFF）。**併せて P2→P1→P3 parser/判定プロトタイプ `tools/analysis/perf_probe_judge.py` 新設**（期待ログ形式 `[step-prof] probe_summary` の prospective 設計・§2.5 基準（P2≤0.05/P1≤0.10/P3≤0.02・overhead≤3%・正規化残差≤0.05・RC1-6・帰属 T+D+I+F+RPC==6.249）の機械判定・合成 fixture 自己テスト **15/15 PASS** → §2.5 基準は機械判定可能を確認）。

**帰属統合（P2+P1+P3 実施後）**: transfer+GS point T（P2）＋dispatch D／idle I（P1）＋iopFlush F（P3）＋RPC 0.035；正規化 D+I+T+F+RPC+other==6.249。shortfall 0.35 は point が gap を超過／説明する phase へ帰属（各 phase 残存 ≤ 閾値 → 帰属判定可）。

## 3. 証拠一覧（file:line・2026-12-18 照合・read-only）

| 項目 | 証拠 |
|---|---|
| env ゲート pattern | `ps2_frame_prof.h:36-49`（ScopedNs inert）・`:140-144`（stepDeepEnabled cached getenv）；usage `RPC.cpp:521-524`・`ps2_runtime.cpp:1939-1941`・`ps2_memory.cpp:29-34` |
| state hash（決定論ゲート） | `EeScheduler.cpp:25/44`（PS2X_STATE_HASH）・`:1133-1154`（ramHash/ctxHash r011Fnv1a）；`launcher_win32.cpp:331`（既定 100） |
| localplay loop | `main.cpp:373/388`（PS2X_LOCAL_PLAY・モード優先 380）・`:401-403`（target）・`:530/548`（input file/P2）・`:561`（nav）・`:590`（input log）・`:633`（pacing）・`:652-653`（dump）・`:673-681/730-747`（state load・`runtime.loadState` 737・lpRdram refresh 740）・`:691-770`（loop）・`:755-759`（step）・`:787`（_Exit） |
| KI-42 write-trace | `ps2_rdram_write_trace.h:12-14`（env）・`:20-28`（aggregation/dump/symbolize）・`:34-43`（window API）；`ps2_rdram_write_trace.cpp:292-306`（gate/range）；start `ps2_memory.cpp:390`；dump 結線 `main.cpp:367/2742/2943/2964`；window 制御 runGapTest のみ `ps2_runtime.cpp:7858/7911` |
| main loop / dispatch | `ps2_runtime.cpp:4485`（run）・`:4529`（eeScheduler->run）・`:1926`（dispatchGuestBranch）・`:7637/7788-7799`（runGapTest STEP loop＝main loop でない） |
| P2 pattern | `main.cpp:2280`（markStepDeepBattleEntry） |
| P3 対象 | `ps2_frame_prof.cpp:206-221`（[step-prof] dispatch count＋iopFlush sampled 1/61・post-c1:18） |
| v5 recipe | `docs/ai/tmp/step2_localplay_test_run_v5.ps1`（env 一式・launch_runner 投入・実測 wall_s=51・exit 0・inBattle=1）；P1 input `docs/ai/tmp/step2_14q_p1.txt`（76B・5 entries）；asset `scratch/runs/vs2p/asset_4400_vs2p_p2.bin`；exe `scratch/build/PS2Recomp_unified_dev_noltcg_ninja_bufywatch/ps2xRuntime/ps2EntryRunner.exe`（存在確認済 2026-12-18） |
| offsets（dump 検証済 .104/.114 readable=True 2026-12-18） | rec P1 0x01E51440／P2 0x01E5152C（236B）；X+0x2c・prevX+0x34・velX+0x7c・Y+0x30・prevY+0x38・velY+0x80・grounded+0x78 bit0・action+0x10（+0x12 variant u16）・type+0x04・gender+0x0C・tick+0x5c・p64+0x64・p68+0x68・p70+0x70；TIMER 0x0030B2BC（u8）・HP1 0x00AAED58・HP2 0x00AB0D78（u8）；type table [0x30BA48]（count [0x30BA5C]・keys [0x30BA6C]・stride 0x40・entry+0x10/+0x34・type_sub+0x40 action table・sub+0x10 bounds）；slot [0x2FC508]/[0x2FC50C]→+0x7c/+0x88/+0x8c/+0xf2/+0x10c/+0x130 |
| capture/restore round-trip 検証（2026-12-18・read-only） | `tools/analysis/semantic_roundtrip_verify.py` — capture 総量 **subset=539B**（21 seg）／**full-slot=16,947B**（11 seg）；round-trip fidelity OK・capture 内反転 全検出・capture 外反転 = semantic hash 不変 ∧ full crc 変化（漏れ連言）OK・4 frame（7000/7160/8215/8360）で一致・**p64 stable（P1 0xab0cac／P2 0xab2ccc 全 frame）**。slot band レイアウト発見: health=slot+0x98・state head=slot+0xD2C・p64 struct=slot+0x1FEC（P1/P2 同一 offset → slot struct = per-player instance band・full-slot capture は instance band 全量_superset） |
| E1-E4 log 解析プロトタイプ（2026-12-18・第二批拡張＋第四批異常系） | `tools/analysis/e1_e4_log_analyze.py` — 機械判定（SUCCESS/PRE-RUN/NO-WRITE/RUN-CONSISTENT/FAIL/INDETERMINATE）＋合成 fixture 自己テスト `--selftest` **34/34 PASS**（第三批境界＋第四批異常系 12: 重複 frame 行／順序逆転／壊れ行（non-hex＋欠落）／空ログ×4／E2 ev-only caveat → いずれも INDETERMINATE へフォールバック or caveat 付き・§1.5）＋env/接頭辞衝突チェック済（`PS2X_SEMANTIC_*`/`PS2X_STEP_PHASE_PROF`/`[ev*]` ソース未使用） |
| P2 bound 再計算（2026-12-18・read-only） | `tools/analysis/p2_bound_recompute.py`（tools 配置・tmp 版 docs/ai/tmp にも同一）— seat1 log から **0.909/1.212/0.303/0.0346/11.8K/468 全再現 PASS**（entry 5505・total 22000・battle 16495・vifgif_ns 17,564,332,000＋gscaller_ns 2,425,124,400）。seat2 独立計算 [0.900,1.201] width 0.300（seat1 と ±0.003 内・recorded 値は seat1 由来） |

## 4. 判断点（実施時確認・ユーザー判断）

- **D1 性能 probe build 出力**: (a) release ツリー増分上書き（past practice・post-c1:42・計装 env OFF = inert で判定 run 無影響保証）vs (b) 判定 exe 別出力ディレクトリ（厳密非上書き）。**推奨**: 判定 exe 非上書きを厳密に守るなら (b)；perf baseline 一致性を最優先するなら (a)（env OFF inert 保証＋build 後 manifest 記録）。
- **D2 E1 KI-42 rec page trace**: sampling-only（**推奨・既定**）vs window 配線実装（runGapTest path のみ 7858/7911 → localplay path 配線＝実装工数）後短窓 trace。「who」が要れば配線。
- **D3 周期 full snapshot 間隔 N**: semantic state 実装 parameter（未決定・実装判断へ引き継ぎ・仕様項は task 項目2 監査補足 (iv)）。

**現状と次手順（2026-12-19 整理・判断点はユーザー判断のまま）**:
- **D1（perf probe build 出力）**: 現状 = 実質 **(b) 判定 exe 別出力**（perf probe／per-PC run は .114 judge build `release_ltcg_114`・判定ツリー非上書き）。次手順: perf baseline 一致性を最優先するなら (a) release ツリー増分上書きへ切替の可否をユーザー判断（env OFF inert 保証＋manifest 記録前提）。
- **D2（E1 KI-42 rec page trace）**: 現状 = **sampling-only（推奨・既定）採用済**（onset＋側特定・sampling-first）。次手順: 「who」trace が要れば window 配線（runGapTest path 7858/7911→localplay 配線・実装工数）後短窓実行。
- **D3（周期 full snapshot 間隔 N）**: 現状 = **未決定**（semantic state 実装 parameter）。次手順: 実装判断へ引き継ぎ（N=10 周期checksum 設計・`decisions/2026-12-16-periodic-checksum-n10-design.md` とは別 parameter・混同しない）。

## 5. 現状（2026-12-18 時点・本 runbook 作成時の検証結果）

- **.114**: 05:49 JST precheck PASS 時点で design offsets verify 実行済（E1-E4 全 offset readable=True・extended audit field 含む .104 で再検証）→ 06:01 JST precheck **FAIL**（recording-active）→ **.114 再実行は延期**（precheck PASS 時に再実施・dump は byte-identical 確認済のため .104 結果は transitive に有効）。
- **.104 offline 検証（完了・read-only）**: `design_offsets_verify_104.py`（docs/ai/tmp）全 offset readable=True（E1-E4＋audit field: TIMER=68/HP1=192/HP2=192@7000・slot +0x7c=0xFFFFFFFF/+0x130=1338・mapping:788 整合）。`semantic_state_offline_verify.py` 再実行 = mapping:630 と整合（grounded/Y OK・action/health 変化点一致・漏れ検出連言再現: 確定 field 外 bit flip → semhash 不変 ∧ fullcrc 変化）。**timer monotonic VIOLATION flag は既知の battle 開始 init（0→68@f7000・mapping:630「scenario 正常・field 定義違反でない」裁定済）**。
- **実施状況**: §1（E1-E4）は**実施済**（2026-12-18・.104 ninja dev・判定 E1 PRE-RUN／E2 SUCCESS／E3 SUCCESS 部分／E4 SUCCESS・ゲート DETERMINISTIC・per-frame cerr バッファ化修正・冒頭 Status 参照）。§2（性能 probe P2/P1/P3）は**2026-12-18 承認**（ユーザー決定 §2.0a: 主線確定 P2→P1→P3・評価基準 online step ms/F＋ノートPC級 60fps・~8.0ms/F・dispatch+idle ~4.8ms 前提を semantic 既定構成で再確認・自律進行・build .114 優先／run .104 only・計装 env ゲート＋決定論ゲート既定挙動不変）。