# relay 自動同期除外の恒久対策: /XD フルパス化（2026-12-16・ユーザー決定）

## 背景

2026-12-16、.114 中継基盤の整備（tasks/2026-12-16-dot114-relay-rebuild-ready.md）中に、`tools\build\vs_main_release_ltcg.ps1`（Release LTCG 判定ラッパー）が .114 同期先へ存在しないことを発見した。原因は `Common_Operations\scripts\background_build_remote.ps1` の `Invoke-Sync` が robocopy `/XD` に**名前指定トークン** `'build', 'output'` を含めており、robocopy の名前指定除外は**任意階層の同名ディレクトリ**に効くため、`tools\build`（ソース/ラッパースクリプト）が同期対象から黙って除外されていた。当日は追記コピーで応急対処したが、**恒久対策しなければ同じ欠落が再発する**ためユーザーが恒久対策を決定（2026-12-16）。「手動コピー＋ハッシュ監視で固定する案」は不採用（再発するため）。

## 影響調査（読み取り・2026-12-16 08:55 JST）

1. **sync ロジックは一箇所のみ**: `Invoke-Sync`（L99-120・/XD 一覧）。Common_Operations scripts／HokutoConvert tools に robocopy `/XD` の重複実装なし → 単一箇所修正で全 relay 投入経路（direct/detached/SyncOnly）をカバー。
2. **同期対象ツリー全体の build/output 名ディレクトリ列挙**（scratch\vendor_unified・vendor\unified・scratch\extracted・scratch\ps2recomp_out_skip・runner_sources・runner_config・tools を再帰走査・大小区別なし）: **該当は `tools\build` の1件のみ**。名前指定除外は (a) 除外すべき生成物を1つもカバーしておらず（本物の生成物 `scratch\build` はフルパス指定で除外済み・かつ同期ターゲット外）、(b) 除外すべきでない `tools\build`（12ファイル・370,850B）のみを誤除外していた。
3. **除外したかった対象（生成物）との separation**: 除外維持＝`scratch\build`（フルパス `$buildExclusion`）・`output`（フルパス `$outputExclusion`・現状不在だが defensive 維持）。誤除外修正対象＝`tools\build` のみ。同期ターゲット外のディレクトリ（scratch\runs・relay_artifacts・detached・logs・build-manifests 等・ルート直下は非再帰のため元から対象外）は無関係。
4. **影響プロファイル**: 正本 profiles.json（96）で `tools\build` を参照するのは **2件のみ** — `unified-release-ltcg-incremental`（L1444/1446）と `unified-release-ltcg-judge-114`（L1489/1490）。両 build-only（S4U）で修正の恩恵（自動同期化）。run 系プロファイルは tools\run 参照で無影響・runOnly は同期自体を実行しない。既存プロファイルの挙動悪化因子なし（他に同名ディレクトリ不在のため、同期対象に増えるのは tools\build のみ）。
5. **同期量見積もり（変更前）**: 新規同期は tools\build のみ ≒ 370KB・初回のみ（以降差分）。/BYTES 比較で既存ファイルはスキップ。

## 選択肢と決定

- **(a) /XD をフルパス限定へ変更（採用・ユーザー決定）**: 意図した生成物（scratch\build・output）だけを除外し、ソース側同名ディレクトリ（tools\build）を巻き込まない。調査2で「同期対象ツリー内の build/output 名ディレクトリは tools\build のみ」と確定済みのため、名前指定トークンの除去は挙動変化を最小化できる。
- **(b) 手動コピー＋ハッシュ監視で固定（不採用・ユーザー判断）**: 恒久対策でなく再発する（今回その一例）。
- 将来の同名ディレクトリ混入への防御: フルパス原則（本決定）＋同期後ハッシュ検証 `tools\build\verify_sync_identity.ps1`（恒久化済み・tools/build 配下）＋sync ログの `Exc Dirs` 行確認。

## 実施内容（2026-12-16 09:00 JST・C1 ゲート一段落後）

- `Common_Operations\scripts\background_build_remote.ps1` `Invoke-Sync`: `/XD` 一覧から名前指定トークン `'build', 'output'` を除去（フルパス `$buildExclusion`/`$outputExclusion` のみ維持）。英語コメントで根拠・列挙結果・原則（/XD フルパス指定が原則・名前指定は使わない）を記載。バックアップ: `scripts\background_build_remote.ps1.bak-20261216-xd-fullpath`（repo 未追跡・既存 .bak 慣習準拠）。
- parse チェック: PARSE OK。
- 自動テストカバレッジ: Common_Operations tests に background_build_remote.ps1 のカバレッジなし（bin/ pytest 規則は scripts/ 変更に適用外）→ 機能検証（SyncOnly 実測＋selftest）で代替。

## 検証結果（2026-12-16 09:00-09:02 JST 実測）

1. **SyncOnly 同期実測**（`-Slug synconly_verify_1 -Profile selftest -SyncOnly`・background_process monitor）: 全ターゲットの `Exc Dirs` がフルパス2本のみになったことを確認（名前指定トークン消滅）。**tools ターゲット: Copied 7ファイル/340,643B（~333KB・見積り ~370KB 内）**・他ターゲットは Copied=0（差分なし・08:44 selftest 同期済）→ robocopy_exit=3（失敗≥8 なし）・sync_elapsed 0秒。**同期量は許容範囲**。
2. **tools\build の到达**: .114 側 `tools\build` に全10ソースファイル到达（vs_main_release_ltcg.ps1／vs_main_release_ltcg_incremental.ps1／source_manifest.py／check_run_exe.py／check_relay_profiles.py／compare_manifests.py／ps2_build.ps1／verified_release_exes.json／profiles\relay-profiles.json／verify_sync_identity.ps1）＋__pycache__ .pyc 2件（無害な付随物）。
3. **同一性検証**: `tools\build\verify_sync_identity.ps1` → **sync_identity=ALL_MATCH**（主要ソース6点＋tools\build 5点の SHA256 両側一致・C1 probe マーカー両側存在）。
4. **生成物が同期されないこと**: `\\192.168.2.114\Build\HokutoConvert\scratch\build\PS2Recomp_unified_release_ltcg` → **不在（False）**（.104 判定ツリーは同期されない）。**.114 側既存 remote build ツリーは不変**: `PS2Recomp_unified_ltcg_incr\CMakeCache.txt` → True（非 MIR のため .114 自建ツリーを消さない）。
5. **selftest 再実行**（`relay114_selftest_2`・background_process monitor）: 同期（差分0・tools 含め全スキップ）→ precheck PASS → job accepted → gate 通過 → `build exit: 0` → `remote_state=done`（buildExit=0/runExit=0/exit=0）→ 成果物帰送 `scratch\relay_artifacts\relay114_selftest_2\selftest.exe`（10,240B）。**中継経路疎通確認（恒久対策後）**。

## 残るリスク

1. **将来の同名ディレクトリ混入**: 同期対象ツリー内に build/output 名ディレクトリが新設されると（生成物でなくとも）同期される。防御はフルパス原則＋verify_sync_identity.ps1＋sync ログの Exc Dirs 確認（検出は可能・自動遮断はしない）。
2. **__pycache__ .pyc の同期**: tools\build\__pycache__ も一緒に同期される（無害・容量小）。問題化したらフルパス除外で対応可能（現時点で不要）。
3. **自動テスト不在**: background_build_remote.ps1 は機能検証（SyncOnly＋selftest）のみのカバレッジ。
4. **非 MIR 同期の extras**: .114 側に残る旧同期ファイルは自動削除されない（root ターゲット exit=2 extras は既存現象・無害）。整理が必要なら対象一覧を提示してユーザー承認（規則維持）。
5. **tools\build\profiles\relay-profiles.json の .114 配置**: 正本コピーが .114 にも同期される（relay live は `C:\Build\relay\profiles.json` が正・競合なし。check_relay_profiles.py は .104 側から実行する前提）。

## 関連

- tasks/2026-12-16-dot114-relay-rebuild-ready.md（発見経緯・応急対処）
- tasks/2026-12-16-relay-sync-exclusion-fix.md（本対策の task file・検証記録）
- reference/dot114-relay-build-usage.md §2（除外書き方の原則・同期同一性確認手段）
- tools/build/verify_sync_identity.ps1（同期後ハッシュ検証・恒久）
