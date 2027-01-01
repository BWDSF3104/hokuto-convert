# 脚本管理と投入前機械検証（恒常ルール）

由来: 2026-12-24 の連続失敗（MAX_PATH で configure 失敗・生成物
コピー漏れで C1083・混ぜ構成（古い手書き＋現行生成物）で
リンク／コンパイル失敗・`$pid` への代入で脚本クラッシュ・
GLOB 陳腐化でリンク未解決）。今後のジョブ投入で毎回適用する。

## 脚本の置き場とテスト

- **長期利用する脚本は `docs/ai/tmp/` に置かない。** 正規の
  置き場は `tools/` 配下（ビルド: `tools/build/`・回帰ゲート:
  `tools/rollback_gate/`・解析: `tools/analysis/` 等）。
  `docs/ai/tmp/` は当該セッションで捨ててよい使い捨て
  （実験・一時解析）のみ。tmp で作った脚本が 2 回以上使われ
  たら正規置き場へ移し、tmp 原本は削除する。
- **自動テストを付ける。** 失敗ケースで止まることと正常
  ケースで通ることを自動テストで実証する（ビルド脚本・
  ゲート脚本・生成器補助脚本は必須）。テストは
  `tools/<area>/tests/` に置き、リポジトリルートから実行する。
  使い捨て脚本のテスト免除は、**2 回目に使われた時点で
  `tools/` 配下＋テストへ昇格する条件**と、**投入入口
  （`launch_job.ps1`／`prelaunch_check.ps1`）が tmp 脚本を
  拒否する仕組み**のセットの場合のみ可。どちらか欠ければ
  免除しない。判別力のある確認（ゲート・検証）は免除しない。
- **事前検証は速い項目のみ。** 重い項目（コンパイル等）は
  最初から入れない。`prelaunch_check.ps1`／`launch_job.ps1`
  はパス長・ファイル存在・パース・ハッシュ照合のみで完結させる。
- **使い方を明記する。** 引数・既定値・エラー時の挙動を
  脚本ヘッダーに書く。誤用時は fail-fast で止め、正しい
  使い方（usage）を示す。必須引数不足・パースエラー・
  予約変数への代入は投入前に検出する。

## 投入前機械検証（入口で実施・fail-fast）

ビルド／run の投入前に、機械検証を入口で実施する。駄目な
場合は投入せず、理由を示して即エラーで止める。**C++ の
事前コンパイル（precheck）は行わない**（2026-12-24 廃止・
`docs/ai/rules/precheck-sync-execution.md`）。検証は機械的
なもののみとし、コンパイルエラーは judge ビルドのコンパイル
段階で検出する。

検証項目（`tools/build/prelaunch_check.ps1`・
`tools/build/vs_main_release_ltcg.ps1` に組み込み済み）:

1. **パス長**: ビルド配下の最長パス（実測＋FetchContent
   サブモジュールの予測パス）が 260 字未満であること。
2. **必要ファイル**: 生成物を含む必須ファイル（生成 parts
   17 件＋ヘッダー 3 件＋`ggpo_nat.*`＋`third_party` 等）
   が揃っていること。コピー漏れを検出する。
3. **ビルド環境**: `cmake`・`vcvars64.bat`・`ninja`
   （Ninja 使用時）が導入されていること。
4. **ソース一覧**: `file(GLOB)` 対象の `.cpp` が既存
   build dir のソース一覧に含まれていること。取りこぼし
   があれば再 configure が必要なため投入を止める。
5. **脚本の静的健全性**: 投入脚本がパースを通り、予約
   自動変数（`$pid`・`$host`・`$home`・`$input`・`$args`・
   `$error`・`$myInvocation`・`$psitem`・`$this`）への
   代入がないこと（`=` と `foreach ($x in)` の両形式）。
6. **同一コミット由来**: 生成物と手書きコードが同一
   コミット由来であること。worktree ビルドは生成物の
   出所を `-GeneratedSourceDir` で明示し、HEAD 一致と
   ファイルのバイト同一を確認する。混ぜた構成は止める。
7. **長期脚本の置き場**: 投入脚本が `docs/ai/tmp/` 配下の
   場合は止める（`prelaunch_check.ps1` の `-ScriptPaths`
   検証＋`launch_job.ps1` の入口検証）。
8. **evidence slug 未使用**: evidence 置き場（`evidence/`・
   `scratch/evidence/`）に同名 slug が既にあれば投入を止める。

## 投入入口の 1 本化（2026-12-24）

ローカルジョブ（ビルド／run）の投入入口は
`tools/run/launch_job.ps1` 1 本とする。入口で上記 1〜8 を
検証し、通らなければ投入しない。直接 `background_build.ps1
start` を呼ぶ経路は廃止する（.114 remote は
`background_build_remote.ps1` のまま）。C++ の事前コンパイルは
行わない（上記どおり）。テストは
`tools/run/tests/test_launch_job.ps1`・
`tools/build/tests/test_prelaunch_check.ps1`。

既存の `docs/ai/rules/prelaunch-verification-rule.md`
（nested クリーン・生成ハッシュ・フラグ実効値・stale
CMakeCache 回避・exe／manifest 整合・同一レシピ・並行
ビルド禁止）は本ルールと併用する。検証項目は失敗のたび
に拡充する（個別修正で済ませない）。
