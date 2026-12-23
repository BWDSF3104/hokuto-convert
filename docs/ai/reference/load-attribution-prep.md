# load 帰属分析の準備（save 側 dirty リスト＋sanity check＋全量フォールバック型・2026-12-23・未着手）

`load-reduction-alternative-design.md` の §6.179 判定（全ページ走査型の部分上書きは
不採用）を受けた次点の準備。**実装はしない**。probe の観測結果（相違率 mean 0.0005・
differ ページ median 3・memcmp ≥ memcpy が 98.0%）を前提にする。

## 帰属分析の問い

base load 時に相違するページ集合（live rdram 対 `in.rdram`）が、直近の
`saveStateDelta` で記録された dirty ページ集合と一致するか。一致すれば
「save 側の dirty リストで load 側の走査を置き換え可能」となり、全ページ走査
（memcmp 4,138µs）の代わりに dirty ページのみをコピーできる。

## 準備作業（着手順）

1. **probe の拡張設計**: `PS2X_LOAD_BASE_DIFF_PROBE`（nested `566b9ee`・既定 OFF・
   read-only）に、相違ページのアドレス集合を直近 delta の dirty ページ集合と
   照合する診断を追加する設計を確定する。書き込みは従来どおり全量 memcpy のまま。
   照合対象は `GameState::rdramDirtyPages` 等の save 側記録の実在を確認する
   （実在しない場合は save 側の dirty 記録を追加する設計に切り替える）。
2. **帰属 run**: `load_base_diff_probe_run` と同レシピで probe ON のみ差し替え、
   base n≥30／seat を確保して「相違ページ集合 ⊆ dirty ページ集合」の一致率を実測する。
3. **sanity check の設計**: dirty リストのページ範囲を anchor の実内容と照合する
   判定条件を固定する。不一致時は全量コピーへフォールバックし、決定論を壊さない。
4. **全量フォールバック型の設計**: `PS2X_LOAD_DELTA_PAGES`（既定 OFF・cached bool）
   ON のときのみ delta load で部分上書きを使う。OFF は現行挙動と bit 一致。
   フォールバック発火頻度をログで計測する（発火時は性能効果がなくなるため）。
5. **検証手順**: dev precheck → judge → harness 両モード（専用 profile）→
   2-seat verify → load 実測で base avg／load p50 の改善を確認する。

## 判定基準

- 一致率が 90% 未満なら dirty リスト方式は不採用（帰属は save 側の dirty
  記録の取りこぼしに帰属する）。
- 一致率 90% 以上でも sanity check が不一致を検出してフォールバックする
  設計が無い場合は実装しない。
- `PS2X_LOAD_DELTA_PAGES` ON/OFF で決定論が一致しない場合は即時 OFF に戻す。
