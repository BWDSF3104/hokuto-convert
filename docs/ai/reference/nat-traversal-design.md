# NAT 超え設計（UDP ホールパンチンク本命 ＋ リレーフォールバック）

状態: **設計確定・クライアント実装着地済み・仲介サーバ設置は提案のみ（未実施・ユーザー判断待ち）**
作成: 2026-12-11（ユーザー指示 16:39「NAT超えを追加」: ホールパンチンク本命＋リレーフォールバック設計・実装。仲介サーバの置き場所・運用・費用・公開範囲は実施せず選択肢と推奨を記録）。

## 現状（前提）

- 通信は GGPO.dll（flycast 系・`third_party/ggpo`・バイナリのみ）が担う。ライブラリソースは `scratch/ggpo_build_test/src/lib/ggpo/` に参照あり。
- 転送の仕組み（実ソースで確認済み）:
  - `ggpo_start_session(..., localport)` — DLL が UDP ソケットを localPort に bind（`network/udp.cpp` CreateSocket）。
  - `ggpo_add_player(..., GGPOPlayer{u.remote.ip_address, port})` — リモート地址は **add_player 時に固定**。以降の Input/SyncRequest はこの addr へ sendto。
  - **SyncRequest 再送あり**: `Syncing` 状態で 500ms 後_initial retry → 以後 2s 間隔で再送（`udp_proto.cpp:14-16` 「No luck syncing after %d ms... Re-queueing sync packet」:193-197）。Running 後は KeepAlive 200ms（:17,222-224）。
  - → **両側が同時に peer の外部地址へ送れば穴が空し、SyncReply が通った時点で接続成立**。再送ループがパンチのリトライを自動肩代わりする = DLL 改修なしでホールパンチンクが成立する。
- 現行の peer 指定: `PS2X_GGPO_PEER` 手動 exchange（loopback または LAN 直下）。NAT 越えは未対応。

## 設計

### 1. ランデブー（STUN 的・外部地址交換）

- 小型仲介サーバ（room ベース）に各 peer が JOIN（UDP）→ サーバは **観測した source ip:port**（＝公開外部地址）を Both に返す（self と peer 分）。
- クライアントは JOIN 後に得た peer 外部地址で GGPO add_player する。
- プロトコル（簡易テキスト UDP）: `JOIN <room> <seat>` → 応答 `RENDEZVOUS <room> <seat> <self_ip> <self_port> <peer_ip> <peer_port>`（peer 未参加なら `WAIT` を周期再送）。

### 2. ホールパンチンク（本命）

1. 両 seat がランデブー参加・peer 外部地址を取得。
2. 両 seat が GGPO session を localPort で開始し、add_player に **peer 外部地址** を指定。
3. DLL の SyncRequest 再送（0.5s/2s）が両側から同時送られ、NAT の穴を開放。SyncReply 到達で `CONNECTED_TO_PEER`（1000）→ 同期へ。
4. 有効範囲: full cone / restricted cone / port-restricted cone（両側が同時に送るため）。**symmetric NAT は外部 port が宛先ごとに変わるためパンチ不可 → リレーへ**。

### 3. リレーフォールバック（穴が開かない環境向け・手動ポート開放に依存しない）

- auto/punch モードで接続 timeout（既定 20s・`PS2X_GGPO_PUNCH_TIMEOUT_MS`）内的に CONNECTED しない場合:
  1. session を close し、**remote 地址をリレーサーバの地址に差し替えて再開**（add_player 時に固定されるため再起動が必要。接続フェーズ限定で実施するためゲーム進行への影響なし）。
  2. リレーは room ごとに 2 endpoint を紐付け、UDP を双転送（GGPO パケットは透過。magic/seq はそのまま通る）。
  3. 再送ループによりリレー経由でも接続は自動Establish。
- リレー運用要件: 公開 UDP port 1 つのみ（手動ポート開放不要・両側とも外向け送信のみ）。
- トレードオフ: リレー往復分 latency 増（地域による）。symmetric NAT でも接続可能にする最後の取り分。

### 4. 環境変数（クライアント）

| 変数 | 既定 | 意味 |
|---|---|---|
| `PS2X_GGPO_NAT` | `off` | `off`（現行直結・後方互換）/ `punch`（ランデブー＋パンチ・fallback なし）/ `relay`（リレー経由）/ `auto`（punch → timeout で relay） |
| `PS2X_GGPO_RENDEZVOUS` | なし | `host:port`（punch/auto 用） |
| `PS2X_GGPO_ROOM` | なし | room ID（両側同値） |
| `PS2X_GGPO_RELAY` | なし | `host:port`（relay/auto fallback 用） |
| `PS2X_GGPO_PUNCH_TIMEOUT_MS` | 20000 | auto の fallback 判定時間 |

### 5. 実装コンポーネント

- **クライアント（C++・runner 側）**: `src/runner/ggpo_nat.cpp/h`（winsock2 を含むため ggpo_wsa.cpp と同じく unity 除外 TU）。`ggpo_session.cpp` の startSession に統合: nat モードでランデブー → peer 外部地址（またはリレー地址）を add_player に供給。auto は接続待ち timeout → session 再起動（relay 地址）。
- **サーバ（仕組みコード・Python・tools/net/）**: `rendezvous_server.py`（room→observed addr 交換）、`relay_server.py`（room→2 endpoint UDP 双転送）。**設置・運用・費用の意思決定は行わない**（下記）。
- 仲介サーバは 1 プロセスで両機能持たせてもよい（設置時に判断）。

## 仲介サーバの置き場所（提案のみ・実施しない・ユーザー判断待ち）

| 選択肢 | 内容 | 長所 | 短所 |
|---|---|---|---|
| **(a) 低額 VPS（推奨）** | rendezvous＋relay を 1 プロセスで常駐。~$5/月級 | 管理単一・第三者サービス依存なし・運用形態が単純。bandwidth 最小（rendezvous ゼルに近い・relay は fallback 時のみゲーム UDP 律速 ~50-100KB/s/session） | 少額費用・保守は自分たち |
| (b) フリー層クラウド | 無料枠で運用 | 費用ゼロ | uptime/egress 制限・恒久運用にリスク |
| (c) .114 自前 | 現在LAN 内の別マシン | 検証には最適 | インターネット越えには不向き（LAN 内しかならない） |
| (d) サードパーティ.matching | 既存サービス利用 | 運用負荷小 | 統合コスト・公開範囲/規約の判断が別途必要 |

**推奨: (a)**。理由: 常時運用の安定性・コスト・管理単純性のバランス。ただし **設置・費用・公開範囲は未決定** — ユーザー判断までサーバはコードのみ（ローカル/.114 検証用）。

## ローカル検証範囲と実ネットワーク要確認

**ローカルで確認可能（実施）**:
1. loopback 2 seat ＋ ローカル mock/実 rendezvous: 交換・パンチ オーケストレーションのコードパス（実 NAT なし・メカニズム検証）。
2. リレーon .114（LAN 内の別マシン）＋ローカル 2 seat: マシン間リレー転送の end-to-end（NAT なしだが転送経路は完全）。
3. relay モード単体（loopback）: リレー経由の GGPO 接続・同期。

**実ネットワーク確認が必要（ローカルでは不可・明記）**:
- 実 NAT 種別ごとのパンチ有効性（full/restricted/port-restricted/symmetric・実ルータの挙動）。
- 実回線での fallback タイミング・latency・packet loss 下の再接続。
- 公開仲介サーバでの実際の到達性（ firewall/ISP 挙動）。

## セキュリティ・プライバシー

- ランデブーは room＋地址のみ取扱い（ゲームデータ流さない）。リレーはゲームトラフィックを中継（傍視可能）→ 暗号化は現状設計外（必要時に検討項目として記録）。
- 配布物に仲介サーバの地址をハードコードしない（環境変数で注入）。

## 関連

- sema4/9/10 デッドロック機構: **保留決定済み（2026-12-11・再発時に証拠を元に再判断）**。本設計とは無関係。
- GGPO 転送の実装証拠: `scratch/ggpo_build_test/src/lib/ggpo/network/udp_proto.cpp:14-18,182-224,266-270,385-389`。
- runbook: `docs/ai/reference/online-match-runbook.md`（NAT 対応後の一手順はここに追記）。