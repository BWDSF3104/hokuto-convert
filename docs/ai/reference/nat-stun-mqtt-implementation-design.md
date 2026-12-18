# 接続系実装の準備設計（STUN＋MQTT＋ホールパンチ＋UPnP・PingTester 方式・中継サーバ前提なし）

状態: **準備設計（実装ゲート待ち・コード変更なし・実 external 接続なし）**
作成: 2026-12-17（深夜監視モード・build 待ち並行作業2・ユーザー指示 2026-12-17 00:43 JST）
関連: 決定 `docs/ai/decisions/2026-12-16-external-connection-tonight-cancelled-stun-mqtt-premise.md`（前提訂正・中継サーバ前提にしない）／`docs/ai/reference/ggpo-rollback-design.md` §15.2（signaling 方式決定・PingTester 設計要素）／`docs/ai/tasks/2026-12-09-ggpo-online-stage.md`（PingTester 調査結論）／`docs/ai/reference/nat-traversal-design.md`（リレー方式・superseded・参考記録）
目的: 外部接続（インターネット対戦段）の接続方式を「Google STUN＋MQTT RoomId トピック retain 交換＋受信時ホールパンチ＋UPnP フォールバック（PingTester 方式）」で実装するための準備設計。既存 NAT コードへの接続点・設定 key・失敗時フォールバック・ログ項目・単体／loopback 検証計画まで具体化する。**中継サーバ前提にしない。実際の外部接続は行わない。**

## 1. 前提（確定・ユーザー決定 2026-12-16 22:39 JST）

- **外部アドレス取得**: Google STUN（`stun.l.google.com:19302`・RFC 5389 Binding Request → server-reflexive address＝公衆 IP:port）。
- **アドレス交換**: MQTT の RoomId トピック＋retain（後着も既存情報即取得・PingTester 方式 `pingtester/room/{roomId}/+/info` 購読＋`{roomId}/{senderId}/info` retain 送信構造を参考）。
- **接続**: 相手情報受信時ホールパンチ（PingTester 方式・ダミーパケットで NAT 経路開放）。
- **フォールバック**: UPnP ポートマッピング（PingTester 方式 `UPnPWanService`・STUN 失敗時）。
- **中継サーバ前提にしない**（nat_server.py 等の仲介サーバ用意しない）。Tailscale 不使用・仲介 VPS 不採用維持。
- **位置づけ（decision 明記）**: 本前提は「接続方式の前提訂正」であり、STUN＋MQTT＋ホールパンチ＋UPnP 方式の**実装着手ではない**。実装は実装ゲート待ち（明示指示まで着手しない）。**GGPO ソケット内部の制約をどう解消するか（ライブラリ改変・UPnP 主体・他）は実装時に判断**（§4）。
- **ユーザー決定 2026-12-17（主軸確定・推奨訂正）**: 接続方式の主軸は**ホールパンチング**（STUN＋MQTT RoomId 交換＋受信時ホールパンチ）。**UPnP 主体案（旧候補 B）は採用しない** — 理由は UPnP が非推奨の流れ（認証なしでポートを開けられるセキュリティ問題・一部機種で既定無効・CGNAT／二重 NAT で無効）にあり、ホールパンチングの方がルータ設定不要でユーザーフレンドリーなため。UPnP は当初決定どおり**フォールバックのみ**。§4 推奨はこれにより訂正済み（候補 B 撤回・本命＝候補 A ソケット公開＋共有 STUN・GGPO パッチ範囲 ~10-25 行を特定／ソース入手済 `scratch/ggpo_build_test`）。

## 2. 技術的制約（確認済・設計の核心論点）

- **PingTester の STUN はサーバソケット共有が必須**（PingTester [2026-04-18] 修正教訓: 別ソケット STUN は実通信と異なる NAT マッピングを生成 → 通知外部ポートと実通信ポート不一致）。
- **GGPO の UDP ソケットはライブラリ内部**（`ggpo_start_session` の localPort バインド・ソケットハンドル非公開）→ runner 側で PingTester 型の「サーバソケット共有 STUN」が**不能**。
- 別ソケット STUN は NAT マッピング不一致のリスク（PingTester 教訓）→ 直接採用は不可。
- → **インターネット対戦には GGPO ライブラリ改変（ソケット公開）または代替（UPnP 主体等）が必要**（ggpo-rollback-design.md §15.2・decision §25）。
- **同一 LAN 制約**: .104/.114 は外部 IP 一致 → PingTester 型自己識別（`ip == GIPStr` で相手エントリ登録スキップ・`MainProcess.cs:658`）が MQTT 自動交換をブロック（ユーザー明示の制約・ggpo-rollback-design.md §15.2）。
- **C++ 側 MQTT クライアント依存が重い**（PingTester は C#・MQTTnet。runner は C++・軽量の MQTT クライアント選定が必要）。
- GGPO ライブラリは `github.com/pond3r/ggpo`（ggponet.h・**MIT ライセンス**・ggpo-rollback-design.md:874）→ ライブラリ改変はライセンス上可能だが保守コスト大。

## 3. PingTester 方式の設計要素（記録済・ggpo-rollback-design.md §15.2 / ggpo-online-stage.md:82-89）

- **MQTT signaling**（SignalingService.cs）: broker = HiveMQ パブリック（`broker.hivemq.com:8883` TLS）／トピック = 購読 `pingtester/room/{roomId}/+/info`・送信 `pingtester/room/{roomId}/{senderId}/info`（retain=true で後着も既存情報即取得）／senderId = MachineName_MAC 固定（再起動後も retain 上書き可能）／JSON {sender, name, port_info}／QoS1／切断時空ペイロードで retain クリア／接続リトライ（retryCount・間隔 ms）。
- **STUN**（StunClient.cs + UdpPingServer.GetExternalEndPointAsync）: RFC 5389 Binding Request/Response（Magic Cookie 0x2112A442・XOR-MAPPED-ADDRESS 優先）／サーバ = stun.l.google.com:19302・stun1・stun.cloudflare.com:3478／**サーバソケット共有が必須**／複数サーバ照会で外部ポート一致確認 → **Symmetric NAT 検出**（不一致 = hole punching 機能せず）。
- **フロー**（MainProcess.StartWaitPing）: ① UDP エコーサーバ起動（port 0 → OS 自動割当・0.0.0.0 バインド）→ ② サーバソケット経由 STUN（失敗時 UPnP フォールバック・`UPnPWanService` ポートマッピング + グローバル IP 取得）→ ③ MQTT 接続・購読（サーバ起動後 = retain 受信時 Punch 確保）→ ④ 外部 endpoint 送信 → 受信時: 自己識別（外部 IP 一致無視）→ エントリ追加 → **ホールパンチ**（`Punch`: ダミーパケット x3 で NAT 経路開放）→ UDP ping 計測。
- 参照実装: `C:\Users\fujim\source\repos\PingTester`（C#・ユーザー明示参照・読み取りのみ）。

## 4. STUN ソケット制約の解消候補（実装時に判断・トレードオフ）

decision §25 は「GGPO ソケット内部の制約をどう解消するかは実装時に判断」と明記。候補:

- **A. GGPO ライブラリ改変（ソケット公開）＋サーバソケット共有 STUN**: GGPO の UDP ソケットハンドルを公開し、runner が共有 STUN（PingTester 忠実）＋複数サーバ照会 Symmetric NAT 検出を実現。
  - 得るもの: PingTester 方式に忠実（STUN 主体・handoff 前提どおり）。Symmetric NAT 検出も共有ソケットで正確。MIT license で改変可。
  - 失うもの・コスト: サードパーティライブラリ改変（保守コスト・upstream 追従）。GGPO 内部（udp_proto/p2p）への影響範囲の解析要。重く、リグレッションリスク。
- **B. UPnP 主体（グローバル IP＋GGPO ポートマッピング）＋MQTT＋ホールパンチ（**2026-12-17 撤回・不採用** — UPnP はフォールバックのみ・§4 訂正参照）**: UPnP IGD で GGPO バインドポート（例 25500）をマッピング＋グローバル IP 取得 → 「接続可能外部アドレス」を確保 → MQTT RoomId retain 交換 → 受信時ホールパンチ。STUN（別ソケット）と手動交換はフォールバック。
  - 得るもの: GGPO ライブラリ改変**不要**（最軽・サードパーティ非接触）。UPnP がポートマッピングを確保 → 外部ポート＝内部ポート（PingTester 別ソケット**ポート**不一致教訓を回避）。MQTT＋ホールパンチ前提と整合。
  - 失うもの・リスク: ルータの UPnP サポート依存（**未確認・実測要**）。handoff の「STUN 主体」文言から changes（STUN がフォールバック格下げ）→ **ユーザー判断要**。Symmetric NAT 検出が不可（UPnP は NAT 種別を問わずマッピング要求 → Symmetric NAT でもポート保存型なら成立・非保存型なら不可）。
  - 前提: ルータ UPnP 対応（未確認 §10）。
- **C. 別ソケット STUN（外部 IP のみ）＋UPnP（ポートマッピング）＋MQTT＋ホールパンチ**: STUN は外部 IP 取得に使い（外部 IP は同一ルータならソケット横断で同一のが通常・**未確認**）、ポートは UPnP が確保 → ポート不一致を回避。
  - 得るもの: 「STUN 主体（IP 取得）」文言と両立。ポートは UPnP 確保で不一致回避。
  - 失うもの・リスク: B と同上（UPnP 依存・STUN 主体文言との緊張）。外部 IP のソケット横断一意性は未確認。STUN と UPnP の二系統で複雑化。
- **D. 別ソケット STUN 主体（ポート不一致リスク許容）＋UPnP フォールバック**: handoff 文言に最も忠実だが、PingTester [2026-04-18] 教訓（別ソケット STUN ポート不一致）を正面に受ける。
  - 得るもの: 「STUN 主体」文言忠実。ライブラリ改変不要。
  - 失うもの・リスク: **ポート不一致でホールパンチ targets 誤**（既知の落とし穴）。非推奨。

**【訂正 2026-12-17・ユーザー決定】推奨は A（GGPO ライブラリ改変＝ソケット公開＋サーバソケット共有 STUN＋MQTT RoomId 交換＋受信時ホールパンチ）を本命とし、UPnP・手動交換はフォールバックのみとします。以前の推奨 B（UPnP 主体）は撤回します。** 理由は、ユーザーが接続方式の主軸をホールパンチング（STUN＋MQTT＋受信時ホールパンチ）と確定し、UPnP 主体案は採用しないためです。UPnP は非推奨の流れ（認証なしでポートを開けられるセキュリティ問題・一部機種で既定無効・CGNAT／二重 NAT で無効）にあり、ホールパンチングの方がルータ設定不要でユーザーフレンドリーなためです。UPnP は当初決定どおりフォールバックのみ（§7 失敗時フォールバック）。
- **GGPO ライブラリパッチ範囲（特定済・ソース入手済 `scratch/ggpo_build_test`＝pond3r/ggpo clone・MIT・読み取りのみ）**: UDP ソケットは `Udp::_socket`（`udp.h:52`・protected member）・`CreateSocket(bind_port, retries)`（`udp.cpp:11-37`・SO_REUSEADDR/SO_DONTLINGER・bind リトライ）で生成・`Udp::Init`（`udp.cpp:60-72`）で bind。backend `Peer2PeerBackend` が `Udp _udp` メンバ保持（`p2p.h:60`・`Udp::Callbacks` 実装）。public API は `ggponet.h`（`ggpo_start_session`:322・opaque `GGPOSession`:39）。**ソケット公開の最小パッチ**＝layer 別 accessor 追加: `udp.h` `Udp::GetSocket()`（~1-2 行）→ `p2p.h/cpp` backend accessor（`_udp.GetSocket()`・~2-5 行）→ `ggpo.cpp` session→backend 経路（~5-10 行）→ `ggponet.h` public API 宣言 `ggpo_get_socket`（~2-5 行）＝**合計 ~10-25 行（additive・既存挙動不変）**。upstream 追従コスト低（小 additive パッチ・再適用容易）。リグレッションリスク低（accessor 追加のみ・既存 sync/network 経路非接触）。runner は公開ソケットで PingTester 忠実の共有 STUN＋複数サーバ照会 Symmetric NAT 検出を実施（STUN クライアントは runner 側で元々必要）。
- **STUN 補助 API 代替案**: GGPO 内部に STUN クライアント実装（`ggpo_stun(session, server, result)`・`_udp._socket` 共有・新 stun.cpp/h ~100-150 行＋ggpo.cpp 配線）。ソケット公開より作業大だがソケット内部を保持できる。runner は STUN クライアントが必要となるため、**ソケット公開（~10-25 行）＋runner 側 STUN の方が軽い**。
- 推奨が変わる条件: GGPO ライブラリ改変が却下される場合（upstream／保守懸念）→ UPnP 主体（撤回した旧候補 B）または別ソケット STUN（候補 D・ポート不一致リスク）へ退避。ルータ NAT 種別・外部 IP 一意性・GGPO ソケット実外部ポートは**いまだ未確認**（§10）・実装前に実測／確認が必要。

## 5. 既存 NAT コードとの関係（接続点）

- **`runner_sources/runner/ggpo_nat.h`（＋ggpo_nat.cpp・unity 除外 TU）**: rendezvous（リレーサーバ）方式＝**旧前提（superseded・中継サーバ用意しない・decision 2026-12-16）**。
  - 構造: `ggpoNat::Mode`（Off/Punch/Relay/Auto）・`Config`（mode/server/room/punchTimeoutMs/resolveTimeoutMs）・`Result`（peerIp/peerPort/peerGgpoPort/relayIp/relayPort）・`configFromEnv()`（`PS2X_GGPO_NAT`/`_SERVER`/`_ROOM`/`_PUNCH_TIMEOUT_MS`/`_NAT_RESOLVE_TIMEOUT_MS`）・`resolve()`（rendezvous 制御ポート JOIN・ブロック）。
  - 新方式との関係: **Relay モードは廃止**（中継サーバなし）。Config/Result の構造（peer エンドポート・room・timeout）は参考／拡張可能。`resolve()`（rendezvous JOIN）は MQTT 交換＋STUN／UPnP＋ホールパンチに置換。Mode は Off（手動）/Punch（-hole punch）/UPnP 系に再設計（Relay/Auto は廃止または別名）。
- **`main.cpp`:412-433（vendor/unified・scratch/vendor_unified）**: 手動交換 `PS2X_GGPO_PEER=IP:Port` ＋ `PS2X_GGPO_SEAT=1|2` ＝**現行第一步**（LAN/loopback 検証用）。MQTT/STUN は延期コメント（412-416: same-LAN 自己識別ブロック・C++ MQTT 依存重・GGPO ソケット library-internal）。
  - **接続点**: 手動交換パース（419-433）の後、env ゲートで STUN/MQTT/UPnP/ホールパンチ経路を追加。手動交換（`PS2X_GGPO_PEER` 設定時）はフォールバック＋loopback 検証として保持。`ggpo_start_session` の localPort バインド（GGPO ソケット）はライブラリ内部 → UPnP マッピング対象ポートとして内部ポート番号（25500 系・`PS2X_GGPO_PORT`）を使用。
- **`docs/ai/reference/nat-traversal-design.md`**: リレー方式設計（superseded・参考記録）。新方式では使用しない。
- **seat AUTO 交渉（`docs/ai/reference/seat-auto-negotiation-design.md`・並行作業3）**: NAT hole punching／relay 経由でも seat 交渉が成立するか経路別解析済（punch/auto はサーバ交渉案 A で成立・handoff 設計）。新方式（中継なし・MQTT）では seat 交渉の経路が別途必要（MQTT RoomId 内での seat 割当交渉案・未設計）。

## 6. 設定 key（提案・env 命名は既存 PS2X_GGPO_* 準拠）

**新規（提案）**:
- `PS2X_GGPO_NAT_MODE`: `off`（既定・手動交換）／`punch`（**主軸**・共有 STUN＋MQTT＋ホールパンチ・候補 A・GGPO ソケット公開パッチ要・ユーザー決定 2026-12-17）／`upnp`（**フォールバックのみ**・UPnP ポートマッピング）／`stun`（別ソケット STUN・リスク許容・非推奨 D）— 旧 `PS2X_GGPO_NAT`（Off/Punch/Relay/Auto）を置換（Relay 廃止）。**旧候補 B「upnp 主体」は廃止（upnp はフォールバック格）**。
- `PS2X_GGPO_STUN_SERVER`: 既定 `stun.l.google.com:19302`（カンマ区切り複数サーバ＝Symmetric NAT 検出・候補 A/C 用）。
- `PS2X_GGPO_MQTT_BROKER`: 既定 `broker.hivemq.com:8883`（TLS・参考値・実運用はユーザー環境次第）。
- `PS2X_GGPO_MQTT_ROOM`: RoomId（両 seat 同一・手動交換の RoomId 対応）。
- `PS2X_GGPO_MQTT_SENDER_ID`: 既定 MachineName_MAC（固定・retain 上書き・PingTester 方式）。
- `PS2X_GGPO_UPNP`: UPnP 使用 enable/disable（UPnP は**フォールバックのみ**・候補 B 撤回 2026-12-17・失敗時フォールバックのため既定 on）。

**既存（保持・フォールバック＋loopback 検証）**:
- `PS2X_GGPO_PEER=IP:Port`（手動交換・fallback）。
- `PS2X_GGPO_SEAT=1|2`。
- `PS2X_GGPO_PORT`（GGPO バインドポート・既定 25500 系・UPnP マッピング対象）。
- `PS2X_GGPO_CONNECT_TIMEOUT_MS`（接続ゲート・既定 30000・ggpo-rollback-design.md §15.4）。
- settings.ini `[nat]` セクション（`docs/ai/decisions/2026-12-15-config-nat-section-added.md`・launcher 保存対象）: 新 env と整合させる（launcher `--print-env`/settings.ini  managed keys）。

## 7. 失敗時フォールバック（提案）

- **STUN 失敗**（タイムアウト・サーバ到達不能）→ UPnP ポートマッピング（グローバル IP 取得＋ポートマッピング）→ UPnP 失敗 → 手動交換（`PS2X_GGPO_PEER`）案内またはエラー終了。
- **MQTT 失敗**（broker 到達不能・購読失敗）→ 手動交換案内またはエラー終了（自動交換は retain 経路のみのため、MQTT 断は自動交換不能）。
- **Symmetric NAT 検出**（複数サーバ照会不一致・候補 A/C のみ）→ hole punching 不能 → UPnP（ポート保存型なら成立可能性・未確認）または手動交換 → 両方失敗ならエラー終了（通知・中継サーバ none のためリレーフォールバックなし）。
- **ホールパンチ失敗**（sync タイムアウト・`PS2X_GGPO_CONNECT_TIMEOUT_MS` 超過）→ UPnP 再試行または手動交換案内。
- **同一 LAN 自己識別ブロック**（.104/.114 外部 IP 一致）→ private IP variant 検出（peer が同一サブネットなら private IP で直接交換・自己識別スキップ回避）または手動交換（ユーザー制約記録済み・ggpo-rollback-design.md §15.2）。
- **UPnP 非対応ルータ**（UPnP フォールバック失敗・候補 B 撤回 2026-12-17）→ 主軸候補 A（ホールパンチ＋共有 STUN）は UPnP 不要のため影響なし → 手動交換。

## 8. ログ項目（提案・観察用・env ゲート既定 OFF）

- `[nat:stun]` server／observed 外部 IP:port／複数サーバ照会一致結果／Symmetric NAT 検出。
- `[nat:upnp]` gateway 取得／外部 IP／ポートマッピング結果（外部:内部ポート）／失敗理由。
- `[nat:mqtt]` broker 接続状態／購読トピック／送信トピック／retain 受信（peer endpoint）／自己識別スキップ／senderId。
- `[nat:punch]` ホールパンチ target 外部 IP:port／ダミーパケット数／sync 結果（GGPO_EVENTCODE_RUNNING）。
- `[nat:fallback]` 失敗理由／フォールバック経路（UPnP/手動）／エラー終了理由。
- env ゲート: `PS2X_NAT_LOG=1`（または既存 `PS2X_ONLINE_INPUT_LOG` 系流用）／既定 OFF＝ゼロオーバーヘッド（buffered 書込・KI-46 パターン）。

## 9. 単体／loopback 検証計画（実 external 接続なし・ユーザー制約）

- **STUN 単体**: ローカル mock STUN サーバ（UDP エコー＋RFC 5389 Binding Response 生成・XOR-MAPPED-ADDRESS）→ Binding Request/Response パース＋複数サーバ照会（Symmetric NAT 検出ロジック）を単体検証。**実 STUN サーバ（stun.l.google.com 等）には接続しない**（実 external 接続なし）。
- **MQTT 単体／loopback**: ローカル MQTT broker（mosquitto ローカルまたは mock）→ RoomId トピック購読／retain 送信／受信＋自己識別＋固定 senderId を検証。**public broker（HiveMQ）には接続しない**。
- **ホールパンチ loopback**: 同一マシン 2 プロセス（loopback・port 25500/25501・seat 1/2）→ ダミーパケット＋sync（GGPO_EVENTCODE_RUNNING）検証（既存 `docs/ai/tmp/ggpo_p2p_local2.ps1` パターン・ggpo-rollback-design.md §15.4）。loopback は NAT 越えでないため NAT Traversal 自体は検証しない（接続ゲート＋frame ループ＋desync 0 のみ）。
- **UPnP 単体**: mock UPnP ゲートウェイ（SSDP レスポンス）でポートマッピング要求／取得ロジックを検証。実ルータへのポートマッピング実測はルータ対応必要（未確認・読み取りのみ確認可）。
- **統合（外部接続なし）**: 手動交換（`PS2X_GGPO_PEER`）loopback E2E（既存検証）＋STUN/MQTT mock loop → 接続ゲート（RUNNING）＋frame ループ完走＋desync 0。
- **実 external 接続テスト**: **実施しない**（ユーザー制約・handoff「外部接続テスト時期はユーザー決定」）。firewall 承認・ルータ NAT 種別確認は今後の実施時にユーザー判断。

## 10. 未確定一覧（何が分れば確定するか）

1. **GGPO ライブラリ（pond3r/ggpo・MIT）のソケット公開可能性／API — 解消済（ソース入手済 `scratch/ggpo_build_test`・読み取りのみ）**: library ソース読取済 — UDP ソケットは `Udp::_socket`（`udp.h:52`・protected）・backend `Peer2PeerBackend` が `Udp _udp` 保持（`p2p.h:60`）・public API ggponet.h（`ggpo_start_session`:322）。ソケット公開の最小パッチ＝layer 別 accessor（udp.h→p2p→ggpo.cpp→ggponet.h・**~10-25 行 additive・低リスク**・§4 特定済）。候補 A の実現性は**確定**。残るはライブラリ改変の受け入れ可否（ユーザー実装時判断・upstream 追従）＋ルータ NAT 種別／GGPO ソケット実外部ポートの未実測（§10-2/6）。
2. **ユーザーのルータ NAT 種別（full/restricted cone/symmetric）**: ルータ管理ページ（読み取り）または実測 → ホールパンチング（候補 A＝主軸）の実現性を確定。Symmetric NAT なら hole punching 不能（port 保存型なら成立可能性は別）。
3. **別ソケット STUN の外部 IP ソケット横断一意性**: 同一ルータで別ソケット STUN の外部 IP が同一か（ポートは不一致既知・IP は通常同一だが未確認）→ 候補 C の前提を確定。
4. **C++ MQTT ライブラリ選定（依存重さ）**: 軽量 MQTT クライアント（mosquitto C ライブラリ・embed 等） evaluating → MQTT 経路のコスト／移植性を確定。
5. **同一 LAN 自己識別ブロックの解消（private IP variant）**: PingTester `MainProcess.cs:658` ロジック参照＋private IP 交換設計（同一サブネット検出→private IP 直接交換）→ .104/.114 検証経路を確定。
6. **GGPO ソケットの実外部ポート（ポート保存確認）**: 実測（STUN 比較またはルータ確認）→ hole punch target の外部ポート確定（候補 A/C/D は実測要）。

## 11. 位置づけ（別トラック・主線との関係）

- 本設計は**準備のみ**（コード変更なし・実 external 接続なし）。実装は実装ゲート待ち（明示指示）＋主線区切り後（ソース同一性保持・ユーザー制約 2026-12-17 00:43）。
- リレーサーバ方式（`ggpo_nat.h` rendezvous＋`nat-traversal-design.md`）は **superseded**（中継サーバ用意しない・decision 2026-12-16）。ただし Config/Result 構造・手動交換（`PS2X_GGPO_PEER`）はフォールバック＋loopback 検証経路として保持。
- 実装順序案（実装時・ユーザー判断・**2026-12-17 訂正・主軸＝ホールパンチング**）: ① GGPO ソケット公開パッチ（~10-25 行・受け入れ可否はユーザー判断・upstream 追従低コスト）→ ② ルータ NAT 種別確認（読み取り／実測・ホールパンチング可否＝ポート保存型判定を左右）→ ③ runner 側共有 STUN＋MQTT＋ホールパンチ実装（mock 単体検証・外部接続なし）→ ④ loopback 統合 → ⑤ 実 external 接続テスト（ユーザー決定時期・firewall 承認）。**UPnP はフォールバック経路（主軸ではない）**。
- 乖離機構(i)修正（並行作業1・`divergence-mechanism-i-fix-design.md`）と接続系（本設計）は別トラック。両とも実装ゲート待ち・主線区切り後。

## 12. 外部テスト準備チェックリスト（2026-12-19 具体化・**実施しない**・実施タイミングはユーザー判断）

**A. 実装受け入れ前提（ユーザー判断・未承認）**:
- [ ] GGPO ソケット公開パッチ（~10-25 行 additive・§4 候補 A）の受け入れ可否（upstream 追従・保守コスト）。
- [ ] C++ 軽量 MQTT ライブラリ選定（mosquitto C 等・§10-4）。

**B. 環境・実測前提（§10 未確定の解消）**:
- [ ] ルータ NAT 種別確認（full/restricted cone vs symmetric・§10-2・読み取り／実測）。symmetric なら hole punching 不能（port 保存型なら成立可能性は別）。
- [ ] GGPO ソケット実外部ポート（ポート保存確認・§10-6）＝hole punch target 確定。
- [ ] STUN 到達性（stun.l.google.com:19302・複数サーバ照会・Symmetric NAT 検出）。
- [ ] MQTT broker（public HiveMQ `broker.hivemq.com:8883` または自前）・RoomId トピック retain 交換動作。
- [ ] 両側ノード（.104/.114 または外部 2 ノード）・firewall 承認（UDP インバウンド・§9 注記: loopback は非フィルタ・外部は Private プロファイル要）。
- [ ] UPnP ルータ対応確認（**フォールバックのみ**・主軸ではない・§10 未確認）。

**C. 実施手順（タイミングはユーザー判断・本設計では実行しない）**:
1. 両 seat に STUN（共有ソケット・§3 フロー①-②）→ 外部 endpoint 取得（失敗時 UPnP フォールバック）。
2. MQTT 接続・RoomId 購読＋retain 送信（後着も即取得）。
3. 受信時自己識別（同一 LAN は private IP variant・§10-5）→ hole punch（ダミーパケット x3）。
4. 接続ゲート `GGPO_EVENTCODE_RUNNING` 待ち → frame ループ。

**D. 判定基準（事前固定）**:
- [ ] 接続確立（RUNNING）＋frame ループ完走（target frames 到達）。
- [ ] desync 0（state-checksum 一致・rate 1.0・drift 0・entry hash 一致）。
- [ ] フォールバック経路のログ（`[nat:fallback]`）が失敗理由を記録。
- [ ] Symmetric NAT 検出時（複数サーバ照会不一致）は hole punching 不能を報告し UPnP/手動へ退避（自動続行しない）。

**note**: 実施しない（ユーザー制約・handoff「外部接続テスト時期はユーザー決定」）。本チェックリストは実施時の準備＋判定基準の事前固定のみ。

### E. 相手ノート PC 側手順（2026-12-19 具体化・実施しない）

1. **exe 同一性**: .104 と同一ソースの judge/release LTCG exe（sidecar manifest・SHA256 両側一致）。settings.ini・controller_map.ini も同一内容。
2. **ネットワーク**: UDP アウトバウンド許可（hole punch 送信側）・インバウンドは punch 成功後（firewall Private プロファイル・§9 注記）・STUN/MQTT 宛先到達。
3. **MQTT**: broker 到達（HiveMQ 8883 TLS または自前）・RoomId トピックの subscribe＋retain 送信有効（後着 seat も即取得）。
4. **STUN**: stun.l.google.com:19302 到達（複数サーバ照会・symmetric 検出用）。
5. **入力**: 相手側はメニュー操作（VS 2P 選択）または auto-op。**charselect-sync（LOCAL phase）は両 seat の seat role 確定が前提**（seat 交渉なし設計＝クライアント宣言・§11）・seat/port 宣言を事前一致させる。
6. **ログ**: 相手側 err/out log の回収 path と保持（判定 D の desync 0・fallback log 照合に要）。

### F. 失敗時の切り分け（2026-12-19 具体化・実施しない）

| 症状 | log marker | 切り分け | 次action |
|---|---|---|---|
| 外部 endpoint 取得失敗 | [nat:stun] fail | UDP アウトバウンド／STUN サーバ到達 | サーバ変え・firewall 確認 |
| MQTT 接続失敗 | [nat:mqtt] fail | broker 到達／TLS／port（8883/1883） | broker 変更・port 確認 |
| RoomId 相手情報受信なし | topic 空 | RoomId 不一致／retain 無効 | RoomId 照合・retain 有効化 |
| endpoint あり punch 失敗 | punch trial log | NAT 種別（複数サーバ不一致＝symmetric）／GGPO ソケット実ポート保存 | symmetric なら hole punch 不能報告→UPnP/手動退避（自動続行しない・§12-D） |
| RUNNING 未到達 | GGPO_EVENTCODE_RUNNING 欠 | ソケット公開パッチ未適用／port 不一致／firewall | パッチ確認・port 照合 |
| 接続後 desync | state-checksum 乖離 | rollback 回数／entry hash／input 乖離 | §12-D 判定基準に従い記録・rollback は入力乖離用 |

### G. UPnP フォールバック確認（2026-12-19 具体化・実施しない・フォールバックのみ主軸ではない）

- [ ] ルータ IGD（UPnP）有効確認・mapping 作成 log（[nat:upnp] map ok）取得。
- [ ] mapping 妥当性: 外部 port → 内部 seat port の対応確認（GGPO 実ポート保存と整合）。
- [ ] fallback 発火条件: STUN 失敗／punch 失敗時に [nat:fallback] が理由付きで記録されること。
- [ ] 手動 fallback（PS2X_GGPO_PEER 手動交換・§5）がフォールバック経路として利用可能こと。
- [ ] symmetric NAT 検出時は自動続行せず UPnP/手動退避を報告すること（§12-D 遵守）。
