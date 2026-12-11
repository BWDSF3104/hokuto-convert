# GS バックエンド方針: デフォルト GPU / CPU は明示指定のみ / サイレントフォールバック禁止（2026-12-11）

## 決定（ユーザー 2026-12-11）

- GS ラスタバックエンドの**デフォルトは GPU（pcsx2gs バックエンド）**。
- **CPU GS は明示指定のときのみ**: `PS2X_GS_BACKEND=cpu`（レガシー `PS2X_GS_AUTHORITATIVE=0` は明示 CPU 指定として維持・log 出力付き）。
- **サイレントフォールバック禁止**: GPU 意図（デフォルトまたは明示 `pcsx2`/`gpu`）で初期化失敗した場合は**エラー終了**（stderr メッセージ + quick_exit(2)）。CPU へ黙って戻さない。未知の `PS2X_GS_BACKEND` 値も fatal。
- 理由: CPU GS は遅すぎて使い物にならない（実測 ~15-20fps 級 vs GPU ~43-260fps）。

## 背景

- GGPO 期以降の .104 側計測（Step 3 loopback 8000f・phase timing 内訳・旧 Step 4 seat1・single-mode 戦闘窓・item1 バトル探索）はすべて **CPU GS フォールバック下**だった（run env に `PS2X_GS_BACKEND` が無く、log に pcsx2gs 行皆無で実査確認）。
- 一方、歴史的 ~300fps band（r079/r084/r085b/.114 probe）は GPU GS（unified_line_run が `PS2X_GS_BACKEND=pcsx2` を設定）。条件不揃いのまま「戦闘速度低下」が観測されていた一因。
- ユーザー指摘（2026-12-11）: 「CPU フォールバックに意図せずならないようにして。フォールバックではなく環境変数で明示的に指定したときのみ。デフォルトは gpugs。Cpugs は遅すぎて使い物にならない」「cpugs は禁止」。

## 実装（scratch/vendor_unified・commit は検証後）

- `ps2_runtime.cpp`: `tryInitializePcsx2GsBackend`（bool）→ `initPcsx2GsBackend`（`enum class GsBackendInit { Cpu, Gpu, Fatal }`）に変更。
  - `PS2X_GS_BACKEND=cpu` → Cpu（log `[gs-backend] mode=cpu (explicit ...)`）。
  - 未設定/空 → GPU（デフォルト・log `[gs-backend] mode=gpu (default)`）。`pcsx2`/`gpu` → GPU（explicit）。
  - 未知値 → Fatal。`PCSX_GS_AUTHORITATIVE=0` → Cpu（explicit log）。
  - `pcsx2gs::configure` / `initializeConfigured` 失敗 → Fatal（log + 呼び出し側 quick_exit(2)・stderr に設定ヒント）。
- 呼び出し側（runtime セットアップ）: Gpu → `pcsx2gs::Backend` 設定 / Fatal → stderr + `std::quick_exit(2)` / Cpu → 既存の `if (!pcsx2gs::active())` CPU バックエンド生成経路（明示指定のみ到達）。
- 以降の run / 計測は GPU GS 必須。CPU GS run は機能検証（明示オプトイン経路の smoke）以外行わない。

## 影響

- `PS2X_GS_BACKEND=pcsx2` を既に設定する経路（unified_line_run・relay 修正済み profile・launcher ini）は影響なし。
- GS env を設定しない旧来 run はデフォルト GPU になる。GPU 初期化不能（DLL/resources 解決失敗）の場合は**エラー終了**になる（サイレント CPU 実行はしない）。
- CPU GS を期待していた暗黙依存は存在しないことを確認済み（全 GGPO 期計測ログはフォールバックの結果として CPU だった）。

## Supersedes / superseded

- 新方針（既存の GS バックエンド選択決定はなし）。旧「env 不在 → CPU フォールバック」挙動は本決定で廃止。

## 検証

- [x] dev ninja 増分ビルド（`gsdefault_build`・exit 0・33秒・exe 60,158,464 B @ 15:18:35）後: env 無し run（vdef）→ `[gs-backend] mode=gpu (default)` + `[pcsx2-gs] GPU: RTX 3090`/DX11 + boot 2.26 ms/vblank（2041 vblank / 4.61s）（2026-12-11 15:19 JST）。
- [x] `PS2X_GS_BACKEND=cpu` 短時間 smoke（vcpu・target 500）→ `[gs-backend] mode=cpu (explicit PS2X_GS_BACKEND=cpu)` + 完走（機能検証・計測ではない）。
- [x] DLL path 不正 run（vfatal）→ `[pcsx2gs-fallback] dll_load_failed err=126` + `[gs-backend] fatal: pcsx2gs::initializeConfigured failed` → abort・CPU フォールバックなし。