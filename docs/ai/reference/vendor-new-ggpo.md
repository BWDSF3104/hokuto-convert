# 新GGPO版（vendor/new-ggpo）— 位置づけ・正典との関係・運用規則・third_party 復元手順

更新: 2026-12-18（取込時点 = 作業ツリー nested repo HEAD `b446f36` 状態・ユーザー決定「generated 含め・third_party 除外」）

## 位置づけ（3ツリー）

| ツリー | パス | git | 役割 |
|---|---|---|---|
| 正典スナップショット | `vendor/unified/PS2Recomp` | main repo 追跡（345 ファイル） | **凍結済み pre-semantic スナップショット**。最終同期 `b941d5d`（2026-12-16・#2a iopRam clear / INPUT_TRACE 計装 / C1 adoption 世代まで・semantic 導入前・`semantic_state.cpp` 不在）。着地は `6be68ff`（2026-12-07）。**同期はユーザー決定 2026-12-18 で見送り**（タイミング別途判断）。生成物・third_party は repo 非同梱（disk 上の untracked 実体は 6be68ff  era・stale 可能性大）。 |
| **新GGPO版** | **`vendor/new-ggpo/PS2Recomp`** | **main repo 追跡（372 ファイル・120.83 MB）** | **現行作業ソースのスナップショット**（2026-12-18 に作業ツリー `b446f36` 状態から取込）。semantic state ホストモジュール＋既定化＋flush 修正＋local play＋ stall 対策＋GGPO online 系の全改変を含む。生成物 C++17（17 part）・register/ps2_recompiled_functions・生成ヘッダ・hand-written runner ソース・ps2xStudio Font アセットを同梱。 |
| build/edit 作業ツリー | `scratch/vendor_unified/PS2Recomp` | 別 nested repo（branch `main`・HEAD `b446f36`・**push 禁止**・remote = 上流 `ran-j/PS2Recomp`） | runner ビルド＋編集元。third_party（383 ファイル）と build 状態を含む。 |

- **同期方向**: scratch（編集元）→ **vendor/new-ggpo**（新管理スナップショット）をマイルストーン時。`vendor/unified` へは同期しない（凍結・ユーザー決定 2026-12-18）。
- **改修は新GGPO版側で行い、正典 `vendor/unified` と混ぜない**（ユーザー決定 2026-12-18）。scratch ツリーを repo の主ツリーへ昇格しない（既存方針維持）。
- 新GGPO版は repo 同梱の「現行作業ソースの記録」であり、build は引き続き作業ツリー（または third_party 復元後のツリー）で行う。

## 取込記録（2026-12-18）

- 取り込み元: `scratch/vendor_unified/PS2Recomp`（nested repo HEAD `b446f36`）。
- 方法: `robocopy scratch\vendor_unified\PS2Recomp vendor\new-ggpo\PS2Recomp /E /XD .git third_party`（exit 1 = 成功・372 ファイル / 120.83 MB・4秒）。
- 除外: `.git`（nested repo）・`third_party`（383 ファイル = ggpo 5 + pcsx2gs_ref 378・**ユーザー決定 2026-12-18: 除外**）・ビルド生成物（作業ツリーに build 生成物 0 件を事前確認済み）。
- **同一性検証（PASS）**: ファイル数 372/372・only_in_src=0・only_in_dst=0・len_diff=1（`.gitignore` = 意図的差し替えのみ）・SHA256 比較 371 ファイル **mismatch 0**・代表ハッシュ（semantic_state.cpp / ggpo_session.cpp / generated part_000 / register_functions.cpp）all SAME。スクリプト: `docs/ai/tmp/import_verify_newggpo.ps1`（gitignore・7日 archive 対象）。
- 中間コピーは存在しない（直接取込）。取込完了後の整理対象なし。

## .gitignore（2層）

- `vendor/new-ggpo/PS2Recomp/.gitignore`: **ビルド生成物のみ除外**（`/bin/` `/intermediate/` `.vs/` `out` `.vscode` `build`・`*.exe/ilk/exp/log/tlog/ipch`・`ps2xRuntime/output`・android IDE 系）。作業ツリー版（`ps2xRuntime/src/runner/*` blanket ignore＋生成ヘッダ除外）とは意図的に異なる — 新GGPO版はソース・生成物・ヘッダを追跡するため。
- main repo `.gitignore`: negation 4 行追加（`!vendor/new-ggpo/PS2Recomp/ps2xRuntime/src/runner/generated/`・`register_functions.cpp`・`ps2_recompiled_functions.cpp`・`ps2xStudio/external/`）。**`vendor/**/third_party/` の除外規約は維持**（ユーザー決定）。
- 検証済み: `git check-ignore`（generated/register/Font/ヘッダ = 非除外・third_party = 除外維持）・`git add -n vendor/new-ggpo` = 372 行（全ファイル追跡可能）・`git status --ignored` = 0 件。

## third_party（非同梱・復元手順）— build 前に必ず実施

新GGPO版は third_party を含まない。**build 時に迷わないよう、復元は次の手順で行う**:

1. **pcsx2gs_ref（378 ファイル・13.57 MiB）**: 由来 `S:\Documents\Kilo_Commons\reference\PS2Recomp-Fixer\third_party\src\pcsx2gs` を `ps2xRuntime/third_party/pcsx2gs_ref` へコピー。
2. **ggpo（5 ファイル: include/ggponet.h・lib/GGPO.lib・bin/GGPO.dll・LICENSE・PROVENANCE.md）**: 由来 pond3r/ggpo commit `7ddadef8546a7d99ff0b3530c6056bc8ee4b9c0a`（https://github.com/pond3r/ggpo.git）。SHA256 は `third_party/ggpo/PROVENANCE.md`（gitignored）＋ task `docs/ai/tasks/2026-12-09-ggpo-integration.md`（:52 に記録）。
3. **SHA256 検証（必須）**: 由来との per-file SHA256 比較。脚本パターン: `docs/ai/tmp/third_party_verify.ps1`（read-only・archive 済みのため必要時再作成）。実績: 2026-12-07 着地検証 working 378 / origin 378・mismatch 0・BYTE_IDENTICAL（task `docs/ai/tasks/2026-12-06-three-tree-unified-integration.md` :435-437）。集約ハッシュは build 時に `tools/build/source_manifest.py` が manifest 化（例: third_party 集約 `8152fcb5…` 383 ファイル・`docs/ai/reference/build-time-records.md` :52・sidecar `build-manifests/`）。
4. 実体は作業ツリー `scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party`（383 ファイル完全揃）にもある — 同一マシンでの復元はここからのコピーも可（由来検証は上記 3 と同じ）。

## manifest 対応（上流更新 vs 自前改変）

- **上流ベース**: nested repo ルート commit `ccc1655`（ran-j/PS2Recomp "Fix boot hangs from BIOS-only CD search and IOP module loading paths (#359)"・2026-11-24）。
- **自前改変**: **97 コミット**（`ccc1655..b446f36`）= nested repo git 履歴（**local のみ・push 禁止**）。改変ファイル **107**（A 38 / M 69・`.gitignore` 含む）。
- 列挙コマンド: `git -C scratch/vendor_unified/PS2Recomp diff --name-status ccc1655..HEAD`。
- **改変ごとの理由/差分/決定論影響/切り戻し記録**: nested repo のコミットメッセージ（詳細・検証証拠入り）＋ `docs/ai/decisions/` ＋ `docs/ai/tasks/`。主要採用: C1 eeTimerLazy（nested `0ab0a64`・decisions/2026-12-16-c1-adoption-default-on.md）／#2a iopRam clear（`8d2feaa`・decisions/2026-12-16-c2a-iopram-clear-default-on.md）／semantic 既定化（`b446f36`・decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md §「既定化決定」）。
- **既存 patch レコードについて**: `tools/analysis/patches/ps2recomp-scratch-modifications.patch`（2026-12-03・150 KB）は semantic 世代前＝**再構築用途には stale**。新GGPO版の状態スナップショットがその役目を引き継ぐ（memory-bank-guide の patch レコード pointer は scratch 環境再構成コンテキスト向けとして有効）。
- nested repo 履歴は local のみ = 耐久性の弱点。取込により**ファイル状態**は main repo に恒久記録済み（履歴自体の push は上流制約により不可）。

## build 時の注意

- 新GGPO版には generated C++17（17 part・各 ~5.85 MB）＋ `register_functions.cpp` ＋ `ps2_recompiled_functions.cpp` ＋ 生成ヘッダ（`ps2_recompiled_functions.h` / `ps2_recompiled_stubs.h`）が同梱済み → **ソース状態の記録・再生成を要さない参照にはそのまま使える**。
- 非同梱: third_party（上記・復元必須）・ビルド生成物（bin/intermediate 等・build 時に再生成）。
- 判定 exe・canonical build ツリー（`scratch/build/PS2Recomp_unified_release_ltcg` 等）は本取込の影響を受けない（取込は `vendor/new-ggpo` の作成のみ）。
- 新規ファイル追加時は main repo `.gitignore` の `vendor/**` 規則に飲み込まれていないか `git check-ignore -v` で確認する（AGENTS.md 落とし穴対策・新GGPO版は negation 追加済み）。
## vendor/unified 正典同期の手順＋判定基準（2026-12-19・**凍結中・実施タイミングは判断事項・実施しない**）

**現状**: `vendor/unified/PS2Recomp` は凍結済み pre-semantic スナップショット（最終同期 `b941d5d`・2026-12-16・semantic 導入前）。同期はユーザー決定 2026-12-18 で見送り（タイミング別途判断）。現行の同期先は `vendor/new-ggpo`（scratch→new-ggpo・マイルストーン時）。

**手順（凍結解除時・実施しない）**:
1. 事前: `git -C scratch/vendor_unified/PS2Recomp log --oneline` で同期対象 commit を確定・nested repo は clean。
2. `robocopy scratch\vendor_unified\PS2Recomp vendor\unified\PS2Recomp /E /XD .git third_party`（exit 1=成功）。生成物・third_party は repo 非同梱規約維持。
3. tracking scope: unified はソース追跡（345 ファイル）。generated/register/ヘッダの追跡可否は new-ggpo と同じく .gitignore negation で決定。
4. `git check-ignore -v` で新規ファイルの飲み込み確認（AGENTS 落とし穴対策）。
5. commit+push（main repo・vendor nested は push 禁止維持）。

**判定基準**: ファイル数一致・only_in_src=0・only_in_dst=0・SHA256 per-file mismatch 0（`import_verify` パターン）・代表ハッシュ（semantic_state.cpp/ggpo_session.cpp/generated part_000/register_functions.cpp）SAME・判定 exe/canonical build ツリー非影響（同期はスナップショットのみ）。

**タイミング**: ユーザー判断（凍結解除の明示指示まで着手しない）。
