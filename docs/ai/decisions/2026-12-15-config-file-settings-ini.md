# settings.ini 設定ファイル機構（env>file>default・起動時 set-env）

**Date**: 2026-12-15
**Status**: 確定（実装＋検証＋commit 済・outer `7c0bd80` / A ネスト `2605a82`・push 済）・[nat] 訂正 2026-12-15（`config-nat-section-added` 参照・A ネスト `740cfe8`）

## 決定

ユーザー向け設定を `runner_config/settings.ini`（INI・controller_map.ini 隣）でファイル化する。ローダ `ps2_settings`（namespace `hokuto_config`）は起動時読込で **env > file > runner 既定** を key 単位解決し、値を `_putenv_s` で反映する。

## 方式: 起動時 set-env

- `LoadSettings()` は `main.cpp` の `setupTerminateLogger()` 直後・**`runtime.initialize()` の前**（display/graphics env 読込は initialize 内）で呼ぶ。
- 各 key: env 設定済み → 触らない（env 優先）。未設定 かつ file 有効値 → `_putenv_s` で反映（runner の `std::getenv` が参照可）。値が型検証失敗 → その key のみ runner 既定フォールバック＋理由ログ。
- `_putenv_s` を使う理由（`SetEnvironmentVariableA` ではなく）: 前者は `getenv` が参照する CRT 環境ブロックを更新、後者は Win32 環境のみで `getenv` に不可視のことがある。
- 既存 `getenv` 読込は function 内（static init 読込なし）→ set-env 方式で成立（読込側は無変更）。

## key 範囲（33 user key・2026-12-15 訂正: 28→33・[nat]5 追加）

`[session]`11 / `[charselect]`4 / `[nat]`5 / `[input]`4 / `[display]`6 / `[graphics]`3（[nat] は 2026-12-15 訂正で追加）。exact env 名は grep で確定（例: PS2X_PEER_WAIT_SLEEP_MS・PS2X_ONLINE_CHARSELECT_*・PS2X_PCSX2GS_SCALE/VSYNC/STRETCH・PS2X_DISPLAY_*・PS2X_WINDOW_X/Y・PS2X_HOST_TARGET_FPS・PS2X_PAD_CONTROLLER_*・PS2X_CONTROLLER_MAP・PS2X_ONLINE_LOCAL_INPUT）。診断/dev 系 env（~40+: R004/決定論/phase timing/capture/PCSX2GS DLL パス等）は意図除外（env のまま）。

## [nat] 除外 → 訂正（2026-12-15・ユーザー指示・本節は superseded）

初版は「NAT 未実装（`ggpo_nat.cpp` 不在・NAT 系 env も src 全体 grep ヒットなし・`charselect_sync.h:21` のコメント参照のみ）」として `[nat]` を除外したが、この理由は**事実と異なる**: `ggpo_nat.cpp/h` は A/B/C 三ツリーすべてに存在しバイト同一（7846B/2180B・SHA256 一致）、`configFromEnv()`（ggpo_nat.cpp:35-58）は 5 NAT env を読み、`main.cpp:1625` が消費済み（NAT Traversal 実装済み・loopback E2E 検証済み 2026-12-11）。誤除外の原因: vendor/unified `.gitignore:25` の `ps2xRuntime/src/runner/*`（例外は ggpo_session/ggpo_wsa のみ）が gitignore 対応検索からファイルを隠した。同日タスク棚卸しでも `[nat]` は 5 件として分類済み。未追跡ギャップは `d437549`（15:03・runner_sources 保全）で修正済みで、本コミット（17:44）より前だった。
**訂正**: `[nat]` 5key（mode/server/room/punch_timeout_ms/resolve_timeout_ms・key 範囲 28→33・A ネスト `740cfe8`・全キーコメント時 no-op）。詳細: `2026-12-15-config-nat-section-added.md`（本節を supersede）。

## 検証（2026-12-15・dev ninja exe）

- **compile**: 増分ビルド PASS（exit 0・`ps2_settings.cpp`＋`main.cpp`(unity) コンパイル＋`ps2EntryRunner.exe` リンク・成果物 17:25:31 更新・60354560 B）。unity 衝突回避のため `ps2_settings.cpp` に SKIP_UNITY_BUILD_INCLUSION（匿名 namespace helper）。
- **既定挙動不変**: loopback smoke（mode d・無入力）`RESULT: PASS (drift=0 rate=1.0000 common=196)`・entry-gate checksum MATCH（両 seat 同一ハッシュ）。settings.ini 全 key コメント＝no-op → 既定 run は構造的に挙動不変。
- **feature（端到端）**: active key（`width=1280`・launcher 不設定）→ `[settings] display.width = 1280 (from file)` → runner `Screen size: 1280 x 448`（file→`_putenv_s`→getenv→消費 を実確認）。env>file 優先も確認（`window_x` は launcher が env 設定のため skip＝already in env）。

## 同期と commit

- A（scratch/vendor_unified）→ B（vendor/unified）＋ C（runner_sources/vendor_runtime）byte-identical（SHA256 A=B=C・全4ファイル）。
- CMakeLists 同期で B の stale も解消（B に欠落していた charselect_sync/state_dump SKIP block＝item2 由来の妥当内容を復元）。
- outer repo commit `7c0bd80`（9 files・push 済 BWDSF3104/hokuto-convert `experiment/r010-callback-stack-isolation`）。A ネスト git 局部 commit `2605a82`（push せず・origin=上流 ran-j/PS2Recomp）。