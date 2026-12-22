# iopSubsystem delta 化の差分案（設計のみ・未実装）

対象: save 内訳で最大の `iopSubsystem`（fixed2 judge 実測 53µs/save・remainder の 50.0%・§6.135）。page-diff 再測の判定後に着手する。実装は本案の承認後・1 PR 単位。

## 現行

- `ps2_runtime.cpp` `captureRemainderState`: `m_iopSubsystem->captureState(out.iopState, remDelta)`（`remDelta = PS2X_REMAINDER_DELTA && rdramDeltaEncoded`）。
- `iop_subsystem.cpp` `captureState`: `emulator.captureState(out.emulator, skipOwned)` + `moduleManager.captureState(out.moduleManager)`。`skipOwned=true` のとき owned bitmap のみ省略（delta エントリ限定・full/base は anchor として全保持）。
- `remDeltaMask` bit0 で owned スキップを記録し、load 側で live bitmap を継承する。
- **IopMemory の dirty ページ機構は既存実装済み**: `PS2X_IOP_RAM_PAGE_DIFF`（既定 ON）で dirty 4KB ページのみコピー（`m_pageDirty`・battle window p99=46/512 ページ）。したがって本案の対象は RAM ではなく、残りの sub-captureState（kernel・cdvd・rpc・intrman・timrman・ioman・imports・scratch・hardware・allocations・sio2・spu2）への dirty ゲート伝播である。

## 差分案（delta エントリ限定）

1. **RAM は既存の dirty ページ機構を流用する**: `PS2X_IOP_RAM_PAGE_DIFF`（既定 ON）の `m_pageDirty` をそのまま使う。`PS2X_IOP_DELTA` は RAM には触らない。
2. **非 RAM sub-captureState の dirty ゲート**: kernel・cdvd・rpc・intrman・timrman・ioman・imports・scratch・hardware・allocations・sio2・spu2 に「前回 capture 以来変更あり」フラグを持たせ、delta エントリでは変更があった sub-captureState のみ実行する。変更なしの delta では省略し、load 側は live 状態を継承（`remDeltaMask` の新規 bit で記録）。
3. **moduleManager**: ロード／アンロード時のみ dirty。変更なしの delta では `moduleManager` 部分を省略し、load 側は live 状態を継承（`remDeltaMask` の bit1 で記録）。
4. **ゲート**: 新 env `PS2X_IOP_DELTA`（既定 OFF・cached bool）。ON のときのみ delta エントリで dirty 経路を使う。OFF は現行挙動と bit 一致。
5. **安全性**: dirty フラグは保存・復元しない（load 時にクリア）。restore は anchor（full/base）から再構築してから delta を適用する既存モデルを維持。

## 変更範囲（ファイル単位）

| ファイル | 変更内容 |
|---|---|
| `ps2xIOP/src/emulator/iop_emulator.cpp`（＋ヘッダ） | CPU レジスタ・メモリページ dirty フラグの追加・`captureState` の dirty 経路 |
| `ps2xIOP/src/emulator/core/iop_memory.cpp` | ページ書き込み時の dirty ビット設定 |
| `ps2xIOP/src/iop_subsystem.cpp` | `captureState` に `PS2X_IOP_DELTA` ゲート・`remDeltaMask` bit1 の記録 |
| `ps2xIOP/src/iop_module_manager.cpp` | moduleManager dirty フラグ（ロード／アンロード時） |
| `ps2xRuntime/src/lib/ps2_runtime.cpp` | `remDeltaMask` bit1 の割り当て・load 側の live 継承（既存 bit0 と同型） |
| `ps2xRuntime/include/ps2_runtime.h` | `IopStateSnapshot` の dirty ページ表現（`std::vector<uint32_t>` のページリスト） |

生成物（`generated/`）・`register_functions.cpp` は変更しない。1 PR 単位で、上記 6 ファイルのみ。

## 検証条件（合格基準・スクリプト対応表）

| # | 基準 | 手段 |
|---|---|---|
| 1 | spill 監査不要（生成物不変） | 生成物 aggregate `f2bc5729…` の一致確認（`compute_aggregate.py`） |
| 2 | dev precheck | `ninja_main_dev_noltcg.ps1 -Mode build`（`background_build.ps1 start`） |
| 3 | harness 両モード PASS | `rb-harness-114`／`rb-harness-full-114`（1200 frames・mismatch −1） |
| 4 | battle 成立 | `unify-fixed-verify-114`＋`verify_battle_established.py` |
| 5 | 決定論 | 同レシピ judge 間 `checksum_seat_compare.py` mismatch=0・`PS2X_IOP_DELTA` OFF/ON 両方で |
| 6 | 効果 | `save-breakdown-114` 同レシピ比較で delta 平均の改善を確認（現行 delta 210.5µs・remainder 117.0µs・`iopSubsystem` 53µs/save を基準） |
| 7 | 既定 OFF | env 未設定／`0` で現行挙動と bit 一致（既定化は別途ユーザー判断） |

## precheck 一覧（実装投入前）

| # | precheck | 手段 | 合格基準 |
|---|---|---|---|
| 1 | 生成物不変 | `python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated` | `f2bc5729…` と一致 |
| 2 | 変更範囲の限定 | `git diff --stat` | 上記 6 ファイルのみ |
| 3 | dev precheck | `background_build.ps1 start` → `ninja_main_dev_noltcg.ps1 -Mode build` | exit 0 |
| 4 | env 既定 OFF | コードレビュー＋`PS2X_IOP_DELTA` 未設定時の動作確認 | 現行挙動と bit 一致 |
| 5 | 専用 harness profile | `tools/build/profiles/relay-profiles.json` に `PS2X_IOP_DELTA=ON` 固定 profile を追加 | live へ `push_profile_patch` 済み |

## 検証手順（脚本化・実行順固定）

```powershell
# 0. 生成物不変の確認（iop delta は生成物に触らない）
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> f2bc57299484062c07b917b2e4fb77307455cae024f0d52d9ec5ec474a1f7291 を確認
# 1. dev precheck（background_build.ps1 start 経由）
pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build
# 2. judge（unified-release-ltcg-judge-114・manifest vendor/generated/flagcheck 確認）
# 3. harness（PS2X_IOP_DELTA=ON で投入）
background_build_remote.ps1 -Slug iop_delta_harness_delta -Profile rb-harness-114 -Detached
background_build_remote.ps1 -Slug iop_delta_harness_full -Profile rb-harness-full-114 -Detached
# 4. 2-seat verify（ON・unify-fixed-verify-114）+ battle 成立 + 決定論（OFF と ON 両方）
python docs/ai/tmp/verify_battle_established.py <seat1_err.log> <seat2_err.log>
python docs/ai/tmp/checksum_seat_compare.py <seat1_err.log> <seat2_err.log>
# 5. save 実測（ON・save-breakdown-114）+ 解析
python docs/ai/tmp/analyze_save_prof.py <summary.txt>
```

各ステップは前段 PASS のときのみ次へ進む。

## harness profile の使い方（整備済み）

- 専用 profile は用意済み: `iop-delta-harness-114`（delta・`-IopDelta`）／`iop-delta-harness-full-114`（full・`-Delta 0 -IopDelta`）。`run_rb_harness_114.ps1` の `-IopDelta` が `PS2X_IOP_DELTA=1` を設定する。
- 投入: `background_build_remote.ps1 -Slug iop_delta_harness_delta -Profile iop-delta-harness-114 -Detached`（full は `-Profile iop-delta-harness-full-114`）。
- OFF と ON の両方で harness 両モードを実行し、PASS を確認する（OFF は `rb-harness-114`／`rb-harness-full-114`）。

## レビュー用差分ポイント（関数単位）

| ファイル | 関数／箇所 | 変更内容 |
|---|---|---|
| `ps2xIOP/src/emulator/iop_emulator.cpp` | `captureState` | dirty ページリストを `IopStateSnapshot` に詰める経路（`PS2X_IOP_DELTA` ON・delta エントリのみ） |
| `ps2xIOP/src/emulator/core/iop_memory.cpp` | メモリ書き込み関数 | ページ書き込み時に dirty ビット設定 |
| `ps2xIOP/src/iop_subsystem.cpp` | `captureState` | `PS2X_IOP_DELTA` ゲート・`remDeltaMask` bit1 の記録 |
| `ps2xIOP/src/iop_module_manager.cpp` | `captureState`／ロード・アンロード | moduleManager dirty フラグ・変更なし delta では省略 |
| `ps2xRuntime/src/lib/ps2_runtime.cpp` | `captureRemainderState` | `remDeltaMask` bit1 の割り当て・load 側の live 継承 |
| `ps2xRuntime/include/ps2_runtime.h` | `IopStateSnapshot` | dirty ページ表現（`std::vector<uint32_t>` のページリスト） |

レビュー基準: (1) full/base は従来どおり全保持、(2) dirty フラグは保存・復元しない、(3) `PS2X_IOP_DELTA` OFF は現行と bit 一致、(4) 生成物不変。

## 実装開始条件（2026-12-23）

- judge（`stage2_21d6f0_judge`）完了後に対象ツリーへ適用する。judge 実行中の `scratch/vendor_unified` 編集は sync 競合のため禁止。
- 実装範囲: `IopEmulator::captureState`（`iop_emulator.cpp` L1007）の各 sub-captureState（memory・kernel・cdvd・rpc・intrman・timrman・ioman・imports）への dirty ゲート伝播。`IopMemory` のページ書き込み経路に dirty ビット設定を追加する。
- 生成物（`generated/`）は変更しないため、変換投入とは独立に進められる。

## 投入準備チェックリスト（judge 判定後に即投入）

- [x] 変更範囲（6 ファイル）・合格基準・precheck 一覧を確定
- [x] 専用 harness profile（`iop-delta-harness-114`／`-full-114`）を live へ push 済み
- [x] `iop_delta_precheck.ps1` の dry-run PASS
- [x] 実装（2026-12-23 深夜・nested `7d5f6b9`）: 対象は kernel・rpc・intrman・timrman・ioman・imports・moduleManager のみ。dirty フラグは入口で立て capture で消す過剰近似方式（取りこぼしは性能のみ）。memory/cdvd/modules は既存機構のまま。変更は ps2xIOP 18 ファイルのみ・generated/ps2_runtime 不変。skip は `IopEmulatorSnapshot::deltaSkipMask`／`IopStateSnapshot::moduleManagerSkipped` に記録し、restore はスキップ bit のみ live 継承。
- [x] dev precheck（exit 0・12 分 32 秒）→ judge `iop_delta_judge`（02:34 JST・manifest vendor `7d5f6b9`・generated `8f37a60d`・flagcheck PASS・exe 58,822,656B）。
- [x] harness 両モード（ON delta/full・OFF delta/full すべて PASS・§6.171）→ 2-seat verify（battle・決定論 mismatch=0・step メニュー支配で harness burst が権威）→ `save-breakdown-114`（ON・`iopSubsystem` 53→37.5µs・remainder 117.0→83.0µs）。判定: 保持（既定 OFF のまま）。

## リスク

- dirty フラグの取りこぼしは restore 不整合（決定論崩壊）につながるため、harness 両モード＋決定論を必須とする。取りこぼしが疑われる場合は即時 OFF に戻す。
- 効果見積もり: delta −20〜−40µs、full −200〜−300µs（`save-breakdown-design.md` の優先順位表 #2）。
