---
description: 長時間ビルドや runner 待機中の合間にできる作業候補を素早く一覧化する
---

`python tools\analysis\gap_work_probe.py` を実行し、出力から「今すぐできる読み取り中心作業」「次実験準備」「記録更新」を 3〜5 件に絞って提示する。

制約:
- 実行中ビルド/runner の scratch 生成物・build directory は変更しない。
- `schedule_wakeup` や polling で完了を待機しない。
- 候補を選ぶときは、現行 task の Next Action、open known-issues、scratch の status/log を優先する。
- 候補を実施する場合は、docs/ai 記録更新または scratch 内の読み取り専用解析に限定し、mainline 統合や不可逆な変更は行わない。
