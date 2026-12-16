# 使い勝手系 実装計画具体化（コントローラ広域対応＋ランチャーUI＋seat AUTO 交渉）

状態: **実装計画（実装ゲート待ち・コード変更なし）**
作成: 2026-12-17（深夜監視モード・build 待ち並行作業3・ユーザー指示 2026-12-17 00:43 JST）
関連: `docs/ai/reference/controller-launcher-input-investigation.md`（コントローラ広域対応＋ランチャーUI 現状調査・6c52c37）／`docs/ai/reference/seat-auto-negotiation-design.md`（seat AUTO 交渉設計・0a84dc5）／`docs/ai/reference/nat-stun-mqtt-implementation-design.md`（接続系準備設計・並行作業2・中継サーバ前提なし）
目的: 使い勝手系（コントローラ広域対応＋ランチャーUI＋seat AUTO 交渉）の実装単位・順序・検証方法・既定挙動への影響を整理する。**コード変更なし・実装ゲート待ち・主線区切り後**。

## 1. スコープ（3ブロック）

1. **コントローラ広域対応**: アケコン等汎用 DInput デバイス（SDL_Joystick raw 経路 or DInput 直接）、XInput モード確認。
2. **ランチャーUI**: 接続デバイス一覧選択、ボタン割当UI（controller_map.ini 編集）、同一ボタン複数割当、検出デバイス適応自動マッピング、キーボード選択・割当、コントローラとの併用。
3. **seat AUTO 交渉**: seat 自動割当（両者 AUTO で衝突なく一方 seat1・他方 seat2、手動×AUTO 整合、結果確認可能）。

## 2. 現状摘要（調査記録より・確認済）

### 2.1 入力アーキテクチャ（controller-launcher-input-investigation.md）

- **コントローラ主経路 = SDL_GameController**（`ps2_hid_pad_backend.cpp`・`kSdlBindings`・VID:PID pin `PS2X_PAD_CONTROLLER_VID_PID`・未指定時最初の controller）。
- **キーボード／gamepad fallback = raylib 経路**（readState 優先順位: injected > auto-op > scenario > hid > keyboard・`ps2_pad.cpp:163,379-453`・`PS2X_PAD_FORCE_KEYBOARD`）。
- **controller_map.ini**: 同一ボタン複数割当（comma-separated tokens・OR）は**対応済**（`ps2_controller_map.cpp:247`・UI なし）・`SaveControllerMapFile` は C++ 側にあるが編集 UI なし。
- **デバイス列挙**: `EnumerateControllers()`（C++ launcher・SetupAPI + HID・`launcher_win32.cpp:113-116`）＋ `SDL_NumJoysticks`/`SDL_IsGameController`。
- **ランチャー 2 実体**: .NET HokutoLauncher.exe（distribution・WinForms・device list UI なし・ボタン割当UI なし・キーボード選択なし）＋ C++ Win32 launcher（EnumerateControllers/pad capture あり・dev/検証用と推測）。

### 2.2 seat 割当現状（seat-auto-negotiation-design.md）

- seat は**明示のみ**（launcher `_cbSeat` = Seat 1/2 のみ・AUTO 項なし・`Launcher.cs:477-479`・CLI `--seat 1|2`・settings.ini `session.seat`・`online_seat_launch.ps1 -Seat`）。すべて env `PS2X_GGPO_SEAT` 注入。
- seat が決定するもの（session 開始前に確定要）: GGPO bind/peer port・player_num/remote seat・charselect-sync role（seat1=server/seat2=client）・HID pad port（seat1→port0/P1・seat2→port1/P2）・window 位置。
- **タイミング競合**: charselect-sync は LOCAL phase（battle entry 前）に seat role 付きで開始（`main.cpp:858`）が、NAT resolve（seat 交渉の自然な場所）は battle entry（`main.cpp:1705-1711`）→ seat 確定を charselect-sync より前倒しする仕組み必須。

## 3. seat AUTO と新接続方式の整合（重要・旧設計との矛盾解消）

**矛盾**: seat AUTO 旧設計（案A）は**仲介サーバ（nat_server.py）を seat 交渉の arbiter** にする（`JOIN auto` → サーバ割当・`NAT_OK` の seat token に割当 seat 返却）。一方、接続方式の前提は**中継サーバ用意しない**（decision 2026-12-16・並行作業2 設計）に訂正済み。→ 旧設計案A（サーバ arbiter）は新前提で**不成立**。

**解消案（MQTT RoomId による仲裁なし決定論割当）**:
- 接続系（並行作業2・MQTT RoomId トピック＋retain）を seat 交渉チャネルとして流用する。
- **決定論的割当（arbiter 不要）**: 両者が MQTT RoomId トピックに `seat/{senderId}` = `auto` または `1|2` を retain 公開 → 両者が**同一の規則**で割当を計算（例: senderId（MachineName_MAC 固定・PingTester 方式）の辞書順で小さい側が seat1・大きい側が seat2。手動宣言（1|2）は予約として優先、auto は残りの seat）。arbiter（サーバ）を介さず両者が同じ結果に収束 → **中継サーバなしで成立**。
- **タイミング（B1 前倒し）**: seat 交渉を startup（LOCAL phase 前）へ前倒し。MQTT 接続は startup 時に行える（battle entry を待たない）→ charselect-sync／HID port／window が seat を要求する時点より前に seat 確定。旧設計案B1（startup 前倒し）は新方式でも維持。
- **制約（残る）**: 同一 LAN（.104/.114）は外部 IP 一致で PingTester 型自己識別がブロック（接続系設計 §2）→ seat 交渉は MQTT retain 経路でも senderId 基準（自己識別ではなく senderId 順序）なら干渉しない（自己識別は「外部 IP 一致で相手エントリ登録スキップ」であり、seat 交渉は senderId 順序割当なので別ロジック）。**未確認**: MQTT 経路の seat 交渉が同一 LAN で成立するか実測要。
- **旧設計の NAT punch/relay 経路成立性（案C）**: 新方式（中継なし・MQTT）では「NAT relay 経路」は存在しない。seat 交渉は MQTT RoomId（インターネット対戦段）または手動（LAN/loopback・orchestrator 明示割当）に限定。

**未確定（確定と書かない）**: MQTT senderId 順序割当の同一 LAN 成立性・MQTT 接続タイミングと charselect-sync の整合・retain のordering 保証は実測／設計詳細要。

## 4. 実装単位（分解）

### ブロックA: コントローラ広域対応

- **U1. アケコン／汎用 DInput raw joystick 経路**: SDL_GameController 認識外 device 向けに SDL_Joystick raw 経路 or DInput 直接を追加。kSdlBindings とは別層の raw joystick binding 表が必要可能性。**前提: アケコンの SDL 認識実測（非通過なら必須・要確認 §7-1）**。
- **U1b. XInput モード確認**: Xbox 系は SDL 認識済（追加対応不要見込み）。Xbox 以外 XInput device の SDL 認識は要確認。

### ブロックB: ランチャーUI（.NET HokutoLauncher.exe 拡張主眼）

- **U2. デバイス一覧 dropdown**: `EnumerateControllers` 相当を .NET 移植 or C++ launcher 統合（**統合方針は判断要 §7-2**）。VID:PID + product name 表示・選択で `PS2X_PAD_CONTROLLER_VID_PID` 注入。
- **U3. ボタン割当UI**: controller_map.ini 読込・編集・保存（`SaveControllerMapFile` 相当を .NET 側 or C++ 経由）。PS2 button 名 × host input token 列の編集。
- **U4. 自動マッピング**: 検出デバイスに適した自動マッピング（既定 binding 提案）→ 結果を UI で確認・手直し・保存可・複数割当と両立。`DefaultControllerMap`（組込み既定）を device 適応へ拡張。
- **U5. キーボード選択・割当**: 入力デバイス選択にキーボードを含める・キー割当UI編集・保存・コントローラ併用。**前提: controller_map host input token に keyboard token があるか確認（要確認 §7-3）**。ないなら keyboard token 追加設計（SDL-free `ps2_controller_map` 層）＋raylib keyboard 経路との整合。
- **U6. 同一ボタン複数割当の検証**: ini は対応済（OR）。UI での複数割当編集＋汎用（アケコン等）経路での有効性検証。

### ブロックC: seat AUTO 交渉

- **U7. MQTT RoomId seat 交渉（決定論的割当）**: §3 解消案（senderId 順序割当・arbiter 不要）。接続系（MQTT 実装）に依存 → **接続系実装後**。
- **U8. seat 交渉の startup 前倒し（B1）**: `main.cpp` online ループの seat 解決を startup へ分離（charselect-sync／HID port／window より前に seat 確定）。
- **U9. ランチャー Seat AUTO 選択肢＋結果表示**: `_cbSeat` に「Seat AUTO (negotiate)」追加（`Launcher.cs:478`）・割当 seat を launcher status ＋ runner ログ（`[seat-auto] mode=auto assigned seat=N`）双方に出す。

## 5. 実装順序（依存・優先）

1. **接続系（並行作業2・MQTT）が先**: U7（seat 交渉 via MQTT）は MQTT 実装に依存。接続系が未実装なら U7 は保留。
2. **ブロックB（ランチャーUI・U2-U6）は比較的自由**: runner 既定動作に変化を与えず（UI 追加のみ）、接続系と直列でない。ただし .NET launcher 拡張が主眼で U2 の統合方針（§7-2）が先決。
3. **U1（アケコン raw 経路）は SDL 認識実測（§7-1）が先決**: 実測で「SDL 認識外」なら必須、認識なら不要。
4. **U5（キーボード）は token 確認（§7-3）が先決**。
5. **推奨順序（依存のみ・優先はユーザー判断）**: U2（device list・統合方針決定後）→ U3（割当UI）→ U4（自動マッピング）→ U6（複数割当検証）→ U5（キーボード・token 確認後）→ U1（アケコン・SDL 実測後）→ 接続系 MQTT 後 U7→U8→U9（seat AUTO）。
   - 注: これは依存関係の順序であり、**優先順位ではない**（global 規約: 候補の並び順は推奨を意味しない）。実装優先はユーザー判断。

## 6. 検証方法（単位別）

- **U1（アケコン raw）**: 実機（Generic DInput アケコン）の `SDL_IsGameController` 通過実測 → 非通過なら raw joystick 経路で run（入力反映確認）。Xbox 以外 XInput device も同実測。
- **U2-U4（ランチャーUI）**: GUI クリック経路は headless 検証不可（prior 制約・task file line 510）→ CLI 等価検証（`--print-env` で VID:PID 注入確認）＋ GUI 操作はユーザー実機確認。自動マッピングは既定 binding 提案の妥当性（device ごとの手直し要否）。
- **U5（キーボード）**: keyboard 割当 run（raylib keyboard 経路）＋ コントローラ併用（両デバイス同時入力の priority 確認・readState 優先鏈 injected>...>keyboard との整合）。
- **U6（複数割当）**: 同一ボタン複数 token の OR 動作 run（汎用経路での有効性）。
- **U7-U9（seat AUTO）**: loopback 2 プロセス（同マシン・seat AUTO 両者）→ 決定論的割当で一方 seat1・他方 seat2（衝突なし）＋ 手動×AUTO 整合（手動 seat1 宣言→AUTO が seat2）＋ 結果ログ（`[seat-auto]`）確認。MQTT は mock broker（外部接続なし・並行作業2 §9 準拠）。

## 7. 既定挙動への影響（単位別・すべて「追加機能」で既定不変）

- **U1**: raw joystick 経路は**追加経路**（SDL_GameController 既定経路は不変）→ 既定挙動不変（新 device 経路が追加されるのみ・env/認識 gate）。
- **U2-U4**: ランチャー UI 拡張（runner 既定動作に変化なし）→ 既定不変（UI 追加・device list/割当/自動マッピングが追加されるのみ）。
- **U5**: keyboard token 追加（controller_map 既定は不変）→ 既定不変（新 token・raylib keyboard 経路は既存）。
- **U6**: 複数割当は ini 対応済（UI 追加のみ）→ 既定不変。
- **U7-U9**: seat AUTO は**追加選択肢**（既定は明示 Seat 1/2・`PS2X_GGPO_SEAT` 注入は不変）→ 既定不変（AUTO 選択肢追加・未選択時は既存明示割当）。
- **総論**: 使い勝手系はすべて「追加機能」（env/UI 選択肢 gate・既定 OFF/明示）で、**runner／session の既定挙動は変わらない**。決定論ゲート（remainder delta・mainline）にも影響しない（入力経路は session 窓外・seat AUTO は接続時 negotiation のみ）。

## 8. 未解決・要確認（判断・調査待ち・実装ゲート）

1. **アケコン等の SDL 認識状況**: 実機（Generic DInput アケコン）が `SDL_IsGameController` を通過か非通過か実測要。非通過なら raw joystick/DInput 経路（U1）必須。
2. **.NET launcher vs C++ launcher 統合方針**: どちらを拡張するか（.NET のみ／C++ 統合／別々）。distribution は .NET 側（ユーザー決定 2026-12-16）→ .NET 拡張が本命見込みだが、C++ `EnumerateControllers`/pad capture 資産の再利用方針は判断要。
3. **controller_map host input token に keyboard token があるか**: 現状 token 体系（`HostInputIndexByToken`）に keyboard が含まれるか未確認。含まれなければ keyboard token 追加設計要（U5 前提）。
4. **Xbox 以外 XInput device** の SDL 認識（U1b）。
5. **MQTT senderId 順序割当の同一 LAN 成立性・charselect-sync との整合**（U7・§3 未確定）。
6. **実装は実装ゲート待ち**（本次は実装計画のみ・ソース変更なし・主線区切り後）。

## 9. 位置づけ（別トラック・主線との関係）

- 本計画は**実装計画のみ**（コード変更なし）。実装は実装ゲート待ち（明示指示）＋主線区切り後（ソース同一性保持・ユーザー制約 2026-12-17 00:43）。
- 使い勝手系は mainline 優先順位で (3)（remainder delta 検証 (1)・乖離機構(i)修正設計→接続系実装 (2) の後）。周期 checksum N=10 は (4)（性能改善検証後＋高速 hash 併用条件達成後）。
- seat AUTO（U7-U9）は接続系（並行作業2・MQTT）に依存 → 接続系実装が先。コントローラ広域＋ランチャーUI（U1-U6）は接続系と直列でない（ runner 既定不変・UI 追加のみ）。
- 決定論ゲート（remainder delta）とは別検証。使い勝手系は既定挙動を変えないため、決定論ゲートに影響しない。
