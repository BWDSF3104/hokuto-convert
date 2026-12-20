# Recompilation 品質改善の選択肢（朝の判断材料・2026-12-21 設計のみ・実装未着手）

## 位置づけ

- 有界レバーの総括（task `2026-12-19-native-first-audit-replan-step-reduction` §6.41）で、depth 2 の steady 到達に残る根本改善は recompilation 品質改善のみとなった。単純な resim 省略（GS 提出の全面省略）は §6.40 で**不成立**として記録済み（EE stall＋rdram 乖離）。
- 本文書は選択肢の列挙・評価と推奨着手順のみ。**実装開始は朝のユーザー判断待ち**（実装開始ゲート）。既定 ON スタック・N=10 診断は現行のまま。
- N=10 judge 再確認は回収・記録済み（§6.39: ON 各 seat 300 件・OFF 0 件・共通 2,996 フレーム mismatch=0）。

## 現行 codegen の実測根拠

- 判定ビルド（`periodicn_judge_114`・vendor `ed6f670`）: VS 2022 Release・`/Zi /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre-`・`/LTCG` full・unity batch 32・iobj 387MB。flagcheck PASS。
- 生成コード（`ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_*.cpp`・gitignore 対象）: 関数ごとに入口 `switch (ctx->pc)`（`0x270A50` は 5,284 ケース）→ `goto label_*`・label は命令ごとに `ctx->pc = ...` 1 行＋マクロ展開の C++ 演算。生成器は in-tree の `ps2xRecomp/src/lib/code_generator.cpp`・`jump_table_switch_emitter.cpp`。
- メモリアクセス: `READ/WRITE*`（`ps2_runtime_macros.h`）は毎回 `isSpecialAddress` 分岐＋`Ps2FastRead/Write*`（`rdram + (addr & PS2_RAM_MASK)`・contiguity チェック・`std::memcpy`）＋`ps2TraceGuestWrite`（キャッシュ済み bool・OFF 時早期 return）。GPR は `__m128i` ベクタレジスタ保持＋`PS2_EXTRACT_EPI32_0` 等の抽出マクロ。
- 呼び出し: `JAL`/`JALR` は `PS2Runtime::dispatchGuestBranch`（`ps2_runtime.cpp:1935`）経由の関数呼び出し＋ネスト実行。`0x270A50` は dispatch 665 回・GPR アクセス 3,780 箇所。実測: step avg **8,290µs**（judge・battle 窓）・dispatch 機構分 **91.6ns/branch × 11,214 ≈ 1.03ms**（exclusive 計測でネスト実行を引いた値）・dispatch 占拠は step の 79%。
- GS 提出: `PS2Memory::submitGifPacket`（`ps2_memory.cpp:2551`）は `pcsx2gs::submitGif`（GPU アップロード）＋`GifArbiter::submit/drain`（`m_gs.processGIFPacket` への CPU GS 処理）＋`processPendingTransfers` の `GIF_STAT` FQC・`D_STAT`・DMAC cause 更新を行う。`pcsx2gs::` は `ps2_memory.cpp` から書き込み専用（EE 読み取り経路は参照しない）。`GifArbiter::submit` はパケットを `std::memcpy` でキューへコピーし `drain` で安定ソートして処理する。

## 選択肢

### A. 最適化レベル・インライン方針

- 内容: `/O2 /Ob2` は MSVC の実質上限（`/O3` は非存在・`/Ob2` は全関数インライン許可済み）。試行候補は `/Ot`（速度優先・サイズ軽視）のみ。
- 期待削減: **0〜0.25ms**（3% 程度・上限見積もり。`/O2` からの追加余地は小さい）。
- 決定論リスク: 低。意味論は不変（`/fp:fast` は現行維持）。
- 実装規模: S（ビルドフラグ 1 本・判定ビルド 1 回）。
- 検証方法: judge A/B（同一レシピ・battle 窓 step avg＋step max）＋重なり区間チェックサムゲート。`vs_main_release_ltcg.ps1` の flagcheck 拡張要否を確認。

### B. dispatch／switch 構造の改善（推奨の中核）

- 内容: (i) 直接呼び出し（`JAL` で target が静的に既知）について、生成器が `dispatchGuestBranch` 呼び出しの代わりに直接関数呼び出し＋return 復帰を emit する形へ変更（呼び出し機構の除去）。(ii) 間接呼び出し（`JALR`）は現行維持（target 解決が必要なため）。(iii) 入口 `switch` は再入時のみ通るため現状維持（label 間は fall-through／`goto`）。
- 期待削減: **0.5〜1.0ms**（機構分の最大値 1.03ms のうち、直接呼び出し分が支配的な場合。ネストされた guest 実行本体は削減しない）。
- 決定論リスク: 中。呼び出し／復帰のスタック規律（callback stack 隔離含む R010 系統）を壊すと save/restore・rollback の整合が崩れる。生成器変更＋再生成は全生成物の再検証が必要。
- 実装規模: M〜L（生成器変更＋再生成パイプラインの bit-identical 検証が前提条件）。
- 検証方法: まず現行生成器で再生成し差分 0 を証明してから着手。exclusive timing で機構分が消えたことの再測定＋完全窓チェックサムゲート＋semantic rollback harness（design §8）。

### C. 型・メモリアクセスの最適化

- 内容: (i) `Ps2FastRead/Write*` の fast path 簡素化（contiguity チェックの条件整理・`memcpy` をコンパイラが直接 load/store 化できる形への統一）。(ii) `ctx->pc` の label 毎ストア削減（save 境界でのみ観測されることを証明した場合のみ）。(iii) `__m128i` GPR 保持の見直し（スカラー配列への移行は生成器＋`R5900Context` 構造の全面変更で XL・**非推奨**）。
- 期待削減: **0.3〜1.0ms**（(i) は小〜中・(ii) は小）。(iii) は期待値不明で規模に対して割に合わない。
- 決定論リスク: 中。`isSpecialAddress` による特殊アドレス（I/O・GS・VU 等）への分岐を誤ると trap／特殊動作が壊れる。(ii) は `ctx` が save 対象のため、save 境界での pc 値の等価証明が必須。
- 実装規模: M（マクロヘッダ中心・(ii) は生成器）。
- 検証方法: judge step avg＋`step-deep` 分解の再測定＋完全窓ゲート。特殊アドレス系の既存テスト（`ps2xTest`）も回す。

### D. LTO／PGO の適用範囲

- 内容: LTCG は full 適用済み（追加余地なし）。新規は **PGO**（MSVC `/GENPROFILE`＋`/USEPROFILE`）: battle＋boot＋charselect の混合トレーニングで計装ビルドを回し、最適化ビルドで再生成。
- 期待削減: **0.1〜0.4ms**（分岐多重のコードで 1〜5% が一般的。hot path の配置最適化が主効果）。
- 決定論リスク: 低。コンパイル時最適化のみで意味論は不変（`/fp:fast` 不変）。
- 実装規模: S〜M（ビルドレシピ＋トレーニングプロトコルの定義。profile の汎用性確認が要る）。
- 検証方法: judge A/B（step avg＋step max）＋完全窓ゲート＋トレーニング外シナリオ（charselect→battle）での回帰確認。

### E. コンパイラ・フラグ変更

- 内容と判定: `/fp:fast` の除去は**却下**（FP 意味論が変わり決定論ゲートが壊れる危険・現行ゲートはすべて `/fp:fast` 下で合格済み）。`/Qpar`（自動並列化）は**却下**（guest 実行は逐次状態機械で並列化対象外・決定論リスク高）。Clang への切替は**却下**（`__m128i` intrinsics 前提の生成コード・規模 XL）。`/arch:AVX512` は**保留**（ホスト CPU 依存・他マシンで illegal instruction の危険・期待 0〜2%）。
- 期待削減: 該当なし（保留項目は 0〜0.17ms）。
- 決定論リスク: 却下項目は高／保留項目は低。
- 実装規模: 該当なし。
- 検証方法: 該当なし。

### F. 生成コードの冗長除去

- 内容: label 毎の `ctx->pc = ...`・`PS_LOG_ENTRY` ガード等の除去。`PS_LOG_ENTRY` は `_DEBUG` ガード済みで Release では消える（対象外）。
- 期待削減: **0.1〜0.3ms**（(C)(ii) と重複）。
- 決定論リスク: 中（C(ii) と同一の証明条件）。
- 実装規模: S〜M。
- 検証方法: C(ii) と同一。

## resim 省略の変種（GS stall 回避）

前提: §6.40 の診断は `submitGifPacket` 全体（`pcsx2gs::submitGif`＋arbiter drain）を省略し、EE stall（step max ~1.9 秒）＋seat2 rdram 乖離（frame 257 から 6,239 件）を実証した。guest 実行そのものは resim で再実行が必要なため、「提出の省略」は描画系の冗長部分に限らざるを得ない。

- **V1: GPU アップロードのみ省略**（`pcsx2gs::submitGif` だけ skip・arbiter drain＝`m_gs.processGIFPacket`・`GIF_STAT`/`D_STAT`/DMAC cause 更新は維持）。構造上 EE 可視状態はすべて維持される（`pcsx2gs::` は書き込み専用・読み取り経路なし）。forward 実行が同一パケットを再提出するため描画も正しい。**期待削減は不確定・小さい可能性が高い**: `stepdecomp_judge` では transfer+GS は vifgif 899µs＋gscaller 86µs で、GPU アップロード分が vifgif のどこに属するか未分解（arbiter の `memcpy` キューイング＋`m_gs` 処理が主コストの可能性）。決定論リスク: 低〜中（`pcsx2gs` フロントエンドの backpressure が guest ポーリングに効く場合は残る）。検証: env ゲート付き診断で step max（stall 検出）＋重なり区間ゲート＋キャプチャ一致。**診断のみ実施可・効果が 0.2ms 未満ならクローズ**。
- **V2: arbiter drain のみ省略**（`pcsx2gs::submitGif` は維持）。**却下**: `m_gs.processGIFPacket` は gsVram／GS 状態を書く EE 可視経路で、§6.40 の stall／乖離の主因候補。効果確認のためだけに再試行しない。
- **V3: GS FIFO／arbiter 状態の保存・復元を伴う省略**。**却下**: resim は guest を再実行するため、状態を保存してから再実行しても処理コストは変わらず、保存／復元コストが上乗せされる。V1 の劣化形。
- **V4: 音声（SPU2 DMA）の resim 省略**。**未評価・実施しない**: SPU2 完了通知は EE 可視で、GS と同型の stall／乖離リスクがある。GS の V1 診断で stall 機構が判明してから別途設計する。

## 推奨着手順（朝の判断材料）

1. **PGO（D）** — まず試す。理由: 意味論不変で決定論リスクが最も低く、ビルドレシピの追加だけで効果測定できる。失敗しても現行ビルドへ即時復帰できる。
2. **生成器の再生成パイプライン検証** — B／C／F の前提条件。現行生成器で再生成した生成物が現行と差分 0 であることを証明する（ELF 入力・出力ハッシュ照合）。ここが通らない限り B 以降は着手しない。
3. **dispatch 直接呼び出し化（B）** — 期待削減が最大（0.5〜1.0ms）。exclusive timing で機構分が消えることを再測定してから効果を主張する。
4. **メモリアクセス fast path（C(i)）** — B と独立に進められる。特殊アドレス分岐の等価性に注意。
5. **V1 診断** — 並行可（小規模・env ゲート付き）。効果 0.2ms 未満なら即クローズ。
6. **pc ストア削減（C(ii)／F）** — save 境界での pc 等価証明が取れた場合のみ。証明が取れなければ恒久クローズ。

## 朝の判断事項

1. recompilation 品質改善に着手するか、Phase 1（PGO）のみ承認するか。
2. V1（GPU アップロードのみ省略）の診断を並行実施するか。
3. 生成器再生成パイプラインの bit-identical 検証を先行承認するか（B 以降の前提条件）。
