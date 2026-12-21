# ミス再発防止ルール（恒常）

由来: 2026-12-21 ユーザー指示。同じミスを何度も繰り返すたびに謝罪や個別修正で済ませず、ミスをしない仕組みを確立する。

## 原則

- 失敗が **2 回以上繰り返されたら**、原因を特定し、投入前検証・自動チェック・脚本の fail-fast 化など仕組みで防ぐ手順を文書化して恒常手順として記録し、以後の全投入で実施する。
- §6.90 の投入前検証（`prelaunch-verification-rule.md`・`docs/ai/tmp/prelaunch_check.ps1`）が第一歩。検証項目は失敗のたびに拡充する（個別修正で済ませない）。
- 失敗のたびに「次回注意する」ではなく、該当するチェックを脚本へ追加し、次回投入前に機械的に実行できる形にする。追加した検証はタスクファイルの該当節に記録する。

## 適用済み（2026-12-21）

| 繰り返し失敗 | 原因 | 仕組み化 |
|---|---|---|
| PGO `/PROFILE` の LNK4056（.114 r4・r5・.104 local 3 回） | `/PROFILE` は旧 Performance Tools 用で引数なし。PGO は `/GENPROFILE:PGD=` と `/USEPROFILE:<.pgc>` | canonical profiles 修正（`eaf80355`）＋ `prelaunch_check.ps1` の `/PROFILE:` 禁止・GENPROFILE/USEPROFILE 形式チェック |
| stale CMakeCache でフラグ修正が効かない（r5） | `-Mode build` は Cache 存在時は configure をスキップ | prelaunch ルール §4（フラグ変更時はビルドディレクトリ除去 or 明示 configure）＋ `prelaunch_check.ps1` の `-BuildDir` CMakeCache 実効フラグ照合 |
| timing 版 transform の judge ビルド不可 | 生成 parts が `ps2_frame_prof.h` を include しない | notiming 版で投入＋ `prelaunch_check.ps1` の生成 parts `ps2FrameProf::` 使用時の include 必須チェック |
| トレーニング exe パス誤り | 脚本の exe パスが旧ビルドディレクトリ | `pgo_train_local.ps1` に起動前 `Test-Path`（fail-fast）を追加 |
| perf run 並行ビルドによる汚染 run | .104 で precheck ビルドと perf run の並行 | prelaunch ルール §2-3（並行ビルド禁止） |

## 運用

- 新しい失敗が発生したら、まず原因を実査（ログ・manifest・実効フラグ）してから、本表へ行を追加し、対応する自動チェックを `prelaunch_check.ps1`（または投入脚本の fail-fast）に実装してから再投入する。
- 検証項目の拡充は都度のユーザー確認なしで発見・実施する（ドキュメント整合更新と同扱い）。ただし既定化・mainline 統合等の判断点は従来どおりユーザー判断。
