# NAT 外部接続テスト準備（ノートPC 持ち出し一式・手順・接続確認判定基準）

状態: **今夜中止（2026-12-16 22:39 JST ユーザー決定）・中継サーバ用意しない**。準備記録（2026-12-16）。実施はユーザーのタイミング（今夜は中止）。エージェントは勝手に外部へ接続しない（ユーザー条件）。
**訂正（2026-12-16 22:39 JST ユーザー決定）**: **今夜の外部接続テスト中止・中継サーバ（仲介サーバ）用意しない**。接続方式の前提を訂正: **Google STUN（stun.l.google.com:19302）で外部アドレス取得・交換は MQTT RoomId トピック＋retain・受信時ホールパンチ・UPnP フォールバック（PingTester 方式）**。**中継サーバ前提にしない**。firewall 承認・relay host 決定の判断待ちは今夜分としては解消。詳細: `docs/ai/decisions/2026-12-16-external-connection-tonight-cancelled-stun-mqtt-premise.md`。本文の仲介サーバ（nat_server.py・relay/rendezvous）前提手順（§2(b)・§4）は本訂正により superseded（参考記録・今夜は不使用）。
**訂正（2026-12-16 ユーザー決定）**: 外部接続の手段は**自動ホールパンチ／relay のみ**。Tailscale は使わない（下表 (a) は superseded）。仲介 VPS不採用も不変。仲介サーバ（nat_server.py）の置き場所はユーザーが決定（VPS 以外の到達可能な host）。
**.114 SSH 訂正（2026-12-16）**: .114 は接続可能。`ssh server114 hostname`（192.168.2.114・User fujim・IdentityFile kilo_build_relay）で成功。以前の「publickey denied」記録は誤り（identity 指定なしのテストによる）。並行ビルド・検証に .114 を使う場合は事前確認（録画/encoder 稼働・CPU 使用率）とソース同一性確認（commit/branch/未 commit diff）を行う。
作成: 2026-12-16（ユーザー依頼 item4: NAT ホールパンチ＋リレーフォールバックの手順・ノートPC側準備・接続確認判定基準の記録）。
前提の正典: `docs/ai/reference/nat-traversal-design.md`（設計・実装・loopback E2E 検証済み 2026-12-11）／`docs/ai/reference/online-match-runbook.md`（対戦起動・firewall・証拠行）。

## 1. 現状態

- クライアント（runner 側 NAT ランデブー＋パンチ＋リレーフォールバック）は**実装済み・loopback E2E 検証済み**（relay / punch / auto→relay フォールバック全モード PASS・2026-12-11）。
- 仲介サーバ `tools/net/nat_server.py` は**コードのみ**（自己テスト 8/8 PASS・loopback 検証用）。**設置・運用・費用は不採用**（ユーザー決定 2026-12-15・低額 VPS 推奨も不採用）。外部テストでの仲介サーバの置き場所はユーザーが別途決める。
- 実ネットワークでの確認（実 NAT 種別ごとのパンチ有効性・実回線 latency・公開サーバ到達性）はローカル検証では不可（nat-traversal-design.md に明記済み）。
- LAN 検証（.104↔.114・同一サブネット）は attempt 6 で成立済み（ggpo-online-stage 追加73）。本準備は**それ以上の外部回線（NAT 越え）**向け。

## 2. 接続手段の選択肢（ユーザー判断待ち・ agent は設置・契約しない）

| 手段 | 内容 | NAT 越え検証になるか | 前提 |
|---|---|---|---|
| (a) Tailscale | 両端末に Tailscale 導入・Tailscale 経由で UDP 接続（P2P 可能・不可時は DERP リレー）。**最低摩擦** | ならない（Overlay 経由＝NAT 越え検証ではない・外部対戦の**回線確認**にはなる）。.104 は Tailscale 導入済み（runbook 実測・100.64.0.0/10） | ノートPC への Tailscale 導入（ユーザー） |
| (b) nat_server.py リレー | 仲介サーバ（rendezvous＋relay 1 プロセス）を**両方から到達可能な場所**に置いて `-NatMode relay`（または auto） |なる（リレー経路の検証）。パンチは auto 時に併検証 | 仲介サーバ置き場（ユーザー決定・エージェントは設置しない） |
| (c) ホールパンチ直結 | ランデブーで外部地址交換 → `punch`/`auto`。port 保存型 NAT（full/restricted cone）で成立 | なる（本命経路の検証） | 両側とも port 保存型 NAT・ランデブーサーバ（b と共通） |
| (d) 手動ポート開放＋直接接続 | 両ルータで UDP 25500-25501 開放 → `PS2X_GGPO_PEER` 手動交換（`-NatMode off`） | なるがルータ操作が必要 | ユーザーがルータ設定可能・公開 IP 両側 |

**推奨（2026-12-16 訂正）**: 実施手段は **(b)/(c) auto（ホールパンチ→relay フォールバック）のみ**。Tailscale (a) は不採用（ユーザー決定・Overlay 経由は NAT 越え検証ではなく回線確認にもなわないため除外）。仲介サーバ (b/c のランデブー) の置き場決定が先（エージェントは設置・契約しない・ユーザー決定・VPS 不採用）。(d) はルータ操作の friction が最大で最終手段。

## 3. ノートPC側 準備物

1. **持ち出し一式（確定パッケージ・ユーザー指示 2026-12-16 22:23）**: **`scratch/dist/hokuto_online_20261216_flip_c2a.zip`**（1071.30 MB・SHA256 **`9660BD4DB674B9F225EC3CAC4778C6EDF40467FCF4FE3670969D667D2D4A033B`**・ランチャー HokutoLauncher.exe 同梱・**既定 N=10**・AutoFlush 修正込ランチャー版）。中身: ps2EntryRunner.exe（判定 Release LTCG・57MB）＋ runtime DLL 一式（GGPO.dll 含む）＋ pcsx2gs.dll＋ resources/＋ runner_config/settings.ini＋ data/（hk_b.bin 等・**git 同梱なし・ローカル提供**）＋ start_demo.bat＋ README.md＋ **collect_failure_logs.ps1**（失敗時ログ回収・§7）。**旧 zip は不使用**: `hokuto_online_20261216_flip.zip`（13:33）／`hokuto_online_20261216.zip`（9:08）は修正前ランチャー版（SHA256 D8FDBA37… 系）＝**使わないこと**。展開先例: `scratch/dist/hokuto_online_20261216_flip_c2a/`（pkg gate 検証済・c2a_pkg_gate114）。
2. **ファイアウォール rule（ノートPC・管理者 PowerShell・**ユーザー承認が必要**・エージェントは実行しない）**:
   ```powershell
   New-NetFirewallRule -DisplayName "GGPO Runner UDP 25500-25501 Inbound" -Direction Inbound -Action Allow -Protocol UDP -LocalPort 25500-25501 -Profile Private -RemoteAddress <peer-or-relay-ip>
   ```
   - **RemoteAddress は Any 不可**（runbook 正規手順）。hole punch/relay 構成では **peer（相手側端末）または relay サーバ IP** を列入。LAN 側は LocalSubnet。
   - **承認依頼（ユーザー）**: 上記 rule の追加は管理者操作＝ユーザー承認事項。エージェントは手順と記録のみ（§6）。
   - 確認: `pwsh -NoProfile -File tools/run/check_ggpo_firewall.ps1 -PortBase 25500`（exit 0=OK）。
   - ネットワークプロファイルは **Private**（Public 許可への拡大手順にしない・runbook）。
   - **relay サーバ側 firewall（仲介サーバをユーザーが_host する場合・§4(b)/(c)）**: control port **47600** ＋ relay base **47700〜**（room ごと +1・最大 relay-count）の UDP inbound が仲介サーバ側で必要（scope は両 peer IP・エージェントはサーバ側 firewall も実行しない・ユーザー操作）。
3. **GPU 要件**: pcsx2gs（GPU GS）必須・CPU GS 禁止（ユーザー決定 2026-12-11・GPU 初期化失敗時はエラー終了）。ノートPC の GPU ドライバ更新を推奨。
4. **コントローラ（任意）**: DualSense 系 HID は `-LocalInput hid -PadVidPid <VID:PID>`（実機確認済み 2026-12-15・DualSense Edge 054C:0DF2）。コントローラ無しの場合は script/no-input で可。
5. **性能前提**: 60fps 維持には .104 CPU 側 ~14% 削減（P1/P2・item1）がパッケージ exe に反映済みであること。ノートPC 実測 fps は接続テスト記録に併記。
6. **情報確認（ユーザー）**: ノートPC の NAT 種別（ルータ管理ページ/外部の STUN 確認ページで確認）・公共回線か家庭回線か・Tailscale 導入可否・仲介サーバ（b/c 使用時）の置き場。

## 4. 手順（モード別）

### 共通（両側）

- GGPO ポート対: seat1 = (PortBase, PortBase+1)、seat2 = 反向。既定 PortBase 25500（変更時は対応 firewall rule が両側に必要）。
- room ID は両側同値（b/c 使用時）。
- 起動順序は問わない（SyncRequest 再送 0.5s/2s がパンチのリトライを自動肩代わり・design §2）。

### (a) Tailscale（`-NatMode off`・直接 peer）

1. 両側で Tailscale 起動・互相 Ping 確認。
2. .104: `tools/run/online_battle_start.ps1` ではなく **seat wrapper 直接**（外部 peer は loopback orchestrator の前提にないため・`online_seat_launch.ps1 -Seat 1` 側で peer を指定）または同等の env 手組み:
   - seat1（.104）: `PS2X_GGPO_MODE=online`・`PS2X_GGPO_SEAT=1`・`PS2X_GGPO_PORT=25500`・`PS2X_GGPO_PEER=<laptop-tailscale-ip>:25501`・`PS2X_GGPO_ONLINE_TARGET_FRAMES=8000`・`PS2X_SCHED_DETERMINISTIC=1`・nav/入力は runbook どおり・GS env 4 変数（`PS2X_GS_BACKEND=pcsx2` ほか）。
   - seat2（ノートPC）: 同上・SEAT=2・PORT=25501・PEER=<.104-tailscale-ip>:25500。パッケージの start bat に online 版を追加するか、bat 内 env を編集して使用。
3. firewall: 両側で peer IP scoped rule（§3.2）。

### (b)/(c) nat_server.py（relay / punch / auto）

1. 仲介サーバ起動（**ユーザーが決めた場所**・エージェントは実行しない）:
   ```powershell
   python tools/net/nat_server.py --control-port 47600 --relay-base 47700
   ```
   - server 側の firewall: control port 47600＋relay base 47700〜（room ごと +1）の UDP inbound が必要（scope は両 peer IP）。
2. 両側: `-NatMode relay`（b・リレー固定）または `auto`（c・punch → 20s timeout → relay フォールバック自動）＋ `-NatServer <server-ip>:47600 -NatRoom <room>`。
   - .104 側: `online_battle_start.ps1 -NatMode auto -NatServer ... -NatRoom ...`（外部 peer のため PortBase/firewall scope 確認）。ノートPC 側: seat wrapper 直接 or bat env（`PS2X_GGPO_NAT=auto`・`PS2X_GGPO_NAT_SERVER=...`・`PS2X_GGPO_ROOM=...`）。
3. auto のフォールバック証拠: `[nat] punch sync timeout; relay fallback` → relay 確立（loopback 検証済み経路・design §5）。

### (d) 手動ポート開放

- 両ルータで UDP 25500-25501 forward → 相互の公開 IP:port で `PS2X_GGPO_PEER` 手動交換（`-NatMode off`）。公開 IP の取得・forward 設定はユーザー操作。

## 5. 接続確認 判定基準

**PASS 基準（ログ証拠・runbook §証拠チェックポイント拡張）**:

| # | 証拠 | 行（err log） | 備考 |
|---|---|---|---|
| 1 | GS バックエンド GPU | `[gs-backend] mode=gpu`（out log） | CPU GS 禁止 |
| 2 | NAT 解決（b/c のみ） | `[nat] mode=<mode> ...`（punch は peers=... / relay は relay 地址） | auto は fallback 行も確認 |
| 3 | セッション確立 | `[ggpo:event] code=1000` → `1001` → `1002` → `1003`＋`[online] battle entry frame=6501 session established` | 1004（DISCONNECTED）が出現したら FAIL 側として cause 切り分け |
| 4 | 完走 | `[online] loop end frames=N inBattle=1`（N ≥ TargetFrames） | 両 seat |
| 5 | 正常終端 | launch-runner `result=success exit=0` | wrapper stdout |

**品質観察（PASS/FAIL に含めない・記録のみ）**:
- 決定論: 診断 run（`PS2X_ONLINE_OBS_CHECKSUM=1`）で cross-seat checksum 一致・drift 0 を目標。**ObsChecksum は ~3ms/frame 汚染既知・timing 判定には使わない**。本番（OFF）では desync 検出ゼロ（A1・rollback-req task）— 乖離は画面ズレ/stall としてのみ顕在化。周期 checksum（N=10）は候補（要否は item2 報告参照・未実装）。
- latency/同期: `[ggpo:peer-stats]`（`PS2X_ONLINE_INPUT_LOG=1`）の peer confirmed-frame・`code=1005 frames_ahead=N` の trend（継続增大なら drift）・`rc=4 → peer caught up` の頻度（wall time と drift に比例して増えるのは正常経路・runbook）。
- 体感: rollback hitch（A3 の depth×step バースト・ノートPC 2x 割り引き）— 外部テストの観察項目として記録。

**FAIL 切り分け順序**: (1) firewall rule（preflight・scope・Private）→ (2) ポート対/peer 指定の相互矛盾 → (3) サーバ到達性（b/c: `Test-NetConnection` ではなく UDP のためサーバ log の JOIN 行確認）→ (4) NAT 種別（punch 不成立 → auto の relay fallback で接続できるかで判別）→ (5) 回線品質（loss/latency・rc=4 過多）。

## 6. 禁止・承認境界

- **外部への実際の接続実施はユーザーのタイミング**（エージェントは外部接続を勝手に行わない・ユーザー条件 2026-12-16）。
- 仲介サーバの設置・VPS 契約・ルータ設定・firewall 変更（管理者操作）はいずれもユーザー承認事項。エージェントは手順と記録のみ。
- ゲームデータ（ hk_b.bin 等）は git・公開配布物に同梱しない（著作権境界・PROJECT_SPEC §17）。ノートPC への持ち出しは私用範囲（ユーザー決定 2026-12-11・package_online.ps1 README）。

## 7. 失敗時ログ回収（ユーザー指示 2026-12-16 22:23）

接続 FAIL / 予期しない挙動時の回収手順（エージェントへ返すと解析可能）:

1. **ノートPC側（パッケージ同梱）**: 展開ディレクトリで **`collect_failure_logs.ps1`** を実行（管理者不要・読み取りのみ）。seat err/out log・runner log・settings.ini を回収して archive する。手動代替: `*-seat*_err.log` / `*-seat*_out.log` / `runner_config/settings.ini`。
2. **回収対象（証拠行・§5 対応）**: `[gs-backend] mode=gpu`／`[nat] mode=...`（punch peers= / relay 地址）／`[ggpo:event] code=1000→1001→1002→1003`（1004 DISCONNECTED は FAIL 側）／`[online] battle entry`・`loop end`／launch-runner `result=success exit=0`。 firewall preflight（`check_ggpo_firewall.ps1` exit code）。
3. **.104 側**: `scratch/online_seat1_*`（seat1 err/out log・runbook）。仲介サーバ利用時（§4(b)/(c)）はサーバ側 log の `JOIN`/`NAT_OK`/`NAT_WAIT` 行（relay 到達性判別・§5 FAIL 切り分け (3)）。
4. **返却**: 回収 archive を `I:\マイドライブ\kilo`（ユーザーやり取りフォルダ）へ置き、またはパスを提示 → エージェントが解析（PASS/FAIL 判定・cause 切り分け）。
5. **禁止**: 失敗時の自己判断での再試行ループ・firewall 変更・サーバ設置はしない（§6・ユーザーのタイミングで再実施）。

## 関連

- 設計正典: `docs/ai/reference/nat-traversal-design.md`（環境変数一覧・実装コンポーネント・loopback 検証記録）。
- 対戦 runbook: `docs/ai/reference/online-match-runbook.md`（起動・firewall・証拠行・NAT モード引数）。
- パッケージ: `tools/dist/package_online.ps1`（item3 portable 一式の基底・docs/ai/reference 側 dist-packaging は未作成＝本文書 §3 と package README を正典とする）。
- 実機コントローラ確認: `docs/ai/tasks/2026-12-15-ggpo-hid-controller-test.md`。