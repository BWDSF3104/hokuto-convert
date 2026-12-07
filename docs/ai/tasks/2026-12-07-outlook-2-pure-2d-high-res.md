# 展望2: 純2Dの高解像度化（GS 提示スケールをランチャー設定化）

**Status**: **実装＋検証済み（2026-12-07）** — guest frame buffer 640x448 は不変（提示層のみ）。ランチャー（native Win32 dialog）に GS 提示スケール設定（Scale コンボ 1x〜4x）を追加し、`PS2X_PCSX2GS_SCALE` へ展開。検証: selftest（ini 読込含む）／state-hash A/B **DETERMINISTIC**（guest 実行不変＝提示のみ）／表示 run（scale=2・frame 生成実測）完了。改善案は記録のみ（実装しない）。

**不変条件（スコープ）**: guest 側 frame buffer は 640x448 のまま（内部解像度・ゲームロジック・可視領域の変更なし）。変更は提示層のみ。pcsx2gs DLL・third_party は非変更。

## 機構（確定済み・変更なし）

`PS2X_PCSX2GS_SCALE`（env）→ `ps2_runtime.cpp:347-349`（`params.scale = strtof(...)`）→ `gs_pcsx2_backend.cpp:588`（`m_params.scale = m_config.scale`）→ DLL `open(&m_params)` → `Bridge.cpp:268`（`options.UpscaleMultiplier = std::max(1.0f, params->scale)`）。PCSX2 標準の内部解像度倍率（host 側のみ）であり、guest state には触れない。ランチャーは従来 `PS2X_PCSX2GS_SCALE="1"` をハードコードしていた（旧 `launcher_win32.cpp:100`）→ 本タスクで設定値へ置換。

## 実装（scratch\vendor_unified\PS2Recomp → vendor\unified 同期済み）

| file | 変更 |
|---|---|
| `ps2xRuntime/src/launcher/launcher_win32.h` | `Settings.gsScale`（int・既定 1・コメント付き・ユーザー先行追加分を維持） |
| `ps2xRuntime/src/launcher/launcher_win32.cpp` | `ApplyEnv`: ハードコード `"1"` を `s.gsScale` へ（`<1` は 1 へクランプ・DLL 側も 1.0 floor の二重防御）。`PrintEnv`: `PS2X_PCSX2GS_SCALE` を出力キーへ追加（selftest で値確認可能に） |
| `ps2xRuntime/src/launcher/main.cpp` | `launcher.ini` に `gs_scale` 読込／書込（既定 1）。UI: Performance group に **Scale** コンボ（`CBS_DROPDOWNLIST`・`kIdScaleCombo=1008`・選択肢 `1x (native)`／`2x`／`3x`／`4x`・`(guest FB 640x448)` ヒント）追加。`ReadControls` で `gsScale` 読込（1〜4 外はエラー）。`CBN_SELCHANGE` でステータスバーに「Presentation scale: Nx (guest frame buffer stays 640x448)」フィードバック。レイアウト: Performance group 76→104・ボタン y 188→212・client 232→268（ステータスバーと重ならない）。**C4819 修正**: 既存の em dash（U+2014）を ASCIIハイフンへ（コードページ 932 警告排除・ビルド無警告化） |
| `tools/analysis/r004/unified_line_run.ps1` | `-GsScale` 引数追加（int・既定 1・`<1` クランプ）＝正典ランナーの「新条件はここへ switch」方針に従う参数化。profiles.json は不変更。既定動作は従来と同一 |

生成物（`register_functions.cpp`・`generated/`・`ps2_recompiled_functions.*`）・third_party は非変更（guest コード変更なし）。

## ビルド

`pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build -Target hokuto_launcher` → exit 0・**警告なし**（C4819 修正後）。成果物 `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/hokuto_launcher.exe`。

## 検証結果（2026-12-07・実測）

### 1. selftest（env 組立・ini 読込）

- 既定（ini なし）: `[launcher-env] PS2X_PCSX2GS_SCALE=1`（他 env・157 解像度列挙も従来どおり）。
- `launcher.ini` に `gs_scale=3` 記述時: `PS2X_PCSX2GS_SCALE=3`（ini 読込経路検証）。検証後テスト ini は `kilo-safe-remove` で削除（ビルド dir に残留させない）。

### 2. guest 不変性（state-hash A/B・scale 1 vs 2）

正典ランナー `tools/analysis/r004/unified_line_run.ps1 -Line main -Diag -SemaDiag -TargetVblank 20000`（現行 mainline 慣習＝検証 run は `-SemaDiag` 常時待機）:

| run | scale | 終端 | hashes |
|---|---|---|---|
| `outlook2_ab_scale1_state` | 1 | reason=target-vblank・vblank=20000・63.4s | 201 |
| `outlook2_ab_scale2_state` | 2 | reason=target-vblank・vblank=20000・62.6s | 200 |

`r011_state_hash_compare.py` → **verdict=DETERMINISTIC**・common_vblanks=200・全 19 フィールド一致（ram/ctx/sched/eeCycle/heapEnd/parts_* 等・first_diff 空）。**提示スケールは guest 実行に影響しない＝guest 不変性は成立**。
補足証拠: `[pcsx2gs-open] size=640x448 scale=1.00 / 2.00`（guest FB・child window とも 640x448 のまま）。

### 3. 表示 run（scale=2・高解像度 window）

`outlook2_scale2_display`（`-SemaDiag -TargetVblank 20000 -GsScale 2 -DisplayMode windowed -DisplayWidth 1280 -DisplayHeight 720`）:

- 終端: reason=target-vblank・vblank=20005・55.0s。
- `[pcsx2gs-open] size=1029x720 scale=2.00`（10:7 pillarbox 子 window＋scale 2。展望1 の AR 適合と両立）。
- **frame 生成実測**: `frame=1 frame_source=gs-read-local:display1 nonblack=228692`・`frame.png` 223,562 bytes。目視確認＝実ゲーム内容（SHIN シーン・セリフ文字・stage 背景・レターボックス帯）。
- **guest FB 不変の提示側証拠**: readback size=640x478（guest frame buffer は scale=2 でも native のまま）。
- FPS: 20005/55.0s ≈ **363/s**（-Diag なしの表示 run）。

### 4. FPS 記録（vblank  throughput・run 間比較）

| run | 構成 | FPS（vblank/s） |
|---|---|---|
| `outlook2_ab_scale1_state` | 640x448・scale 1・[Diag,SemaDiag] | ~315 |
| `outlook2_ab_scale2_state` | 640x448・scale 2・[Diag,SemaDiag] | ~320 |
| `outlook2_scale2_display` | 1280x720・scale 2・[SemaDiag] | ~363 |
| （参考）`outlook1_verify_1280` | 1280x720・scale 1・旧 exe・[Diag] | ~348 |

scale 1 vs 2（同条件）は 315 vs 320＝ノイズ範囲。**2x 提示の性能コストは測定不能**。

## 注記（調査中に見つかった既存事象・本タスク起因ではない）

- 現行 exe（14:19 ビルド）で `-Diag` のみの run は vblank 12446（pc=0x1cd0b0・latent sema 待ち）で stall net 発火（run `outlook2_scale1_state`・scale=1 で発生＝スケール非起因）。現行 mainline 慣習は検証 run の `-SemaDiag` 常時待機（r073=400015 完走／r074=236826 stall 等）であり、本 A/B は `[Diag,SemaDiag]`（r063 組合せ）で両 run とも target 到達を確認。stall 自体は main-wall タスクのwalls 調査対象（backlog 参照）。
- `[pcsx2-gs] DX11, scale 2 (0x0)` の内部解像度は open 時点の `GSgetInternalResolution` が 0x0 を出力（初回 frame 前）。内部 2x 自体はログ直接確認不可だが、機構は `Bridge.cpp:268 UpscaleMultiplier` で確定済み。

## 改善案（記録のみ・実装しない・ユーザー一括指示待ち）

1. **実行中スケール切替**: DLL は `SetScale` API 既存（`Bridge.cpp:469`・`GSUpdateConfig` 経路）。ホットキー／runner 側 wiring で起動時以外も切替可能に。
2. **スケール段の拡張／自由入力**: 現状固定 1x〜4x。spinner／edit 併用で任意値（DLL は float・1.0 floor）や 6x/8x 等への拡張余地。
3. **解像度連動の推奨**: 選択中 display 解像度に収まる整数倍を推奨／警告（例: 1280x720 に対して 2x=1280x896 は子 window に対して過大）。
4. **画質 options のランチャー露出**: `PS2X_PCSX2GS_OPTIONS` の `native_scaling`／`bilinear_upscale`／`present_filter`／`fxaa`／`cas` 等を UI 化（展望1 ドラフトの既存 DLL 機序）。
5. **HD テクスチャ pack**: `texture_dir` 機序は DLL 既存。展望2 の資産側（高解像度化の実質的鮮度向上）はこれと併用が本命候補。
6. **dod.ini ssaa/supersampling ローダー**: 本ツリー未結線（展望1 open question 6）。移植か見送りか判断待ち。
7. **実効提示解像度の表示**: launcher 上で scale × 子 window 適合後の実効解像度を計算表示。
8. **内部解像度のログ検証**: `GSgetInternalResolution` を初回 frame 後に-query する diagnostic 追加で 2x 内部解像度をログ実測可能に（検証資産改善）。
9. **スケールの per-resolution プロファイル**: 解像度選択ごとにスケール既定を記憶。

## 成果物

- commit（vendor\unified 同期＋tools＋本ファイル）: 下記 §コミット 参照。
- run 証跡: `scratch/runs/outlook2_ab_scale1_state/`・`outlook2_ab_scale2_state/`・`outlook2_scale2_display/`（log・meta.txt・frame.png）。scratch 配下＝git 外（証跡は task 記録で参照）。