# R004 dispatch candidate loop 恒久作業計画

**Status**: 有効（恒久参照・新規セッション用入口）
**Branch**: `experiment/r010-callback-stack-isolation`

**2026-12-15 棚卸し**: candidate loop は**飽和**（crash 側 diag128 終端 0x1fb510・vblank30700 横ばい。main_capture チェーンは wait 系統 0x28a1b4/0x28a1cc まで進行・適用可能 jump-in 候補なし。2026-12-08 auto-op 探査で新規候補なし）。後続調査＝wait/stall 系統の機構解析（KI-20261204-25 優先度反転 pattern・ggpo-online-stage 追加26 / KI-45）。以下の「現在の状態（2026-11-30 diag90 更新）」と「次アクション」は 2026-11-30 diag90 期の歴史スナップショット—現行状態は current-task.tsv（権威）と r004-jump-in-gap-loop.md §候補状態表を参照。

## 目的

R004 で scheduler / dynamic dispatch が呼ぶ未登録 handler を、実行観測と生成コード照合で分類し、安全な候補だけを dispatch table へ batch 登録して blocker を進める。

## 現在の状態（2026-11-30 diag90 更新）

- 直近 run 状態:
  - diag87: `last_pc=0x1fdd70` 完了。candidate `0x1fdd70` apply / combined audit PASS。
  - diag88: `exit:0` / elapsed `17分51秒` / log `1,116,695` bytes @ `12:05:00` / `last_pc=0x1fdd00` / `RA=0x28112c` / `[run] exiting loop` あり。diag87 vs diag88 state compare `DETERMINISTIC`。harvest `scratch/r004_candidates_diag88_run.txt` = `0x001FDD00` 1件。candidate `0x1fdd00` apply / raw audit PASS。
  - diag89: `exit:0` / elapsed `16分27秒` / log `1,109,619` bytes @ `12:34:38` / `last_pc=0x1fdcf0` / `RA=0x280dd4`。diag88 vs diag89 state compare `DETERMINISTIC`。harvest `scratch/r004_candidates_diag89_run.txt` = `0x001FDCF0` 1件。candidate `0x1fdcf0` apply / raw audit PASS。
  - diag90: build 完了 `exit:0` / elapsed `1分26秒` / exe `56,499,712` bytes @ `12:39:16`。boot probes 4段階 `exit=0`。`diag90_fast_1fdcf0_run` 実行中。次 blocker が `0x1fdcf0` 以降へ進むかを確認する。

- 実行完了済み:
  - diag53 build / run91: `0x247150` 通過、次 `0x1fff80`
  - diag54 build / run92: `0x1fff80` 通過、次 `0x23f800`
  - diag55 build / run93-95: `0x23f800` 通過、次 `0x24f790`
  - diag56 build / run96: `0x24f790` 通過、次 `0x1fca30`
  - diag57 build / run97-100: `0x1fca30` 通過、次 `0x1e2ad0`。決定論 4 run（baseline / virtual の同一 env 反復）実施
  - diag58 build / run101: `0x1e2ad0` 通過、次 `0x23a330`
  - diag59 build / run102: `0x23a330` 通過、次 `0x2472c0`
  - diag60 build / run103: `0x2472c0` 通過、次 `0x23f6f0`。
  - diag60 run104 scheduler deterministic: 同じ `0x23f6f0` で停止。`0x23f6f0` apply 済み・diag61 build 完了（exe 56,471,040 bytes @09:04:35）。run105 / run106 は `InitWindow` 付近で `exit:-1073741819` で初期停止。`0x23f6f0` 通過未確認。diag62 revert-diag61 build 完了（scratch vendor だけ revert / exe 56,470,528 bytes @10:08:27）。run107 revert baseline 完了（`exit:0` / 12分33秒 / log `1,026,765` bytes @10:26:11 / `last_pc=0x23f6f0` / heap summary 同一）。初期停止未再現。local tracked snapshotは revert 済み、GitHub HEADの candidate commitは保留。
  - diag63 build / run108 (`r010_diag63_runner_guard0_diag`): `exit:0` / elapsed `16分2秒` / log `1,063,014` bytes @ `2026-11-29 14:43:17` / `tick=6360` / `last_pc=0x23f6f0` / `RA=0x280dd4` / heap summary `heapBase=0x39b100 heapEnd=0x1fcb180 heapLimit=0x2000000 maxAllocEnd=0x1fcb180 callbackTop=0x1fd8000 minGap=0x10e80 worstGap=0xce80 blocks=3 allocCount=3 allocFailCount=0 guardHits=0 guardSkips=0 guard=off`。log tail `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x23f6f0` まで到達。harvest `scratch/r004_candidates_diag63_run108.txt` は `candidate_count=1` / `0x0023F6F0 REGISTER_BLOCK_ENTRY` / `registered=False` / `code_loc=True`。run107に対する実行完了条件は PASS。log が run107 より大きいのは diag63 の追加診断出力を含むため。
- run96 完了確認（確定）:
  - `r004_gen_diag56_run96_batch.status`: `exit:0`
  - elapsed `13分4秒`、log `1,030,822` bytes @ 2026-11-29 05:52:49
  - log tail: `scheduler-collect-complete reports=1 last_pc=0x1fca30` → `[run] exiting loop`
  - heap / callback summary: `heapEnd=0x1fcb180` / `maxAllocEnd=0x1fcb180` / `callbackTop=0x1fd8000` / `minGap=0x10e80` / `allocFailCount=0` / `guardHits=0`
  - `s4primary_obj[0x68]=0xab201c`、`s4primary_hnd[0x68+0x0..0xc]=0x24f790 / 0x24f680 / 0x1fc9e0 / 0x24f670`
- run96 candidate（apply 済み・diag57 build 中）:
  - `0x1fca30` `REGISTER_BLOCK_ENTRY` / function range `0x1FAFF0-0x200220` / `code_loc=True`
  - generated `ps2_recompiled_functions_part_008.cpp`: `case 0x1fca30u: goto label_1fca30;` と `label_1fca30:` を追加
  - register: `g_ps2RecompiledFunctionTable[258698] = sub_001FAFF0_0x1faff0; // 0x1fca30`
  - raw audit PASS。selftest PASS
- run97 / run100 candidate（apply 済み・diag58 build 予定）:
  - `0x1e2ad0` `REGISTER_BLOCK_ENTRY` / function range `0x1E20C0-0x1E2D80` / `code_loc=True`
  - generated `ps2_recompiled_functions_part_007.cpp`: `case 0x1e2ad0u: goto label_1e2ad0;` と `label_1e2ad0:` を追加
  - register: `g_ps2RecompiledFunctionTable[232114] = sub_001E20C0_0x1e20c0; // 0x1e2ad0`
  - raw audit PASS（run97 candidate・run100 candidate）
- run101 candidate（apply 済み・diag59 build 完了）:
  - `0x23a330` `REGISTER_BLOCK_ENTRY` / function range `0x239440-0x23A860` / `code_loc=True`
  - generated `ps2_recompiled_functions_part_010.cpp`: `case 0x23a330u: goto label_23a330;` と `label_23a330:` を追加
  - register: `g_ps2RecompiledFunctionTable[321738] = sub_00239440_0x239440; // 0x23a330`
  - raw audit PASS
- run102 candidate（apply 済み・diag60 build 完了・run103 で通過）:
  - `0x2472c0` `REGISTER_BLOCK_ENTRY` / function range `0x2464A0-0x2474B0` / `code_loc=True`
  - generated `ps2_recompiled_functions_part_011.cpp`: `case 0x2472c0u: goto label_2472c0;` と `label_2472c0:` を追加
  - register: `g_ps2RecompiledFunctionTable[335022] = sub_002464A0_0x2464a0; // 0x2472c0`
  - raw audit PASS
- run103 candidate（一時 apply 済み・diag61 build 完了・run105/106 初期停止で通過未確認・local snapshot revert 済み）:
  - `0x23f6f0` `REGISTER_BLOCK_ENTRY` / function range `0x23F5D0-0x23FDD0` / `code_loc=True`
  - generated `ps2_recompiled_functions_part_010.cpp`: `case 0x23f6f0u: goto label_23f6f0;` と `label_23f6f0:` を追加
  - register: `g_ps2RecompiledFunctionTable[327098] = sub_0023F5D0_0x23f5d0; // 0x23f6f0`
  - raw audit PASS
- 現行 applied candidate set（local snapshot）: `runner_config/harvest/r004_candidates_diag49_59_applied.txt`
  - `candidate_count=86` / `block_count=82` / `func_start_count=4` / 問題 0 / `verdict=PASS`
  - tracked snapshot audit も同条件で PASS
  - `0x23f6f0` を含む `r004_candidates_diag49_60_applied.txt` は local snapshot から除去済み。GitHub HEAD の candidate commit は別の保留状態。
- harvest は恒久ツールへ統合: `tools/r004/r004_harvest_run_targets.py`
  - 実行ログの `[EeScheduler:missing-target]`（`pc=`）と `[guest-branch:missing-target]`（`target=`）を抽出
  - `target=0x0` sentinel は既定除外（`--include-sentinel` で含める）
  - tracked snapshot（`runner_sources/generated`・`runner_sources/runner/register_functions.cpp`）へ照合して verdict を付与し、applier / audit が読む candidate 形式で出力
- 安全 `$s4` harvest 修正は run91 以降で実測確認済み（`s4primary_*` READ_OK / `s4probe_*` READ_FAIL 識別が出力された）
- 决定論分離実験 `PS2X_GUEST_VIRTUAL_CLOCK` を scratch vendor へ追加済み。diag57 exe で run97 baseline / run98 virtual / run99 baseline repeat / run100 virtual repeat を実行した。同一 env 反復で `ram` / `ctx` / `sched` が vblank 100 から分歧し、virtual-clock 単独では决定論性を回復しなかった。次実験として `PS2X_SCHED_DETERMINISTIC=1` を `EeScheduler.cpp` に追加し、scheduler の host-clock pacing / late-vblank 再アンカーを EE cycle 基準へ分離した。diag60 build 完了。run103 baseline と run104 scheduler deterministic を実行した。run104 は run103 と同じ `0x23f6f0` で停止し、state-hash compare は run103 vs run104 で `ram` / `ctx` / `sched` vblank100分歧、`eeCycle` vblank2400分歧、verdict NON_DETERMINISTIC。scheduler host-clock 除去単独では决定論性を回復していない。

## 次アクション

```text
1. diag60 build 完了確認済み（exit:0・exe 56,470,528 bytes @ 07:49:25）
2. run103 baseline 完了確認済み（`0x2472c0` 通過、次候補 `0x23f6f0` harvest済み）
3. run104 determinism 完了（同一 exe、`PS2X_SCHED_DETERMINISTIC=1`。同じ `0x23f6f0` で停止）
4. run103 vs run104 state-hash compare 完了（NON_DETERMINISTIC。同一 env scheduler on 反復は未実施）
5. `0x23f6f0` apply / audit / snapshot 完了。diag61 build 完了。run105 / run106 初期停止。diag62 revert build 完了。run107 revert baseline 完了（初期停止未再現）。
6. run107 harvest で `0x23f6f0` が再び unregistered blocker。candidate 起因の相関は強いが初期停止地点未確定。`sub_0023F5D0_0x23f5d0` 静的解析では、`label_23f6f0` は `0x280dcc` の indirect `jalr $v1` からの return target `0x280dd4` を持つ handlerと整合し、callee `0x20d090` / `0x1cf990` / `0x238480` / `0x1ce2d0` / `0x1cedc0` / `0x1ce130` と return target は登録済み。ただし run105 / run106 の access violation は DISPLAY初期化以前で、`0x23f6f0` 実行に到達した証拠はない。
7. GitHub HEAD の `0x23f6f0` candidate commit を revert するか保留するか、静的解析結果で判断する。
8. diag63 run108 PASS。candidate 状態は A（`case=False label=False register=False`）を維持。PDB probe build `r012_pdb_probe_build_diag64` を `scratch/build/PS2Recomp_release_pdb` で開始済み。この build には boot probe と R011 component hash 変更を含める予定。
```

## 次アクション用コマンド

### 1) harvest と candidate apply

```text
python tools\r004\r004_harvest_run_targets.py --log scratch\r004_gen_diag53_run91_batch.log --out scratch\r004_candidates_diag53_run91.txt
python tools\r004\pipeline\r004_apply_dispatch_entries_v2.py scratch\r004_candidates_diag53_run91.txt
python tools\r004\pipeline\r004_apply_dispatch_entries_v2.py scratch\r004_candidates_diag53_run91.txt --apply
```

出力先は `scratch\` にする（`runner_config\harvest\` へ直接書かない。`snapshot_runner_sources.py` が `runner_config\harvest` を rmtree して `scratch\` 側の `r004_candidates_diag*.txt` をコピーし直すため、直接書いたファイルは snapshot で消える）。

期待: diag53 は `candidates_applied=3`（0x29a324 / 0x29a354 は case/label 既存なので generated edit は 2 件、register は 3 行）。

### 1A) 撤回が必要な場合（恒真条件の旧 unapply は使用しない）

```text
python tools\r004\r004_revert_dispatch_entries.py --candidate scratch\r004_candidates_diag53_run91.txt
python tools\r004\r004_revert_dispatch_entries.py --candidate scratch\r004_candidates_diag53_run91.txt --apply
```

dry-run 既定。既存 case / label を保護し、ツール挿入分だけ撤回する。

### 1B) `0x23f6f0` A/B 隔離 helper

```text
python tools/analysis/r004/r004_candidate_isolation_apply.py --root . --mode audit
python tools/analysis/r004/r004_candidate_isolation_apply.py --root . --mode none --backup
python tools/analysis/r004/r004_candidate_isolation_apply.py --root . --mode generated --backup
python tools/analysis/r004/r004_candidate_isolation_apply.py --root . --mode register --backup
python tools/analysis/r004/r004_candidate_isolation_apply.py --root . --mode both --backup
pwsh -NoProfile -File tools\analysis\r004\prepare_candidate_pdb_build.ps1 -Mode generated -BuildDir scratch\build\PS2Recomp_release_pdb_generated -ConfigureIfMissing -Build
pwsh -NoProfile -File tools\analysis\r004\prepare_candidate_pdb_build.ps1 -Mode both -BuildDir scratch\build\PS2Recomp_release_pdb_both -ConfigureIfMissing -Build
```

2026-11-30 時点の scratch vendor 状態: `0x23f6f0`, `0x2394a0`, `0x24f680` の candidate 形状はいずれも `case=True label=True register=True`。`0x23f6f0` の隔離 helper audit は `mode=B3` を示す。`generated` は candidate code だけ追加し dispatch table は A のまま。`both` が本来の candidate 形状。`register` は table だけ先行登録するため wrong prologue 危険があり、実施前に `generated` と `both` を先に確認する。

- 2026-11-29 PDB component pair 実測: `r013_pdb_statepair_diag64` / candidate `none` / `PS2X_SCHED_DETERMINISTIC=1` / `PS2X_STATE_HASH=100`。2 run とも `exit:0` / `last_pc=0x23f6f0` / heap summary 同一。state-hash compare は `verdict=DETERMINISTIC` で `fields_first_diff={}`。次は `generated` / `both` を同一 build dir 名で隔離 build/run する。
- `r014_pdb_generated_diag64` 完了: generated candidate B1 (`case=True label=True register=False`) build `exit:0`。B1 exe の boot phases は 4段階 `exit:0`。A/B1 artifacts を `scratch/debug_artifacts/A_none` と `scratch/debug_artifacts/B1_generated` に original filename で保全。
- `r015_pdb_b1_diag64_run` 完了: B1 full run `exit:0`。A baseline state compare は `verdict=DETERMINISTIC` / `fields_first_diff={}`、harvest は `0x23f6f0` 1件 `case=True label=True register=False` / `registered=False` / `hits=3`。generated-only では初期 AV 再現なし。- `r016_pdb_both_diag64` 完了: B3 (`case=True label=True register=True`) build `exit:0`。B3 boot phases は 4段階 `exit:0`。B3 artifacts を `scratch/debug_artifacts/B3_both` に保存。
- `r017_pdb_b3_diag64_run` 完了: B3 full run `exit:0`。初期 AV 再現なし、`0x23f6f0` を通過し、blocker は `0x2394a0` へ前進。次 candidate `0x2394a0` apply / audit 完了。`r018_pdb_diag67_candidate_2394a0_build` 完了: diag67 exe build `exit:0`。boot phases 4段階 `exit:0`。artifacts を `scratch/debug_artifacts/diag67_23f6f0_2394a0` に保全。- `r019_pdb_diag67_run` 完了: diag67 full run `exit:0`、`last_pc=0x24f680`、heap summary 同一。次 candidate `0x24f680` apply / audit 完了。`r020_pdb_diag68_candidate_24f680_build` 完了: `exit:0` / elapsed `58分26秒`; diag68 boot phases 4段階 `exit:0`; artifacts を `scratch/debug_artifacts/diag68_24f680` に保存。diag68 full runner `diag68_24f680_run` 完了: `exit:0` / log `1,058,150` bytes @ `2026-11-30 04:06:25` / `last_pc=0x1e2160` / `RA=0x1d575c` / heap summary 同一。harvest は `scratch/r004_candidates_diag68_run.txt` の `0x001E2160` `REGISTER_BLOCK_ENTRY` 1件。diag67 vs diag68 state compare は `verdict=DETERMINISTIC` / `fields_first_diff={}` だが最終 scheduler PC は `0x24f680` から `0x1e2160` へ前進。次 candidate `0x1e2160` apply / raw audit PASS、combined applied audit PASS。`diag69_fast_1e2160_build` 完了: fast control build `exit:0` / elapsed `3分42秒` / exe `56,489,984` bytes @ `2026-11-30 04:27:59` / 許容 warning `C4819`, `LNK4006`, `LNK4088`。diag69 boot phases 4段階 `exit=0`。diag69 fast runner `diag69_fast_1e2160_run` 完了: `exit:0` / elapsed `12分17秒` / log `1,058,111` bytes @ `2026-11-30 04:46:19` / `last_pc=0x1e2150` / `RA=0x1d570c` / heap summary 同一。harvest は `scratch/r004_candidates_diag69_run.txt` の `0x001E2150` `REGISTER_BLOCK_ENTRY` 1件。diag67/diag68 vs diag69 state compare は `NON_DETERMINISTIC`（vblank100 `parts_sched` / `sched`、vblank200 `ram`、vblank2400 `ctx` / `eeCycle` / `cpu` / `delay` / `gpr128`）だが、scheduler 最終到達 PC は `0x1e2160` から `0x1e2150` へ前進。次 candidate `0x1e2150` apply / combined audit PASS、`diag70_fast_1e2150_build` 完了: fast control build `exit:0` / elapsed `1分41秒` / exe `56,489,984` bytes @ `2026-11-30 04:50:44` / 許容 warning `LNK4006`, `LNK4088`。diag70 boot phases 4段階 `exit=0`。diag70 fast runner `diag70_fast_1e2150_run` 完了: `exit:0` / log `1,051,698` bytes @ `2026-11-30 05:04:22` / `last_pc=0x1e2d30` / `RA=0x1cea3c` / heap summary 同一。harvest は `scratch/r004_candidates_diag70_run.txt` の `0x001E2D30` `REGISTER_BLOCK_ENTRY` 1件。diag69 vs diag70 state compare は `DETERMINISTIC`。diag67/diag68 (PDB track) 対 diag69/diag70 (fast track) の分歧は candidate 単独原因でなく build track 側の差として扱う。次 candidate `0x1e2d30` apply / combined audit PASS、`diag71_fast_1e2d30_build` 完了: fast control build `exit:0` / elapsed `1分31秒` / exe `56,492,032` bytes @ `2026-11-30 05:07:53` / 許容 warning `LNK4006`, `LNK4088`。diag71 boot phases 4段階 `exit=0`。diag71 fast runner `diag71_fast_1e2d30_run` 完了: `exit:0` / log `1,054,493` bytes @ `2026-11-30 05:21:31` / `last_pc=0x24f670` / `RA=0x280f38` / heap summary 同一。harvest は `scratch/r004_candidates_diag71_run.txt` の `0x0024F670` `REGISTER_BLOCK_ENTRY` 1件。diag70 vs diag71 common vblank `100..12400` state compare は `DETERMINISTIC`。次 candidate `0x24f670` apply / combined audit PASS、`diag72_fast_24f670_build` 完了: fast control build `exit:0` / elapsed `1分27秒` / exe `56,492,032` bytes @ `2026-11-30 05:28:29` / 許容 warning `LNK4006`, `LNK4088`。diag72 boot phases 4段階 `exit=0`。diag72 fast runner `diag72_fast_24f670_run` は初回起動コマンドの env typo で stale 化し、正しい env で `-Force` 再起動後 `exit:0` / log `1,056,076` bytes @ `2026-11-30 05:42:51` / `last_pc=0x24f020` / `RA=0x280e00` / heap summary 同一。harvest は `scratch/r004_candidates_diag72_run.txt` の `0x0024F020` `REGISTER_BLOCK_ENTRY` 1件。diag71 vs diag72 common vblank `100..12500` state compare は `DETERMINISTIC`。次 candidate `0x24f020` apply / combined audit PASS、diag73 fast build 実行中。
- diag72 fast runner `diag72_fast_24f670_run` 完了: `exit:0` / elapsed `11分55秒` / progress `6120` / log `1,056,076` bytes @ `2026-11-30 05:42:51` / `last_pc=0x24f020` / `RA=0x280e00` / heap summary 同一。harvest は `scratch/r004_candidates_diag72_run.txt` の `0x0024F020` `REGISTER_BLOCK_ENTRY` 1件。diag71 vs diag72 common vblank `100..12500` state compare は `DETERMINISTIC`。次 candidate `0x24f020` apply / combined audit PASS。`diag73_fast_24f020_build` 完了: `exit:0` / elapsed `1分49秒` / exe `56,492,544` bytes @ `2026-11-30 05:46:18`; diag73 boot phases 4段階 `exit=0`; diag73 fast runner `diag73_fast_24f020_run` 完了: `exit:0` / `tick=6360` / log `1,062,767` bytes @ `2026-11-30 06:06:00` / `last_pc=0x24efc0` / `RA=0x280f38` / heap summary 同一。harvest は `scratch/r004_candidates_diag73_run.txt` の `0x0024EFC0` `REGISTER_BLOCK_ENTRY` 1件。diag72 vs diag73 common vblank `100..12500` state compare は `DETERMINISTIC`、diag73 は `vblank=12700` まで進行。次 candidate `0x24efc0` apply / combined audit `candidate_count=94` PASS、`diag74_fast_24efc0_build` 完了: `exit:0` / elapsed `1分26秒` / exe `56,493,056` bytes @ `2026-11-30 06:09:05`; diag74 boot phases 4段階 `exit=0`; diag74 fast runner `diag74_fast_24efc0_run` 完了: `exit:0` / elapsed `11分50秒` / `tick=6240` / log `1,057,305` bytes @ `2026-11-30 06:23:32` / `last_pc=0x24efa0` / `RA=0x280f38` / heap summary 同一。harvest は `scratch/r004_candidates_diag74_run.txt` の `0x0024EFA0` `REGISTER_BLOCK_ENTRY` 1件。diag73 vs diag74 common vblank `100..12700` state compare は `DETERMINISTIC`、diag74 は `vblank=12800` まで進行。次 candidate `0x24efa0` apply / combined audit `candidate_count=95` PASS、`diag75_fast_24efa0_build` 完了: `exit:0` / elapsed `1分25秒` / exe `56,493,056` bytes @ `2026-11-30 06:26:56`; diag75 boot phases 4段階 `exit=0`; diag75 fast runner `diag75_fast_24efa0_run` 完了: `exit:0` / elapsed `11分59秒` / `tick=6360` / log `1,058,461` bytes @ `2026-11-30 06:41:30` / final state hash `vblank=12800` / `last_pc=0x2000c0` / `RA=0x280dd4` / heap summary 同一。harvest は `scratch/r004_candidates_diag75_run.txt` の `0x002000C0` `REGISTER_BLOCK_ENTRY` 1件。diag74 vs diag75 common vblank `100..12800` state compare は `DETERMINISTIC`。次 candidate `0x2000c0` apply / combined audit `candidate_count=96` PASS、`diag76_fast_2000c0_build` 完了: `exit:0` / elapsed `1分30秒` / exe `56,493,568` bytes @ `2026-11-30 06:44:48`; diag76 boot phases 4段階 `exit=0`; diag76 fast runner `diag76_fast_2000c0_run` 完了: `exit:0` / elapsed `12分0秒` / `tick=6240` / log `1,058,625` bytes @ `2026-11-30 06:59:09` / final state hash `vblank=12800` / `last_pc=0x1fca20` / `RA=0x280dd4` / heap summary 同一。harvest は `scratch/r004_candidates_diag76_run.txt` の `0x001FCA20` `REGISTER_BLOCK_ENTRY` 1件。diag75 vs diag76 common vblank `100..12800` state compare は `DETERMINISTIC`。次 candidate `0x1fca20` apply / combined audit `candidate_count=97` PASS、`diag77_fast_1fca20_build` 完了: `exit:0` / elapsed `1分28秒` / exe `56,493,568` bytes @ `2026-11-30 07:02:20`; diag77 boot phases 4段階 `exit=0`; diag77 fast runner `diag77_fast_1fca20_run` 完了: `exit:0` / elapsed `12分50秒` / `tick=6840` / log `1,070,294` bytes @ `2026-11-30 07:17:54` / final state hash `vblank=13200` / `last_pc=0x2452f0` / `RA=0x2053e0` / heap summary 同一。harvest は `scratch/r004_candidates_diag77_run.txt` の `0x002452F0` `REGISTER_BLOCK_ENTRY` 1件。diag76 vs diag77 common vblank `100..12800` state compare は `DETERMINISTIC`、diag77 は `vblank=13200` まで進行。次 candidate `0x2452f0` apply / combined audit `candidate_count=98` PASS、`diag78_fast_2452f0_build` 完了: `exit:0` / elapsed `1分27秒` / exe `56,494,080` bytes @ `2026-11-30 07:22:01`; diag78 boot phases 4段階 `exit=0`; diag78 fast runner `diag78_fast_2452f0_run` 完了: `exit:0` / elapsed `12分57秒` / `tick=6960` / log `1,073,019` bytes @ `2026-11-30 07:37:37` / final state hash `vblank=13500` / `last_pc=0x247230` / `RA=0x20d1e8` / heap summary 同一。harvest は `scratch/r004_candidates_diag78_run.txt` の `0x00247230` `REGISTER_BLOCK_ENTRY` 1件。diag77 vs diag78 common vblank `100..13200` state compare は `DETERMINISTIC`、diag78 は `vblank=13500` まで進行。次 candidate `0x247230` apply / combined audit `candidate_count=99` PASS、`diag79_fast_247230_build` 完了: `exit:0` / elapsed `1分27秒` / exe `56,495,104` bytes @ `2026-11-30 07:40:50`; diag79 boot phases 4段階 `exit=0`; diag79 fast runner `diag79_fast_247230_run` 完了: `exit:0` / `tick=6960` / log `1,075,154` bytes @ `2026-11-30 07:56:55` / final state hash `vblank=13500` / `last_pc=0x2472d0` / `RA=0x13c6d0` / heap summary 同一。harvest は `scratch/r004_candidates_diag79_run.txt` の `0x002472D0` `REGISTER_BLOCK_ENTRY` 1件。diag78 vs diag79 common vblank `100..13500` state compare は `DETERMINISTIC`。目視確認ではタイトル画面から対戦デモへ入る時点のクラッシュは解消したが、対戦デモ内のクラッシュはまだ残る。次 candidate `0x2472d0` apply / combined audit `candidate_count=100` PASS、`diag80_fast_2472d0_build` 実行中。
- `diag80_fast_2472d0_build` 完了: `background_build.ps1 status` は `exit:0` / elapsed `1分30秒` / pid `11288`。build log `2,672` bytes @ `2026-11-30 08:00:43`、fast exe `56,495,104` bytes @ `2026-11-30 08:00:42`。build log は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe` で終端し、warning は `LNK4006` / `LNK4088` のみ。diag80 boot phases `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` はすべて `exit=0`。
- `diag80_fast_2472d0_run` 完了: `exit:0` / elapsed `14分17秒` / log `1,088,046` bytes @ `2026-11-30 08:22:43` / `last_pc=0x1f89a0` / `RA=0x28112c` / heap summary 同一。harvest は `scratch/r004_candidates_diag80_run.txt` の `0x001F89A0` `REGISTER_BLOCK_ENTRY` 1件。diag79 vs diag80 common vblank `100..13500` state compare は `DETERMINISTIC` / `fields_first_diff={}`。次 candidate `0x1f89a0` apply / combined applied audit `candidate_count=101` PASS。
- 目視クラッシュの定義: 対戦デモ内でランナーが終了する現象をクラッシュと呼ぶ。ユーザー確認では、これはゲーム進行として予期しない異常終了を指す。host 側 exit code は diagnostic stop により `0` になりうるため、native access violation とは別扱いで追跡する。
- 目視 perf 観測: 対戦デモでは低 FPS が支配的で、数秒だけ 60fps へ戻る時間帯が複数ある。diag80 の `[perf]` log だけでは high-FPS 復帰区間を特定できていないため、perf 追跡は完了後の log 抽出・GS/EE/logging 分離実験として扱う。現行 candidate loop を優先する。
- `diag81_fast_1f89a0_build` 完了: `background_build.ps1 status` は `exit:0` / elapsed `1分42秒` / pid `3516`。build log `2,672` bytes @ `2026-11-30 08:33:53`、fast exe `56,496,128` bytes @ `2026-11-30 08:33:52`。build log は `ps2_recompiled_functions_part_008.cpp` を再コンパイルして `ps2EntryRunner.exe` を生成し、warning は `LNK4006` / `LNK4088` のみ。diag81 boot phases `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` はすべて `exit=0`。
- `diag81_fast_1f89a0_run` 完了: `exit:0` / elapsed `13分0秒` / log `1,074,575` bytes @ `2026-11-30 08:53:05` / `last_pc=0x1ffd70` / `RA=0x28112c` / heap summary 同一。harvest は `scratch/r004_candidates_diag81_run.txt` の `0x001FFD70` `REGISTER_BLOCK_ENTRY` 1件。diag80 vs diag81 common vblank `100..13500` state compare は `DETERMINISTIC` / `fields_first_diff={}`。次 candidate `0x1ffd70` apply / combined applied audit `candidate_count=102` PASS。
- `diag82_fast_1ffd70_build` 完了: notification `exit:0` / elapsed `1分39秒` / pid `3860`。build log `2,672` bytes @ `2026-11-30 09:03:35`、fast exe `56,496,128` bytes @ `2026-11-30 09:03:34`。build log は `ps2_recompiled_functions_part_008.cpp` を再コンパイルして `ps2EntryRunner.exe` を生成し、warning は `LNK4006` / `LNK4088` のみ。`background_build.ps1 status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。diag82 boot phases `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` はすべて `exit=0`。
- `diag82_fast_1ffd70_run` 完了: notification `exit:0` / elapsed `14分44秒` / log `1,091,710` bytes @ `2026-11-30 09:19:48` / `last_pc=0x1f8970` / `RA=0x280e00` / heap summary 同一。harvest は `scratch/r004_candidates_diag82_run.txt` の `0x001F8970` `REGISTER_BLOCK_ENTRY` 1件。diag81 vs diag82 common vblank `100..13500` state compare は `DETERMINISTIC` / `fields_first_diff={}`。
- 静的 batch apply 実施: `scratch/r004_candidates_diag82_static_batch.txt` として `0x001F8970`, `0x001F8930`, `0x001FFCD0`, `0x001FFD20` を batch 登録。根拠は diag82 runtime missing target と diag80/81 handler table dump、generated part_008 の instruction boundary。dry run PASS 後 apply した。static batch audit PASS。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 + diag74 + diag75 + diag76 + diag77 + diag78 + diag79 + diag80 + diag81 + diag82 + diag82_static_batch で `candidate_count=106` / `block_count=102` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- `diag83_fast_batch4_build` 完了: notification `exit:0` / elapsed `1分36秒` / pid `15104`。build log `2,672` bytes @ `2026-11-30 09:24:48`、fast exe `56,497,664` bytes @ `2026-11-30 09:24:47`。`background_build.ps1 status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。boot phases 4段階はすべて `exit=0`。
- `diag83_fast_batch4_run` 完了: notification `exit:0` / elapsed `17分36秒` / log `1,122,812` bytes @ `2026-11-30 09:44:02` / `last_pc=0x1fe030` / `RA=0x28112c` / heap summary 同一。`scratch/diag83_fast_batch4_run.status` は status file lifecycle により存在せず、log 末尾と exe `56,497,664` bytes @ `2026-11-30 09:24:47` metadata で完了確認した。harvest は `scratch/r004_candidates_diag83_run.txt` の `0x001FE030` `REGISTER_BLOCK_ENTRY` 1件。diag82 vs diag83 common vblank `100..13500` state compare は `DETERMINISTIC` / `fields_first_diff={}`。
- static batch 有効性評価: diag82 での `0x1f8970` stop が `0x1fe030` へ前進し state divergence はなし。runtime log には batch 4候補の個別 label/target は直接出ず、全候補が実行された個別証明はない。この結果が示すのは「batch 適用で次の blocker まで進められる可能性」であり「batch 内全候補の正しさと実行確認」ではない。評価は registration correctness / execution confirmation / runtime stability を分離する。hybrid batch は candidate discovery 高速化候補として有効だが、恒久標準化するかは diag84 以降の full runner 結果で判断する。
- diag83 次 candidate apply: `scratch/r004_candidates_diag83_static_batch.txt` で runtime blocker `0x001FE030`、handler table dump 候補 `0x001FDFB0` / `0x001FDFE0` / `0x001FE020`、静的 direct JAL 確認 `0x0020D340` / `0x0020B920` / `0x00200CC0` / `0x00205C90` / `0x001CFBE0` / `0x0013A9E0` を audit。dry run PASS、apply は generated edits `6` / register lines `3`。追加 register slot は `260106` (`0x1fe030`) / `260074` (`0x1fdfb0`) / `260102` (`0x1fe020`)。`0x1fdfe0` と direct JAL 候補は既に register 済み。raw audit `candidate_count=10` / PASS。combined applied audit `candidate_count=116` / `block_count=106` / `func_start_count=10` / `total_problems=0` / PASS。`diag84_fast_batch3_build` 完了: `exit:0` / elapsed `1分38秒` / pid `4308` / log `scratch/diag84_fast_batch3_build.log` `2,672` bytes @ `2026-11-30 09:58:52` / exe `56,497,152` bytes @ same / warning `LNK4006`, `LNK4088`。boot phases 4段階 `exit=0`。`diag84_fast_batch3_run` 完了: `exit:0` / elapsed `16分57秒` / progress `7080` / log `scratch/diag84_fast_batch3_run.log` `1,114,519` bytes @ `2026-11-30 10:22:14` / `last_pc=0x1f7e30` / `RA=0x280dd4` / heap summary 同一。harvest は `scratch/r004_candidates_diag84_run.txt` の `0x001F7E30` `REGISTER_BLOCK_ENTRY` 1件。diag83 vs diag84 common vblank `100..13500` state compare は `DETERMINISTIC` / `fields_first_diff={}`。次 candidate `0x1f7e30` apply / raw audit PASS / combined audit `candidate_count=117` / `block_count=107` / `func_start_count=10` / PASS。`diag85_fast_1f7e30_build` 完了: notification `exit:0` / elapsed `2分9秒` / pid `8596` / log `scratch/diag85_fast_1f7e30_build.log` 23 lines / exe `56,498,176` bytes @ `2026-11-30 10:29:44` / warning `LNK4006`, `LNK4088`。boot phases 4段階 `exit=0`。`diag85_fast_1f7e30_run` 完了: notification `exit:0` / elapsed `13分22秒` / log `scratch/diag85_fast_1f7e30_run.log` `1,077,414` bytes @ `2026-11-30 10:49:48` / `last_pc=0x1f7df0` / `RA=0x280e00` / heap summary 同一。harvest は `scratch/r004_candidates_diag85_run.txt` の `0x001F7DF0` `REGISTER_BLOCK_ENTRY` 1件。diag84 vs diag85 common vblank `100..13500` state compare は `DETERMINISTIC` / `fields_first_diff={}`。次 candidate `0x1f7df0` apply / raw audit PASS / combined audit `candidate_count=118` / `block_count=108` / `func_start_count=10` / PASS。`diag86_fast_1f7df0_build` 完了: notification `exit:0` / elapsed `1分34秒` / pid `16008` / log `scratch/diag86_fast_1f7df0_build.log` 23 lines @ `2026-11-30 10:57:14` / exe `56,498,688` bytes @ `2026-11-30 10:57:09` / warning `LNK4006`, `LNK4088`。boot phases 4段階 `exit=0`。`diag86_fast_1f7df0_run` 完了: notification `exit:0` / elapsed `17分17秒` / log `scratch/diag86_fast_1f7df0_run.log` `1,118,755` bytes @ `2026-11-30 11:16:28` / `last_pc=0x1fdf10` / `RA=0x28112c` / heap summary 同一。harvest は `scratch/r004_candidates_diag86_run.txt` の `0x001FDF10` `REGISTER_BLOCK_ENTRY` 1件。diag85 vs diag86 common vblank `100..13500` state compare は `DETERMINISTIC` / `fields_first_diff={}`。次 candidate `0x1fdf10` apply / raw audit PASS / combined audit `candidate_count=119` / `block_count=109` / `func_start_count=10` / PASS。`diag87_fast_1fdf10_build` 完了: notification `exit:0` / elapsed `1分44秒` / pid `18400` / log `scratch/diag87_fast_1fdf10_build.log` `2,672` bytes @ `2026-11-30 11:20:54` / exe `56,498,688` bytes @ `2026-11-30 11:20:53` / warning `LNK4006`, `LNK4088`。boot phases 4段階 `exit=0`。`diag87_fast_1fdf10_run` 完了: notification `exit:0` / elapsed `13分12秒` / log `scratch/diag87_fast_1fdf10_run.log` `1,076,481` bytes @ `2026-11-30 11:38:27` / `last_pc=0x1fdd70` / `RA=0x280f38` / heap summary 同一。harvest は `scratch/r004_candidates_diag87_run.txt` の `0x001FDD70` `REGISTER_BLOCK_ENTRY` 1件。diag86 vs diag87 common vblank `100..13500` state compare は `DETERMINISTIC` / `fields_first_diff={}`。次 candidate `0x1fdd70` apply / raw audit PASS / combined audit `candidate_count=120` / `block_count=110` / `func_start_count=10` / PASS。`diag88_fast_1fdd70_build` 完了: notification `exit:0` / elapsed `1分28秒` / pid `14352` / log `scratch/diag88_fast_1fdd70_build.log` `2,672` bytes @ `2026-11-30 11:46:11` / exe `56,499,712` bytes @ `2026-11-30 11:46:10` / warning `LNK4006`, `LNK4088`。boot phases 4段階 `exit=0`。`diag88_fast_1fdd70_run` 開始: pid `15144` / log `scratch/diag88_fast_1fdd70_run.log`。
- 静的 batch 候補観測: diag81 の handler table dump には `s4primary_hnd[0x68+0x0..0xc] = 0x1ffd70 / 0x1ffd20 / 0x1ffcd0 / 0x1ffc90` が出ている。`0x1ffc90` は登録済み、`0x1ffd20` と `0x1ffcd0` は未登録だが generated part_008 に instruction boundary が存在する。diag82 完了後、これらを handler table dump の runtime 証拠と static generated 証拠で batch 候補化できる。ただし間接分岐が本当に次へ選ばれるかは runtime 状態に依存するため、完全静的解決ではなく hybrid batch として扱う。
## hybrid batch 評価基準

外部指摘を精査した結果、hybrid batch は candidate discovery 高速化として採用する。ただし次の3つを混同しない。

| 評価軸 | 意味 | 証拠 |
|---|---|---|
| registration correctness | case / label / dense table slot / generated range が audit 的に正しい | raw audit PASS / combined audit PASS / register line 実照合 |
| execution confirmation | 実際にその candidate target へ dispatch された | runtime candidate hit、scheduler missing-target の target/source/branch_pc/RA、次 blocker 前進、必要なら generated code 経路の実行 trace |
| runtime stability | 同一 exe / ELF / env / args で状態が再現する | `PS2X_STATE_HASH=100` state compare |

`DETERMINISTIC` は registration correctness や candidate 正しさを保証しない。追加候補がまだ呼ばれていなくても比較区間で state が一致する可能性がある。runtime log に candidate label 名が出ないこと自体は、実行されていない証拠にはならない。 scheduler は registered target を dispatch しても label 名を出力しない。

候補確度は次で扱う:

| 分類 | 根拠 | batch 採用 |
|---|---|---|
| A | harvest で実際に観測した未登録 target | 採用 |
| B | 実行中 blocker の直接 callee で、命令境界・symbol・slot が一致 | 条件付き採用 |
| C | 実測 handler table dump に出て、generated boundary と handler 位置が整合する entry | 条件付き採用 |
| D | 隣接アドレスや静的推測だけ | 原則保留 |

当面の batch size は「A 候補 1 件 + 同一 handler / 呼び出し系統の B/C 候補 1〜3 件」を基本とする。4 件を超える batch は、候補が同一 dispatch 系統へ属する根拠を docs に書ける場合だけ実験として扱う。恒久標準サイズにするには、diag84 以降の full runner 結果で次 blocker 前進、実行確認の範囲、state compare、必要時の候補分割再検証まで確認する。

diag84 の `scratch/r004_candidates_diag83_static_batch.txt` は audit candidate 数 10 件だが、apply で実際に追加したのは `0x1fe030` / `0x1fdfb0` / `0x1fe020` の 3 件であり、handler table 候補 `0x1fdfe0` と direct JAL 候補は登録済みだった。外部評価の「10 候補一括」は candidate file 数を指し、新規 apply 数とは区別する必要がある。

diag84 実測では、diag83 batch の新規 apply 3 件 (`0x1fe030` / `0x1fdfb0` / `0x1fe020`) 後に blocker が `0x1fe030` から `0x1f7e30` へ前進し、diag83 vs diag84 state compare は `DETERMINISTIC` だった。ただし runtime log 上に新規 apply 3 件すべての個別 hit が出ていないため、hybrid batch の実行確認はまだ「次 blocker まで batch 適用で進んだ」レベルにとどまる。diag85 は単一 A 候補 `0x1f7e30` だけで blocker を `0x1f7df0` へ前進させ、diag84 vs diag85 state compare は `DETERMINISTIC` だった。これで `0x1f7e30` の A 候補登録は実行経路で有効と評価できる。ただし diag84 batch 内で追加した `0x1fdfb0` / `0x1fe020` の個別 hit は runtime log に出ていないため、batch 標準化の判断は保留する。当面の運用は「A 候補 1 件を基本にして、B/C 候補は同一 dispatch 系統の根拠が明示できる場合だけ 1〜3 件まで添える」ままとする。

- WinDbg でクラッシュを解析する場合は `docs/ai/reference/windbg-ps2recomp-crash-analysis.md` を正典として使う。EXE / PDB / MAP 対応と native RIP / guest PC 分離を必須とする。

## candidate evidence overlay (2026-11-30)

- 恒久判断: `docs/ai/decisions/2026-11-30-ps2recomp-dispatch-evidence-overlay.md`
- 恒久 helper: `python tools/analysis/r004/r004_candidate_evidence_annotator.py <candidate_file> <out_file>`
- 目的: harvest 済み candidate に対し、静的 pointer scan・Ghidra 候補・現行 generated code の `case` / `label` / dense table register 状態を付与し、候補順位と batch 可否の判断材料を増やす。
- 境界: helper の出力は apply 許可証ではない。最終 apply は runtime evidence、handler table 証拠、同一 dispatch 系統の整合、raw / combined audit PASS で判断する。
- diag92 例: `0x001F8590` は `confirmed_by_runtime_target=True` で A、静的 pointer scan にも存在し、Ghidra CSV 候補にも存在する。apply 後は generated `part_008` に `case` / `label`、`register_functions.cpp` に `// 0x1f8590` が確認できた。
- region ranker helper: `python tools/analysis/r004/r004_dispatch_region_candidate_ranker.py --range 0xSTART-0xEND --anchor 0xCURRENT --runtime-file <candidate1> [--runtime-file <candidate2> ...] --out <rank_out> --limit <n>`
- region ranker は対象 function range 内の静的 candidate を、現行 generated `case` / `label`、dense register、Ghidra CSV、runtime confirmed 数、anchor 距離で順位付けする。
- 重要: region ranker の出力は apply 許可証ではなく、同一 dispatch 系統の次 blocker 予測と小 batch audit 用の候補順位。runtime evidence なしの一括 apply は禁止。

## Review HIGH batch apply (2026-12-01)

- 恒久判断: `docs/ai/decisions/2026-12-01-external-review-batch-dispatch-implementation.md`。`docs/ai/decisions/2026-11-30-ps2recomp-dispatch-evidence-overlay.md` の一括 apply 禁止は HIGH 候補に限り supersede する。
- `diag115_fast_1f8490_run` 完了: `exit:0` / elapsed `18分16秒` / log `940,541` bytes @ `02:55:03` / terminal blocker `0x1f8450` / `RA=0x280e00` / heap allocFail 0 / guardHits 0。state compare `diag114_fast_1fefe0_run` vs `diag115_fast_1f8490_run` is `DETERMINISTIC`, common vblank `100..13700`。
- Review audit helper: `tools/r004/r004_external_review_batch_audit.py`。出力 `scratch/r004_external_review_batch_audit.txt`, `scratch/r004_external_review_batch_candidates.csv`。主要値: `case_unregistered_count=60`, `nop_addiu_unregistered_count=689`, `unregistered_candidate_union_count=908`, `confidence_HIGH=747`, `confidence_MEDIUM=82`, `confidence_LOW=79`, `static_scan_mode=exec_segment_outside_generated_functions`。
- Candidate writer: `tools/r004/r004_review_batch_candidate_writer.py --runtime scratch/r004_candidates_diag115_fast_1f8490.txt` -> `scratch/r004_candidates_review_batch.txt`, `candidates=747`。
- Batch apply: `python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py scratch/r004_candidates_review_batch.txt --apply` 実行後、post-audit `candidate_count=747 block_count=747 total_problems=0 verdict=PASS`。selftest `AUDIT_SELFTEST_PASS`。snapshot `snapshotted_files=422 total_bytes=104823530 picked_scripts=63`。
- `diag116_fast_review_batch_build` 完了: `exit:0` / elapsed `15分18秒` / log tail `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / warning `LNK4006`, `LNK4088` / exe `57,104,896` bytes @ `2026-12-01 03:17:56`。
- `diag116_fast_review_batch_run` 完了: `exit:0` / elapsed `13分11秒` / log `941,322` bytes @ `2026-12-01 03:31:36` / terminal blocker `0x1f8c40` / `RA=0x280f38` / `branch_pc=0x280f30` / heap `allocFailCount=0` / `guardHits=0`。
- state compare `diag115_fast_1f8490_run` vs `diag116_fast_review_batch_run`: `DETERMINISTIC`, common vblank `100..13700`, `fields_first_diff={}`。Review HIGH batch は sampled stateを崩さず terminal blockerを `0x1f8450` から `0x1f8c40` へ進行させた。wall timeは `diag115` の `18分16秒` から `13分11秒` へ短縮。
- next candidate `0x1f8c40`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[254734] = sub_001F8B30_0x1f8b30; // 0x1f8c40`; generated `case 0x1f8c40u` / `label_1f8c40` / `0x1f8c40: jr $ra`。
- 個別 hit 確認: batch 内全候補の個別 hit は runtime log に出ていない。この batch の実行確認は「terminal blocker が前進し state divergence なし」レベルにとどめる。次は `diag117_fast_1f8c40_build/run` で terminal blocker 解消率と候補 evidence を回収する。
- `diag117_fast_1f8c40_build` 完了: `exit:0` / elapsed `1分28秒` / exe `57,104,896` bytes @ `2026-12-01 03:36:35`。
- `diag117_fast_1f8c40_run` 完了: `exit:0` / elapsed `13分13秒` / log `941,153` bytes @ `2026-12-01 03:50:43` / terminal blocker `0x1ff360` / `RA=0x280dd4` / `branch_pc=0x280dcc` / heap `allocFailCount=0` / `guardHits=0`。
- state compare `diag116_fast_review_batch_run` vs `diag117_fast_1f8c40_run`: `DETERMINISTIC`, common vblank `100..13700`, `fields_first_diff={}`。`diag117` runは `vblank13800` hashを1件多く出力し、terminal blockerが `0x1f8c40` から `0x1ff360` へ進行した。
- next candidate `0x1ff360`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[261334] = sub_001FAFF0_0x1faff0; // 0x1ff360`; generated `case 0x1ff360u` / `label_1ff360` / `0x1ff360: jr $ra`。
- Review HIGH batch後の candidate loopは `0x1f8c40` 単一apply後に `0x1ff360` まで進行しており、batch適用後の state divergenceは観測されていない。次は `diag118_fast_1ff360_build/run` でさらに次 blockerを回収する。
- `diag118_fast_1ff360_build` 完了: `exit:0` / elapsed `1分30秒` / exe `57,105,408` bytes @ `2026-12-01 03:55:09`。
- `diag118_fast_1ff360_run` 完了: `exit:0` / elapsed `13分21秒` / log `942,915` bytes @ `2026-12-01 04:09:26` / terminal blocker `0x1fd150` / `RA=0x280dd4` / `branch_pc=0x280dcc` / heap `allocFailCount=0` / `guardHits=0`。
- state compare `diag117_fast_1f8c40_run` vs `diag118_fast_1ff360_run`: `DETERMINISTIC`, common vblank `100..13800`, `fields_first_diff={}`。`diag118` runは `vblank13900` hashを1件多く出力し、terminal blockerが `0x1ff360` から `0x1fd150` へ進行した。
- next candidate `0x1fd150`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[259154] = sub_001FAFF0_0x1faff0; // 0x1fd150`; generated `case 0x1fd150u` / `label_1fd150` / `0x1fd150: jr $ra`。
- 次は `diag119_fast_1fd150_build/run` で terminal blocker進行を継続する。現状 candidate loopは `0x1ff360`, `0x1fd150` といった `sub_001FAFF0_0x1faff0` 内部 return blockを runtime evidenceで順次登録し、state divergenceなしで進行している。
- `diag119_fast_1fd150_build` 完了: `exit:0` / elapsed `1分26秒` / exe `57,105,408` bytes @ `2026-12-01 04:13:31`。
- `diag119_fast_1fd150_run` 完了: `exit:0` / elapsed `13分26秒` / log `942,916` bytes @ `2026-12-01 04:27:53` / terminal blocker `0x1fcc40` / `RA=0x280dd4` / `branch_pc=0x280dcc` / heap `allocFailCount=0` / `guardHits=0`。
- state compare `diag118_fast_1ff360_run` vs `diag119_fast_1fd150_run`: `DETERMINISTIC`, common vblank `100..13900`, `fields_first_diff={}`。terminal blockerが `0x1fd150` から `0x1fcc40` へ進行した。
- next candidate `0x1fcc40`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[258830] = sub_001FAFF0_0x1faff0; // 0x1fcc40`; generated `case 0x1fcc40u` / `label_1fcc40` / `0x1fcc40: jr $ra`。
- 次は `diag120_fast_1fcc40_build/run` で terminal blocker進行を継続する。`sub_001FAFF0_0x1faff0` 内の return block候補が複数続いており、runtime evidence中心の単一apply運用が安定している。
- `diag120_fast_1fcc40_build` 完了: `exit:0` / elapsed `1分31秒` / exe `57,105,408` bytes @ `2026-12-01 04:32:15`。
- `diag120_fast_1fcc40_run` 完了: `exit:0` / elapsed `28分18秒` / log `1,036,230` bytes @ `2026-12-01 05:01:30` / terminal blocker `0x1e3070` / `RA=0x1d575c` / `branch_pc=0x2889d8` / heap `allocFailCount=0` / `guardHits=0` / `callbackTop=0x1fd4000` / `worstGap=0x8e80`。
- state compare `diag119_fast_1fd150_run` vs `diag120_fast_1fcc40_run`: `DETERMINISTIC`, common vblank `100..13900`, `fields_first_diff={}`。`diag120` runは `vblank29600` まで hashを296件出力し、`sub_001FAFF0_0x1faff0` 内 return block連鎖を通過して `0x1e3070` へ到達した。wall timeは前回 `13分26秒` から `28分18秒` へ増えたが、これは scheduler進行範囲が `13900` から `29600` まで伸びたことと整合する。
- next candidate `0x1e3070`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[232474] = sub_001E2F60_0x1e2f60; // 0x1e3070`; generated `case 0x1e3070u` / `label_1e3070` / `0x1e3070: jr $ra`。
- 次は `diag121_fast_1e3070_build/run` で次 blockerを回収する。heap marginは `callbackTop=0x1fd4000` / `worstGap=0x8e80` へ低下しているが、`allocFailCount=0` / `guardHits=0` を維持。次の runでも heap callback marginを監視する。
- `diag121_fast_1e3070_build` 完了: `exit:0` / elapsed `1分25秒` / exe `57,104,384` bytes @ `2026-12-01 05:06:30`。
- `diag121_fast_1e3070_run` 完了: `exit:0` / elapsed `28分16秒` / log `1,036,573` bytes @ `2026-12-01 05:35:43` / terminal blocker `0x1e3060` / `RA=0x1d570c` / `branch_pc=0x2889e8` / heap `allocFailCount=0` / `guardHits=0` / `callbackTop=0x1fd4000` / `worstGap=0x8e80`。
- state compare `diag120_fast_1fcc40_run` vs `diag121_fast_1e3070_run`: `DETERMINISTIC`, common vblank `100..29600`, `fields_first_diff={}`。terminal blockerが `0x1e3070` から同一 `sub_001E2F60_0x1e2f60` 内の `0x1e3060` へ進行した。
- next candidate `0x1e3060`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[232470] = sub_001E2F60_0x1e2f60; // 0x1e3060`; generated `case 0x1e3060u` / `label_1e3060` / `0x1e3060: jr $ra`。
- 次は `diag122_fast_1e3060_build/run` で次 blockerを回収する。heap callback marginは `callbackTop=0x1fd4000` / `worstGap=0x8e80` で安定しているが、今後の runでも `allocFailCount` / `guardHits` / `callbackTop` の悪化を監視する。
- `diag122_fast_1e3060_build` 完了: `exit:0` / elapsed `1分34秒` / exe `57,106,432` bytes @ `2026-12-01 05:40:12`。
- `diag122_fast_1e3060_run` 完了: `exit:0` / elapsed `29分26秒` / log `1,043,953` bytes @ `2026-12-01 06:10:36` / terminal blocker `0x2403d0` / `RA=0x1b3158` / `branch_pc=0x1b3150` / heap `allocFailCount=0` / `guardHits=0` / `callbackTop=0x1fd4000` / `worstGap=0x8e80`。
- state compare `diag121_fast_1e3070_run` vs `diag122_fast_1e3060_run`: `DETERMINISTIC`, common vblank `100..29600`, `fields_first_diff={}`。`diag122` runは `vblank30500` まで hashを305件出力し、terminal blockerが `0x1e3060` から `0x2403d0` へ進行した。
- next candidate `0x2403d0`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[327922] = sub_00240040_0x240040; // 0x2403d0`; generated `case 0x2403d0u` / `label_2403d0` / `0x2403d0: j func_1F4C00`。
- 次は `diag123_fast_2403d0_build/run` で次 blockerを回収する。candidate `0x2403d0` は return blockではなく `func_1F4C00` への jump blockであり、次の runtime blockerは jump先または jump経路内の未登録block候補になる可能性がある。
- `diag123_fast_2403d0_build` 完了: `exit:0` / elapsed `1分29秒` / exe `57,106,432` bytes @ `2026-12-01 06:15:05`。
- `diag123_fast_2403d0_run` 完了: `exit:0` / elapsed `29分19秒` / log `1,044,421` bytes @ `2026-12-01 06:45:23` / terminal missing-target `0x1fa1e0` / `entry=0x100008` / `RA=0x280e00` / `branch_pc=0x280df8` / `scheduler-collect-complete reports=1 last_pc=0x1fa1e0` / heap `allocFailCount=0` / `guardHits=0` / `callbackTop=0x1fd4000` / `worstGap=0x8e80`。
- state compare `diag122_fast_1e3060_run` vs `diag123_fast_2403d0_run`: `DETERMINISTIC`, common vblank `100..30500`, `fields_first_diff={}`。`diag123` runは `vblank30500` まで hashを305件出力し、terminal blockerが `0x2403d0` から scheduler missing target `0x1fa1e0` へ進行した。
- next candidate `0x1fa1e0`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[256118] = sub_001F8B30_0x1f8b30; // 0x1fa1e0`; generated `case 0x1fa1e0u` / `label_1fa1e0` / `0x1fa1e0: jr $ra`。
- 次は `diag124_fast_1fa1e0_build/run` で次 blockerを回収する。heap callback marginは `callbackTop=0x1fd4000` / `worstGap=0x8e80` を維持し、`allocFailCount` / `guardHits` は 0 のまま。
- `diag124_fast_1fa1e0_build` 完了: `exit:0` / elapsed `1分36秒` / exe `57,106,944` bytes @ `2026-12-01 06:58:40`。
- `diag124_fast_1fa1e0_run` 完了: `exit:0` / elapsed `29分29秒` / log `1,044,967` bytes @ `2026-12-01 07:28:46` / terminal missing-target `0x1fae40` / `entry=0x100008` / `RA=0x280f38` / `branch_pc=0x280f30` / `scheduler-collect-complete reports=1 last_pc=0x1fae40` / heap `allocFailCount=0` / `guardHits=0` / `callbackTop=0x1fd4000` / `worstGap=0x8e80`。
- state compare `diag123_fast_2403d0_run` vs `diag124_fast_1fa1e0_run`: `DETERMINISTIC`, common vblank `100..30500`, `fields_first_diff={}`。`diag124` runは `vblank30600` まで hashを306件出力し、terminal blockerが `0x1fa1e0` から scheduler missing target `0x1fae40` へ進行した。
- next candidate `0x1fae40`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[256910] = sub_001F8B30_0x1f8b30; // 0x1fae40`; generated `case 0x1fae40u` / `label_1fae40` / `0x1fae40: jr $ra`。
- 次は `diag125_fast_1fae40_build/run` で次 blockerを回収する。heap callback marginは `callbackTop=0x1fd4000` / `worstGap=0x8e80` を維持し、`allocFailCount` / `guardHits` は 0 のまま。
- `diag125_fast_1fae40_build` 完了: `exit:0` / elapsed `1分45秒` / exe `57,106,944` bytes @ `2026-12-01 07:33:18`。
- `diag125_fast_1fae40_run` 完了: `exit:0` / elapsed `29分20秒` / log `1,045,780` bytes @ `2026-12-01 08:03:12` / terminal missing-target `0x1fdc10` / `entry=0x100008` / `RA=0x280dd4` / `branch_pc=0x280dcc` / `scheduler-collect-complete reports=1 last_pc=0x1fdc10` / heap `allocFailCount=0` / `guardHits=0` / `callbackTop=0x1fd4000` / `worstGap=0x8e80`。
- state compare `diag124_fast_1fa1e0_run` vs `diag125_fast_1fae40_run`: `DETERMINISTIC`, common vblank `100..30600`, `fields_first_diff={}`。terminal blockerが `0x1fae40` から scheduler missing target `0x1fdc10` へ進行した。
- next candidate `0x1fdc10`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[259842] = sub_001FAFF0_0x1faff0; // 0x1fdc10`; generated `case 0x1fdc10u` / `label_1fdc10` / `0x1fdc10: jr $ra`。
- 次は `diag126_fast_1fdc10_build/run` で次 blockerを回収する。heap callback marginは `callbackTop=0x1fd4000` / `worstGap=0x8e80` を維持し、`allocFailCount` / `guardHits` は 0 のまま。
- `diag126_fast_1fdc10_build` 完了: `exit:0` / elapsed `1分33秒` / exe `57,106,944` bytes @ `2026-12-01 08:07:22`。
- `diag126_fast_1fdc10_run` 完了: `exit:0` / elapsed `36分35秒` / log `1,048,011` bytes @ `2026-12-01 08:44:45` / terminal missing-target `0x1fb770` / `entry=0x100008` / `RA=0x280dd4` / `branch_pc=0x280dcc` / `scheduler-collect-complete reports=1 last_pc=0x1fb770` / heap `allocFailCount=0` / `guardHits=0` / `callbackTop=0x1fd4000` / `worstGap=0x8e80`。
- state compare `diag125_fast_1fae40_run` vs `diag126_fast_1fdc10_run`: `DETERMINISTIC`, common vblank `100..30600`, `fields_first_diff={}`。`diag126` runは `vblank30700` まで hashを307件出力し、terminal blockerが `0x1fdc10` から scheduler missing target `0x1fb770` へ進行した。
- next candidate `0x1fb770`: harvest `REGISTER_BLOCK_ENTRY` 1件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply `2 generated edits, 1 register line`、post-audit PASS。register `g_ps2RecompiledFunctionTable[257498] = sub_001FAFF0_0x1faff0; // 0x1fb770`; generated `case 0x1fb770u` / `label_1fb770` / `0x1fb770: j func_20D340`。
- 次は `diag127_fast_1fb770_build/run` で次 blockerを回収する。candidate `0x1fb770` は return blockではなく `func_20D340` への jump blockであるため、次の blockerが jump先または jump経路内の未登録block候補になる可能性がある。heap callback marginは `callbackTop=0x1fd4000` / `worstGap=0x8e80` を維持し、`allocFailCount` / `guardHits` は 0 のまま。

## `sub_00280D00` dispatch 静的観測

- runtime candidate `0x2394a0` は `sub_00280D00` 内の `0x280e24: jalr $v1` から来て、return target は `0x280e2c`。静的経路は `[$s1+0x64]` の handler table から `+0xC` を取り出し、flag bit `state & 0x80` が立ったときに呼ぶ。
- runtime candidate `0x24f680` は `sub_00280D00` 内の `0x280dcc: jalr $v1` から来て、return target は `0x280dd4`。静的経路は `[$s1+0x68]` の handler table から `+0x4` を取り出し、flag bit `state & 0x20` が立ったときに呼ぶ。
- `0x2394a0` は analyzer 上では `sub_00239440_0x239440` (`0x239440-0x23a860`) の内部 entry。apply 済み形状は dense table slot `320806` と generated part_010 の `case 0x2394a0u` / `label_2394a0`。
- `0x24f680` は analyzer 上では `sub_0024F560_0x24f560` (`0x24f560-0x24f780`) の内部 entry。apply 済み形状は dense table slot `343454` と generated part_011 の `case 0x24f680u` / `label_24f680`。
- runtime candidate `0x1e2160` は `sub_001D5720_0x1d5720` 内の `0x1d5754: jalr $a0` から来て、scheduler branch_pc は `0x2889d8`、return RA は `0x1d575c`。target 自身は `sub_001E20C0_0x1e20c0` (`0x1e20c0-0x1e2d80`) の内部 entry で、apply 済み形状は dense table slot `231510` と generated part_007 の `case 0x1e2160u` / `label_1e2160`。この block 内の直接 callee `0x1b5ec0` / `0x1d5960` は登録済み。
- runtime candidate `0x1e2150` は同関数 `sub_001E20C0_0x1e20c0` 内の `0x1e2150: jr $ra` ブロック入口。diag69 runtime では scheduler `branch_pc=0x2889e8` から `0x1e2150` が target 化し、return RA は `0x1d570c`。apply 済み形状は dense table slot `231506` と generated part_007 の `case 0x1e2150u` / `label_1e2150`。
- runtime candidate `0x1e2d30` は同関数 `sub_001E20C0_0x1e20c0` 内の `0x1e2d30: addiu $sp, $sp, -0x20` ブロック入口。diag70 runtime では scheduler `branch_pc=0x1cea34` から `0x1e2d30` が target 化し、return RA は `0x1cea3c`。block 内の直接 callee `0x1d5af0` は登録済み。apply 済み形状は dense table slot `232266` と generated part_007 の `case 0x1e2d30u` / `label_1e2d30`。
- runtime candidate `0x24f670` は `sub_0024F560_0x24f560` (`0x24f560-0x24f780`) 内の `0x24f670: jr $ra` ブロック入口。diag71 runtime では scheduler `branch_pc=0x280f30` から `0x24f670` が target 化し、return RA は `0x280f38`。apply 済み形状は dense table slot `343450` と generated part_011 の `case 0x24f670u` / `label_24f670`。この run で handler table pointer は `s4primary_obj[0x68]=0xab201c` で、`+0x0..0xc = 0x24f790 / 0x24f680 / 0x1fc9e0 / 0x24f670`。
- runtime candidate `0x24f020` は `sub_0024EE50_0x24ee50` (`0x24ee50-0x24f560`) 内の `0x24f020: addiu $sp, $sp, -0x20` ブロック入口。diag72 runtime では scheduler `branch_pc=0x280df8` から `0x24f020` が target 化し、return RA は `0x280e00`。apply 済み形状は dense table slot `343046` と generated part_011 の `case 0x24f020u` / `label_24f020`。block 内の直接 callee `0x124ca0` は登録済み。
- runtime candidate `0x24efc0` は同関数 `sub_0024EE50_0x24ee50` 内の `0x24efc0: addiu $sp, $sp, -0x20` ブロック入口。diag73 runtime では scheduler `branch_pc=0x280f30` から `0x24efc0` が target 化し、return RA は `0x280f38`。apply 済み形状は dense table slot `343022` と generated part_011 の `case 0x24efc0u` / `label_24efc0`。block 内の直接 callee `0x1cdb50` は登録済み。handler table では `s4primary_obj[0x68]=0xab276c`、`+0x8 = 0x24f020` / `+0xc = 0x24efc0`。
- runtime candidate `0x24efa0` は同関数 `sub_0024EE50_0x24ee50` 内の `0x24efa0: daddu $v0, $a1, $zero` ブロック入口。diag74 runtime では scheduler `branch_pc=0x280f30` から `0x24efa0` が target 化し、return RA は `0x280f38`。apply 済み形状は dense table slot `343014` と generated part_011 の `case 0x24efa0u` / `label_24efa0`。block 末尾の direct jump target `0x1f7910` は登録済み。handler table では `s4primary_obj[0x68]=0xab278c`、`+0xc = 0x24efa0`。
- runtime candidate `0x2000c0` は `sub_001FAFF0_0x1faff0` (`0x1faff0-0x200220`) 内の `0x2000c0: jr $ra` return block。diag75 runtime では scheduler `branch_pc=0x280dcc` から `0x2000c0` が target 化し、return RA は `0x280dd4`。apply 済み形状は dense table slot `262190` と generated part_008 の `case 0x2000c0u` / `label_2000c0`。scheduler source `0x280dcc` / return `0x280dd4` は登録済み。
- runtime candidate `0x1fca20` は同関数 `sub_001FAFF0_0x1faff0` 内の `0x1fca20: jr $ra` return block。diag76 runtime では scheduler `branch_pc=0x280dcc` から `0x1fca20` が target 化し、return RA は `0x280dd4`。apply 済み形状は dense table slot `258694` と generated part_008 の `case 0x1fca20u` / `label_1fca20`。
- runtime candidate `0x2452f0` は `sub_00245210_0x245210` (`0x245210-0x245370`) 内の `0x2452f0: addiu $sp, $sp, -0x30` ブロック入口。diag77 runtime では scheduler `branch_pc=0x1b8918` から `0x2452f0` が target 化し、return RA は `0x2053e0`。apply 済み形状は dense table slot `332986` と generated part_011 の `case 0x2452f0u` / `label_2452f0`。block 内の直接 callee `0x20d090` / `0x26f910` / `0x1ce910` は登録済み。
- runtime candidate `0x247230` は `sub_002464A0_0x2464a0` (`0x2464a0-0x2474b0`) 内の `0x247230: addiu $sp, $sp, -0x20` ブロック入口。diag78 runtime では scheduler `branch_pc=0x20d1e0` から `0x247230` が target 化し、return RA は `0x20d1e8`。apply 済み形状は dense table slot `334986` と generated part_011 の `case 0x247230u` / `label_247230`。block 内の直接 callee `0x20d090` / `0x2a9550` / `0x2451c0` は登録済み。
- runtime candidate `0x2472d0` は同関数 `sub_002464A0_0x2464a0` 内の `0x2472d0: jr $ra` return block。diag79 runtime では scheduler `branch_pc=0x13c5fc` から `0x2472d0` が target 化し、return RA は `0x13c6d0`。apply 済み形状は dense table slot `335026` と generated part_011 の `case 0x2472d0u` / `label_2472d0`。return target `0x13c6d0` は登録済み。
- candidate 候補は analyzer の関数先頭とは限らない。apply 時に register だけで generated switch case/label を欠くと default prologue や誤経路の可能性がある。逆に case/label だけあっても dense table が null なら scheduler は実行しない。
- 次候補 apply 前は最低限、runtime missing-target の source/target/ra、dispatch 元命令、candidate target の case/label/range、および candidate 実行中に呼ぶ直接 callee の dense table 登録を確認する。
- diagnostic 実測では handler table pointer は candidate / object ごとに変わる。slot offset と flag bit は次で安定している:
  - `0x23f6f0`: dispatch source `0x280dcc`, return `0x280dd4`, handler field `[$s1+0x68]+0x4`. B1/run log では `s1=0x1e51440`, `[$s1+0x68]=0xab085c`, `[$s1+0x64]=0xab0cac` が同じ object 側で観測される。
  - `0x2394a0`: dispatch source `0x280e24`, return `0x280e2c`, handler field `[$s1+0x64]+0xC`. B3 log では `s1=0x1e51440`, `[$s1+0x64]=0xab0cac` が観測される。
  - `0x24f680`: dispatch source `0x280dcc`, return `0x280dd4`, handler field `[$s1+0x68]+0x4`. diag67 log では `s1=0x1e5152c`, `[$s1+0x68]=0x10001`, `[$s1+0x64]=0x10007` が観測される。
- ただし pointer 意味の確定は次回 runner の live object dump へ照合して行う。特に `[$s1+0x68]` と `[$s1+0x64]` が同一 object で handler table を指すのか、flag branch によって別 table を選択しているのかは runtime 確認が必要。

### 2) audit

```text
python tools\r004\audit_register_symbols.py --candidate scratch\r004_candidates_diag53_run91.txt
python tools\r004\r004_filter_applied_candidates.py --candidate scratch\r004_candidates_diag49_51_applied.txt --candidate scratch\r004_candidates_diag53_run91.txt --out scratch\r004_candidates_diag49_53_applied.txt
python tools\r004\audit_register_symbols.py --candidate scratch\r004_candidates_diag49_53_applied.txt
python tools\r004\test_audit_register_symbols.py
```

期待:
- diag53 raw 候補 apply 後は `not_in_register_count=0`, `case_missing_count=0`, `label_missing_count=0`, `verdict=PASS`
- combined applied set 全体も `verdict=PASS`（2026-11-29 実測: `candidate_count=80` / `block_count=76` / `func_start_count=4` / PASS）
- selftest `AUDIT_SELFTEST_PASS`

注意（apply 後に harvest を再実行した場合）:
- `r004_harvest_run_targets.py` は現在の注册状態を見て `ALREADY_REGISTERED` を返す。apply 済みの candidate file を再生成すると filter は該当行を落とすため、combined audit は apply 前集合（diag53 では 77 件）だけを検査する。
- apply 済み 3 件の検証は candidate audit ではなく snapshot 実照合で行う: `rg -n "case 0x1fff80u|label_1fff80:" runner_sources/generated/ps2_recompiled_functions_part_008.cpp` と `rg -n "0x1fff80|0x29a324|0x29a354" runner_sources/runner/register_functions.cpp`（slot `262110` / `420039` / `420051`）。
- combined applied set は apply 前に生成する運用を守る。

### 3) snapshot / commit / push

```text
python tools\r004\snapshot_runner_sources.py
git add -A
git commit -m "feat: register R004 diag51 scheduler handler 0x247150"
git push origin experiment/r010-callback-stack-isolation
```

commit 前に次を確認:
- `git status --short`
- snapshot が `runner_config/harvest` を消していないか
- 新恒久 helper が `tools/r004/pipeline` ではなく `tools/r004/` 直下か

### 4) diag60 build

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start r004_gen_diag60_build -Command "cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch
```

完了条件:
- `[bg-build-notify]` 終端通知で `state=exit:0`
- log 末尾に `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe`
- error なし
- 成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` の更新日時とサイズが更新されている
- 既存許容 warning: `LNK4006`, `LNK4088`

### 5) run92 watch JSON

新規 run の watch JSON は次を必須とする:

```json
{
  "preset": "ps2tick",
  "logStallSeconds": 300,
  "progress": {
    "target": 30000,
    "stallSeconds": null
  }
}
```

`patterns` は run ごとに追加してよいが、`progress.stallSeconds:null` と `logStallSeconds:300` を削らない。

推奨 patterns:
- `\\[perf\\]`
- `\\[gsstats\\] gs-thread time`
- `\\[r004:diag\\]`
- `\\[EeScheduler:missing-target\\]`
- `s4primary_hnd\\[0x`
- `s4probe_hnd\\[0x`
- `READ_FAIL:`
- `s1tbl\\[0x30\\]`
- `0x1fff80`
- `\\[r011:state-hash\\]`（决定論試験 run のみ）

### 6) run92 起動

`scratch\r004_gen_diag54_run92_batch.watch.json` を作ってから起動する。

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start r004_gen_diag54_run92_batch -Command '$env:PS2X_CALLBACK_STACK_DIAG="1"; $env:PS2X_PERF_LOG="1"; $env:PS2X_GS_STATS="1"; $env:PS2X_R004_DIAG_STOP="1"; & "scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe" "scratch\extracted\SLPM_666.60"' -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch
```

决定論試験 run では `$env:PS2X_STATE_HASH="100";` を追加する（`[r011:state-hash]` を 100 vblank ごとに出力）。

注意:
- PowerShell で `-Command` 内の `$env:` 展開を防ぐため outer は single quote を使う。
- 実行中 runner/build を勝手に停止しない。
- `progress-stalled` が来ても、新テンプレでは本来発生しない。古い watch を使う場合は GS sparse tick 誤発火候補として扱い、単独で停止しない。

## 候補登録ポリシー

登録可:
- runtime で scheduler target として確認された住所
- generated 命令境界に存在する住所
- `REGISTER_BLOCK_ENTRY` として applier v2 が switch/case/label を同一関数内へ挿入できる住所
- `$s4+0x68` primary 経路で read OK かつ code-region 内の pointer deref 候補
- 低確度 probe ではなく confirmed candidate として分類できる住所

登録不可または保留:
- `$s4+0x68` 以外の probe 住所だけで得た handler
- read 失敗値
- 実値 `0x0` と read 失敗が区別できないログから得た値
- unaligned 値
- not instruction boundary 値
- data/heap 値
- 別関数の case/label だけを持つ値
- `0x2594f0` / `0x259500` のように switch-head 無しで applier v2 が skip する候補

raw candidate には未登録 skip が残るため、監査では applied 候補ファイルを使う。

## Applied candidate 分離

```text
python tools\r004\r004_filter_applied_candidates.py --candidate runner_config\harvest\r004_candidates_diag49.txt --candidate runner_config\harvest\r004_candidates_diag50.txt --out scratch\r004_candidates_diag49_50_applied.txt
python tools\r004\snapshot_runner_sources.py
```

注意: `tools/r004/pipeline` へ置くと snapshot で消えるため、この helper は `tools/r004/` 直下を正典とする。

ledger（applied set）の取り扱い（2026-11-29 実測で確定）:

- `r004_harvest_run_targets.py` は**現在の注册状態**を見て verdict を決める。apply 後に同じ run ログで再生成すると `ALREADY_REGISTERED` になり、`r004_filter_applied_candidates.py` は `REGISTER_*` だけを継ぐため ledger から落ちる。
- したがって ledger は **apply 前の harvest 結果から構築する**運用を正とする（diag53: 生成時点で 80 件 PASS、diag54: 生成時点で 78 件 PASS）。apply 後に再生成した ledger は過去 cycle の一部を欠く（diag49_54 実測 78 件 = 0x1fff80 / 0x29a324 / 0x29a354 を欠く）。欠く件数の検証は apply 時 audit と snapshot 実照合（`rg -n "case 0x1fff80u" runner_sources/generated/...` と register 行）で担保する。
- apply 前の状態へ照合し直す場合は、過去世 snapshot を `git show <commit>:runner_sources/runner/register_functions.cpp` と `.../generated/*.cpp` から scratch へ取り出し、`--register` / `--generated-dir` で指す。

## 重要ファイル

### Runtime / dispatch sources

- `scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\generated\ps2_recompiled_functions_part_006.cpp`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\generated\ps2_recompiled_functions_part_008.cpp`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\generated\ps2_recompiled_functions_part_009.cpp`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\generated\ps2_recompiled_functions_part_011.cpp`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\generated\ps2_recompiled_functions_part_013.cpp`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp`
- `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\EeScheduler.cpp`

### Main snapshot / config

- `runner_sources/generated/ps2_recompiled_functions_part_*.cpp`
- `runner_sources/runner/register_functions.cpp`
- `runner_sources/vendor_runtime/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp`
- `runner_config/harvest/r004_candidates_diag49.txt`
- `runner_config/harvest/r004_candidates_diag50.txt`
- `runner_config/harvest/r004_candidates_diag49_50_applied.txt`
- `runner_config/harvest/r004_candidates_diag51_run90.txt`
- `runner_config/harvest/r004_candidates_diag51_run90_summary.txt`
- `runner_config/watch/`

### Audit / pipeline tools

- `tools/r004/audit_register_symbols.py`
- `tools/r004/test_audit_register_symbols.py`
- `tools/r004/r004_filter_applied_candidates.py`
- `tools/r004/pipeline/r004_apply_dispatch_entries_v2.py`
- `tools/r004/pipeline/r004_verify_case_scope.py`
- `tools/r004/pipeline/r004_validate_candidates.py`

## Snapshot 運用

恒久 rule: `docs/ai/rules/r004-snapshot-canonical-source-rule.md`

必須:
- source 編集は vendor_unified scratch で行う。
- main snapshot へは `snapshot_runner_sources.py` で反映する。
- snapshot 出力先だけを編集入口にしない。
- `runner_config/harvest/` と `tools/r004/pipeline/` の恒久物は入力側 scratch/docs tmp から再生成できる状態にする。
- upstream vendor `ran-j/PS2Recomp` へ push しない。

## 監視運用

恒久 rule: `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`

- 長時間 build/runner は `background_build.ps1 start`。
- 完了/監視通知は `bg-build-notify` を待つ。
- `progress-stalled` は runner 遷移域で GS sparse tick により誤発火するため、新 watch では `progress.stallSeconds:null` で無効化する。
- ログ完全停止だけを検知するため `logStallSeconds:300` を入れる。
- 実行中の runner/build を理由なく停止しない。
- 完了確認は status だけでなく log 末尾と成果物の更新日時・サイズを併せて見る。

## 低 FPS 現状制約

- 主因候補: GS raster 律速 + game VSync pacing。
- GS 実処理・DMA/GIF/VIF・frame buffer 診断を無効化して FPS を稼ぐ方針は取らない。
- 速度改善は候補登録ループの進行状況を見てから隔離実験で判断する。
- headless present 省略は候補であり、単独導入しない。

## 完了ゲート

次の cycle 完了:
1. `0x247150` が case/label/register として audit PASS 化。
2. `r004_gen_diag53_build` 成功。
3. run91 で `0x247150` 通過を確認。
4. run91 で `s4primary` / `s4probe` harvest 出力と read 成否識別を確認。
5. 次 blocker 候補があれば harvest summary と candidate file を scratch 側に保存し snapshot。
6. docs / current-task / commit / push 完了。

## diag127 result and Review pivot (2026-12-01)

- `diag127_fast_1fb770_run` 完了: `exit:0`, elapsed `36分53秒`, log `1,049,074` bytes @ `2026/12/01 09:28:38`。
- terminal missing target: `0x1fb5f0`。`branch_pc=0x280f30`, `RA=0x280f38`, `sp=0x1fefe70`, `gp=0x304070`。
- `s4primary_hnd[0x68+0xc]=0x1fb5f0` が runtime 証拠。
- heap summary: `callbackTop=0x1fd4000`, `worstGap=0x8e80`, `allocFailCount=0`, `guardHits=0`。
- state compare `diag126_fast_1fdc10_run` vs `diag127_fast_1fb770_run`: `DETERMINISTIC`, common vblank `100..30700`。
- harvest candidate: `scratch/r004_candidates_diag127_fast_1fb770.txt` の `0x001FB5F0` 1件。
- evidence: `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`, `current_generated_case=False`, `current_generated_label=False`, `func_start=False`。
- 単一 candidate apply は実施しない。`0x1fb770` apply 後も vblank 進行は `30700` で止まり、次の missing target へ場所が移動しただけの状態が続いたため、candidate loop 飽和判断を確定した。
- 次は `scratch/vendor_review/PS2Recomp` を Review Stage3 Ghidra 境界再コンパイルの base として使う。

## Review build snapshot (2026-12-01 11:20 JST)

- Review runner build `review_ghidra_map_runner_build_1` は 09:48 開始。`status` ファイルは `running` だが更新時刻は 09:48 で古い。ログ `scratch/review_ghidra_map_runner_build_1.log` は 10:49 まで進み、末尾は `コードを生成中...`。`ps2EntryRunner.exe` はまだ無い。
- 実 process: `cmake.exe` PID 10516、`MSBuild.exe` PID 9712、`cl.exe` PID 11204 が生存。`cl.exe` は 09:52 開始、WorkingSet 約 2108.6 MB。実行中 build tree は変更しない。
- Review build log line 265 に `MSB8027` duplicate `register_functions.cpp` 警告あり。対象は `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp` と `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated/register_functions.cpp`。両者は size `19,441,304` bytes / timestamp 同一で content 差は無視できた。
- Review split grouped dry/apply 実測:
  - input `scratch/recomp_ghidra_map_out_review_split`
  - `source_files=7021`, `function_blocks=7021`, `group_count=23`, `max_bytes=6000000`
  - grouped output `scratch/recomp_ghidra_map_out_review_split_grouped` に 23 parts、合計 `199,057,831` bytes
  - apply dry-run: `grouped_parts=23`, `old_fun_files=6842`, `old_cpp_files=7021`, `old_part_files=0`, `old_generated_register_exists=True`
  - `tools/r004/pipeline/r004_apply_grouped_review_generated.py` を修正し、`register_functions.cpp` と part files を除く全 generated `.cpp` を backup する形にした。これにより entry/thunk/stub 系 180 件の重複定義を残したまま grouped parts を適用する問題を回避する。
- Review build 時間の本命ボトルネック候補は巨大 generated function:
  - `FUN_001cc430_0x1cc430.cpp`: `62,574,371` bytes
  - `FUN_00260dc0_0x260dc0.cpp`: `14,995,164` bytes
  - `FUN_00260de0_0x260de0.cpp`: `14,993,261` bytes
  - `FUN_0026d860_0x26d860.cpp`: `11,245,729` bytes
  - これらは単体で `max_bytes` を超えるため grouping では 1 function = 1 group になる。compile unit 数は 7022 から 23 へ減るが、巨大 file 自体は残る。
- 巨大 function の直接原因候補は Ghidra CSV の重複境界:
  - `S:\AppS\Ghidra_PS2\work\ghidra_functions.csv` line 2359: `FUN_001cc430,0x1CC430,0x2900C7,200486`。直後の line 2360 は `FUN_001cc440,0x1CC440,0x1CC457,6` で、同一開始域が巨大 range に包含されている。
  - 同 CSV line 5271/5273/5447: `FUN_00260dc0` は `0x260DC0-0x28FAB7`、`FUN_00260de0` は `0x260DE0-0x28FAC7`、`FUN_0026d860` は `0x26D860-0x28FC37`。
  - Review generated register は overlap 内でアドレスごとに別関数を選ぶ例がある。`0x1cc440` は `FUN_001cc440` へ、その周辺の `0x1cc434`, `0x1cc438`, `0x1cc444` は `FUN_001cc430` へ登録されている。runtime 機能以前に compile 負荷と境界妥当性が未検証。
- Ghidra overlap audit 実測 (`tools/analysis/r004/ghidra_function_overlap_audit.py`、出力 `scratch/ghidra_function_overlap_audit.txt`):
  - `rows=6984`, `overlap_function_count=5`, `giant_function_count=4`。
  - giant top:
    - `FUN_001cc430 start=0x1cc430 end=0x2900c7 range_bytes=801944 instructions=200486 starts_inside=3977`
    - `FUN_00260dc0 start=0x260dc0 end=0x28fab7 range_bytes=191736 instructions=47934 starts_inside=996`
    - `FUN_00260de0 start=0x260de0 end=0x28fac7 range_bytes=191720 instructions=47930 starts_inside=994`
    - `FUN_0026d860 start=0x26d860 end=0x28fc37 range_bytes=140248 instructions=35062 starts_inside=842`
  - Review build の obj 観測: `scratch/build/PS2Recomp_review` 配下に `2417` obj、合計 `817,797,561` bytes。最新 obj は `FUN_001cc430_0x1cc430.obj` size `0` @ `2026/12/01 10:50:02`。現行 cl.exe は巨大 `FUN_001cc430` 経路で時間を使っている可能性が高い。
- Review register fan-in 集計:
  - Review split register で `= FUN_001cc430` の map 行数は `196509`。
  - 比較: main crash register の `= sub_001FAFF0` は `984`、`= sub_001F8B30` は `448`、`= sub_00270A50` は `5284`。
  - Review の巨大関数は compile 負荷だけでなく、runtime dispatch 対象を広げすぎる可能性がある。Review Stage3 をそのまま runner gate へ進める前に、巨大境界を split/exclude するか、main crash generated + Review HIGH candidate の hybrid を評価すべき。
- 候補 `0x1fb5f0` の静的状態:
  - main crash vendor 側 `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_008.cpp` には `// 0x1fb5f0: 0x3e00008 jr $ra` が存在するが、main generated register 側では `0x1fb5f0` 相当 comment が無かった。audit result は `NOT_REGISTERED`, `verdict=FAIL`。
  - Review vendor 側では `FUN_001cc430_0x1cc430.cpp` 内へ `case 0x1fb5f0u: goto label_1fb5f0;` と `label_1fb5f0` が生成済み。register でも `g_ps2RecompiledFunctionTable[257402] = FUN_001cc430_0x1cc430; // 0x1fb5f0` が存在する。
  - これは Review runner 実行前の静的確認であり、runtime 成功の証拠ではない。Review runner が完成して screen observation / fast diag を行うまで `0x1fb5f0` の runtime 解消は未確定として扱う。
- wakeup insurance: `wku_22f671c10001xK94NDVwidGUuw` @ `2026-12-01T02:50:16.265Z` で Review build 完了・停滞・失敗を確認する。build 実行中は runner 起動や vendor/build tree 変更を行わない。

## Review candidate loop 運用（2026-12-02 恒久化）

- review vendor（`scratch/vendor_review`、`FUN_` 命名）への candidate apply は `r004_apply_dispatch_entries_v2.py` へ `--gen-dir` / `--register` / `--decl-header` を必ず明示する。既定は main vendor（`sub_` 命名）を指し、未指定だと main header へ `FUN_` prototype が混入する（2026-12-02 に 1 件混入・即削除。main vendor ツリーへ review 名を混入させない）。
- 同脚本の table 挿入は 2026-12-02 修正で slot 順の直前 line アンカー（`GeneratedFunctionTableInitializer` constructor 内）。旧実装の EOF アンカー挿入は constructor 外に落ちて compile 失敗（build_3: C4430 / C2369 / C2065）。prototype 注入（`--decl-header`）と dry 表示 `planned new prototypes` を併せて追加済み。冪等: 既存 `(symbol, addr)` は再挿入しない。
- `audit_register_symbols.py` も review ツリーでは `--generated-dir` / `--register` を明示する（既定 main 参照だと review candidate に対し誤 FAIL）。apply 前 audit は NOT_REGISTERED を報告して当然で、正式ゲートは post-apply audit の `verdict=PASS`。
- review 側 `ps2_recompiled_functions.h` は prototype 6842 本で `FUN_0011f570_0x11f570` が欠落していた（元生成 table にも `[32090]` 相当が無く、review runner の `0x11F570` 停止と一致）。apply の prototype 注入がこの種の欠落を自動補う。
- 完了判定は通知の exit 行だけでなくログ末尾（`error` / `ninja: build stopped` / `command failed`）と成果物 mtime/size の併用（`known-issues/KI-20261202-19` 誤報告 2 件実測: build_1 link 失敗・build_3 compile 失敗）。
- head 自己ループ検出（2026-12-02 追加・run2 実測）: `[run:tick]` の pc 一定 + ra 不変 + missing-target 0 件 + gif/dma 転送数が動かない → 画面空白を伴う boot 停止。原因は table の巨大内部 pc エントリが switch 無し head を指し head 末尾の `j` 先が自分自身へ循環する機構（詳細 `decisions/2026-12-02-review-giant-head-selfloop-table-reattachment.md`）。対処は該当 pc を覆う gap body（switch case 付き）への table 行置換 + prototype 注入 + post-audit。手作成 candidate（REGISTER_BLOCK_ENTRY・source=runtime_tick_loop_analysis）で運用する。apply 脚本のシンボル regex は gap 名対応のため `[0-9A-Za-z_]+` 系（2026-12-02 修正）。

## review table 再生成ゲート（2026-12-02 方針転換）

- review 系統では per-entry candidate loop（1 件ずつ追跡）を終了し、`tools/r004/pipeline/r004_regen_dispatch_table_from_bodies.py` による table 再生成ゲートへ切り替えた（ユーザー指示・正典 `decisions/2026-12-02-review-table-regen-from-body-ranges.md`）。根拠は body 宣言 `// Address: lo - hi` の包含関係（最小 span 選択・推測なし）。per-entry 修正（0x11f570 / 0x2900c0 gap / 0x27e7f8）は再生成に取り込まれる（2026-12-02 実測で key slot 維持を確認）。
- 検証はビルド＋採取 run 1 回だけ（`background_build_heavy.ps1 -AutoRunCommand/-AutoRunName` で build 成功直後に自動起動）。到達 vblank・dma/gif/gsw 進行・止点を現状（vblank 214・0x27e7f8・描画なし）と並べて報告し、次の壁の追跡は行わない。
- 上記の per-entry 恒久手順（apply 明示 3 引数・slot 順挿入・post-audit）は main 側 candidate loop では有効なまま。

## 通知・wakeup 詳細（AGENTS.md から移した運用仕様）

- ntfy 正典 script: `S:\Documents\Kilo_Commons\Common_Operations\bin\kilo-ntfy-send.ps1`（PATH wrapper `kilo-ntfy-send`）。各調査のランナー開始時、およびユーザーに画面確認を要求したいときに agent が明示的に使う。Priority は 3 で送る。同じ通知を短時間で繰り返さない。自動 ntfy 送信や重複抑制ロジックを `background_build.ps1` / `background_build_remote.ps1` 等のスクリプトへ組み込まない。
- Title / Message / Tag は状況に応じて変える。Title に host 名を入れる場合、その host は必ず runner 実行側の host から取る（remote submitter の ssh target、local job host、runner watch meta 等）。Topic 解決は `-Topic` > `KILO_NTFY_TOPIC` > Strata 起動バッチ内の `-NtfyTopic` の順。例: `kilo-ntfy-send -Priority 3 -RunnerHost <runner-execution-host> -Slug <slug> -Profile <profile>`、画面確認例: `kilo-ntfy-send -Priority 3 -Title '<調査名>画面確認依頼（<runner-execution-host>）' -Message '<slug> / <profile> / 表示確認' -Tag info`。
- wakeup 原則: 完了・異常・画面確認は `bg-build-notify` と ntfy の基本通知を検知して処理する。wakeup は細かく置かず、通知未達に備えた保険を 1 本だけ持つ。保険 wakeup は remote job の完了予定より後の時間帯に置き、発火時に未通知なら artifacts/status 確認と次の remote 送信まで行う。Review vendor/build tree は変更しない。
- FPS remote 送信正典コマンド: `pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <profile> -SyncVendorFps -Detached`。remote job-runner script/receiver 自体は原則変更しない。例外として 2026-12-03 その20 で `runOnly` ルートの追加のみ承認済み（正典: `docs/ai/decisions/2026-12-03-114-relay-run-only-route.md`）。`start/status/stop` 語彙と既存 profile の挙動はそのまま、profile に `"runOnly": true` を持たせたジョブだけ configure/build を飛ばす。`background_process start` では `-Detached` 付き launcher だけを開始し、worker は `Start-Process` で分離して状態ファイル・通知で拾う。FPS gate profile は remote profiles.json の `fps-pdb-vendor-fps-minimal-off` / `fps-pdb-vendor-fps-pure-unset-off` を使う。
- 長時間ジョブ投入: 上の remote 投入は `background_process start` で launch だけ行い、tool 内でジョブ終端まで待たない。`monitor` や `ready.pattern` で終端検知を待つのではなく、local terminal `.status` / milestone / `bg-build-notify` / ntfy で後から拾う。local build / run も `background_build.ps1 start` で開始し `.status` と通知で完了を取り込む。remote 投入は `-Detached` を既定とし、launcher が `Start-Process` で worker を分離して即 exit する。
