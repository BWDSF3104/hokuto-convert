# オンライン対戦 runbook（起動 → 対戦開始 → 完走の再現手順）

正典: `tools/run/online_battle_start.ps1`（一手順 orchestrator）＋ `tools/run/online_seat_launch.ps1`（単一 seat）。
作成: 2026-12-11（ユーザー指示「対戦開始までの導線整備」）。GPU GS のみ（CPU GS 禁止・ユーザー決定 2026-12-11。orchestrator に CPU 選択肢なし・GS DLL 欠如は precheck 失敗）。

## 前提（すべて存在すること）

| 項目 | パス（既定） | 備考 |
|---|---|---|
| runner exe | `scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe` | **Release LTCG ライン＝既定（2026-12-14 gate 1・ユーザー指示）**: 正典 wrapper `tools/build/vs_main_release_ltcg.ps1`（= .114 unified-buildonly recipe）。dev ninja ツリー（`PS2Recomp_unified_dev_noltcg_ninja`・増分 `tools/analysis/r004/ninja_main_dev_noltcg.ps1`）は反復開発用 — 性能比較禁止＋release-exe gate が dev/Custom/no-LTCG exe を `-DevExe` 明示なしで開始前ブロック |
| ゲーム ELF | `scratch/extracted/SLPM_666.60` | 原作 ISO からの抽出物。**リポジトリ/配布物に同梱しない**（原作データ・`docs/ai/reference/external-input-paths.md`） |
| GS DLL | `scratch/build/pcsx2gs/Release/pcsx2gs.dll` | pcsx2gs（GPU GS バックエンド） |
| GS resources | `scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref/pcsx2-gs/resources` | GS 設定リソース |
| ポート | 既定 25500/25501（loopback peer） | orchestrator が占用を precheck |

## 一手順（正典コマンド）

```text
# 検証・記録用: background_build 経由（turn を保持しない・終了通知あり）
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start online_battle_<slug> -Command "pwsh -NoProfile -File tools/run/online_battle_start.ps1 -TargetFrames 8000" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# 速い疎通確認（~1.5分・battle entry 6501 を越えて 8000 まで。TargetFrames < 6501 では
# battle に到達せず session established が出ないため FAIL になる — 最小実効値は ~7000）
... -Command "pwsh -NoProfile -File tools/run/online_battle_start.ps1 -TargetFrames 8000 -PortBase 25600" ...
```

直接実行も可（フォアグラウンドで ~1分（TargetFrames 8000）〜 ~16分（150000）):

```powershell
pwsh -NoProfile -File tools/run/online_battle_start.ps1 -TargetFrames 8000
```

### 主要引数

| 引数 | 既定 | 意味 |
|---|---|---|
| `-TargetFrames` | 8000 | GGPO online 目標フレーム。battle entry ~6501（標準 nav）以后 step 継続。wall ≈ (TargetFrames−6500)×~6.1ms ＋ boot ~60s |
| `-TimeoutMs` | 600000 | seat 側の launch_runner bounded wait（超過で runner を kill）。TargetFrames に合わせ必ず増加 |
| `-PortBase` | 25500 | loopback ポート対の基点。seat1=(PortBase, peer PortBase+1)・seat2=反向。他の run と並行するときは変更（例 25600） |
| `-LogPrefixBase` | online_battle | ログ接頭辞（`<base>_seat{1,2}_out/err.log`・scratch/ 配下） |
| `-ExePath` / `-IsoPath` / `-GSDll` / `-GsResources` | 前提表どおり | 上書き可 |

## 内部順序（orchestrator → seat）

1. **precheck**: exe/ISO/GS DLL/GS resources の存在＋ポート空き確認。欠如なら exit 2（FAIL）。
2. **seat 並列起動**: `Start-Process pwsh -File tools/run/online_seat_launch.ps1 -Seat {1,2}`（hidden・非同期）。各 seat が環境変数を組み立て `tools/run/launch_runner.ps1` を呼ぶ。
3. **bounded wait**: 両 wrapper の終了待ち（TimeoutMs+120s の安全側）。seat 内の launch_runner が runner を kill する二重安全。
4. **判定（単純形・ユーザー指示 2026-12-11）**: 各 seat の **終了コード＋ログ証拠**のみで PASS/FAIL: `[gs-backend] mode=gpu` あり ＋ `session established` あり ＋ `loop end frames=N` の N >= TargetFrames。wait は**単純な上限時間（TimeoutMs+2分）で打ち切るだけ**で、判定に影響させない（タイムアウト推計などの間接 FAIL 判定は入れない）。

### seat 環境変数（`online_seat_launch.ps1` が設定・両 seat 共通）

| 変数 | 値 | 意味 |
|---|---|---|
| `PS2X_GGPO_MODE` | online | online ループ（`run()` 経由で GS 初期化される — 2026-12-11 gap 修正後） |
| `PS2X_SCHED_DETERMINISTIC` | 1 | 決定論スケジューラ（両 seat 同 nav で同期 battle entry） |
| `PS2X_ONLINE_NAV` | 1500:75\|2500:75\|3500:75\|4500:75\|5500:75 | START 75連打 nav（frame:count）→ battle entry ~6501 |
| `PS2X_GGPO_ONLINE_TARGET_FRAMES` | 引数どおり | 目標フレーム |
| `PS2X_GGPO_SEAT` / `PS2X_GGPO_PORT` / `PS2X_GGPO_PEER` | seat 番号 / port / 127.0.0.1:peerPort | セット構成・loopback peer |
| `PS2X_GGPO_CONNECT_TIMEOUT_MS` | 60000 | 接続待ち上限 |
| `PS2X_GS_BACKEND` | pcsx2 | **GPU GS**（cpu 不可） |
| `PS2X_GS_AUTHORITATIVE` | 1 | GPU 権威 |
| `PS2X_PCSX2GS_DLL` / `PS2X_PCSX2GS_RESOURCES` / `PS2X_PCSX2GS_CACHE` / `PS2X_PCSX2GS_VSYNC` | 前提表 / `scratch/runs/online_seat$Seat/gs_cache` / 0 | GS DLL・リソース・seat 別 cache・vsync オフ |

## 証拠チェックポイント（成功の判定）

各 seat のログ（`scratch/<prefix>_seat{1,2}_err.log` / `_out.log`）:

| チェックポイント | 行 | 出る場所 |
|---|---|---|
| GPU GS バックエンド | `[gs-backend] mode=gpu` | **out** log |
| GS child 起動 | `[pcsx2gs-open]` | out log |
| battle 到達＋セッション確立 | `[online] battle entry frame=6501 session established` | err log |
| peer 同期 | `[ggpo:event] code=1001/1002/1003` | err log |
| rollback recovery | `[ggpo] add_local_input failed rc=4` の後に `[online] peer caught up at frame N` | err log |
| 完走 | `[online] loop end frames=N inBattle=1` | err log |
| 正常終端 | launch-runner `result=success exit=0` | wrapper stdout（background_build log） |

**PASS 基準（orchestrator・終了コード＋ログ証拠のみ）**: 両 seat exit 0 ＋ `[gs-backend] mode=gpu` ＋ `session established` ＋ `loop end frames >= TargetFrames`。

## 既知の挙動（orchestrator の判定には関与しない・解析用の情報）

- `rc=4`（prediction threshold）→ `peer caught up` で回復するのが正常経路。回数は wall time と drift に比例して増える。
- `[ggpo:event] code=1005 frames_ahead=N`: prediction advance の指標。N が継続的に增大するなら drift（長時間安定性の監視対象）。
- `code=1004`: peer 切断イベント。出現したら cause を切り分けて記録（長時間 run では未観測を期待）。

## 障害時の第一応答

1. **precheck FAIL (exit 2)**: 不足パス/ポート占用を表示どおり解消（ports: 他 run の LogPrefix/PortBase を確認）。
2. **session established まで到達しない**: 両 seat の err log で connect timeout / bind error を確認。ポート対・peer 指定・firewall（loopback は通常不要）を順に確認。
3. **timeout kill**: `-TimeoutMs` を TargetFrames 見込み（wall 式参照）＋余裕で増加。runner 側 hard-stop（missing-target fatal 等）なら err log の停止点を確認。
4. **片 seat のみ FAIL**: 他 seat のログと時刻を照合（同期ずれ・切断）。rc=4 過多なら drift 記録。

## NAT 超えモード（rendezvous + relay・設計: `docs/ai/reference/nat-traversal-design.md`）

`online_battle_start.ps1` / `online_seat_launch.ps1` にパススルー引数あり:

```powershell
# 仲介サーバ起動（別ターミナル/別マシン・設置判断は未決定＝ローカル検証用）
python tools/net/nat_server.py --control-port 47600 --relay-base 47700

# NAT 経由の対戦start（例: relay モード・ループバック検証）
pwsh -NoProfile -File tools/run/online_battle_start.ps1 -NatMode relay -NatServer 127.0.0.1:47600 -NatRoom room1 -TargetFrames 8000 -PortBase 25600
```

| 引数/環境変数 | 意味 |
|---|---|
| `-NatMode` / `PS2X_GGPO_NAT` | `off`（既定・直接 peer）/ `punch`（ホールパンチンク）/ `relay`（リレー経由）/ `auto`（punch → timeout で relay） |
| `-NatServer` / `PS2X_GGPO_NAT_SERVER` | 仲介サーバ `host:port`（rendezvous control port） |
| `-NatRoom` / `PS2X_GGPO_ROOM` | room ID（両側同値） |
| `PS2X_GGPO_PUNCH_TIMEOUT_MS` | auto の fallback 判定（既定 20000） |

- punch 標的 = peer 公開 IP × peer GGPO port（JOIN で報告・NAT_OK で返る）。**NAT が port を保存する環境**で成立（非保存なら timeout → auto は relay へ）。
- relay: 両側とも peer=room relay port。GGPO の source 検証（udp_proto.cpp HandlesMsg）は転送 source=リレー socket で設定 peer と一致し通過する（設計上確認済み）。
- **実 NAT 越え（種別ごとのパンチ有効性・実回線 latency）はローカル検証不可** — 実ネットワーク確認が必要（設計文档に明記）。
- 仲介サーバの**設置・運用・費用は未決定**（提案のみ・nat-traversal-design.md）。

## 関連

- 長時間安定性の記録: `docs/ai/tasks/2026-12-09-ggpo-online-stage.md`（項目1/項目2 節）。
- 旧 per-seat スクリプト: `docs/ai/tmp/online_seat_run.ps1`（履歴・scratch 用。正典は tools/run/ 側）。
- NAT 超え（items 3・設計中）: 現行は loopback のみ。実ネットワーク届く間は本 runbook が正典。