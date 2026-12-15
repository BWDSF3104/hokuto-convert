# settings.ini [nat] セクション追加（NAT未実装除外の誤り訂正）

**Status**: 完了
**Date**: 2026-12-15
**Next Action**: なし — 完了。ユーザー指示 4 点すべて充足: (1) settings.ini [nat] 5key マッピング追加（全コメント no-op）(2) 「NAT 未実装」記述を訂正（decisions 新規＋旧 decisions/task 訂正）(3) 既定挙動不変を検証 — dev PASS＋Release LTCG natfix exe PASS（entry-gate hash 0xb7e8a4aed5564e3a が判定 baseline と一致・drift 0・rate 1.0）(4) ミラー同期（vendor/unified＋runner_sources）commit 67f3492＋本 commit/push。証拠は Verification 節。

## 意図 / 背景

ユーザー訂正指示（2026-12-15）: 設定ファイル化タスク（commit `7c0bd80`）は settings.ini から
`[nat]` セクションを「NAT 未実装（ggpo_nat.cpp 不在）」として除外したが、この理由は事実と異なる。
`ggpo_nat.cpp/h` は A/B/C 三ツリーすべてに存在しバイト同一（7846B/2180B・SHA256 一致）、
`configFromEnv()`（ggpo_nat.cpp:35-58）は 5 NAT env を読み、`main.cpp:1625` が消費
（NAT Traversal 実装済み・loopback E2E 検証済み 2026-12-11）。同日棚卸しも `[nat]` 5 件を分類済み。
誤除外原因: vendor/unified `.gitignore:25`（`ps2xRuntime/src/runner/*`・例外 ggpo_session/ggpo_wsa のみ）が
gitignore 対応検索からファイルを隠した（未追跡ギャップは `d437549` 15:03 で修正済・設定コミット 17:44 より前）。

ユーザー指示 4 点: (1) settings.ini に `[nat]` セクション追加・5 件マッピング（既存キーと同じく
key 単位 env > file > 既定、型検証失敗は key 単位で既定へ倒してログ、起動時サマリへ出所表示）。
(2) settings.ini と関連ドキュメントの「NAT 未実装のため除外」記述を実態へ訂正。
(3) 既定挙動不変を検証 — 7c0bd80 の検証は dev compile＋loopback smoke のみだったため、
Release LTCG での既定挙動不変（drift 0・checksum 一致）確認が未実施なら併せて実施。
(4) ミラー同期（runner_sources / vendor/unified 両方）確認＋ソースを含めて commit と push を同時。
報告は変更件数／総数＋すべて完了したかを明示する。詳細: `decisions/2026-12-15-config-nat-section-added.md`。

## 調査結果 / 変更内容

### 実態確認（2026-12-15・読み取り）

- `ggpo_nat.cpp/h` は A/B/C 三ツリーすべてに存在しバイト同一（SHA256 `848969790E40...` 一致・7846B/2180B）。`configFromEnv()`（ggpo_nat.cpp:35-58）は 5 env を読む: PS2X_GGPO_NAT / PS2X_GGPO_NAT_SERVER / PS2X_GGPO_ROOM / PS2X_GGPO_PUNCH_TIMEOUT_MS / PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS。既定: mode off（未認識値は Off 扱い）・server/room なし・timeout 20000/15000（>0 のみ適用・ggpo_nat.h Config + ggpo_nat.cpp:48-57）。
- `main.cpp:1625`（runner_sources/vendor_runtime 側）が `ggpoNat::configFromEnv()` を消費: NAT mode != Off → ランデブー解決 → punch/relay/auto が startSession へ地址供給。launcher `online_seat_launch.ps1` は -NatMode/-NatServer/-NatRoom で env 設定済み（env > file と整合・loader は env 設定済みキーを触らない）。
- 誤除外の原因: vendor/unified `.gitignore:25` の `ps2xRuntime/src/runner/*`（例外は ggpo_session/ggpo_wsa のみ）→ gitignore 対応検索が ggpo_nat.cpp を sight 外にした。未追跡ギャップは `d437549`（15:03・runner_sources 保全 commit/push）で修正済みで、設定コミット `7c0bd80`（17:44）より前。同日棚卸し（tasks/2026-12-15-config-file.md 調査結果）でも `[nat]` 5 件をユーザー向けに分類済みだった。
- 判定 exe（Release LTCG・60067328B・16:22:45・manifest `3b060199d62590d3`）は config 変更前のソース（A ネスト `6e575c4` checksum 遅延化基準・config `2605a82` は 17:46 で後）から build → **Release LTCG での既定挙動不変検証は未実施** → 本訂正で併せて実施する。

### 変更（2026-12-15）

1. `ps2_settings.cpp`（A 編集元 → B/C byte 同期・SHA256 `9CDD87FC6324...` 三_tree一致）: kKeys に [nat] 5key 追加（mode/server/room=String・punch_timeout_ms/resolve_timeout_ms=Int・section 順は [charselect] と [input] の間＝承認設計どおり）。誤コメント「A [nat] section is absent because NAT traversal is not implemented…」を実態（[nat] は ggpo_nat configFromEnv の 5 env をマッピング・既定 off で直結挙動不変）へ修正。key 範囲 28→33。
2. `runner_config/settings.ini`: 「there is no [nat] section…」注記を除去・[nat] セクション追加（5key すべてコメント＝no-op・有効値/既定値をコメント記載・server 例は TEST-NET-3 + nat_server.py 例の control port 47600）。
3. docs: 新規 `decisions/2026-12-15-config-nat-section-added.md`（旧 decisions の [nat] 除外節を supersede）作成・旧 decisions 訂正（Status 行/key 範囲 28→33/[nat] 除外節→訂正）・旧タスクファイル（2026-12-15-config-file.md）Next Action 訂正。
4. A ネスト commit `740cfe8`（ps2_settings.cpp のみ・push せず・origin=上流）。B/C はコピー前 git clean 確認 → コピー後 SHA256 一致検証。

### 検証（完了・build 記録）

- dev compile: `natfix_dev_build`（background・pid 2492・開始 2026-12-15 18:3x JST・log `scratch/natfix_dev_build.log`・対象 `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`・build 前: 17:25:31 版 60354560B 存在）。
- Release LTCG: `natfix_release_ltcg_build`（background・pid 12632・log `scratch/natfix_release_ltcg_build.log`・dedicated BuildDir `scratch/build/PS2Recomp_unified_release_ltcg_natfix`・判定 exe 非上書き・build 前: 対象ディレクトリ不在＝新規 configure）。
- dev loopback（完了）: nat probe run（file 反映＋型検証 rejected ログ）→ settings.ini 全コメント revert → 既定挙動不変 run（drift 0・checksum MATCH）。詳細は Verification/dev。
- LTCG loopback（完了）: 判定 exe baseline run＋natfix exe run（drift 0・entry-gate checksum ハッシュ一致）。詳細は Verification/Release LTCG。

## Verification

### dev（2026-12-15・natfix_dev_build exit:0・exe 18:33:02・60354560 B）

- **compile**: dev ninja 増分 PASS（exit:0・`ps2_settings.cpp` 再コンパイル＋`ps2EntryRunner.exe` リンク・exe 18:33:02 更新）。
- **nat probe run**（csync mode d -Dev・settings.ini [nat] room/punch_timeout_ms 有効＋resolve_timeout_ms 誤値・18:34）:
  `[settings] nat.room = natfix-probe (from file)` / `[settings] nat.punch_timeout_ms = 12345 (from file)` /
  `[settings] nat.resolve_timeout_ms: rejected 'abc' (not a base-10 integer) -- using runner default` /
  サマリ `2 applied from file, 11 already in env, 19 default, 1 rejected`（総 33 key・key 単位拒否確認）。
  drift=0・rate=1.0000・checksum MATCH hash=0x254f4c5e9d4430d9（設定前 config task run と同一ハッシュ → nat key 適用時も state 不変・mode off で NAT 不使用）。
- **既定挙動不変**（settings.ini all-comments no-op・同 run 18:36）: `0 applied from file, 11 already in env, 22 default, 0 rejected`・
  RESULT: PASS (drift=0 rate=1.0000 common=196)・entry-gate checksum MATCH hash=0x254f4c5e9d4430d9（probe run・config task run と同一ハッシュ）。

### Release LTCG（完了）

- **baseline**（判定 exe・config 変更前・60067328 B・16:22:45・manifest `3b060199d62590d3`・csync mode d・18:37）:
  RESULT: PASS (drift=0 rate=1.0000 common=196)・entry-gate checksum MATCH frame=6505 hash=**0xb7e8a4aed5564e3a**
  （addendum 73 LAN 検証の gate ハッシュと一致・out log に [settings] 行なし＝判定 exe に config ローマダー不在を確認）。
  注: dev（0x254f4c5e9d4430d9）と LTCG（0xb7e8a4aed5564e3a）はハッシュ異なる（build 構成差）→ 不変性判定は LTCG↔LTCG 同一条件比較で行う。
- **初回 attempt 失敗**（`natfix_release_ltcg_build`・pid 12632・18:32 開始・exit 1・48秒・log `scratch/natfix_release_ltcg_build.log`）: cmake configure が FetchContent toml11 v4.4.0 で失敗 -- clone 成功も submodule update が `fatal: Unable to checkout 'ae7a13539fb71f270b87eb2e874fbac80bc8dda2' in submodule path 'tests/extlib/doctest'`（上流 pin 到達不能・恒久問題・再実行でも再現）。
- **retry**（`natfix_ltcg_build2`・pid 19248・18:41 開始・log `scratch/natfix_ltcg_build2.log`）: `docs/ai/tmp/natfix_ltcg_configure_build.ps1` -- configure に `-DFETCHCONTENT_SOURCE_DIR_TOML11=<判定 _deps/toml11-src>`（tag v4.4.0・commit be08ba2・判定 configure 2026-12-14 12:05 は CMakeLists 最終変更 `ccc1655` 2026-11-24 より後 → pin 乖離なし・判定と同一依存ソース＝apples-to-apples）＋之后は正典 wrapper 実行（cache 存在 → configure skip・post-build manifest＋run-exe gate 含む）。dedicated BuildDir は不変（判定 exe 非上書き）。
- **retry2 失敗**（`natfix_ltcg_build2`・pid 19248・18:40 開始・exit 1・elapsed ~0s・log `scratch/natfix_ltcg_build2.log`）: 初回 configure 失敗時に残った stale `CMakeCache.txt` を script が検出 → configure skip → vcxproj 未生成 → `MSB1009`（ps2EntryRunner.vcxproj 不在）。`CMakeCache.txt`＋`CMakeFiles` を kilo-safe-remove/rmdir（ゴミ箱行き）で除去して再起動。
- **retry3 成功**（`natfix_ltcg_build3`・pid 16356・18:44 開始・log `scratch/natfix_ltcg_build3.log`）: exit 0・elapsed 1h2m18s。成果物 exe **60,079,104B @ 19:43:13**（`scratch/build/PS2Recomp_unified_release_ltcg_natfix/ps2xRuntime/Release/ps2EntryRunner.exe`）・manifest_id `004eebac22214f33`（release_ltcg・ltcg_mode=full・flagcheck PASS）・run-exe-gate **RELEASE_OK**。判定 exe 不変（60,067,328B @ 16:22:45）。settings.ini [nat] 5key 全コメント（no-op）確認。
- **natfix exe run（csync mode d・tag csyncv_natfix_d・19:52:24 JST 起動・wall_s=71・seat1/seat2 とも exit code=0）**: **RESULT: PASS** — entry_drift=0（seat1=seat2=6505）・checksum common=196 matched=196 diff=0 **rate=1.0000**・entry-gate checksum MATCH frame=6505 **hash=0xb7e8a4aed5564e3a（判定 baseline と完全一致）**・missing_wait=0。captures f4500/f4650 両seat 同サイズ（318325B/242983B）。→ **[nat] 設定 no-op 確定: natfix exe の挙動が判定 baseline と同一（LTCG↔LTCG 不変性）・Release LTCG での既定挙動不変を検証**。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（task_manager end config-nat-section-fix）
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）— 該当なし（本タスクは known-issues を解決せず）
- [x] `backlog.md` の完了項目を削除（該当する場合）— 該当なし（本タスクの backlog 項目なし）
