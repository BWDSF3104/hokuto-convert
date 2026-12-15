# 周期 checksum 照合 N=10 設計（高速hash・実装は性能改善検証後）

**Date**: 2026-12-16 **Status**: 設計のみ（実装は性能改善検証後・A1 周期checksum A/B）。裁定: 方針採用済み（ユーザー 2026-12-16）＝周期checksum照合 N=10＋高速hash併用。

## 目的

online 2seat の desync（seat 間 state 乖離）を、per-frame ObsChecksum（~3ms/frame 汚染・決定論 timing 判定に不向き）ではなく、低コストの周期照合で検出する。N=10（10 フレームごと）。

## 高速 hash 選定

- 現行 entry-gate / state-checksum は FNV-1a-64 を全 rdram（32MB）に適用。FNV-1a は byte シリアルで ~GB/s 未満、32MB で ms オーダー。
- **選定: xxHash64（または同等の multiply-xor 非同期 hash）**。32MB で ~10-30GB/s、32MB ハッシュ ~1-3ms→毎フレームではなく N=10 なら amortized ~0.1-0.3ms/frame。
- 代替（依存追加を避けたい場合）: 既存の multiply-xor rolling hash（`h = (h ^ word) * K` を word 単位）を rdram word 列に適用。依存ゼロ・~GB/s。
- ハッシュ対象: guest rdram 全体（scene/match 状態を含む）。IOP/GS レジスタは従来どおり未計測（state hash と同じ scope）。

## 照合プロトコル

1. 各 seat は N=10 フレームごとに rdram の高速 hash を計算し、`[checksum:N] frame=<f> hash=0x<hex>` を err log へ出す（per-frame ではない・N=10 のみ）。
2. 照合はオフライン（両 seat log の `[checksum:N]` 行を frame で突合）または GGPO event 経由の任意チャネルで Cross-seat 比較。初期実装はオフライン突合でよく、決定論ゲート（rate 1.0・drift 0）の補助証拠とする。
3. entry-gate（battle entry 時 MATCH）は維持し、N=10 は battle 区間の追加監視。

## desync 検出時の挙動

- 乖離検出（両 seat hash 不一致）は **log＋flag のみ**。自動 rollback はしない（rollback は入力乖離用・state 乖離は desync として記録・cause 切り分け）。
- 検出時はその frame の前後の `[ggpo:peer-stats]`・`code=1005 frames_ahead`・rollback 回数を併記し、乖離の発生源（rollback artifact vs real gap）を切り分ける。

## 平均コスト見込み

- xxHash64 32MB ≈ 1-3ms、N=10 なら amortized ≈ 0.1-0.3ms/frame。ObsChecksum（~3ms/frame）の 1/10〜1/30。
- 性能A/B の「probe ON/OFF」計測には影響させない（N=10 checksum は本番 OFF 既定・診断時のみ ON）。

## 実装ゲート

- 実装は性能改善検証（C1・P1a）後。今夜のスケジュールを圧迫する場合は実装せず、本設計を判断待ちとして報告する（ユーザー指示 2026-12-16）。