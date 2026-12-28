# checkpoint 修正案の設計記録（2026-12-29・実施しない・判断事項）

**Date**: 2026-12-29
**確定した機構**: dev では chain 構築ループ（`sub_001234D0` の `0x123570` bnez）は 2686 回全て `taken=1` で自然には終了せず、host の `eeCheckpointDue()` による関数 yield で chain が短い断片に分断される。未最適化の guest コードは 1 命令あたり host CPU を多く消費するため、壁時計予算の checkpoint が chain 構築の途中で頻発する。

## 案 A: checkpoint 粒度を guest 命令数基準にする

- 中身: `eeCheckpointDue()` の判定を壁時計予算から guest 命令数（または guest サイクル数）基準に変更し、dev / Release で同数の guest 作業ごとに yield する。
- 根拠: chain 分断の直接原因は host CPU 消費量の差。命令数基準なら dev / Release で chain 構築が同程度に進む。
- リスク: checkpoint の目的（host 応答性・GS 提示の鮮度）は壁時計基準。命令数基準では dev の host 負荷が長時間続き、提示遅延が増える可能性がある。決定論: checkpoint は host 側の yield で、guest 状態の進捗には影響しないため drift 0 は維持される（推測・検証要）。
- 戻し方: 判定式の変更は単一箇所で、元に戻すだけで復旧可能。
- 決定論への影響: guest 実行順序は変わらない（yield は再入可能な境界）。rollback 再実行の決定論ゲートで確認する。

## 案 B: chain 構築ループ中の yield 保護

- 中身: `sub_001234D0` のループ（`0x123510`〜`0x12359c`）の間は `eeCheckpointDue()` を抑制し、chain 構築が完了してから yield する。
- 根拠: chain が分断されるのは yield がループの途中で入るため。保護すれば chain は自然に完成する。
- リスク: 保護範囲が広すぎると host 応答性が落ちる。保護フラグの導入箇所（生成コードの label 境界）が不正確だと chain 以外のループにも影響する。決定論: yield 抑制は guest 実行順序に影響しない（推測・検証要）。
- 戻し方: 保護フラグの導入/解除は単一箇所で復旧可能。
- 決定論への影響: guest 状態の進捗は変わらない。決定論ゲートで確認する。

## 判断

- いずれも host/runtime の設計変更であり、mainline 統合・既定化は都度ユーザー判断。本記録では実施しない。
- 推奨: **案 B を推奨する**（理由: chain 構築の完了を保証でき、checkpoint の全体挙動は変えない）。ただし生成コードの label 境界への保護フラグ導入は generator 側の変更に当たり、設計判断を要る。
