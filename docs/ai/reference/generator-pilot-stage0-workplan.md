# 生成器 pilot 段 0 作業分解（実ソース照合済み疑似 diff から・2026-12-23・未着手）

`generator-pilot-stage0-pseudo-diff.md`（実ソース照合済み）から、着手可能な単位に
分解したもの。**実装着手は exclusive share ゲート判定と判断点提示の後**。
疑似 diff の行番号は 2026-12-23 の現行ソースと一致を確認済み。

## 前提（ゲート判定後に確認）

- exclusive share ゲートが PASS（適格関数上位 2 件合計 ≥ 800µs、50% 仮定）。
- pilot 対象関数が確定している（ゲート判定文書に明記）。
- 段 0 単体では生成物が変わらないため judge 枠は差分 0 確認用に 1 回のみ。

## 作業分解

| # | 作業 | ファイル | 完了条件 | 検証 |
|---|---|---|---|---|
| 0.1 | `RecompilerConfig` に `shadowTargetFunctions`（既定は空）を追加 | `ps2xRecomp/include/ps2recomp/types.h:187` の隣 | コンパイルが通る・既定で空 | `ps2xRecomp` ビルド |
| 0.2 | TOML `shadowTargets` の読み書き（`skipFunctions` 同型・general 優先） | `ps2xRecomp/src/lib/config_manager.cpp:100/104/298` | `config.toml` に書くと格納される・不在時は空のまま | 設定読み込みの単体確認 |
| 0.3 | `CodeGenerator` に対象集合の保持と `isShadowTarget()` | `ps2xRecomp/include/ps2recomp/code_generator.h:58/69` 付近 | 空集合で常に `false` | ビルド |
| 0.4 | `generateFunction` で `isShadowTarget` を 1 か所だけ評価し `setShadowTarget` へ渡す | `ps2xRecomp/src/lib/code_generator.cpp:285` | 発行ループに分岐なし | 差分 0（0.6） |
| 0.5 | `FunctionEmitter` に `m_shadowTarget`＋setter を追加（発行は不変） | `ps2xRecomp/include/ps2recomp/Emitters/function_emitter.h`・`ps2xRecomp/src/lib/function_emitter.cpp:82` | `(void)m_shadowTarget` のみ・発行文不変 | 差分 0（0.6） |
| 0.6 | `ps2_recompiler.cpp` で `shadowTargets` の selector 解析・重複/未知 ID は throw（fail-closed）、`setShadowTargetFunctions` を接続 | `ps2xRecomp/src/lib/ps2_recompiler.cpp:905/1051-1052` 付近 | 重複・未知 ID でエラー終了・既定は空集合 | 0.7 |
| 0.7 | 空集合で連続 2 回全量再生成し差分 0 を確認 | 生成物（live と照合） | `generated_equiv_gate.py` ハードゲート違反 0・count drift 0・2 回とも | judge 枠 1 回（差分 0 確認用） |

## 変更しない箇所（空集合不変の担保）

- `function_emitter.cpp:147`（ヘッダ）・`:154`（entry switch）・`:163`（先頭 pc store）・
  `:173`（命令ループ）・`:181`（ラベル）・`:259`/`:277`（pc store）・`:306`（関数末尾 pc）。
- `control_flow_emitter.cpp`・Translator 12 ファイル・`jump_table_switch_emitter.cpp`。
- `ps2_recompiler.cpp:2511` の探索用 `CodeGenerator` は設定を持たないため setter を呼ばない。

## 着手後の段 1 以降

段 1（Translator／Helper の発行先切り替え）以降は `generator-pilot-workplan.md` の
作業段表に従う。段 0 の差分 0 確認が取れてから段 1 へ進む。
