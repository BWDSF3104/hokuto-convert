# relay 自動同期除外の恒久対策（/XD フルパス化・tools\build 欠落ギャップ）

**Status**: 完了
**Date**: 2026-12-16
**Next Action**: なし（実装＋検証＋記録完了・2026-12-16 09:02 JST。残るは報告のみ）

## 意図 / 背景

ユーザー決定 2026-12-16: 自動同期の `/XD build output`（名前指定・任意階層で効く）により `tools\build`（判定ラッパー等のソース/スクリプト）が .114 へ同期されず欠落していた問題（2026-12-16 に `vs_main_release_ltcg.ps1` 欠落として発見・当日は追記コピーで応急対処）の**恒久対策**を実施する。「手動コピー＋ハッシュ監視で固定する案」は不採用（再発するため）。影響を調査したうえで恒久対策まで実施し、検証・記録・commit/push（ソース含む）まで完了させることがgoal。優先順位: **現在の C1 決定論ゲート＋性能A/B（c1_gate_1）を最優先**とし、一段落してから実装・検証する（ゲート実行を中断しない）。削除は不要（対象一覧の承認待ち項目なし・それ以外は自己判断で進行可とユーザー明示）。

## 調査結果 / 変更内容

### 影響調査（読み取り・2026-12-16 08:55 JST 完了）

1. **sync ロジックは一箇所のみ**: `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1` の `Invoke-Sync`（L99-120・`/XD` 一覧 L109-113）。Common_Operations scripts／HokutoConvert tools 内の robocopy `/XD` 重複実装なし（grep 確認）。全 relay 投入経路（direct・detached・SyncOnly）がここを通る → **単一箇所修正で全経路をカバー**。
2. **名前指定除外が実際にキャッチしているディレクトリ**: 同期対象ツリー全体（scratch\vendor_unified・vendor\unified・scratch\extracted・scratch\ps2recomp_out_skip・runner_sources・runner_config・tools・ルート非再帰）を再帰列挙（build/output 名・大小区別なし）した結果、**該当は `tools\build` の1件のみ**。つまり名前指定除外は現在 (a) 除外すべき生成物を一切カバーしておらず（本物の生成物 `scratch\build` はフルパス指定で既に除外・かつ同期ターゲット自体ではない）、(b) 除外すべきでない `tools\build`（ソース/スクリプト）のみを誤除外していた。
3. **除外したかった本来の対象（生成物）との separation**:
   - 除外対象（生成物・正しい）: `scratch\build`（.104 側ビルドツリー・大容量・フルパス指定 `$buildExclusion` で除外済み）・`output`（`$outputExclusion` フルパス・現状不在でも Defensive に維持）。
   - 除外してはいけない対象（ソース/スクリプト・誤除外されていた）: `tools\build`（12 ファイル・370,850 B: vs_main_release_ltcg.ps1／vs_main_release_ltcg_incremental.ps1／source_manifest.py／check_run_exe.py／check_relay_profiles.py／compare_manifests.py／ps2_build.ps1／verified_release_exes.json／profiles\relay-profiles.json／__pycache__）。
   - 同期ターゲット外のため元から同期されないもの（名前指定除外とは無関係）: scratch\runs・scratch\relay_artifacts・scratch\detached・logs・synclogs・docs・build-manifests 他ルート直下ディレクトリ（ルートターゲットは非再帰のため直下ディレクトリは同期対象外）。
4. **影響プロファイル（tools\build を参照する relay プロファイル）**: 正本 profiles.json（96）で `tools\build` 参照は **2件のみ** — `unified-release-ltcg-incremental`（L1444/1446・vs_main_release_ltcg_incremental.ps1）と `unified-release-ltcg-judge-114`（L1489/1490・vs_main_release_ltcg.ps1・2026-12-16 追加）。両者とも build-only（S4U）で、修正により**自動同期されるため恩恵**（手動配置依存が解消）。run 系プロファイルは tools\run 参照（除外影響なし）・runOnly は同期自体を実行しない。既存プロファイルの挙動悪化因子なし（tools\build 以外の build/output 名ディレクトリ不在のため、修正で同期対象が増えるのは tools\build のみ）。
5. **同期量見積もり**: 修正後に新規同期されるのは tools\build のみ ≒ **370KB（12 ファイル・初回のみ・以降は差分）**。許容範囲（SMB・/LABELS 比較は /BYTES・既存ファイルはスキップ）。

### 恒久対策の設計（実装は C1 ゲート一段落後・未実施）

- **変更点**: `background_build_remote.ps1` `Invoke-Sync` の `/XD` 一覧から**名前指定トークン `'build', 'output'` を除去**し、フルパス指定（`$buildExclusion` = `scratch\build`・`$outputExclusion` = `output`）のみにする。コメント（英語・ソース規約）で根拠・一覧化結果・再発防止原則（**/XD はフルパス指定が原則。名前指定は任意階層の同名ディレクトリを除外する**）を記載。
- **根拠**: 調査2の列挙で同期対象ツリー内の build/output 名ディレクトリは tools\build のみと確定 → 名前指定トークンを除去しても「除外したかった生成物」の除外はフルパス指定で維持され、ソース側同名ディレクトリを巻き込まない。将来の同名ディレクトリ混入は「フルパス原則＋sync 後の verify_sync_identity.ps1 ハッシュ検証」で検出する（恒久の検出手段として維持）。
- **影響の見積もり（変更前・調査4/5）**: 全 relay ジョブの同期動作変化は「tools\build が同期対象に追加される」のみ（初回 +370KB・以降差分）。既存プロファイルの buildDir/runCommand は不変。run-only ジョブは同期しないため無影響。
- **検証計画（変更後）**: (1) parse チェック。(2) `-SyncOnly` 同期実測（background_build 経由・turn 保持しない）→ logs で tools ターゲットの copy 数/bytes を確認。(3) `tools\build\verify_sync_identity.ps1` → ALL_MATCH（ラッパー5点含む）。(4) `\\192.168.2.114\Build\HokutoConvert\scratch\build\PS2Recomp_unified_release_ltcg` 不在確認（.104 生成物が同期されないこと。※ .114 側既存の remote build ツリーは robocopy 非 MIR のため不変）。(5) selftest 再実行で中継経路疎通。(6) 同期量が概算（〜0.4MB）内かログで確認。
- **記録計画**: 除外書き方の原則を `docs/ai/reference/dot114-relay-build-usage.md` §2 に反映（手動コピールール記述を恒久対策へ更新）＋decision 記録（2026-12-16・背景/選択肢/根拠/検証）＋backlog の判断待ち項目を**解消として削除**（完了時点でバックログから消す規則）＋task_manager 経由で current-task 更新＋commit/push（Common_Operations: scripts 変更・HokutoConvert: docs/task・両 repo・ソース含む）。
- **自動テストカバレッジ**: Common_Operations tests に background_build_remote.ps1 のカバレッジなし（test_*.py は task_manager/archive_memory_bank 等・smoke は bin/ 確認スクリプト）。検証は parse＋機能検証（SyncOnly・selftest）で代替（AGENTS.md の bin/ pytest 規則は scripts/ 変更には適用外だが、無カバレッジであることは報告に明記）。

## Verification

実装: 2026-12-16 09:00 JST（C1 ゲート一段落後・c1_gate_1 完了通知受領＋解析済み）。`background_build_remote.ps1` `Invoke-Sync` の `/XD` から名前指定トークン `'build', 'output'` を除去（フルパス `$buildExclusion`/`$outputExclusion` のみ）＋英語コメント（根拠・原則）。バックアップ `scripts\background_build_remote.ps1.bak-20261216-xd-fullpath`（未追跡・慣習準拠）。parse チェック PARSE OK。

1. **SyncOnly 同期実測**（synconly_verify_1・monitor）: 全ターゲット `Exc Dirs` がフルパス2本のみ（名前指定消滅を確認）。tools ターゲット **Copied 7ファイル/340,643B（見積り ~370KB 内）**・他ターゲット Copied=0（差分なし）→ robocopy_exit=3（失敗なし）・sync 0秒。**同期量許容範囲**。
2. **tools\build 到达**: .114 側全10ソースファイル到达（判定ラッパー2本・manifest/gate 3本・check_relay_profiles.py・compare_manifests.py・ps2_build.ps1・verified_release_exes.json・profiles\relay-profiles.json・verify_sync_identity.ps1）＋.pyc 2件（無害）。
3. **同一性**: `tools\build\verify_sync_identity.ps1` → **ALL_MATCH**（11/11 SHA256 両側一致＋C1 probe マーカー両側）。
4. **生成物非同期**: `\\192.168.2.114\...\scratch\build\PS2Recomp_unified_release_ltcg` 不在（False）。**.114 側既存 remote build ツリー不変**（PS2Recomp_unified_ltcg_incr\CMakeCache.txt True・非 MIR）。
5. **selftest 再実行**（relay114_selftest_2・monitor）: 同期差分0 → precheck PASS → accepted → gate 通過 → **build exit 0・state=done（buildExit=0/runExit=0/exit=0）** → 成果物帰送 selftest.exe 10,240B。**中継経路疎通確認（対策後）**。

記録: decisions/2026-12-16-relay-sync-exclusion-fullpath.md（背景・影響調査・選択肢・検証・残るリスク）／reference/dot114-relay-build-usage.md §2（除外書き方原則・手動コピールール撤廃）／backlog 判断待ち項目削除（解消）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
