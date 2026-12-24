# MQTT クライアントライブラリ選定の判断材料（2026-12-24・並行作業・選定・導入はしない）

前提: `nat-hole-punch-implementation-design-2026-12-24.md` §3.1／§7。
用途は RoomId トピックへの retain publish／subscribe（QoS 1）・
単一接続・TLS 8883 既定のみ。**本書は判断材料の整理のみで、
ライブラリの選定・導入は行わない**（ユーザー指示 2026-12-24）。
実測（ビルドサイズ・起動コスト）は未実施のため「未実測」と明記する。
出典は各候補の公式／一次資料（GitHub LICENSE・README・公式サイト）。

## 1. 候補比較

| 候補 | ライセンス | Windows | TLS | サイズ・依存 | 導入コスト（本用途） |
|---|---|---|---|---|---|
| Eclipse Paho MQTT C | EPL-2.0 + EDL-1.0（dual・`LICENSE` 確認済み） | 公式が Posix/Windows・VS/CMake ビルド手順あり（pre-built は VS 2013/2015 世代） | `PAHO_WITH_SSL=TRUE` で OpenSSL 必須（`mqtts://` 接続時 `ssl_options` 必須） | 未実測（MSYS2 パッケージ Installed 5.21MB・Package 0.51MB は配布物ベース・本用途の DLL サイズは未測定）。依存: OpenSSL | 中。C API・静的／共有選択可・本プロジェクトの C++17 runner へ C API ラッパー 1 層。retain／QoS 1／自動再接続は標準機能 |
| Eclipse Paho MQTT C++ | EPL-2.0 + EDL-1.0（`LICENSE` 確認済み） | 公式が Posix/Windows・VS 2015+（C++11 要件）・CMake | Paho C 依存・`PAHO_WITH_SSL`（Win32 既定 FALSE・明示 TRUE 必須） | Paho C を内包可（`PAHO_WITH_MQTT_C`）・未実測。依存: OpenSSL | 中。C++ API・Java API ミラー。Paho C を二重に扱う場合は静的リンク構成の確認要 |
| libmosquitto（Eclipse Mosquitto） | EPL-2.0 OR BSD-3-Clause（`libmosquitto.h` の SPDX 確認済み） | 公式が CMake ビルド・`README-windows.md`・Windows インストーラ（2.1.4）あり | `WITH_TLS` で OpenSSL 必須（`libmosquitto_tls.h` の `mosquitto_tls_set`） | 未実測。依存: OpenSSL・pthreads（`loop_start` 用）・cJSON は broker 側 | 中。C API・静的リンク可。broker と同系統のため retain／QoS 1 の挙動確認が容易 |
| MQTT-C（LiamBindle） | MIT（`LICENSE` 確認済み） | PAL 経由で移植可能と謳う（Windows 固有ビルド手順は README 未記載） | README に TLS 言及なし。PAL（`mqtt_pal.h/.c`）経由で OpenSSL 等を自前実装する形になる見込み（要確認・未実測） | 最小（2 ソース・2,000 行未満と公式記載）・依存なし（PAL 自前実装分除く） | 低〜中。MQTT v3.1.1 のみ・単機能。ただし TLS 8883 既定要件のため PAL 実装の追加作業がボトルネックの可能性 |
| 軽量実装の自前実装（NAT 設計 §7 の候補） | プロジェクト内コード | 自前 | 自前（Schannel／OpenSSL 選択要） | 最小・依存なし | 高。retain／QoS 1／再接続のプロトコル実装とセキュリティ監査コストが全候補最大 |

## 2. 判断軸（用途固有）

- TLS 8883 既定が必須要件（NAT 設計 §6）。TLS を標準サポートしない
  候補（MQTT-C・自前）は PAL／自前実装分が実質の導入コスト。
- retain + QoS 1 + subscribe は全候補で標準機能。差は再接続・
  スレッドモデル・ビルド構成の扱いに限られる。
- ライセンスは全候補が permissive 系（EPL-2.0／BSD-3／MIT）で
  商用配布の障壁は同等。EPL 系は EDL-1.0 併記で配布条件が緩い。
- 本用途は 1 接続・短命（対戦開始まで）のため、永続化・
  WebSocket・MQTT v5 の機能は不要。過剰機能は導入コストに
  直結しない。
- サイズ実測は未実施。静的リンク時の exe 増加量は judge 後の
  導入段階で測定する（本書では推定しない）。

## 3. 未決事項（ユーザー判断待ち・本書では決めない）

- ライブラリ選定（上表のいずれか／自前）。
- broker 選定（パブリック HiveMQ 8883／自前）。
- Windows ビルドの静的／共有リンク方針と OpenSSL の同梱方法。

## 4. 設計文書への反映

NAT 実装設計 §7 の「C++ MQTT クライアントの選定（軽量実装の
自前実装／mosquitto C 等）」は本書で候補を 5 件に拡張した。
設計文書の変更は選定後とする（本書は判断材料のみ）。
