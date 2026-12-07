# 正典ランナー方針（`unified_line_run.ps1`）と `main_run_*.ps1` 代替対応表

状態: 恒久 rule（ユーザー指示 2026-12-07・task 2026-12-05-main-wall-sema-pump-scheduler-diag §2/§3 で確定）。
正典スクリプト: `tools/analysis/r004/unified_line_run.ps1`（統合ツリー runner の唯一の run エントリ）。

## 方針（恒久）

1. **今後の全 run は `tools/analysis/r004/unified_line_run.ps1` を通す。** run ごとのスクリプトは作らない。
2. **新しい条件が必要な場合は正典へスイッチを追加する。** 個別スクリプトで逃げない。
3. **A/B 比較は正典を2回呼ぶ**（スイッチの ON/OFF）。run 単位の一発スクリプトは作らない。
   - 歴史的な one-off A/B ハーネス（`docs/ai/tmp/sema_diag_ab.ps1` 等）は完了済みのため再実行しない。docs/ai/tmp は使い捨て領域であり、正典の入口にしない。
4. **対話 run は正典の `-Interactive` に統合済み**（2026-12-07）。`docs/ai/tmp/launch_local_hid_interactive.ps1` は入口ではない（歴史的参照のみ。削除は別途判断）。
   - 統合内容: 目標 vblank なし・stall ネットなし・停止されるまで実行（window close / `[run] exiting loop`・終端 dump は従来どおり出力）・`PS2X_PAD_READ_DIAG=1`（対話 run の目的がパッド入力証拠のため・cap 128 行）・`-Line main` 必須（input 線とは合成シナリオが矛盾するため throw）。
5. **ビルド用（`ninja_*.ps1`）と `docs/ai/tmp` の使い捨て probe は runner ではない** — 本方針の対象外（別扱い）。
6. 既存の `main_run_*.ps1` は**削除しない**（削除は別途判断）。下表の正典代替形から実行する。

## `main_run_*.ps1` 正典代替対応表（2026-12-07 棚卸し・7件）

正典側: `-Line main` 共通 env（GPU authoritative・`PS2X_GUEST_HEAP_GUARD=0`・`PS2X_SCHED_DETERMINISTIC=1`・GS DLL/resources/cache/scale/vsync・`PS2X_R013_DUMP_DIR`）は全 script で同一。下表は**差分**のみ記載する。runtime knob は統合ツリーで生きていることを grep で確認済み（`PS2X_R004_DIAG_STOP` main.cpp:285 / `PS2X_JUMPIN_DISCOVER` ps2_log.h:188 / `PS2X_R013_MINIMAL_PRESENT` ps2_runtime.cpp:622 / `PS2X_MAIN_PRIORITY_DIAG` EeScheduler.cpp:64 / `PS2X_MAIN_SEMA_DIAG` Sync.cpp:28・RPC.cpp:145）。

| script | 目的（固有 env） | 正典代替 | 差分・注記 |
|---|---|---|---|
| `main_run_baseline.ps1` | 診断フル baseline: CALLBACK_STACK + **R004_DIAG_STOP** + STATE_HASH + READBACK。`ninja -Mode run` で build+run 連動 | `-Line main -Diag -ReadbackDiag -DiagStop`（build は `ninja_main_dev_noltcg.ps1 -Mode build` を別途） | 正典は stall ネット既定あり（baseline はなし）— stall 時 dump になる无害差分。DIAG_STOP は count=1 形式（正典スイッチは '1' 設定） |
| `main_run_capture.ps1` | DIAG_STOP なしの stall dump 採取（0x1fb510 spin 止点）: STALL 20×120 + READBACK | `-Line main -Diag -ReadbackDiag -DumpDir <dir>` | HEAP_GUARD/SCHED_DET なし（正典 base はより厳格）。exe パスが旧ツリー（`PS2Recomp_main_dev_noltcg_ninja`・旧）→ 正典は unified build dir |
| `main_run_capture_fullenv.ps1` | DIAG_STOP なしの fullenv 採取（env ゲート軸検証・-Line main の由来） | `-Line main -Diag -ReadbackDiag -DumpDir <dir>` | 正典は TARGET_VBLANK 既定 1000000 cap あり（fullenv は cap なし）。 exe パス旧ツリー |
| `main_run_fastforward.ps1` | fast-forward: TARGET_VBLANK + **R013_MINIMAL_PRESENT** + **R004_DIAG_STOP** + STATE_HASH + READBACK。build+run 連動 | `-Line main -Diag -ReadbackDiag -TargetVblank <N> -MinimalPresent -DiagStop` | MINIMAL_PRESENT は存在ベース（skip host frame copy/upload・GS パイプラインは継続）。build は別途 |
| `main_run_jumpin_discover_fullenv.ps1` | jump-in 発見専用 fullenv: **JUMPIN_DISCOVER** + MAX_VBLANK(100000) + MAX_SKIPS(10000) + STATE_HASH + STALL + READBACK | `-Line main -Diag -ReadbackDiag -DumpDir <dir> -JumpinDiscover [-JumpinMaxVblank <N> -JumpinMaxSkips <N>]` | 発見専用（測定・state 到達点比較には使わない — 従来どおり）。exe パス旧ツリー |
| `main_run_lowlog_wall.ps1` | low-log wall 観察: STALL **60×300**（正典既定 20×120 と異なる）+ 旧診断 env の明示 remove | `-Line main -Diag -ReadbackDiag -DumpDir <dir> -StallSamples 60 -StallSampleTicks 300` | env remove は継承防御（正典は当該 env を設定しない・新規プロセスでは未設定）。exe パス旧ツリー |
| `main_run_sema_wait_diag.ps1` | 0x28a1b4 sema wait 診断: **MAIN_PRIORITY_DIAG**(FROM 10000/MAX 400) + **MAIN_SEMA_DIAG**(FROM 10000/MAX 3000) + STATE_HASH + STALL + READBACK | `-Line main -Diag -ReadbackDiag -DumpDir <dir> -MainPriorityDiag -MainSemaDiag` | 脚本の `PS2X_MAIN_SEMA_DIAG_MAX=3000` は**現行 runtime が読まない dead knob**（現行は SIGNAL_MAX/OTHER_MAX/SUMMARY_EVERY/MAX_SUMMARIES・既定値適用）。wall 調査は sema-deadlock trigger capture（§15）が実質 supersede。exe パス旧ツリー |

**結果: 7件すべて正典引数で代替可能**（新スイッチ: `-DiagStop` / `-MinimalPresent` / `-JumpinDiscover`(+2 param) / `-MainPriorityDiag` / `-MainSemaDiag` / `-StallSamples` / `-StallSampleTicks`・新引数: `-RunName` / `-LogFile` / `-CacheDir` / `-Interactive`）。ファイルは削除しない。

### 注: `*_build_run.ps1` は本表の対象外

`main_body2_verify_build_run.ps1` / `main_wall_progress_long_build_run.ps1` / `main_wall_diag_build_run.ps1` は build+run の組み合わせ（run 部は `main_run_capture_fullenv.ps1` 経由）。build 部は `ninja_*.ps1` として別扱い（方針5）。run 部の代替は上表の `main_run_capture_fullenv.ps1` 行に従う。

## run 同一性引数（2026-12-07 追加・§3）

- `-RunName <name>`: `scratch/<name>`（dump）・`scratch/<name>_run.log`（ログ）・`scratch/pcsx2gs_cache_<name>`（GS キャッシュ）を run 専用に派生。明示 `-DumpDir` / `-LogFile` / `-CacheDir` が派生値より優先。未指定時は従来既定（line 別 dump 既定・共有キャッシュ `scratch\pcsx2gs_cache`・ログなし＝stdout）。
- `-LogFile <path>`: スクリプト自身の stdout と runner の stdout/stderr を当該ファイルへ振り分け（overwrite・run ごとに新規）。並行 run の出力混在を防ぐ。コンソールには `log -> <path>` を1行出す。
- `-CacheDir <path>`: GS キャッシュディレクトリ指定（既定 `scratch\pcsx2gs_cache`）。A/B でキャッシュ同条件にするときは明示指定で共有にする。
- `-Interactive`: 上記方針4。

## 検証記録

- `-DryRun`（2026-12-07・exe 不要部分）: 既定（dump=`scratch/r055_unified_main_wall_1`・target=1000000・cache=共有・log=stdout）/ `-RunName sema_trig_on`（dump/cache/log 派生）/ `-RunName foo -DumpDir/-CacheDir` 明示上書き（派生より優先・log のみ RunName 派生）/ `-Interactive`（target=(none)・optins=[SemaDiag,Interactive]）— すべて期待どおり。`-Interactive -Line input` は throw（exit=1）。
- `-RunName` 別 dump/ログ/キャッシュの分離実 run 検証は `sema_trigger_fix_build` 完了後に行う（結果は task §15 / 対応表へ追記）。