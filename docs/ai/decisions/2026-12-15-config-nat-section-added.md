# settings.ini [nat] セクション追加（NAT未実装除外の誤り訂正）

**Date**: 2026-12-15
**Status**: 確定（ユーザー指示 2026-12-15・実装＋検証は `tasks/2026-12-15-config-nat-section-fix.md`）
**Supersedes**: `2026-12-15-config-file-settings-ini.md` の「[nat] 除外（承認設計からの逸脱）」節

## 訂正の背景

設定ファイル機構初版（outer commit `7c0bd80`・A ネスト `2605a82`）は `[nat]` セクションを
「NAT 未実装（`ggpo_nat.cpp` 不在・NAT 系 env も src 全体 grep ヒットなし）」として除外した。
この除外理由は**事実と異なる**（ユーザー指摘 2026-12-15）:

- `ggpo_nat.cpp/h` は A（scratch/vendor_unified）/ B（vendor/unified）/ C（runner_sources）三ツリー
 すべて disk 上に存在し、バイト同一（7846B / 2180B・SHA256 一致検証済み）。
- `configFromEnv()`（`ggpo_nat.cpp:35-58`）は 5 env を読む: `PS2X_GGPO_NAT` /
  `PS2X_GGPO_NAT_SERVER` / `PS2X_GGPO_ROOM` / `PS2X_GGPO_PUNCH_TIMEOUT_MS` /
  `PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS`。
- `main.cpp:1625` の online battle entry が `ggpoNat::configFromEnv()` を消費（NAT Traversal は
  実装済み・loopback E2E 検証済み 2026-12-11・`docs/ai/reference/nat-traversal-design.md` §5）。
- 同日の設定タスク棚卸しでも `[nat]` は 5 件としてユーザー向けに分類済み
  （`tasks/2026-12-15-config-file.md` 調査結果）。
- 誤除外の原因: vendor/unified `.gitignore:25` の `ps2xRuntime/src/runner/*`
  （例外は ggpo_session/ggpo_wsa のみ）により、gitignore 対応の検索ツールが ggpo_nat.cpp を
   sight 外にした（ファイルは disk 上有・git 未追跡）。未追跡ギャップは `d437549`
  （2026-12-15 15:03・runner_sources への保全 commit/push）で修正済みで、設定コミット
  `7c0bd80`（17:44）より前の時点ですでに実体は確認可能だった。

## 決定（ユーザー指示 2026-12-15）

settings.ini に `[nat]` セクションを追加し、5 件をマッピングする。既存キーと同じく
**key 単位で env > file > 既定値**、型検証失敗は key 単位で既定値へ倒して理由ログ、
起動時サマリへ出所を表示する。全キーコメント（no-op）＝既定挙動不変。

| key | env | 型 | runner 既定 |
|---|---|---|---|
| mode | PS2X_GGPO_NAT | string | off（off/punch/relay/auto・未認識値は Off 扱い） |
| server | PS2X_GGPO_NAT_SERVER | string | なし（`host:port`・punch/relay/auto に必要） |
| room | PS2X_GGPO_ROOM | string | なし（両 seat 同値・punch/relay/auto に必要） |
| punch_timeout_ms | PS2X_GGPO_PUNCH_TIMEOUT_MS | integer | 20000（auto: punch→relay fallback 判定時間・>0 のみ適用） |
| resolve_timeout_ms | PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS | integer | 15000（ランデブー JOIN deadline・>0 のみ適用） |

key 範囲: 28 → **33 user keys**（[session]11 / [charselect]4 / [nat]5 / [input]4 /
[display]6 / [graphics]3）。section 順は承認設計どおり [charselect] と [input] の間。

launcher 側（`tools/run/online_seat_launch.ps1` の `-NatMode/-NatServer/-NatRoom`）は
従来どおり env 設定であり、env > file の優先順位で整合する（env 設定済みキーは loader が触らない）。

## 検証要件

既定挙動不変（ユーザー条件・初版と同じ）: dev compile＋loopback smoke（drift 0・checksum 一致）に
加え、**Release LTCG での既定挙動不変（drift 0・checksum 一致・判定 exe baseline との
entry-gate ハッシュ比較）**を本訂正で併せて実施する（初版 `7c0bd80` の検証は dev compile と
loopback smoke のみだったため・ユーザー指示 2026-12-15）。