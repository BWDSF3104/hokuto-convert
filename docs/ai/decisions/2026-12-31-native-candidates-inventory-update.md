# 簡単で恩恵のあるネイティブ化候補の棚卸し更新（2026-12-31・実装なし）

**Date**: 2026-12-31

## 更新方針

- generator 必須のものは「簡単」に入れない。
- 恩恵は速度だけでなくビルド時間・コード可読性・デバッグ性を含む。
- 候補ごとに「判断不要な範囲」と「判断事項」を分ける。判断待ちで止めず、判断事項は記録して報告に含める。

## 棚卸し

| 候補 | generator 必須 | 恩恵 | 着手可否 |
|---|---|---|---|
| レジスタ保持 stage 1/2（`gpr_shadow`） | いいえ（judge ビルド成果物の統合） | step p50/p95、生成コード量、ビルド時間 | 後回し（ユーザー決定 2026-12-31 02:02 JST）: generator 再開まで後回し。現行 scratch ツリーには未統合 |
| pc ローカル化（関数境界で materialize） | **はい** | 生成コードの定型文削減（可読性・ビルド時間） | 判断事項: generator 変更必須。「簡単」に入れない。pc-shadow 単独は効果なしで閉止済み |
| runtime fast-write 経路 | いいえ | 速度（既に最適化済み） | 完了: `Ps2FastDirectEnabled` static キャッシュ・`Ps2FastRangeIsContiguous` 純粋関数化済み。新規候補なし |
| semantic 入口（E5 named-segment dump） | いいえ（dump のみ） | デバッグ性（意味単位で読める） | 判断不要な範囲: read-only probe の拡張は挙動を変えない（実施済み `1914228d`）。semantic 形式変更は後回し（ユーザー決定 2026-12-31 07:53 JST・必要が出るまで） |
| ビルド時間（part 分割・リンク内訳） | いいえ | ビルド時間 | 判断不要な範囲: 内訳測定のみは実施可。改善策は測定結果を待つ。「速くなった」と測定なしに書かない |
| hot cluster shadow 無条件拡張 | いいえ | 速度 | 閉止: 停止中。同形の再投入をしない |
| generator pilot | **はい** | step p50/p95 | 判断事項: stage 0（`generated_equiv_gate`）未達・exclusive-share ゲート不成立で保留中 |

## 結論

- 現行ツリーで「簡単に入る」新規候補は、測定のみ（ビルド時間内訳）と read-only probe 拡張に限られる。
- 速度系の本格候補（レジスタ保持統合・pc ローカル化・generator pilot）はすべて後回し（台帳 `docs/ai/deferred-ledger.md`）。自己判断で実装しない。
- 既定化・性能主張更新・mainline 統合は行わない。
