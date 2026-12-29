# GGPO ソケット公開 accessor の最小パッチ（2026-12-29・準備のみ）

**Date**: 2026-12-29

## 現状

- `Udp::GetSocket()`（`scratch/ggpo_build_test/src/lib/ggpo/network/udp.h:45`）は既に存在する。欠けているのは C API（`ggponet.h`）層の公開 accessor。
- `ggpoStun::query`（shared-socket STUN）は実装済みだが、ソケットハンドルを受け取る呼び出し側がない。

## 最小パッチ（additive・既定挙動不変・約 10〜25 行）

1. `ggponet.h` に `GGPOAPI uintptr_t ggpo_get_socket(GGPO *session);` を追加する（session の `Udp::GetSocket()` を返す）。
2. 実装は session 構造体の `Udp` メンバー経由で `GetSocket()` を返すだけ。既存の bind／send／recv 経路は変更しない。
3. runner 側は `ggpo_start_session` 返却直後・初回 `ggpo_do_poll` 前の idle 窓で `ggpoStun::query(handle, ...)` を実行する（設計 2026-12-24 §2）。
4. env ゲート既定 OFF（`PS2X_GGPO_NAT=stun-mqtt` のときのみ）。scratch 分離で検証し、DLL 再ビルドは別判断。

## 既定挙動

- accessor は読み取り専用で、既存の通信挙動に影響しない。STUN 照会は idle 窓でのみ実行する。
