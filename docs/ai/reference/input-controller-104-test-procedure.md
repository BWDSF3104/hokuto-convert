# 入力コントローラ .104 実機テスト手順（統合ツリー・Release LTCG exe 版）

**Date**: 2026-12-14 更新（実機コントローラ検証準備・ユーザー優先指示）。2026-12-04/05 版（vendor_fps ツリー・Mode A/B 採取 run 形式）は **superseded** — 対象ツリーは削除済みで、壁（0x1e1a70 系統）も解消済みのため。旧版本文は git 履歴と task 記録（2026-12-07-backlog3-controller-device-selection・ggpo-online-stage 追加記録）に残る。  
**対象**: DualSense Edge（DS4 / DualSense も可）を `.104`（本端末）に接続し、(1) HID backend 認識、(2) PS2 ボタン割当、(3) 入力遅延・取りこぼし・二重反映を確認する。  
**境界**: 実機操作段階は**ユーザーが人間操作で実施**する。エージェントは準備・起動・ログ分析のみで、自動入力で代替して完了扱いにしない（ユーザー指示 2026-12-14）。

## 前提

- `.104` = 本端末（workspace `S:\Documents\Kilo_Commons\HokutoConvert`）。runner は**同時 1 本だけ**（起動前に ps2EntryRunner プロセス不在を確認）。
- コントローラ接続: USB または Bluetooth。DualSense Edge の VID:PID = **054C:0DF2**（2026-12-07 実機+selftest 実測・`[0] DualSense Edge Wireless Controller [054C:0DF2]`）。SDL が GameController として認識すること（run 内の `[pad-hid] status=init ... controllers=1` で確認）。
- elf: `scratch/extracted/SLPM_666.60`（2,082,224 B）。
- Strata は**停止しない**（ユーザー制約）。実時間的ペーシングの参照値: Track C 実測（2026-12-14・同一 exe・Strata 稼働下）avg 58.7 vblank/s（max 61.0・crawl なし）。
- 合成入力は使わない: scenario / auto-op / online nav / script 注入はすべて off（正典スクリプトの -Interactive が defensively remove 済み・下記「起動」参照）。

## exe（正典）

- **Release LTCG 正典 exe**: `scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe`
  （59,974,144 B @ 2026-12-14 18:41:28・manifest `c6fefed970c70101`・vendor head `cb719af`・flagcheck PASS・sha256 `770f86f8...97e9e3`）
  - HID backend（SDL GameController・port 0=P1 / port 1=P2 個別ハンドル）＋ controller map（Outlook 3・`runner_config/controller_map.ini` 読込）＋ monitor vblank sampling 修正（`r013PadVblankSource`・2026-12-11 item1_det_fix）を**すべて含む**（05dc8eb は cb719af の祖先であることを git merge-base で確認・2026-12-14）。
  - 隣接 DLL 一式存在確認済み（GGPO.dll・SDL2.dll・FFmpeg 系 avcodec/avdevice/avfilter/avformat/avutil/swresample/swscale・freetype・brotli 等 29 ファイル @ 2026-12-14 準備時）。
- dev exe は**使わない**（速度判定/GGPO 判定/本番形式 run の既定 exe = Release LTCG 系統・ユーザー条件 2026-12-14。interactive 検証も本 exe で実施する）。

## 起動（正典入口）

正典ランナー方針（`docs/ai/rules/unified-line-runner-canonical.md` 方針1/4: 全 run は `unified_line_run.ps1`・対話 run は `-Interactive`）:

```text
pwsh -NoProfile -File tools\analysis\r004\unified_line_run.ps1 -Line main -Interactive -ExePath scratch\build\PS2Recomp_unified_release_ltcg\ps2xRuntime\Release\ps2EntryRunner.exe -PadVidPid 054C:0DF2 -RunName ctrl_real_1
```

- `-RunName ctrl_real_1` → 出力集約 `scratch/runs/ctrl_real_1/`（`ctrl_real_1.log`・終端 dump・`gs_cache/`）。run 名は毎回変える（ログ上書き防止）。
- スクリプトは run 終了まで**ブロック**する（ウィンドウを閉じるかプロセス停止まで）。エージェントから起動する場合は background（`background_process` 等）で切り出し、turn を保持しない。ランナー開始時は ntfy `kilo-ntfy-send` Priority 3（恒久 rule）。
- 2026-12-14 改定後の `-Interactive` env（DryRun＋canary 検証済み・`docs/ai/tmp/controller_prep_dryrun_check.ps1`）:
  - **設定**: `PS2X_PAD_READ_DIAG=1`（[padread] 証拠・cap 128 行）・`PS2X_CONTROLLER_MAP_DUMP=1`（起動時バインディング表ワンショット・16 行）・`PS2X_PAD_CONTROLLER_VID_PID`（-PadVidPid 指定時のみ）・GPU GS（`PS2X_GS_BACKEND=pcsx2`・`GS_AUTHORITATIVE=1`・DLL/resources/cache）・`PS2X_GUEST_HEAP_GUARD=0`（=未設定と同等・guard off）。
  - **除去**: `PS2X_SCHED_DETERMINISTIC`（launcher local-play 前例準拠 — launcher_win32.cpp ApplyEnv は local play で GGPO env combo をクリアし「pre-GGPO 動作と bit 一致」にする。決定論スケジュールは GGPO step() の前提条件でありプレイ設定ではない。Track C 本番形式 run は det なしで 58.7 vblank/s）＋ 合成入力/GGPO online env 12 変数（`PS2X_INPUT_SCENARIO`・`PS2X_PAD_FORCE_KEYBOARD`・`PS2X_ONLINE_NAV`・`PS2X_ONLINE_INPUT`・`PS2X_ONLINE_INPUT_FILE`・`PS2X_ONLINE_INPUT_P2`・`PS2X_ONLINE_CHARSELECT_SYNC/_PORT/_PEER`・`PS2X_ONLINE_SESSION_AT`・`PS2X_ONLINE_INPUT_LOG`・`PS2X_GGPO_MODE` — readState の優先順位が injected > auto-op > scenario > hid のため、漏れた合成入力が実機 HID を覆い、GGPO_MODE 漏れが online ループ切替を起こす）。
  - **なし**: target vblank・stall net・`PS2X_STATE_HASH`（2026-12-12 対照で STATE_HASH 放出 ~15 秒/回の crawl が確定済み — interval 5 で ~800x crawl。interactive では hash 不要）。
- **controller map**: `runner_config/controller_map.ini`（runner cwd = プロジェクトルート起点で解決・env `PS2X_CONTROLLER_MAP` で上書き可）。2026-12-14 改定: **方向キー = D-pad ∪ 左スティック（OR・`UP = DPAD_UP, LSTICK_UP` 形式）**。面ボタン/ショルダー/START は DualSense 物理配置と 1:1（SQUARE=左・CROSS=下・CIRCLE=右・TRIANGLE=上・R1=R1）。改定前のスティック単独バインディングは OR に包含して維持。

## 観測点（証拠行）

1. **マップ読込**（起動時ワンショット）: `[pad-map] status=loaded source=file:runner_config/controller_map.ini bound=16/16` ＋ `[pad-map] button=<名称> bindings=<トークン>` ×16（MAP_DUMP=1）。source が `defaults (... cannot open ...)` ならファイル未読込（cwd/パス確認）。
2. **HID 初期化**: `[pad-hid] status=init initialized=1 controllers=1`。
3. **デバイス選択**: `[pad-hid] status=select port=0 instance=<n> vidpid=054C:0DF2 name="DualSense Edge Wireless Controller" source=env-vidpid`（-PadVidPid 指定時。source=fallback は第一発見device）。
4. **ポーリング**: `[pad-hid] status=poll port=0 controllers=1 identity=Sony-candidate vendor=1356 product=3570 name=... btns=0x...`（初回 8 回までログ）。
5. **入力変化**: `[padread] vblank=<n> port=0 slot=<n> source=hid btns=0x<mask> pressed=0x<押下bit> read=<n> controllers=1`。
   - 変化時＋256 read ごと定期・**cap 128 行/run**（超過後は出力停止 → 割当確認を先に行い、長尺プレイは run を分けるか cap 拡張を別途判断）。
   - `pressed` = active-low 反転済みの押下 bit（`~btns & 0xFFFF`）。

## PS2 ボタン mask 正典表（ユーザー提供 2026-12-14・ggpo-online-stage 追加40）

押下 = `0xFFFF & ~buttonBits`（active-low）。[padread] の `pressed=` と照合する値:

- SQUARE 弱パンチ = 0x8000 ・ CROSS 弱キック = 0x4000 ・ TRIANGLE 強パンチ = 0x1000 ・ CIRCLE 強キック = 0x2000
- R1 ブースト = 0x0800 ・ L1 = 0x0400 ・ L2 = 0x0100 ・ R2 = 0x0200
- UP = 0x0010 ・ RIGHT = 0x0020 ・ DOWN = 0x0040 ・ LEFT = 0x0080
- START キャラ選択確定/進行 = 0x0008 ・ SELECT = 0x0001 ・ L3 = 0x0002 ・ R3 = 0x0004

同時押しは mask の OR（例: SQUARE+TRIANGLE = 0x9000 → pressed=0x9000）。

## 実機操作手順（ユーザー実施段階）

**開始の合図**: エージェントが「実機 run 開始」を報告（ntfy 含む）。ログ側合図: 最初の `[pad-hid] status=poll`（guest が pad read に到達した証拠）。ウィンドウが現れゲームが boot する（attract → タイトル）。

1. **認識確認**: `[pad-hid]` init/select/poll 行（agent がログ分析で立会可）。`controllers=1`・`vidpid=054C:0DF2`・`source=env-vidpid`・`identity=Sony-candidate` を確認。
2. **割当確認**（各ボタンを個別に短押し→離す・[padread] pressed= を表と照合）:
   - 面ボタン: SQUARE / CROSS / TRIANGLE / CIRCLE 個別。
   - 方向: UP / DOWN / LEFT / RIGHT 個別（D-pad とスティック倒しの**両方**を test — map は OR）。
   - ショルダー/トリガ/クリック: R1 / L1 / L2 / R2 / SELECT / L3 / R3 個別。
   - START 単独。
   - 目安: 1 button ≈ 2 行（press+release）。cap 128 行なので割当確認は先・全ボタン 1 サイクルで大半を消費する場合は run を分ける。
3. **ゲーム内確認（VS CPU 経路・1 パッド）**:
   - タイトル（PUSH START 表示）で START → メインメニュー（既定ハイライト = VS CPU・2026-12-14 Run A 実測）。
   - メニュー: 方向で項目移動（ARCADE / VS CPU / VS 2P / TRAINING ...）→ VS CPU で START 確定 → 1P キャラ選択（赤グリッド）。
   - キャラ選択: 方向でカーソル移動 → START 確定 → 2P パネル（VS CPU 経路では CPU 側・START で進行 → VS intro）。旧 nav 実測の進行鎖 = START×4（title→menu 確定→1P 確定→2P 確定→intro）。
   - バトル: 方向 = 移動・しゃがみ（DOWN）・ジャンプ（UP）・ガード（相手から離れる方向）・SQUARE/CROSS = 弱パンチ/弱キック・TRIANGLE/CIRCLE = 強パンチ/強キック・R1 = ブースト。
4. **取りこぼし・二重反映**: 保持系入力（方向押し Continue）で [padread] は press 1 行＋release 1 行のはず。**二重反映** = 物理 1 押しに対して press edge が 2 回。**取りこぼし** = 物理の押下回数と press edge 数が不一致（edge が現れない）。ユーザーの押下回数を横に数えて照合する。
5. **入力遅延**: 画面応答の体感（ subjective）＋ guest 側検出粒度 = 1 frame（≤16.7ms・SDL ポーリングは readController 毎イベント pump）。**正確な ms 計測は新計装が必要**（host 側押下 timestamp 対 vblank — 本段階では行わない・必要なら別途 ON/OFF 対照付きで判断）。
6. **停止**: ゲームウィンドウを閉じる（または taskkill）。終端 dump は `scratch/runs/<RunName>/` に出力される（従来どおり）。

## 失敗判定

- `[pad-hid] status=init initialized=0` → SDL GameController subsystem 失敗（SDL build/link 問題）。
- `controllers=0` → 実機が HID GameController として開けない（接続/Bluetooth/バッテリー確認・再接続。HIDGamepad クラスが空だった 2026-12-05 時点の既知事象は再接続で解消実績）。
- `[padread]` に `source=hid` が見えず `source=keyboard` ばかり → HID 経路をバイパス（正典スクリプトは `PS2X_PAD_FORCE_KEYBOARD` を除去済み・他 env 漏れと `PS2X_PAD_HID_BACKEND=0` を確認）。
- `source=hid` は出るが `[padread]` がない → guest が pad read に未到達（boot ログと elf パスを確認。現行 main は boot 早期から pad read する実績あり — item1_det_diag で vblank 149 から連続 read）。
- `pressed=` が表と不一致 → `[pad-map]` ダンプで effective binding を確認（map ファイル未読込 = source=defaults・トークン誤り = parse error ログ）。
- `0xC0000135`（起動時 DLL 不足）→ 隣接 DLL 欠落（29 ファイル一式は 2026-12-14 準備時存在確認済み）。
- ウィンドウが出ない / GPU 初期化失敗 → `[gs-backend] mode=gpu` ログを確認。**CPU GS へ黙って戻さない**（GPU 初期化失敗時はエラー終了・恒久決定 2026-12-11）。
- 操作しても画面が進まない → [padread] は出ているか確認（出ている = HID 経路正常・ゲーム側進行の問題。出ない = 上記 failures 該当）。

## 履歴

- **2026-12-04/05 版**（superseded）: vendor_fps ツリー・Mode A（起動・採取確認 短尺）/ Mode B（長尺 120000 vblank・GPU authoritative）の採取 run 形式。wall（≈98500・0x1e1a70）前提・`PS2X_SCHED_DETERMINISTIC=1` + `PS2X_STATE_HASH=100` + scenario 併用。現行は main 線 wall 解消済み・STATE_HASH crawl 確定（2026-12-12）・決定論は GGPO 前提条件のため、interactive 実機検証は本手順の形式（det なし・hash なし・合成入力なし・HID のみ）に更新。
- **2026-12-07**（task 2026-12-07-backlog3-controller-device-selection）: デバイス選択（VID:PID/INDEX env）＋ `-Interactive` 正典統合の準備。実機テストは未実施のまま（ユーザー帰宅待ち）。DualSense Edge 実機 VID:PID = 054C:0DF2 を実機+selftest で確認。
- **2026-12-14**（本版）: 統合ツリー Release LTCG exe・正典 `-Interactive`（det/GGPO/合成入力除去・MAP_DUMP 追加・-ExePath/-PadVidPid スイッチ）で実機検証準備。controller_map.ini 方向キー = D-pad ∪ LSTICK。