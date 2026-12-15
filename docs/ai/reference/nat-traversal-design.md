# NAT 超え設計（UDP ホールパンチンク本命 ＋ リレーフォールバック）

状態: **設計確定・クライアント実装着地済み。仲介サーバ設置はユーザー決定 2026-12-15 — 低額 VPS 推奨は不採用（設置・運用・費用はエージェントの仕事ではなく、採用もしない）。NAT 外部接続テストは相手と接続手段が別途決まるまで保留**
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
- プロトコル（簡易テキスト UDP）: `JOIN <room> <seat> <ggpo_port>` → 応答 `NAT_WAIT <room> <seat>`（peer 未参加）または `NAT_OK <room> <seat> <self_ip> <self_port> <peer_ip> <peer_port> <peer_ggpo_port> <relay_ip> <relay_port>`（peer 参加後・両 seat へ push/再送応答）。

### 2. ホールパンチンク（本命）

1. 両 seat がランデブー参加・peer 外部地址を取得。**JOIN は自分の GGPO bind port（PS2X_GGPO_PORT）も報告**し、サーバは peer の ggpo port を NAT_OK で返す（`JOIN <room> <seat> <ggpo_port>` → `NAT_OK ... <peer_ggpo_port> <relay_ip> <relay_port>`）。
2. 両 seat が GGPO session を localPort で開始し、add_player に **(peer 公開 IP, peer ggpo port)** を指定。
3. DLL の SyncRequest 再送（0.5s/2s）が両側から同時送られ、NAT の穴を開放。SyncReply 到達で `CONNECTED_TO_PEER`（1000）→ 同期へ。
4. **前提（明記）**: GGPO は受信パケットの source address が設定 peer 地址と一致することを検証する（`udp_proto.cpp:291-298` HandlesMsg: ip と port の両方比較）。したがってパンチ成立には **NAT が port を保存すること**（内部 25500 → 外部 25500 的な,maping）が必要。port 非保存 NAT では source 不一致で破棄され同期 timeout → **auto モードはリレーへフォールバック**（取り分確保）。
5. 有効範囲: port 保存型 full/restricted/port-restricted cone NAT。symmetric NAT は不可 → リレー。

### 3. リレーフォールバック（穴が開かない環境向け・手動ポート開放に依存しない）

- auto/punch モードで接続 timeout（既定 20s・`PS2X_GGPO_PUNCH_TIMEOUT_MS`）内的に CONNECTED しない場合:
  1. session を close し、**remote 地址をリレーサーバの room port に差し替えて再開**（add_player 時に固定されるため再起動が必要。接続フェーズ限定で実施するためゲーム進行への影響なし）。
  2. リレーは room ごとの UDP port に 2 endpoint を紐付け双転送。GGPO の source 検証（上述）とはRelation: **リレー経由では両側とも peer=リレー address を設定するため、転送パケットの source（リレー socket）が設定 peer と一致し検証を通過する** = 透過的に成立（udp_proto.cpp の magic/seq 検証も両端間 end-to-end で正常）。
  3. 再送ループによりリレー経由でも接続は自動Establish。
- リレー運用要件: 公開 UDP port 数個のみ（control 1 + room ごと 1・手動ポート開放は不要・両側とも外向け送信のみ）。
- トレードオフ: リレー往復分 latency 増（地域による）。symmetric NAT でも接続可能にする最後の取り分。

### 4. 環境変数（クライアント）

実装元: `ggpo_nat.cpp configFromEnv()`（:35-53）。**2026-12-15 実装同期訂正**: 旧設計の `PS2X_GGPO_RENDEZVOUS` / `PS2X_GGPO_RELAY`（分割）は実装で **`PS2X_GGPO_NAT_SERVER` に統合**（ランデブー＋リレー同一ホスト・サーバが room ごと relay port を採番するため個別 RELAY 不要）＋ `PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS`（JOIN deadline）追加。一次情報（実装）に合わせます。

| 変数 | 既定 | 意味 |
|---|---|---|
| `PS2X_GGPO_NAT` | `off` | `off`（現行直結・後方互換）/ `punch`（ランデブー＋パンチ・fallback なし）/ `relay`（リレー経由）/ `auto`（punch → timeout で relay） |
| `PS2X_GGPO_NAT_SERVER` | なし | `host:port` — ランデブー＋リレー統合サーバ（punch/relay/auto 用・room ごと relay port をサーバ採番） |
| `PS2X_GGPO_ROOM` | なし | room ID（両側同値） |
| `PS2X_GGPO_PUNCH_TIMEOUT_MS` | 20000 | auto の punch→relay fallback 判定時間 |
| `PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS` | 15000 | ランデブー JOIN deadline（`resolve()` ブロック上限） |

### 5. 実装コンポーネント（状態: 実装済み・loopback E2E 検証済み 2026-12-11）

- **クライアント（C++・runner 側）**: `src/runner/ggpo_nat.cpp/h`（winsock2 を含むため ggpo_wsa.cpp と同じく unity 除外 TU・CMakeLists に SKIP_UNITY 追加済み）。`src/main.cpp` の online ループ battle entry に統合: nat モードでランデブー解決 → punch は (peer_ip, peer_ggpo_port)、relay は (relay_ip, relay_port) を startSession に供給。auto は punch sync timeout → shutdown → relay 地址で再起動 → 再 sync。既定 off で後方互換（既存動作不変）。**保全（2026-12-15 修正・commit d437549）**: `ggpo_nat.{h,cpp}` は disk 上に存在するが vendor/unified `.gitignore` の `ps2xRuntime/src/runner/*`（例外は ggpo_session/ggpo_wsa のみ）で未追跡だった → バイト同一（sizes 7846/2180B 検証）を必須保全先 `runner_sources/runner/` へ追加 commit/push（charselect_sync/state_dump と同じパターン・vendor/nested の gitignore 例外は runner_sources 保全でカバー済＝スコープ外）。
- **サーバ（仕組みコード・Python・`tools/net/nat_server.py`）**: 1 プロセスで rendezvous（control port）＋ room ごと relay port 割り当て＆双転送。**設置・運用・費用の意思決定は行わない**（下記）。
- **自己テスト（Python レベル・2026-12-11 実施）**: `docs/ai/tmp/nat_server_selftest.py` — NAT_WAIT/NAT_OK 交換（ggpo_port エコー込み）・relay endpoint 登録＋双方向転送 **8/8 PASS**。
- 仲介サーバは 1 プロセスで両機能持たせてもよい（設置時に判断）。

## 仲介サーバの置き場所（ユーザー決定 2026-12-15: 不採用 — 下表は過去提案の記録）

| 選択肢 | 内容 | 長所 | 短所 |
|---|---|---|---|
| **(a) 低額 VPS（推奨）** | rendezvous＋relay を 1 プロセスで常駐。~$5/月級 | 管理単一・第三者サービス依存なし・運用形態が単純。bandwidth 最小（rendezvous ゼルに近い・relay は fallback 時のみゲーム UDP 律速 ~50-100KB/s/session） | 少額費用・保守は自分たち |
| (b) フリー層クラウド | 無料枠で運用 | 費用ゼロ | uptime/egress 制限・恒久運用にリスク |
| (c) .114 自前 | 現在LAN 内の別マシン | 検証には最適 | インターネット越えには不向き（LAN 内しかならない） |
| (d) サードパーティ.matching | 既存サービス利用 | 運用負荷小 | 統合コスト・公開範囲/規約の判断が別途必要 |

**不採用（ユーザー決定 2026-12-15）**: 上の低額 VPS 推奨（(a)）は採用しない。仲介サーバの設置・運用・費用はエージェントの仕事ではなく、採用もしない。NAT 外部接続テストは相手と接続手段が別途決まるまで保留。サーバ（`nat_server.py`）はコードのみ（ローカル/.114 検証用）として残す。

## ローカル検証範囲と実ネットワーク要確認

**ローカル検証（完了 2026-12-11）**:
1. **GGPO 実体との end-to-end（loopback 2 seat × nat_server.py 実物）**: 全モード PASS。
   - `relay`: `[nat] mode=relay` → session established → loop end 8000（両 seat exit 0）。
   - `punch`: `[nat] mode=punch peers=...`（sync 成功）→ session established → loop end 8000。
   - `auto` + 死んだ中継ポート（`docs/ai/tmp/nat_server_bogus.py` 25599 書き換え）: `[nat] punch sync timeout; relay fallback` → relay 確立 → session established → loop end 8000。フォールバック経路の動作を実測。
2. ~~リレーon .114 マシン間~~: **未実施（.114 SSH 鍵拒否）**。実ネットワーク確認側へ持ち越し。
3. nat_server 自己テスト: 8/8 PASS。修正 1 件: UDP 中継の `ConnectionResetError [WinError 10054]`（送達不能 ICMP による）— recvfrom ループで continue するよう修正・再 selftest 合格。

**実ネットワーク確認が必要（ローカルでは不可・明記）**:
- 実 NAT 種別ごとのパンチ有効性（full/restricted/port-restricted/symmetric・実ルータの挙動）。
- 実回線での fallback タイミング・latency・packet loss 下の再接続。
- 公開仲介サーバでの実際の到達性（firewall/ISP 挙動）。

## デプロイ判断の記録（2026-12-11・ユーザー指示 16:21 を反映）

1. **デプロイ形態（決定）**: **主 = 自前 NAT サーバ + GGPO relay**（ポート開放・ルータ設定不要で全 NAT 環境で成立・ローカル E2E 検証済み）。**P2P direct（hole punch）= 併用可**（両側がポート保持型 NAT のとき auto が自動選択・低遅延）。**ポート開放 = フォールバック専用**: NAT サーバ/relay が使えない環境、または lowest-latency 直結を好むユーザーがルータ操作できる場合のみ `-NatMode off`/`punch` で両 peer の GGPO UDP port（既定 25500 系）を双方向開放。ポート開放を主運用にしない理由: 環境ごとのルータ設定が必要で friction/サポート負荷が大きい一方、GGPO relay は無設定で成立するため。
2. **中継器のホスティング（ユーザー決定 2026-12-15: 不採用）**: 低額 VPS 推奨は採用しない（設置・運用・費用はエージェントの仕事ではなく、採用もしない）。NAT 外部接続テストは相手と接続手段が別途決まるまで保留（実ネットワークでの到達性・遅延はローカル検証では確定できない）。
3. **配布物の同梱形態（ユーザー決定 2026-12-11 16:21 済み・実装済み）**: オリジナルゲームデータ（`scratch/extracted` ツリー）を同梱（私用範囲）。公開・外部配布する場合は著作権上の理由からゲームデータを同梱不可（受領者が自前データを用意する形式に戻す）。

## セキュリティ・プライバシー

- ランデブーは room＋地址のみ取扱い（ゲームデータ流さない）。リレーはゲームトラフィックを中継（傍視可能）→ 暗号化は現状設計外（必要時に検討項目として記録）。
- 配布物に仲介サーバの地址をハードコードしない（環境変数で注入）。

## 関連

- sema4/9/10 デッドロック機構: **保留決定済み（2026-12-11・再発時に証拠を元に再判断）**。本設計とは無関係。
- GGPO 転送の実装証拠: `scratch/ggpo_build_test/src/lib/ggpo/network/udp_proto.cpp:14-18,182-224,266-270,385-389`。
- runbook: `docs/ai/reference/online-match-runbook.md`（NAT 対応後の一手順はここに追記）。
- 外部接続テスト準備（2026-12-16）: `docs/ai/reference/nat-external-test-prep.md`（接続手段選択肢・ノートPC側準備物・手順・判定基準。実施はユーザーのタイミング待ち）。