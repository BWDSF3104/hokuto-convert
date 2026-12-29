# yield 保護の実装記録（2026-12-29・ユーザー決定）

**Date**: 2026-12-29

## 決定

- dev 黒化は chain 構築中（`sub_001234D0`）の host `eeCheckpointDue()` yield で chain が分断されるため、chain 構築が完了するまで yield を遅らせる保護で修正する。checkpoint 粒度を guest 命令数基準に変える案 A は採用しない。

## 実装（scratch nested repo `944d1c7`）

- `EeScheduler::checkpointDue` の時間スライス期限分支のみを保護対象とする。`m_checkpointPending`・`m_stopRequested`・タイマ deadline・`nextDeadlineCycle` の yield は遅延させない（意味論上の yield）。
- 連続する時間スライス yield を最大 512 回まで遅延させる（`m_timeSliceSuppressStreak`）。上限を超えれば yield を実行し、ストリークをリセットする。任意の true 返却でもストリークをリセットする。
- checkpoint 自体の意味は変えていない: yield は host 側のスケジューリング点であり、guest 状態の進捗には影響しない。決定論は rb-harness で確認する。

## 保護範囲と上限

- 範囲: `checkpointDue` の時間スライス期限分支のみ。chain 構築ループの後方辺（`0x123570` bnez）で呼ばれる `eeCheckpointDue()` が時間スライス yield を受けた場合に遅延する。
- 上限: 連続 512 回。chain は最大約 240 タグで構築されるため、保護が chain 完了を保証する余裕がある。host 遅延は最大 512 回分の後方辺呼び出しに制限される。
- 戻し方: `EeScheduler.cpp` の時間スライス分支と `ee_scheduler.h` のストリーク変数のみで復旧可能。

## 検証計画

- dev ビルドで VS2P 対戦ルート（StateLoadAt 4200・`asset_vs2p_charselect_p2.bin`）の基本 15 枚 capture（メニュー・バトル中・最終フレーム）を Release 正常参照と比較する。何か映っていれば OK にせず参照比較で判定する。
- Release 側の決定論（rb-harness full/delta）・表示回帰を確認する。
