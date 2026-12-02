# DriveReview Stage 3 分割再生成と main 側比較ゲート — 報告（2026-12-02）

タスク: `docs/ai/tasks/2026-12-02-drivereview-stage3-split-compare.md`

## 完了した件数／総数

**6 / 6 件完了**（全項目完了）。ただし項目5のゲート自体は**不成立**と判定し、review 系統は閉鎖された（`decisions/2026-12-02-review-line-closure.md`）。

## 各項目の結果

- **項目1 保全コミット**: 完了（セッション内の保全コミット系列 `2d2969f` 以降）。
- **項目2 状態記録是正**: 完了（tsv・DriveReview 関連 Status を diag127 飽和・Stage3 停止の実態へ更新）。
- **項目3 harvest/audit の FUN_*.cpp 対応と 0x11F570 の実態**: 完了。`0x11F570` は review generated 内に**生成済み**（`FUN_0011f570_0x11f570`・switch case 付き・part_000）で、前回報告（2026-12-01）の「未生成」記述は**誤り**（harvest/audit が part 形式と `sub_` しか走査していなかったための誤観測）。table 未登録（`[32090]` 欠落）が実体で、apply 後 post-audit PASS。
- **項目4 Ghidra 境界前処理と再生成**: 完了（重複境界前処理・`FUN_001cc430` を内部開始点 3,977 件ベースの非重複区間へ分割・combined+grouped 17 parts 適用・頭区間欠落は backup 巨大 head 復元 overlay で回避。恒久課題として backlog P0）。
- **項目5 開発ビルドと比較ゲート**: 実施完了・**ゲート不成立**。
  - 到達 vblank: 再生成前 214（0x27e7f8 head 循環）・再生成後 **2523**（0x10cac0 kernel polling・request init 未実行）
  - `0x11F570` 突破: **Yes**（run2 以降・request init 実行・heap request 0x1700000 記録）。再生成後はチェーンが手前で停止し未通過
  - `0x1fb5f0` 到達: **No**
  - state hash DETERMINISTIC: review run は sample 0 件（vblank 100 前の停止）のため **N/A**
  - heap margin 非悪化: 非悪化（`callbackTop=0x1fd8000..0x1fdc000`・`allocFailCount=0`・host heap 未拡張）
  - 画面確認: 全面 black（ユーザー実測）。再生成後も描画なし（dma/gif/gsw 0）
  - Stage3 成否判定: **失敗**。分割 body の fall-through 前提と dispatch table 意味の不一致が根本（巨大 head の線形実行が運んでいた起動チェーンを分割生成が再現できない）。移行所見: review 系統閉鎖・メイン側クラッシュ調査（diag128・0x1fb510）と採取装置（R013）移植で継続。
- **項目6 報告**: 本ファイル（完了）。

## ビルド所要時間（review Ninja 系統・heavy サイクル）

| slug | 結果 | 経過 |
|---|---|---|
| build_1 | link 失敗（LNK2019 1件） | 28分07秒 |
| build_2 | 成功（link のみ・head obj 再利用） | 13分52秒 |
| build_3 | compile 失敗（apply EOF 挿入） | 4分01秒 |
| build_4 | 成功（header 変更で全再コンパイル） | 56分23秒 |
| build_5 | 成功（同型） | 56分台 |
| build_6 | 成功（runtime 単体増分） | 3分2秒 |
| build_7 | 成功（unity+part 増分） | 4分46秒 |
| build_8 | 成功（再生成 full） | 58分11秒 |

監視の誤報告（notify `exit:0` だが実際失敗）2 件（build_1/build_3）は完了判定をログ末尾+成果物 mtime/size で行う運用として `known-issues/KI-20261202-19` に記録済み。
