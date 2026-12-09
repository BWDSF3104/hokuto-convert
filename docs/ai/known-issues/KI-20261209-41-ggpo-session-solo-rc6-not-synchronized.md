# KI-20261209-41: GGPO session モード単独（solo）は synchronizing 状態から抜けられない（add_local_input rc=6）

**Status**: 未解決・非 blocker（GGPO P2P ライブラリの挙動・remote player 接続 = オンライン stage・スコープ外）
**Date**: 2026-12-09

## Symptom

`PS2X_GGPO_MODE=session` の単独 run（peer  なし・`scratch/runs/launcher_20261209_181804/runner.log`）:
`[ggpo] session started: players=1 input_size=4 port=25500 frame_delay=2` は成功 →
frame 0 で `[ggpo] add_local_input failed rc=6` →
`[ggpo] advanceOneFrame failed at frame 0 (stopping - not advancing with guessed input)` →
ループ停止。save/load/step n=0（フレーム 1 ことも Progress しない）。

## 機構（コード読込で確定・GGPO ライブラリ = pond3r/ggpo vendored）

1. rc=6 = `GGPO_ERRORCODE_NOT_SYNCHRONIZED`（`third_party/ggpo/include/ggponet.h:101`）。
2. `Peer2PeerBackend::AddLocalInput` は `_synchronizing` が true の間これを返す
   （`backends/p2p.cpp:275-276`）。
3. `_synchronizing` を clear するのは `CheckInitialSync()`（`p2p.cpp:603-627`）のみで、
   その呼び出し元は (a) `UdpProtocol::Event::Synchronzied` ハンドラ（`p2p.cpp:435`）と
   (b) `DisconnectPlayerQueue`（`p2p.cpp:514`）の 2 箇所のみ — **どちらも peer の UDP
   アクティビティを要する**。
4. local-only セッション: `AddPlayer(LOCAL)` は UDP endpoint を初期化しない
   （`p2p.cpp:244-261`・`AddRemotePlayer` 呼び出しは REMOTE タイプのみ）→ ハンドシェイク
   無し → `CheckInitialSync` が呼ばれない → `_synchronizing` が true のまま固定。
5. 注: `CheckInitialSync` が呼ばれれば local-only は通るはず（未初期化 endpoint は
   ループを skip: `IsInitialized() = _udp != NULL`・`network/udp_proto.h:70`）→
   本現象は **GGPO ライブラリの local-only セッションに対するトリガー欠如**であり、
   endpoint 状態の問題ではない。

## 範囲 / 影響

- session モード（実オンライン経路）は peer 接続 ≥1 無しでは動作しない。remote player
  接続（`ggpo_add_player` REMOTE + signaling）は runner 未実装 = オンライン stage =
  本タスク明示スコープ外（`ggpo_session.h:45-46` "remote players are added separately
  (Stage 3 online)"）。
- **session 経路のパフォーマンス計測は solo では不可能** → 60fps 判定は synctest
  上限 + コンポーネント解析に基づく（タスクファイル Verification 節）。session 固有の
  save コスト（saveState + rdram hash・parts hash 無し）は未計測。
- runner の挙動は **正しい**: §7.4（prediction barrier / peer 未準備時に推測入力で
  進捗せず停止）+ rc=6  diagnostics ログ。欠陥ではない。
- synctest モードは影響無し（SyncTestBackend は独自 AddLocalInput・`_synchronizing`
  ゲート無し・`backends/synctest.cpp:68-79`）。

## 候補修正（未実施）

- **オンライン stage（推奨）**: remote player 接続（peer 接続 + signaling/マッチング）を
  wiring → session は peer ≥2 で動作可能になる。= オンライン実用化（ユーザー判断・
  スコープ外）。
- ライブラリレベル patch（local-only 用 CheckInitialSync トリガー追加）: **非推奨** —
  vendored third_party は上流とバイト同一（SHA256 378/378 検証済み・AGENTS.md）で
  patch は provenance を壊す。
- 計測の代替: synctest 150f（実施済み・タスクファイル）+ delta save データ
  （§14.1-A・D4 実測 551-1,041µs）。

## Notes

- ユーザーがランチャーから session モードを solo で試すと frame 0 で rc=6 に抵触する —
  ログ行 `[ggpo] add_local_input failed rc=6` が診断の窓（mode combo ラベル
  "GGPO session (online)" は peer 必須を示唆）。
- タスクファイル: `docs/ai/tasks/2026-12-09-launcher-ggpo-mode.md`。
