# Build 時間記録（実測値整理）

目的: 過去 build 時間の実測値を条件（host / generator / parallel / source 構成 / cache 状態）付きで整理する。**条件の違う数値を単純比較しない**（ユーザー指示 2026-12-14 訂正）。新規に測るものは current unified source における **Release LTCG incremental（runtime 側 1ファイル変更）** のみ — 通常の修正 build に相乗りできる場合は相乗り、できない場合のみ B13 完了後に単発測定。full build の測定目的反復はしない。

## full build 実績

| ID | job | 日付 | host | generator / 構成 | parallel | source / ツリー | cache 状態 | elapsed | 備考 |
|---|---|---|---|---|---|---|---|---|---|
| B1 | review_noltcg_exclusion_build_2 | 2026-12-01→02 | .104 | VS / exclusion（**非LTCG**） | MSBuild 直列（cl プロセス1個） | review ツリー（巨大関数除外） | full | **5時間4分17秒** | 生成 ~7,000 ファイル直列。巨大単一 TU（62,574,371 B / 1,616,652 行）は約6時間回しても .obj 0 bytes → exclusion/Ninja 分離の動機（tasks/archive/2026-12-01-review-noltcg-exclusion.md・2026-12-02-ninja-build-line.md:32） |
| B2 | review_combined_grouped_ninja_build_4 | 2026-12-02 | .104 | Ninja / dev（LTO OFF）unity batch32 | 8 | review grouped（prototype header 変更） | incremental（part 17本 + head + unity_0 再コンパイル） | **56分23秒** | 単一 cl ピーク 25,279 MB・同時 cl 8。対照: build_2 = 13分52秒（link のみ）（tasks/archive/2026-12-02-drivereview-stage3-split-compare.md:145-146） |
| B3 | review_combined_grouped_ninja_build_8 | 2026-12-02 | .104 | Ninja / dev batch32 | 8 | review grouped（再生成 prototype +2,986） | incremental（generated 18本 + unity 全再コンパイル） | **58分11秒** | ⚠ **帰属矛盾**: tasks/2026-12-02-review-closeout-mainline-capture.md:107 は B2/B3 を「VS full build_4/build_8」と記載するが、一次記録（B2 出所・KI-20261202-20:17「同じ tree・同じ batch 32 のローカル ninja（build_8・58分11秒・exit 0）」）は **Ninja 系統**。未解決（元ログ非保持）。ユーザー訂正メッセージの「VS系」引用はここ由来 — 整理は一次記録準拠 + 矛盾注記 |
| B4 | main ninja full build | 2026-12-03 | .104 | Ninja / dev（LTO OFF） | wrapper 既定 8 | main ツリー（統合前） | full（143 unity ステップ・link 込み） | **30分55秒** | main 系統初 full 実測（tasks/2026-12-02-review-closeout-mainline-capture.md:107） |
| B5 | ggpo_clean_1 build | 2026-12-11 | .104 | Ninja / Custom LTO OFF | 8 | unified ツリー（GGPO 段階） | full（初回 configure+build） | **39分35秒** | exe 58,885,632 B @05:00:00・SDL2 FetchContent は configure 時 DL（tasks/2026-12-09-ggpo-online-stage.md:199） |
| B6 | ggpo_release_build | 2026-12-10 | .104 | Ninja / **Release+LTO ON**（EnableFastReleaseMode: /GL /LTCG /arch:AVX2 /fp:fast + IPO） | 8 | unified ツリー | full（fresh・ヘビー経路=Strata 停止） | **~62分02秒**（11:11:23 build 開始 → 12:13:25 exit 0・cycle_end 12:14:16） | 初 local Release+LTO。⚠ exe mtime 2026-12-11 14:09（job 終了後）= 現行 exe ファイルの素性が曖昧（job log は 12-10 12:14 で終端・scratch/ggpo_release_build.log） |
| B7 | fps_remote_gate_debug_ui_off_1 | 2026-12-02 | .114 | VS / fps profile（batch16 既定） | 4 | fps ツリー | full（新 buildDir） | **build 35分06秒**（+configure 4分10秒 +run 8分31秒） | .114 VS LTCG 系統の参照値（KI-20261202-20:19） |
| B8 | .114 LTCG full（経験則） | — | .114 | VS 2022 Release LTCG | 4 | unified | full | **~35-36分** | rules/pre-remote-build-local-verification.md「~36 分」+ reference/gs-queue-backpressure-fix-design.md「~35min LTCG」— 経験則（単一 job 実測ではない） |
| B9 | r089_build_hardening | 2026-12-08 | .114 | VS Release LTCG | — | unified（EeScheduler.h ヘッダー変更） | incremental（ヘッダー → LTCG 大型 TU 再コンパイル） | **32分+**（確認時点 building・完了値未記録） | ~28分無音 = LTCG 大型 TU の silent compile。ヘッダー変更は通常 incremental より重い（tasks/2026-12-05-main-wall-sema-pump-scheduler-diag.md:878） |
| B10 | i91_114_build | 2026-12-14 | .114 | VS 2022 Release LTCG（unified-buildonly） | 4 | unified（watchdog 等同步） | 大型 incremental（**158 cpp compile 行**: imgui 群・part_012-016・game_overrides_hokuto 等）+ LTCG link | **40分16秒**（09:58:58 → 10:39:14） | **.114 製 Release LTCG exe（0CDFD063…）の build 時間**。clean full ではない（\\192.168.2.114\Build\jobs\i91_114_build\） |
| B11 | review LTCG link（旧） | 2026-12-01 | .114 | VS full LTCG | — | review ツリー（巨大関数） | link | **数時間級** | 巨大関数の LTCG link。非 LTCG 分離（dev 系統）の動機（tasks/archive/2026-12-01-review-noltcg-exclusion.md:21） |
| B12 | stall_par build | 2026-12-05 | .114 | per-job full LTCG | — | unified | per-job full | **30〜60分（見込）** | 推測値・実測ではない（tasks/2026-12-05-main-wall-sema-pump-scheduler-diag.md:473） |
| B13 | main_release_ltcg_build | 2026-12-14 | .104 | VS 2022 Release LTCG（= B8 recipe・tools/build/vs_main_release_ltcg.ps1・新 build dir PS2Recomp_unified_release_ltcg） | 4 | unified f7eba67 | full（fresh） | **1時間4分28秒**（12:0x 投入 → 13:06:16 exit 0・Strata 稼働） | **成果物 build（測定目的ではない）** — ユーザー訂正（2026-12-14）: 測定目的の full build 反復禁止。**完了済**: manifest flagcheck PASS（class=release_ltcg・ltcg_mode=full・8210a7f4ae81ed50・exe 59,958,272 B sha256 b94550ed…） |

## dev_noltcg incremental 実績（Release LTCG incremental の参照下地）

- jump-in 単点 incremental（ninja dev・unity batch32）: **1分08秒〜1分33秒**（reference/r004-jump-in-gap-loop.md 候補表: 1分11秒・1分8秒・1分9秒・1分14秒 / return stub batch 16件 = 1分23秒（単点と同程度）・diag116（review batch 大量）= 15分18秒 / diag117 = 1分28秒・diag118 = 1分30秒・diag126 = 1分33秒）
- no-op incremental: `fps_remote_gate_full_diag_1` build 5秒（.114・KI-20261202-20:19）・`ninja: no work to do`（main_capture_fullenv_18_build2）
- link のみ incremental（review・非LTCG）: build_2 = 13分52秒（B2 対照）

## 比較制約（単純比較禁止の入念条件）

1. **source ツリー差**: review（巨大関数/grouped）vs main vs unified — 生成規模・TU 構成が異なる → B1-B3/B11 は B4-B6/B13 と直接比較不能。
2. **generator/並列構造差**: VS 直列 MSBuild（B1: cl プロセス1個・5時間）vs Ninja ファイル単位並列（B2-B6）vs .114 VS 並列（B7-B10）。直列化の構造差は ninja-build-line.md:32 に記録済み。
3. **LTCG 有無**: 条件がほぼ同一な full build 比較が可能な組は **B5（ninja dev full 39分35秒）vs B6（ninja Release+LTO full ~62分02秒）のみ**（同 host .104・同 generator・parallel 8・both fresh・unified ツリー・logging OFF・Strata 停止/稼働の差は contention 条件として記録）→ Ninja 系統での Release+LTO 費用は **~1.57x（+22分27秒）**。VS 系統は B8 経験則 ~35-36分（.114 full）vs **B13 実測 1時間4分28秒（.104・Strata 稼働・= B8 recipe）** — ~1.8x の差は host/contended 条件（制約5）と整合。
4. **cache 状態差**: full（fresh）vs incremental（単点 1 TU / ヘッダー→大型 TU / generated 再生成の範囲差）— B2/B3/B9/B10 は incremental で full と比較不能。
5. **host 差**: .104（i7-8700K 6C/12T・64GB・Strata 稼働/停止が job で異なる）vs .114 — B6（Strata 停止）と B13（Strata 稼働）は contention 条件が異なる。
6. **帰属矛盾**: B2/B3（56分23秒/58分11秒）= review-closeout は「VS full build」、一次記録は「Ninja」（B3 ⚠ 参照）。未解決として両記載を並記。

## 新規測定（2026-12-14 ユーザー訂正: 限定）

- **current unified source の Release LTCG incremental（runtime 側1ファイル変更）** のみ新規測定。通常の修正 build に相乗りできる場合は相乗り（測定専用 build しない）。相乗り機会がない場合のみ B13 完了後に単発: `docs/ai/tmp/measure_build_incr.ps1`（runtime 1ファイル touch → phaseA = ps2_runtime ターゲット（compile+lib link）/ phaseB = ps2EntryRunner ターゲット（LTCG link）分離計時・host/generator/build_type/parallel 記録・touch は mtime のみで content 不変=git clean 維持）。
- **full build の測定目的反復はしない**（訂正 2026-12-14）。B13 は成果物 build（測定目的ではない）・elapsed は随時記録。dev full の再測定は実施しない（B4/B5 実績を参照値として使用）。

## Release LTCG incremental 実績（unified_incr_ltcg_build・.114・2026-12-14）

| 区分 | host | 条件 | elapsed | 備考 |
|---|---|---|---|---|
| **初回**（fresh buildDir・full compile 177,676 functions + /LTCG:INCREMENTAL link） | .114 | profile `unified-release-ltcg-incremental`・parallel 4・vendor f7eba674 clean（投入時 sync で .104 正典と git state 一致） | **2398.7s（約39分59秒）**（configure+patch ~2.5分 別途・job 合計 42分31秒） | exe 59,237,888 B・manifest `3d99e47a9a45137e`（flagcheck PASS・class=release_ltcg_incremental）・iobj 366,405,261 B build dir 内保持。reference: B10（.114 大型 incremental + LTCG link）40分16秒・B8 経験則 ~35-36分 → **初回は .114 full と同レンジ（iLTCG の便益は以降の build に出る）** |
| 変更なし再 build | .114 | 未測 | — | `docs/ai/tmp/measure_build_incr.ps1`（相乗り優先） |
| 1ファイル相乗り（runtime 1ファイル変更） | .114 | 未測 | — | 同上 |

- **.114 時間は .104 の代替にしない**（ユーザー rule）。同等性確定後に .104 側で incremental build時間と速度の最小確認のみ。
- source 同一性: generated `2ec1896f…`（17）/ third_party `8152fcb5…`（383）/ ELF `322544c8…` は .104 正典と一致 → B13/b114 exe との相違は **linker LTCG mode と host のみ**（exe_linker_flags: `/LTCG:INCREMENTAL` vs `/LTCG`）。
- 同等性判定（**2026-12-14 実測済・tasks 追加37/38**）: 挙動ゲート **不 PASS** — incremental exe は parts_savevucode/parts_save が run 毎揺れ（137/137 サンプル・incremental 固有）・通常 exe は 3 run 決定論・コア28フィールド一致 → savevucode は判定field使用不可。**ユーザー保留（2026-12-14 17:13 JST）: incremental 既定化せず・正典 = full /LTCG**（機構調査・速度 run・GGPO 8000 は保留・再開条件は追加37 ユーザー決定節参照）。速度 run は未実施。

## /LTCG:INCREMENTAL（調査完了 → 同等性 task で判定保留）

- **可用性**: VS2022 対応。`/LTCG:INCREMENTAL` = 編集影響ファイルのみ再最適化（MS Learn: link 時間大幅低減）。`.iobj` 中間ファイル使用（`/LTCGOUT` で路径指定）。`/INCREMENTAL`（incremental link）とは別物。`/LTCG` は `/INCREMENTAL` と非互換。
- **同等性**: MS C++ Team Blog（2014・iLTCG 導入）: 非影響関数は前回コンパイル成果からコードを直接コピー → **binary は full /LTCG と byte 同一でない**・"minimal impact on quality of generated code (<0.5% CQ loss)"。throughput: trivial edit で ~4x・c2.dll 実 checkin 平均 ~3.6x。
- **判定（ユーザールール: 同等性が確認できない場合は既定にしない）**: 厳密同等性（速度/挙動が full /LTCG と一致）はドキュメントでは確認できない（MS 自身の <0.5% CQ loss 記載 + 非同一 codegen）。**supersede（2026-12-14 ユーザー指示）**: 同等性検証 task アクティブ（decisions/2026-12-14-ltcg-incremental-equivalence.md・tasks 追加30/32）— 初回 build 実測済（前節）・判定は同等性 runs（.114 同一 host・`805015a5` vs `0CDFD063`・挙動 state hash/速度/GGPO 8000）後。**PASS 前正典 = full /LTCG（incremental を速度判定/GGPO 判定の既定にしない）・PASS 後は日常 Release/GGPO 確認の既定を incremental へ切り替えてよい・通常 /LTCG は節目の最終確認用**。
- 出典（2026-12-14 確認）: learn.microsoft.com/cpp/build/reference/ltcg-link-time-code-generation・devblogs.microsoft.com/cppblog/speeding-up-the-incremental-developer-build-scenario・devblogs.microsoft.com/cppblog/visual-studio-2017-throughput-improvements-and-advice・learn.microsoft.com/cpp/build/reference/ltcgout