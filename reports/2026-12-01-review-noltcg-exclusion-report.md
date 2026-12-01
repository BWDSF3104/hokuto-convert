# Review開発ビルドのLTCG非依存化と巨大関数 exclusion 検証報告

## 結果

- 完了した件数: 6 / 6
- すべて完了した: はい
- 開発ビルド: `scratch/build/PS2Recomp_review_dev_noltcg`
- 巨大関数 exclusion: `FUN_001cc430` は sentinel stub へ置換済み
- 性能比較用 remote LTCG 系統には触れていない

## 項目1: 保全コミット

HokutoConvert の現状態保全は `7009ffb docs: 現行 Review/FPS 調査状態を保全` で実施済み。

以後のコミットは対象 docs / report に限定した。

## 項目2: LTCG非依存の開発ビルド構成

新規独立ビルドディレクトリ:

- `S:\Documents\Kilo_Commons\HokutoConvert\scratch\build\PS2Recomp_review_dev_noltcg`

分離方法:

- Visual Studio 17 2022 multi-config generator を使用する。
- `CMAKE_BUILD_TYPE` を設定しない。これにより `ps2xRuntime/CMakeLists.txt` の `if(CMAKE_BUILD_TYPE STREQUAL "Release"...)` で `EnableFastReleaseMode()` が発火しない。
- `PS2X_ENABLE_LTO:BOOL=OFF`。
- Release config の flags は `/O2 /Ob2 /DNDEBUG` と `/INCREMENTAL:NO` のみ。
- vendor の `ReleaseMode.cmake` 等の元ファイルは変更していない。分離は build dir 側で完結させている。

実測 cache 値:

- `CMAKE_CXX_FLAGS_RELEASE=/O2 /Ob2 /DNDEBUG`
- `CMAKE_EXE_LINKER_FLAGS_RELEASE=/INCREMENTAL:NO`
- `PS2X_ENABLE_LTO=OFF`
- `PS2X_BUILD_RECOMP=OFF`
- `PS2X_BUILD_ANALYZER=OFF`

Build log 実証:

- `scratch/review_noltcg_exclusion_build_2.log` に `/GL` と `/LTCG` は出ていない。
- `ps2EntryRunner.vcxproj` には `WholeProgramOptimization` / `/GL` / `/LTCG` / `/FORCE` の explicit な記述はない。
- リンク warning `LNK4088` は vendor 側 `ps2xRuntime/CMakeLists.txt:589` の raylib / WinAPI 衝突 workaround `target_link_options(ps2EntryRunner PRIVATE "/FORCE:MULTIPLE")` によるもので、Review exclusion 由来の未解決参照ではない。

成果物:

- `scratch/build/PS2Recomp_review_dev_noltcg/ps2xRuntime/Release/ps2EntryRunner.exe`
- size: `99,109,376` bytes
- LastWriteTime: `2026-12-02 03:22:33`

## 項目3: FUN_001cc430 exclusion と sentinel

巨大 source:

- `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated/FUN_001cc430_0x1cc430.cpp`
- 元の巨大 body は `scratch/review_giant_stub/FUN_001cc430_0x1cc430.cpp.orig` に backup 済み。Review build には投入していない。

Exclusion stub:

- `FUN_001cc430_0x1cc430()` を sentinel 関数へ置換。
- 到達回数は `std::atomic<uint64_t>` で保持する。
- 最初の到達と 1000 件ごとに stderr へ `[r004:review-exclusion-sentinel] reached` を出す。
- `runtime->dispatchGuestBranch(...)` で Return branch を試み、成功時は `[r004:review-exclusion-sentinel] handled` を出す。
- 未処理時は `[r004:review-exclusion-sentinel] unhandled` を出し、`ctx->pc = 0u` で停止する。自己ループにはしない。

除外による影響範囲:

- `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp` 内の `FUN_001cc430_0x1cc430` 参照は `196509` 件。
- 参照対象の巨大関数領域は `0x1cc430..0x2900c7`。
- 重複 register を避けるため `src/runner/generated/register_functions.cpp` は `scratch/review_noltcg_exclusion_backup/vendor_review_generated_register_functions.cpp` へ退避済み。

Candidate supply 実測:

- `python tools/r004/r004_harvest_run_targets.py --log scratch/review_noltcg_exclusion_2_run1.log --out scratch/r004_candidates_review_noltcg_exclusion_2_run1.txt --generated-dir scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated --register scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp`
- 出力: `candidate_count=1`
- candidate: `0x0011F570`
  - `registered=False`
  - `range=none`
  - `verdict=NOT_IN_FUNCTION`
  - `source=guest_branch_missing_target+scheduler_missing_target`
  - `confirmed_by_runtime_target=True`
  - `hits=3`
- audit: `python tools/r004/audit_register_symbols.py --candidate scratch/r004_candidates_review_noltcg_exclusion_2_run1.txt`
- audit result: `candidate_count=0 total_problems=0 verdict=PASS`

## 項目4: 検証ゲート

### 4.1 LTCGなしで EXE が生成されること

PASS。

- heavy build slug: `review_noltcg_exclusion_build_2`
- exit: `exit:0`
- exe: `99,109,376` bytes @ `2026-12-02 03:22:33`
- build log に `/GL` / `/LTCG` なし。

### 4.2 起動・初期化が正常に完了すること

PASS。

- boot probe slug: `review_noltcg_exclusion_2_bootprobe_before_run`
- env: `PS2X_BOOT_PROBE=before-run`
- elapsed: 1秒
- exit: `exit:0`
- phases 確認:
  - `after-initialize`
  - `after-loadelf`
  - `before-run`
  - `stop-at=before-run`
- ELF load:
  - `Registered code region: 100000 - 2fc380`
  - `ELF file loaded successfully. Entry point: 0x100008`

### 4.3 必要な dispatch 候補が供給されること

PASS。

- run1: `review_noltcg_exclusion_2_run1`
- candidate extraction: `0x0011F570` 1件、runtime confirmed、hits=3。
- run2: `review_noltcg_exclusion_2_run2`
- candidate extraction: 同じく `0x0011F570` 1件。
- 候補は review generated 内に未生成だが、runtime candidate として抽出は成立している。apply は行っていない。

### 4.4 terminal blocker と heap 状態が取得できること

PASS。

terminal blocker:

```text
[r004:diag] scheduler-collect-complete reports=1 last_pc=0x11f570
[guest-branch:missing-target] kind=DirectJump op=EE scheduler source=0x11f570 target=0x11f570 pc=0x11f570 ra=0x120220 sp=0x1fefe40 gp=0x304070
```

heap summary:

```text
[r010:heap-callback-summary] heapBase=0x39b100 heapEnd=0x39b100 heapLimit=0x2000000 maxAllocEnd=0x0 callbackFloor=0x1f00000 callbackTop=0x1fdc000 minCallbackTop=0x1fdc000 minGap=0x0 worstGap=0x1fdc000 blocks=1 allocCount=0 allocFailCount=0 guardHits=0 guardSkips=0 guard=off
```

### 4.5 同一条件の再実行で state hash 比較が成立すること

PASS。

- interval 100 の通常 candidate run では boot blocker が早期のため `hashes=0` で比較不能だった。
- interval 2 の boot 直後 vblank=2 で比較可能な hash を取得した。

実行 slug:

- `review_noltcg_exclusion_2_hash2_run1`
- `review_noltcg_exclusion_2_hash2_run2`

state hash:

```text
vblank=2 eeCycle=9830598 heapEnd=0x39b100 ram=0x85a70eae3061380d ctx=0x3a7478dec7f00e42 sched=0x1bafedfb66abc40d
```

比較結果:

```text
run=review_noltcg_exclusion_2_hash2_run1.log hashes=1 vblank_range=2..2
run=review_noltcg_exclusion_2_hash2_run2.log hashes=1 vblank_range=2..2
common_vblanks=1
identical_fields=['ctx', 'eeCycle', 'heapEnd', 'parts_alarm', 'parts_cop0', 'parts_cop1', 'parts_cop2', 'parts_cpu', 'parts_deadline', 'parts_delay', 'parts_gpr128', 'parts_heapend', 'parts_pending', 'parts_ram', 'parts_ready', 'parts_sched', 'parts_vu0', 'ram', 'sched']
verdict=DETERMINISTIC fields_first_diff={}
```

### 4.6 除外による未解決参照・不正な dispatch がないこと

PASS。

- build log に unresolved external の類は出ていない。
- sentinel 到達ログ `[r004:review-exclusion-sentinel] reached` は run1 / run2 / hash2 run1 / hash2 run2 に出現していない。
- 巨大関数参照が sentinel へ到達した証拠はない。
- 初期化直後の blocker は `0x11f570` であり、巨大関数 `FUN_001cc430` 範囲ではない。

## ビルド実績所要時間

Review exclusion build:

- slug: `review_noltcg_exclusion_build_2`
- start: `2026-12-01 22:19:29`
- cycle_start: `2026-12-01 22:19:31`
- idle確認: `2026-12-01 22:20:48`
- Strata 停止完了: `2026-12-01 22:20:59`
- build_exit: `2026-12-02 03:22:37`, `0`
- Strata 復帰完了: `2026-12-02 03:23:46`
- cycle_end: `2026-12-02 03:23:46`
- elapsed: `5時間4分17秒`

コンパイルとリンクは MSBuild log 上連続しており、正確な分離計測は log 末尾の `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` まで一括実績。リンク warning 表示後の最終 exe 更新時刻は `2026-12-02 03:22:33`。

## heavy サイクル実績

- slug: `review_noltcg_exclusion_build_2`
- worker task: `Kilo-Background-Build-Heavy-Worker`
- worker pid: `4892`
- Strata 停止前 config:
  - `config_source=process:strata-watch`
  - `config_name=strata-iq3_xxs-384k.json`
  - `start_task=Strata-ISTA-384K-Start`
  - `max_model_len=393216`
- Strata 停止: `2026-12-01 22:20:59`, `success=True`, `process_running=False`, `port_listening=False`
- Strata 復帰: `2026-12-02 03:23:46`, `status=loaded`, `loaded=True`, `max_model_len=393216`, `expected_max_model_len=393216`, `attempt=1`
- フォールバック (通常 `background_build.ps1`) は使っていない。

## 開発ビルドとLTCGビルドの分離

開発ビルド (非LTCG):

- `scratch/build/PS2Recomp_review_dev_noltcg`
- 用途: Review exclusion / dispatch 候補収集 / runner 検証
- 用途外: FPS 測定、LTCG あり性能比較、最終性能評価

性能測定・最終ビルド (LTCGあり):

- remote: `scratch/build/PS2Recomp_review_remote` on `.114`
- local review remote profile では触っていない。
- remote job `review_ghidra_rebuild_remote_1` は `run.log missing` 時点で link 継続中だったため、local poller の `run.log` 未到達判定は remote job 自体の失敗ではない。
- remote job はその後 `2026-12-01 23:47:26` JST に `state=stopped` へ遷移し、link プロセス・EXE・`run.log` は未生成。stop コマンドは dispatch.log に無く、`.114` の再起動も無く、原因は中継ログに記録されていない。
- この remote LTCG build/link は `.114` 側の FPS 参照系統であり、Review Stage3 の継続判断には紐付けない。参照: `docs/ai/decisions/2026-12-01-remote-review-ltcg-link-stop-status.md`。

以後の Review 系統の調査・検証は開発ビルド `PS2Recomp_review_dev_noltcg` を使う前提とする。
