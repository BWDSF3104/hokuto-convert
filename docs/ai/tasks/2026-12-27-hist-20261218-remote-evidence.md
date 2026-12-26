# 18日専用114ビルド・実画像evidence

**Status**: 進行中
**Date**: 2026-12-27
**Next Action**: 専用profileを正典更新・限定commit/pushし、114へdetached buildを投入してシングル／GGPOの15画像を比較する

## 意図 / 背景

- 18日exact source `76b0c8042987c2694fe5fd5f9b4b39fb5f8a155d`（tag `checkpoint/old-format-ggpo-20261218`）を、現行・20日と完全に分離して `.114`でビルドし、同一条件のシングル／GGPO 2シート実画像evidenceを比較する。
- ユーザー承認: 18日専用 `workRoot=C:\Build\HokutoConvert_20261218` と専用relay profileを新設し、正典更新・限定commit/push後に投入する。既存成果物と既存profileは変更しない。
- commit対象は今回のprofile新設と本タスクの記録更新のみ。既存の無関係なworking-tree差分はcommitしない。
- 投入後はbuild完了通知を受けて、capture条件・入力・`target_frames=14000`・15 framesを現行分と同じ条件でシングル／GGPO 2シートへ適用する。manifestにmode・judgment・source commit/date・exe・conditionsを明示し、フォルダ直下に `summary.txt` と `contact_sheet.png` を置く。
- 合格基準はタイトル・対戦・最終フレームの正常/異常を現行分と同じ条件の実画像で比較できること。メインセッションで画像を直接Readし、サブエージェントは使わない。
- 長時間処理はdetached起動し完了通知で受ける。sleep・ポーリング・同期待ちでターンを保持しない。104 heavyは最終手段。質問ツールは使えない。

## 調査結果 / 変更内容

- `.114`事前確認: active relay jobs=0、`disk_C_free_GB=1462.7`、`encoding_procs=0`、host gate `state=PASS`、profile_count=179、canonical/live `MATCH`。
- 既存profile正本には無関係な `d09ce14-visual-114` の未コミット差分があるため、通常の `git add` は使わず、HEADを基準に今回のprofile新設だけをcommit対象へ分離する。
- 新規タスク記録: `docs/ai/tasks/2026-12-27-hist-20261218-remote-evidence.md`。旧タスクの過去記録は現状維持し、今回の最新指示は本ファイルに固定する。

## Verification

- stagingはdetached `bgp_2b2e6eef7001C1VbJ3HLO8VrSr`（pid=17236）で `stage_complete` を確認。18日sourceの755ファイル aggregate=`a9b839029fd84139b287064945c90a8296c366a379190ed9394c328662fefd2f`、tools=405ファイル aggregate=`2fcf67c6a8b629803df9cfb10e40b946a99666b586ecb74513dbb45edbde1b59` でlocal/remote一致。generated parts=17、ggpo_nat/registerファイルも存在。
- 入力のSHA256はISO=`322544c84a62dfb442683ae841688e33042c5af8fed1c1284e0c9e1932faad9a`、GS DLL=`2e1f3d20cb1c20cdf61d6c7281671fc624510b32cb7bb7eb0828cd0827669446`、state=`10b085e0dc913696a0d94089fcfed714f95cd6b879e470dd29178e5e7d099e15`、p1=`51621e46326f28fb30313b29974098d92f330d26adf39e87766ed218e25cff18`、p2=`b0b658964d30ecc9b132db1de4c787aa9a210b375a6efe8af1b4003dd928afd2` で一致。
- 専用profile `hist-20261218-build-114`、`hist-20261218-single-114`、`hist-20261218-ggpo-114` を追加し、profile_count=182、canonical/live SHA256=`a3f92497216f44b52583fb7e68fb415350c0aab96427bdb16c2b9d5d89562355` で `MATCH`。既存profile定義は変更せず、backupを各正本の末尾 `.bak-hist-20261218-20261227` に保存。
- commit用profileはHEAD基準の `docs/ai/tmp/relay-profiles-commit.json` に分離済みで、無関係な `d09ce14-visual-114` を含まない。commit・push・build・evidenceは未実施。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
