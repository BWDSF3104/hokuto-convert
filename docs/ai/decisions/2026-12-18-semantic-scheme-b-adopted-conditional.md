# semantic state scheme (b) 再導出方式を本命採用（条件付き）＋旧形式 GGPO 状態タグ

**Date**: 2026-12-18
**Status**: 決定済（ユーザー決定 2026-12-18）
**対象**: decision-brief 項目 11a「scheme (a)/(b) 採用 — 判断待ち」の決着

## 決定

**semantic state 保存方式として scheme (b) 再導出方式を本命として採用する。**

- **採用確定条件（両方の通過が必要・未充足のため採用は「本命」時点）**:
  1. **全面（全 action）static 確認** — runbook §1.7 基準（tsig 全 run 一定 ∧ 各 (player,act) 群 ssig stable ∧ class coverage 報告＋決定論ゲート全 run 必須）。第一批（C1-C5・2026-12-18）で手法・安定性は確認済、coverage gap 残（部分充足）。
  2. **bone 再導出 rollback test 通過** — 第五批 事前固定基準（restore 後再導出 bone ページが実 T+k と byte-identical・必要 frame ≈16 以上・漏れ連言発火率 ≤1%）。設計済・**未実施**（host 側 capture/restore 実装が必要・実装着手指示待ち）。
- **scheme (a)（content 保存・上限 43,520B/player・導出依存なし）は堅牢代替として保持** — 条件 1・2 いずれかが失敗した場合の fallback。
- **既定化は都度判断のまま**（derive 挙動を env 既定にするかは別ユーザー判断・本決定に含まない）。

## 根拠（証拠・2026-12-18 時点）

- **E4 SUCCESS × 6 run**（SEED＋C1-C5・coverage 第一批）: type_sig 全 run 一定（`0xf74a92d4`）＋ 54 (player,act) 群すべて ssig stable（single-sample 1 群＝P2 act=81 は保留計上）→ template static 前提が対戦到達可能部分集合で成立。
- **決定論ゲート 5/5 DETERMINISTIC**（C1-C5 ON/OFF・`fields_first_diff={}`・全 30 field 一致）→ 計装 nonimpedance。
- **容量優位**: (b) 最小 4B（＋0x68 state base＋entry content）vs (a) 43,520B/player。
- **outside bone prior favourable**（第五批: gF18/tick static で bone 変化 0/253）— 支持だが証明ではない（rollback test 待ち）。
- C2 の E3 FAIL は再解析結論（intro/phase 駆動 stall は slot timer でない）と整合 — E3 は (b) の核心前提ではなく E4 が核心。

## 条件状況（2026-12-18・第一批結果照合）

- **条件 1（全面 static 確認）: 部分充足** — 観測 class（P1 24/231=10.4%・P2 30/243=12.3%・54 群）で基準 (i)(ii) 充足。class gap 残: ブースト dash／投げ／ノックダウン／wakeup／挑発／stage gimmick（未脚本化）＋未観測のキャラ固有 id。補完路＝C6+ 入力拡張／静的 table 列挙／他 state asset（runbook §1.7）。
- **条件 2（rollback test）: 未実施** — host 側 capture/restore 実装が前提（設計: `reference/semantic-implementation-design.md`＋semantic task rollback test 設計節）。実装着手は明示指示待ち。

## 実装設計要件（ユーザー指示 2026-12-18）

実装設計の変更箇所は「**ホスト側（runner の capture/restore/再導出）**」と「**ゲストコード改変**」に明示分割する。ゲストコード改変が必要な場合は理由・差分・決定論影響・切り戻し・env ゲートを付けたパッチとして追跡可能な形で設計に含める。設計正典: `docs/ai/reference/semantic-implementation-design.md`（現状期待: ゲスト改変 0・ホスト側のみ・パッチ数 0）。

## タグ: 旧形式 GGPO 状態 checkpoint

- 注釈付きタグ `checkpoint/old-format-ggpo-20261218`（タグオブジェクト `5d69c48`）を HEAD `c64e205` に作成（ユーザー・2026-12-18・旧形式 GGPO 実装時の状態記録）。
- **2026-12-18 origin へ push 済**（`git ls-remote` で `5d69c485d11e588b16b2ce5543ef23c005564c39 refs/tags/checkpoint/old-format-ggpo-20261218` 確認）。**タグの指すコミットは変更しない**（c64e205 のまま）。

## 関連

- decision-brief 項目 11a（`docs/ai/tasks/2026-12-17-decision-brief.md`）
- semantic task 検証準備節＋第一批 coverage run 結果 subsection（`docs/ai/tasks/2026-12-17-semantic-state-extraction-probe.md`）
- runbook §1.7 全面 static 確認（`docs/ai/reference/semantic-evidence-probe-runbook.md`）
- 実装設計（`docs/ai/reference/semantic-implementation-design.md`）