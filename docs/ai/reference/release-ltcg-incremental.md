# Release LTCG:INCREMENTAL 系統（反復 build 高速化ライン・同等性評価中）

作成: 2026-12-14（ユーザー指示「/LTCG:INCREMENTAL の同等性を確認してください。今後の build のたびに数時間かかる運用は避けることが目的」）。
目的: 反復 build の毎時に full /LTCG link（数時間級・B13 実測中）を走らせないこと。incremental link（.iobj 再利用）で反復成本を落とす。生成コード品質そのものは目的ではなく、**実行時パフォーマンスと挙動に実用上の影響がなければ**日常の Release 確認・GGPO 確認の既定にしてよい（ユーザー補足）。

## 構成（通常ラインと別 profile・別 build dir・同一 source manifest）

| 項目 | 通常 LTCG ライン | incremental ライン |
|---|---|---|
| wrapper | `tools/build/vs_main_release_ltcg.ps1` | `tools/build/vs_main_release_ltcg_incremental.ps1` |
| build dir | `scratch/build/PS2Recomp_unified_release_ltcg` | `scratch/build/PS2Recomp_unified_ltcg_incr` |
| exe | `<BuildDir>/ps2xRuntime/Release/ps2EntryRunner.exe` | 同（incremental dir 配下） |
| link flag | `/LTCG`（structured property 経由） | **`/LTCG:INCREMENTAL`**（raw token）＋ **`/LTCGOUT` 固定** |
| .iobj | （MSBuild 自動・incremental 利用なし） | **固定: `<BuildDir>\ps2xRuntime\ps2EntryRunner.dir\Release\ps2EntryRunner.iobj`**（build dir 内・反復 link で再利用） |
| manifest class | `release_ltcg` | `release_ltcg_incremental`（ltcg.mode=incremental・iobj 情報記録） |
| source | vendor clean gate・同一 source dir・同一 compile flags・同一 PS2X options | 同（**同一 source manifest**・build 設定差のみ） |

- **build dir 名は短的に**: `PS2Recomp_unified_ltcg_incr`（27 文字）。長い `..._release_ltcg_incr` では FetchContent（toml11）が Windows MAX_PATH「Filename too long」で失敗（2026-12-14 実測・B13 の 86 文字 prefix は成功 → 91 文字は失敗 → 82 文字に短縮して成功）。
- **vcxproj patch（wrapper が configure/build 時に自動・冪等）**: CMake VS generator は認識済 link flag を structured property に正規化する（実測: recipe /LTCG ＋ ReleaseMode.cmake /LTCG → 単一の `<LinkTimeCodeGeneration>UseLinkTimeCodeGeneration</LinkTimeCodeGeneration>`・linker AdditionalOptions は /machine:x64 のみ）。MSBuild はこの property から bare /LTCG を出す。/LTCG:INCREMENTAL 用の structured property は存在せず、ReleaseMode.cmake（vendor・同一 source manifest 要件により**変更禁止**）は /LTCG を常時注入する → patch が (1) structured property を除去（MSBuild の bare /LTCG 抑止）・(2) raw `/LTCG:INCREMENTAL` ＋ 引用付き `/LTCGOUT:<固定 .iobj>` を Release|x64 の Link AdditionalOptions に注入（各フラグ独立チェック・冪等）。結果: link.exe は LTCG switch を**ちょうど1つ**（/LTCG:INCREMENTAL）だけ受け取る。実測（2026-12-14）: CMake は /LTCG:INCREMENTAL を raw で残し（normalizer が修飾子非認識）、property は生成 → patch は property 除去＋/LTCGOUT 注入で確定状態に。
- **sccache**: `PS2X_ENABLE_SCCACHE=ON` 指定だが本機に sccache 未導入（「sccache not found; continuing without compiler launcher」）→ compile はキャッシュなしの実時間。build 時間記録に含めること。

## 運用ルール（build dir と .iobj を通常運用で消さない）

1. **incremental build dir を削除しない**（通常運用で）。削除＝全再 compile＋full codegen link。
2. **固定 .iobj を削除しない**。消失時＝次回 link が full codegen にフォールバック（遅いが安全・incremental 性は失われる）。
3. **この build dir に対する Clean（MSBuild/CMake）を実行しない**（IntDir・.iobj を消す）。
4. **re-configure は wrapper 経由のみ**（`-Mode configure`）。patch は configure 時＋build 時（状態検出時）に自動再適用。外部 re-configure は patch を戻す → wrapper build が再検出・再適用。
5. 通常ライン（`PS2Recomp_unified_release_ltcg`）の dir/exe/.iobj は incremental wrapper が一切触らない（両ライン独立）。

## 記録項目（ユーザー指示 item 3）

- **初回 build 時間**（full compile＋初回 incremental link = full codegen 級）。
- **変更なし再 build 時間**（MSBuild up-to-date 動作をそのまま記録）。
- **runtime 側 1ファイル変更時の compile 時間と link 時間を分離記録**（`docs/ai/tmp/measure_build_incr.ps1` は touch ベースの分離計時用）。**実修正への相乗り優先・測定専用の無意味な変更を増やさない**（ユーザー指示）。
- 条件記録: host/generator/parallel/cache 状態（sccache 不在）・source manifest。条件違いの単純比較禁止（build-time-records.md の規則）。

## 同等性プロトコル（item 4-7・判定は PASS/FAIL で記録）

通常 LTCG（B13 基準 exe）と incremental 版を **同一 host・同一 env・同一 nav・同一到達領域**で比較:
- **挙動**: battle entry 通過・exit code・missing-target・stall/freeze・**state hash 一致**（`tools/analysis/r011_state_hash_compare.py`）。
- **速度**: hash なし本番形式で**平均・最低・60/s 未満区間**。run 間ばらつきがあれば**順序を入れ替えて最小限の再測**。
- **GGPO**: incremental 版 exe を両 seat・8000 frame 完走・session 成立・missing-target 確認。
- manifest と run log（run_log_header の manifest_class）で通常/incremental を区別（item 5）。

## 既定化ルール（item 5-7）

- **同等性 PASS 前**: incremental 版を速度判定・GGPO 判定の**既定にしない**（wrapper 既定 = 通常 LTCG ライン維持・incremental exe は明示指定の同等性 test でのみ使用。check_run_exe は両 class を RELEASE_OK だが incremental は note 付き）。
- **PASS 後**: 日常の Release 確認・GGPO 確認の既定を incremental 版へ切り替えてよい（**ユーザー事前承認済み**・item 6）。通常 /LTCG は**節目の最終確認（完成品 build）用**に残す。
- **PASS できない場合**: 速度差・挙動差・build 時間の実測値を記録し、incremental 版は**反復確認用**・通常 /LTCG は**判定用**として分離（item 7）。

## 状態（2026-12-14 更新）

- **初回 build 完了**: .114・2398.7s（exe 59,237,888 B・`805015a5…`・manifest `3d99e47a…`・iobj 366,405,261 B build dir 内保持・build-time-records.md）。B13（通常ライン基準）も完了: 1時間4分28秒・flagcheck PASS・exe `b94550ed…`（追加38 で sha256 再検証済）。
- **同等性判定（tasks 追加37/38）**: 挙動ゲート **不 PASS** — incremental exe は parts_savevucode/parts_save が run 毎揺れ（通常 exe は 3 run 決定論）・コア28フィールド一致 → savevucode は判定field使用不可。**ユーザー保留（2026-12-14 17:13 JST）: incremental 既定化せず・正典 = full /LTCG**（機構調査・速度 run・GGPO 8000 は保留・再開条件は tasks 追加37 ユーザー決定節参照）。
- 区分2/3 build 時間: **defer**（相乗り優先・相乗り対象 build なし）。
- Track C（.104 B13 exe 速度最小確認）: 完了 PASS（追加38・avg 58.7 vblank/s・Strata 競合数値）。
- 運用ルール（build dir/.iobj 削除禁止・wrapper 経由 re-configure 等）は有効。詳細な設計判断: `docs/ai/decisions/2026-12-14-ltcg-incremental-equivalence.md`。build 時間実績: `docs/ai/reference/build-time-records.md`。