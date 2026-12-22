# load 削減の代替方式設計（page-diff 不採用後の次点・設計のみ）

背景: `PS2X_PAGE_DIFF_BASE=1` は load p50 を悪化させ、持続的な決定論崩壊を引き起こしたため既定 OFF 維持（§6.155）。load の支配項は `PS2Runtime::loadState` の 32MB rdram 全量 `memcpy`（base avg ~3.4ms・§6.153 実測）。

## 活かせる材料

- dirty fraction の中央値 0.0355（§6.100・n=817・p90 0.0375）。base load のうち実際に変わるページは平均 3.55% のみ。
- `PS2X_PAGE_DIFF_BASE` の失敗は dirty ページのみ書き込む方式の実装バグ（取りこぼし疑い）であり、dirty fraction 自体の前提は崩れていない。

## 代替案: 検証済み dirty ページの限定コピー（安全側）

1. **anchor からの差分適用**: full/base エントリは従来どおり全量保持。delta エントリは既存の dirty ページリスト（save 側で記録済み）を使って、anchor から変更ページのみをコピーする。page-diff との違いは「load 時に dirty ページを書き込む」のではなく「anchor の内容を検証済みの dirty リストで部分上書きする」点で、dirty リストは save 側の記録であり load 側の推測に依存しない。
2. **検証**: delta リストのページ範囲を anchor の実内容と照合する sanity check（不一致時は全量コピーへフォールバック）。フォールバック時は決定論を壊さない。
3. **ゲート**: 新 env `PS2X_LOAD_DELTA_PAGES`（既定 OFF・cached bool）。ON のときのみ delta load で部分上書きを使う。OFF は現行挙動と bit 一致。

## 検証条件

- harness 両モード PASS（`rb-harness-114`／`rb-harness-full-114`・1200 frames・mismatch −1）。
- battle 成立ゲート PASS・同レシピ judge 間 `checksum_seat_compare` mismatch=0・`PS2X_LOAD_DELTA_PAGES` OFF/ON 両方で。
- `PS2X_LOAD_PROF` 同レシピ比較で base avg／load p50 の改善を確認（現行 Off: base avg 3,475/3,453µs・load p50 3,923/3,894µs を基準）。
- 効果見積もり: dirty fraction 0.0355 なら base load のコピー量は約 3.55% に削減可能で、理論上の base avg 削減は最大 ~3.3ms（実効はオーバーヘッド次第・page-diff の実測が悪化したため楽観視しない）。

## リスク

- dirty リストの取りこぼしは restore 不整合につながるため、sanity check＋フォールバックを必須とする。決定論 FAIL 時は即時 OFF に戻す。
- 既定化は別途ユーザー判断。
