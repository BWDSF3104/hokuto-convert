# /LTCG:INCREMENTAL 同等性評価ラインの設計判断（2026-12-14）

## 文脈

ユーザー指示（2026-12-14・6項目＋補足）: 今後の build のたびに full /LTCG link（数時間級）を走らせないため /LTCG:INCREMENTAL の同等性を確認する。判定基準は**生成コード品質そのものではなく、実行時パフォーマンスと挙動への実用上の影響**。「実用上の影響がなければ incremental 版を日常の Release 確認・GGPO 確認の既定にしてよい。通常 /LTCG は完成品 build のときだけ使う」。
追加28（commit d62a947）の「/LTCG:INCREMENTAL=MS 文書上 byte 同一でなく <0.5% CQ loss・厳密同等性確認不能 → 既定化しない」は、本 task が**同等性の実測確認そのもの**であり、結果（PASS/FAIL）まで「既定化しない」判断は有効（PASS 前に既定化しない = item 5 と整合）。

## 決定

1. **別 build ラインとして incremental 構成を追加**（同一 source manifest・別 profile/build dir）: wrapper `tools/build/vs_main_release_ltcg_incremental.ps1`・build dir `scratch/build/PS2Recomp_unified_ltcg_incr`・manifest class `release_ltcg_incremental`。通常 LTCG ライン（B13 基準）は判定・節目用の基準として残置。**vendor source は変更しない**（同一 source manifest 要件・ReleaseMode.cmake の /LTCG 注入はそのまま）。
2. **vcxproj post-configure patch を link flag の決定手段にする**:
   - 根拠（実測 2026-12-14・B13 vcxproj/rsp）: CMake VS generator は認識済 link flag を structured property に正規化（recipe /LTCG＋ReleaseMode /LTCG → 単一 `<LinkTimeCodeGeneration>UseLinkTimeCodeGeneration</LinkTimeCodeGeneration>`・linker AdditionalOptions は /machine:x64 のみ・rsp の /LTCG は1回）。MSBuild は property から bare /LTCG を出力。/LTCG:INCREMENTAL 用 structured property は存在しない。ReleaseMode.cmake（vendor）は /LTCG を無条件注入 → CMake flags だけでは bare /LTCG との排他 impossible。
   - patch: (1) structured LTCG property 除去（MSBuild の bare /LTCG 抑止）(2) raw `/LTCG:INCREMENTAL`＋引用付き `/LTCGOUT:<固定 .iobj>` を Release|x64 Link AdditionalOptions に注入（独立チェック・冪等・UTF8 no-BOM .NET 入出力）。結果 link.exe は LTCG switch を1つだけ受け取る。
   - 実測: CMake は /LTCG:INCREMENTAL を raw で AdditionalOptions に残した（normalizer が修飾子非認識）→ patch は property 除去＋/LTCGOUT 注入で確定。configure 直後の二重指定（property＋raw）は patch が排他化する。
   - patch は wrapper が configure/build 時に自動再適用（外部 re-configure  でも状態を回復）→「再 configure 再現可」を満たす。
3. **.iobj の置き場を build dir 内に固定**: `/LTCGOUT:"<BuildDir>\ps2xRuntime\ps2EntryRunner.dir\Release\ps2EntryRunner.iobj"`（IntDir 内・MSBuild の自動配置と同一結構）。運用ルール: build dir/.iobj を通常運用で削除しない・Clean しない・re-configure は wrapper 経由（`docs/ai/reference/release-ltcg-incremental.md`）。.iobj 消失時 = 次回 link が full codegen にフォールバック（遅いが安全）。
4. **build dir 名は短的に**（`PS2Recomp_unified_ltcg_incr`）: FetchContent（toml11）の MAX_PATH「Filename too long」実測（91 文字 prefix 失敗・B13 の 86 文字成功・82 文字で成功）。長い名前の dir は deps 取得段階で失敗する。
5. **同等性ゲートは実測比較で判定**（item 4 プロトコル: 挙動=state hash 一致/exit/missing-target/stall・速度=hash なし本番形式 平均/最低/60s未満区間（ばらつき時順序入替＋最小再測）・GGPO=incremental exe 両 seat 8000 完走/session/missing-target・同一 host/env/nav/到達領域）。**PASS 前は incremental を判定 run の既定にしない**（wrapper 既定=通常ライン・incremental exe は明示指定のみ。check_run_exe は両 class を RELEASE_OK だが incremental は note 付きで区別記録）。
6. **PASS 後**: 日常 Release 確認・GGPO 確認の既定 = incremental（ユーザー事前承認済み・item 6）。通常 /LTCG = 節目の最終確認（完成品 build）用に残置。**FAIL 時**: 速度差・挙動差・build 時間の実測値を記録し、incremental=反復確認用・通常=判定用に分離（item 7）。
7. **測定規律**（item 1・3＋訂正指示 2026-12-14 準拠）: 通常 /LTCG の full build を測定目的で繰り返さない（B13=基準1回のみ）。incremental の新規測定 = 初回 build・変更なし再 build・1ファイル変更（compile/link 分離）のみ。**1ファイル変更は実修正への相乗り優先・測定専用の無意味な変更を増やさない**。build 時間記録は条件（host/generator/parallel/cache 状態＝sccache 不在を明記）付き・条件違いの単純比較禁止。

## 影響・状態

- 通常ライン（B13・`PS2Recomp_unified_release_ltcg`）は基準 exe として完了待ち（最終 LTCG link 進行中・中間通知 45m21s @12:47）。完了 → manifest/flagcheck 記録（item 1）。
- incremental ライン: configure＋patch 完了（2026-12-14・vendor clean gate PASS HEAD f7eba674・patched=True・exe/iobj 未生成）。**初回 build は B13 完了後 sequential**（clean 計測・resource 競合回避・`background_build.ps1 start` 経由）。
- 運用手順の正典: `docs/ai/reference/release-ltcg-incremental.md`。build 時間実績: `docs/ai/reference/build-time-records.md`（B13 欄＋incremental 追記予定）。
- 同等性 runs・判定・既定化は B13→incremental build 完了後に実施（追加30 に結果を build時間/速度/挙動/GGPO/既定化可否の分類で記録）。