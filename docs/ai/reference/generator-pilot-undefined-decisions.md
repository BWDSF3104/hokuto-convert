# 生成器 pilot 未定義事項の既定案（2026-12-23・実物根拠・判断待ちなし）

`generator-design-crosscheck.md` の未定義事項 3 件について、既存の生成器設定・発行コードの実物を根拠に既定案を決めたもの。判断が割れるものは選択肢と推奨を明記する。

## 1. 設定ファイルの形式

- **既定案: TOML の `shadowTargets`（関数名の一覧）**。`ps2_recomp` は `config.toml` を入力とし（`src/runner/main.cpp:10`）、`RecompilerConfig`（`types.h:176`）は `skipFunctions`（`std::vector<std::string>`・TOML キー `skip`・`config_manager.cpp:100,298`）という同型の precedent を持つ。`shadowTargetFunctions` を `std::vector<std::string>` として追加し、TOML キーは `shadowTargets` とする（関数名は生成物名 `sub_001D64B0_0x1d64b0` 形式）。
- 選択肢: (a) 関数名の一覧（推奨）／(b) 関数アドレス範囲（`0x1d64b0-0x1d7fff` 等）。(b) は範囲外の関数まで巻き込むリスクがあるため推奨しない。
- 既定は空集合（現行発行と同一）。env 変数での実行時指定はしない（生成物が再現可能であることが前提のため、設定ファイルに記録する）。

## 2. 発行ヘルパー集約の要否

- **既定案: 集約しない（各ファイルの文字列分岐のみ）**。`codegen_helpers.h` は現状 `formatFloatLiteral`／`vuMaskExpr` の 2 ヘルパーのみで、GPR マクロ発行は 12 ファイルに散らばっている。集約すると発行ヘルパーのシグネチャ変更が全 Translator に波及し、回帰の切り分けが難しくなる。最小変更（各ファイルでモード条件で `GPR_*`／`SHADOW_*` を分岐）で十分であり、集約は将来の別タスクとする。
- 選択肢: (a) 各ファイルの文字列分岐（推奨・最小変更）／(b) 発行ヘルパーへの集約（将来）。判断が割れる場合は (a) を採用する。

## 3. C 構成のネストした連結

- **既定案: ネストした連結は禁止する（1 段のみ）**。連結対象の callee 内に direct call がある場合は、その direct call は連結せず通常の direct call（materialize 付き）として発行する。理由: ラベル名前空間化と `return` → `goto done` 置換の二重適用は、callee の境界（外部 call・dispatch・return）の materialize 規則を二重に適用することになり、検証コストが跳ね上がる。
- 選択肢: (a) 1 段のみ（推奨）／(b) 任意の深さまで再帰展開。判断が割れる場合は (a) を採用する。
