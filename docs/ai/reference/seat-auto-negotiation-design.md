# Seat AUTO 交渉設計（seat 自動割当・未実装）

状態: **設計調査（本次は設計のみ・ソース変更なし・実装ゲート待ち）**
作成: 2026-12-16（ユーザー指示 21:51・.114 judge build 待ち並行作業・候補2「seat AUTO 交渉の設計」）
関連: `docs/ai/reference/nat-traversal-design.md`（NAT ランデブー／リレー）・`docs/ai/reference/online-match-runbook.md`

## 要件（ユーザー指示 2026-12-16 21:51）

- ランチャーに「Seat AUTO」選択肢を追加。
- 接続時に seat を交渉する。
- 両者 AUTO のとき衝突なく一方が seat1・他方が seat2。
- 手動×AUTO の整合（手動側は自分の seat、AUTO 側は残りの seat）。
- 交渉結果がランチャー／ログで確認可能。
- NAT hole punching／relay 経由でも成立する（成立しない経路があれば明記）。

## 現状（調査結果・2026-12-16）

### seat 割当は明示のみ（AUTO なし）

| 経路 | seat 指定 | 備考 |
|---|---|---|
| ランチャー GUI | `_cbSeat` = "Seat 1 (Host)" / "Seat 2 (Join)" の 2 項のみ | `tools/launcher/Launcher.cs:477-479`。AUTO 項なし |
| ランチャー CLI | `--seat 1\|2` | `Launcher.cs:389` |
| settings.ini | `session.seat`（1 または 2） | `Launcher.cs:271` |
| seat launch script | `-Seat 1\|2`（ValidateSet） | `tools/run/online_seat_launch.ps1:27-28` |

すべて env `PS2X_GGPO_SEAT` へ注入（`Launcher.cs:211`・`online_seat_launch.ps1:140`）。

### seat が決定するもの（`main.cpp` localSeat 消費箇所）

`localSeat = getenv("PS2X_GGPO_SEAT")`（既定 1・`main.cpp:434-438`）。seat は以下を同時に決定するため、**session 開始前に確定が必要**：

1. **GGPO bind/peer port**: seat1 = (25500, peer 25501)、seat2 = 逆（`online_seat_launch.ps1:131-133`・`Launcher.cs:188-190,562`）。
2. **GGPO player_num / remote seat**: `startSession(localSeat, ...)`・remote は `localSeat==1?2:1`（`ggpo_session.cpp:394,420-428`）。
3. **charselect-sync role**: seat1 = server、seat2 = client（`main.cpp:838`・`csSync.start(localSeat, ...)` :858）。
4. **HID pad port**: seat1 → port 0（P1）、seat2 → port 1（P2）（`main.cpp:690`）。
5. **window 位置**: seat1=(0,0)、seat2=(660,0)（`online_seat_launch.ps1:154`）。

### NAT ランデブーは seat を交渉しない

- クライアント → サーバ: `JOIN <room> <seat> <ggpo_port>`（seat は**クライアントが宣言**・`ggpo_nat.cpp:144-145`）。
- サーバ `_handle_join`: `room.seats[seat]` に保存し、`both = 1 in seats and 2 in seats` で pairing（`nat_server.py:123-155`）。**サーバは seat を割当・変更しない（宣言どおり pairing のみ）**。
- 応答 `NAT_OK <room> <seat> <self_ip> <self_port> <peer_ip> <peer_port> <peer_ggpo_port> <relay_ip> <relay_port>`（`nat_server.py:151-153`）。`<seat>` token は宣言 seat のエコー。
- NAT resolve は **battle entry（blackout release）時点**で実行（`main.cpp:1705-1711`・`ggpoNat::resolve(natCfg, localSeat, port, natRes)`）。

### 重要なタイミング制約（設計の核となる競合）

- **charselect-sync は LOCAL phase（battle entry 前）に seat role 付きで開始**（`main.cpp:858`・boot/attract/charselect 中）。
- **NAT resolve（seat 交渉の自然的な場所）は battle entry**。
- → AUTO で NAT サーバ交渉を使うと、charselect-sync／HID port／window が seat を要求する時点より、seat 確定（battle entry の resolve）が遅い。**seat 確定を charselect-sync より前倒しする仕組みが必須**。

## 設計案

### A. サーバ側 seat 交渉（NAT punch/relay/auto・本命）

仲介サーバ（`nat_server.py`）を seat 交渉の arbiter にする：

1. クライアント AUTO 時: `JOIN <room> auto <ggpo_port>`（seat token = `auto`／0）。
2. サーバ: room.lock 下で直列化。
   - 最初の auto JOIN → seat 1 が未使用なら **seat 1 割当**。
   - 2番目の auto JOIN → seat 2 が未使用なら **seat 2 割当**。
   - 手動 JOIN（seat=1|2 宣言）は**予約**として扱う（その seat を占有）。
3. `NAT_OK` の `<seat>` token に**割当済 seat**を返す（既存 token 流用・プロトコル拡張なし）。
4. 手動×AUTO: 手動が seat 1 宣言 → AUTO は auto JOIN で seat 2 割当（逆組み合わせも同様に整合）。
5. 衝突なし: first-come-first-served + room.lock。両者 AUTO でも必ず一方 seat1・他方 seat2。

### B. seat 確定タイミングの前倒し（charselect-sync との整合）

- **案 B1（推奨）**: seat 交渉を **startup（LOCAL phase 前）に前倒し**。AUTO クライアントは起動時に直ちに `JOIN <room> auto` → 割当 seat を取得 → charselect-sync／HID port／window／GGPO すべてその seat を使用。GGPO peer/relay 取得の NAT resolve（battle entry）はそのまま（seat は別途・既に確定済）。
  - 実装影響: `main.cpp` online ループの seat 解決を startup へ分離・`ggpo_nat` に「seat 交渉専用 resolve」（peer/relay 取得を伴わない lightweight JOIN）追加。
- **案 B2（非推奨・大改）**: charselect-sync role を seat 非依存（channel 確立順序）にする。charselect-sync の seat role 設計Changing となり影響大。
- 推奨: **B1**。

### C. 経路別成立性

| 経路 | NatMode | seat 交渉手段 | 成立性 |
|---|---|---|---|
| loopback 2-seat（同マシン） | off | orchestrator（`online_battle_start.ps1`）が明示割当 | AUTO 不要・既存動作で充足 |
| LAN 直結（別マシン・サーバなし） | off | **交渉手段欠如** | **非成立（gap・後述 C1）** |
| NAT hole punching | punch／auto | サーバ交渉（案 A） | 成立 |
| NAT relay | relay／auto | サーバ交渉（案 A） | 成立 |
| LAN 直結＋サーバローカル起動 | off だが `nat_server.py` を LAN 上有効 | サーバ交渉（案 A） | 成立（サーバ起動が前提） |

#### C1. LAN 直結（サーバなし）の gap と代替

NatMode off（直接 UDP）にはランデブーサーバが無く、seat 交渉の arbiter が存在しない。両者 AUTO での自動 Negotiation は**原理的に不可**（外部.coordination なしでは衝突を解決できない）。代替：

- **(a) 推奨**: AUTO 選択時、NatMode off でも seat 交渉用にサーバ（`nat_server.py`・LAN 上の既存在 or ローカル起動）への lightweight JOIN を要求。ゲームトラフィックは直接のまま（off）、seat 交渉のみサーバ経由。
- **(b) フォールバック**: サーバ不在環境では AUTO を無効化し手動 seat 選択を要求（launcher で warning 表示）。

### D. ランチャー UI 変更（`Launcher.cs`）

- `_cbSeat.Items` に「Seat AUTO (negotiate）」を追加（3番目・`Launcher.cs:478`）。
- AUTO 選択時: port は seat 確定後に自動（手動入力を無効化 or 既定値）。peer は残る（NAT はサーバ・LAN 直結は手動 peer or 案 C1(a) のサーバ）。
- **結果確認**: 割当 seat をランチャー status ラベルと runner ログ双方に出す（例: runner `[seat-auto] mode=auto assigned seat=N via rendezvous`・launcher「Seat: AUTO → seat N (assigned)」）。

### E. ログ・確認可能性

- runner: `[seat-auto]` 行（mode・assigned seat・negotiation 経路・peer）。既存 `[ggpo]`／`[charselect-sync]`／`[online]` 行と併せて seat の由来を追跡可能に。
- launcher: 割当済 seat を GUI status に反映（negotiation 完了時）。

## 未解決・判断待ち（ユーザー判断）

1. **seat 交渉の前倒し（B1）は NAT フロー変更を伴う**（resolve の seat 部分を startup へ分離）。実装影響は `main.cpp` online ループ構造・`ggpo_nat`。実装は実装ゲート待ち。
2. **LAN 直結 AUTO の扱い**（C1）: (a) サーバ交渉強制 vs (b) 手動フォールバック。推奨は (a)（AUTO の一貫性を保つ）。
3. **仲介サーバ不在環境**: 仲介サーバ設置はユーザー決定 2026-12-15 で不採用（VPS）のまま。AUTO はサーバ交渉に依存するため、**サーバが一切存在しない環境では NAT punch/relay/auto の AUTO も成立しない**（LAN 直結 gap と同根源）。これは NAT 設計自体の前提（サーバ必須）であり、seat AUTO 固有の追加制約ではない。
4. charselect-sync role の seat 依存（B1 で解決。B2 の role 非依存化は非推奨）。

## 推奨（結論）

- **本命**: 案 A（サーバ側 seat 交渉・`JOIN auto` → サーバ割当）＋ 案 B1（seat 交渉を startup へ前倒し）。NAT hole punching／relay／auto で衝突なく成立し、手動×AUTO も整合する。
- **LAN 直結（サーバなし）は AUTO 非成立を明記**。代替は C1(a)（seat 交渉のみサーバ経由・ゲームトラフィックは直接）を推奨。
- 仲介サーバ自体の設置・運用はユーザー決定 2026-12-15（不採用）の範囲。本設計はサーバ存在を前提とした Negotiation 方式であり、サーバ設置の意思決定は追加しない。
- **実装は実装ゲート待ち**（本次は設計記録のみ・ソース変更なし）。

## 調査証拠（2026-12-16）

- launcher seat UI: `tools/launcher/Launcher.cs:46,74,188-190,211,253,271,389,442,476-479,533,560-573`。
- seat launch script: `tools/run/online_seat_launch.ps1:27-28,131-142`。
- main.cpp seat 消費: `ps2xRuntime/src/main.cpp:434-438,690,838,858,990,1705-1711`。
- ggpo_session seat: `ps2xRuntime/src/runner/ggpo_session.cpp:316,328-336,394,420-428`。
- NAT client: `ps2xRuntime/src/runner/ggpo_nat.cpp:86,144-145,179-209`。
- NAT server: `tools/net/nat_server.py:10-24,40-47,123-158`。