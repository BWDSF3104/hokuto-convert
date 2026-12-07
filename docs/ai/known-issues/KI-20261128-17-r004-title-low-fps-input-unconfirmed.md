# KI-20261128-17: R004 タイトル画面表示後の低FPSと入力受領未確認

## 状態

Open

## 観測

- ユーザーが `r004_gen_diag28_run70` の実行画面を目視で確認し、タイトル画面までは動いていたと報告した。
- ただし FPS は非常に低いと報告した。
- run70 集計: `scratch\r004_gen_diag28_run70_summary.txt`。`max_tick=63120`, `dma=5882`, `gif=5882`, `dispfb1=0x80000001400`, `display1=0x1dd9ff0182427c`, `activeThreads=4`。
- run70 では `STATUS_STACK_OVERFLOW` は再現しなかった。missing target は `pc=0x287010`, `branch_pc=0x197474`, `ra=0x28182c`。
- ログに `[padread]` は出ていない。これは `scePadRead` 側の診断ログであり、現在観測されている `0x29a3c8` / `0x29a4a0` / `0x29a570` は libpad2 相当の stub 入口だが、これらは asset completion wrapper 誤分類候補でもある。
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\Stubs\Pad.cpp` の `[padread]` は `scePadRead` 側でのみ出力し、しかも Start 相当が検出されたときだけである。`scePad2Read` には対応ログがない。したがって run70 に `[padread]` がないことは libpad2 入力が走っていない証拠にはならない。
- 現行 scratch generated では `sub_0029A570` / `sub_0029A3C8` / `sub_0029A4A0` がそれぞれ `ps2_stubs::scePad2GetState` / `scePad2Read` / `scePad2GetButtonProfile` へ直結されている。run70 の dispatch watch には `0x29a570 -> 0x29a3c8 -> 0x29a4a0` 遷移が多数あるが、`scePad2CreateSocket` は観測していない。socket が開かなければ `scePad2Read` は 0 を返す可能性が高い。
- 一方 `scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp` の `sub_0029A3C8` は `0x334` 要素 table を参照し、`func_29A808` / `func_29A860` を呼ぶ本来 code を持つ。`0x29a808`, `0x29a860`, `0x29a8c8`, `0x299570` は register 済み。この wrapper が pad2 stub へ誤分類されていることは、request completion 経路 bypass、低FPS、入力 polling 欠如の候補として残す。
- `docs\ai\tmp\r004_replace_asset_wrapper_stubs.py` の dry-run 再確認: `sub_0029A3C8_0x29a3c8` を 290 行、`sub_0029A4A0_0x29a4a0` を 282 行、`sub_0029A570_0x29a570` を 412 行の skip 版へ置換可能。run72 候補としては、dynamic entry 変更を加えずこの 3 関数の置換だけで差を出す単一原因実験が望ましい。
- skip 版 `sub_0029A570` を詳しく追跡: `0x334` stride の table search、state byte 保存、mask OR/AND、`func_29A070`, `func_29A790`, `func_29A808`, `func_29A860`, `func_29A8C8`, `func_29A930` 呼びを含む。`func_29A070` は global `0x360A40` / `0x360280` request table を更新し `func_106830` を呼ぶ。`func_29A790` は `0x360A48` 付近の 0x334-byte entry state を初期化する。したがって現行 `scePad2GetState` stub 接続は入力 API 直接呼びではなく、request/table completion helper の誤分類である可能性が強い。
- 置換実験の静的リスクは低い: skip 版 `sub_0029A3C8`, `sub_0029A4A0`, `sub_0029A570` の dispatch targets 計 14 unique target はすべて register 済み（`scratch\r004_skip_asset_wrapper_targets.txt`）。
- 低FPS定量化のため run71 runner 起動時に `PS2X_PERF_LOG=1` を追加予定。runtime 側は host frame と `guest_vps` を `[perf]` で 5 秒ごとに出力する。
- `sub_002988D0` 現行 generated を追跡: `0x298940` で `func_29A570` を呼び、返り値を request object `+0x38` に保存して `1` と比較する。現行 stub `scePad2GetState` は pad2 socket が開いていなければ `0` を返す。run70 ログに `scePad2CreateSocket` 相当の痕跡がないため、この比較は socket 未開放による `0` 側の分岐へ進んでいる可能性が高い。
- `sub_0029A6B0` は guest dispatch target 0 件の bitfield 参照 helper で、`sub_002988D0` の 32 件 loop から繰り返し呼ばれている。trace の `0x29a6b0` 大量出現は未登録 child ではなく、request object scan loop 正常 part の可能性がある。
- run71 で `PS2X_PERF_LOG=1` を有効化し、低 FPS を定量化した。初期タイトル表示直後は `53 VPS` から `17`, `6.8-8.7 VPS` へ低下し、`audio_rate` も `42k -> 13k -> 5k` 前後へ落ちた。ただし `run71_gsstats` では同一 exe で後の安定区間 `guest_vps=60.0`, `host_fps=59.8`, `audio_rate≈48k`, `underruns=0` まで回復した。低 FPS は永続状態ではなく初期化・loading 区間の症状として記録する。
- `run71_gsstats` の missing target は `pc=0x286a90`, `branch_pc=0x2818bc`, `ra=0x28190c`。`0x286a90` は `sub_00286A80` 内 block 入口で dynamic entry 候補 slot `400034`。実行自体は title 安定区間で 60VPS を維持したため、この missing target は初期化後経路の一部停止または別 thread の stale context として扱う。
- GS stats では load 中に `Mpx/s 9-18`, `alone` time `25-94%`, `tracked batches/s=0`, `idle=0` となる区間がある。低 FPS の主要候補として GS CPU backend 保守 batch 化を置いたが、logging overhead と request loop 負荷を分離していない。
- 恒久調査記録: `docs/ai/reference/ps2-performance-baseline.md`。
- 監視効率化実験の失敗: run81 で `monitor_r004_runner.py` + sidecar status file + metrics log を使った監視は「スタックしている」と判断した。原因断定は保留だが、追加 sidecar 監視は恒久 rule の `background_build.ps1 start` + `<slug>.watch.json` 通知より不安定だった。run82 から正常監視方式へ復帰する。
- run82 正常監視での進行: `r004_gen_diag40_run82_1433e0` は `max_tick=22080` まで `[run:tick]` 進行し、`0x1433e0` 登録後も scheduler missing target が `0x23cbb0` へ移動した。blackFrames は title区間で `black_frames=0` として現れたが、tick7921付近で black flash が観測。demo transition 付近の black/request-state 原因は run83 で追跡する。
- **メイン側 Ninja 系統での再確認（2026-12-03・`scratch/main_baseline_run_1.log`・正典 env 5 変数・vblank 30700 終端）**: `padman` / `xpadman` / `libpad` を示すログ行は **0 件**、`[padread]` も **0 件**。review 系統と同じく、pad driver の load と pad API 呼びの痕跡が取れていない。入力受け付けの確認は driver load 側の観測（IRX load 通知）と pad API の low-volume log 追加が前提。
- **GS 書換カウンターの捕捉漏れ（2026-12-03・`scratch/r013_stall_dump_main_fullenv/meta.txt`）**: 終端ダンプの meta は `gs_write=0 vif_write=0` だが、同一ダンプの `frame.png`（531,047 bytes・640x512）は実際の対戦画面（GUARD/BOOST・AURA バー・タイマー 73）を映している。→ host 提示に至る GS 書換がカウンターに載っていない。低 FPS 解析で `gs_write` / `vif_write` だけを根拠にしないこと。実測の手順側記載: `docs/ai/reference/r004-jump-in-gap-loop.md` §対象領域の事実。

## 暫定解釈

- タイトル画面は到達済み。低 FPS は run71_gsstats で初期化/loading 区間は顕著だが、後の title 安定区間で 60VPS/60host へ回復した。したがって症状は「初期化中の heavy path」または「特定 request/asset phase の低速度」として扱う。永続的に 60fps が出ないとは断定しない。
- 入力 plumbing 詳細: 実際には `PSPadBackend::readState()` が返すため、port が open なら `ps2_pad.cpp` の mapping が優先される。gamepad 接続時は gamepad、無いときは WASD/矢印、X/C/Z/V、Q/E、Shift、Enter、Tab を読む。`Pad.cpp::applyKeyboardState()` fallback は通常使われない。詳細: `scratch\r004_input_acceptance_investigation.txt`。
- 現行 title boot ログでは `sio2man`, `dbcman`, `sio2d` は load 済みだが `padman` / `xpadman` load は未観測。`scePad2*` API への guest 呼び出しも run78 初期では未観測。
- debug panel PAD tab は libpad `scePadRead` の readLogCount / lastButtons / lastData を見る。libpad2 socket state / read events は現状 panel に出ないため、libpad2 入力確認には low-volume log が必要。
- ただし本タイトルが実際にどの pad API 経路を使うか、現在 scratch generated の pad2 wrapper 誤分類が入力経路を正当に再現しているかは未確認。したがって「画面側で入力を受け付けているか」は logs からは確定できない。

## 次の検証候補

1. run72 候補: `0x286a90` dynamic entry 追加。根拠: `run71_gsstats` の missing target が `0x286a90`。まず初期化後経路の停止点を進める。
2. diagnostic-off control run: `PS2X_ENABLE_AGRESSIVE_LOGS=OFF` 相当の比較ビルド、または watch-call を減らした run を作り、logging overhead と GS 実処理を切り分ける。実装変更ではなく診断実験として扱う。
3. GS hazard counters: `DrawAlone` の理由を `frame/depth overlap`, `texture read`, `selfAlias`, `Z disabled` などで分類し、`ZBUF` packet value を確認する。低 FPS 直接原因を断定する前に測る。
4. asset / request wrapper 置換実験: dynamic entry 変更なしで `sub_0029A3C8` / `sub_0029A4A0` / `sub_0029A570` の skip 版置換を単一原因 run で比較する。
5. 入力診断: `scePad2CreateSocket` / `scePad2Read` / `scePad2GetState` 呼び出しと戻り値の low-volume log、または pad override で socket 経由入力確認する。

## 実施（2026-12-03・ユーザー回答「両方」で単点変更を実装）

- 実装 1（キーボード強制）: `scratch/vendor/PS2Recomp/ps2xRuntime/include/ps2_log.h` に `pad_force_keyboard_enabled()`（env `PS2X_PAD_FORCE_KEYBOARD`）を追加し、`scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_pad.cpp` の `readState` で `useGamepad = IsGamepadAvailable(kGamepad);` の直後に `if (ps2_log::pad_force_keyboard_enabled()) useGamepad = false;` を插入。env 未設定時は従来挙動のまま（既定無効）。
- 実装 2（入力観測 log）: 同じく `pad_read_diag_enabled()`（env `PS2X_PAD_READ_DIAG`）で `readState` 末尾に low volume 出力。条件は「bit mask が変化」または「256 回に 1 回」で、形式 `[padread] calls=<dec> btns=0x<hex> useGamepad=0|1`。`std::cerr` 使用は `ps2_runtime.cpp` の `[r010:*]` 系と同じ慣習。
- 検証状態: link 完了（`main_apply1e3050_pad_build_1` 12分13秒・exit:0・exe 56,747,520 bytes @09:28:27）。実行 run `main_pad_diag_run_1` は `exit:0`・elapsed 5分52秒・`[r013:capture] reason=target-vblank vblank=8109 elapsed_s=351.426`・終端 `Game thread returned. PC=0x297d98 RA=0x293bd8`・heap summary `allocFailCount=0`。ただし `scratch/main_pad_diag_run_1.log` に `padread` / `pad` / `padman` / `xpadman` / `libpad` / `scePad2` のいずれも **0 件**。→ env ゲートと obj 実装自体は通っているが、この target 8109 区間では `PSPadBackend::readState()` が呼ばれた痕跡が確認できない。poll 未確認は解消せず。
- 関連観測（変更前の事実）: メイン baseline ログに `padman` / `xpadman` / `libpad` / `scePad2` / `[padread]` 観測 0 件（`sio2man` / `dbcman` / `sio2d` は各 1 件）。

## その23 項目7 判断表（2026-12-03）

- ユーザー判断用提案を `docs/ai/decisions/2026-12-03-input7-user-judgment-table.md` に作成した。
- 推奨は「Fixer SIO2 / DualShock 2 スタックを本命候補に置くが、full 実装の前に IOP SIO2 observability gate を単点診断で承認する」こと。実験や実装はまだ実施していない。
- 現行 main run15 / run16 の起動部でも `sio2man` / `dbcman` / `sio2d` load 後は `padman` / `xpadman` / `libpad` / `scePad2` / `[padread]` が 0 件のまま。

## その24 IOP SIO2 observability gate 実装投入（2026-12-03）

- ユーザー承認後、`scratch/vendor_fps` 実験系統のみで `PS2X_INPUT_DIAG=1` ゲートを追加した。main dispatch tree には未反映。
- remote profile `fps-dev-noltcg-ninja-input-diag` を追加し、job `fps_input_diag_gate_1` を detached 投入。build milestone `fps_input_diag_gate_1_build` は `exit:0` / elapsed 1分50秒、run 継続中。
- partial log evidence: SIO2 command write / command start / mode=0x01 command=0x42 pad poll / IRQ17 queue は観測。ch11/ch12 DMA、`padman` / `xpadman` module load、`scePadPortOpen`、`scePad2CreateSocket` は run 進行中に 0 件。
- 詳細: `docs/ai/decisions/2026-12-03-input7-user-judgment-table.md` §その25。terminal 後に observability gate の正式判定を行う。

## その25 IOP SIO2 observability gate 正式判定（2026-12-03）

- `fps_input_diag_gate_1` は 30分 timeout 時に remote runner の file lock で `runner-error` になったが、run.log は 30分分コピー済み。game crash ではない。
- vblank 44900 まで:
  - SIO2 command write / command start / pad poll `mode=0x01 command=0x42` / ctrl start / IRQ17 queue は観測。
  - SIO2 DMA ch11/ch12、`padman` / `xpadman` load、`scePadPortOpen`、`scePad2CreateSocket`、`padread` は未観測。
- 判定: observability gate の初期条件は command / IRQ17 観測で成立。Fixer SIO2 full stack へ行く前に B1/B2 の単一原因実験を優先する。B2 log gate は完了、次は B1 相当の wrapper / candidate 単点実験。
- 詳細: `docs/ai/decisions/2026-12-03-input7-user-judgment-table.md` §その26。

## その27 自動キー入力シナリオ準備（2026-12-03）

- タイトル放置以外の調査への段階拡張設計を作成した。正典: `docs/ai/decisions/2026-12-03-crash-auto-input-scenario-stages.md`。
- Stage 0「入力受領確認」を通さない限り Stage 1 以降は起動しない。Stage 0 は `PS2X_PAD_READ_DIAG` の `[padread] btns` 変化だけでなく、タイトル→menu相当の画面遷移と state hash first diff の説明を要求する。
- Stage 1 以降では vblank 固定 scenario provider を検討するが、それは本来 IOP / padman / scePad2 経路の再現証明ではなく、game が pad state を消費するかの確認として扱う。
- Fixer SIO2 / DualShock 2 full stack 移植は引き続き判断待ち。

## その28 タイトル画面入力経路の同定（2026-12-05）

- **同定**: タイトル画面の pad 入力経路は **SIO2 ハードレベル 0x42 ポーリング → IOP 側 `IopDualShock2::transfer`（`case 0x42`・`ps2xIOP/src/emulator/core/iop_sio2.cpp:414/434`）**。このクラスは **resting／no-input スタブ** — `pollData()`（422-430）はボタン `{0xFF,0xFF}`（active-low で全離し）+ アナログ `{0x7F×4}`（センター）+ 圧力 0 をハードコード返却し、状態メンバを一切読まない。クラスメンバはモードフラグのみ（`iop_sio2.h:53-67`）で**ボタン状態メンバ・セッタ・ホスト入力への接続 none**。`iop_sio2.h:51-52` のコメントが「Real input reaches the game through the EE-side pad library」と明示 — IopDualShock2 は IOP ドライバ（sio2d）のバス存在判定用であり、入力搬送用ではない。
- **`PSPadBackend::readState` はこの経路上にない**: readState（`ps2_pad.cpp:255`・HID/keyboard/scenario 読込）の呼び出し元は `readPadPortData`（`Pad.cpp:340`）のみ、readPadPortData の呼び出し元は `scePadRead`（`Pad.cpp:691`）/ `scePad2Read`（`Pad.cpp:979`）のみで、両方とも port open（`scePadPortOpen`）/ libpad2 socket open（`scePad2CreateSocket`）を要求 — いずれの観測点も 0 呼び → readState は到達しない。HID バックエンド（`ps2_hid_pad_backend.cpp`）は readState に供給されるが、readState は非アクティブな EE 側 libpad 経路上にある。
- **入力受領未確認の説明**: ゲームはタイトル画面で pad をポーリングする（SIO2 0x42 観測）が、応答する唯一の経路（IopDualShock2）が常に「入力なし」を返し、ゲームはボタン押しを一度も見ない → タイトルは待ち（遷移しない）。本物の入力経路（EE 側 libpad → readState → HID）はゲームが呼んでいない。従来の「libpad/padman 初期化未開始」（観測点全 0）は libpad API 経路未使用を示すのみで、guest の pad 読み取り不在を証明しない — タイトル画面は到達済み + ユーザー目視確認済み（本 KI・run70）。
- **絞り込み後の未解決**: ゲームのタイトル入力は EE 側 libpad（scePad*・非呼び出し。本 KI の sub_0029A570/A3C8/A4A0 が scePad2* へ誤分類／実際は request/table completion helper 仮説は有効）を経る予定か、それとも SIO2 0x42 ポーリングこそが入力経路か（後者なら IopDualShock2 を本物入力へ接続要）。また観測された SIO2 0x42 ポーリングはゲームの入力読み取りか sio2d のバス存在判定かも未確定。
- **切り出し案（判断待ち — 不実施）**: 案A（IopDualShock2 の 0x42 応答を readState/HID へ接続 — IOP↔Runtime ブリッジ + ボタン状態メンバ要・コンポーネント境界越え）、案B（libpad dispatch 調査: scePad* 0 呼びの理由 / sub_0029A570 等の誤分類 / padman load 失敗）、案C（IopDualShock2 0x42 と libpad dispatch 入口に low-volume 観測点追加して A/B 切り分け）。詳細・記録: `docs/ai/tasks/2026-12-04-input-line-controller-114.md`「入力線前提の訂正」エントリ（2026-12-05 19:2x）。

## その29 案C 検証: 同定裏付け — SIO2 0x42 → IopDualShock2 着地・libpad 非呼び出し（2026-12-05）

- 案C 検証 run `input_planc_title_1`（.114 remote・target 12430・PS2X_INPUT_DIAG=1・clean 完了）回収: **[input-diag:ds2_poll] 32 件（slot cap・`cmd=0x42 mode=0x41`）** → SIO2 0x42 ポーリングが `IopDualShock2::transfer case 0x42` に着地 — **その28 の同定裏付け**。
- **[input-diag:pad2_get_state] / [input-diag:pad2_button_profile] 0 件**・既存 pad 観測点全 0 件 → libpad dispatch／readState 非呼び出しと整合。sio2 内訳（ctrl_start 32／command_start 64／process 64／cmd_write 32／irq_queue 32）は Stage 0 baseline と同一・descriptor 0x140540（port 0）／0x140541（port 1）・command 0x42・ctrl 0x3bc/0x3bd が同定と完全一致。state-hash は Stage 0 baseline_12430_1 と common vblank 100..12400 **DETERMINISTIC**（観測点非干与）。
- その28 の残論点「0x42 ポーリングはゲームの入力読み取りか sio2d のバス存在判定か」は案A 検証 run（実ボタン接続 → タイトル反応）で確定する。→ **案A へ進行**（承認済み: 0x42 応答を readState/HID へ接続・範囲は 0x42 応答接続＋ボタン状態保持に限定）。
- 詳細: `docs/ai/tasks/2026-12-04-input-line-controller-114.md` 案C 回収エントリ（2026-12-05 20:0x）。

## その30 案A 検証無反応: 真因＝タイミング（押下がタイトル前）＋バイト順は実測で確定（2026-12-05）

- 案A 検証 run `input_plana_verify_1`（scenario 押下 vblank 500-5900・target 12430）: bridge 配線＋ボタン 0x42 応答到達確認（ds2_poll `host=1`・`buttons=0xf7ff`・padread `source=scenario`）— しかし **guest state は無入力 baseline と完全一致（DETERMINISTIC 100..12400・fields_first_diff={}）→ ゲーム無反応（タイトル遷移なし）**。
- **真因（タイミング）**: scenario 押下が vblank 500-5900 で**タイトル到達（≈12400）より前**、かつ run が 12430 終端 → 押下がタイトル到達後に当たらず無反応。タイミングで説明可能（バイト順である必要はない）。
- **バイト順原典確認（参照のみ・実測を却下する根拠にしない）**: psx-spx（problemkaputt）DualShock2 レスポンスレイアウト「4th byte = **LSB** of digital buttons / 5th byte = **MSB**」→ ワイヤ形式は下位バイト先（lower-first）; 現状コード（`scratch/vendor_fps/PS2Recomp/ps2xIOP/src/emulator/core/iop_sio2.cpp:445-446`・`{buttons & 0xFF, buttons >> 8}`）はこれと整合（BlueRetro/Hackaday 実機例も同意）。ただし原典は実機コントローラとのワイヤ形式規定であり、本件で 0x42 応答を消費する側（ゲーム側デコード）の期待とは参照点が異なるため、**バイト順の正否は 2 本の実測で確定**する（ユーザー指示 2026-12-05）。
- **再検証（scenario タイミング修正のみ・バイト順は現行維持）**: profile `fps-dev-noltcg-ninja-input-reverify-base-30000`（無入力・target 30000・dump r042）＋ `fps-dev-noltcg-ninja-input-reverify-30000`（scenario 押下 12500-19000・target 30000 < fps 側早期停止 ≈46850・dump r043）。ジョブ `input_reverify_base_1` / `input_reverify_1`（.114 remote）。比較: state-hash common 100..30000、押下窓（≥12500）以降の乖離 = ゲーム反応。
- **判定分岐**: 反応 → バイト順現行（lower-first）で確定 → Mode B 実機テストへ。無反応 → バイト順 swap（`{buttons>>8, buttons&0xFF}`）＋同 scenario で再検証（run2）→ 反応あれば swap 側を正として確定し Mode B へ; swap でも無反応なら結果記録して判断待ちで停止。
- **run1 結果（2026-12-05 21:3x）**: verify-30000（lower-first・押下 ≥12500・target 30000）vs base-30000 common 100..30000 **DETERMINISTIC（無反応）** — 押下はタイトル後に当たったがゲーム状態は無入力と完全一致。→ **run2（swap upper-first・同 scenario・`input_reverify_2`）投入**; 乖離なら swap 側を正として Mode B へ、swap でも無反応なら記録して判断待ち。
- **run2 結果（2026-12-05 21:3x）**: swap（upper-first）＋同 scenario も**無反応**（base vs run2 common 100..30000 DETERMINISTIC・押下は当たった）→ **バイト順は原因でない（実測で正否確定不能・両方無反応）**。ブリッジはプロトコル準拠 lower-first（実機 DS2 ワイヤ形式）へ revert。判断待ち: 入力経路（0x42 が sio2d バス存在判定の可能性・本物の入力経路は別）／押下窓のゲーム状態（demo/attract に入っている可能性）／タイトルが別ボタン/シーケンス要求。
- **診断 run＋(b) 結果（2026-12-05 21:4x）**: 12 ボタン（CIRCLE 含む）ずらし押下 run も**無反応**（base vs multi common 100..20000 DETERMINISTIC・押下は当たった）。frame 判定（local read・vision）: vblank 16000 = 星空＋縦書き intro、20000／30000 = ストーリー切り絵 → **押下窓は intro/切り絵自動再生でタイトル入力待ちでない**; 壁（~46850）より手の届く範囲にタイトル入力待ち画面を特定できず → (b)「窓を直して再 run」前提不成立。next: (a) 経路同定（0x42 発行元・EE 側消費・ゲーム入力読み取りか sio2d バス存在判定か）。
- **(ii) 調査結果（2026-12-05 21:5x）**: libpad/padman 未呼び出しは誤分類での乗っ取れではなく**到達範囲（fps 側壁 ~46850 まで）でゲストが入力読み取りを開始していない**ため（boot/intro/切り絵自動再生; タイトル入力待机上位ではない）。sub_0029A3C8/A4A0/A570 は現行 vendor で request-wrapper（正）; scePad2 routing は analyzer_jump_tables 生成パス誤分類（KI-20261126-12・現行 vendor に不存在）。入力読み取り（libpad）はタイトル/メニュー以降・壁の先可能性 → 手当て = fps 側での進行が選択肢; 登録等は実施せず判断待ち。
- 詳細: `docs/ai/tasks/2026-12-04-input-line-controller-114.md` エントリ 2026-12-05 21:19 / 21:3x / 21:4x / 21:5x JST。

## その31 連打 run 無反応＋(b) libpad 未呼び出しの理由 調査（2026-12-05）

- **連打 run（input_mash_1）結果 — 反応なし**: 方法変更（窓推測廃止・全域連打）で vblank 100〜60000 に CIRCLE/START 交互押し続け（period 300・400 entries）。baseline（cycle1 input_prog_1 / r046）vs 連打（r047）common 100..60000（600 sample）**DETERMINISTIC・fields_first_diff={}** → **全域で state 乖離ゼロ = 反応なし**。押下は runtime に届いている（`[input-scenario] status=change`・`[input-diag:ds2_poll] host=1 buttons=0xf7ff`）がゲーム state 不変。
- **(b) 調査（静的・libpad が呼ばれない理由）**:
  - runtime `Pad.cpp` の scePad* スタブは `ps2_call_list.h:490-491` で **import として正しく配線済み**（観測点は間違った関数ではない）が、generated コードに scePad 参照ゼロ・`[input-diag:pad_init]` 等全 0 → **ゲストの pad 初期化コードが到達範囲（boot→タイトル 60000）で実行されていない**（stub 未到達）。
  - scePad2* 入口の同定（sub_0029A3C8/A4A0/A570）は誤りで、現行 generated（`part_014.cpp:89990-89992`）は request-table wrapper（KI-20261126-12）→「違う関数を見ていた」は scePad2* 側のみ。
  - IOP IRX ロード一覧に **padman 無し**（sio2man/dbcman/sio2d/libsd/sdrdrv/cdvdstm/mcman/mcserv のみ）。run.log で **guest の SIF RPC 呼び出しゼロ**（sceSifBindRpc/sceSifCallRpc 等 0 件）→ ゲームは padman/sio2 へ RPC bind しない。唯一の pad 活動 = IOP 側 sio2 0x42 ポーリング（sio2d `IopDualShock2`・no-input・バス/レベル2）でゲームの入力読み取りでない。
- **分岐（静的で決着せず → 観測点提案・判断待ち）**: (1) target 延長 run（60000 先・例 120000）で input-onset（scePadInit 発火 / SIF bind padman / padman IRX ロード）検出。(2) SIF RPC stub（sceSifBindRpc/sceSifCallRpc）への module-name ロギング観測点追加。(3) Ghidra でタイトルループ特定＋参照状態/書き手の静的追跡。(4) scePadInit の import アドレス同定＋呼出元 guest コードの call graph。
- 詳細: `docs/ai/tasks/2026-12-04-input-line-controller-114.md` エントリ 2026-12-05 22:3x / 22:4x JST。

## その32 (4)+(3) 静的追跡: ロード済みイメージに pad import 参照皆無・タイトルループ未決着（2026-12-05）

- **(4)**: runtime pad スタブは SYSCALL リスト経由・generated ラッパー経由でのみ到達だが **generated（part_000..016）に scePad 参照ゼロ → ラッパー不在 → メインイメージは pad スタブへ dispatch しない**（観測点は構造的 dead）。ELF strip 済み・単一セグメント・pad 名文字列なし → import アドレス同定不可・overlay セクションなし。IOP **padman 未ロード**・guest SIF RPC ゼロ → padman RPC しない。唯一 pad 活動 = IOP sio2 0x42（no-input）。→ **ロード済みイメージ内 pad import 参照皆無**。未ロードセグメント候補 = `modules/module.pak`／`data/hk_b.bin`（EE overlay の可能性・未確認・runtime に overlay ロード痕跡なし）。
- **(3)**: タイトルループは静的未決着（ELF strip・ターゲット LOOP アドレス未取得）。Ghidra headless（`analyzeHeadless.cmd`＋`R010Report.java`）で対象アドレス指定が必要。
- **分岐（静的で決着せず → 観測点提案・判断待ち）**: (1) SIF RPC module-name ロギング。(2) target 延長 run（60000 先）で input-onset（SIF bind／padman ロード／PC 変化）検出。(3) module.pak／data 側 EE overlay の有無＋ロード処理確認。(4) タイトルループ PC 観測＋Ghidra 静的追跡。
- 詳細: task file エントリ 2026-12-05 22:5x JST。

## その33 (3) overlay 閉じ＋(4) タイトルループは入力供給側をロード済みイメージに持たない（2026-12-05）

- **(3) 枝閉じ**: `module.pak`=ELF・IOP モジュールコンテナ（sio2man/dbcman/sdrdrv/mcserv 等・padman/sc ePad なし）、`ioprp310.img`=IOP rom0（padman なし）、`hk_i.idx`/`hk_b.bin`=データアーカイブ。**EE overlay・pad コード不在**。runtime は IOP ロードを SifLoadModule/sceSifLoadModule で実装済み。→ 入力コードを含む未ロード EE overlay は不存在。
- **(4)**: r046 tick_ring（既存 PC-per-tick）タイトル期 hot PC={0x297d98,0x286488,0x292040,0x1cd0b0}＋境界 syscall 0x1027a8。hot PC は guest グローバル読取（0x286488=`lw -0x7A3C($gp)`=0x2FC634・0x292040=`lw -0x7960($gp)`=0x2FC710）。gp-0x7960 はシーン関数帯の共有 state/flag で入力バッファでない。**入力/パッド側からの書き手はロード済みイメージに不存在** → (3) と統合: 入力機構自体がロード済みイメージに無い。
- **分岐（判断待ち）**: (1) gp-0x7960/0x7A3C タイトル期書き手観測（memory watch）、(2) target 延長で input-onset 検出、(3) 入力コード所在の確定（Ghidra pad 風デコード探索／供給イメージ再洗）。
- 詳細: task file エントリ 2026-12-05 23:0x JST。

## その34 PCSX2 差分調査: 起動成功だが IOP/padman ログ headless 収集不可（2026-12-05）

- PCSX2 1.4.0＋BIOS SCPH-70000 JAP v12＋ISO HOKUTONOKEN.ISO で起動成功（frame 4530・59.88fps）。だが **stdout/既定ログファイルに IOP モジュールロード情報なし** → padman ロードタイミング／module.pak・data 読み込み／タイトル期 pad・sio2 ログを headless で収集不可。内部ログ有効化（GUI/ini）は時限に従い不実施・プロセス停止済み。→ PCSX2 との差分は本試行では未取得。
- (3)(4) の機構確定（入力機構がロード済みイメージに不在）を先に確定済み。
- 詳細: task file エントリ 2026-12-05 23:1x JST。

## その35 PCSX2 2.8.2 差分: padman 不在は PCSX2 と共通・runtime 欠落部品は IOP/module 側に無い（2026-12-05）

- PCSX2 2.8.2（Qt・メモリーカード差し替え後・タイトル期ログ）: IOP = rom0 base＋ディスク sio2man/dbcman/sio2d のみ・「Initializing SIO2」あり・**padman 無し**。module.pak/hk_b/FARC/PALH 読み込みログなし。タイトル期は `[PAD]` コントローラポーリング出力あり・SIF RPC トレースなし・EE 側 scePad/sceSif 初期化ログなし。
- 突き合わせ: **padman 不在・module.pak/data 非ロード・SIF RPC ゼロ・EE libpad 初期化ゼロは PCSX2 と本 runtime で共通** → runtime が PCSX2 に対して欠く IOP/module 部品は無い。pad は sio2/DS2 レベルでしか動かず、PCSX2 は実コントローラを DS2 応答へ供給。
- 残差分: ゲームの 0x42/DS2 応答消費側（PCSX2=実ボタンで反応するはず・runtime=bridge 接続済みだが scenario で無反応）→ 0x42 応答形式/バイト順、または 0x42 がバス存在判定で入力読み取りでない可能性。
- 詳細: task file エントリ 2026-12-05 23:2x JST。
- **手順訂正（2026-12-05 23:3x）**: 現回収は破棄。順序 = 先にパッド割当（DualSense Edge→ポート1・GUI 必須・無割当 run 開始しない）→ ISO を boot から起動し直しログ → 抽出。[Pad1] は Keyboard バインドでゲームパッド未割当だった。
- **run2（パッド割当後・boot から・2026-12-05 23:4x）**: IOP = rom0 base＋ディスク sio2man/dbcman/sio2d/libsd/sdrdrv/cdvdstm/mcman/mcserv（**runtime と同一集合**）・padman 無し・module.pak/data 非ロード・EE libpad 初期化ゼロ・タイトル期は [PAD] ポーリング（port1=実ゲームパッド）のみ → **runtime が PCSX2 に対して欠く IOP/module 部品は無し**。差分は 0x42/DS2 応答消費側（形式/バイト順、または 0x42 がバス存在判定で入力読み取りでない可能性）。
- **バイト比較（2026-12-05 23:5x）**: PCSX2 ログに生バイト無し（IOP.pad トレースでも controller-state のみ・所見）。runtime 0x42 応答=`[id,0x5A,btn_lo,btn_hi(+analog)]`＝DS2 標準と一致 → **形式差分なし**。消費側の分岐点=**ポート割当**（runtime DS2=port0・port1 無し応答 vs PCSX2 コントローラ=port1）。port1 への DS2 応答は単点案・判断待ち。副次分岐=0x42 がバス存在判定のみ可能性。
- **再取得（expanded channels・2026-12-05 23:6x）**: EE.bios/IOP.bios/knownhw 系/EnableVerbose 有効化後の boot run でも**タイトル期 pad 転送生バイトは出力なし**（[PAD] デコードのみ・FW: mem は boot 時 SIO2 初期化レジスタ 0x1f8084xx のみ）→ 生バイト差分は PCSX2 ログから取得不可（evidence 付きで不在確定）。形式=標準一致・消費側=ポート割当のまま。
- **前提の注意＋方法立て直し（2026-12-05 23:7x・「訂正」の言い方は取り消し受領）**: 「FW トレースでポーリング転送バイト取れている」前提**成立しない**（FW 全7行・boot ~2.01s の制御レジスタのみ・FIFO データなし。「取れている」断定は当初から無い）。立て直し: 形式比較=デコード状態＋プロトコル再構成で足りる（両者一致は生バイトなしで成立・既遂）; 消費側=不足のため生バイト代替手段要（自側 sio2 FIFO 観測 / PCSX2 行為的ボタンテスト / 推論）。
- **分岐A（port1 DS2 応答・2026-12-05 23:8x）**: `IopSio2::pad()` ポートガード撤去で port1 にも DS2 応答→連打検証 `input_mash_2`（r048）も baseline r046 と**反応なし**（全範囲 DETERMINISTIC）。ただし ds2_poll `buttons=0xf7ff`・host=1 で**ボタン値は応答に載乗**。発行コマンドは**0x42 のみ**（0x43/0x44 等なし）。→ **詰まりは DS2 応答より下流（EE 側消費）**。0x42 バス存在判定可能性・入力別経路（EE libpad 非呼び出し）可能性。追加実装変更せず判断待ち。
- **前提訂正＋受信バッファ検証（2026-12-05 23:9x）**: ゲームは **boot 直後から入力受付**（メモリーカード確認=boot 直後・PCSX2 で real controller 操作実証）→「onset 後段」前提破棄・option1 中止。受信バッファ検証: 押下窓の IOP 側応答=`[0x41,0x5A,0xFF,0xF7]`＝DS2 標準一致（ずれなし）。**EE 側受信バッファは既存観測で取得不可**（libpad 観測点・SIF RPC とも 0 件=IOP→EE handoff 非発生）。必要観測=IOP→EE pad handoff ロギング（経路不在のため確認のみ）。実ギャップ=**padman/libpad 配送経路の不在**。判断待ち。
- **sio2_reply 観測（mash3・START 連打・2026-12-05 23:59）**: sio2 ハンドオフ実バイト=両ポート `len=5`・`FF 41 5A [lo] [hi]`（START 押下 `FF415AF7FF`）・recv1=0x1100・istat=0。ボタン値は載る。先頭 FF の妥当性与 istat=0（完了割当）は未決。delivery gap（padman/libpad 不在）が block 本命・実装判断点。判断待ち。
- **(1) 先頭 FF 妥当でない（2026-12-06 00:0x）**: PCSX2 `PadDualshock2::SendCommandByte` 応答先頭=0x00（case1=mode・case2=0x5a）。本 runtime 先頭 0xFF=byte0 不一致。単点修正 0xFF→0x00 適用・`input_mash_4`（r051・START 連打）で検証投入。(2) 配送経路は並行継続。
- **mash4 結果（2026-12-06 00:2x）**: byte0=00 化確認（00415AFFFF）だが baseline r046 と**反応なし**（全範囲 DETERMINISTIC）→ byte0 は欠陥でなかった。SIF RPC／DMA 観測込み `input_mash_5`（r052）投入。EE 側 SIF RPC bind/call 宛先・SIF DMA 読み取りの全件観測で EE 読み取り経路を特定へ。
- **mash5 結果＋SIF RPC 観測（2026-12-06 00:3x）**: baseline r046 vs mash5 全範囲 100..60000 **DETERMINISTIC → 反応なし**。SIF RPC 観測（cap あり）で **bind 5 件**（sid `0x80001300`=dbcman・`0x8000131c/e/f`・`0x1010101`）＋**call 32 件（cap）**、全て boot-phase（vblank<100）。`sceSifSendCmd`=0・`sceSifSetDma`=66（IOP module ロード）。→ **「guest SIF RPC ゼロ」（その31/その32・run57 等）は観測点未追加の artifact**と訂正: ゲームは SIF RPC bind/call を実施（dbcman sid 確認・他は未同定）。IOP module は PCSX2 と同一集合（padman 無し）・MC 操作成功（GetInfo free=8192）。**DS2 応答形式は PCSX2 ソース照合で正確と確定**: `[0x00, mode(0x41=DIGITAL), 0x5A, btn_hi, btn_lo]`・本 runtime `[00,41,5A,FF,FF]`/`[00,41,5AF7FF]` 一致。**決定打はログ cap で隠蔽**: `sio2_reply`=64/`ds2_poll`=32/`sif_call_rpc`=32 とも cap・`readState=631`（v18775）で transfer は cap 後 も継続するが **boot 後 RPC/transfer 総数とゲームの pad 読取り有無は判定不能**。未決の決定問=ゲーム EE は boot 後 pad を読んでいるか（RPC 継続＋handled＋recv ボタン）→ 全量観測 `input_mash6_1`（r053・RPC sid/rpcNum/handled/recv ログ＋sio2 cap 撤廃）で判定。判断待ちで停止。

## その37 mash6 全量観測＋PCSX2 SIO2 配送対応表: 欠陥領域＝RPC/ドライバ→ゲーム配送（SIO2 ハードウェア層は PCSX2 一致）（2026-12-06）

- **mash6（r053・RPC sid/rpcNum/handled/recv＋sio2 cap 撤廃・START 連打・target 60000）**: baseline r046 比全範囲 DETERMINISTIC → 反応なし。だが cap 撤廃で実態判明（mash5 の「RPC 32 件 boot のみ」は cap artifact）。
- **RPC 実態**: `sif_call_detail` 800 件・run 全域分散。sid `0x1010101` 796 件（rpcNum 0x7/0xd/0xa/0x11 等・serverPtr=0x1f10200・**handled=1**）＋ dbcman `0x80001300` 8 件。**`sif_call_recv` は 0x1010101 全 796 件ゼロ**（recvSize=20・`0000...`）。bind 5 sid のうち call は 0x80001300/0x1010101 のみ（0x8000131c/e/f は bind のみ call ゼロ）。`sceSifSendCmd`=0。
- **sio2 実態**: `ds2_poll` 2003 件（全域分散・port0/1 交互・**F7FF 532 件**）/ `sio2_reply` 2003（`00415AF7FF` 532・ボタン載る）/ manual mode（dmaBlockSize=0）。
- **配送 gap 確定**: mid-run 窓（200k-320k 行）は sio2 poll のみ・RPC ゼロ → **sio2 poll はゲーム RPC 非起点（IOP ドライブ）**。sio2 はボタンを持つがゲーム RPC 読み取りはゼロ返却 → **pad データが IOP ドライバ（sio2d/sio2man）→ゲーム EE へ未達**。
- **PCSX2↔runtime SIO2 配送対応表（解析のみ）**: **一致**＝レジスタマップ（CmdQueue/dataIn/dataOut/ctrl 0x1f808268/CmdStat/iStat 0x1f808280）・manual mode（`Sio2::Write`/`Read` ≡ `writeData`/`readData`）・DMA（`psxDma11/12`(IopDma.cpp) ≡ `runSio2Dma`/`dmaIn`/`dmaOut` ch11 0x1F801548/ch12 0x1F801558）・完了割当（`Sio2::Interrupt`→iopIntcIrq(17)+iStat|=1 ≡ ctrl start→m_istat|=1→takeInterrupt→queueInterrupt IRQ17）・応答生成（`Sio2::Pad` ≡ `pad`）。**差分（デバイス側・対象外）**: 応答先頭 — PCSX2 `Sio2::Pad`(Sio2.cpp:168) は `0xff` 先頭 push+SendCommandByte 列、runtime `pad()`(iop_sio2.cpp:386) は `0x00` 先頭+pollData（mash3=0xFF/mash4=0x00 とも無反応＝単独 blocker でないが device 側差分として記録）。**runtime 固有**: `IopMemoryCard`・scenario/HID ブリッジ（`IopHost::readPadState`）。
- **欠陥候補（領域絞込・正確未確定）**: 欠陥は SIO2 ハードウェアに無く **RPC/ドライバ→ゲーム pad 配送**。ゲームの pad 読み取り RPC（`0x1010101` または `0x8000131c/e/f`）がゼロ返却。正確欠陥（どの sid が pad サーバか・なぜ recv ゼロか・sio2d の RPC 応答書込み・sio2 poll の IOP 起点）は **IOP 側 RPC 観測**（`IopRpcBridge::handleRpc`(iop_rpc.cpp:293)/`IopSubsystem::handleRpc`(iop_subsystem.cpp:202) に sid・サーバ hit/miss・応答バイト・sio2 相関）を要する。判断待ちで停止。
- 詳細: task file エントリ 2026-12-06 00:5x JST。

## その38 libpad2/libdbc 方向転換調査: 配送ブレーク確認＋scePad2End_0x29a200 lead（曖昧・libpad2 利用未確定）（2026-12-06）

- ユーザー前提差し替え（入力スタック＝libpad2/libdbc・dbcman＝libpad2 中核・配送＝仮想ソケット DMA・0x800000xx＝非入力・PADMAN 不在・RPC 追跡終了）を受け step1〜3 を調査（解析のみ・実装変更なし・新 run なし・観測点変更なし）。
- **step1（IOP モジュール）**: MODULE.PAK 全 11 IRX ロード成功（import 失敗 0）。sio2man(1)/dbcman(2)/sio2d(3)/libsd(6)/sdrdrv(7)/cdvdstm(8)/mcman(10)/mcserv(11)＋名なし id=4(0x23c00)/id=5(0x29300)/id=9(音声・確定)。**ds2u_d/padman 名不在**（id=4/5 帰属未解決）。poll 元＝sio2man(0x11770) 確認（その35/row326 整合・MC ドライバでない）。IOP DS2 は START を正しく応答（`ds2_poll buttons=0xf7ff` 176 件＝低バイト先で実値 0xFFF7・analog=0 digital）。→ ホスト→IOP 正常。
- **step2（EE 入口）**: ゲームは runtime scePad2* HLE を未呼出（`input-diag:pad2_socket_open/read/get_state/button_profile` 全 0・inputDiag 有効 4758 行）。runtime 側は scePad2* HLE 完全実在（Pad.cpp:854-1026）＋ps2_call_list.h 結線＋PSPadBackend::readState 接続済み。**曖昧 lead: `ps2_recompiled_stubs.h:160` が `scePad2End_0x29a200` を宣言**（PS2Recomp がゲーム 0x29a200 を scePad2End と名付・generated code は `label_29a200` dispatch のみ・named call 無し・その32「コード本体 scePad 参照ゼロ」は維持）。0x29a200 は(docs §13C/§13E) 0x29xxxx アセット／RPC wrapper 帯で**誤同定疑惑**。stubs header は scePad2End 単独（CreateSocket/Read/Init 欠）。→ **ゲームの libpad2 利用は未確定**（静的リンクなら runtime HLE ログは燃えないが、コード本体参照ゼロ＋帯矛盾が抵抗証左）。
- **step3（配送レッグ）**: **毎フレーム pad DMA 配送なし**（`sif_set_dma` boot one-shot のみ・dst=0x360980 128B count=1・row328＝アセット／設定でパッド状態でない）。dbcman＝boot 4 RPC のみ（0x1363 version／0x1304 status table・req EE 0x360980／0x1301 socket creation×2 {3,1,0},{3,1,1}）・gameplay 不活発。sid=0x1010101(id=9)＝音声（334 call・全応答ゼロ）。**ブレーク＝IOP→EE 毎フレーム配送不在**（その37 と整合・sio2man は START 生成するが配送先不存在）。
- **方向転換前提との矛盾**: 前提「ds2u_d 含む」vs 実測 ds2u_d/padman 名不在。前提「dbcman＝libpad2 中核・毎フレーム DMA」vs 実測 dbcman boot 4 RPC・毎フレーム DMA 不在・docs §13「0x800013xx＝アセット IO」。前提「scePad2CreateSocket バッファ毎フレーム配送」vs ゲーム scePad2CreateSocket 未呼出。boot socket creation×2（pad か asset か）未確定。
- **次に要る判断（判断待ち）**: 推奨＝的を絞った静的解析（新 run／観測点変更なし）で (1) 0x29a200 の真性（scePad2End 確定／libpad2 静的リンク／誤同定）(2) ゲームのパッド読み取りバッファ所在 (3) IOP 毎フレーム配送の正確停止点（`iop_vblank.cpp:33-37` RegisterVblankHandler コールバック未配送が配送トリガー欠陥か・dbcman socket 状態・DMA chain）(4) id=4/5 帰属（ds2u_d か）。解析のみ実施可。修正規模モジュール規模なら枝ルールどおり設計＋所要提示で停止。代替＝既存結論（入力機構不在・読取箇所未識別）維持で libpad2 仮説を本ゲーム未確定として記録し停止。
- 詳細: task file エントリ 2026-12-06 10:1x JST。

## その39 選項1 静的解析: vblank コールバック仮説反証＋id=4/5＝ds2u ドライバ確定（libpad2 IOP スタック完備）（2026-12-06）

- 選項1（的を絞った静的解析・解析のみ/新run なし）実施。脚本 `docs/ai/tmp/parse_module_pak_imports.py`・`scan_module_strings.py`。
- **#4 確定**: module.pak 文字列走査 → id=4(ELF@0x7dc0)/id=5(ELF@0xa8c0) に **"ds2u"＋"PsIIpdman 31000"＋"digital"**＝**ds2u コントローラドライバ実在**（export 表なしのため従来「名前で不在」は誤認）。import＝dbcman/sio2d/sio2man/vblank(4)/thevent/thbase・**sifman/sifcmd 無し（EE へ直接 DMA/RPC 不能）**。→ **libpad2/libdbc IOP スタック完備（sio2man1+dbcman2+sio2d3+ds2u4/5）＝方向転換前提を強く支持**。
- **#3 vblank 仮説反証**: import テーブル 100 件中、vblank import は sio2d(ordinal5=WaitVblankEnd)/id4(4)/id5(4)/id9(4) のみ・**ordinal8（RegisterVblankHandler）皆無**。→ `iop_vblank.cpp:33-37` case8 未配送は**配送ブレークでない**（登録するモジュール不在）。ds2u の毎フレーム処理は WaitVblankStart スレッドループ（動作済み）。
- **#1**: scePad2End_0x29a200＝PS2Recomp シンボル解決による本物同定（DB に libpad2/scePad2End）だが**孤立マーカー**（CreateSocket/Read/Init 欠・code 本体 call 無し）。誤同定確定ではないので libpad2 線は閉じないが単独支持も弱い。
- **#3 配送ブレーク未確定**: IOP はパッドポーリングする（START 検出 176）が **IOP→EE 配送不在**（毎フレーム DMA 無し・boot one-shot のみ・ゲーム pad RPC 非呼び出し）。ds2u は sifman 無く直接 DMA 不能・dbcman は boot のみ・EE 側 libpad2 読み取り箇所未識別（元 blocker）。正確停止点は ds2u/dbcman 配送経路の逆アセンブル or EE 側読み取り箇所特定でしか確定不能。
- **分岐**: vblank 単点修正枝は不成立（仮説反証）。配送ブレーク未確定・モジュール規模の可能性 → 判断待ちで停止。
- 詳細: task file エントリ 2026-12-06 10:4x JST。

## その40 配送経路逆アセンブル深掘り: ds2u→dbcman pull 構成確定＋停止点＝毎フレーム配送不発火／EE 側 libpad2 読み取り未解決（2026-12-06）

- 選項1 深掘り（解析のみ/新規 run なし/観測点変更なし/実装変更なし）。脚本 `docs/ai/tmp/dump_module_elf.py`（IRX ELF section/symbol ダンプ・base-relative 修正）/ `disasm_ds2u.py`（ds2u .text ディスアセンブル＋import stub 相関）。
- **(a) ds2u 配送機構確定**: IRX 全 symbol-stripped（symtab count=1）。ds2u は sio2d#9 でレジスタ読出→IOP バッファ（0x21C0 構造体/0x1F38-0x1F4C データ/0x2040 状態）。**dbcman#4 で 6 コールバック登録**（device table [0x1BC0,0x1BC8,0x1BD0,0x1BF0,0x1C24,0x1C5C]/handle→0x2220・先頭 2 no-op・残りはディスパッチ 0x1C8C ラッパ）。ディスパッチ 0x1C8C は a0 コマンド bytes デコード→IOP バッファ読出（mode 0x203F 's'/'A'/'y'→0x1F38/40/48 等）。**dbcman#8＝128B 転送**（boot DMA size 一致）。ds2u は sifman/sifcmd 無く EE 直接 DMA 不能→**pull 構成**: EE 要求→dbcman→ds2u コールバック→バッファ読出→返却。
- **(a) 停止点確定**: **毎フレーム IOP→EE パッド配送は gameplay 中に不発火**。boot セットアップ（socket×2/status table→0x360980/128B DMA→0x360980）は完了するが毎フレーム転送が始まらない（pull 非呼び出し＝gameplay pad RPC ゼロ／push 未武装＝毎フレーム DMA/SIF write 無し）。
- **(b) EE 側 libpad2 読み取り未解決（元 blocker）**: DMA ターゲット 0x360980 は生成 EE コードで直接参照されず（grep: 0x136098/0x236098 部分一致＋テーブル index のみ）。libpad2 は孤立マーカー（scePad2End_0x29a200 stub/呼び出し無し）。pad RPC 無し。→ 読み取り箇所未識別。
- **帰属未確定**: IOP 側（毎フレーム配送ライター/スレッド未起動）vs EE 側（libpad2 未要求/未読出）。区別には (b) 解決またはランタイム配送計測が必要。
- **分岐**: 停止点は特定だが修正規模（単点 vs モジュール規模）未確定→判断待ち。options: (i) (b) Ghidra hokuto_ee_input 深掘り（解析のみ・制約内可）(ii) ランタイム IOP 配送計測（vendor 変更＋build＋run 要・別承認必要）(iii) 配送モデル（pull vs push）前提再検討。
- 詳細: task file エントリ 2026-12-06 11:1x JST。

## その41 ランタイム IOP 配送計測: 帰属確定 IOP 側（dbcman 毎フレーム配送サイクル不発火／START×542 取得済みだが DMA/RPC 配送不在）（2026-12-06）

- 選項(iii) 計測 run 完了（input_delivery_attr_1 / .114 relay / 「新規 run なし」制約は計測のみユーザー承認で緩和）。vendor_fps `ps2xIOP/src/emulator/iop_emulator.cpp` に resolve() 成功ログ `[input-diag:iop_resolve]` 追加（PS2X_INPUT_DIAG ゲート・RPC/DMA/sio2 ログも同ゲート）。`-SyncVendorFps` remote ninja build（buildExit=0/runExit=0/exit=0・3m26s）。run.log 74MB（scratch/relay_artifacts/input_delivery_attr_1/）。START のみ連打 200 entries・target 60000。
- **帰属: IOP 側**。IOP は START 含むパッド状態を取得済み（ds2_poll 0xf7ff(START)×542 + 0xffff×1461 / sio2d#9×4000 / sio2man#51/61/62×2000）、ds2u は dbcman#4 に 6 コールバック登録（×2・解決済み）。だが毎フレーム配送は不発火: **毎フレーム DMA 無し**（boot-only one-shot 128B src=0x18778(IOP)→dst=0x360980(EE)、dbcman pc=0x181dc 発行・count=1）、**gameplay 中 pad RPC 無し**（iop_rpc_call=800 = 音声 0x1010101×796 + dbcman 0x80001300 boot×4 のみ・EE は pull しない）。dbcman#6/7/8 は未呼び出し（=0）。
- **除外済み**: resolve 失敗（unhandled_import=0・全 guest import 解決成功＝静的 export/import「矛盾」は runtime 無問題・runtime export 表が static module.pak と異なる）・EE pull あるが dbcman 無応答（pad RPC 皆無）・DMA 発火するが EE 非消費（毎フレーム DMA 無し）。
- **次に要る処理（枝 IOP 側）**: dbcman の毎フレームサイクルが始まらない理由（スレッド未生成／未起動、登録不全、DMA 再武装無し等）を静的追跡。dbcman 逆アセンブル要（id=2・.text pak0x1510 size0x22a0・symbol-stripped・boot DMA 呼び出し元 pc=0x181dc）。既存 IOP 層の単点欠陥を実測で特定できれば単点修正＋START 連打検証まで進行可。モジュール規模なら設計＋所要提示で判断待ち停止。
- 詳細: task file エントリ 2026-12-06 11:5x JST。

## その42 dbcman 静的追跡: 配送＝pull（RPC 駆動）確定・帰属 EE 側へ修正（IOP 側は無傷）（2026-12-06）

- その41 の「IOP 側（dbcman 毎フレームサイクル不発火）」は **push 前提**（毎フレーム DMA が dbcman 責務）だった。dbcman .text 逆アセンブル（disasm_dbcman.py・2216 命令）で配送は **pull（RPC 駆動）** と判明し、帰属を **EE 側**へ修正。
- **配送機構（pull）**: sifcmd#17（RegisterRpcHandler）3 回で sid＋ハンドラ登録: 0x80001300→VA0x1C88（ディスパッチャ・jump table が command code で op 分岐）／**0x8000131c→VA0x1BCC（pad-read・size<0x491 を ds2u callback 0x7d0 経由）**／**0x8000131e→VA0x1B70（pad-read・size<0x91 を 0x7d0 経由）**。op は 0x12f4→0x1698→0xecc(handle,idx)→**jalr ds2u コールバック（idx0-5）**→IOP pad バッファ読出。
- **push ループ不在**: sifman#7（SetDma）は VA0x100 の 1 回のみ（boot DMA・[0x2774] ゲート・command 0x1c28→0x8d0 起動・0x18778→0x360980 128B one-shot）。毎フレーム再武装無し。スレッド 4 本（entry 0x1D94/0x1E2C/0x1EC4）は sifman/sifcmd **init**（配送ループで無し）。vblank import 無し。
- **決定的.cross-ref**: 計測で EE は gameplay 中 **0x8000131c/0x8000131e（pad-read sid）へ RPC ゼロ**（0x80001300 は boot 4 のみ）。→ pull 機構は完全だが **EE が呼ばない**。
- **帰属: EE 側**。IOP 側（ds2u ポーリング＋dbcman ハンドラ＋コールバック＋boot DMA）は無傷。「毎フレーム DMA 無し」は pull では当然。真の停止＝EE（libpad2/ゲーム）が pad-read RPC を発行しない。
- ** dbcman 単点修正ではない**。**(b)（EE 側 libpad2 読み取りパス未解決）に帰着**: scePadRead を誰が呼ぶ/how RPC 0x8000131c/0x8000131e にマップ/0x360980 未参照の理由。次に要る: (b) 解決の Ghidra hokuto_ee_input 深掘り（解析のみ）。単点 vs モジュール規模は (b) 判明後。IOP 側修正不要。
- 詳細: task file エントリ 2026-12-06 12:0x JST。

## その43 (b) 深掘り段階: EE 側 dbcman RPC 経路は「存在する」が pad-read 未発行（前回「経路無し」は sid 検索誤り）（2026-12-06）

- **訂正**: 前回「生成コードに pad 経路無し」は **sid 検索の誤り**（combined 値 0x8000131c を grep。実際は PS2Recomp が sid を lui/ori 即時対で出力し命令コメントに残る）。ori 即時で再 grep: **part_014.cpp `0x299058: ori $a1,0x1300`（sid 0x80001300・jal func_106650）＋ `0x29932c: ori $a1,0x1304`（sid 0x80001304・jal func_106830）**。→ EE 側 libpad2（0x299XXX）は dbcman RPC 経路を持つ＝**経路は存在する**。0x80001300 は boot×4 実行済み、0x80001304 は参照のみ（計測不在）。
- **dedicated pad-read sid 0x8000131c/0x8000131e は EE 非参照**（ori 即時ヒット無し・偶然の語部一致のみ）。IOP dbcman が登録した pad-read エンドポイント を EE は一度も使わない。
- **ELF 連続バイト検索（elf_find_pad_refs.py）inconclusive**: pad-read sid/bufaddr/buf = 0 hit、sid 0x80001300 = 4 hit 全て非整列（巧合）、audio sid 0x1010101 = 17 hit 全て 'AAAA' 文字列領域（巧合）。sid はコード即値（lui/ori）のため連続検索では検出不可。
- **項目3**: 0x29a000-0x29a5xx は孤立でなく再コンパ＋ディスパッチ済み（label_29a200 実 body・0x360A48 読出＋0x2E7108 書込）。input_functions.csv（6984 関数）は read 可だが FUN_ stripped・コールグラフ無し。
- **refined 帰属**: EE libpad2 経路は存在（boot init）が毎フレーム pad-read 未発行＋dedicated sid 非参照。停止＝EE 側毎フレーム pad 読み取り欠如（①ゲーム未呼出/②libpad2 pad-read 欠陥・未生成/③DMA push 想定・one-shot のみ 未確定）。
- **次に要る**: libpad2 領域（0x299XXX-0x29aXXX）マップ＝毎フレーム pad-read 関所＋ゲーム呼出有無。生成コード解析（workspace 内）or Ghidra クロスレファ（MCP 不在・S:\AppS grep 不可・headless 別承認要）。単点 vs モジュール規模は判明後。
- 詳細: task file エントリ 2026-12-06 12:1x JST。

## その44 (i) 生成コード領域解析: EE 側毎フレーム pad-read 経路の不在を確認・単点vsモジュール規模は(i)未決（ELF/Ghidra要・blocker）（2026-12-06）

- **pad-read sid ori grep（決定的）**: 0x8000131c/0x8000131e = ori 命令 **0 hit**（生成コード全域）。dbcman sid ori = 0x299058（0x80001300・boot init・jal func_106650・実行×4）＋0x29932c（0x80001304・jal func_106830・未実行）＋0x2244a4（無関係）のみ。→ **EE は dedicated pad-read sid を一切構成しない**。
- **func_106650/func_106830 = 汎用 RPC ヘルパ**（44 caller・複モジュール）。
- **0x80001304 = sub_00299310**（0x299310-0x299380・sid 0x80001304＋buf 0x360180/0x360280＋func_106830）。**到達可能**（caller: sub_00298fc8 内 0x299224 `jal 0x299310`）だが**計測未実行**→ caller チェーン未到達 or 条件 skip。
- **libpad2 領域 0x298XXX-0x29aXXX = 巨大 dense-dispatch**（100+ blocks）。
- **結論**: 再コンパイル EE コードは boot init（0x80001300 実行）＋buf RPC（0x80001304 到達するが未実行）を持つが**毎フレーム pad-read RPC 経路を持たない**。IOP 登録 pad-read endpoint を EE 非参照。停止＝EE 側毎フレーム pad 読み取り不在。→ **訂正（その46）: pad-read sid は生成コードに実在（0x2990f8/0x299124/0x29a00c・大文字 hex）。本そのの「不在」は大小文字依存 grep の偽陰性。再コンパイル脱落ではなく runtime ゲート（open RPC 分岐）が原因＝その46 参照**。
- **単点 vs モジュール規模: (i) 未決**。元 ELF libpad2 に pad-read 関数が在る（再コンパイル脱落→単点登録修正可）vs 在らない（→モジュール規模）は ELF/Ghidra クロスレファ要＝**blocker**（Ghidra MCP 不在・grep S:\AppS 到達不可・ELF 連続検索 inconclusive）。
- **次に要る**: (a) workspace 内 sub_00299310 caller チェーン追跡（buf RPC 未実行理由・単点 lead 可能性）(b) Ghidra headless/クロスレファ承認（ELF libpad2 pad-read 有無）(c) 別方向。
- 詳細: task file エントリ 2026-12-06 12:2x JST。

## その45 (a) caller チェーン追跡: buf RPC 未実行＝「実行済み init 関数内の条件分岐」（呼び元欠如ではない）。規模は (a) 未決＝(b) Ghidra/ELF 要（判断点）（2026-12-06）

- **チェーン**: sub_00299310（buf RPC 0x80001304）← sub_00298fc8（0x299224 `jal func_299310` 無条件）← 0x298c1c `jal func_298FC8`（part_014:82697）。sub_00298fc8 は caller 持つ（孤立ではない）。
- **sub_00298fc8 = デバイス open/init**: RPC 0x80001300（open・0x29905c）＋ sub_00299310（buf 地址 0x80001304・0x299224）。boot RPC ×4 は open 由来＝sub_00298fc8 実行済み。
- **buf RPC 未実行理由**: sub_00298fc8 は実行されたが 0x299224 に到達前に分岐。候補 0x299064 `bltz $v0 → 0x2991d0`（open RPC 結果検査直後）→ open RPC（0x80001300）失敗（<0）なら buf RPC skip の構成。正確分岐は runtime 状態（RPC 戻り値）or 深い静的追跡要。
- **per-frame 到達性**: チェーンは init 志向（boot RPC ×4・gameplay 中ゼロ）。毎フレーム実行経路ではない（毎フレーム pad-read 経路は別途・不在＝その44）。
- **規模判定**: (a) は単点欠陥に収束せず。buf RPC skip＝実行済み関数内条件分岐（open 失敗起点・runtime 要）＋毎フレーム pad-read 不在（再コンパイル脱落 vs 元 ELF 不在は ELF/Ghidra クロスレファ要）→ **(b) Ghidra headless 要＝workspace 外実行（判断点）→ 報告停止**。
- **次に要る**: (b) Ghidra headless/クロスレファ（S:\AppS\Ghidra_PS2）で ①元 ELF libpad2 の毎フレーム pad-read 関所有無（脱落→単点登録可 vs 不在→モジュール規模）②open RPC 0x80001300 の意味と失敗理由。承認待ち。
- 詳細: task file エントリ 2026-12-06 12:3x JST。

## その46 (b) Ghidra headless クロスレファ: pad-read 経路は元 ELF・再コンパイルコード両方に存在＝previous「不在」は大小文字 grep 偽陰性。再コンパイル脱落ではないが runtime 未実行（分岐ゲート）→ 帰属「runtime gating」へ訂正（2026-12-06）

- **Ghidra headless（承認済み・完了）**: hokuto_ee_input・SLPM_666.60・命令 450,416 走査。PadSidXref.java→pad_sid_xref.txt。**元 ELF pad-read sid ヒット**: 0x8000131c=2（0x2990f8 FUN_00298fc8＋0x29a00c FUN_00299f18）、0x8000131e=1（0x299124 FUN_00298fc8）。FUN_00299f18 は直接 caller 無し（間接ディスパッチのみ）。
- **偽陰性訂正（方法論）**: その44「pad-read sid ori 0 hit（生成コード）」は**大小文字依存 grep の誤り**。生成コードは hex 即時を**大文字**（0x131C/0x131E）出力するが、その44 grep は小文字だった。数字のみ sid（0x1300/0x1304）は大小無関係でヒットしエラーを隠蔽。大文字再 grep で**生成コードに pad-read sid 存在確認**: 0x2990f8（part_014:84180）＋0x299124（:84245）＋0x29a00c（:88783・label_299f18・dispatch 済み）。→ **再コンパイル脱落ではない**。
- **フロー（sub_00298fc8・part_014:83950-84269）**: RPC 0x80001300（open）→ 0x299064 `bltz→0x2991d0`（open <0 なら skip）→ … → RPC 0x8000131c（pad-read・0x2990fc）→ 0x299104 `bltz` → 0x8000131e（$s3・0x299124）。pad-read RPC は**先行 RPC 結果（open 失敗→skip）＋beqz ゲート**で分岐制御。
- **帰属訂正**: 計測 pad-read RPC ゼロ＋open RPC ×4 → open 後 pad-read 到達前に分岐。**「関数不在／再コンパイル脱落」ではなく「再コンパイル済みだが runtime 未実行（ゲート分岐）」**。その44「不在」結論は supersede。
- **規模判定**: 「脱落→単点登録修正」でも「元 ELF 不在→モジュール規模」でもない。**第三ケース: ELF＋再コンパイル BOTH に在るが runtime 未実行**。原因候補: ①open RPC 0x80001300 が <0 を返す（HLE DbcmanService／guest dbcman 競合）②beqz ゲート（0x24($s0)=0）③sub_00298fc8 は init のみで毎フレーム経路が別途（label_299f18）。
- **次に要る**: ①HLE DbcmanService（ps2xIOP/src/modules/dbcman.cpp）の 0x80001300 戻り値（workspace 内読取可）②label_299f18 が毎フレーム経路か＋未実行理由（Ghidra headless は workspace 外＝判断点）③open RPC 戻り値 logger 付き再計測。
- 詳細: task file エントリ 2026-12-06 12:4x JST。

## その47 再計測準備・既存 run.log 再解析: handler 帰属確定 guest dbcman（HLE でない）＋boot RPC 成功＋pad-read RPC bind 済み＝never called＋毎フレーム DMA 無し → 問題再定式化「毎フレーム pad-read 呼出の欠如」（open RPC 失敗ではない）（2026-12-06）

- **契機**: ユーザー指示 再計測（open RPC 戻り値＋handler log＋gate bltz/beqz 確定）。着手前に既存 run.log（input_delivery_attr_1・RPC log 完備）を再解析 → handler 帰属＋RPC データはカバー済み → 新規 run 冗長と判断。
- **handler 帰属（確定）**: iop_rpc_reg 226-229: guest dbcman が 0x80001300（func 0x17c88）＋0x8000131c（0x17bcc）＋0x8000131e/0x8000131f（0x17b70）登録（=disasm VA＋base 0x16000）。iop_rpc_call 全 hit=1 handled=1 → **guest 処理**（HLE 非関与＝DBCMAN=0 log）。**HLE stub 仮説 rejected**。
- **boot RPC 成功**: sid 0x80001300 func 0x80001363（version→0x0320）/0x80001304（status）/0x80001301×2（socket port0/port1）。全 iop_rpc_resp 返却。→ open/init 失敗でない。
- **pad-read bind＝uncalled**: sif_bind_rpc 476-478: EE が 0x8000131c/0x8000131e/0x8000131f を bind（buf 0x3601d0/0x3601f8/0x360220）。しかるにこれらの sid への iop_rpc_call ゼロ。→ **pad-read RPC は setup 済みだが毎フレーム call 未発行**。
- **毎フレーム DMA 無し**: sif_set_dma boot-only one-shot（128B→0x360980・count=1）。
- **再定式化**: ブレークは「open 失敗→bltz が pad-read skip」ではなく **「pad-read RPC は bind 済み（setup 完）だが毎フレーム call 発行欠如」**。sub_00298fc8 は init/bind（成功）→ レバーは毎フレーム読取経路（＝元 blocker「libpad2 読み取り箇所未識別」）。ユーザー gate 仮説（bltz 0x299064 vs beqz 0x299070）は主レバーでなく副次。
- **次に要る（新方向）**: 毎フレーム pad-read call 発行箇所特定（bind 済み RPC が一度も呼ばれない理由）=ゲーム EE 側 libpad2/入力読取関数。EE 側観測 or 静的解析。→ 報告＋提示（再定式化で計画変更）。
- 詳細: task file エントリ 2026-12-06 13:0x JST。

## その48 静的解析: pad-read 関数 FUN_00299f18（sceSifCallRpc(0x8000131c)）特定＝孤児（caller 無し・Ghidra＋generated grep 両方）。bind（sub_00298fc8・sceSifBindRpc）は実行済みだが読取 caller 不在 → 毎フレーム pad-read 未発行の直接理由（2026-12-06）

- **mechanism**: func_106650=sceSifBindRpc（bind trampoline・part_000:25527）・func_106830=sceSifCallRpc（call/read trampoline・part_000:25700）。SifBindRpc(RPC.cpp:254)は client($a0)を sid($a1)に bind（g_rpc_servers 検索・client->server 設定）。SifCallRpc(:342)は bind済み client 使用・sidHint=g_rpc_clients[client].sid。
- **sub_00298fc8 = init bind（実行済み）**: sceSifBindRpc ×sid 0x80001300/0x8000131c/0x8000131e/0x8000131f（sif_bind_rpc log 476-478 整合・client 0x360180/0x3601d0/0x3601f8/0x360220）。setup 完。
- **pad-read 関数 = FUN_00299f18（label_299f18・孤児）**: 0x29a00c `ori 0x131C`(sid 0x8000131c)→0x29a01c `jal func_106830`(sceSifCallRpc・client 0x3601d0＝bind 整合)→0x29a024 `bgez`。size ロジック（slti 0x481/0x490=1168・dbcman disasm pad-read 整合）。**caller 無し**（Ghidra「no references to entry」＋generated grep: 0x299f18 参照は dispatch case 85718＋函数自身 88502 のみ・jal/branch 目標無し）。
- **決定的事実**: pad-read RPC log ゼロ（sif_call_rpc は 0x80001300 a0=0x360180 のみ）→ FUN_00299f18 の sceSifCallRpc 未実行＝未到達 → **毎フレーム pad-read 未発行の直接理由＝読取 caller（FUN_00299f18）不在**。
- **未決（fix 規模）**: 孤児の理由 — (a) 間接呼出（関数ポインタ・Ghidra 捕捉外・generated に 0x299f18 定数構築無し→ELF data 検索要）or (b) デッドコード（元ゲームは別経路で読取・元 ELF も参照無し）or (c) caller 函数自体が未到達/未生成。real read 経路未特定。
- **次に要る**: FUN_00299f18 caller / real read 経路特定。ELF data 検索（0x299f18 ポインタ・間接呼説 test）or ゲーム入力ループ解析 or EE 側観測（instrumentation＋build/run・静的決定的でなければ・ユーザー分岐）。KI-20261126-12（pad-stub jump tables misclassification）参照価値あり。
- 詳細: task file エントリ 2026-12-06 13:1x JST。

## その49 run.log 進行再解析＋読取到達性再検証: ゲームは vblank 60000（旧 wall 46850 超過）まで到達するが pad-read RPC ゼロ。0x2994xx 系列＝dbcman 管理（pad 読取で無い）。唯一 pad 読取 FUN_00299f18 は孤児のまま。→ ゲームは 60000 まで非入力フェーズ。コントローラ線は進行（title/menu 到達）にゲート＝KI-20261126-12 行79/80 整合（2026-12-06）

- **進行確認**: input_delivery_attr_1 は vblank=60000（target PS2X_R013_TARGET_VBLANK）到達・exit 0・elapsed 166.5s。state-hash ram/ctx/sched が全 vblank（100..60000）で相違＝ゲーム活性進行（固定ループでない）。GPU 描画活性（image 転送 11.7M・gpu-raw-tap 29GB）。旧 fps wall 46850 を超過（fps_dev build に同一 wall 無し）。
- **pad-read ゼロ再検証（大小文字非依存）**: iop_rpc_call=800 中 sid 0x8000131c/0x8000131e/0x8000131f への call ゼロ（iop_rpc_reg 227-229＋sif_bind_rpc 476-477 のみ）。sif_call_rpc 全 32 行＝a0 0x360180（dbcman main boot×4）＋a0 0x3873c0（非 pad×28）のみ・pad client（0x3601d0/0x3601f8/0x360220）への call ゼロ。→ EE は pad-read RPC も pad client も一度も不使用。
- **0x2994xx-0x299xxx 系列＝dbcman 管理（pad 読取で無い）**: func_106830（sceSifCallRpc）caller 36 箇所中 part_014 の 0x299458 を確認: client 0x360180（dbcman main）＋func 0x80001301（socket）構成・pad client/pad sid ではない。→ 系列は dbcman 管理操作（socket 等）。唯一の pad 読取（sid 0x8000131c）＝FUN_00299f18（孤児・その48 確認済）のまま。
- **guest pad 観測点不発火**: pad_init/pad2_read/pad_port_open/pad2_socket_open ゼロ（pad_init/pad_init2 は 11:52 追加＝本 run（11:42）ビルド以降＝判定不能。pad2_read/pad_port_open/pad2_socket_open は Stage0 から存在するが不発火＝ゲームは guest libpad2（0x299XXX）/raw RPC 経路使用で整合）。sio2_ctrl_start×32（IOP 端口 setup）・ds2_poll 活性（IOP ポーリング・START×542 取得）だが EE 消費ゼロ。
- **Scene 証拠 frame.png local 不在**: run log `ok=1 path=scratch\r048_input_delivery_attr_60000\frame.png`＋snapshot_done と称するが local に r048 dir/frame.png 無し（glob 確認）。remote .114 relay 成果物（run.log のみ relay_artifacts 帰送・dump dir 未同期）。→ 60000 時点 scene（title か cutscene か）を local 証拠で確定不可。
- **結論（方向転換）**: ゲームは vblank 60000 まで非入力フェーズ（intro/cutscene/autoplay）。コントローラ線は進行（title/menu 到達・fps 側/R004 dispatch）にゲート＝KI-20261126-12 行79/80（入力読取は title/menu 後・前提=fps 側進行）と整合。コントローラ経路自体（IOP ds2u ポーリング・dbcman ハンドラ登録・EE bind・RPC 基盤・scenario 注入）は無傷だが未使用。「fps wall はコントローラ無関係」枠組みと緊張: コントローラ線は実際には進行にゲート。
- **未決（実 reader）**: FUN_00299f18 孤児は元 ELF 忠実（Ghidra no references・generated に jal/branch 無し）＝再コンパイル脱落でない。だが title で実際に pad を読む実入力経路は未識別（元 blocker 残存）。ゲーム入力フェーズ未到達のため観測不能。generated に 0x299f18 定数構築無し→関数ポインタ表初期化確認出来ず（間接呼出仮説は弱い）。
- **次に要る（判断点）**: (a) remote .114 から frame.png 回収 or frame capture 込み再 run → 60000 scene 確定。(b) fps 側進行へ pivot。(c) 実 reader 更深静的解析（進行到達まで moot）。
- 詳細: task file エントリ 2026-12-06 13:3x JST。

## その50 frame.png 回収＋場面確定: ゲームは vblank 60000 でタイトル画面に到達（intro/cutscene でない）。EE 全スレッド sema ブロック＋pad-read ゼロ → タイトルの入力待機が解決せず＝入力配送／コントローラ側欠陥。その49「非入力フェーズ／進行ゲート」を訂正（2026-12-06）

- **回収**: remote .114 workRoot `C:\Build\HokutoConvert`（share `\\192.168.2.114\Build\HokutoConvert` 対応・`Copy-RemoteArtifact` は profile runArtifacts=["run.log"] のみ回収で dump dir は対象外だった）。dump dir `scratch\r048_input_delivery_attr_60000\` から frame.png＋meta/ee_context/scheduler 等.txt を local `scratch/relay_artifacts/input_delivery_attr_1/` へ回収。
- **場面＝タイトル画面**: ロゴ＋副題「審判の双蒼星×拳豪列伝」＋ラオウ/Kenshiro＋著作権（©武論尊・原哲夫/NSP 1983・©SEGA・ポニーキャニオン）＋星空炎。→ 進行はタイトルまで機能。その49「intro/cutscene 非入力フェーズ」は誤り。
- **ブロック状態**: pc=0x1027a8(wait)。4 スレッド status=2・sem4/5/9/10 待機（全 count=0 未信号・waiters=1）。ゲームはタイトルで parked。
- **入力未読**: pad-read RPC ゼロ＋毎フレーム DMA 無し → タイトルの入力待機が解決せず（START 無効）。**欠陥＝タイトルにおける入力配送（コントローラ側）**。進行ゲートではない＝その49 supersede。
- **次に要る**: タイトルの入力待機が解決しない機構（入力スレッド 0x2984a0/0x29daf0/0x29d7b0 が待つイベント/sema＋なぜ未信号）。rdram.bin 解析 or EE 観測 or 静的追跡。
- 詳細: task file エントリ 2026-12-06 13:5x JST。

## その51 ユーザー指示による撤回: 「進行ゲート」再定式化（その49）撤回。前提絶対＝ゲームは現観測地点でコントローラを読み取る・入力は起動直後（メモリーカード確認画面）から受け付けられる。欠陥＝読み取り地点でデータ未届。場面到達ライン（frame.png・その50）停止。実測事実は残す（2026-12-06）

- **撤回**: その49「ゲーム 60000 非入力フェーズ／コントローラ線は進行にゲート」を撤回。その50 frame.png 場面到達ラインも停止（場面枠組みは結論に用いない）。
- **前提（絶対・再論禁止）**: 入力は起動直後（メモリーカード確認画面）から受け付けられる。ゲームは現観測地点でコントローラを読み取る。「読み取る場面に未到達／進行にゲート」は形を変えて一切持ち出さない。欠陥は「到達」ではなく「読み取りが行われる地点でデータが届いていない」。
- **残す実測事実**: 基盤無傷（IOP ds2u ポーリング・dbcman ハンドラ・EE bind・RPC 基盤）・pad-read RPC ゼロ・FUN_00299f18 元 ELF 孤児（再コンパイル脱落でない）。
- **新調査**: 原作の実際の入力読み取り機構（libpad2 RPC 経路ではない）＝起動直後から入力を受け付ける EE コードの読み取り箇所＋データの出所＋その出所が runtime で空である理由。rdram.bin 検査／EE 静的探索（非 RPC 読み取り）／IOP push 機構探索。
- 詳細: task file エントリ 2026-12-06 14:0x JST。

## その52 外部調査照合（Play! CDbcMan320 関数コード方式）: 本ゲームの pad 読み取り＝独立 SID 0x8000131c/0x8000131e モデル（func +0x1A でない）。EE に func 0x8000131a コード無し。FUN_00299f18（sid 0x8000131c）孤児。libpad2 未使用→libpad2 HLE は救済に成らない（2026-12-06）

- **外部知見**: Play! CDbcMan320＝単一 SID 0x80001300 関数コード方式（+0x01 CreateSocket/+0x03 レイアウト/+0x04 SetWorkAddr/+0x1A ReceiveData＝pad 読取/+0x63 version）。独立 SID 0x8000131c/0x8000131e は公開資料に無し。RPC ルーティング guest 優先（HLE は guest 未処理時のみ）＝当方の guest-dbcman 帰属と整合。GoW recomp: guest IRX は動くが実入力は EE 側 libpad2 HLE・「エミュレート SIO2 でポート空」。
- **func +0x1A 検証**: 生成コードに ori 即時 0x131A（func 0x8000131a）無し。run log で EE が 0x80001300 へ発行した RPC は boot func 0x80001363/0x80001304/0x80001301 のみ（下位バイト 0x63/0x04/0x01＝Play! +0x63/+0x04/+0x01）。→ EE は関数コード方式で 0x80001300 宛 pad 読取を発行しない。
- **0x8000131c/0x8000131e relationship**: 本ゲーム guest dbcman は RegisterRpcHandler で独立 SID 0x80001300（dispatcher 0x1c88）＋0x8000131c（0x1bcc）＋0x8000131e/0x8000131f（0x1b70）登録。EE 読取 FUN_00299f18 は sid 0x8000131c 使用。→ 本ゲームは独立 SID（ポート別）pad-read モデル、Play! 単一 SID 関数コード方式と differed＝世代差。0x8000131c/0x8000131e＝pad-read RPC サーバ（本ゲームモデル）。
- **結論**: 読み取り機構（本ゲーム）＝独立 sid 0x8000131c 経由 FUN_00299f18＝孤児（未呼出）。func +0x1A 未使用。libpad2 未使用→**libpad2 HLE は救済に成らない**（ゲームが libpad2 を呼ばない）。GoW 前例の libpad2 HLE は本ゲームに適用できない。
- **次に要る**: FUN_00299f18（pad 読取）が呼ばれない理由の解決（間接呼出／ゲート caller／別 real reader）。generated に 0x299f18 定数構築無し→テーブル経由間接呼出は unlikely。real reader は別機構（DMA 共有バッファ等）の可能性；出所空＝push 欠如。
- 詳細: task file エントリ 2026-12-06 14:1x JST。

## その53 アクティブ読み取り経路の同定: thread 本体→func_29A570（req table 0x364A48＋idx*0x334）→func_29A808（送信）。RPC 経路 FUN_00299f18 は遺物。req table はディスクリプタ保持（空でない）。thread は wait(sema) ブロック→送信未発火（2026-12-06）

- **アクティブ読取経路**: 入力スレッド（0x2984a0 等）本体 sub_002988D0 → 0x298940 `jal func_29A570`。sub_0029A570＝req table ラッパ: entry＝0x364A48＋index*0x334・field+4 読出・0 なら `jal func_29A808(index)`（送信）。KI-20261126-12「request table wrapper 0x364A48＋idx*0x334 via sub_0029A808」と一致。
- **RPC 経路は遺物**: FUN_00299f18（sid 0x8000131c）孤児・アクティブ読取でない。アクティブ読取＝req table 送信経路。
- **req table 0x364A48 はディスクリプタ保持**: rdram にエントリ存在（0x364A60/0x364A68/…＋0x334/＋0x668）＝空でない。→ 出所ディスクリプタは在る；欠如は送信（func_29A808）or IOP 応答。
- **thread は wait(sema) ブロック**: 本体（func_29A570/func_29A808）未到達。sema4/5/9/10 未信号。→ 送信未発火→pad 配送なし。
- **次に要る**: thread の wait(sema) が何に信号立てされるか（vblank？IOP 応答？入力到着）。真の停止点。
- 詳細: task file エントリ 2026-12-06 14:2x JST。

## その54 sema 4 runtime 観測: wait/wake 健全（32512 回 wake・EE syscall 0x123540・RPC 0）。dbcman は req table 0x364A48 を読まない→armed entry 未 servicing・毎フレーム EE pad 配送不在＝配送 leg 停止点。module 規模（2026-12-06）

- **sema 4 信号**: 32512 回（EE syscall・ra=0x123540・interruptSafe=0・RPC 完了 0）。waiters_before=1＝毎回 wake。→ wait/wake 健全。スケジューラ欠陥・未信号は否定。
- **60000 時点**: main blocked（pc=0x1027a8 WaitSema・ra=0x297d98）。game 反応なし。
- **配送 leg 停止点**: dbcman disasm に 0x364A48 参照無し→IOP が req table を読まない。armed entry（func_29A808 +4=1）未 servicing。毎フレーム EE pad 配送不在（bootDMA のみ）。→ wake+arm してもボタンデータ不出力。
- **結論**: 配送 leg が停止点。修正＝新配送経路（IOP push or EE pull servicing）＝module 規模。設計＋所要提示し判断待ち。
- 詳細: task file エントリ 2026-12-06 14:3x JST。

## その55 配送 leg 方針転換調査: runtime（SIF/SIO2）対応は完全・dbcman servicing 存在・停止点は配送トリガ欠如（per-frame IOP→EE push 非発火）。module 規模（2026-12-06）

- **Route B 却下**（ユーザー指示・14:21 設計へ）: SIF DMA は送信側主導 push で IOP は EE RAM を読めない。runtime 代理 servicing は本来機構が眠っている場合その欠陥を覆い隠す。Route A も「新規発明」ではなく原作の型（RPC 発火→dbcman IOP 主導 DMA push）の復旧として扱う。優先: 配送路の新規実装より「原作機構が runtime 対応不足で発火していない」仮説を先に潰す。
- **仮説反証（SIF/SIO2 層）**: 「runtime 対応不足で発火せず」は否定。runtime は完全対応: sceSifSetDmaIntr 実装済み（iop_emulator.cpp:356-369・copy＋完了コールバック schedule・no-op でない）/ sceSifSetDma 実装（iop_rpc.cpp:52-184）/ SIO2 DMA ch11(in)·12(out)＋IRQ17 存在し発火（iop_sio2.h:74・iop_sio2.cpp:246・iop_memory.cpp:446）/ 完了コールバック実行（servicePendingGuestCallbacks iop_emulator.cpp:592-631）/ WaitEventFlag yield（iop_kernel.cpp:623-657）。GoW 型欠陥は クローズ済み。
- **servicing 存在（Branch2 反証）**: dbcman に SetDmaIntr push 関数（VA 0x31c/0x428→work address 0x360980・callback 0x2f4・descriptor dest は jal 0x1080 解決）。RPC サーバ 0x80001300/1c/1e/1f 登録済み・handler は jalr（0xecc operation table）dispatch。
- **決定的計測（input_sema4_diag_1 run.log・vblank 60000・PS2X_INPUT_DIAG 有効）**: `sif_set_dma_ok`=1（boot のみ・dst=0x360980）/ `sif_send_cmd`=0 / `sio2_command_start`=2003・`sio2_reply`=2003（sio2man poll 完全動作・IRQ17 queue・reply 00415AFFFF）/ `sif_call_rpc`=32（pad client への RPC=0）。→ **IOP は pad を 2003 回読むが EE へ一度も配送しない**。IOP module: sio2man/dbcman/sio2d・ds2u_d 非存在。
- **停止点＝配送トリガ欠如**: per-frame IOP→EE push 非発火。EE は pad RPC 発行せず（dormant）・独立 vblank/push ドライバも発火せず（sio2man は poll するが DMA-out 後続なし）。修正＝トリガ復旧＝module 規模（Route A 型）。単点 runtime 修正ではない。
- **未解決（設計前提）**: per-frame push を駆動する本来ゲストドライバ未確定。dbcman push は RPC operation 経由だが EE が RPC しない。Sony 型 VBlank push 対応の IOP 側ドライバ（sio2d/sio2man push step）同定が Route A 設計の最初の項目。
- 詳細: task file エントリ 2026-12-06 15:3x JST。

## その56 padflow caller attribution: 配送ギャップ＝IOP 側 push 状態機械 un-kick。IOP は START 保持（reply 00415AF7FF ×541）だが dbcman#6/SetDmaIntr は boot のみ・EE work buffer 0x360980=boot データ・[0x35D754]=1・thread2 は wake するが per-frame RPC 無し。ds2u メインループの push は op dispatch（0x288・op byte [ctx+0x42]）が >0 を返す条件でゲートされ、op 機械は一度も進まない。module 規模 Route A（2026-12-06）

- **resolve log に caller=$ra 追加**（iop_emulator.cpp）+ START injection scenario で計測（input_padflow_1・r050・vblank 60000・exit 0）。
- **id4/id5 = 同一 ds2u 二重ロード**（caller offset +0x1924/+0x19B0/+0x1B00 一致）。resolve log は dbcman/sio2d/sio2man/libsd のみ（thevent/thbase/vblank 未ログ→メインループ有無は欠如から推論不可）。
- **poll は活性**: ds2u+0x1994→sio2d#9→sio2man#61/51/62。sio2_reply に START 押下出現（00415AF7FF ×541）→ IOP は押下を読んでいる。
- **push 不在**: dbcman#6/SetDmaIntr=boot のみ・work buffer 0x360980=boot データ・EE per-frame RPC 0・[0x35D754]=1（open）→ 配送は起きていない。frame.png=タイトル画面。
- **push ゲート同定**: ds2u メインループ（entry 0x164）は op dispatch 0x288 が >0（op 機械が進んだ）時のみ dbcman#6 push。op 機械（op byte [ctx+0x42]）は一度も進まない。
- **未解決**: op 機械を kick する本来のトリガ（ctx+0x42 を pending op にするもの）＝Route A 復旧の最初の実装項目。
- 詳細: task file エントリ 2026-12-06 17:2x JST。

## その57 課題#1 静的: op byte 書き手・push ゲート・jump table 確定。push には [0x21C4]==0xF3（0x19f4=sio2d#9-sub1 で设置）が必要で、0x19f4/0x1994/0x157c/0x7f4 は op handler 外（callback/thread）。静的で割れず課題#2 計測へ（2026-12-06）

- **[ctx+0x42]（op byte）書き手**: 0x338（retry≥10→op=13）/ 0x548 / 0x5f0（成功時 +1）。初期 0。
- **jump table（VA 0x1F50・pak 0x9DB0）**: op0-13→0x2c8/0x33c/0x354/0x384/0x3c0/0x3fc/0x48c/0x4f4/0x54c/0x564/0x594/0x54c/0x5d0/0x5f4。0x1994/0x19f4/0x157c/0x7f4 は外。
- **push ゲート**: handler[0]（0x2c8）は [ctx+63]==[0x21C4]==0xF3 かつ 0x7f4 poll≠0 の時のみ push（dbcman#6）を返す。[0x21C4]=0x19f4(sio2d#9 sub1)。
- **dormant poll 0x157c** の呼び手=SIO2 コマンド handler（EE コマンド未達）。**steady poll 0x1994**=sio2d#9-sub0 4000 回（push 非直結・callback 疑い）。
- **instance**: pad ポート側=id5（steady poll caller 0x2acb0）。
- **未解決**: 0x19f4 発火と sio2d#9-sub1 戻り（0xF3 になるか）→課題#2 計測。
- 詳細: task file エントリ 2026-12-06 17:5x JST。

## その58 課題#1 閉じ: kick トリガの根＝0x19f4（port 初期化 callback）未発火。sio2d#9 は純 getter（sub0→field8/sub1→field0/sub2→field4）で [0x21C4]=port->field0。port ポインタ [ctx+0x1C0] は id4/id5 両方 0 → port 未初期化・s1res=0・op 機械ゲート [0x21C4]==0xF3 不成立・push せず。steady poll 0x1994 は発火するが 0x19f4 はしない（2026-12-06）

- sio2d#9（0x1dc70）= port 構造体のフィールドを返す getter のみ。push ゲートの [0x21C4] = port->field0。
- [ctx+0x1C0]（port ポインタ保存枠）= 0（両インスタンス）→ 0x19f4 未実行確定。
- 0x19f4 は op jump table 外・jal 呼び手なし＝callback。0x1994（poll）は発火・0x19f4（init/connect）は非発火。
- **未解決（課題#2）**: 0x19f4 の登録経路と発火条件（sio2d connect ハンドシェイク／IRQ／thevent）。ここが割れない限り per-frame push は復旧しない。
- 詳細: task file エントリ 2026-12-06 18:2x JST。

## その59 配送復旧＝モジュール規模確定（課題#3 判断点）。欠陥連鎖: sio2d reply が ds2u port 構造体 field0/8 を埋めない＋0x19f4 未発火 → op 機械ゲート不成立 → dbcman#6 push 非発火 → 0x360980 stale。ds2u/sio2d は guest IRX（変更禁止）のため復旧は runtime 側で実機 sio2d の port 記録／connect 発火を代替える形＝旧 Route B 域の gray zone。設計＋見積もり提示し判断待ち（2026-12-06）

- 規模: 単点ではなく sio2d reply-completion→port 構造体→ds2u op 機械→dbcman push の連鎖復旧（数日〜）。
- 判断依頼: (a) runtime で sio2d port 記録＋0x19f4 発火を再現（Route B 寄り gray zone・推奨だが整合確認要）/ (b) guest 側欠陥扱い（実質不可）/ (c) 入力線別機構への方針転換。
- 課題#4（scenario 注入 16 回上限の診断修理）は独立実施可能。
- 詳細: task file エントリ 2026-12-06 18:4x JST。

## その60 課題#4 訂正＋完了: 「scenario 注入 16 回で停止」は誤診。実際は updateScenario() のログ上限（m_scenarioLogCount<32u）が 32 行で切っていれだけで、注入自体は終端まで継続（押下 reply 541 回と整合）。kScenarioLogMax=4096u に引上げ（2026-12-06）

- 欠陥はログのみ。配送ギャップ（その56-59）とは無関係。
- 検証 run では今後全 injection の status=change を取得可能。
- 詳細: task file エントリ 2026-12-06 18:5x JST。

## その61 課題#1 完: guest 側 init 担い手存在確定。ds2u .data callback table（VA 0x1FDC: [poll=0x1994, init=0x19f4]）を sio2d が参照して呼ぶ設計。poll cb は発火・init cb のみ非発火＝sio2d 側 connect/init トリガ欠落。Route-(a)（runtime 代理）前提不成立→原作機構復旧（sio2d に init cb を呼ばせる）へ（2026-12-06）

- callback table: pak 0x9e3c/0x9e40（poll 0x1994 / init 0x19f4）、pak 0xa654 に poll 再参照。
- init cb 非発火＝トリガ欠落。トリガが runtime 配信イベントなら「原作機構の復旧」として runtime 側でイベントを届ける。
- 詳細: task file エントリ 2026-12-06 19:0x JST。

## その62 復旧実装の到達点と判断点: sio2_dma ログゼロ＝guest が ch11/12 chcr を書かず runtime dmaIn 未呼出。sio2man の DMA 编程は [s0+0x7C]/[s0+0x88]!=0 gate（両方 0）で不编程＝boot デッドロック（init cb 未実行→port+8 非 status→poll=0→init 到達せず→転送完了／reply 消費／DMA すべて停止）。istat 完了 bit（guest 可視セマンティクス）未確定→判断点（2026-12-06）

- 復旧には guest 可視 SIO2 完了セマンティクス（istat 完了 bit／DMA-done）の再現か wait bit 確定が必要＝reply 配送範囲を超えるため提示された判断点。
- 选项: (i) wait bit 更深disasmで確定→runtime が完了時立てる（忠実・自律可）/ (ii) runtime best-guess 完了信号（gray zone・判断要）/ (iii) 別方針。
- 詳細: task file エントリ 2026-12-06 20:2x JST。

## その63 padfix（istat bit0 完了時クリア）では連鎖解けず→(ii) 再提示（判断点）。dataOut 読みゼロ／sio2_dma 0／dbcman#6 push なし／istat bit0=1 のまま。潰した候補: istat bit0 完了待ち（不十分）／dataOut poll（gate 未到達）／DMA ch11（不编程 [s0+0x7C]=0）／count 0x1FA30・status 0x1F9C0（未確定）／init cb デッドロック（poll=1 前提の循環）（2026-12-06）

- 静的 pinpoint 尽きた。復旧には runtime が guest 完了信号を best-guess で立てる（gray zone）＝(ii) 判断点。
- 詳細: task file エントリ 2026-12-06 20:4x JST。

## その64 padfix2（完了時 IRQ17）でも連鎖解けず→(ii) 再提示（判断点）。dataOut 読みゼロ／sio2_dma 0／count・status 準備済みだが転送完了未呼出。guest 消費 gate は init 前提の循環デッドロックで runtime fidelity 修復では解けない証拠（istat bit0・IRQ17 完了時の両修复で不発）（2026-12-06）

- 復旧には runtime が guest 内部状態（sio2man reply-expect／sio2d status）を best-guess で充填する（gray zone）＝(ii) 判断点。
- 詳細: task file エントリ 2026-12-06 20:5x JST。

### その65 SIO2 流用検証: 応答消費が不発火（2026-12-06 21:5x）

- 流用実装（CTRL start 自己クリア＋無条件 IRQ17 アーム）をビルドに反映、run 60000 vblank: CTRL start／istat アーム／DS2 応答生成（ボタンデータ変化）を確認。
- だが guest は応答を消費しない（dataOut=0 / dataIn=0 / dmaBlockSize=0、istat+recv1 poll のみ）→ 応答孤立、ゲームはタイトル画面のまま（無反応）。
- SIO2 レジスタレベルの流用は不十分。消費経路（guest sio2man の dataOut 読／転送モード）が blocker。(b) pinpoint 要。

### その66 (b) pinpoint 消費経路: モジュール規模確定（2026-12-06 22:0x）

- 逆アセンブル資産（docs/ai/tmp/*.txt）は実在（当初「消失」とした記録は探索の失敗による誤認＝訂正済み）。解析は dump iop_ram.bin（LE）からの capstone 再生成で行ったが、資産は元々実在しており再生成は冗余（害なし・結論は有効）。sio2man 応答読 0x11810（dataOut ループ応答長ゲート）は非 invoke、dataOut 読=0。停止点は上流（guest poll/op0/port-mode/sio2d transfer-complete）＝モジュール規模（※後続の reply 保護＋jump-in 登録で単点復旧へ更新＝その68/その70）。
- 単点 runtime 修正は不引入手（guest 駆動）。Route A 判断待ち／guest 変更禁止のため設計＋見積もり提示し STOP。

### その67 (2) istat/recv1 bit 単点調査: 読み出しbit欠如なし（2026-12-06 22:2x）

- guest poll 読取＝recv1=0x1100／istat=0x1。runtime は recv1=0x1100(接続あり)・istat=0x1(start セット・完了トランジション未提供) を提供。guest が読むが未提供の bit は不存在＝(2) 読み出しbit欠如は eliminated。
- 残缺口: (a) istat 転送完了信号欠如（runtime 忠実度候補）、(b) 応答長 [transfer+0x70]<=0（guest 側）。#51 は 0x12090 no-op 経由で 0x11810(応答読) に到達するが応答長ゲートで dataOut スキップ。
- Route A 再提示受理可能（連鎖未発火）。istat 完了忠実度修復は代替単点 candidate。

### その68 単点修正実測: reply 保護で応答消費復旧、istat 完了は無変化、jump-in 欠落が新的 blocker（2026-12-06 22:4x）

- reply 保護（start 書き込みの fifoOut クリア抑止）で応答消費復旧（実応答 00795A…/00F35A… 読取り、analog 0x79 進行、START pressed=0x8）。入力 leg の単点確認。
- istat 完了トランジション追加は無変化（blocker でない）。
- run は 2600 vblank で R004 jump-in 欠落（0x1e0ea0）停止、反応/dump 未達。phase-1 確認は R004 登録まで不可。Route A は入力 leg の blocker でない。

### その69 0x1e0ea0 jump-in 単点登録: apply するが runtime 未反映（2026-12-06 22:5x）

- 0x1e0ea0 = jr $ra スタブ（REGISTER_BLOCK_ENTRY）。harvest/audit/apply 完了・再 audit PASS だが、run は仍 2600 vblank で missing-target 0x1e0ea0。
- generated part_007 に本体はあるが g_ps2RecompiledFunctionTable（register_functions.cpp）にエントリ無く未着地。phase-1 未完了。テーブル着地＋build 反映の修正要。

### その70 フェーズ1 完了: jump-in 3件登録＋reply 保護で完全完走・対戦画面反応（2026-12-06 23:0x）

- 0x1e0ea0/e90/e80 を vendor_fps へ単点登録（jr $ra スタブ・REGISTER_BLOCK_ENTRY・apply の --gen-dir/--register 取り違え修正込み）。run 60000 vblank 完走・missing-target ゼロ・sio2_reply 持続消費。frame=対戦画面（タイトル基準から進行）＝START 入力反応確認。フェーズ1 完了。

## 関連

- `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md` run70 集計
- `scratch\r004_gen_diag28_run70.log`
- `scratch\r004_gen_diag28_run70_summary.txt`
- `docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\Stubs\Pad.cpp`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_pad.cpp`
