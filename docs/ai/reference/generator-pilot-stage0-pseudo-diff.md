# 生成器 pilot 段 0 変更差分案（疑似 diff・実装しない・2026-12-23）

`generator-pilot-stage0-checklist.md` の段 0（対象関数集合の仕組みのみ・発行経路は変更しない）の変更案。実ソースの該当箇所を確認したうえで疑似 diff として文書化する。**本ファイルの diff は適用しない**。段 0 の合格条件は「対象集合が空のとき全量再生成の差分 0 件（連続 2 回）」。

## 空集合時の分岐位置（核心）

- 判定は `CodeGenerator::isShadowTarget(name)` 1 か所に集約し、`unordered_set::contains` のみで判定する。集合が空なら常に `false`。
- 呼び出し位置は `CodeGenerator::generateFunction`（`code_generator.cpp:285`）の先頭 1 か所のみ。`FunctionEmitter`（ヘッダは `include/ps2recomp/Emitters/function_emitter.h`）の `setShadowTarget(bool)` で受け渡すが、**段 0 では発行文の分岐に一切使わない**（記録のみ）。したがって空集合時は発行ループ（`function_emitter.cpp:173` 以降）の到達コードが現行と同一パスを通り、出力はバイト単位で不変になる。実ソース照合（2026-12-23）: `types.h:187`・`config_manager.cpp:100/104/298`・`code_generator.cpp:285`・`function_emitter.cpp:77/82`・`ps2_recompiler.cpp:905/1051-1052` の行番号は現行と一致。
- 設定の既定は空集合（`types.h` のメンバ初期化）。`config.toml` に `shadowTargets` が無ければ `loadConfig` は触らず空のまま。

## 疑似 diff

```diff
--- a/scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/types.h
+++ b/scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/types.h
@@ -187,1 +187,2 @@
         std::vector<std::string> skipFunctions;
+        std::vector<std::string> shadowTargetFunctions; // pilot stage 0: empty = legacy emission

--- a/scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/config_manager.cpp
+++ b/scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/config_manager.cpp
@@ -102,4 +102,12 @@
             else if (data.contains("skip") && data.at("skip").is_array())
             {
                 config.skipFunctions = toml::find<std::vector<std::string>>(data, "skip");
             }
+            // shadowTargets mirrors skipFunctions (general preferred, data fallback).
+            // Absent key -> leave empty (legacy emission). Non-array -> parse error via toml::find.
+            if (general.contains("shadowTargets") && general.at("shadowTargets").is_array())
+            {
+                config.shadowTargetFunctions = toml::find<std::vector<std::string>>(general, "shadowTargets");
+            }
+            else if (data.contains("shadowTargets") && data.at("shadowTargets").is_array())
+            {
+                config.shadowTargetFunctions = toml::find<std::vector<std::string>>(data, "shadowTargets");
+            }
@@ -298,1 +306,2 @@
         general["skip"] = config.skipFunctions;
+        general["shadowTargets"] = config.shadowTargetFunctions;

--- a/scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/code_generator.h
+++ b/scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/code_generator.h
@@ -58,1 +58,3 @@
         void setConfiguredJumpTables(const std::vector<JumpTable> &jumpTables);
+        void setShadowTargetFunctions(const std::unordered_set<std::string> &targets);
+        bool isShadowTarget(const std::string &functionName) const; // false when empty
@@ -69,1 +71,2 @@
         std::unordered_map<uint32_t, Symbol> m_symbols;
+        std::unordered_set<std::string> m_shadowTargets; // empty = legacy emission only

--- a/scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/code_generator.cpp
+++ b/scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/code_generator.cpp
@@ -285,4 +285,8 @@
     std::string ps2recomp::CodeGenerator::generateFunction(...)
     {
         FunctionEmitter emitter(*this);
+        // Stage 0: single decision point. Empty set -> false for every function,
+        // and the emitter does not branch emission on this flag yet.
+        emitter.setShadowTarget(isShadowTarget(function.name));
         return emitter.emit(function, instructions, useHeaders);
     }

--- a/scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/Emitters/function_emitter.h
+++ b/scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/Emitters/function_emitter.h
@@ -16,1 +16,3 @@
         explicit FunctionEmitter(CodeGenerator &codeGenerator);
+        // Stage 0: flag only; emission does not branch on it yet.
+        void setShadowTarget(bool shadowTarget) { m_shadowTarget = shadowTarget; }
@@ -21,1 +23,2 @@
         CodeGenerator &m_codeGenerator;
+        bool m_shadowTarget = false;

--- a/scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/function_emitter.cpp
+++ b/scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/function_emitter.cpp
@@ -82,1 +82,3 @@
         CodeGenerator &cg = m_codeGenerator;
+        // Stage 0: recorded only. Emission below is unchanged; stage 1+ branches on it.
+        (void)m_shadowTarget; // no emission change in stage 0

--- a/scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/ps2_recompiler.cpp
+++ b/scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/ps2_recompiler.cpp
@@ -905,4 +905,18 @@
             for (const auto &name : m_config.skipFunctions) { ... } // unchanged
+            // shadowTargets: same selector parsing as skipFunctions; duplicates fail closed.
+            m_shadowTargets.clear();
+            for (const auto &name : m_config.shadowTargetFunctions)
+            {
+                const FunctionSelector selector = parseFunctionSelector(name);
+                if (!selector.name.empty() && !m_shadowTargets.insert(selector.name).second)
+                {
+                    throw std::runtime_error("duplicate shadowTargets entry: " + name);
+                }
+            }
@@ -1051,2 +1065,3 @@
             m_codeGenerator = std::make_unique<CodeGenerator>(m_symbols, m_sections);
             m_codeGenerator->setReporter(&m_reporter);
+            m_codeGenerator->setShadowTargetFunctions(m_shadowTargets);
@@ generation loop end (after outputFunctions are built, before writing output) @@
+            // Fail closed: every shadowTargets entry must match a generated function.
+            for (const auto &target : m_shadowTargets)
+            {
+                if (std::none_of(outputFunctions.begin(), outputFunctions.end(),
+                                 [&](const Function &f) { return f.name == target; }))
+                {
+                    throw std::runtime_error("shadowTargets entry matches no generated function: " + target);
+                }
+            }
```

## 変更しない箇所（空集合不変の担保）

- `function_emitter.cpp:147`（ヘッダ発行）・`:154`（entry switch）・`:163`（先頭 pc store）・`:173`（命令ループ）・`:181`（ラベル）・`:259`/`:277`（pc store）・`:306`（関数末尾 pc）: 一行も触らない。
- `control_flow_emitter.cpp`・Translator 12 ファイル・`jump_table_switch_emitter.cpp`: 段 0 では無変更。
- `ps2_recompiler.cpp:2511` の探索用 `CodeGenerator codeGenerator({}, sections)` は設定を持たないため `setShadowTargetFunctions` を呼ばず、空集合のまま（探索は発行しない）。
- `CodeGenerator` のコピー（`ps2_recompiler.cpp:1495,1717`）は既存の setter 群と同様、コピーコンストラクタで `m_shadowTargets` も自動で引き継ぐ（`unordered_set` の値セマンティクス）。

## 検証（段 0 合格条件への対応）

- 空集合で連続 2 回全量再生成し、`generated_equiv_gate.py` のハードゲート違反 0・count drift 0 を確認する（`generator-pilot-stage0-checklist.md`）。
- `shadowTargets = ["sub_001D64B0_0x1d64b0"]` で再生成すると差分が対象関数 1 件に限られることを段 1 以降で確認する（段 0 単体では差分は出ない）。
- 重複・未知 ID は上記疑似 diff の throw でエラー終了する（fail-closed）。
