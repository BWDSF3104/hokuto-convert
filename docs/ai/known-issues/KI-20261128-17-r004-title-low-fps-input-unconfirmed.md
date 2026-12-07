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

## 関連

- `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md` run70 集計
- `scratch\r004_gen_diag28_run70.log`
- `scratch\r004_gen_diag28_run70_summary.txt`
- `docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\Stubs\Pad.cpp`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_pad.cpp`
