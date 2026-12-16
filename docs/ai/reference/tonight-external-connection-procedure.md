# 今夜の外部接続 1枚手順（自動ホールパンチ／relay のみ・Tailscale 不使用）

状態: **今夜中止（2026-12-16 22:39 JST ユーザー決定）・中継サーバ用意しない**。手順記録（2026-12-16）。実施はユーザーのタイミング（今夜は中止）。エージェントは外部接続を勝手に行わない。
接続手段（前提訂正・2026-12-16 22:39 JST ユーザー決定）: **Google STUN（stun.l.google.com:19302）で外部アドレス取得・交換は MQTT RoomId トピック＋retain・受信時ホールパンチ・UPnP フォールバック（PingTester 方式）**。**中継サーバ（nat_server.py）前提にしない**（今夜中継サーバ用意しない）。Tailscale 不使用・仲介 VPS 不採用維持。本文 §C の中継サーバ（relay/rendezvous・`-NatMode auto`）手順は本訂正により superseded（参考記録・今夜は不使用）。firewall 承認・relay host 決定の判断待ちは今夜分としては解消。詳細: `docs/ai/decisions/2026-12-16-external-connection-tonight-cancelled-stun-mqtt-premise.md`。

## A. ノートPC側 準備物

1. 持ち出し一式 `scratch/dist/<OutName>/`: ps2EntryRunner.exe（判定 Release LTCG）＋ runtime DLL 一式（GGPO.dll 含む）＋ pcsx2gs.dll ＋ resources/ ＋ runner_config\settings.ini ＋ data/（ゲームデータ一式・git 同梱なし・ローカル提供）＋ README.md ＋ start_demo.bat ＋ collect_failure_logs.ps1。zip 成果物: `scratch/dist/<OutName>.zip`（実測値は `docs/ai/reference/dist-packaging.md` §zip 参照）。**現行持ち出し pkg: `hokuto_online_20261216_flip`**（flip exe・manifest `81c6e23af9f9501b`・zip 1071.3MB・SHA256 `A5345026AF7B95A2DE8CA1884C3353E1F41A06EDC7168A902C6511EB167925D2`・展開同一性 62/62 ALL_MATCH・**C1 lazy＋flush mask=31 既定ON adopted**＝env 操作不要・無効化経路 `PS2X_EE_TIMER_LAZY=0` は README 記載・午前 pkg `hokuto_online_20261216`（BCF8…・flip 前 exe）は superseded）。
2. GPU GS 必須（pcsx2gs）・CPU GS 禁止（GPU 初期化失敗時はエラー終了）。GPU ドライバ更新を推奨。
3. コントローラ任意（DualSense 系は `-LocalInput hid -PadVidPid <VID:PID>`・無ければ script/no-input）。
4. ファイアウォール rule（管理者 PowerShell・ユーザー承認後・peer IP scoped・Private）:
   `New-NetFirewallRule -DisplayName "GGPO UDP 25500-25501" -Direction Inbound -Action Allow -Protocol UDP -LocalPort 25500-25501 -Profile Private -RemoteAddress <peer-ip>`
   確認: `tools/run/check_ggpo_firewall.ps1 -PortBase 25500`（exit 0=OK）。RemoteAddress は Any 不可。

## B. .104側 事前確認（読み取りのみ・設定変更しない）

1. ファイアウォール: `pwsh -NoProfile -File tools/run/check_ggpo_firewall.ps1 -PortBase 25500`（exit 0=OK）。
2. NAT/回線: ルータ管理ページまたは外部 STUN で NAT 種別確認（読み取り）。port 保存型（full/restricted cone）なら punch 期待。
3. 仲介サーバ到達性: ユーザーが決めた host の `nat_server.py` が起動しているか（JOIN 行はサーバ log で確認・UDP のため Test-NetConnection 不可）。
4. .114 は parallels 用に接続可能（`ssh server114`・IdentityFile kilo_build_relay）。本次の外部接続には不要。

## C. 接続手順（auto = ホールパンチ→relay フォールバック）

1. 仲介サーバ起動（ユーザーの host・エージェントは実行しない）:
   `python tools/net/nat_server.py --control-port 47600 --relay-base 47700`
   server firewall: control 47600＋relay base 47700〜 UDP inbound（scope は両 peer IP）。
2. 両側 room ID 同値・ポート対: seat1=(25500,25501)・seat2 反向。起動順序不問（SyncRequest 再送 0.5s/2s がパンチを自動肩代わり）。
3. .104: `tools/run/online_battle_start.ps1 -NatMode auto -NatServer <server-ip>:47600 -NatRoom <room>`。
   ノートPC: seat wrapper 直接 or bat env（`PS2X_GGPO_NAT=auto`・`PS2X_GGPO_NAT_SERVER=<server-ip>:47600`・`PS2X_GGPO_ROOM=<room>`・SEAT/PORT・GS env 4 変数）。
4. auto のフォールバック証拠: `[nat] punch sync timeout; relay fallback` → relay 確立。

## D. 失敗時に集めるログと確認順序

確認順序: (1) firewall rule（preflight・scope・Private）→ (2) ポート対/peer 指定の相互矛盾 → (3) サーバ到達性（サーバ log の JOIN 行）→ (4) NAT 種別（punch 不成立→auto の relay fallback で接続できるか）→ (5) 回線品質（loss/latency・rc=4 過多）。
集めるログ: 両 seat err/out log（`[nat]`・`[ggpo:event]`・`[online]`・`[gs-backend]` 行）、launch-runner stdout（result/exit）、サーバ log（JOIN/relay 行）。

## E. PASS 基準（ログ証拠）

| # | 証拠 | 行 |
|---|---|---|
| 1 | GPU GS | `[gs-backend] mode=gpu`（out log） |
| 2 | NAT 解決 | `[nat] mode=auto ...`（punch は peers=... / relay は relay 地址・fallback 行も） |
| 3 | セッション確立 | `[ggpo:event] 1000→1001→1002→1003`＋`[online] battle entry ... session established`（1004 出現は FAIL 側） |
| 4 | 完走 | `[online] loop end frames=N inBattle=1`（N≥TargetFrames・両 seat） |
| 5 | 正常終端 | launch-runner `result=success exit=0` |

品質観察（PASS/FAIL に含めない）: 決定論（診断 run `PS2X_ONLINE_OBS_CHECKSUM=1`・ObsChecksum は ~3ms 汚染既知・timing 判定に使わない）・latency（`[ggpo:peer-stats]`・`code=1005 frames_ahead` trend）・rollback hitch。

## F. zip 転送見積もり（実圧縮なし・データ種別から推定）

- パッケージ総サイズ ~1.3GB（exe 60MB＋DLL ~46MB＋data 1169MB）。
- zip 圧縮後見込み: data（hk_b.bin/modules 等のアーカイブ＝大半が already-compressed）は compress ~0-10%、exe/DLL（binary）~10-20% → **zip ~1.1-1.2GB** 見込み。
- 転送候補と所要:
  - USB3 メモリスク（100-400MB/s）: ~1-3 分（持ち出しに最適・推奨）。
  - ギガビット LAN 共有（SMB）: ~1-3 分（同一サブネット・その場 .104↔.114 検証向け）。
  - クラウド（Google Drive 等）: アップロード帯域依存・数十分〜（持ち出しには不向き・非推奨）。
- 推奨: **USB3**（外部接続テストはノートPC 持ち出しのため）。LAN はその場検証用。