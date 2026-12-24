# ランチャー正式 NAT 越え対戦 UI 設計（2026-12-24・並行作業・設計のみ）

状態: **設計（実装は設計確定後・ユーザー判断を経てから開始）**
前提: `nat-hole-punch-implementation-design-2026-12-24.md`（NAT 実装設計）／
`nat-stun-mqtt-implementation-design.md`（2026-12-17 準備設計）／
既存ランチャー `tools/launcher/Launcher.cs`（C# WinForms・CLI・
settings.ini 管理）／`tools/run/online_seat_launch.ps1`。
本書は UI 設計であり、NAT 実装側の挙動を変更しない。

## 1. 対戦フロー全体

### 1.1 ホスト（部屋作成）

1. ランチャーで Online を選択し「接続方法＝ホールパンチ（インターネット）」を選択。
2. 「部屋を作成」を押すと、ランチャーが Room コードを生成し表示する
   （§1.3 の形式）。runner は `PS2X_GGPO_NAT_MODE=punch` で起動し、
   STUN 取得 → MQTT retain 送信の順に進む。
3. UI ステータス: `STUN 取得中…` → `相手を待機中（コード: XXXXXXXX）`
   → 相手が現れると `ホールパンチング中…` → `接続確立` → 対戦開始。
4. 接続確立後、ランチャーは runner の起動を待機する（既存の NoWait
   以外の挙動を維持）。切断時は §1.4。

### 1.2 参加（相手の部屋へ参加）

1. ランチャーで Online を選択し「接続方法＝ホールパンチ（インターネット）」。
2. 相手から受け取った接続コードを「参加コード」欄に貼り付ける
   （コピー＆ペーストが基本・手入力も可）。
3. 「参加」を押すと runner が起動し、STUN → MQTT 購読 → retain 受信
   （相手の外部エンドポイント）→ ホールパンチ（同時送信 x3）→
   `GGPO_EVENTCODE_RUNNING` 到達で対戦開始。
4. 相手がまだ retain を出していない場合は「相手を待機中」表示のまま
   購読を維持する（retain が来たら自動でパンチ開始）。

### 1.3 接続コードの形式

- **推奨**: 8 文字の Base32（0,1,O 混同回避の文字集合・大文字・ハイフン
  区切り `XXXX-XXXX`）。RoomId はコードから決定的に導出する
  （SHA-256 の先頭 16 バイトの hex またはそのまま Base32 復号）。
  短く・読み上げ可能・コピー＆ペーストが基本。
- 代替案: 6 文字の単語＋数字（例 `HOKUTO-42`）— 読み上げは容易だが
  衝突確率が高く、MQTT retain の誤爆（別部屋との衝突）リスクがある。
- 代替案: QR コード表示 — コピー＆ペースト不要だがモバイル前提が強く、
  デスクトップ対戦の主用途には過剰。
- 接続コードは RoomId のみを運ぶ（外部 IP:port は MQTT retain で交換）。
  IP をコードに含めると STUN 前に決まらないため不可。
- **判断点**: 形式（8 文字 Base32 推奨／単語＋数字／QR）。

### 1.4 接続状態表示

ランチャーは runner の err log をテールし、`[nat:*]` 行を UI 状態に
マッピングする（§2.2 の契約）。状態一覧:

| UI 表示 | トリガ（runner ログ） |
|---|---|
| STUN 取得中… | `[nat:stun]` 未到達・runner 起動直後 |
| 相手を待機中（コード表示） | `[nat:stun] ok=1`・retain 送信済み・相手未検出 |
| ホールパンチング中… | 相手 retain 受信（`[nat:mqtt]`）後 |
| 接続確立 | `GGPO_EVENTCODE_RUNNING` 相当の確立行（既存 `[ggpo:event] code=1003` 等） |
| 失敗: 理由 | `[nat:fallback]` 行（理由コード付き）／runner 非ゼロ終了 |
| 対戦中 | loop end 以前・runner 稼働中 |
| 終了 | `[online] loop end`／runner 終了 |

- 状態は UI のステータス行＋色（待機=グレー／成功=緑／失敗=赤）に
  表示し、失敗時は理由文をそのまま表示する（§3）。

### 1.5 切断・再接続

- 対戦中の切断（`code=1004` DISCONNECTED）: ランチャーは「接続が
  切断されました。対戦を終了します」と表示し、runner の終了を待つ。
  自動再接続はしない（rollback 対戦の再入場は設計外・判断点）。
- 接続確立前の切断（相手が離脱）: 「相手が退出しました。再試行しますか」
  と問い合わせる（再試行は同一コードで再起動）。
- **判断点**: 切断後の自動再接続（同一コードで自動再試行）の要否。
  推奨: しない（対戦開始前の離脱のみ手動再試行・対戦中は終了）。

## 2. NAT 実装側とのインターフェース

### 2.1 ランチャーが渡すパラメータ（既存 env マップの拡張）

| env | 意味 | 既定 |
|---|---|---|
| `PS2X_GGPO_NAT_MODE` | `off`（直接）／`punch`（ホールパンチ主軸）／`upnp`（フォールバック明示） | `off` |
| `PS2X_GGPO_MQTT_ROOM` | 接続コードから導出した RoomId | — |
| `PS2X_GGPO_STUN_SERVERS` | カンマ区切り STUN サーバ一覧 | `stun.l.google.com:19302,stun.cloudflare.com:3478` |
| `PS2X_GGPO_MQTT_BROKER` | MQTT broker（TLS 8883 既定） | `broker.hivemq.com:8883` |
| `PS2X_GGPO_STUN_TIMEOUT_MS` | STUN タイムアウト | 2000 |
| `PS2X_NAT_LOG` | `[nat:*]` ログ出力 | `1`（NAT モード時のみ） |
| `PS2X_GGPO_PEER` | 直接モード専用（既存） | — |

- settings.ini 管理キー追加: `nat.mode`（既存・値を `punch`/`upnp` に
  拡張）、`nat.room`（既存・コード由来の RoomId）、`nat.stun_servers`、
  `nat.broker`。旧 `nat.server`（rendezvous/relay 仲介サーバ）は
  punch 選択時は無視・既存ファイル互換のため残置。
- CLI 側にも `--nat-mode`／`--room-code`／`--stun-servers`／`--mqtt-broker`
  を追加（既存 `--nat-server` は後方互換で残置・punch では未使用）。

### 2.2 ゲーム側から返る状態・エラーコード

- 状態: runner err log の `[nat:stun]`／`[nat:mqtt]`／`[nat:punch]`／
  `[nat:upnp]`／`[nat:fallback]`（設計書 §5 の契約）＋既存の
  `[ggpo:event] code=1000→1003`／`[online] loop end`。
- エラーコード: `[nat:fallback] reason=<code>` を固定の列挙にする
  （`stun_failed`／`mqtt_failed`／`symmetric_nat`／`punch_timeout`／
  `upnp_failed`／`no_peer`／`peer_left`）。ランチャーはコードから
  ユーザー向け文言を引く（§3）。新しいコードは設計書に追記してから
  実装する。
- 終了コード: runner の exit code（0=正常終了・非ゼロ=異常終了）で
  既存の `result=success` 判定を維持する。

### 2.3 ログの出し分け

- `PS2X_NAT_LOG=1` のときのみ `[nat:*]` を stderr に出す（既定 OFF・
  性能影響なし）。ランチャーは NAT モード選択時のみ `PS2X_NAT_LOG=1`
  を渡す。
- ランチャーの UI ログウィンドウには `[nat:*]` 行をそのまま表示し、
  失敗時は `collect_failure_logs.ps1` で回収できる形を維持する。

## 3. 失敗時のユーザー向け表示

- **対称 NAT**: 「お使いの回線は対称 NAT のため、ホールパンチングでは
  接続できません。UPnP を試します（ルータの追加設定は不要です）」と
  表示し、UPnP の結果を待つ。UPnP 失敗時は「この回線では自動接続
  できません。相手の公開 IP:ポートを直接入力してください（手動接続）」
  とし、直接モードへの切替ボタンを出す。
- **STUN 失敗**: 「外部アドレスの取得に失敗しました。ネットワーク接続
  を確認して再試行してください」→ UPnP 自動試行の結果を表示。
- **MQTT 失敗**: 「部屋サーバに接続できませんでした。Room コードと
  ネットワーク接続を確認してください」。
- **相手未検出**: 「相手がまだ部屋に入っていません。接続コードを
  相手に共有してください」（待機継続・タイムアウトで終了案内）。
- **ポート開放を要求しない方針との整合**: UI には「ルータ設定・ポート
  開放は不要です」と明記し、手動ポート開放の案内は出さない。
  UPnP はフォールバックのみで、成功しても GGPO ポートのみ・
  セッション終了時にマッピングを削除する旨を実装側で担保する。

## 4. 既存ランチャーとの統合方法

- 既存の Online グループボックスを拡張する: 「接続方法」コンボ
  （直接 IP ／ ホールパンチ（インターネット）／ UPnP（フォールバック））
  ＋「部屋コード」入力欄（ホスト時は生成表示・参加時は貼り付け）＋
  ステータス行。既存の Peer IP／Port／Seat／FrameDelay は直接モード
  時のみ有効化し、既定は直接モードのまま（既定経路を壊さない）。
- `LauncherCore` の env マップ構築は既存の `NatAuto` 分岐を
  `NatMode` 列挙に置換する（`auto`/rendezvous は廃止・`nat.server`
  は後方互換で残置）。`DesiredIni`／`Prefill` も同列挙に追随する。
- CLI は `--nat-mode punch --room-code XXXX-XXXX` の形で追加し、
  GUI と同一の env マップを生成する。
- Offline への影響なし。loopback／LAN 対戦は直接モードのまま
  （`PS2X_GGPO_PEER` 手動交換・既存の attempt 6 経路を維持）。

## 5. 実装計画（設計確定後・ユーザー判断を経てから開始）

1. runner 側: MQTT 交換＋ホールパンチ同時送信＋UPnP フォールバック
   （NAT 実装設計 §8 の stage 3–4・env ゲート既定 OFF）。
2. ランチャー側: 接続方法コンボ・部屋コード生成／入力・
   ステータス表示（log テール）・settings.ini 新キー。
3. 検証: loopback／LAN で接続ゲート＋frame ループ完走＋desync 0
   （mock STUN／ローカル broker のみ・実外部接続なし）。実 NAT
   環境での確認は未確認として明記する。

## 6. 判断材料（選択肢・推奨・理由）

| 論点 | 選択肢 | 推奨 | 理由 |
|---|---|---|---|
| 接続コード形式 | 8 文字 Base32／単語＋数字／QR | **8 文字 Base32** | コピー＆ペーストが基本・衝突確率低・読み上げ可能 |
| 状態通知 | log テール／status ファイル | **log テール** | runner への新規プロトコル追加が不要・既存ログ回収と一貫 |
| 切断後の再接続 | 自動再試行／手動のみ | **手動のみ** | 対戦中の再入場は rollback 設計外・誤動作防止 |
| UPnP の自動試行 | Symmetric 検出時に自動／手動ボタン | **自動試行** | ルータ設定不要の方針を維持・失敗時に手動へ誘導 |
| MQTT ライブラリ | 自前軽量実装／mosquitto C | 未決定（判断点） | 依存重さと保守コストのトレードオフ・NAT 実装側の判断点と共通 |

## 8. 着手確認（2026-12-24・既存ランチャーとの齟齬）

実査で判明した実装前提の齟齬（設計 §2 の前提と現行実装の差）:

- **旧 NAT env 名が現行**: `Launcher.cs:215-219` は
  `PS2X_GGPO_NAT=auto`／`PS2X_GGPO_NAT_SERVER`／`PS2X_GGPO_ROOM`
  （rendezvous 仲介サーバ方式）・`DesiredIni`（257-259）も
  `nat.mode=auto/off` のみ。設計 §2.1 の `PS2X_GGPO_NAT_MODE=punch`
  等は未導入。`ggpo_session.cpp:689` の STUN フックは新 env のみ
  を読むため、現行ランチャーからは punch には到達しない。
  `ggpo_nat.cpp`（旧方式）の廃止も未実施。
- **GUI は runner ログを回収しない**: `Launcher.cs:606`「Logs:
  none in GUI mode; use CLI for log capture」。§1.4 の log テール
  方式は GUI 側に err log ファイル回収／プロセス出力リダイレクトを
  新設する前提（設計の前提修正・実装計画 §2 に追加要）。
- **settings.ini の新キーは未導入**: `nat.stun_servers`／
  `nat.broker` は `Launcher.cs`／`ps2_settings.cpp` のどちらにも
  未登録。`ps2_settings.cpp:55-57` は旧 `nat.mode/server/room` のみ。
- `PS2X_NAT_LOG` は presence 判定（`ggpo_session.cpp:722`・値で
  なく存在で有効）。設計 §2.3 の「=1 のときのみ」は実挙動と
  厳密には異なる（無害だが契約文言の修正候補）。

本節は設計の前提確認のみで、実装は未着手（設計確定・ユーザー
判断後）。

## 7. 主線との関係

- 本設計は UI 設計のみで、NAT 実装側（STUN stage 1–2 完了済み）・
  主線（anchor 診断・sub152f30 再測・rdram dirty 判断材料）には
  触れない。実装は設計確定後・ユーザー判断を経てから開始する。
