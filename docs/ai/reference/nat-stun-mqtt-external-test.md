# NAT 外部テスト手順（STUN+MQTT・1枚・未実施）

**状態**: 実 NAT 未実施。loopback/LAN の結果を実 NAT の証跡としない。
**前提**: gate PASS まで実施しない（2027-01-01 ユーザー指示）。現在の到達点は settled capture 判定 FAIL 30件（表示正常、記録 `2026-12-31-settled-capture-judge-result.md`）。
**正典**: `docs/ai/decisions/2026-12-29-nat-stun-mqtt-design.md`、接続コード単体確認 `docs/ai/decisions/2026-12-29-nat-connection-code-unit-check.md`。
**旧手順**: `docs/ai/reference/nat-external-test-prep.md` は仲介サーバ/relay 前提で superseded。本手順は STUN+MQTT 前提のみ。

## 1. 実施条件（両側）

- 別ネットワーク・別 ISP の 2 台。同一サブネット/LAN では実 NAT 検証にならない。
- Release LTCG exe（`check_run_exe` 通過）。dev exe は判定に使わない。
- GPU GS（`pcsx2`）。CPU GS 禁止。
- `PortBase=25500`（seat1=25500/seat2=25501、peer は逆）。firewall preflight 通過。rule 追加は管理者操作・ユーザー承認事項。
- ホストが接続コードを生成し、参加側へ伝える。形式 `RoomId:secret`（secret 16 バイト hex）。secret は HMAC-SHA256 署名に使われ、公告の改竄・期限切れ・nonce 重複は拒否される（実装記録 `2026-12-30-secret-auth-implementation.md`）。secret 値はログ・記録・commit に出さない。
- 公告は per-seat トピック（`hokuto/room/<room>/<seat>/info`）で交換する。交換成功後に retain は削除される。

## 2. こちら側（ホスト）

1. 接続コードを生成する（`New-NatConnectionCode`）。RoomId を記録する（secret は記録しない）。
2. こちら側 seat（例 seat1）を起動する:
   - env で `PS2X_GGPO_NAT_MODE=stun-mqtt`、`PS2X_GGPO_STUN_SERVERS=stun.l.google.com:19302,stun.cloudflare.com:3478`、`PS2X_GGPO_MQTT_BROKER=broker.hivemq.com:1883`、`PS2X_GGPO_ROOM`、`PS2X_GGPO_ROOM_SECRET`、`PS2X_NAT_LOG=1` を設定する。`-NatMode` は `ggpo_nat` の未配線 stub を踏むため使わない。
   - `-PeerHost` は手動 peer として記録する。MQTT 公告が届けば runtime が `add_player` 宛先を上書きする。
3. 到達点 1（STUN）→ 2（MQTT）→ 3（パンチ）→ 4（GGPO）の順に記録する。

## 3. 相手側（参加）

1. こちら側から受け取った接続コードを入力する（`-NatRoomCode <code>`）。`:` 不在・secret 短・非 hex はランチャーが警告して無視する。
2. 同一の env・同一 broker・同一 RoomId で起動する。seat は逆（seat2）。
3. `-NatUpnp` は STUN 到達不能または `dest_dependent=1` の場合のみ試行する。現行 runtime は UPnP フォールバック未実装のため、試行しても成立を主張しない。

## 4. 到達点記録様式（各 seat・各行を分けて記入）

| 到達点 | PASS 証拠 | 記録項目 |
|---|---|---|
| STUN 応答 | `[nat:stun] ok=1` | server、observed ip:port、`dest_dependent`、観測 port と GGPO bind port の一致（port 保存型判定） |
| MQTT 交換 | `[nat:stun-mqtt] peer announcement seat=<n> -> <ip>:<port>` | broker、RoomId、相手 seat、公告 ip:port、受信時刻（JST） |
| ホールパンチ | 上記公告で `add_player` 宛先上書き後、`[ggpo:event] code=1000` | 宛先 ip:port、1000 到達時刻 |
| GGPO 接続 | `1001` → `1002` → `1003`、battle entry、`loop end`、exit 0 | 1001/1002/1003、battle entry frame、loop end frames、exit code |
| 品質（記録のみ） | latency、再接続、1004 出現有無 | ping/peer-stats、1004 時刻、再接続有無 |

## 5. 失敗時切り分け（順序）

1. preflight: exe gate、firewall、PortBase/peer 対の相互矛盾。
2. コード解析: `:` 不在・secret 不正はランチャー警告。無視された場合は RoomId 未設定。
3. STUN: `ok=0` は到達不能。`dest_dependent=1` は宛先依存 mapping の疑い。
4. MQTT: broker 到達不能・retain 公告なし。`no peer announcement` は交換失敗（manual peer 維持）。
5. ポート保存: STUN 観測 port と GGPO bind port が不一致ならパンチ前提不成立。
6. GGPO: 1000 未到達はパンチ未成立。1004 は切断（原因は別切り分け）。
7. 回線品質: latency/loss・再接続は性能主張に使わない。

## 6. 未確認（実 NAT のみ）

- NAT 種別（full/restricted/port-restricted/symmetric）ごとのパンチ有効性。
- 公開 STUN/MQTT broker の到達性、実回線 latency・再接続。
- UPnP フォールバックの成立（runtime 未実装・発動条件のみ確認済み）。
- secret 認証の公開 broker での実証。

## 7. firewall preflight（両側・設定変更は自己判断で実施しない）

- 実施主体: 両側とも。ランチャー起動時に `tools/run/check_ggpo_firewall.ps1 -PortBase <PortBase>` が read-only で自動実行される（`online_seat_launch.ps1`）。不足時は起動をブロックし、不足 rule の `New-NetFirewallRule` コマンドを表示する。スクリプト自体は firewall を変更しない。
- 確認項目（合格条件）:
  - Inbound / Allow / Enabled、Profile に Private を含む。
  - Protocol は UDP（Any-proto も可）。TCP のみでは不合格（GGPO は UDP）。
  - LocalPort は明示指定（`25500-25501` 等）。`LocalPort=Any` は不合格。
  - RemoteAddress はスコープ付き（`LocalSubnet` / CIDR / peer IP）。`Any` は不合格。
  - ネットワークプロファイルが Private 以外のインターフェースがある場合は警告（loopback は Windows Firewall の対象外）。
- 外部相手への適用時の注意: `LocalSubnet` は同一サブネットのみをカバーする。外部相手（別 ISP の公開 IP）は `LocalSubnet` ではカバーされないため、peer の公開 IP を RemoteAddress に含めるか、スコープをどう広げるかはユーザー判断事項。Public プロファイルへの拡大はしない（既定決定）。
- 実施手順:
  1. 両側で `PortBase`（既定 25500）を確定する。
  2. 両側で preflight を実行し、exit 0（OK）を確認する。exit 3（不足）なら、表示されたコマンドを管理者権限の PowerShell で実行する（ユーザー承認後）。
  3. ルール追加後、preflight を再実行して exit 0 を確認してから座席を起動する。
- 未確認: 外部相手の公開 IP に対する RemoteAddress スコープの最終形（ユーザー判断）。

## 8. 注意

- 公開 MQTT broker は平文 TCP（`broker.hivemq.com:1883`）。現行クライアントは TLS 未対応のため `:8883` は使えない。
- STUN 照会は `PS2X_GGPO_STUN_SERVERS`（複数・既定 Google+Cloudflare）を読む。
- 外部接続の実施はユーザーのタイミング。エージェントは勝手に外部へ接続しない。
