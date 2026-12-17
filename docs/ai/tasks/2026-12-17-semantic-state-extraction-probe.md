# 主線2: semantic state 抽出 probe（Semantic State Extraction Probe）

**Date**: 2026-12-17
**Status**: 進行中（Step 1 完了＝範囲限定対応付け／シナリオ妥当性ゲート記録済／Steps 2-6 計画）
**Next Action**: Step 2（動的アンカー特定）へ。ただしシナリオはシナリオ妥当性ゲート（ユーザー指示 2026-12-17・必須条件）を満たすこと: 各シナリオで対象の状態変化の実発生を確認してから対応付け（位置・体力・ゲージ・ブースト・タイマ）／攻撃シナリオは接近→攻撃→命中確認の順（空振りを命中扱いしない）／状態変化未確認のシナリオは無効として記録し入力スクリプト修正・再実行（無効シナリオの差分を候補特定の根拠にしない）／シナリオごとに入力内容・確認した状態変化・観測候補領域を対応付けて記録（正式名称）。その上で frame-tagged 入力注入シナリオ（移動・攻撃・被弾・ブースト・タイマ経過）＋既知アンカー（scene enum 0x30bfc1・record manager 0x2fc000）差分観測で戦闘関連場所＋主要状態（位置・体力・タイマ・ゲージ）特定。優先: dirty 0x1fef000（38% 未特定）＋hot 領域 0x25xxxx-0x29xxxx 意味。Steps 3-6 後続

## 目的

native-first 移行（`reference/approach-native-rethink-design.md`）の主線 step2。ゲストコード改変を最小化しつつ、GGPO ロールバックの保存対象を **full rdram snapshot（32MB）から semantic state（主要状態 KB級）へ** 移行する前提として、ゲームの semantic state（位置・体力・タイマ・ゲージ・record 等）のメモリ上の場所（アドレス↔意味）を特定する。目標は完全抽出の証明ではなく **主要状態 KB級抽出＋漏れ検出＋安全網で実対戦 desync しない水準**（ユーザー確定 2026-12-17）。

## 前提（主線 step1＝step 再プロファイリング probe 結果・2026-12-17 完了）

probe run（`probe_stepdeep_run_104`・CLEAN・battle 窓 16495 frames／総 22000 frames・seat log `scratch/probe_stepdeep_104_p1_e_off_a1_seat{1,2}_err.log`）:
- **ゲスト関数呼び出し振り分け（dispatch）集中**: 上位3件（0x2920a0 14.6%・0x292d10 8.1%・0x293d10 6.6%）で 29.4%、**0x29xxxx 領域支配**。record manager（0x1ce6d0）／malloc 系統も集中。oor=0（全 target が range 内）。
- **変更済みページ（dirty page）集中**: heap 終端近傍 **0x1fef000 が 38%**、record manager 領域 **0x2fc000 が 4.2%**、観測範囲 8192 ページ中 5374（66%）。
- **差分保存対象外（remainder）**: **iopSubsystem が 738µs/回** で支配的。
- **EE-IOP 間遠隔手続き呼び出し（SifCallRpc）**: **音声関連 93.17%**（client=0x360180 rpc=2147488538・28830 calls・avg 12.59µs）だが対戦全体 570ms で絶対量は小さい。

## 方法（ユーザー確定 6 step・2026-12-17・闇雲に探す形にしない）

1. **範囲限定の対応付け（第一段階）**: プログラムカウンタ（PC）から関数への対応付け（可読性対応表）を、**ディスパッチ集中箇所＋変更済みページ集中領域に絞って**先に行う。全域対応付けは別工程にしない。
2. **動的アンカー特定**: 既知アンカー（scene enum 等）と操作シナリオ（移動・攻撃・被弾・ブースト・タイマ経過、frame-tagged 入力注入）による差分観測で、戦闘関連の場所と主要状態（位置・体力・タイマ・ゲージ等）を特定する。各シナリオは**シナリオ妥当性ゲート**（専用節）を満たすこと — 対象の状態変化が確認できたデータのみ対応付けに使う。
3. **静的解析で目星を広げる**: アンカーへアクセスする関数の参照追跡、戦闘 entry からの呼び出しグラフ、構造体アクセスパターン（ベース＋オフセット反復）、定数・比較値による意味付け裏付け。**グラフィック・音声・ローディング系は別系統として除外**。
4. **動的で確定する**: 静的候補を操作シナリオで検証し、**意味付けが推測の場合は推測と明記**する。アドレスと意味の対応表へ記録する。
5. **完全性検証**: semantic hash と full checksum の並行照合で漏れを検出し、候補を広げて潰す。周期 full snapshot／周期 checksum の安全網を前提とし、**完全抽出の証明を目標にしない**。目標は主要状態 KB級抽出＋漏れ検出＋安全網で実対戦 desync しない水準。
6. **ロールバック実証**: 抽出 state で再実行し、full snapshot 方式と同じ結果になるか確認する。

## Step 1 結果: 範囲限定対応付け（2026-12-17 完了）

### 1a. ディスパッチ集中 PC → 関数シンボル（top 15＝dispatch 約 55.5%）

出典: `register_functions.cpp`（slot＝(pc−0x100008)/4・コメント addr＝PC）＋生成 parts（`dispatchGuestBranch` の jal 先）。シンボルは Ghidra デフォルト名（`sub_ADDR`・意味は Steps 2-4 で特定）。

| PC | dispatch share | 関数シンボル | slot | 領域 | 意味 |
|---|---|---|---|---|---|
| 0x2920a0 | 14.646% | sub_002920A0 | 411686 | 0x29xxxx | 未特定（Step 2-4） |
| 0x292d10 | 8.116% | sub_00292D10 | 412482 | 0x29xxxx | 未特定 |
| 0x293d10 | 6.620% | sub_00293D10 | 413506 | 0x29xxxx | 未特定 |
| 0x25bc20 | 2.945% | sub_0025BC20 | 356102 | 0x25xxxx | 未特定 |
| 0x290f30 | 2.335% | sub_00290F30 | 410570 | 0x29xxxx | 未特定 |
| 0x297c60 | 2.335% | sub_00297C60 | 417558 | 0x29xxxx | 未特定 |
| 0x295650 | 2.312% | sub_00295650 | 415122 | 0x29xxxx | 未特定 |
| 0x26da60 | 1.862% | sub_0026DA60 | 374422 | 0x26xxxx | 未特定 |
| 0x123cd0 | 1.856% | sub_00123CD0 | 36658 | 0x12xxxx | 未特定（0x123xxx＝初期化領域 sub_00123020 近傍だが battle 中 hot＝別機能か要確認） |
| 0x291e80 | 1.763% | sub_00291E80 | 411550 | 0x29xxxx | 未特定 |
| 0x260dd0 | 1.763% | sub_00260DD0 | 361330 | 0x26xxxx | 未特定 |
| 0x260fe0 | 1.758% | sub_00260FE0 | 361462 | 0x26xxxx | 未特定 |
| 0x148460 | 1.758% | sub_00148460 | 74006 | 0x14xxxx | 未特定 |
| 0x2629e0 | 1.758% | sub_002629E0 | 363126 | 0x26xxxx | 未特定 |
| 0x262750 | 1.758% | sub_00262750 | 362962 | 0x26xxxx | 未特定 |

**ホット領域**: top 15 の 13/15 が **0x25xxxx-0x29xxxx**（0x29xxxx 7件・0x26xxxx 5件・0x25bc20 1件）＋0x123cd0／0x148460。→ **0x25xxxx-0x29xxxx がディスパッチの支配領域**（native-first の主要的靶・意味特定は Steps 2-3）。既知意味のhot: record manager 関数 sub_001CE6D0（0x1ce6d0・0.63%・pool+idx*236・意味既知）。

### 1b. 変更済みページ（dirty）集中領域 → 意味

| ページ | dirty share | marks（battle） | 意味 | 状態 |
|---|---|---|---|---|
| 0x1fef000 | 38.26% | ~4.49億 | heap 終端近傍（0x01F00000 callback stack floor 〜 0x02000000 heap end の間・heap 終端から ~68KB） | **未特定＝最優先**（~27K writes/frame・Step 2 アンカー最優先） |
| 0x2fc000 | 4.21% | ~4948万 | **record manager**（0x2FC4C0＝gp-0x7BB0・record 236 bytes・link +0x5E parent/+0x60 child/+0x62 sibling） | **既知**（ゲーム record/オブジェクト管理） |
| 0xa8d000 | 2.70% | ~3166万 | rdram ~10.6MB 領域 | 未特定（Step 2-3） |
| 0x317000 | 2.36% | ~2772万 | gp(0x304070) より上 ~0x13000 | 未特定（Step 2-3） |

coverage: 5374/8192 ページ（66%）・battle_marks 合計 11.7億。

### 1c. Step 1 の制約（明記）

- 関数シンボルは **Ghidra デフォルト名（sub_ADDR）で意味ラベルなし**。意味特定は Steps 2-4（動的アンカー＋静的解析＋動的安全認）で確定する。Step 1 は **候補セット（的靶）の確定**まで。
- dirty 0x1fef000（38%・最集中）は未特定。heap 終端近傍だが **何のバッファ/スタックか未確定**（Step 2 最優先アンカー）。
- 全域対応付けはしない（範囲限定＝ユーザー指示どおり）。full dispatch top-64・full dirty top-64 は seat log に存在（必要時拡張）。

## シナリオ網羅の限界（明記・ユーザー指示 2026-12-17）

操作シナリオ（移動・攻撃・被弾・ブースト・タイマ経過＋frame-tagged 入力注入）による動的アンカー特定には、以下の網羅限界がある:
- **特定キャラ技**: キャラ固有の必殺技・投げ・指令(normal/chain) normals は probe シナリオで発火しない可能性 → その状態分岐（技 ID・技ステート・ヒットボックス等）は未網羅。
- **状態異常**: 毒・凍結・麻酔・(power-down)・怯み等 — シナリオで発火させないと未網羅。
- **ステージギミック**: ステージ固有の相互作用要素（落下・足場変化等）は未網羅。
- **稀分岐**: クリティカルヒット・カウンター命中・_wall break・ring-out 等はシナリオで発生確率低 → 未網羅。

**扱い（網羅限界への対応）**: 網羅限界は **Step 5（完全性検証）の semantic hash vs full checksum 並行照合で漏れを検出**＋**周期 full snapshot／周期 checksum の安全網**でカバーする。全シナリオの網羅列挙は目標にしない（完全抽出の証明は目標にしない・ユーザー確定）。目標＝**主要状態 KB級抽出＋漏れ検出＋安全網で実対戦 desync しない水準**。未網羅分岐は安全網（周期 full snapshot）へフォールバックする設計を前提とする。

## シナリオ妥当性ゲート（必須条件・ユーザー指示 2026-12-17）

操作シナリオの妥当性を厳密にする。**ボタン連打系の入力スクリプトで対戦が進行するだけでは不十分** — 移動しないと攻撃が当たらず、ゲージが変動しないため、連打データは値の変動と操作の対応付けに使えない。以下の必須条件を適用する:

1. **対応付けの前に状態変化を確認**: シナリオごとに、対象の状態変化が実際に起きたことを確認してから対応付けに使う。例: 接近移動で位置が変わる、攻撃が命中して体力が減る、ゲージが増減する、ブーストが発動する、タイマが経過する。
2. **攻撃シナリオは順序構成**: 攻撃シナリオは**接近→攻撃→命中確認**の順で構成する。空振り（攻撃が当たらなかった）のまま進めたデータを命中時の変動として扱わない。
3. **無効シナリオは記録・修正・再実行**: 状態変化が確認できないシナリオは**無効**として記録し、入力スクリプトを修正して再実行する。**無効シナリオの差分観測結果を候補特定の根拠にしない**。
4. **シナリオごとに記録**: シナリオごとに**入力内容、確認した状態変化、観測した候補領域**を対応付けて記録する。用語は正式名称で正確に書く（glossary 参照）。

### 状態変化確認の証拠源

- **rdram multi-frame dump 差分観測**: `PS2X_ONLINE_RDRAM_DUMP_FRAMES` / `PS2X_ONLINE_RDRAM_DUMP_DIR`（main.cpp:1583-1588・env ゲート・既定 OFF）— シナリオ実行前後の frame window dump と diff 候補。
- **既知アンカー**: scene enum（`kSceneAddr=0x30bfc1`・quad stride 0x10 整合検査・scene==2 が battle 窓・main.cpp:784-793）、record manager（0x2FC4C0 pool・record 236 bytes・キャラデータは pool 内存在が見込み・フィールド意味は Steps 2-4 で特定）。
- **checksum ログ**: `[ggpo:state-checksum]`（frame→hash・post-hoc 乖離チェックの参照）。

### シナリオ妥当性記録フォーマット（Step 2 以降で使用・条件4）

シナリオ1件につき1エントリ記録（本 task file または dedicated log・件数が増えたら別ファイル化）:

- **シナリオ**: 名称（接近移動・攻撃命中・被弾・ブースト発動・タイマ経過 等）
- **入力内容**: 入力スクリプトパス＋frame window（frame-locked `start:end@BUTTON` 形式・`-InputScriptFile`）
- **対象の状態変化**: 起きたはずの変化（位置・体力・ゲージ・ブーストフラグ・タイマ）
- **確認した状態変化＋証拠**: 実観測された変化と証拠源（rdram dump diff・既知アンカー・checksum）— 未確認なら無効
- **妥当性**: 有効／無効（理由）
- **観測した候補領域**: その変化に対応付けたい候補アドレス／ページ＋差分特徴

### 既存入力機構とのギャップ（明記・2026-12-17 検証）

既存の frame-locked 入力スクリプト（`docs/ai/tmp/vs2p_fight_run.ps1` `-InputScriptFile`・生成元 `docs/ai/tmp/gen_vs2p_mash.ps1`: RIGHT/LEFT 接近 window＋SQUARE 15-frame 連打）は**条件1-2を満たさない**: 連打は対戦進行のみを保証し、命中確認（体力減少の観測）を伴わない。Step 2 ではシナリオ別の入力スクリプト（接近 window→攻撃指令→命中確認の観測 window）が必要で、無効時は条件3どおり修正・再実行する。入力注入自体は既存機構で可用（pad backend 注入 mask・`fi.buttons/buttons2` → `setInjectedMask`・ggpo_session.cpp:771-773/1430-1432 → ps2_runtime.cpp:7222-7228・`reference/approach-native-rethink-design.md` line 28）。

## 隠れ状態の扱い（明記・ユーザー指示 2026-12-17）

直接領域に見えない隠れ状態（hidden state）はロールバック決定論に必須。以下を特定・抽出対象に含める:
- **タイマ（timer）**: フレームカウンタ・技タイマ・無敵タイマ・コンボタイマ等。dynamicアンカー（タイマ経過シナリオ）でアドレス特定し抽出に含める。漏れると再実行時 timing が壊れる。
- **乱数（RNG）**: 乱数状態（seed/state 変数・確率技・AI 判断・critical 判定等）。RNG 状態は隠れ状態代表。**抽出必須**（漏れるとロールバック再実行の決定論が壊れ desync）。アンカーで特定。
- **IOP 経由値**: audio 状態・IOP 側カウンタ・IOP メモリ。RPC＝音声 93% は **IOP 側state 存在を示唆**。EE rdram だけでなく **IOP 側 state（audio parameter・IOP メモリ）も抽出対象**（別系統として扱う・graphics/audio は Step 3 で除外だが IOP 経由の決定論値は抽出に残す）。
- **ポインタ先状態**: linked list・動的確保領域の先にある状態。record manager（0x2fc000・pool+idx*236・parent/child/sibling link）はポインタ先状態代表。heap 確保状態（0x1fef000 heap 終端近傍？）もポインタ先。**抽出は pool 単位／ポインタ追跡で handle**（全ポインタ先を再帰列挙するのではなく、pool/構造体のベース＋オフセット反復で捉える＝Step 3 の構造体アクセスパターン）。

**扱い**: Step 2（動的アンカー）で隠れ状態アドレス（タイマ・RNG・IOP 経由・ポインタ先）を特定。Step 5（完全性検証）で semantic hash vs full checksum 並行照合により **抽出漏れ（隠れ状態の見落とし）を検出**。安全網（周期 full snapshot＋周期 checksum）で残余の漏れをカバー。

## 正式用語（glossary・ユーザー指示「正式名称で正確に・略語に意味を添える」）

- **EE（EmotionEngine）**: PS2 のメイン CPU。リコンパイル済みゲストコード（`ps2_recompiled_functions_part_*.cpp`）はこの上で動作。
- **IOP（I/O Processor）**: PS2 の入出力 CPU（audio・peripheral 担当）。
- **RPC（Remote Procedure Call・遠隔手続き呼び出し）**: `SifCallRpc`＝EE→IOP の間 processor 間呼び出し（audio 等）。client=0x360180 は audio RPC クライアント。
- **dispatch（振り分け）**: `dispatchGuestBranch`（ps2_runtime.cpp:1926）＝リコンパイル runner がゲストコードブロックへ制御を移す機構。**targetPc**＝分岐先ゲストアドレス。dispatch histogram は targetPc を count。
- **slot**: `g_ps2RecompiledFunctionTable` の添字＝(pc−0x100008)/4。PC↔slot↔関数シンボル対応。
- **dirty page（変更済みページ）**: `ps2MarkRdramDirty` で dirty マークされた 4KB ページ。差分保存（delta save）／semantic scope 追跡の対象。
- **record manager**: ゲームの record/オブジェクト管理（slot gp-0x7BB0＝0x2FC4C0・record 236 bytes・`sub_001CE6D0(idx)=pool+idx*236`・link +0x5E parent/+0x60 first child/+0x62 next sibling）。
- **semantic state（セマンティック状態）**: ゲームの意味的状態（位置・体力・タイマ・ゲージ・record 等）。native-first の抽出対象（full rdram snapshot 32MB に対し KB級）。
- **full snapshot（完全スナップショット）**: 現行ロールバック保存方式＝rdram 全体（32MB）の saveFull/saveDelta。
- **rollback（ロールバック）**: GGPO の predicted state からの再実行（再同期）。
- **desync（状態乖離）**: seat 間 state divergence（KI-20261217-50＝サイレント乖離）。semantic 抽出の最終目標は実対戦 desync しない水準。
- **frame-tagged 入力注入**: 入力（ボタン・スティック）を frame tag 付きで注入する dynamicアンカー手法（シナリオ再現用）。
- **アンカー（anchor）**: 既知の意味的目印（scene enum `0x30bfc1`・record manager `0x2FC4C0`・体力等）。意味特定の出発点。
- **入力スクリプト（input script）**: `start:end@BUTTON` 形式の frame-locked 入力列ファイル（`-InputScriptFile`・runner へ注入）。シナリオ注入の担い手。生成例: `docs/ai/tmp/gen_vs2p_mash.ps1`。
- **空振り（whiff）**: 攻撃が当たらなかった状態（ヒット判定が発生しない）。空振りデータは命中時の変動として扱わない（シナリオ妥当性ゲート条件2）。
- **命中確認（hit confirmation）**: 攻撃が当たったことの確認（体力減少・ヒット反応状態の発生等）。攻撃シナリオは接近→攻撃→命中確認の順で構成（シナリオ妥当性ゲート条件2）。
- **KB級（キロバイト級）**: 抽出サイズ目標（主要状態 KB級＝full rdram 32MB に対し大幅削減）。
- **semantic hash**: 抽出 state からの hash（full checksum と並行照合し漏れ検出＝Step 5）。
- **csSync（charselect sync）**: キャラ選択同期（`PS2X_ONLINE_CHARSELECT_SYNC`・battle entry 前提）。

## 状態＋Steps 2-6 計画

- **Step 1（範囲限定対応付け）＝完了（2026-12-17）**: hot PC top15→関数シンボル（`register_functions.cpp` slot 対応）＋dirty 集中領域→意味（record manager 既知・0x1fef000 heap 終端未特定最優先）。候補セット確定。
- **Step 2（動的アンカー特定）＝次工程**: frame-tagged 入力注入シナリオ（移動・攻撃・被弾・ブースト・タイマ経過）＋既知アンカー（scene enum 0x30bfc1・record manager 0x2fc000）による差分観測。**優先**: dirty 0x1fef000（38%・未特定）＋hot 領域 0x25xxxx-0x29xxxx の意味。**シナリオはシナリオ妥当性ゲート（専用節・ユーザー指示 2026-12-17）を満たすこと**: 各シナリオで状態変化の実発生を確認→対応付け／攻撃は接近→攻撃→命中確認／無効シナリオは記録し入力スクリプト修正・再実行（無効差分は根拠にしない）／シナリオごとに入力内容・確認した状態変化・観測候補領域を記録（正式名称）。入力注入機構は既存で可用（frame-locked 入力スクリプト＋rdram dump env・妥当性ゲート節参照・新規計装不要）＋Ghidra 併用。
- **Step 3（静的解析で目星を広げる）**: アンカー参照追跡・戦闘 entry からの呼び出しグラフ・構造体アクセスパターン（ベース＋オフセット反復）・定数/比較値裏付け。graphics/audio/loading は別系統除外（IOP 経由決定論値は除く）。Ghidra（`S:\AppS\Ghidra_PS2`・`reference/ghidra-ee-environment.md`）。
- **Step 4（動的確定）**: 静的候補をシナリオ検証・推測は「推測」と明記・アドレス↔意味対応表へ記録（`reference/semantic-state-mapping.md` へ昇格想定）。
- **Step 5（完全性検証）**: semantic hash vs full checksum 並行照合で漏れ検出・候補拡大。周期 full snapshot/checksum 安全網前提。完全抽出の証明は目標にしない。
- **Step 6（ロールバック実証）**: 抽出 state で再実行→full snapshot 方式と同一結果を確認。

## 関連

- `reference/approach-native-rethink-design.md`（native-first 設計・§3.2 semantic 領域特定・§14 確定計画）
- `tasks/2026-12-17-post-c1-step-prof-probe.md`（主線 step1＝step 再プロファイリング probe・前提）
- `reference/ghidra-ee-environment.md`（Ghidra 解析環境・Step 3）
- seat log: `scratch/probe_stepdeep_104_p1_e_off_a1_seat{1,2}_err.log`（probe data・full top-64）
