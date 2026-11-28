# R004 動的ディスパッチテーブルの一括解析と診断用自動停止

**Date**: 2026-11-28
**Status**: 進行中（diag46 build / run87 検証待ち）

## 背景

R004 は「1ランナー実行 → 未登録アドレス1個検出 → 停止/解析/登録/再ビルド/再起動」を繰り返しており、起動シーケンスを毎回通過するため時間がかかる。1回の実行から複数の有効候補を回収し、一括登録する方式へ転換する。

## 静的解析で確定したディスパッチテーブル

1. 静的ジャンプテーブル `0x002E4A40`（別基点 `0x002E4AFC`、範囲は凡そ `0x2E4A40..0x2E4C98`）
   - `sub_002815C0_0x2815c0` が `lui $v0,0x2E; addiu $v0,0x4A40|0x4AFC; sll $v1,$a0,2; addu; lw $v0,0($v0); jalr/dispatchGuestBranch(...)` で参照。
   - 実値（ELF ダンプ `scratch\r004_handler_table_2e4a40.txt` / `..._2e4afc.txt`）: `0x220E80,0x23CBB0,0x2521F0,0x21AC40,0x242220,0x235A20,0x256EA0,0x247330,0x210970,0x22DAA0,0x2816F0,0x281610,0x2815B0,0x24F830,0x288F00,0x2A46B0,0x2A4670,0x2A45F0,0x2BDBA0,0x2C4760` など。run83 の handler window と一致。
2. 実行時オブジェクトテーブル（`branch_pc=0x1ce4cc`, 0x20d0d4 経路）
   - `lw $v0, 0x34($s1)` (`$s1≈0x1e47ec0`) 経由。handler 例 `0x23a2d0`,`0x23a150`（`sub_00239440` 内の命令境界）。
   - 実行時構築のため ELF file ダンプには現れない（BSS/heap）。ランタイム dump が必要。
   - 静的抽出は不能: `lw $v0,0x34($s1)` の `+0x34` は part_012/014/006/011 各所で float/short 読み書きに使う汎用オブジェクトフィールドで、handler ポインタ値は実行時に計算される。従って object-table handler の一括収集は実行時 harvest（`EeScheduler` の `s1tbl` dump）に依存する。run88 は `0x23a150` 登録済みで次 blocker がやや深くなったため、低FPS遷移(tick~8040) を抜けて blocker 到達を待つ。

## テーブル値の有効性判定（データ混入の除外）

`r004_dump_jump_table.py` + `r004_validate_candidates.py`（生成コードの命令境界コメント `// 0xADDR:` と `// Address: lo - hi` 関数範囲に照合）で候補を分類:

- 候補 152 → `ALREADY_REGISTERED=72`, `REGISTER_BLOCK_ENTRY=64`, `REGISTER_FUNC_START=4`, `DATA_OR_INVALID=3`, `NOT_IN_CODE_REGION=9`。
- 除外例: `0x50434947`(=`GICP`), `0x5F464645`(=`_FFE`), `0x00027530`, `0x0000753x`, `0x00303030`, `0x002E2E00`, `0x002E3230`。
- 有効判定の根拠: (a) 4 byte 境界, (b) 既知関数の `Address` 範囲内, (c) `// 0xADDR:` 命令境界コメントが存在。func_start か block 内かを区別。
- 候補一覧: `scratch\r004_dispatch_candidates.txt`。

## 既存診断が既に出力している情報

- `EeScheduler.cpp` の missing-target ハンドラ: `sp[-0x40..0x3C]` の 32 word を dump（run83 の handler window の由来）。
- `ps2_runtime::reportMissingFunction`: `[guest-branch:missing-target]` として `a0/s0/record/vtable` のオブジェクト窓を dump（max 16 reports）。全 missing の共通出口。

## 診断用自動停止の実装（通常動作不変）

既存 `MissingFunctionPolicy`（既定 `ContinueToTarget`, `Stop` は既存 test 用）と共通出口 `reportMissingFunction` を利用。診断限定の収集上限を導入:

- `ps2_runtime.h/.cpp`: `setDiagnosticMissingStopLimit(uint32_t)` / `diagnosticCollectActive()` / `diagnosticMissingStopLimit()` と `m_diagMissingStopLimit{0}`。
- `reportMissingFunction`: 収集上限 `n>0` かつ `reportIndex+1>=n` で `std::cerr.flush()` 後 `requestStop()`。上限 0 なら既存挙動のまま。
- `EeScheduler.cpp`: 収集 active 時に `$s1+0x30..0x12C` の object-table 候補を `s1tbl[...]` として追記 dump（境界チェック付き）。
- `main.cpp`: `PS2X_R004_DIAG_STOP=<count>` があれば `setDiagnosticMissingStopLimit(count)` を設定。無指定なら無変。

停止経路（検証済み）: `reportMissingFunction`→`PS2Runtime::requestStop`→`m_eeScheduler->requestStop`→scheduler run() 終端→gameThreadFinished→main run() の `while(!isStopRequested() && !gameThreadFinished)` 終端→`CloseWindow()`→`main` の `std::cerr.flush(); std::_Exit(0)`。ログ flush は各 `std::endl` と明示 `flush()` で担保。通常実行（env 無し）は `ContinueToTarget` のまま無変。

## 次の手順（本決定で確定した順序）

1. diag46（auto-stop + `0x23a150` 登録）で run87 を `PS2X_R004_DIAG_STOP` 付き実行。`s1tbl` と missing 窓から実行時 object-table の複数候補を一括回収し、即停止で時間削減を確認。
2. 回収候補を `r004_validate_candidates.py` で ELF/生成コード照合。
3. 静的 table の `REGISTER_BLOCK_ENTRY`/`REGISTER_FUNC_START`（64+4）と object-table 候補を diag47 で一括登録（case/label/table entry）。
4. run88 で一括通過（新 missing 数の減少・progress 前進・target 到達）を確認。
5. baseline 比較で GS/黒画面/実行経路に退行がないことを確認。
6. 隔離診断設定で headless/present 省略等の速度改善検証（GS 実処理・DMA/GIF/VIF・フレームバッファ遷移は維持）。

## 実行時 harvest 結果と一括登録（diag47 run88, 2026-11-28）

- run88（`PS2X_R004_DIAG_STOP=1`）は scheduler blocker で自動停止 `exit:0`（15分, 最終 `[run:tick] tick=13200` 到達後）。低FPS遷移を抜けて `[EeScheduler:missing-target]` を検出し、自動停止で post-blocker スピンを回避。
- 新しい scheduler missing target: `pc=0x2000d0`, `branch_pc=0x281124`, `entry=0x100008`, `ra=0x28112c`。`branch_pc=0x281124` は静的 jump-table dispatcher（`sub_002801A0`/`sub_002815C0` 系, part_013）。すなわち現在 blocker は静的 dispatcher 系 → 静的候補一括登録が正当。
- `s1tbl[0x30..0x12C]` の値は `0x13831e0/0x13871e0/0x74c9000/0xdec9c0` 等 → code region(0x100000-0x2fc380) 外の heap/data。`$s1=sp[16]=0x1e47ec0` はこの分岐では data オブジェクトで、handler ではない（=`0x2000d0` 自体が target）。
- `0x2000d0` は part_008 `sub_001FAFF0_0x1faff0`（0x1faff0〜0x20021c）内の fall-through block entry（直前が `jr $ra; return;` の死コード、通常フロー外、dispatcher からのみ到達, `label_2000d0` 未生成）。
- 一括適用（`docs\ai\tmp\r004_apply_dispatch_entries.py scratch\r004_candidates_diag49.txt --apply`）: 静的検証済み候補68 + 実行時確認 `0x2000d0` = 69。生成 edit 138（part_008〜016）, register 新行 66。dry-run で `candidates_missing_context=0`。ビルドは `file(GLOB CONFIGURE_DEPENDS generated/*.cpp)` で split parts を直接コンパイルするため re-combine 不要。
- 次の検証: diag49 ビルド→run89（`DIAG_STOP=1`）で `0x2000d0` 群通過と deeper blocker 再harvest 確認（実行回数を削減できるか）。

- 静的 table の 64 block entry 一括登録は object-table 候補回収後に diag47 で実施（現状の直接 blocker は object-table 由来のため、speculative な大量編集を避ける）。
- 生成コードへの case/label 挿入は構造を壊さないよう補助スクリプトで行い、挿入後は diff で命令位置を確認する。

## 低FPS/黒の実測プロファイル（run85/run88 gsstats, 2026-11-28）

- 低FPS遷移域（guest_vps 6〜10）での GS stats: `gs-thread time tracked=0.0% untracked=0.5% alone≈90% transfer≈1.7% upload≈5.8% idle≈0%`, `batches untracked/s≈6.5 prims/batch≈800 boxpx/batch≈158k-168k`, `Mpx/s box≈7.5 texsamples≈6 bigbox≈1.5`。
- 解釈: GS CPU バックエンドが large box 単体プリミティブ（1バッチ当たり約16万px）の rasterize に ~90% を費やし律速。これは scheduler missing-target ハングではなく、重いデモ/タイトルシーンとゲーム側 VSync pacing 由来の低FPS。`black_frames` は遷移で 0/多数が交互。
- 帰結: host present 省略（headless 診断案）だけでは guest_vps 低FPS は改善しない見込み（律速は GS raster とゲーム pacing）。速度改善は present 省略より「GS raster 効率」または診断専用で EE を VSync 待ちから解放する方向が要るが、GS 実処理維持の制約上、隔離検証で挙動・停止位置を比較してからでないと導入しない。
- run88（scheduler 限定自動停止, `DIAG_STOP=1`）は遷移域を低速で進行中で、まだ object-table scheduler blocker（tick~16000, `0x23a150` 以降）未到達。到達時の `[EeScheduler:missing-target]` と `s1tbl` 一括回収を watch 通知で待つ（wakeup/ブロッキング待機は不使用）。

## 一括登録 applier 修正（v1→v2, 2026-11-28）

- v1（`r004_apply_dispatch_entries.py`）は enclosing 関数を「直前の `default: break;`」で特定した。switch を持たない leaf 関数（例 `sub_001F37A0`）や巨大関数境界で誤判定し、`label` は命令の実関数、`case → goto` は別関数の switch に入り `C2094 ラベル未定義`（diag49: `label_1f37a0/259500/2594f0`）。さらに誤 symbol の register 行（例 `0x2594f0 -> sub_00258890`、実際は `sub_002594D0` 内）で実行時に関数誤呼び出しリスク。
- 復旧: `r004_unapply_dispatch_entries.py` で v1 の挿入 138 生成行・69 register 行を除去（生成 138=138 完全一致）。register は既存 entry を 3 行過剰削除したが、すべて candidate の関数 entry 登録であり v2 が正しい symbol で再登録（`0x1f37a0 -> sub_001F37A0` 等 verified）。非候補の `0x210890` 等は元々未登録で無関係。
- v2（`r004_apply_dispatch_entries_v2.py`）: enclosing=命令直前の最後 `void sub_`（default 非依存）。addr==関数 entry なら register のみ。block ならその関数の `switch (ctx->pc) {` 直後へ case、label は命令直前（同一スコープ保証）。switch head 無し leaf の block は skip。dry-run 67 applied / 126 gen edits / 66 register。
- 静的検証 `r004_verify_case_scope.py`: 関数スコープで case の goto label が同関数内に定義あるか確認。label 正規表現を `^\s*label_` に修正後 `scope_problems=0`。v1 検出 15 件はインデント付き既存 label の誤検知だった。
- diag49b（`r004_gen_diag49b_batch_build`）でビルド真否を確認。ビルド対象の runner ソース（生成 part 17 + `register_functions.cpp` 1, 計 ~98.5MB）は `scratch/` 配下で gitignore され diff/revert が困難 → 復旧効率化のため git 追跡化を検討（未実施）。

## ソース/成果物の git 管理（2026-11-28, diag49b 成功後に実施）

- 検証: diag49b `exit:0`（error_lines=0）、成果物 `56448512` B `21:30:13` 更新、run89 起動で ELF ロード/実行開始/`[run:tick]` 進行（runnable 確認）。ゲート充足で追跡実行。
- 問題: `scratch\vendor\PS2Recomp` は独立 clone（origin=ran-j/PS2Recomp）。vendor `.gitignore` が `ps2xRuntime/src/runner` 全体を無視 → 生成 part は vendor でも未追跡。main repo は nested repo 配下を追跡できない。
- 追跡方針（低除外: exe/lib/obj/build, `*_combined_generated.cpp` 97MB 基线, 抽出ROM, runNN split snapshot 209MB は対象外）:
  - `tools/r004/snapshot_runner_sources.py` で再生成可能なスナップショットを作成。
  - `runner_sources/generated/`（生成 part 17）, `runner_sources/runner/register_functions.cpp`, `runner_sources/vendor_runtime/...`（hand-edit 計装12 + CMakeLists）。
  - `runner_config/watch/*.watch.json`, `runner_config/harvest/*`（candidates/handler table）。
  - `tools/r004/pipeline/*`（docs/ai/tmp の gitignore・7日 archive から `r004_/r010_/ps2recomp_` 計59 を救出）。
  - main commit `1e35e07`（137ファイル/約99MB）。一次源保護として vendor clone にも計装13+register を local commit `e7a5543`（vendor_dirty=0、生成は ignore のまま）。
- 更新手順: vendor/scratch ソース編集後に `python tools\r004\snapshot_runner_sources.py` → `git add -A` → commit で diff 化。次回ビルド前に snapshot 実行が推奨。

## scheduler dispatch の実機構と harvest 修正方針（part_013 `sub_00280180`, 2026-11-28）

- 現在の scheduler blocker（`branch_pc=0x281124`, target `0x2000d0`）の dispatch を生成コードで確定:
  - `0x281104: lw $v0,0x68($s4)` → `0x281124: jalr $v0`（`GuestBranchKind::IndirectCall`, dispatchGuestBranch target=`$v0`）。handler 関数ポインタは scheduler thread control block の **`$s4+0x68`**。run88 の `pc=0x2000d0` は `[$s4+0x68]`。隣接 `0x60/0x64/0x70` にも handler 系ポインタがありうる。
- 直前 `EeScheduler` harvest は `sp window` と `$s1(=sp[16]=0x1e47ec0)+0x30..0x12C` を dump していたが、この dispatcher 系では `$s1` ではなく `$s4` が handler table。dump 値（`0x13831e0` 等）が heap/data に見えた原因（見るべき領域違い）。
- 方針（diag51 初版実装済み・run90 で `$s4` 値 dump 確認済み）: `EeScheduler:missing-target` 時に scheduler thread の `$s4`（GPR20）相当を読み、`$s4+0x68` primary 経路と `+0x60/+0x64/+0x70` probe 候補を区別して dump する。run90 で branch_pc=`0x20d0d4` は `$s4+0x68` 直接スロットではない dispatcher 系と判明したため、primary/probe 分離・read 成否明示・overflow 対策を安全修正として追加した。run90 出力時点では旧形式 `s4obj/s4hnd` であり、安全修正後の形式は diag52 build で検証予定。

## runner watch.json の progress-stalled 無効化（2026-11-28）

- 事実: GS raster 律速で `[run:tick]` が sparse になる遷移域では、tick 停滞だけでは本物のハングと区別できない。run88・89・90 で `progress-stalled` が連続誤発火した。run90 では tick 停滞中も `[perf]` / `[gsstats]` が継続し、scheduler blocker・Exception・stack overflow は未観測。
- 判断: 次回以降に生成する runner 用 watch.json では `progress-stalled` だけは無効化し、ログ完全停止だけを検知する。プラグイン自体は変更しない。実行中の run90 watch.json は変更しない。
- 現行テンプレ:
  - tick target あり: `{ "preset": "ps2tick", "logStallSeconds": 300, "progress": { "target": <目標tick>, "stallSeconds": null } }`
  - target なし: `{ "preset": "ps2tick", "logStallSeconds": 300, "progress": { "stallSeconds": null } }`
- 意味:
  - `progress.stallSeconds: null` は preset `ps2tick` の `stallSeconds=180` を打ち消し、`progress-stalled` だけを無効化する。`progress.target` 到達通知と終端通知の `progress:` 併記は維持する。
  - `logStallSeconds: 300` はログファイルが 5 分間完全に更新されない場合だけ `log-stalled` として検知する。
  - 自動停止方式では必要な検知は `pattern-matched`（`missing-target`, `s1tbl`/`s4hnd`, `collect-complete`）と終端通知で足りる。

## diag51 run90 実測と audit 修正（2026-11-28）

- run90 結果:
  - `r004_gen_diag51_run90_batch` state=`exit:0`, elapsed=`13分2秒`, progress=`13080`。
  - diag50 batch 登録は有効: `0x247270` 通過後、新 scheduler blocker `pc=0x247150` まで進行。
  - 新 blocker: `thread=1 entry=0x100008 pc=0x247150 branch_pc=0x20d0d4 ra=0x20d0e4 sp=0x1fefcf0 gp=0x304070`。
  - `branch_pc=0x20d0d4` の生成コードは `lw $v1,0x4($a0)` → `sll` → `addu` → `lw $v0,0($v0)` → `jalr $v0` 型の table indirect dispatch。run88 の `$s4+0x68` 直接スロットとは別 dispatcher 系。
- run90 harvest 実測:
  - `$s4=0x199fd34`。primary `$s4+0x68` は `0x6` を返し、derefs はすべて `0x0`。run88 で確認済み primary 経路だが、run90 の branch_pc=0x20d0d4 では handler を供給していない。
  - probe `$s4+0x60`, `+0x64`, `+0x70` からも有効 handler は取得できず。`0x100501` は generated instruction boundary ではなく、`0x8/0x9/0xa` 等は data 相当。
  - sp window の `0x2700f8` / `0x2700e0` は code boundary で既に登録済み。
  - 新規候補は runtime target `0x247150` のみ。これは part_011 `sub_002464A0_0x2464a0` range `0x2464a0-0x2474b0` 内の命令境界で、未登録・case 無し・label 無し・func_start 無し。
- EeScheduler safe harvest 修正:
  - `$s4` read は 64bit 加算で行い、32bit wraparound 防止、PS2 RAM bounds、read OK/FAIL をログに明示。
  - `$s4+0x68` は `s4primary_obj` / `s4primary_hnd`、他 offset は `s4probe_obj` / `s4probe_hnd` に分離し、probe 候補を確認済み primary と同じ確度で扱わない。
  - 既存 `$s1` s1tbl harvest は削除せず維持。
  - diag51 実装の run90 出力は旧 `s4obj/s4hnd` 形式で、安全修正後の `s4primary/s4probe` 形式は diag52 build で検証予定。
- audit 修正:
  - 未登録 applied candidate を `NOT_REGISTERED` として failure 化し exit code 1。
  - 宣言 `// Address` を解析し、split 境界で stale comment になる場合は command body min/max を fallback として使う。候補が function range 外なら `RANGE` failure。
  - candidate kind を保持し、BLOCK 候補は対象 function の `switch(ctx->pc)` 内 `case 0x<addr>u: goto label_<addr>;` と同一 function 内 `label_<addr>:` を要求。FUNC_START 候補は func_start entry 検査で case 検査とは分離。
  - 追加検査: slot 計算、4byte alignment、instruction boundary、symbol 存在/所属、duplicate register、slot collision/duplicate、function range overlap/unknown。
- audit 再検証:
  - raw diag49+diag50 candidate files: `candidate_count=78 block=74 func_start=4 not_in_register=2 verdict=FAIL exit=1`。2 件は applier v2 が switch-head 無しで skip した `0x2594f0` / `0x259500`。
  - applied 候補へ分離: `tools/r004/pipeline/r004_filter_applied_candidates.py` で `runner_config/harvest/r004_candidates_applied_diag49_50.txt` を生成。`candidate_count=76 block=72 func_start=4`, `not_in_register=0`, `case_missing=0`, `label_missing=0`, `range_violation=0`, `symbol_mismatch=0`, `other=0`, `verdict=PASS exit=0`。
  - diag51 raw 候補 `0x247150` だけ audit: `not_in_register=1`, `verdict=FAIL exit=1`。これは未登録の新規候補として正しく検出。
- audit 異常検出テスト: `tools/r004/test_audit_register_symbols.py` で normal PASS に加え、register 削除、case 削除、label 削除、case 誤 function 挿入、candidate 誤 range をすべて FAIL 検出。出力: `AUDIT_SELFTEST_PASS exit=0`。
- diag52 build 検証: safe harvest 修正後の `EeScheduler.cpp` 再コンパイルは `r004_gen_diag52_build` `exit:0`, elapsed `36秒`, 成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` size `56456192`, LastWriteTime `2026/11/28 22:34:58`。error なし、既存許容 warning `LNK4006` / `LNK4088` のみ。まだ new format の harvest 出力実行は run91 で未検証。
