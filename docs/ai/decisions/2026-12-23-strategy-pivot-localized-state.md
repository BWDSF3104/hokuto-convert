# 主戦略の切り替え: 局所化実行モデルへの移行（確定・2026-12-23）

## 撤回

「ctx 型実行モデルのまま後段局所変換を積み上げて depth 4〜8 へ到達する」という前提は撤回する。根拠: stage 2 採用 5 件・インライン化 1 件目はいずれも harness 等価で step 改善が測定できず（§6.168・§6.172・§6.173・§6.175・§6.176・§6.177）、depth 4 model (a) 残差 −1,043µs は現行候補の上限合算（−325〜−440µs）では届かない（`depth-residual-outlook-after-inline-noeffect.md`）。

## 新主線

ctx は境界インターフェースとして維持し、実行中の正本状態をローカル化する生成器レベル移行を主線にする。順序は以下:

1. **load read-only 診断 probe を最優先で適用する。** base memcpy・delta 適用・その他の load 処理を分解し、相違ページ数・相違率・比較時間・memcpy 時間を計測する。COW・部分復元・semantic state 化は実装しない。相違率 90% 以上なら部分上書きは原理的に無効と確定する（`load-base-diff-probe-procedure.md`）。
2. **現行 battle の hot cluster を再測定する。** battle 限定の時間帰属と direct-call edge 実測を取り、GPR アクセス密度・spill 見込み・時間占有率を照合して pilot 対象を確定する。時間占有率だけで対象を選ばない。`sub_001F6290` は再投入禁止（§6.161・step 回帰）、`sub_001E3480` は GPR 影化対象として不適（reads 29・spills 4・本体小）、`sub_00261470` は positive control 扱い（stage 1 影化で実測改善を確認済みの対象）。
3. **生成器レベル pilot を設計・実装する。** 1 つのホット呼び出し領域に GPR 常駐＋PC ローカル＋限定的な関数境界連結を入れ、境界（外部 call・dispatch・interrupt・再入・save/load・停止）では必ず materialize する。比較は A 現行／B 常駐＋PC ローカル／C B＋ホット direct call 連結の 3 構成。合格基準は step p50 で 400〜500µs 以上削減（または 10% 以上）、p95 悪化なし、depth 4/8 burst でも同方向、再測で再現。100µs 未満の改善、p95/burst 悪化、spill 相殺は中止。複数領域展開で depth 4 残差 1,043µs を埋める見通しが立たなければ全面移行しない。

## 格下げ・停止

- scheduler delta は主線から除外する。judge 枠を使って優先しない（準備物は残す）。
- pc-shadow 次点群は副次改善として後回し。進行中の pilot（`sub_002ACB20`）judge 判定は最後まで完了させるが、次点群の順次投入は主線にしない。
- 無条件の hot cluster shadow 拡張（後段 transform 追加）は停止する。
- block chaining の寄与は 1% 未満として見積もり、主改善として扱わない。

## 測定契約（pilot 判定前に実施）

`docs/ai/reference/measurement-contract.md` を正典とする。理論モデルと rollback harness 実測の計測範囲の違いを明記し、比較対象を統一する。判定は p50 だけでなく p95 と burst 実測で行う。save は full save を含む burst と含まない burst を分離して測る。加重平均 194µs を常に使える前提にしない。

## 記録の反映

- 本 decision が新主線の正典。旧順序表（`depth-residual-candidate-priority.md`・`injection-precheck-checklists.md`・`stage2-injection-plan.md`・`pc-shadow-injection-plan.md`・`inline-injection-plan.md`）は主線として残さず、新主線への差し替え／格下げを明記する。
- 生成器棚卸し（commit `95fa6bc6`）の pilot 合格基準 2% は 400〜500µs（または 10%）基準へ置き換える。
- `backlog.md` は新主線に合わせて更新する。
