# 主線2: semantic state 抽出 probe（Semantic State Extraction Probe）

**Date**: 2026-12-17
**Status**: 既定化完了（回帰 全項目 PASS・2026-12-18）: semantic ON 既定（ユーザー決定）— 実装済（envSemanticEnabled 反転・セッション構築時一度のみ解決・hot path per-frame overhead なし・vendor b446f36 local・push 禁止）＋.114 build（manifest 29d943ba2ecfdf23・flagcheck pass・clean gate PASS）＋回帰 semev_defaultreg 全項目 PASS: Mode A 既定 ON faithful（cfg ON/fidelity=1/leakConj=0/invalid=0/stall なし/load avg 9.0ms/max 13.7ms）、Mode B =0 旧形式 clean（cfg OFF/semantic 行なし）、ON vs OFF state hash DETERMINISTIC（両 seat・85 vblank・全30 field 一致＝既定反転はゲーム状態不変）、step ~8ms/frame（汚染級でない・flush 修正実効）。docs 整合済（design §2.5/§6/table・decision「既定化決定」節＋superseded 注記・mapping）。AGENTS.md「既定は旧形式」は write-protected のため未変更（更新提案・承認待ち）。

**Next Action**: 本線（既定化）完了・本コミット。任意の非ブロック後続: C11 復帰時乖離 state（149/150/76/77）の action table 照合による身份特定／decision-brief 11b（field 意味）／11e（runbook）。AGENTS.md「既定は旧形式」記述の更新はユーザー承認待ち（write-protected・自己判断で編集しない）。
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

既存の frame-locked 入力スクリプト（`docs/ai/tmp/vs2p_fight_run.ps1` `-InputScriptFile`・生成元 `docs/ai/tmp/gen_vs2p_mash.ps1`: RIGHT/LEFT 接近 window＋SQUARE 15-frame 連打）は**条件1-2を満たさない**: 連打は対戦進行のみを保証し、命中確認（体力減少の観測）を伴わない。Step 2 ではシナリオ別の入力スクリプト（接近 window→攻撃指令→命中確認の観測 window）が必要で、無効時は条件3どおり修正・再実行する。入力注入自体は既存機構で利用可能（pad backend 注入 mask・`fi.buttons/buttons2` → `setInjectedMask`・ggpo_session.cpp:771-773/1430-1432 → ps2_runtime.cpp:7222-7228・`reference/approach-native-rethink-design.md` line 28）。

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
- **体力バー（health bar）**: HUD 左上・右上の体力表示（P1/P2）。命中確認の画面証拠（独立証拠・体力アドレスに依存しない）。capture_f6000.png で視覚確認済（2026-12-17）。
- **match timer（対戦タイマ）**: HUD 中央上の変数 countdown 表示。S6 タイマ経過シナリオの画面証拠。capture_f6000.png で視覚確認済（値 77 観測）。
- **BOOST ゲージ / AURA ゲージ**: HUD 左下・右下のゲージ表示（BOOST と AURA の2種）。S4 ゲージ増減シナリオの観察対象。capture_f6000.png で視覚確認済。
- **PNG キャプチャ（画面キャプチャ・screen capture）**: runner の画面 PNG 出力（`PS2X_ONLINE_CAPTURE_FRAMES`／`PS2X_ONLINE_CAPTURE_DIR` → `capture_f<frame>.png`・ps2_runtime.cpp:707-755）。画面表示＝独立証拠のチャネル。
- **KB級（キロバイト級）**: 抽出サイズ目標（主要状態 KB級＝full rdram 32MB に対し大幅削減）。
- **semantic hash**: 抽出 state からの hash（full checksum と並行照合し漏れ検出＝Step 5）。
- **csSync（charselect sync）**: キャラ選択同期（`PS2X_ONLINE_CHARSELECT_SYNC`・battle entry 前提）。

## 状態＋Steps 2-6 計画

- **Step 1（範囲限定対応付け）＝完了（2026-12-17）**: hot PC top15→関数シンボル（`register_functions.cpp` slot 対応）＋dirty 集中領域→意味（record manager 既知・0x1fef000 heap 終端未特定最優先）。候補セット確定。
- **Step 2（動的アンカー特定）＝次工程**: frame-tagged 入力注入シナリオ（移動・攻撃・被弾・ブースト・タイマ経過）＋既知アンカー（scene enum 0x30bfc1・record manager 0x2fc000）による差分観測。**優先**: dirty 0x1fef000（38%・未特定）＋hot 領域 0x25xxxx-0x29xxxx の意味。**シナリオはシナリオ妥当性ゲート（専用節・ユーザー指示 2026-12-17）を満たすこと**: 各シナリオで状態変化の実発生を確認→対応付け／攻撃は接近→攻撃→命中確認／無効シナリオは記録し入力スクリプト修正・再実行（無効差分は根拠にしない）／シナリオごとに入力内容・確認した状態変化・観測候補領域を記録（正式名称）。入力注入機構は既存で利用可能（frame-locked 入力スクリプト＋rdram dump env・妥当性ゲート節参照・新規計装不要）＋Ghidra 併用。
- **Step 3（静的解析で目星を広げる）**: アンカー参照追跡・戦闘 entry からの呼び出しグラフ・構造体アクセスパターン（ベース＋オフセット反復）・定数/比較値裏付け。graphics/audio/loading は別系統除外（IOP 経由決定論値は除く）。Ghidra（`S:\AppS\Ghidra_PS2`・`reference/ghidra-ee-environment.md`）。
- **Step 4（動的確定）**: 静的候補をシナリオ検証・推測は「推測」と明記・アドレス↔意味対応表へ記録（`reference/semantic-state-mapping.md` へ昇格想定）。
- **Step 5（完全性検証）**: semantic hash vs full checksum 並行照合で漏れ検出・候補拡大。周期 full snapshot/checksum 安全網前提。完全抽出の証明は目標にしない。
- **Step 6（ロールバック実証）**: 抽出 state で再実行→full snapshot 方式と同一結果を確認。

## Step 2 シナリオ設計（提案 2026-12-17・ユーザー確認待ち・確認するまで run 実施禁止）

ユーザー指示 2026-12-17: 設計を先に提示して確認してから run 実施。以下がその提案（6 項目＋実行基盤＋実行順序）。

### 0. 実行基盤（共通・すべて既存機構・新規計装不要）

- **run 形態**: local 2-seat loopback（`tools/run/online_seat_launch.ps1`・seat1=P1/pad port 0・seat2=P2/pad port 1）＋VS 2P asset（`scratch/runs/vs2p/asset_4400_vs2p_p2.bin`・StateLoadAt 4400）＋charselect sync（`PS2X_ONLINE_CHARSELECT_SYNC=1`）＋scene trace（`PS2X_ONLINE_SCENE_TRACE=1`）＋input reflection log（`PS2X_ONLINE_INPUT_LOG=1`）＋checksum observation（`PS2X_ONLINE_OBS_CHECKSUM=1`）— 2026-12-16 vs2p_fight run と 2026-12-17 probe run と同一の実証済み経路。
- **battle entry 安定化**: pre-battle 入力は実証済みスクリプトと同一（`3000:3075@DOWN|4500:4540@START`・probe 実測 entry ~5505）。シナリオ零点 B0=5600（entry＋余裕）。window frame 番号は絶対の online-loop frameNo（end exclusive・main.cpp:510-519）。
- **画面 PNG キャプチャ**: `PS2X_ONLINE_CAPTURE_FRAMES`（comma-separated frame list）＋`PS2X_ONLINE_CAPTURE_DIR` → `capture_f<frame>.png`（ps2_runtime.cpp:707-755・step() frame boundary・guest paused）。成果物実証済（`scratch/runs/vs2pv_fight_seat1/capture_f6000.png`）。
- **rdram full dump**: `PS2X_ONLINE_RDRAM_DUMP_FRAMES`＋`PS2X_ONLINE_RDRAM_DUMP_DIR` → `rdram_<frame>.bin`（32MB/frame・main.cpp:1583-1649）。
- **HUD レイアウト（capture_f6000.png 視覚確認 2026-12-17）**: 左上・右上＝体力バー（P1/P2）・中央上＝match timer・左下・右下＝BOOST ゲージと AURA ゲージ。キャラ: P1 KENSHIRO／P2 RAOH（VS 2P asset）。
- **入力スクリプト形式**: `start:end@NAME[+NAME]|...`（end exclusive・同時押しは start frame 共有の1エントリ・改行=entry 区切り）。names＝16種（UP/DOWN/LEFT/RIGHT/START/SELECT/L1/R1/L2/R2/SQUARE/CROSS/CIRCLE/TRIANGLE/L3/R3・main.cpp:527-546）。
- **ボタン mapping（確定 2026-12-14・main.cpp:516-519・ユーザー指示）**: SQUARE=weak punch A（弱パンチ）・CROSS=weak kick B（弱キック）・TRIANGLE=strong punch C（強パンチ）・CIRCLE=strong kick D（強キック）・R1=boost E（ブースト）・d-pad=移動/しゃがみ/ジャンプ/ガード方向・START=charselect 確認/進行。
- **ボタン押下 duration**: 設計は ≥30 frame（15-frame 押下は mash run で検知実証済＝最小実証線・≥30 は guest poll への robustness margin）。
- **キャプチャは seat1 主**（seat2 は cross-check・両 seat 同一 session state を rendering）。

### 1. シナリオ一覧（操作分離）

- **S1 接近移動（approach movement）**: P1 が d-pad RIGHT で P2 へ歩行、P2 idle（control）。対象の状態変化: P1 位置。
- **S2 攻撃命中（attack hit）**: P1 が接近後の P2 に SQUARE（weak punch A）単発、P2 idle（ガード无・反撃无）。対象: P2 体力減少。構成＝接近（S1 window 共有）→攻撃→命中確認。
- **S3 被弾（getting hit）**: 役割入れ替え — P2 が接近＋SQUARE で P1 を攻撃、P1 idle（control）。対象: P1 体力減少。
- **S4 ゲージ増減（gauge change）**: 接近後、両者が交互に攻撃を当てて BOOST/AURA ゲージ変動を観察。対象: ゲージ（BOOST/AURA）増減。増減条件は calibration 対象（変動観察できなければ無効）。
- **S5 ブースト発動（boost activation）**: P1 が R1（boost E）単体 hold＋R1+RIGHT（方向付きブースト）variant。対象: ブースト発動（視覚効果/移動変化/ゲージ消費）。
- **S6 タイマ経過（timer elapsed）**: 両者 idle、match timer countdown を観察。対象: match timer。
- **control**: idle window（無入力）＝各シナリオの差分 baseline。

### 2. 入力スクリプト列（frame-tagged・絶対 frameNo・B0=5600）

- **Run A（S6+S1+S2・P1 行動／P2 idle）**:
  - seat1: `3000:3075@DOWN|4500:4540@START|6500:6650@RIGHT|7100:7130@SQUARE`
  - seat2: `4500:4540@START`（menu のみ・battle idle）
  - rdram dump frames: `5600,6200,6500,6650,7000,7100,7200`（S6 前後・S1 前/中/後・S2 前/後）
  - capture frames: `5600,6200,6500,7000,7100,7160,7240`
- **Run B（S3・役割入れ替え）**: seat2 `4500:4540@START|6500:6650@LEFT|7100:7130@SQUARE`・seat1 menu のみ。dump/capture は Run A と同一 frame。
- **Run C（S5 ブースト）**: seat1 `…|7100:7160@R1|7400:7460@RIGHT+R1`。dump `7050,7200,7400,7550`・capture `7050,7160,7400,7520`。
- **Run D（S4 ゲージ交換）**: seat1 `…|6500:6650@RIGHT|7100:7130@SQUARE|7500:7530@SQUARE`・seat2 `…|6500:6650@LEFT|7300:7330@SQUARE|7700:7730@SQUARE`。capture `7050,7200,7400,7600,7800`・dump `7050,7250,7450,7650,7850`。
- **window 非重複＝操作分離**（各 window で 1 シナリオの入力のみ active）。より厳密な分離が必要なら scenario 1 run 化も可（コスト +3 run ≈ +30 min 直列）。
- **capture/dump frame の調整**: 命中タイミングは攻撃 startup frame に依存。確認 frame で命中効果が見えなければ capture/dump frame を追加して再実行（無効判定手順 5 へ）。

### 3. 状態変化の確認方法（シナリオ別）

- **S1**: capture 6500 vs 7000 → P1 の P2 への接近（画面距離変化）を視覚確認。dump 6500 vs 7000 diff → 位置系候補アドレス。
- **S2**: capture 7100（前）vs 7160/7240（後）→ P2（RAOH）体力バー減少＋ヒット反応（hit spark/knockback）を視覚確認。dump 7100 vs 7200 diff → 体力系候補。INPUT_LOG で SQUARE 注入を実証。
- **S3**: S2 と同形・P1（KENSHIRO）体力バー減少を確認。
- **S4**: 交換境界の capture → BOOST/AURA ゲージ変動を視覚確認。dump diff → ゲージ候補。
- **S5**: capture 7050 vs 7160／7400 vs 7520 → ブースト効果（効果/移動/ゲージ消費）を視覚確認。dump diff → ブースト候補。
- **S6**: capture 5600 vs 6200 → match timer 数字の countdown を視覚確認。dump diff → タイマ候補。
- **視覚判定**: local model の視覚認識（read tool）で capture ペアを判定。判定結論＋ファイルパスをシナリオごとに記録。

### 4. 独立した命中証拠（非循環・ユーザー条件4）

- **主証拠＝画面 PNG キャプチャの体力バー減少**（画面表示）。体力アドレスに依存しない（体力アドレスは未特定）。
- **補助1＝ヒット反応**（capture に写る hit spark/knockback/防御姿勢）。
- **補助2＝input reflection log**（`PS2X_ONLINE_INPUT_LOG=1`・攻撃入力が実際に注入/消費されたことを実証 — 「攻撃を試行した」の証拠であって命中の証拠ではない）。
- **補助3＝audio RPC burst**（IOP 遠隔手続き呼び出し・client=0x360180・ヒット音再生 window — 補助のみ・帰属は弱い）。
- **整合信号（証拠ではない）**: checksum ログ変化（global state 変化・帰属不能）・scene enum（battle 窓整合）。
- **明示: 候補アドレスの変動自体を命中証拠にしない**。命中確認は画面証拠（体力バー＋ヒット反応）のみで確定し、候補アドレスの変動は命中確認後にのみ「候補」として記録する。

### 5. 無効判定手順

- **判定**: run 完了後、シナリオごとに確認証拠を点検。状態変化が確認できない（体力バー減少が見えない／位置変化が見えない／ゲージ変動が見えない／ブースト効果が見えない／タイマが動かない）→ そのシナリオを**無効**として記録（理由＋観測内容）。
- **修正**: 無効原因を分析（window ずれ／intro banner 干渉／ボタン mapping 不一致／duration 不足／攻撃距離不足（range 外））→ 入力スクリプトを修正（window ずらし/duration 延長/ボタン変更/距離調整）→ そのシナリオの run を再実行。
- **制約**: 無効 run の差分観測結果を候補特定の根拠にしない（無効としてのみ記録）。
- **例**: S6 開始で intro banner（"DECIDE THE DESTINY"）が残り表示なら window を later へずらし（B0+300）再実行。

### 6. 記録フォーマット

- シナリオごとに task file「シナリオ妥当性記録フォーマット」どおり記録: シナリオ／入力内容（スクリプトパス＋frame window）／対象の状態変化／確認した状態変化＋証拠（capture ファイルパス＋視覚判定結論）／妥当性（有効/無効＋理由）／観測した候補領域（dump diff の page＋アドレス特徴）。
- **候補領域解析**: rdram dump diff スクリプト（`docs/ai/tmp/rdram_dump_diff.py`・run 実施時に作成・2 dump の page-level diff＋window 帰属）で changed page を出力 → Step 1 ホット領域（0x1fef000/0x2fc000/0xa8d000/0x317000）と照合＋全 changed page 一覧。
- **候補の粒度（ユーザー条件3・2026-12-17）**: 差分観測の候補は**ページ水準の絞り込み（4KB page＋変化特徴）に留まる見込み**であり、意味特定（アドレス↔意味）と決めつけない。意味付けが推測の場合は「推測」と明記する（確定は Steps 3-4）。

### 実施記録（run 投入・2026-12-17）

- **Run A（較正 run）投入**: 2026-12-17 ~13:00 JST・`background_build.ps1 start step2_runA`・pid 10736・log `scratch/step2_runA.log`・status `scratch/step2_runA.status`・Target 8000 frames・dump 7 frames（seat1・`scratch/runs/step2_A_dump`）・capture 7 frames（両 seat・`scratch/runs/step2_A_seat{1,2}`）・run 前の scenario run 成果物なし（exe＝判定 exe 57,099,776B・probe 計装入り）。完了は bg-build-notify 通知駆動（ポーリングしない）。
- **Run B-D**: Run A の較正結果（S2 体力バー減少の視認性）通知後に直列投入（.104 runner 直列）。→ **較正通過のため 2026-12-17 ~13:05 JST 投入**: `background_build.ps1 start step2_runBCD`・pid 9640・log `scratch/step2_runBCD.log`・chain wrapper `docs/ai/tmp/step2_run_BCD.ps1`（B→C→D 直列・最初失敗で停止）。
- **Run B-D 投入**: 2026-12-17 ~13:05 JST・pid 9640・完了は bg-build-notify 通知駆動。

### Run A 結果（2026-12-17・完了 exit 0・wall_s=98・両 seat code=0・visual 判定済）

完了確認: 終了コード＋log 末尾＋成果物の更新日時/サイズ併記（dump 7×33,554,432 bytes @13:00:12-13:00:33・capture 7 PNG/seat・両 seat 同一 frame でサイズ一致＝cross-check 整合・session checksum frame 2495＋entry ~5505＝absolute 8000 到達・seat1 `[input:script] entries=4 invalid=0`・seat2 `entries=1 invalid=0`・SQUARE press/release 記録 frame 7100/7130 mask 0x7fff）。

- **S1 接近移動＝有効**: 入力＝seat1 `6500:6650@RIGHT`（d-pad RIGHT・接近移動）。確認した状態変化＝画面距離変化（capture_f6500 離間・timer 76 → capture_f7000 隣接・timer 68・両体力バー full＝control clean・ヒット无）。観測した候補領域＝rdram dump 6500 vs 7000 の page-level diff（`scratch/runs/step2_A_dump`・分析はページ水準絞り込みに留まる・意味は決めつけない）。
- **S2 攻撃命中＝有効（較正通過）**: 入力＝seat1 `7100:7130@SQUARE`（weak punch A 弱パンチ単発・30 frame 押下・press/release 記録済）。確認した状態変化＝P2（RAOH）体力バー（右上）の暗い減少 notch が攻撃後に出現（capture_f7100 両バー full → capture_f7160/f7240 notch 出現）＋ヒット反応（ポーズ変化・攻撃 animation）＝独立した命中証拠（画面表示）で確認。空振りではない（体力減少あり）。較正結論＝**SQUARE 弱パンチ単発の体力バー減少は視覚判定可能**。観測した候補領域＝rdram dump 7100 vs 7200 の page-level diff（ページ水準・意味は推測と明記して Steps 3-4 へ）。
- **S6 タイマ経過＝有効（較正知見付き）**: 入力＝両 seat idle（無入力）。確認した状態変化＝match timer countdown（capture_f6200 timer 77 → f6500 76 → f7000 68 → f7100 66 → f7160 65 → f7240 64）。**較正知見**: capture_f5600 は HUD 不在（battle intro・health bar/timer 描画前）→ S6 の確認ペアは実質 6200 vs 6500（HUD 出現後）。観測した候補領域＝rdram dump 5600/6200/6500 の page-level diff（ページ水準）。
- **共通注記（ユーザー条件3）**: 上記候補領域はページ水準の絞り込みであり、意味特定と決めつけない。意味付けが推測の場合は「推測」と明記する。

### Run A dump ページ水準差分分析（2026-12-17・`tools/analysis/step2_dump_diff.py`・page 4KB・逐次 lightweight）

方法: ページ水準（4KB）diff＋共通変動の baseline 差し引き（S6 無入力ペア 6200 vs 6500 = baseline）。レポート: `scratch/runs/step2_A_diff_report.txt`。**命中証拠は変更なし**（画面体力バー減少＋ヒット反応で確認済・候補アドレス変動は命中証拠にしない）。

- **S6 idle baseline（6200 vs 6500・無入力）**: changed 510 ページ＝共通変動 baseline（タイマ tick・idle animation 等）。top: 0x053f000・0x0540-0x0543・0x0589・0x06ff-0x0704・0x05a5 等（0x053-0x05axxxx と 0x06ff-0x075xxxx 帯）。
- **S1 接近移動（6500 vs 7000）**: changed 303 ページ・**シナリオ固有＝52 ページ**（baseline 外）: top 0x033a-0x033d（571/493/428/415 bytes）・0x0a8b/0x0a8c・0x1e57/0x1e62/0x1e41/0x1e58・0x0a55-0x0a5f・0x0a07-0x0a10・0x09f2。baseline overlap 251 ページ＝共通変動。画面確認済状態変化＝画面距離変化（入力 `6500:6650@RIGHT`）。候補意味＝**推測**: 位置系領域（未確定・Steps 3-4 で特定）。
- **S2 攻撃命中（7100 vs 7200）**: changed 231 ページ・**シナリオ固有＝24 ページ**: top 0x09d2（590）・0x09d4（421）・0x1e71（342）・0x1fe9（311）・0x1e59（231）・0x0a8c（226）・0x1e62（173）・0x1e42/0x1e58/0x0328-0x032c/0x1fe8/0x1e6f。baseline overlap 207。画面確認済状態変化＝P2 体力バー減少＋ヒット反応（入力 `7100:7130@SQUARE`）。候補意味＝**推測**: 命中関連領域（未確定）。0x1fe8/0x1fe9 は 0x1fef000（Step1 dirty 38% ページ）近傍＝heap 終端近傍であることのみ既知 fact・意味は推測。
- **全ペア共通 changed＝200 ページ**: 0x02fc000（record manager）・0x0317000・0x0308-0x034a クラスタ（gp/allocator/static 帯）を含む。Step1 ホットページ（0x1fef000/0x2fc000/0xa8d000/0x317000）は 3 ペーズ全部の changed セットに存在。
- **限界（明記・ユーザー条件3）**: (a) window 長差（300/500/100 frames）→ idle 変動の蓄積が不均等で baseline 差し引きは過少差し引きになり得る。(b) idle animation の位相がペア間で非整列 → 一部 animation ページは全ペアに入り分離不能。(c) page 粒度では同一ページ内複数フィールドを分離不能。(d) S1 固有と S2 固有の重複（0x1e58/0x1e62/0x0a8c/0x09f2/0x032c）→ 帰属曖昧（位置残余か命中関連か・推測・未確定）。(e) 意味は断定しない（確定は Steps 3-4）。

## 確認済みシステム（ゲーム前提・ユーザー指示 2026-12-17・出典: ユーザー提供 wiki「ブーストゲージ考察」https://www6.atwiki.jp/hokuto/pages/220.html ＋ GameFAQs Move List and Guide）

1. **ブーストゲージ（boost gauge）**: 開始時 0%・最大 300%・100% 以上で使用可能。増加方法＝相手に攻撃を当てる（ガードされても可）・相手の攻撃を喰らう（ガードしても可）・特定の構え技。
2. **増加量**: 弱攻撃ヒット/ガード 10%・強攻撃ヒット/ガード 20%・バニシングストライクヒット 20%・ガード 50%。防御側は攻撃側通常増加量の半分。**開幕 4 秒間は増加しない**（バニシングストライク除く）。ブースト使用後約 8カウントは増加しない。
3. **消費**: 通常版 20%・キャンセル版 50%。**100% 未満では発動しない** → ブースト発動シナリオ（S5）には事前 100% 到達の溜め工程が必須（弱 10回・強 5回・バニシングガード 2回等）。
4. **オーラゲージ（aura gauge）**: 攻撃当て・ガード・被弾で溜まり、究極奥義等で消費。S4 は対象ゲージ（ブースト/オーラ/北斗七星/ガード）を明記し、対象ごとに溜め工程と消費工程を分ける。
5. **北斗七星ゲージ**: 相手のゲージを満タンから減らす形式。究極奥義・バニシングストライク・グレイブシュート絡みのコンボ中必殺技等で削れる。通常弱攻撃単発では削れない。
6. **ガードゲージ**: 特定キャラ組み合わせでのみ表示。通常ガードごとに減少。非表示組み合わせでは変動しない。
7. **挑発**: 使用で相手のオーラゲージとブーストゲージが 1 本ずつ増加。溜め工程の代替に使う場合、両ゲージ同時変動を記録する。

## Run C／D 無効判定（2026-12-17・ゲーム前提未充足）

- **Run C（S5 ブースト発動）＝無効**: 理由＝溜め工程なし（R1 押下時ブーストゲージ 0%）。前提3「100% 未満では発動しない」により R1 単体 hold は発動不能（画面: BOOST ゲージ dark/empty・効果なし＝capture_f7050-f7520 で確認）。RIGHT+R1（7400:7460）の位置変化（f7400 離間→f7520 隣接）は**歩行帰属**（RIGHT 入力による移動であり、ブースト dash への帰属不能・Run C に RIGHT 単独 control window 不在）。画面証拠でブースト発動未確認＝シナリオ妥当性ゲート条件1 不充足。候補領域（dump diff・step2_C_diff_report.txt）は証拠に使わない。
- **Run D（S4 ゲージ増減）＝無効**: 理由＝(a) 対象ゲージ未明記（BOOST と AURA を同時に観察）。(b) 溜め工程未指定・不足（弱攻撃 4回＝攻撃側 20%・防御側 10%・可視閾値未満）。(c) 消費工程なし（減少観察欠落）。画面: HIT landed は確認（体力バー notch・f7400/f7800）だが BOOST/AURA ゲージ変動は f7050-f7800 で可視変化なし＝増減未確認。
- **Run C2（chain・pid 13260・完了 13:11:48・exit 0・wall_s=103）＝無効**: 成果物確認（dump 4×32MB・capture 5・parse entries=4 invalid=0）。判定＝溜め工程なし → ゲージ 0%（BOOST bar dark/empty・capture_f7300/f7420）→ 前提3「100% 未満では発動しない」によりブースト発動不能。f7300→f7420 の位置変化は歩行帰属（RIGHT 入力の移動・dash 固有效果なし）。候補領域は証拠に使わない。
- **Run D2（chain・pid 13260・完了 13:13:23・exit 0・wall_s=95）＝無効（S4 設計として）**: 成果物確認（dump 5×32MB・capture 5・parse entries=5/4 invalid=0）。判定＝消費工程なし＋対象ゲージ（ブースト）の溜めが画面で確認不能 — BOOST bar は f7200/f7800 で dark のまま（HIT landed は「2 HIT」コンボカウンタ f7200＋体力バー notch で確認）。**AURA ゲージの溜まりは観察可**（f7800 左下 blue fill）＝オーラ溜まり（前提4）の部分証拠。**観察相違**: 前提2（強攻撃ヒットでブースト＋20%）は D2 で画面確認不能 → step2_E（強攻撃 5回＝100%）で再検証。still dark なら前提と観察の相違として記録しユーザーへエスカレート。候補領域は証拠に使わない。
- **開幕 4 秒条件**: round start ~5505＋4s ≒ 5745 までゲージ増加なし。本 run の攻撃 window は 7100 以降で条件充足（問題外）。

## 修正シナリオ設計 step2_E（S4＋S5・溜め工程／変動工程分離・ユーザー指示 2026-12-17）

- **対象ゲージ明記**: ブーストゲージ（主: 溜め＝強攻撃ヒット、消費＝R1 使用で減少観察）・オーラゲージ（副: 溜めのみ観察。消費＝究極奥義はコマンド未脚本化＝未網羅として記録）。ガードゲージ＝capture で KENSHIRO vs RAOH 組み合わせの表示有無を確認（非表示なら変動不能と記録）。北斗七星ゲージ＝special combo 未脚本化＝未網羅として記録。
- **溜め工程（S4 増観察 window）**: seat1 接近 `6500:6650@RIGHT` → 強パンチ C（TRIANGLE）5回 `7100:7130|7200:7230|7300:7330|7400:7430|7500:7530`（強攻撃ヒット 20%×5＝100% 到達・防御側 P2 は被弾半分 10%×5＝50% を記録）。capture 7050/7300/7560（BOOST bar 充填観察）。
- **変動工程（S5 発動＋S4 減観察 window）**: settle 後 R1（boost E）使用 `7700:7760`（通常版 20% 消費・100%≧で発動）。capture 7760/7850（BOOST bar 減少＋発動効果観察）。dump 7050/7300/7560/7760/7850。
- **seat2**: `4500:4540@START`（idle・被弾側）。
- **確認方法**: 画面 PNG キャプチャの BOOST/AURA bar 充填・減少＋発動効果（独立証拠）。候補アドレス変動は証拠にしない。dump diff は候補領域のページ水準絞り込みのみ。
- **記録フォーマット**: シナリオごと＝溜め工程／変動工程／確認した状態変化／観測候補領域を対応付け（正式名称）。S4 と S5 は step2_E 内の window 分離で帰属（溜め window＝S4 増・消費 window＝S5 発動＋S4 減）。
- **投入条件**: Run C2/D2 chain（pid 13260）完了通知後（.104 runner 直列）。`background_build.ps1 start step2_runE`。

### step2_E 結果（2026-12-17・完了 13:15:16・exit 0・wall_s=94）＋S4/S5 最終判定

- **成果物確認**: dump 5×33,554,432 bytes（13:14:57-13:15:10）・capture 5 PNG/seat・parse entries=9 invalid=0・TRIANGLE press 7100・R1 press 7700 記録済。
- **溜め工程（TRIANGLE 5回＝強攻撃ヒット）**: 画面＝**BOOST bar 充填なし**（f7560 で dark/empty）＋**AURA bar 部分 blue fill（P1 側）**＋P2 体力バー notch＝ヒット landed。→ **前提2（強攻撃ヒットでブースト＋20%）は画面で再検証不能**（観察相違確定）。
- **変動工程（R1 消費 7700:7760）**: 画面＝**発動効果なし**＋BOOST 可視変化なし（dark のまま）→ 前提3（100% 未満では発動しない）と整合。発動未確認。
- **S4 最終判定＝無効（設計として）**: ブースト主＝溜めが画面確認不能＋消費観察なし。オーラ副＝溜まり観察可（P1 側 blue fill）＝部分証拠（消費は未網羅: 究極奥義コマンド未脚本化）。
- **S5 最終判定＝無効**: ブーストが可視 100% に達せず発動しない（R1 効果なし）。
- **観察相違（エスカレーション項目・ユーザー判断待ち）**: 前提2/4（ヒットでブースト＋20%・被弾でオーラ溜まり）vs 観察（ヒット landed にも関わらず BOOST bar 両側 dark・AURA fill は P1 側のみ・P2 側なし）。推測（未確認）: (a) 本ビルド/モードのゲージ機構が前提 wiki と異なる（版/モード違い）。(b) BOOST bar 充填が閾値まで描画非表示。(c) VS 2P モードでの溜まり条件が異なる。(d) 行ラベル読み違えの可能性（ただし AURA fill 描画可視のため行自体は描画可能＝推測）。
- **候補領域（ページ水準・推測・証拠にしない）**: CHARGE（7050 vs 7560）固有 64 ページ・CONSUME（7560 vs 7760）固有 36・POST（7760 vs 7850）固有 19・全ペア共通 177（レポート `scratch/runs/step2_E_diff_report.txt`・cross-run baseline 近似＝限界は Run A 分析節参照）。
- **エスカレーション推奨**: **Steps 3-4 は有効シナリオ（S1/S2/S3/S6）で進行**（ゲージ シナリオに非依存）。**S4/S5 は保留**でユーザー判断待ち（選択肢: (a) オーラを S4 主対象化＋ブーストは未網羅記録／(b) ブースト機構の追加調査（バニシングガード・構え・挑発の代替溜め）／(c) S4/S5 廃止）。理由: Steps 3-4 はゲージに非依存で進め可能・相違はゲーム知識の判断を要する。
- **決着（ユーザー指示 2026-12-17）**: S4/S5 は**廃止せず保留**＋**具体コマンドで再設計**（1P デフォルトキャラ ケンシロウ前提・下記節）。Steps 3-4 は S1/S2/S3/S6 で進行（指示どおり）。

## S4/S5 再設計（具体コマンド・ユーザー指示 2026-12-17・保留 not 廃止・実行はユーザー承認待ち）

出典（ユーザー提供）: GameFAQs Move List and Guide（Fist of the North Star）＋ケンシロウコマンドリスト（homepage3gore.game.coocan.jp/hokuto/kenshiro.html）。

### 技一覧（ケンシロウ P1・正式名称＋ノテーション＋当シナリオでの用途）

- **秘孔・醒鋭孔（236+C・↓↘→＋強P＝TRIANGLE）**: 通常ヒットで北斗七星を 1 つ削る → **北斗七星ゲージ変動シナリオの本命**。
- **ヘヴィーストライク（弱P＋弱K＝SQUARE+CROSS）**: ガード不能・北斗七星を 1 つ奪う → 北斗七星変動の代替技。
- **バニシングストライク（強P＋強K＝TRIANGLE+CIRCLE）**: 北斗七星 1 削り＋ヒットでブースト＋20%・ガードで＋50% → 北斗七星変動＋ブースト溜めの代替技。
- **天破の構え（214+C・↓↙←＋強P＝TRIANGLE）**: 構え技自体でブーストゲージ増加（**空振り可**）＋次の技の北斗七星削減量＋1 → ブースト溜めの代替工程。
- **北斗天将雷撃（623+A・→↓↘＋弱P）**: 密着で当てる・北斗七星は通常ヒット 0／カウンターヒット 1 → **カウンター条件技＝北斗七星シナリオでは主対象にしない**（条件の画面確認不能のため・ユーザー条件4）。
- **北斗羅裂拳（623+C・→↓↘＋強P）**: 前進しながら拳連打 → 密着接近の補助候補（主対象外）。

### シナリオ工程分離（ユーザー条件2: 接近密着／コマンド入力／画面確認の 3 工程）

- **S4 再設計（北斗七星変動 主＋ブースト溜め 副）**:
  - 工程1 接近密着: P1 `RIGHT` 歩行で P2 と密着作的成（画面: キャラ隣接を確認）。
  - 工程2 コマンド入力: 236+C（秘孔・醒鋭孔）モーション入力＝`DOWN` brief → `DOWN+RIGHT` brief → `RIGHT` brief → `TRIANGLE`（frame-tagged 方向列＋押し、buffer 内成立）。代替/追加: ヘヴィーストライク `SQUARE+CROSS`・バニシングストライク `TRIANGLE+CIRCLE`・天破の構え `DOWN→DOWN+LEFT→LEFT→TRIANGLE`。
  - 工程3 画面確認: 北斗七星 pip（体力バー下中央の小円）削減＋技出現（必殺技演出）を capture で確認。**通常技に化けた入力を必殺技シナリオとして扱わない**（技出現演出で判定）。
  - 記録: 実際のコマンド入力／確認した状態変化（pip 削減・技出現）／観測候補領域（dump diff ページ水準）。
- **S5 再設計（ブースト発動）**:
  - 工程1 接近密着＋溜め: バニシングストライク（`TRIANGLE+CIRCLE`）ヒットを**実際に当たった回数＋ブーストバー表示で数えて** 100% 到達を確認（抽象計算ではない・ユーザー条件3）。到達確認不能なら無効記録＋入力修正＋再実行。代替: 天破の構え空振り溜め（ブースト増加・空振り可）。
  - 工程2 消費/発動: ブースト 100% 確認後 R1 使用 → 発動効果＋ブーストバー減少（20%）を capture で確認。
  - 記録: コマンド入力／溜め回数＋バー表示／確認した状態変化／観測候補領域。
- **共通**: 技成立（必殺技出現）の画面確認を必須とし、通常技化を排除。候補アドレス変動は証拠にしない。

## ブーストゲージ補足前提（ユーザー指示 2026-12-17・検索確認済・出典: nicopedia「北斗の拳(アーケード)」記事 ＋ atwiki「ブーストゲージ考察」）

1. 開幕の増加しない時間は試合開始前・掛け合いデモ開始前からカウント。デモ飛ばし → 増加しない時間が終わる前に試合開始。デモを最後まで見ると試合開始直後からブーストが溜まる。
2. グレイブコンボ中はブーストが一切溜まらない。どちらかがブーストを使ってから一定時間は両者とも溜まらない。
3. 弱攻撃など攻撃レベルの低い攻撃は当てても蓄積補正なしではわずかしか溜まらない。バニシングストライクは当ててもガードさせても必ず一定量溜まる（追撃でブーストを使う関係上）。
4. 増加量の目安: 弱攻撃 10%・強攻撃 20%・バニシングストライクのヒット 20%・ガード 50%。

### step2_E の原因切り分け（強攻撃後もブーストバー充填がなかった原因候補・画面で再検証可能）

- **原因 (a) 開幕増加なし（デモ飛ばし）**: 本 flow は asset load でデモ飛ばし → 増加なし window が溜め window（t+26-33s）を覆い得る。再検証＝E2 の late window（t+45s 以降）溜め＋cycle 毎 capture: late window でのみ充填観察 → 原因 (a) 確定。
- **原因 (b) 攻撃レベル**: step2_E は強攻撃（前提4 で 20%）＝低レベルではない。ただし前提3 で低レベル攻撃はわずか。再検証＝E2 は天破の構え（10%/cycle・空振り可）を cycle 毎 capture で観察し per-cycle 増分を見る。
- **原因 (c) グレイブコンボ／ブースト使用後の増加なし**: step2_E は溜め前にブースト不使用・グレイブコンボ入力なし → 設計 fact で除外（記録）。E2 も 100% 到達前のブースト使用とコンボ連鎖を避ける。
- **前提が誤りと決めつけない**: 切り分け結果は観察として記録。late window で天破の構え ×10 でも充填観察不能なら無効記録＋エスカレート（前提と観察の相違が存続）。

### E2 再設計実行設計（溜め＝天破の構え反復・cycle 毎 capture・bar 表示で 100% カウント）

- **溜め＝天破の構え（214+C・↓↙←＋強P＝TRIANGLE・空振り可 +10%）cycle**（60 frame cycle: motion DOWN→DOWN+LEFT→LEFT→TRIANGLE 押し）。
- **window**: early probe 構え ×3（7100-7300・原因 (a) early 側）→ wait 7300-8150 → late probe 構え ×10（8200-8740・原因 (a) late 側＋100% 溜め）→ R1 消費 9500:9560。
- **capture**: 7050, 7150, 7250, 7350, 8150, 8300, 8450, 8600, 8750, 8900, 9600, 9700（cycle 毎 bar 充填＋消費減少）。
- **dump**: 7050, 7350, 8150, 8900, 9700。Target 10000。
- **100% 到達＝実際に溜まった cycle 回数＋ブーストバー表示でカウント**（抽象計算ではない）。到達確認不能なら無効記録＋入力修正＋再実行。
- **投入**: `background_build.ps1 start step2_runE2`（pid 3080・log `scratch/step2_runE2.log`・生成器 `docs/ai/tmp/gen_step2_E2.ps1`・p1 entries=56）。完了は通知駆動。

### step2_E2 結果（2026-12-17・完了 13:24:16・exit 0・wall_s=116）＋原因切り分け＋S4/S5 更新

- **成果物確認**: dump 5×33,554,432 bytes（13:23:33-13:24:10）・capture 12・parse entries=56 invalid=0・TRIANGLE press 8218・R1 press 9500 記録。
- **原因 (a) 開幕増加なし＝画面で確定**: early window（天破の構え ×3・t+26-30s・capture 7150/7250/7350/8150）＝BOOST bar 充填なし（dark/empty）。late window（天破の構え ×10・t+45-56s・capture 8600/8900）＝BOOST bar マゼンタ充填観察可かつ増大。**同一操作が early では充填せず late で充填** → 開幕増加なし時間（デモ飛ばし）が step2_E の非充填原因（step2_E のヒット t+26-33s は window 内）。
- **原因 (b) 攻撃レベル＝window 外で除外**: 天破の構え（10%/cycle・空振り可）は late window で可視充填を生む → window 外では攻撃レベルが阻害因子ではない。per-cycle 増分は部分観察可（f8600→f8900 で充填増大）。
- **原因 (c) グレイブコンボ／ブースト後＝除外**: 溜め前にブースト不使用・グレイブコンボ入力なし（設計 fact）。
- **100% 到達確認不能**: late 10 cycle 後の BOOST bar マゼンタ充填は**部分**（f8900/f9700 で full bar ではない）→ 到達確認不能 → **S5 発動確認不能**（ゲージ <100% で R1 no-op＝前提3 整合）・**S4 減少確認不能**（f9700 で明確減少なし）。**S4 増＝部分有効証拠**（late window 充填観察）。
- **観察**: "GOD FIST BLOW" テキストが f8900 以降（R1 押前）左下に表示 → 意味未確定（**推測**: ブースト関連表示または技名表示。天破の構えの表示名未確認）。観察として記録し断定しない。
- **候補領域（ページ水準・推測・証拠にしない）**: EARLY（7050 vs 7350）固有 72 ページ・LATE_CHARGE（8150 vs 8900）固有 68・CONSUME（8900 vs 9700）固有 64（レポート `scratch/runs/step2_E2_diff_report.txt`・cross-run baseline 近似）。
- **E3 修正設計（100% 到達再挑戦・ユーザー条件: 到達確認不能なら無効＋修正＋再実行）**: 溜め＝**バニシングストライク（TRIANGLE+CIRCLE・前提3: hit/guard とも必ず一定量溜まる）ヒット ×5** を late window（8200-8630・P2 idle・ヒット landed）＋hit 毎 capture（8250/8350/8450/8550/8650）＋bar 表示でカウント。R1 消費 9500:9560＋capture 9600/9700。dump 7050/8150/8650/9700。Target 10000。到達確認不能なら無効記録＋追加修正（cycle 数増加／バニシング guard 50%×2 は P2 ガード入力要）＋再実行。投入: `background_build.ps1 start step2_runE3`（pid 16164・log `scratch/step2_runE3.log`・完了は通知駆動）。

### step2_E3 結果（2026-12-17・完了 13:27:55・exit 0・wall_s=122）＋S4/S5 更新＋E4 対照設計

- **成果物確認**: dump 4×33,554,432 bytes（13:27:02-13:27:42）・capture 9（seat1/seat2 同一ファイル・MD5 一致）・parse entries=9 invalid=0・入力 9/9 登録（TRIANGLE+CIRCLE ×5・8200-8630・R1 9500-9560）・scene enum=2 @5505・rdram-dump wrote 4 行確認。
- **visual 判定**: バニシングストライク ×5 hit 後、左 BOOST bar に紫色充填が出現（f8550 小→f8650 大・full bar ではなく約 15-20%）。f8250/f8350/f8450（1-3 hit 後）＝充填なし（充填は 4 hit 目に初出現）。右 BOOST bar（P2）＝全 frame dark（control・変動なし）。R1 9500-9560 後 f9600/f9700＝左 BOOST bar 変化なし（消費なし・bar 据え置き）。
- **解釈訂正（ユーザー指示 2026-12-17）**: ×5 は**入力回数**のみで成立・命中回数は画面で数えていない → **「5 回命中」と扱わない**。per-hit 対応（充填が 4 hit 目に初出現）は未検証観察のまま。増加量前提との照合は較正フェーズ（step2_CAL）の成立回数カウント後 perform。
- **判定**: **S4 増＝部分有効証拠を再確認しバニシングストライクへ拡張**（late window で BOOST bar 可視紫色充填）。ただし 5 hit で 100% 未達（bar 約 15-20%）→ **S5 発動・S4 減少は確認不能のまま**（R1 no-op＝ゲージ <100% で前提3 整合）。
- **観察上の疑義（confound・未解決）**: 充填が 4 hit 目に初出現し 1-3 hit 目に absence → **hit 対応と time gate（late window の受動蓄積）が分離できていない**。E2 late window の充填も time-based の可能性。→ **E4 対照 run** で切り分け: 同一 window・攻撃なし（接近のみ）＋同一 capture frames。充填出現 → time-based（S4 hit 対応否定）・充填なし → hit 対応（S4 増確認）。
- **E4 対照設計**: p1=`docs/ai/tmp/step2_E4_p1.txt`（3000:3075@DOWN|4500:4540@START|6500:6650@RIGHT・攻撃なし・R1 なし）／p2=START のみ。dump 8150/8650/9700・capture 8150,8250,8350,8450,8550,8650,9600,9700・Target 10000。投入: `background_build.ps1 start step2_E4_run`（pid 16116・log `scratch/step2_E4_run.log`・完了は通知駆動）。
- **Status 更新**: S4 増＝部分有効証拠（バニシングストライクへ拡張・hit 対応は E4 で分離待ち）。S5 発動／S4 減少＝確認不能。ユーザー条件（到達確認不能なら無効＋修正＋再実行）に基づき E4（対照）を修正 run として投入済み。

### step2_E4 対照結果（2026-12-17・完了 13:35:56・exit 0・wall_s=124）＋confound 分離＋E5 設計

- **成果物確認**: dump 3×33,554,432 bytes（13:35:24-13:35:47）・capture 8（13:35:24-13:35:46）・parse entries=3 invalid=0・入力 3/3（攻撃なし・R1 なし）・rdram-dump wrote 3 行確認。
- **visual 判定（対照）**: 同一 game time（timer 48→42→40・E3 と一致）で攻撃なし → 左 BOOST bar **f8150/f8550/f8650 すべて dark/empty（充填なし）**。対照 E3（攻撃あり）は f8550/f8650 で紫色充填出現。
- **判定**: **充填は hit 対応（攻撃誘導）で time-based 受動蓄積ではない** → E3 の confound（hit 対応 vs time gate）が分離された。**S4 増＝有効証拠（攻撃誘導）に昇格**（hit 対応確認）。ただし per-hit 増分と 100% 到達は未確認（E3 で 5 hit → 約 15-20%・充填が 4 hit 目に初出現の理由＝1-3 hit 非着弾（whiff）か per-hit 増分小かは未確定・観察として記録）。
- **S5 発動／S4 減少**: 確認不能のまま（100% 未達・R1 no-op）。
- **E5 設計（cycle 数増加・per-hit capture・ユーザー条件に基づく修正 run）**: バニシングストライク ×10（8200-9130・100 frame interval・E3 と同一 interval で combo 抑制回避）＋hit 毎 capture（8250-9150・10 点）＋R1 9200-9260＋capture 9300/9700。dump 8150/9150/9700。Target 10000。per-hit capture で per-hit 増分と充填出現 hit を直接観察。10 hit でも 100% 未達なら guard variant（E6・P2 ガード入力要・guard 50% の帰属側も同時に観察）へ。投入: `background_build.ps1 start step2_E5_run`（pid 17556・log `scratch/step2_E5_run.log`・完了は通知駆動）。

### step2_E5 結果（2026-12-17・完了 13:41:58・exit 0・wall_s=135）＋per-hit 判定

- **成果物確認**: dump 3×33,554,432 bytes（13:41:17-13:41:43）・capture 13（13:41:17-13:41:43）・parse entries=14 invalid=0・rdram-dump wrote 3 行確認。
- **per-hit visual 判定**: 左 BOOST bar 充填: f8150/f8450（3 hit）=0%・f8750（6 hit）≈10%・f9050（9 hit）≈25-30%・f9150（10 hit）≈30% → **per-hit 増分は small（着弾後 ≈3-5%/hit）・10 hit で 100% 未達**。**解釈訂正（ユーザー指示 2026-12-17）**: ×10 も入力回数のみで成立・命中回数未カウント → 「10 回命中」と扱わない。CAL 成立回数カウント後に照合。
- **S5 発動**: R1 9200-9260 後 f9300/f9700＝boost 領域差分 static（9150→9300 changed=58・purple/orange/yellow 不変）＋画面効果なし → **no-op 確認（<100% で発動せず・前提整合）→ S5 発動確認不能・S4 減少確認不能のまま**。
- **新規観察**: (1) "DEADLY FIST BLOW" テキストが f9150〜f9700 左下〜中央下に表示（R1 後も残留・意味未確定＝**推測**: バニシングストライクの技名／必殺叫び表示）。E2 の "GOD FIST BLOW" と同系統。(2) **P2（防御側）BOOST bar も magenta 充填（≈20%）** → 防御側増加（前提: 防御側は攻撃側の通常増加量の半分）と整合の観察。(3) health_p2 orange 大幅減（後述の再判定で確認）。
- **S4 増**: 有効証拠維持（hit 対応・E4 対照済）。per-hit 増分 small ＋ 100% 未達のため **S4 減少／S5 発動は確認不能のまま**（guard variant E6 は未投入・ユーザー判断待ち）。

### 表示領域 crop 検証・修正・再判定（2026-12-17・ユーザー指示・ずれ発見→修正→再判定済）

- **元画像**: 解像度 **640x478**（640x480 ではない）・表示スケーリングなし・seat1/seat2 capture は同一 MD5（loopback 同一レンダリング）→ seat 間表示差異なし。
- **左右確認**: P1＝左（ケンシロウ・seat1）・P2＝右（ラオウ・seat2）を crop の隣接要素（portrait・BOOST/AURA ラベル側）で確認。**取り違えなし**。
- **発見したずれ（旧座標）**: health_p1 は portrait 縁込み＋bar 右端 cutoff・health_p2 は中央仕切り込み＋bar 終端超・stars_p2 は左円 cutoff（円は 350-376）・boost_p2/aura_p2 は bar 右端 cutoff（bar 終端 ≈575）。北斗七星は **side ごと 2 円・y≈80-91**（左 261-288・右 350-376）。
- **修正後座標（較正時固定・変更は記録）**: health_p1 (70,46,282,61)／health_p2 (330,46,543,61)／stars_p1 (258,76,292,94)／stars_p2 (346,76,380,94)／boost_p1 (72,436,272,448)／boost_p2 (370,436,575,448)／aura_p1 (72,454,272,466)／aura_p2 (370,454,575,466)。step2_crop_diff.py＋step2_region_check.py 更新済。
- **根拠画像**: overlay_full.png（旧座標 v2）・band_health/band_stars/band_bottom crop・stars_zoom4x・v3 crops（`scratch/runs/step2_cal_regioncheck_v2`・`_v3`・`step2_cal_star_E3_8650`・`step2_cal_star_E5_9150`）。
- **再判定（修正座標・E4 対照 8150vs8650 併用）**:
  - **P2 体力減少: 確認**（health_p2 orange 374→128（E3）・374→65（E5）vs 対照 374→401）。
  - **P2 北斗七星削減: 確認（visual）**: f8150 lit → E3 f8650／E5 f9150 dim（icon 状態変化）＋star_p2 changed 162 vs 対照 0。
  - **P1 体力**: 全 capture で bar full（visual）＝可視変化なし。orange count は信頼外（texture shimmer: 対照 -31・E5 -12・E3 -82 で非単調）。
  - **P1 北斗七星**: lit のまま（変動なし）。star_p1 changed 223＝領域内背景（爆発 overlay）ノイズ（対照 0）→ star_p1 の changed_px は星 metric に使わない。
  - **boost 充填**: color mask 曖昧（背景紫＋充填色範囲外）のまま → 判定は全画面 visual ベース維持（E3/E4/E5）。
- **今後の判定**: 切り取り画像＋必要に応じて全画面画像で確認（ユーザー指示 #4）・crop 座標は較正時固定・変更時は記録。

### 代表 crop 保存と目視確認待ち（ユーザー指示 2026-12-17）

- **保存先**: `scratch/runs/step2_cal_representative/`（baseline set・元全画面 `scratch/runs/step2_E5_seat1/capture_f8150.png`）および `scratch/runs/step2_cal_representative_rich/`（state-rich set・元全画面 `scratch/runs/step2_E5_seat1/capture_f9150.png`・P1 boost 充填 ≈30%・P2 充填 ≈20%・P2 体力減少・P2 北斗七星 dim・注: aura_p1 は "DEADLY FIST BLOW" テキスト重畳込み）。各 set 8 ファイル（health_p1／health_p2／stars_p1／stars_p2／boost_p1／boost_p2／aura_p1／aura_p2）＋overlay_full.png。
- **切り取り座標（確定・固定）**: health_p1 (70,46,282,61)／health_p2 (330,46,543,61)／stars_p1 (258,76,292,94)／stars_p2 (346,76,380,94)／boost_p1 (72,436,272,448)／boost_p2 (370,436,575,448)／aura_p1 (72,454,272,466)／aura_p2 (370,454,575,466)。元画像解像度 **640x478**・表示スケーリングなし・seat1/seat2 同一 MD5。
- **目視確認待ち（ユーザー指示 #3）**: 切り取り位置の確認が終わるまで**切り取り画像のみの判定を確定扱いしない**。現行で provisional（ユーザー目視確認待ち）: **P2 体力減少**（health_p2 orange count ベース）・**P2 北斗七星削減**（stars crop dim ベース）・**star_p1 ノイズ除外**（stars crop ベース）。crop-only ではない（確定維持・全画面 visual ベース）: boost 充填観察・time-based 否定（E4）・per-hit 充填観察・R1 no-op（全画面＋crop 併用）。
- ユーザー確認完了後、本節に確認状態を記録し provisional 判定を確定へ昇格する。

### 領域 v3 再定義と旧判定無効化（ユーザー目視 第 3 ラウンド・2026-12-17）

- **ユーザー目視指摘**: 旧「北斗七星」crop（2 円）は**ラウンド表示**可能性。正しい北斗七星＝体力バー直下の**北斗七星形ランプ 7 つ**（全て消えると脇に死兆星）。boost は aura の**上**・aura は最下部（旧 boost crop は boost/aura 両 track の間を跨いでいた＝ユーザー指摘「間の画像」）。health_p2 右端 cutoff（実端 ≈566・旧 543）。
- **v3 領域（5 種×左右・確定・固定）**: health_p1 (60,44,284,60)／health_p2 (330,44,566,60)／seven_p1 (66,63,172,86)／seven_p2 (468,63,572,86)／round_p1 (256,78,294,93)／round_p2 (348,78,382,93)／boost_p1 (30,426,255,446)／boost_p2 (360,426,610,446)／aura_p1 (30,444,255,466)／aura_p2 (360,444,610,466)。元画像解像度 640x478。step2_crop_diff.py／step2_region_check.py 更新済。
- **保存**: `scratch/runs/step2_cal_representative_v3/`（baseline・元 `scratch/runs/step2_E4_seat1/capture_f8150.png`）および `scratch/runs/step2_cal_representative_rich_v3/`（state-rich・元 `scratch/runs/step2_E5_seat1/capture_f9150.png`）・各 10 crop＋overlay_full.png。overlay 収まりはメイン自己確認済（5 種×左右すべて枠内）。
- **旧「P2 北斗七星削減」判定＝無効**（ラウンド表示を見ていた・ユーザー指示 #3）→ seven_p2 領域で再判定（subagent バッチ委譲・background ses_d7d993774ffehEjgc81KKS4gQF・返答待ち）。**boost 充填判定も正しい boost 領域で再判定**（同バッチ）。health_p2 は修正右端で再判定（同バッチ）。
- **CAL subagent 判定結果着信**（ses_d7da7541fffe4bZaXP4NU4R7vS・構造化返答済）: **established 5/10**（闘気／秘孔・醒鋭孔／北斗飛衛拳／北斗龍撃虎／バニシングストライク＝有効）・**無効 1**（北斗蛇雷咬＝control 入力が技を再トリガ）・**判定不能 4**（天破の構え／ヘヴィーストライク／グレイブシュート／ブースト＝境界事例・メイン spot 確認待ち）。
- **provisional 維持**: ユーザー目視判定が通るまで crop ベース判定は確定扱いしない（v3 再判定結果も同様・確認後に昇格記録）。

### 再判定結果（v3 座標・2026-12-17・subagent 返答＋メイン spot 確認済）

- **R1 P2 北斗七星削減: 有効**（seven_p2 changed px: E3=1070・E5=1101・対照 E4=0。lamp 点灯→暗転（E3 は左 4 本以上暗転・E5 は 7 本全暗転・対照は点灯のまま）。pair 画像 `scratch/runs/readjudgment_v3/{E3,E4,E5}/seven_p2_pair.png`）。旧「round pips 監視」の無効判定は本証拠へ置換。mask 数値（purple 45→50 等）は背景 magenta band であり lamp 証拠にしない。
- **R2 P1 boost 充填: 有効**（boost_p1 purple mask: E3 214→516・E5 214→516・対照 214→214。充填が track 約 6〜7 割まで延長・対照は充填なし）。E5 の boost_p1 orange 0→12／yellow 0→84・aura_p1 orange 0→264／yellow 0→219 は「DEADLY FIST BLOW」テキスト重叠で充填ではない。
- **R3 P2 体力減少: 有効**（health_p2 orange: E3 432→128・E5 432→65・対照 432→428。bar 長ほぼゼロ・対照満杯）。
- **メイン spot 確認（rule 6）**: E5 の boost_p1_pair（充填延長）と seven_p2_pair（lamp 暗転）を目視確認 → subagent 判定を受理。
- **provisional 維持**: v3 crop ベース判定はユーザー目視確認通過まで確定扱いしない（ユーザー指示 #5）。通過後に本節へ確認状態を記録し昇格。

### v5 領域拡張と死兆星手順設計（ユーザー指示 2026-12-17・実行は再目視確認後）

- **v5 座標（seven 下方向十分拡張・推定明記）**: seven_p1 (66,63,172,112)／seven_p2 (468,63,572,112)。**死兆星はデフォルト非点灯 → 位置は推定**（P2 ≈(477,85)-(497,105)・E5 f9150 zoom 基準・非点灯時の実位置は未確認）→ 点灯確認まで推測と明記。boost／health／round／aura は v4 まま。
- **保存**: `scratch/runs/step2_cal_representative_v5/`（baseline・元 `scratch/runs/step2_E4_seat1/capture_f8150.png`・非点灯状態）／`scratch/runs/step2_cal_representative_rich_v5/`（state-rich・元 `scratch/runs/step2_E5_seat1/capture_f9150.png`・E5 は lamp 全消灯で死兆星枠内検出・seven_p2 crop 自己確認済）。
- **確認済み前提（ユーザー）**: (1) 北斗七星＝体力バー直下の七星形ランプ 7・全て消えると脇に死兆星輝き＋一撃必殺奥義使用可能。(2) 星削減＝究極奥義／バニシングストライク／グレイブシュートを絡めたコンボ中の特定必殺技等。1 コンボ最大 3・同技は 1 コンボ中 1 回のみ。満タンから死兆星点灯まで最低 3 コンボ。(3) ケンシロウ通常ヒット星削減: 秘孔・醒鋭孔（236+C・星1）／ヘヴィーストライク（A+B・星1）／バニシングストライク（C+D・星1）。天破の構え（214+C）後技は星削減+1。
- **E10 設計（死兆星手順・3 工程分離・単発反復・実行はユーザー再目視確認後）**:
  - (a) 接近／密着工程: RIGHT 6500-6650 approach＋密着確認 capture（8100）。
  - (b) 星削減工程: バニシングストライク単発 ×7（T=8200+100i・i=0..6・100 frame interval＝単発 1 ヒット 1 コンボでコンボ制約（1 コンボ最大3・同技1回）回避）＋hit 毎 capture（T+50）。
  - (c) 確認工程: hit 毎 seven_p2 lamp 数減少（crop diff step）＋7 hit 後 死兆星点灯（seven_p2 領域＋全画面）。
  - **ダメージ／回復記録**: health_p2 orange count を capture 毎記録。ラウンド内回復なし（観察）。余裕見込み: 7 hit ≈ 60-70% ダメージ（E5 10 hit ≈91% 換算）→ ラウンド終了せず。health 危急時は秘孔・醒鋭孔へ切替えて記録。
  - **fallback**: 7 hit で星全消えしない場合（whiff 込み）×9 へ拡張し health 余裕確認。死兆星点灯しない場合は無効記録＋原因切り分け（点灯条件／lamp 数不一致）。
  - **実行ゲート**: ユーザー再目視確認（v5）通過後。設計は本節で提示済み（実行前提示要件 satisfied）。**通過済（2026-12-17・v7 目視＋E10 実行完了・S6 有効確定・E10 判定受領節参照）**。


### v6 health 領域修正と再判定（ユーザー目視 第 6 ラウンド・2026-12-17）

- **ユーザー目視**: v5 health_p2 左端にタイマー混入（誤認）。zoom 確定: タイマー x≈289-356・P2 bar 369-560・P1 bar 76-281（旧 health_p2 左 330 はタイマー右部込み。health_p1 は肖像混入なし＝肖像終端 ≈64・タイマー始 ≈289 の間に bar 76-281 収まり）。
- **v6 座標**: health_p1 (74,44,283,60)／health_p2 (367,44,562,60)。他領域は v5 まま。スクリプト更新済。
- **保存**: `scratch/runs/step2_cal_representative_v6/`（baseline・元 `scratch/runs/step2_E4_seat1/capture_f8150.png`）／`scratch/runs/step2_cal_representative_rich_v6/`（state-rich・元 `scratch/runs/step2_E5_seat1/capture_f9150.png`）。overlay 自己確認済（health 枠にタイマーなし・左右端完全・死兆星 seven 枠内）。
- **再判定（v6・体力）**: P2 体力減少維持（health_p2 orange 425→119（E3）・425→57（E5）vs 対照 425→416）。旧 v5 の yellow count はタイマー金文字込み（a=147）→ v6 で除外（a=108・yellow 108→74/24）。health_p1 orange 457 baseline 不変（bar 完全包含確認）。
- **provisional 維持**: ユーザー再目視通過まで確定扱いしない（**gate 通過済**: 昇格は次節・判定受領＋再検証は本節 note 参照）。
- **note**: E9 判定 subagent は v5 座標下で実行中 → 判定が health_p2 数値を引用する場合 v6 で再検証（タイマー混入は yellow count に影響・orange 減少信号は同ソース）。**受領済・v6/v7 再検証＋確定済（E9 判定受領節参照）**。

### step2_E6 判定委譲と step2_E7 設計（2026-12-17）

- **E6 成果物確認**: dump 3×33,554,432 bytes（14:12:12-23）・capture 9×2 seat・seat1 entries=10 invalid=0・seat2 guard burst ×3（8195-8225／8295-8325／8395-8425）＋R1 8600-8660 登録確認。
- **判定委譲**: subagent バッチ（background ses_d7d933725ffeXquv819NucYkv4・G1 ガード成立回数／G2 bar 100% @8500／G3 R1 消費＋発動効果（seat2 診断込み）／G4 cycle 毎 3 点記録）→ 返答待ち・着信後メイン spot 確認 → 記録。
- **step2_E7 設計（P2 位置特定・Steps 3-4）**: seat2 LEFT walk 8200-8500（P1 へ接近）・seat1 は approach 後 idle。dump 8100/8500・capture 8100/8250/8400/8500/8700・Target 10000。単調性分離: 8100vs8200（walk 前 static）／8200vs8500（walk 中変動）／8500vs8700（walk 後 static）→ P2 位置候補（P1 idle で cleanly 分離）。投入: `background_build.ps1 start step2_E7_run`（pid 14512・log `scratch/step2_E7_run.log`・完了は通知駆動）。
- **step2_E7 結果（完了 14:18:06・exit 0・dump 2×33,554,432・14:17:33-41・seat2 LEFT 8200-8500 登録）**: 0x1E55E2C static（cross-check passed）。P2 位置候補 **0x1E5445C/64 pair（d=-43.63・左walkで減少→x 候補・推測）**＋mirror 0x00A8A3C8。他候補 pair 0x1E533C4（+50.22）／0x1E548FC（+21.19）／0x1E53774（-7.46）＋mirror 0x00A8B250／0x00A891E0／0x00A8A064＝walk 対象オブジェクトのパラメータ slot か camera 関連（未確定）。mapping 第3ラウンド節に記録。
- **step2_E8 設計（軸同定・符号反転確認）**: seat2 RIGHT walk 8200-8500（後方移動・x 増加期待）で 0x1E5445C の符号反転を確認 → x 軸同定。投入: `background_build.ps1 start step2_E8_run`（pid 13300・log `scratch/step2_E8_run.log`・完了は通知駆動）。

### v4 領域修正と E6 判定・E8 軸同定・E9 設計（2026-12-17）

- **v4 座標修正（ユーザー目視 第 4 ラウンド）**: boost_p1 (16,424,258,448)／boost_p2 (356,424,624,448)（1P 左端・2P 右端 cutoff 修正＝外側拡張）・seven_p1 (66,63,172,106)／seven_p2 (468,63,572,106)（下方向拡張＝**死兆星表示位置を含む**・死兆星は P2 で ≈(477,85)-(497,105) を zoom 確認＝lamp 下左脇）。保存: `scratch/runs/step2_cal_representative_v4/`（baseline・元 E4 f8150）／`scratch/runs/step2_cal_representative_rich_v4/`（state-rich・元 E5 f9150・死兆星枠内確認済）。overlay 自己確認済。
- **v4 再判定（信号維持確認）**: E5 8150vs9150: health_p2 orange 432→65・seven_p2 changed 2962（lamp 暗転＋死兆星）・boost_p1 purple 237→544・round 小変動。E4 対照 8150vs8650: seven_p2 changed 0・boost_p1 changed 90（purple 不変）・health_p2 432→428。v3 判定は v4 で維持（provisional はユーザー再目視通過まで）。
- **E6 判定結果（subagent 返答受理・scratch/runs/step2_E6_judgment.txt）**: G1 ガード成立 **0/3 無効**（guard spark なし・hit landed＝health step 減 8330/8500＋8500 knockdown＝非ガードヒット）。G2 bar 100% @8500 **無効**（track empty＝2 hit では per-hit 増分が可視閾値以下・E3/E5 整合）。G3 R1 消費＋発動効果 **無効**（変化なし・gauge <100%）。G4 cycle 毎: (1) 入力順序有効／高・(2) motion 判定不能／中・(3) cycle 2・3 有効／高（hit 証拠）。**未達原因**: guard release が strike 終端より先（8225<8230 等）で block 成立条件を満たさず guard 未成立 → 50%×2 到達せず。seat2 capture は seat1 と byte 同一（MD5）→ seat2 view 非独立（P2 側診断は共有 view 限局）と記録。
- **E8 軸同定結果（完了 14:22:20・dump 2×33,554,432）**: **0x1E5445C/64 pair ＝ P2 x 軸候補確定（推測→符号反転確認）**: LEFT walk d=-43.63（E7）／RIGHT walk d=+34.82（E8）。0x1E548FC は両方向で同一 d=+21.19 → 方向非依存（P2 x でない）。0x1E533C4/0x1E53774 は E8 で static・E7 で変動 → 方向依存（x でない）。0x1E55E2C は E7/E8 とも static（P1 slot 分離確認）。mapping 第3ラウンド節へ反映済。
- **step2_E9 設計（guard window 拡張・E6 修正）**: P2 guard burst を strike 終端越えに拡張: RIGHT 8190-8250／8290-8350／8390-8450（T-10..T+50）。P1 は E6 と同一（approach tap＋vanish T..T+30）＋R1 8600-8660 両 seat。capture 8100/8230/8330/8430/8500/8650/8700/8800/9000・dump 8100/8500/8700・Target 10000。guard 0/3 のままなら vanish 不可ガードまたは guard 機構差として記録しユーザー判断へエスカレート。投入: `background_build.ps1 start step2_E9_run`（log `scratch/step2_E9_run.log`・完了は通知駆動）。
- **step2_E9 成果物確認・判定委譲（2026-12-17）**: 完了 14:27:11・exit 0・wall_s=130・dump 3×33,554,432（14:26:33-47）・capture 9・seat1 entries=10 invalid=0・seat2 guard burst 拡張（8190-8250／8290-8350／8390-8450＝T-10..T+50）＋R1 8600-8660 登録確認。判定バッチ subagent 委譲（background ses_d7d8600f7ffeqd9U1SbHXdgi6Z・G1 ガード成立回数／G2 bar 100% @8500／G3 R1 消費＋発動／G4 cycle 毎 3 点・seat2 独立性 MD5 検証込み）→ 返答待ち・着信後メイン spot 確認 → 記録。**受領＋spot 確認＋記録済（E9 判定受領と再検証節参照）**。

### step2_E6 設計（guard variant・ユーザー指示 2026-12-17・投入済）

- **目的**: P2 ガード入力 → P1 バニシングストライクをガードさせ、ブースト 50%×2 で 100% 到達 → R1 発動＋20% 消費の可視変化＋発動効果（高速移動等）確認。
- **入力設計**: P1: setup（DOWN 3000-3075／START 4500-4540／RIGHT 6500-6650 approach）＋3 cycle（RIGHT approach T-60..T-20 で距離再詰め＋バニシング T..T+30・T=8200/8300/8400・100 frame interval）＋R1 8600-8660。P2: START＋guard burst RIGHT T-5..T+25（バニシング hit window 整列）×3＋R1 8600-8660（**診断**: guard 50% の帰属が防御側なら P2 側発動を確認）。
- **条件遵守**: late window 溜め開始（8200・開幕増加なし時間経過確認済＝E2 確立・baseline capture 8100 で確認）・グレイブコンボ回避（グレイブ入力なし・バニシング単発）・ガード成立を画面で確認し回数をカウント。
- **capture**: 8100（baseline）／8230・8330・8430（cycle 毎）／8500（bar check・100% 判定）／8650・8700・8800（R1 後消費＋発動効果）／9000。dump 8100/8500/8700。Target 10000。
- **判定計画**: 完了通知時 subagent バッチ委譲（guard 成立回数／bar 100%／R1 消費＋発動効果・構造化返答）＋メイン spot 確認（bar 100%・発動効果）。v3 座標＋全画面併用・成立判定 3 点記録。
- **未達時**: ガード成立回数／per-hit 増分／未達原因を切り分けて記録 → 入力修正・再実行（ユーザー指示 #5）。
- **投入**: `background_build.ps1 start step2_E6_run`（pid 4548・log `scratch/step2_E6_run.log`・完了は通知駆動）。

### ブーストゲージ条件補足と再設計反映（ユーザー指示 2026-12-17）

**溜まる条件**: (1) 相手に攻撃を当てる（ガードされても可）・相手の攻撃を喰らう（ガードしても可）・天破の構えなど特定の技を使う（空振り可）（出典: atwiki hokuto 220.html）。(2) 増加量目安: 弱攻撃 hit/guard 10%・強攻撃 hit/guard 20%・バニシングストライク hit 20%／guard 50%・構え技 10%・受身 20%。必殺技は技により異なり多段技は少なく一発技は多い。防御側は攻撃側通常増加量の半分・アジリティーディフェンス成功時 100% 回収。同出典。(3) バニシングストライクは当ててもガードさせても必ず一定量溜まる（nicovideo dic 北斗の拳アーケード）。(4) 挑発で相手のオーラゲージとブーストゲージが 1 本増加。(5) バニシングストライクを地上コンボ中または空中相手への初段で当てた場合、追撃キャンセルブーストで 1 本分付与（コンボ開始前に 1 本未満の場合）（Dustloop HNK Mechanics）。

**溜まらない／増えにくい条件**: (1) 開幕 4 秒間は増加なし（バニシングストライク除く）。カウントは掛け合いデモ開始前から始まり、デモ飛ばしでは増加なし時間終わる前に試合開始。(2) ブースト使用後一定時間両者とも増加なし（日本語出典 約 8 カウント・Dustloop ゲージ自然減少終了後 5 秒＝**出典間相違・未確定・実測で切り分け**）。(3) グレイブコンボ中は一切溜まらない。(4) 弱攻撃など攻撃レベルの低い攻撃は蓄積補正なしではわずか（増加量目安 10% は条件により実測と合わない場合）。(5) ブースト使用後は 0%・100%・200% 区切りに到達するまで自然減少。移動ブースト 20% 消費（実消費 0.16 本という記載あり＝**未確定**）・キャンセルブースト 50% 消費。(6) ハート様にはブーストゲージなし。レバー後ろ入力状態でブースト発動不可。(7) 蓄積バグ: 長いコンボ後は増加量にプラス補正が継続する場合あり → **判定時に蓄積の有無を記録**。

**再設計の明記条件（S4/S5 および今後の boost シナリオ）**: (a) 開幕増加なし時間の経過確認（4 秒＋デモ飛ばし offset を late window approach で確認してから使用）。(b) グレイブコンボ回避（window 内にグレイブ入力なし）。(c) ブースト使用後の増加なし時間（window 内で boost 使用前後は離して観察）。(d) 自然減少（boost 使用後は 0/100/200 区切りまで計測）。(e) 蓄積の有無の記録（蓄積バグ）。(f) 増加量照合は CAL 成立回数カウント後 perform（入力回数を命中回数換算しない）。

**未確定項目**: 増加量の出典間相違（ブースト使用後の増加なし時間: 約 8 カウント対 5 秒・移動ブースト消費: 20% 対実消費 0.16 本）は実測で切り分けるまで未確定。per-hit 増分観察（≈3-5%/hit）と源目安（20%）の差異も未確定（候補: 成立未カウント／蓄積補正／window 条件）。

### 較正フェーズ設計（ユーザー指示 2026-12-17・コマンド入力成立判定・run は step2_CAL 投入済）

**対象コマンド（1P デフォルト＝ケンシロウ・正式名称・出典: GameFAQs Move List / hokutosite VS）**:

| コマンド | 入力 | ボタン名（injection） |
|---|---|---|
| 闘気 | ↓↘→＋弱P（236+A） | DOWN → DOWN+RIGHT → RIGHT → SQUARE |
| 秘孔・醒鋭孔 | ↓↘→＋強P（236+C） | DOWN → DOWN+RIGHT → RIGHT → TRIANGLE |
| 北斗飛衛拳 | →↓↘＋弱K（623+B） | RIGHT → DOWN → DOWN+RIGHT → CROSS |
| 天破の構え | ↓↙←＋強P（214+C） | DOWN → DOWN+LEFT → LEFT → TRIANGLE |
| 北斗龍撃虎 | ↓↙←＋弱P（214+A） | DOWN → DOWN+LEFT → LEFT → SQUARE |
| 北斗蛇雷咬 | ↓↘→＋強K（236+D） | DOWN → DOWN+RIGHT → RIGHT → CIRCLE |
| ヘヴィーストライク | 弱P＋弱K 同時 | SQUARE+CROSS |
| バニシングストライク | 強P＋強K 同時 | TRIANGLE+CIRCLE |
| グレイブシュート | 弱P＋強P 同時 | SQUARE+TRIANGLE |
| ブースト | 特殊ボタン（100% 以上で発動） | R1 |

注意（ユーザー確定）: 北斗天将雷撃（→↓↘＋弱P）・北斗羅裂拳（→↓↘＋強P）は**ラオウの技**（ケンシロウの技ではない）。ケンシロウの昇竜コマンドは北斗飛衛拳（→↓↘＋弱K）。

**較正方式（per command・1 回）**: 向きと距離固定（approach RIGHT 6500-6650 で隣接固定・P1 右向き）。コマンド入力フレーム列 1 種類のみ流し、方向入力間隔 5 frame・ボタン押し 10 frame 保持（W+15-25）。連続 capture: pre（W-10）＋モーション中 W+5〜W+65 step 10（7 点）。**対照**: 逆向き方向列（同ボタン）またはボタン変更（同時押しは単独押し・ブーストは未使用ボタン R2）を W+80〜 で流し、技が出ないことを capture で確認。成立判定 3 点セット: (1) 入力ログで方向列＋ボタンが受付時間内に順序どおり入ったこと、(2) 画面モーションで必殺技固有の動きが連続キャプチャで確認できること、(3) 固有効果（星削減・ゲージ充填・吹き飛び等）が表示領域差分で確認できること。3 点揃って成立・1点欠けたら無効として入力列修正。較正済み列は部品として再利用し本番シナリオは部品組み合わせ。表示領域差分は自動化（`docs/ai/tmp/step2_crop_diff.py`・crop 8 領域＋changed_px＋color mask）・目視判定は較正時に絞る・対照入力との差分で共通変動差し引き。

**窓レイアウト（step2_CAL・1 run）**: setup DOWN 3000-3075／START 4500-4540／RIGHT 6500-6650。command window W = 8000 + i*160（i=0..9・10 commands・8000-9440）。per window: motion W+0〜W+25・capture W+5..W+65・control W+80〜W+105・capture W+85..W+145。Target 10000。dump 不要（表示領域で判定）。投入は .104 直列遵守（E5 完了後）。

**run 投入履歴**: step2_CAL_run 初投入は失敗（exit 1・elapsed 0s・wrapper param 束縛: `-DumpFrames ""` は mandatory param に空文字をバインド不可・`step2_scenario_run.ps1` param 定義・成果物なし・runner 未起動）→ **step2_CAL_run2 再投入**（pid 1948・log `scratch/step2_CAL_run2.log`・`-DumpFrames 99999`＝未到達 frame で dump 無し・完了は通知駆動・13:49:39 起動・runner pid 8644/19060）。

### 画像判定委任プロトコル（ユーザー指示 2026-12-17）

- **委任トリガ**: 判定が 3 件以上、または判定中に他の作業を進める場合 → サブエージェントへ委譲。単発の確認はメインセッション直接。
- **サブエージェント同時数**: global 正典どおり同時 1 まで → 複数シナリオは 1 subagent へのバッチ委譲でカバー（batch 内は subagent 側で順次）。メインセッションは待たず静的解析／次設計を進める。
- **subagent へ渡す基準（明文化）**: 成立判定 3 点セット＝(1) 入力ログで方向列＋ボタンが受付時間内に順序どおり入ったこと、(2) 画面モーションで必殺技固有の動きが連続キャプチャで確認できること、(3) 固有効果（星削減・ゲージ充填・吹き飛び等）が表示領域差分で確認できること。3 点揃って有効・1 点欠けたら無効。表示領域＝v7 固定座標（正典: 「表示領域 crop 検証・修正・再判定」節＋v7 aura/boost 修正節。旧記録の 8 領域座標は v1 時点の物で現行ではない）。対照条件＝コマンド毎の逆向き方向列／ボタン変更＋無入力 baseline（E4 型）＋early/late window。判定対象は切り取り画像優先・全画面はモーション確認（3 点 (2)）のみ。座標は較正時固定・再利用。
- **subagent 返答（構造化必須）**: シナリオ／コマンド毎に {判定結果: 有効／無効／判定不能, 根拠: どの表示領域がどう変化したか, 確度: 高／中／低, 対象フレーム番号}。自由文長文禁止。
- **スポット確認**: 重要な判定（原因確定・100% 到達・成立判定の境界事例）はメインセッションで spot check し、subagent 判定を鵜呑みにしない。
- **記録規律**: 判定済み画像＋結果を対応付けて記録・同一画像の再判定禁止・基準変更時は影響する判定のみ再判定。

**判定済み記録（再判定しない・方法＝メインセッション直接）**:

| 対象画像 | 判定 | 結果 | 根拠 | 確度 |
|---|---|---|---|---|
| E3 f8150/f8250/f8350/f8450/f8550/f8650 | 有効 | S4 増（hit 対応・紫色充填 f8550→f8650）・P2 体力減少・P2 北斗七星 lit→dim | 全画面 visual＋crop v4（health_p2 orange 374→128・star_p2 changed 162 vs 対照 0） | 中〜高 |
| E4 f8150/f8550/f8650 | 有効（対照） | time-based 受動蓄積否定（攻撃なしで充填なし） | 全画面 visual＋crop v3 対照（stars/boost/aura ≈0） | 高 |
| E5 f8150/f8450/f8750/f9050/f9150/f9300/f9700 | 有効 | per-hit 充填 ≈3-5%/hit・10 hit で 100% 未達・R1 no-op（S5 確認不能） | 全画面 visual＋crop diff（9150→9300 boost 領域 static） | 高 |
| 領域検証（overlay/band/zoom/crop v2・v3） | 有効 | crop 座標ずれ発見→修正・再判定済 | overlay_full＋band_health/band_stars/band_bottom＋stars_zoom4x | 高 |

**表示領域（640x478・修正後座標は「表示領域 crop 検証・修正・再判定」節が正典・較正時固定）**: metric: changed_px＋color mask（boost 充填 magenta・health orange/yellow）＋star は icon 状態 visual。**既知の限界**: boost 充填は color mask 曖昧（全画面 visual ベース）・star_p1 の changed_px は背景 overlay ノイズで星 metric に使わない・health_p1 の orange count は texture shimmer で信頼外・**health／boost bar は flame／hatch アニメテクスチャで raw pixel count 信頼外（E9 判定注・zoom 目視reading を正とする）・seven lamp blue count はカメラスクロール影響で非決定的**。

**既知の実信号（E3/E4 検証済・2026-12-17）**: health_p2 orange 425→122（E3 f8150→f8650・バニシング hit 5 回で P2 体力減少＝display 領域差分で確認）／E4 対照（攻撃なし）は stars・boost・aura ほぼ 0 変動（noise baseline）。health_p1 orange 462→385 は意味未確定（shimmer か実減少か・較正時確認）。

## Step 3 初期静的解析の目星（2026-12-17・generated ソース・推測は推測と明記）

- **sub_002920A0（0x2920a0・dispatch 14.6%）**: 3-way 比較関数 — 引数 2 件の float@+0x4 主比較＋int@+0x0 副比較で -1/0/1 返却（part_014:55930-56039・lwc1/lw/c.eq.s/c.le.s/slt パターン）。**推測**: 順序付け／選択ユーティリティ（高 dispatch 頻度＝per-frame の並べ替え・優先選択用途）。意味は未確定。
- **アンカー定数参照**: 0x3088D0（ゲーム allocator 制御 block・AGENTS.md 既知 fact）は generated part_000:126908/127099 で参照（FAST_READ32・関数境界は未マップ＝次ターン）。scene enum 0x30bfc1・record manager 0x2fc4c0 は generated 内に絶対アドレス参照なし（scene＝host 側 runner 直読・record＝gp 相対アクセス gp-0x7BB0 ＝整合 fact）。
- **対応表**: `reference/semantic-state-mapping.md` を作成（Step 3 初期エントリ・推測明記）。Step 4（動的安全認）で確定へ昇格。
- **残り（次ターン）**: sub_00292D10／sub_00293D10 本体サンプル・0x3088D0 参照関数の境界マップ・他ホット PC。

### 実行順序とコスト

- Run A→B→C→D 直列（.104 runner 単一）≈ 4 run × ~8-10 min ≈ 35-45 min。
- dump ディスク: 32MB × dump frame 数/run（Run A 7 frame=224MB）× 4 run ≈ 900MB（run 前に scratch 容量確認）。
- 確認後: 入力スクリプトファイル生成（docs/ai/tmp/ pattern）→ `background_build.ps1 start` で run 投入 → dump diff＋capture 視覚判定 → シナリオごと妥当性記録 → Steps 3-4 へ。

### step2_E9 判定受領と spot 確認（2026-12-17）

- **判定バッチ受領**（`scratch/runs/step2_E9_judgment.txt`・subagent ses_d7d8600f7ffeqd9U1SbHXdgi6Z）: G1 ガード成立 **2/3**（cycle 1・3: guard pose＋fist 接触＋health step 減なし／cycle 2 判定不能＝P2 sprite 不在／spark particle なし＝pose ベース証拠・確度中）。G2 bar 100% @8500 **無効**（P1 boost ≈31%＝3 区分中 1／ただし fill は存在＝E6 は empty track・確度高）。G3 R1 消費 **有効（中）**（8700 まで drain ≈20%／残 ≈7% 込み総 drain は単発 20% 超＝過消費か decay か未解決）・activation effect **無効（高）**（dash／高速移動／aura flash 両 seat とも未観測）・seat2 診断 **判定不能**（seat2 非独立）。G4: (1) 入力順序 有効／高 ×3・(2) motion 判定不能／中 ×3・(3) 有効／中（c1・c3）・無効／中（c2）。
- **追加観察**: P2（防御側）boost が cycle ごとに ≈15% まで accrued → guard event が game 側 registered と整合（E6 は defender gauge empty）。f8500 で P2 ground down かつ health full（damage knockdown でない）＝原因未解決（推奨: 8430-8500 密 capture）。
- **方法論注（判定側）**: health／boost bar は flame／hatch アニメテクスチャ → raw pixel count（orange／warm column）は信頼外（アニメ噪声）。seven_p1/p2 blue count はカメラスクロール影響で非決定的。判定は 4x zoom 目視＋全画面ベース。→ E3/E5 の v6 再判定は count ベースだが orange 減少信号（425→119／57）は噪声桁を超え維持（判定済み画像再判定禁止＝再実行しない）。以後の判定は zoom 目視reading を正とする。
- **メイン spot 確認 3 点**: `step2_E9_zoom/contact_f8230.png`＝P2 guard pose（右掌顔前縦＋左前腕胸横）＋P1 fist 接触 ✓／`step2_E9_zoom4/boost_p1_f8500.png`＝magenta fill 3 区分中 1 ≈31%・100% でない ✓／`step2_E9_zoom/bottom_f8500.png`＝P2 地面 down（手地面・体横向き）✓（health 状態は同 crop 外＝health full 引用は判定側 zoom4 health crop 基準）。
- **S4/S5 状態**: vanish strike guard 経路（50%×2→100%）は依然未達: E6 guard 0/3・E9 guard 2/3 だが boost ≈31% @8500（per-block 蓄積量が源目安 50% を大幅下回）→ gauge charge rule（block 1 回あたり蓄積量）の仕様確認が必要。E9 設計分岐（guard 0/3 ならエスカレート）と同趣旨で **ユーザー判断へエスカレート**: 蓄積量の源目安（バニシング guard 50%）と実測（≈10-15%/block 候補）の差異を仕様確認するまで S4/S5 は確認不能。

### v7 aura/boost crop 修正と provenance 検証（ユーザー目視 第 7 ラウンド＋出所検証・2026-12-17）

- **ユーザー指摘**: (1) 変化後の切り抜きが固定場所に見えない・一部領域は変化なし風。(2) 2Pオーラの変化後が全然違う場所のように見える。
- **provenance 検証**（`docs/ai/tmp/step2_provenance.py`・scratch/runs/*/ 全 1123 capture × v6 REGIONS pixel exact match）: baseline（step2_cal_representative_v6）10/10 領域一致元＝`scratch/runs/step2_E3_seat1/capture_f8150.png`（E4_seat1/f8150・E5_seat1/f8150・seat2 同名は byte 同一 twin で同 10/10）。rich（step2_cal_representative_rich_v6）10/10＝`scratch/runs/step2_E5_seat1/capture_f9150.png`（seat2 twin）。両方 640x478・seat1（seat2 同一 render＝loopback）。→ **座標／フレーム／seat の取り違えなし**。baseline と rich は同一座標・同一解像度・同一 seat の全画面キャプチャからの切り抜き。
- **差異の原因（2Pオーラ）**: **取り違えではない**。v6 aura_p2 box (360,444,610,466) は左 ≈102px（x360-462）が world 背景込み。戦闘カメラはスクロール（timer 48→32・キャラ位置移動）するため box 内背景が baseline/rich で完全不同（baseline＝岩・rich＝雪）→「全然違う場所」に見える。aura_p1 も同様に右 ≈78px（x177-255）が world floor。HUD bar 本体は固定座標（4x grid zoom: baseline/rich  geometry 同一）。
- **変化なし領域**: round_p1/p2 は f8150→f9150 で変化なし＝**状態変化なし**（timer 48→32・同一ラウンドでラウンド遷移なし・pips は両 frame とも表示＝切り取り位置正しい）。ずれではない。他領域は全て変化あり。
- **追加発見・修正**: boost_p2 旧右端 624 は BOOST label＋endcap を**cut**（bar+label 右端 ≈637）。boost_p1 旧端 16/258 は左 diagonal（≈14）を cut しかつ右 ≈251 以東の world 込み。v7 で一并修正。
- **v7 座標**: boost_p1 (14,424,252,444)／boost_p2 (368,424,638,444)／aura_p1 (24,445,177,466)／aura_p2 (462,445,611,466)。health/seven/round は不変。縦: boost 424-444（track border 425-443）・aura 445-466（track top ≈446・label bottom ≈464）。測定: 4x grid zoom（`docs/ai/tmp/step2_aura_zoom.py`・`scratch/runs/step2_aura_zoom_v7/`・10px grid・50px label・baseline/rich × left/right）。
- **残存**: aura box 下端の label 反対側 world pixel（y459-466）は矩形固有（label は bar と L 字）で左右余分ではない。 further trim は label を cut する → 必要ならユーザー判断。
- **保存**: `scratch/runs/step2_cal_representative_v7/`（baseline・元 f8150）／`scratch/runs/step2_cal_representative_rich_v7/`（rich・元 f9150）。overlay_full.png＝枠付き全画面（baseline／rich 両方）。v7 aura/boost crops 再切り出し済。
- **端検証**: 枠付き全画面＋v7 crops で bar 左右端・label 完全包含確認（aura_p1 label 左 ≈25・cap 右 ≈176・aura_p2 track 左 ≈464・label 右 ≈610・boost_p2 label+cap ≈637）。
- **aura 再確認**（`docs/ai/tmp/step2_aura_recheck.py`・v7 tight box・cyan mask）: baseline f8150 aura_p1=1/3213・aura_p2=0/3129（empty）→ rich f9150 aura_p1=122/3213（3.8%）・aura_p2=66/3129（2.1%）（fill 有）→ E9 f8500 aura_p1=57（1.8%）・aura_p2=20（0.6%）（fill 有）。**定性結論不変**（baseline empty → rich filled）。fill は track 内・背景除去は fill pixel に影響なし → 過去の aura 観察の再判定不要（プロトコル: 基準変更の影響判定のみ再判定）。
- **provisional 維持**: ユーザー再目視確認通過まで確定扱いしない（**gate 通過済**: 昇格は次節に記録）。

### ユーザー目視通過・provisional 昇格・E9 再検証・CAL spot・E10 投入・Steps 3-4 補足（2026-12-17）

- **目視通過と昇格**: ユーザー目視判定「v6 クロップ画像は問題なし」（2026-12-17 ≈14:58 JST）→ provisional 判定を**確定へ昇格**: E4（time-based 受動蓄積否定）・E5（per-hit ≈3-5%/hit・10 hit で 100% 未達・R1 no-op）・E6（guard 0/3）・E3（S4 増＝hit 対応有効証拠）・CAL established 5 件。座標変更（v6→v7 aura/boost）は v7 節に記録済・aura 再確認で定性結論不変＝**再目視不要**。
- **E9 再検証（v6/v7 座標・確定化）**: health_p2（v6 box 367,44,562,60）montage 8100-9000: guard cycle 8230/8330/8430 は 8100 baseline と同一 full width → **step 減なし＝G1 主張確認**。boost_p1（v7 tight box）f8500 ≈1/3 区分 magenta → **G2 確認（100% でない・fill 有）**。追加観察: 8650 以降 P2 右端 ≈5% empty（post-cycle 異常・原因未解決・G1 主張に影響なし）。E9 判定**確定**: G1 2/3・G2 無効・G3 消費有効／activation 無効。
- **CAL spot 確認（判定不能 4 件・メイン直接）**: 入力順序 4 window とも有効（log: i3 DOWN→DOWN+LEFT→LEFT→TRIANGLE 8480-8505＋逆向き control 8560-8585／i6 SQUARE+CROSS 8960-8980＋単独 SQUARE control／i8 SQUARE+TRIANGLE 9280-9300＋単独 control／i9 R1 9440-9460＋R2 control）。visual: **i3 天破の構え 有効／中**（f8525 stance pose＝腕頭上後方＋f8605 charge glow；control frame の flame pose は未説明＝residual aura か buffer 許容＝sub-issue 記録）・**i6 ヘヴィーストライク 有効／高**（f8995 固有 hit flash＋control frame「2 Strikes」counter＝hit landed）・**i8 グレイブシュート 有効／高**（f9315 上げ蹴り＋launch 効果＋P2 airborne・GOD FIST BLOW バナー観察）・**i9 ブースト resolved**（gauge ≈55-60% @f9455 <100% → R1 無発動は期待どおり＝入力有効＋activation 正しく none；≥100% activation 確立は未確認＝S5  Carry-over）。→ CAL: established 8（5+3）・無効 1（北斗蛇雷咬）・resolved 1（i9）。
- **E10 投入（死兆星点灯手順）**: 入力 step2_E10_p1/p2.txt: 毎 cycle 再接近 RIGHT (T-70..T-15)＋vanish T..T+30・T=8200+140i（i=0..6・吹き飛ばし後距離詰め込み）＋P2 idle（START 4500-4540 のみ）。capture 25 frame（8100 baseline＋cycle 毎 T-10／T+15／T+45＋9120/9220/9320 星確認）。Target 9600・dump なし。投入: `background_build.ps1 start step2_E10_run`（pid 9560・log `scratch/step2_E10_run.log`・完了は通知駆動）。判定は完了後 subagent 委譲（hit 毎 lamp 数＋死兆星点灯＋health 記録＋密着確認・体力切れでラウンド終わらないこと記録）。
- **Steps 3-4 補足**: mapping 文档へ sub_00293D10（float→fixed-point packer・16 単位・clamp 0x3FFF・2 field pack・推測）／sub_00292D10（pack/store helper・trunc 除算 16・[gp-0x797C]=0x2FC6F4 書込・推測）記録。position 候補 float32 との cross-reference 未解決のまま。

### 2P boost crop 再確認・指標限定化・過去判定監査・E10 後処理（ユーザー指示 2026-12-17）

- **v7 目視通過**: ユーザー「v7 切り取り位置は問題なし」（≈15:02 JST）。ただし 2P boost「変化後に全然関係ないところを切り取っているように見える」指摘あり → 本節で再確認。
- **必須1（provenance 再確認）**: baseline/rich とも同一座標（v7 box・step2_crop_diff.py REGIONS 共通）・同一フレーム種別（battle capture）・同一 seat（seat1・seat2 byte 同一 twin）・元全画面一致済（provenance 節: f8150／f9150）。枠重ね: `scratch/runs/step2_cal_representative_v7/overlay_full.png`／`..._rich_v7/overlay_full.png` で box が両 frame とも bar 上に重なること確認。3x pair: `scratch/runs/step2_boost_reconfirm/boost_p2_pair_v7.png`。**取り違えではない**。
- **「全然関係ない」の見え原因**: **boost／aura track は半透明** → 空 track 越しに camera scroll した world 背景が透ける（baseline=灰色岩・rich=茶/橙）。同一固定 crop でも frame 間で背景 Texture が変わる。clean signal は **fill 色／充填幅**のみ。
- **必須2（指標限定）**: `step2_crop_diff.py` v8: FILL_REGIONS（track 内部のみ: boost_p1 (20,428,246,441)／boost_p2 (372,428,588,441)／aura_p1 (28,448,172,459)／aura_p2 (466,448,590,459)）＋ `fill` mode（interior changed＋purple/cyan mask）。**full-box changed_px は diagnostic 専用＝変化証拠にしない**。
- **必須3（誤認防止手順・正典）**: (a) 対照 run（E4 型無攻撃 window）比較、(b) バー内部指標（FILL_REGIONS の color mask／充填幅の 4x zoom 目視・lamp 点灯数目視）、(c) 目視 zoom 確認の三者組み合わせ。**track texture pixel を frame 間で比較しない**（半透明＋scroll で texture が world 依存）。background 込み changed_px を変化証拠にしない。
- **必須4（過去判定監査・再判定）**: background 込み changed を証拠に使った記録: E3 v4 再判定「seven_p2 changed 2962」・v3 期「star_p2 changed 162 vs 対照 0」→ seven 領域は transparent HUD gap 越し background 込み＋scroll で**汚染** → count を証拠から降格し **lamp 目視カウントで再判定**: montage（`step2_boost_reconfirm/seven_p2_lamp_montage.png`）f8150＝lit lamp 複数 → f9150＝**all out＋死兆星点灯** → 星削減・死兆星判定は**clean evidence で維持**。E4 対照「≈0」は interior fill metric で再検証: 8150vs8650 boost/aura interior purple/cyan Δ=0（changed 0-33＝hatch noise・diagnostic）→ **対照成立維持**。E5 boost_p1 purple 189→507（+318・fill metric clean）→ 維持。**覆った判定なし**。
- **観察（follow-up）**: (i) seven_p2 f9300 で lit lamp 1＋faint glow（f9150 all-out＋星の後）→ lamp 回復か star 消灯か round artifact か未解決。E10 判定で lamp 推移が取れるため着信時確認。(ii) boost_p2 purple mask 異常（visual magenta fill ありなのに 331→289）→ mask の phase/texture 見逃し。visual が正。boost が gate になる場合に限り mask 再校正。
- **E10 後処理**: 成果物実確認: seat1/seat2 各 25 capture・更新 15:00:43-15:01:03・413-478KB・entries=16 invalid=0・TRIANGLE+CIRCLE press ×7 → 完了実確認。ack 済（step2_E10_run）。判定 subagent 委譲済（background ses_d7d66ab42ffeA7bK1zx721yWHr・hit 毎 lamp/health/密着＋死兆星＋ラウンド非終了・構造化返答）。
- **E11 投入**: P1 軸同定（0x1E55E2C/34 の符号反転確認）: LEFT 8200-8350 → RIGHT 8360-8500・dump 8100/8350/8500・capture 同 3・Target 8800。投入: `background_build.ps1 start step2_E11_run`（pid 13336・log `scratch/step2_E11_run.log`・完了は通知駆動）。

### step2_E11 結果（旧候補反証・新 flip family・2026-12-17）

- **成果物実確認**: dump 3×33,554,432（15:05:05-14）・capture seat1 3（15:05:04-13）・ack 済。
- **画面確認**: P1 左→右へ移動（入力有効）／P2 画面移動は camera pan のみ（idle）。
- **反証**: 0x1E55E2C/34 は E7/E8/E11 全 walk static → デッド候補・降格。0x1E5445C/64 は P2 walk 反応維持だが E11 で P2 idle・8500 のみ jump（80→-21.43）→ 純粋 P2 x でない（caveat 付き降格）。
- **新候補**: flip family 0x01E51730/81C/908＋mirror（両 walk 反応・符号反転・baseline run 依存＝shared 変数推測）・0x01E514BC（P1 walk 専用 slot・推測）・0x01E53778（両 walk 反応・shared/camera 推測）。per-player 一意位置は未確定。
- **詳細**: mapping 文档 第4ラウンド節。次 probe: E12 案（単独 walk × 密 dump で ramp 形状抽出）。
- **E10 判定**: subagent 返答待ち（background ses_d7d66ab42ffeA7bK1zx721yWHr）。

### step2_E10 判定受領と spot 確認（死兆星点灯確認・2026-12-17）

- **判定受領**（`scratch/runs/step2_E10_judgment.txt`）: per cycle proximity=yes(hi)・hit=yes(hi)・health 逓減（100→85→…→12）※visual 推定。**lamp drop は capture window 外**（hit 後 ~30-115 frame で顕在化・7→6 ∈ (8245,8330] 等・c0-c6 の T-10/T+45 内は lamp 不変）→ 将来の per-hit lamp 確認は capture を hit 後 +60〜120 frame へ拡張すべき（設計知見）。
- **FINAL**: lamps_end=0・**star_lit=yes**（star zone (484,89)-(502,99)・9120 ignition starburst）・round_end=no（health >0・timer 継続・KO/banner なし・high conf）・whiffs=none・p1_boost 8100 ~0% → 9320 ~50%（7 hit ≈50% = per-hit ~7%・E5 の 3-5%/hit と乖離＝観察・gate ではない）。
- **メイン spot 確認**（montage `scratch/runs/step2_E10_spot/e10_spot_montage.png`）: f8190＝lit lamp ≈7 ✓／f9220・f9320＝track lamp 全消灯＋seven 領域内に lit star-diamond 1（死兆星点灯）✓。**E5 f9300 の「lit lamp 1」異常は死兆星オブジェクトそのものとして解決**（残存 lamp ではない）。health f9320: 判定側 ~12% 対本側 ~36%（yellow+blue 込みの visual 推定差）→ round_end=no は timer/無 KO により支持（health 推定の誤差は gate 外）。9120 の red face-cutin＋「DEADLY FIST BLOW」は round-end ではない（cutin 意味 undecidable・low-med）。
- **確定**: S6 系（死兆星点灯手順）＝**有効確定**: hit 1:1 lamp 削減（7 hit → 7→0）・全消灯後死兆星点灯・ラウンド非終了を同一 run で確認。
- **残**: per-player 一意位置アドレス（E12 案）・0x1fef000 write trace・S4/S5 gauge ≥100% 到達（ユーザー判断・仕様確認）。

### step2_E12 投入と候補条件評価（ユーザー指示 2026-12-17・実行中）

- **E12 設計**: 単独 walk × 密 dump。E12a＝P1 RIGHT walk 8200-8500（P2 idle）・E12b＝P2 LEFT walk 8200-8500（P1 idle）。dump 10 frame（8100/8160/8220/8280/8340/8400/8460/8520/8600/8700・walk 前後 static 確認込み）・capture 3・Target 9000。1 ジョブで直列実行（runner 単一遵守）。投入: `background_build.ps1 start step2_E12_run`（pid 13784・log `scratch/step2_E12_run.log`・完了は通知駆動）。
- **ramp 抽出**: `docs/ai/tmp/step2_E12_ramp.py`（changed page → float series → walk 中単調＋total delta >1.0＋pre/post static 分類・完了後実行）。per-player 一意候補＝own-walk で ramp ∧ 他 run で static のみ昇格。
- **候補条件評価（既存 dump から・mapping 文档に表記録）**: 0x1E55E2C/34 反証（walk static）・0x1E5445C/64 純粋 P2 x 反証（E11 idle jump）・flip family／0x01E53778 は per-player 反証（両 walk 反応＝shared／camera 推測）・0x01E514BC は候補止まり（P1 専用 walk slot 推測・密 dump 待ち）。**確定条件を満たさない候補は候補止まり・意味付けは推測明記を遵守**。
- **Steps 3-4 継続**: 条件評価表を mapping 文档へ記録（第4ラウンド節の後）。残: 0x1fef000 write trace・per-player 一意候補の E12 確定。

### Steps 3-4 継続: 0x3088D0 境界・0x1fef000 trace 手段確定（2026-12-17・ユーザー指示「判断待ちせず実施」）

- **0x3088D0 境界マップ完了**: 両参照は sub_0011F540（allocator 破棄）内・境界 part_000:126877-127175。
- **0x1fef000**: 静的 pointer slot 2 件（0x2C5060→0x1FFE000・0x2F8BE4→0x1FF0000・参照なし・dirty base と不一致）→ static 未決のまま。ただし **write-trace 手段確定**（KI-42: PS2X_RDRAM_WRITE_TRACE=1＋RANGE・stderr caller PC dump）→ trace run（RANGE=1fef000-1ff0000 近傍）を **E12 完了通知後に投入**（runner 単一遵守＝ジョブ依存でありユーザー判断待ちではない）。
- **E12**: run 実行中（pid 13784・完了通知駆動・ramp 解析は通知後）。

### step2_E12 結果と E13 trace 投入（per-player ramp 候補確定・2026-12-17）

- **成果物実確認**: E12a/E12b dump 各 10 bins（15:27:15-33／15:29:06-16）・capture 各 3・ack 済。job log に E12a の LAUNCH/DONE 行が欠落（background_build の -Command 連結時出力欠落か）→ E12a 完了は seat err log（ggpo timing 終端行）＋ dump/capture 更新日時＋入力ログ（RIGHT 8200-8500 press）で実確認。
- **ramp v2 + pair 分類**: walk サンプル毎変動 count フィルタ（step toggle 除外）＋ cross-run isolation。結果: **shared family 24 address（両 walk 符号反転＝camera／midpoint 推測）**・**P1 候補 0x01E76A78-B0**（E12a ramp＋E12b static・3 条件充足）・**P2 候補 0x01E76F08-F40**（E12b ramp＋E12a static・3 条件充足）。
- **条件 (b) 検証**: 両候補群とも pre-walk static → walk 中単調 ramp → walk 後 freeze（lazy-init caveat 記録）。意味（x 系）・units・6 slot 内訳は**推測明記のまま**。
- **E13 trace 投入**: 0x1fef000 write trace（PS2X_RDRAM_WRITE_TRACE=1＋RANGE=1fef000-1ff0000・stderr caller PC dump）。投入: `background_build.ps1 start step2_E13_trace_run`（pid 1232・log `scratch/step2_E13_trace_run.log`・完了は通知駆動）。
- **next**: jump run（y 分離・axis 確定）は E13 完了後に投入（runner 単一遵守）。

### step2_E13 write-trace 結果（失敗 exit 2 だがデータ取得・2026-12-17）

- **run**: exit 1（seat exit 2×2・wall 905s＝cap）→ 2 page で 181,291,447 traps の VEH overhead が timeout 停滞原因。dump は exit 前 flush 済 → **writer データ取得成功**（17 種・early-boot＋heavy per-frame・caller chain＋bytes）。
- **解釈**: rip/caller＝**host module offset**（guest segment 上限超過のため guest PC ではない）→ 書き込み元は host 側再コンパイルコード。マッピングに exe シンボル要: ps2EntryRunner.pdb（185MB）が exe と同一ビルド一致確認済。cdb/dumpbin 不在・VS MSVC サブパス未確認 → マッピングは次ステップ（pip pdbparse／VC dumpbin 探索）。
- **再 run 不要**: 既存 dump で writer 線揃う。再 run 必要時は target 縮小／1 page。
- **runner 状態**: E13 失敗後 free。jump run（y 分離）は次投入候補。

### E13 網羅不足・PDB マッピング block・E14 検証ミス疑い・E15 probe（2026-12-17）

- **網羅性確認（必須）**: writer line は **14 種**（rdram-trace 17 行 = enabled＋dump＋stopped＋writer 14）。count 合計 = **18,135** 対 total_traps = **181,291,447**（0.01%）。distinct = 549 対出力 14 行。dump ループは top-N truncation **なし**（全 entry 出力実装）→ 14 行のみなのは **timeout kill により dump flush が途中終端**（最終行が `bytes=892c` で途中切断）のため。**網羅不足**：535 entry 未出力・count 分布喪失。「writer 線は揃う」は扱わない。
- **再 run 根拠（記録・実施は後）**: 網羅不足 → 再 run 要否あり。range は既 1 page（0x1fef000-0x1ff0000）→ page 縮小は不可。options: (a) TimeoutMs 拡大（例 2,400,000）で run 完走→normal exit dump 完了、(b) target 縮小（例 6000）で normal exit。overhead は trap rate 依存で target 線形。runner 単一遵守で E15 probe 完了後。
- **PDB マッピング block（工具）**: dumpbin 14.29（VS2019）および **14.44（BuildTools・exe と同一ツールチェーン）** とも LNK4048 invalid format（10MB ps2_runtime.pdb も同症状 → toolchain 環境レベル）。pdbparse: full load KeyError 62195（TPI 型解決バグ）・fast_load は stream 空。cdb／llvm-pdbutil 不在・VS18 に MSVC ツールなし・Windows Kits cdb なし。**最小 install 候補（記録済・未 install）**: winget LLVM（llvm-pdbutil）／BuildTools cl で DIA SDK ダンパをコンパイル／pdbparse 版変更。マッピング未解決のまま。
- **E14 検証ミス疑い（確定・解釈保留）**: UP press は入力ログに登録（seat1/seat2 frame=8200 press names=UP mask=0xffef）だが montage 全 6 frame（8150-8450）で P1/P2 接地のまま → **UP は jump ボタンではない**。指示どおり結果を解釈せず検証ミス疑いとして記録・ユーザー判断へ（jump ボタン特定は E15 probe で empirically 実施中）。
- **E14 slot 観察（解釈せず記録のみ）**: P1 0x01E76A78-B0 は jump run で全 0（walk のみ反応）／P2 0x01E76F08-28 は jump window 中 1 度変化後新値 freeze（baseline 返回りなし＝y 候補 conditions 非該当）／0x01E5445C は両 run で 8320 に同一値 1057.61 へ変化（common event・未解釈）。
- **E15 probe 投入**: 未使用ボタン R2/L1/L2/SELECT を 8200/8260/8320/8380 に tap・capture 8150-8500・画面証拠ゲート（浮上/着地確認）で jump ボタンを empirical 特定。投入: `background_build.ps1 start step2_E15_probe_run`（pid 6028・完了は通知駆動）。
- **current-task.tsv 26 行 stale 更新済**（task_manager update・CAL 返答待ち／0x1E55E2C 現役記載を実状態へ）。

### E15 probe 結果と E14 サンプリング穴の再検証・E16 密 UP probe（2026-12-17）

- **E15**: 完了（exit 0・wall 95s）・capture 10 実確認・ack 済。montage（w1/w2）で **R2／L1／L2／SELECT 全 4 window で jump 不成立**（全 10 frame 接地）。
- **検索（外部出典）**: PS2 手册（segaretro 手册 PDF・OCR）「方向キーを下方向に押したあとジャンプする…ハイジャンプ」／「空中で↑」二段ジャンプ → **jump = ↑（UP）** 出典整合。boost = 特殊ボタン（R1 整合・既確定）。
- **E14 サンプリング穴の再検証**: E14a capture = 8150/8230/8260/8290/8350/8450 → **airborne window 8205-8245 に capture ゼロ**。jump 持続が ~20-25 frame（8202-8228 等）なら全 capture が着地後 → 「jump 不成立」結論は**サンプリング取りこぼし**の可能性（検証ミス疑いはボタンでなくサンプリング設計側へ移転）。
- **E16 密 UP probe 投入**: UP 8200-8215＋capture 8205-8245 step 5＋8260/8300（着地）・画面証拠ゲート（浮上/着地確認）。投入: `background_build.ps1 start step2_E16_probe_run`（pid 2564・完了は通知駆動）。
- **判定分岐**: E16 airborne → UP=jump 確定・E14 サンプリング穴確定 → 密 capture で E14 再実行（y 分離）／grounded のまま → jump は UP でない → 出典・他入力（stick click 等）再検討またはユーザー判断へ。

### E16 判定: UP=jump 確定・J1/J2 修正 jump run・DIA マッピング解決・E13 再 run 決定（2026-12-17・ユーザー指示「検証・解析は指示待ちせず」）

- **E16 完了実確認**: exit 0・wall 92s・log 末尾 DONE（seat1/seat2 code=0）・capture 11 件更新 16:10:30-32（456-472KB）・seat log 存在・入力登録 `[input:script] seat=1 frame=8200 press names=UP mask=0xffef`（script entries=3: DOWN 3000/START 4500/UP 8200-8215）。
- **画面証拠（1x crop・P1 領域 (30,200)-(260,460)・`step2_E16_spot/e16_p1_g1/g2.png`）**: f8205/f8210 接地 → **f8215 離陸 whites flash＋脚のみ** → f8220-8230  Standing 領域不在（=空中）→ f8235/f8240 空中（脚接地面離）→ f8245 着地 pose → **f8260 着地 whites flash** → f8300 接地。**UP=jump 確定**（takeoff ~8212／airborne 8215-8245／landing ~8260・持続 ~40-45 frame）。0.5x montage での「接地」読みは誤読（crop 単位で再検証して覆す）。
- **E14/E15 訂正**: E14「UP は jump でない」は **superseded**（capture 8230/8260 が着地前後で airborne window を外れ＋montage 誤読）。E15 の 4 ボタン（R2/L1/L2/SELECT）は非 jump のまま維持（capture が window を覆う）。jump ボタン = **UP**（出典整合も PS2 手册 ↑）。
- **J1 投入・完了（P1 単独 jump）**: script `step2_J1_p1.txt`（UP 8200-8215＋preamble）／`step2_J1_p2.txt`（idle）。dump/capture 16 frame（8190-8270 step 5）。完了 exit 0・wall 110s（16:18:54）・dump 16×33,554,432・capture 16。ack 対象は通知処理時。
- **J1 解析（`step2_J1_analyze.py`・`step2_J1_diff.py`）**:
  - **0x01E76 系（P1 6 slot・P2 6 slot）＋ shared flip family（0x01E51730/81C/908・0x00A88354/8D04・0x01E3EA38）は jump window 全 static（0 含む）** → 当該 family は**垂直移動に非反応**（walk のみ反応＝E12 ramp と整合・x/walk-phase 推測は維持）。anchor 0x01E5445C=80・0x01E55E2C=114.78 static。
  - **full rdram transient diff**（baseline 8190/8205 対 mid 8215-8245 対 post 8255-8270 復帰・float magnitude ≥1.0 filter）: 候補 1517・jump 連動意味候補:
    - **0x00308B84: 320→371.49（apex 8225）→320 放物線復帰＝y position 候補**（rise +51.5）
    - 0x00308B80: 0→188.7→0 hump（0x00308A6C の dip 188.7 と同 delta・連動）＝y velocity magnitude か camera 連動（**推測**）
    - 0x00308A6C: 744→555.3→744 dip／0x00308AC4・0x00308B8C: 984→889.65→984 dip（camera x 連動?**推測**）
    - 0x003170EC-F4／16C-FC／1F4-204／2C4-D4／394-A4／484-94／4FC-524: 62000↔63000・61000↔62000・56000↔61000・45400↔55980・44300↔21999 等の pair toggle＝per-player flag/timer pair（**推測**・J2 で per-player/camera 切り分け）
  - **y/x/velocity 切り分け状況**: 0x01E76 系＝非垂直確定。y 候補＝0x00308B84（per-player y か camera/global y かは **J2 で判定**: P2 jump で B84 が同 hump なら camera/global・P2 別 slot なら per-player）。
- **J2 投入・完了（P2 単独 jump）**: script `step2_J2_p1.txt`（preamble のみ・idle）／`step2_J2_p2.txt`（START＋UP 8200-8215）。完了 exit 0・wall 112s（16:23:43）・dump/capture 16。解析は本節後続（diff 実行結果は mapping 文档へ）。
- **DIA マッピング解決（代替経路・新規 install なし）**:
  - **テーブル経路は棄却**: `register_functions.cpp` の `g_ps2RecompiledFunctionTable[507089]` は `= {}` zero-init（.bss）＋ `GeneratedFunctionTableInitializer` が runtime 充填 → **exe ファイル内に host pointer を持たない** → file scan による guest→host RVA 逆引きは不可。
  - **DIA SDK cl ダンパ実施可**: BuildTools に DIA SDK 存在（include\dia2.h・lib\amd64\diaguids.lib・bin\amd64\msdia140.dll）。msdia140.lib 不在 → **LoadLibrary(msdia140.dll)＋DllGetClassObject＋IClassFactory::CreateInstance**（COM 登録不要）・`IDiaSession::findSymbolByRVA(rva, SymTagFunction)`。工具: `docs/ai/tmp/step2_pdb_dia.cpp`＋`step2_build_dia.cmd`＋msdia140.dll コピー（gitignored・vcvars64 cl でビルド）。
  - **結果（24 RVA）**: **rip 14 種すべてが再コンパイル guest 関数**: 0x24FED6/25000A/25017A→`sub_001037D8_0x1037d8`／0x33A045・33A176・33A2A7・33A3D8・33A509・33A669→`sub_0010CA08_0x10ca08`／0x33E163→`sub_0010CD18_0x10cd18`／0x3D0C1A・3D0EAB・3D0FFC・3D1185→`sub_001166B0_0x1166b0`。caller: 0x314ACA8→`ps2BlockDiag::Guard::Guard`／0x24F9B0→sub_001037D8／0x339D30→sub_0010CA08／0x31553BD→`PS2Runtime::dispatchGuestBranch`／0x318DCDA→`EeScheduler::checkpointDue`／**0x3506B30・35062F0・350621C・35072B8・3507AB0 は PDB function symbol なし（unattributed・stack scan の stale word の可能性）**。
  - **整合性**: writer＝再コンパイル guest 関数 → **guest コード（再コンパイル）が 0x1fef000-0x1ff0000（guest heap 上限近傍）へ書込**を確認。runtime 側 caller（dispatchGuestBranch/checkpointDue/Guard）は host runtime の guest range 書込（推測）。guest 関数 4 件の semantics 特定は Steps 3-4 残項目。
- **E13 再 run 決定（target 縮小 8400→2500・TimeoutMs 900s 維持）**:
  - **根拠**: E13 は 905s kill 時 frame 2895 到達 → 3.2fps・**62.6k traps/frame**（181,291,447/2895）。target 8400 完走には ≈2623s 必要（**測定域外への外挿**・trap rate 劣化で timeout kill 再発リスク）。target 2500 ≈782s < 900s cap（13% margin）かつ **kill 点 2895 以下の測定域内補間** → normal exit＋dump flush 完了の保証が強い。
  - **coverage**: writer family はすべて frame ≤2366 までに出現（boot 2-34・steady 2364・late ≈1610=100.78M/62.6k）→ 2500 で観測済み writer family 維持。dump 出力は当該 run の全 distinct（truncation なし実装）。
  - **range は既 1 page**（0x1fef000-0x1ff0000＝4KB）→ さらなる縮小不可。
  - **完了条件**: normal exit＋dump 行数＝distinct 数＋最終行切断なし。投入は J2 完了後（runner 単一遵守）。
- **J2 解析（cross-diff・`step2_J_cross.py`／`step2_J_intdiff.py`）**: hump 分類で **0x00308B80/B84 は J1・J2 両方で同 series** → per-player でない（camera/global y）。0x01E618DC/0x01E619BC も両 run hump → global jump 連動状態。J1-only／J2-only（float・整数 fixed-point いずれも）は per-frame scratch（0x0039Bxxx／0x003Exxx）と pointer/spike noise が支配 → **per-player y／velocity は候補外・未特定**（次の probe: 0x01E76 x 構造体隣接低閾値スキャン、または record manager／既知 anchor 経由構造体 walk）。y/x/velocity 切り分け: 0x01E76 系＝x 系・shared＝camera y＋global flag・per-player y＝未解決。詳細は mapping 文档 第6ラウンド節。
- **E13b 再 run 完了＋llvm-pdbutil 導入中止（ユーザー指示 2026-12-17）**: E13b（target 2500）完走 exit 0・wall 431s < cap・**dump 完了条件充足**（writer 行 244 = distinct 244・最終行切断なし）・ack 済。244 rip を DIA マッピング: **guest 215／runtime helper 22（Ps2FastWrite*・writeGuestBytes 等）／unattributed 7（0xC46Exxxx garbage）**。llvm-pdbutil は公式 tar.xz（23.1.3・sha256 一致検証済）をダウンロードしたも**展開失敗（xz filter 不在）＋DIA 解決済みのためユーザー指示で導入中止**・S:\AppS の 5 ファイルを `kilo-recycle-external -Approved` で整理（kilo-safe-remove は root 外拒否）。**pydia3 補足指示は実施不要として扱う**・今後の PDB 工具は必要時点のエージェント判断。詳細: mapping 文档 Step 3 補足5。
- **PDB 工具選定（pydia3 導入＋マッピングは DIA・ユーザー指示 2026-12-17）**: pydia3 第一候補の条件検証 = CPython 3.13 あり（既定 python 3.10.8 は要件外）＋ DIA runtime 充足（DataSource(path) 構築時 session open）→ `py -3.13 -m pip install pydia3` で **0.2.1 導入**（PyPI）。ただし pydia3 は RVA-targeted lookup 不在（全量列挙必須＝非効率・効率規則 2 記録済）→ **マッピング工具は DIA cl ダンパ継続**（targeted・E13/E13b 実施済・結果再利用）。llvm-pdbutil は導入中止＋展開 block のため不採用。マッピング結果（E13 14 rip→guest 4／E13b 244→guest 215/runtime 22/unattributed 7）と再 run 切り分け（要→E13b 完了済）はクローズ。詳細: mapping 文档 Step 3 補足6。
- **自律継続: top writer family＋per-player y block（2026-12-17・ユーザー指示「自律的に継続」）**: E13b writer 244 を count 降順 triage → top family = `Ps2FastWrite32/128/64`（host runtime fast store・10.4M/8.5M/4.5M）＋ `ps2_stubs::__ieee754_rem_pio2f` ＋ guest `sub_0026C4A0/00262750/00260FE0`（semantics 静的解析が次対象）。広域 transient スキャン（0x01E70000-0x01E80000・J1 vs J2）で **per-player jump 反応パラメータ block 発見**: P1 @ 0x01E76A18-A54／P2 @ 0x01E76EA8-EFC（stride-8 pair・dip float 係数＝screen-space y 候補・isolation 確認済・x block と別）。旧「per-player y 未特定」は hump-only filter の見落としが原因→更新。詳細: mapping 文档 Step 3 補足7。
- **自律継続第2段: field 級同定試行＋guest writer 静的解析（2026-12-17・ユーザー指示「検証ミス疑いなしなら指示待ちせず」）**: per-player y block の field 級同定は**既存データで undecidable**と確定（タイミング相関のみ確認: dip apex 8230 = sprite apex 8225-8230・8255 接地復帰。根拠: 振幅不一致 121-336 vs sprite 上昇 ~50-90px／per-player baseline 差 726 vs 651.8／block 内 field 振幅差＝pose 依存／カラーマスク分割は HUD・背景汚染で失敗）。J1-only 14／J2-only 22 非対称は未確認（仮説: segment 数差）。**Probe A（hip template NCC 比例同定・推奨）／Probe B（runtime 診断）設計を記録・実行は次継続**。guest writer: sub_00260FE0=**float4 コピー関数**特定（lwc1/swc1 $a0→$a2 off 0/4/8/0xC・part_012:34277-）、sub_00262750／sub_0026C4A0=store-site 級（同一 count 4 rip = 1 call あたり 4 store site）、0x1fef000 書込内容は caller 引数追跡残（top 3 が host runtime helper のため caller 字段＋DIA＋静的 call-site 読出で取得・install 不要）。docs 整合: mapping 未解決節を triage 済＋frame≤2500 留保へ更新・todo stale 3 項目は docs 内に存在せず（前ターン更新済・gate 行 437/557 に通過注記追加）。詳細: mapping 文档 Step 3 補足8。
- **camera 照合＋family 再評価（ユーザー補足指示 2026-12-17）**: camera/global y（0x00308B84/80）と per-player dip field の照合 = **比非定数（線形 camera 変換棄却）＋apex 位相同期（±1 sample）** → dip = **world y 本体候補（推測・camera 照合を根拠明記）**、screen-space px y 棄却、影／投影派生も振幅差＋isolation で棄却（推測）。shared/flip family 再評価 = **da=-db 完全非対称（全 22 address）→ relative offset（x1-x2 符号差）が最近似**、midpoint/sum/camera x/accumulator 棄却、00AAECC8 static → flip family 除外。camera x・zoom・target・velocity・clamp は既存データで識別不可 → 不足証拠＋最小 probe 設計（ステージ端 walk run・zoom は保留）記録。詳細: mapping 文档 Step 3 補足9。
- **横 camera 同定（主軸・ユーザー訂正 2026-12-17「横 camera 優先・縦副次」）**: 既存データのみ（E12a/b dump 10 frame＋capture 3 frame・`step2_E12x_series.py`／`step2_E12x_cam.py`・新規 run なし）。**camera x 変化の直接証拠 = idle sprite 画面 x ∓112 @f8350（mirror・ncc .64/.78）**。**0x00308A60 family = camera x 候補**（定速 +90/60f smooth follower＋clamp 640/0＝stage 端 clamp＋**Δidle = -0.52×ΔA60 照合: f8350 両 run＋E12a f8700（-164 vs 予測 -160）**→ screen px ≈ 0.5×world）。AC0/B88 = unclamped camera variant（clamp 後も継続・clamp 前 offset +322.25）／AB0 = 2×A60／A98 = A60+640／A88 = 定数 320（camera x ではない）。**MS family = ±2/16/32/48 saturate = capped offset 候補**（線形 relative offset 反証・separation ~260 増加が見えない）。**bg scroll ∓200..208 ≈ 1.8-2× idle → stage 周期性 NCC aliasing 疑い・3 frame 判定不可**（camera proxy は idle sprite 主・bg 副次）。mover sprite 関係未判定（ncc .49 marginal・push 交絡）。**E12b f8700 idle 側 asymmetry（-16 vs mirror +164）未説明**（push vs mislock）。追従条件: deadzone なし（60f granularity）／clamp ✓／midpoint 棄却（式の形・推測）／zoom 未判定 → **probe (a) 両者同方向 walk・(b) 非 clamp 片側接近／離反・(c) 両者 stage 端・(d) 密 capture＋非周期 bg・(e) push isolation 記録**。**縦副次降格**: B84 = 方向非依存 global 量（walk transient mirror run 同一＋jump hump 両 run 同一）→ camera y と global jump 連動候補併存・未確定／B80 = jump 連動のみ・dip 照合延期。**per-player x block = 操作側のみ live（per-seat actor scratch・world spawn 読めず）**。**補足9 の camera x 棄却（同符号前提誤り）と relative offset 解釈は superseded**（idle sprite 照合を根拠・形状単独で camera 確定せず）。詳細: mapping 文档 Step 3 補足10。
- **camera probe (a)/(e)/(d) 実施＋caller 引数追跡（2026-12-17・ユーザー指示「自律継続」）**: Pa（両者 RIGHT・wall 124s・dump 10＋capture 68 every 8f）／Pe（P1 walk into idle P2・wall 102s・dump 9＋capture 53）run 完了（exit 0・通知 2 件は保留から再送・処理済）。**(a)**: midpoint／P2-follower 棄却（Pa AC0 plateau 1179 = Pe 1179・P1x plateau ほぼ等）→ camera = mover follower（両者移動 rule 未確定・probe (f) 記録）；MS cap 32 は separation 変化に independent。**(e)**: **contact push 確認**（Pe idle 側 sprite +132 px after camera plateau ncc 1.0 = world push）→ E12b f8700 asymmetry は push として説明；push は P2x block に出ない（actor scratch 整合）。**(d)/bg**: stairs aliasing 仮説 withdraw（密 track 0.93-0.99）；multi-layer parallax（Pa: wallR 1.0／stairs 0.93／face 0.64）；E12a idle-vs-stairs 1.86 比 = plane scale 差（sprite k≈0.52 vs bg p≈0.93-1.0）。**caller 追跡**: store 形状 `mov [rdi+rsi]` = WRITE**(ADD32(GPR,off))；chain sub_00262750 ← sub_00261470 JAL×14（$a0=object・count [+0x38]／$a1=stride-8 array）← part_006 0x1CD034/044 fcr31 dual call（mode=1 vs update）；trace callers 字段 = host stack scan（guest caller 取れない）；**不足**: part_006 entry origins・runtime pointer 値・rip→guest pc・value semantics（閉じるには診断 run or 深い静的読出・timebox）。**縦**: Probe A 次継続 queued・ハイジャンプ probe は必要性時のみ保留（ユーザー指示）。詳細: mapping 文档 Step 3 補足11。
- **Probe A＋camera probe (f)＋caller chain 延伸（2026-12-17・ユーザー指示「自律継続」）**: **Probe A**（J1/J2 capture のみ・`step2_ProbeA_analyze.py`）: hip NCC 信頼外（J2 mislock sign flip +150→-150・J1 plateau +15 px vs dip U 不一致）→ **field 級同定 undecidable 確定**；dip U 形状 clean；velocity 未特定；**J1-only 14／J2-only 22 = block capacity 差（P1 15 slot／P2 21 slot）**；不足証拠 = px 規模 vertical anchor または Probe B；ハイジャンプは必要性具体化せず設計記録もしない。**camera (f)**（Pf run・P1 早期停止 8350 × P2 継続 8600・exit 0・wall 99s・`step2_Pf_analyze.py`）: **P1-dominant weighted two-player target（w≈0.06-0.12・spring/lag・推測）＋clamp threshold AC0 ~1010-1045**；Pf bg freeze = clamp onset（P1 優先でなく）→ pure P1/P2-follow・midpoint 棄却；**clamp 飽和対照: A60 plateau = 飽和・AC0 plateau 1179（Pa=Pe）= convergence（実質証拠）**；残 = weight/lag 正確形。**caller**: sub_001CD000 pass-through（$a0 object/$a1 array received）＋func_26DA60 $v0+0x78==1.0 mode call＋callers part_000 0x122FB0＋part_015 ×5＋value semantics = field copy；残 = per-caller origins/runtime pointer 値/rip→guest pc；**診断 run 設計記録済**（env `PS2X_TRACE_STORE_ADDR` 既定 OFF・trace のみ・rollback env OFF/revert）・今回は実施しない。詳細: mapping 文档 Step 3 補足12。
- **Px anchor probe＋camera velocity 訂正＋Probe B（env-only）＋timer 特定＋Step 4 準備表（2026-12-17・ユーザー指示「自律継続」）**: **Pv**（J1 入力・capture every 2f・41 frame・exit 0・wall 100s）: px anchor 3 経路とも失敗（skin centroid pose confound +93px・shadow mislock・dark silhouette 背景重叠 63%）→ dip fit max_resid 18-180 → **field 級同定 capture segmentation では undecidable 確定**。**Pd**（dense rdram 8f・19 dump・exit 0・wall 100s）: camera **velocity-driven 定速 scroll（+12/8f・stepped p1 block と独立・offset 非定数 83-145）** → 補足12 の weighted target は **position-fit artifact として superseded**・position 参照（mover vs midpoint）未確定・clamp = A60 640 一定。**Pb**（env-only・`PS2X_RDRAM_WRITE_TRACE`＋`RANGE=0x1e76a00-0x1e76b00`・コード変更なし・検証範囲内と判断し自律実施・exit 0・wall 102s）: y block write-site = **sub_0013AB40（4 store/frame）＋sub_0013AD40（8-bit）＋sub_0013B180（init）＋sub_0013A9E0＋sub_00200220＋runtime FastWrite16/32** → **rip→guest pc closure 達成**・field 級 offset 一致 = next step。**timer 特定: 0x0030B2BC = round countdown**（49→39 monotonic ~1/s・画面整合）→ 確定。**caller origins（timebox）**: 0x2A4864 state setter／0x2A9EDC mode call／0x122FB0 gated update → object pointer origins = pass-through（per-site 未解決・instance 級は mapping 深度に不要 → 診断 run 実施せず設計記録のまま）。**Step 4 準備表**（semantic 項目同定状態: timer/input/push/scene/clamp 確定・health/boost 領域確定数値候補・x/y/camera camera-y 候補・jump flag 候補）を mapping に記録。詳細: mapping 文档 Step 3 補足13＋Step 4 準備表。
- **todo 整合**: current-task.tsv 更新（task_manager 経由）。backlog は step2 系 stale 項目なし（再確認済）＋post-C1 probe「実行中」stale 1 件を完了済へ訂正（都度確認なし更新・ユーザー指示 2026-12-17）。mapping 未解決節を補足13 基準へ更新（per-player y = write-site family 特定済・field offset next・camera = velocity-driven・position 参照残・caller origins per-site 残）。shared/flip 符号判定の再検証項目は補足10 の superseded 訂正で実質決着済としてクローズ（todo・記録とも）。
- **field 級 y undecidable＋camera = directed motion accumulator＋health 候補識別（補足14/14b・2026-12-17・ユーザー指示「自律継続」）**: **Pv** 3 経路失敗（skin centroid pose confound・shadow mislock・dark silhouette 背景重叠）→ px anchor 経路 closure。**Pb**（env-only・`PS2X_RDRAM_WRITE_TRACE`＋`RANGE=0x1e76a00-0x1e76b00`・コード変更なし・exit 0・wall 102s）: y block write-site family 特定（sub_0013AB40 4 store/frame＋AD40 8-bit＋B180 init＋A9E0/00200220＋runtime FastWrite）→ rip→guest pc closure。**静的読出**: AB40/AD40 = 事前計算 int→float copy（base×2 quad・FPU_CVT_S_W 由来）で **stride-8 dip writer site ではない** → **field 級 y undecidable**（不足 (a) host rip↔guest pc mapping (b) base runtime 値 (c) stride-8 writer site）。**Pd dense（8f・19 dump）**: camera = **velocity-driven 定速 scroll（+12/8f）**・per-run rate single 1.5/f vs both 2.8/f≈2× → **midpoint 棄却・camera = directed motion accumulator（active mover 符号付き速度積分・clamp [0,640]）**・補足12 weighted target は position-fit artifact として superseded。**Ph dense（health probe・step2_B 入力踏襲・exit 0・wall 95s・dump 23（7080-7260 step 8）＋capture 5）**: hit window 7104-7168（int spike 3369+ vs baseline ~300-470）＋**fill 短縮視覚確認**（health_p1 f7100 fill 色 → f7160 empty 色）。**stable drop 識別（step2_health_disc3.py）**: **0x00AAED58 = P1 health 数値候補**（Run B 192→186 stable・Run A 不変・fill 整合）；0x00AAF1D8/0x00AAED6C 棄却；**Run A は同 region に stable drop 無し → P2 側未特定**；0x00308A60 family = 方向依存 accumulator として health 棄却（再確認）。**timer 0x0030B2BC 確定**（49→39 monotonic）。**Step 4 準備表**を mapping に新設（health 行 = P1 候補・P2 未特定・scale/fill 比未確認に更新）。詳細: mapping 文档 Step 3 補足14/14b＋Step 4 準備表。
- **fill 比相関＋P2 health 候補＋field 級 y 静的拡大（補足14c・2026-12-17・ユーザー指示「自律継続」）**: **fill 比相関**（`step2_fill_corr.py`・色校正 fill=赤優位/empty=(65,65,50)）: **scale 1:1 確定**（f7100 y=50 RLE = health_p1 F x79..270・health_p2 F x369..560 = **両方厳密 192px** = full health 192 unit・1px=1 unit）→ bar は rdram 値を追従（interior width=value+8px texture bleed）→ P1 bar 左 edge 後退／P2 右 edge 後退（mirror 対称）→ **recovery mechanic 発見**: P1 hit -11（192→181 @7160）→ **+1/8f regen→189 plateau（full-3）**・P2 も regen（Run A f7160 -7px→f7240 回復）→ **両 player とも full-3 へ regen = ゲーム機能・health は一方向減少でない**。**-10 vs -6 window 差解決**: Ph と Run B は同一決定論曲線（Ph f7200=186=Run B f7200・入力同一）→ 差は pure に window 端点＋regen（Ph 7104→7168: 192→182・Run B 7100→7200: 192→186）→ **実 hit damage=-11**・14b「damage 蓄積」解釈 superseded。**P2 health 候補 0x00AB0D78**（`step2_health_p2_scan.py`・bounded scan [0x00A80000,0x00AE0000]・filter int 50-500/drop 3-20/Run A 降下∧Run B 不変）: **唯一候補**（A:192→189・B:192 不変）→ P1 と同一 scale 192・P2 固有・hit 連動（Run A f7160 P2 bar -7px＋f7240 regen）→ 探索範囲根拠=P1 候補同 region 近傍（±32KB 丸め・flip family 含む）・**全域探索でない** → **damage 非対称（P1 -11 vs P2 -7/-3）= hit 判定/position gameplay 変数**（入力 mirror 同一 SQUARE 7100-7130）→ P2 候補=中 confidence（dense Run A trace 未実施・効率優先・secondary）。**field 級 y 静的拡大**（store offset 列挙）: AB40=$a1/$a2+24..36 quad・AD40=$s3/$s4+24..36 quad＋+16 int・A9E0=$a0+8..20・00200220=GPR2+0/28/36/124..・B180=init（+ FAST_WRITE32 static 0x30B2E0 timer 領域）→ **dip float irregular offset（+4/+12/+28/+36/+52/+60）は quad と +28/+36 のみ重複・irregular offset は static immediate 未カバー** → per-frame dip writer = **register-computed offset**（FastWrite helper rip 0x5286dd/0x5289fd 高頻度 or sub_00261470 $a1/$s0 stride-8 walker）→ **静的拡大でも undecidable**。不足証拠明記: (a) base register runtime 値 (b) FastWrite rip↔guest pc mapping (c) stride-8 writer offset。**Runtime GPR logging 診断は設計記録維持・実施せず**（ユーザー指示）。**camera clamp vs player 位置**: 既存データで position-level anchor 不在（player block scale 未知・stepped）→ undecidable・mapping 記録済・新規分析 skip（余力不要判断）。**整合チェック**: backlog（主線2 handoff 正確）／AGENTS（参照なし）／archive r005（0x00AAED58「北斗七星ゲージ・未確定」→ 実測 P1 health 確定・mapping supersede・archive 履歴維持）／approach-native-rethink-design.md（「Steps 3-4 進行中」正確・歴史的 run 参照 narrative・無変更）／current-task.tsv＋task Status（task_manager 更新）。詳細: mapping 文档 Step 3 補足14c＋Step 4 準備表。
- **world x scale 試行＋jump flag／aura-seven 照合＋P2 health time 差（補足14d・2026-12-17・ユーザー指示「自律継続」・既存データのみ・新規 run なし）**: **world x scale anchor 試行**（Pd dense・P1x 0x01E76A78 vs A60 0x00308A60・`step2_worldx_jumpflag.py`）: dP1x/dA60 ratio **非定数**（0/35538/114688/16384… 8f 毎激変）→ 定数 scale 不在・P1x は walk 前 0→walk 開始 populated（actor scratch・操作側のみ live）＋stepped/irregular（int +1139605504/+425984/+0…・float 解釈 ~457-877 も非定速）→ **補足10/13「p1 block は world x でなく量子化/anim 駆動量」再確認**・plateau は run 依存（Pe/E12a/Pf 不同＝fixed stage 端でない）→ **scale 候補は絞れない**。不足証拠具体化: (a) smooth world position runtime 読出、(b) P1x block field layout/型明確化（float vs int・mixed 構造）、(c) sprite vs P1x 相関（clean world x が先・plane scale k≈0.52 既知）。**jump flag**（J1/J2 dumps 8190-8270・0x00317000-0x00318000 scan）: J1 候補 100／J2 候補 92／common 52・**00317000-058 stride-8 array（12 address）は J1/J2 両方 toggle**（base 99-110→air -12→land +2）だが **clean binary jump flag 不在**（shift＋復帰のみ・0/1 state でなく・かつ 00317040-110 は walk/hit でも変化＝multi-purpose）→ **jump flag 候補・未確定**。不足証拠 = single-purpose binary flag address＋array semantics（pose/anim or jump physics・entity 構造 walk 要）＋runtime 確認。**aura/seven lamp**: **undecidable**（controlled lamp trigger＋rdram 照合不在・seven は binary で count semantics n/a・E10 死兆星点灯確認済だが trigger 照合なし）→ 不足証拠 = controlled lamp trigger run＋lamp 遷移中 dense rdram＋lamp 領域 address 候補。**P2 health time 差**（endpoint -3@7200 vs bar -7px@7160）: **regen model で説明可能** — damage -7 @~7155 → bar -7px@f7160（damage 直後・regen 前）→ regen +4（185→189）→ value -3@7200 → bar@f7240 -1px ≈ cap ±2px noise・**P1 recovery model（cap full-3=189）と整合**。ただし **P2 recovery rate/cap 詳細は不確定**（P1 +1/8f cap 189／P2 +4 in 45f≈+1/11f・bar 7240 ~191 示唆 → cap>189 または減速 regen 可能性・sparse Run A rdram 7100/7200 のみ）→ dense Run A trace が P2 recovery rate/cap を決着させるが **time 差自体は regen で説明済（dense trace 不要）**・記録（新規 run 未実施・効率優先・secondary）。**整合チェック（Task 1）**: mapping 未解決節 stale 解消 — 行「per-player y/velocity」の「残: Probe A 推奨／queued／next step」を superseded 明記（Probe A/B 実施済・J1-J2 非対称解決・field 級は 14c で undecidable）、「camera x」の「weight/lag 残」を superseded（補足13 artifact・補足14 accumulator）＋「unit 整合」を 14d 結果へ更新、Step 4 表 4 行（world x／jump flag／aura-seven／health）更新、未解決に world x scale＋jump flag/aura-seven 2 項目追加。backlog（主線2 handoff のみ・stale なし）／current-task.tsv＋task Status（task_manager 更新）。詳細: mapping 文档 Step 3 補足14d＋Step 4 準備表。
- **jump flag 静的 walk＋P1x FLOAT 明確化＋七星 lamp semantics／E10＋runtime 統合計測 run 設計（補足14e・2026-12-17・ユーザー指示「自律継続」・静的／既存データのみ・新規 run／コード変更なし）**: **jump flag 静的 walk**（0x00317000-058・`step2_p1x_lamp.py` 前段 grep）: 生成コードに**絶対参照なし**（grep ヒットは register 即時数 `-0x3170`／code PC `0x1e76a0` の誤検出のみ）→ **pointer アクセス領域・static absolute walk 不可**・writer/reader 静的特定不能；0x00317000-118 は **multi-purpose**（jump toggle＋walk/hit 変化＋jump 変化共有）→ **single-purpose binary flag 静的見つらず**・不足証拠 = runtime write-trace（range 0x00317000）＋entity walk＋runtime 確認。**P1x block FLOAT 明確化**（`step2_p1x_lamp.py`）: 前ターン int 読取（1.1B）は**誤読**（1139605504 int = 474.00 float bit pattern）→ block = **FLOAT 配列**（w0-w3 float・w4-w5 int（ptr 19278xxx＋count=1）・w6-w9 float・w10-w11 int・w12-w13 float）・**w0 = world x 候補（smooth 単調増・steady +60/8f=7.5/frame・walk 開始部 irregular）**・**補足10「993/199」= FLOAT w0 確定**（E12a P1x f8700 w0=993.00／E12b P2x f8700 w0=199.00／P1 idle E12b→block=0 = actor scratch 操作側のみ live）→ **smooth world position は既存 dump で取得可能（補足14d「smooth position 不可」解消・int 誤読が原因）**・w2/w6/w8/w12 も smooth 増（意味未明確）・ただし **scale（w0→screen/stage）未確定**（dA60/dw0 非定数 steady 0.2／初期 0.688-0.738・A60 clamp/transform 済み・cam_world 直接読出不能・plateau run 依存 walk 終端≠stage 端）・不足証拠 = cam_world＋fixed stage 端座標＋w0 以外 field layout＋w0→screen 同時検証。**七星 lamp／E10**（`step2_E10_judgment.txt` 読出）: E10 = **visual／captures のみ／rdram dump なし**・judgment より **七星 lamp = 7 段階カウンター**（被弾1回毎に減灯・rightmost→leftmost・hit+30-115f 遅 lag・全消灯で死兆星点灯（9120 ignition・9220/9320 steady lit star））確認 → **Step 4 表「seven binary（count n/a）」訂正（7 段階 counter）**・**rdram address 同定不可**（E10 dump 無→lamp 確認データと照合不能・Ph dense bounded scan health UI 近傍 0x00AA0000-AE0000（small int drop-by-1 7160→7256＋exact 7→6 signature）= **候補 0**）→ 不足証拠 = rdram dump 付き E10 型 run＋controlled trigger run（N hits→N 減灯・不実施）＋lamp counter は visual-only 可能性。**runtime 統合計測 run 設計（Task 4・1 つに集約記録・実施せず・コード変更もせず）**: **1 run で取れるもの** = field 級 y（GPR logging）・world x smooth position（entity x＋cam_world）・jump flag runtime 確認・camera clamp 位置照合（cam_world）・P2 health dense trace（dense rdram dump）・七星 lamp（multi-hit scenario＋lamp 領域 write trace）；**別 run 要** = write trace range 分割（y block 0x1e76a00／jump flag 0x00317000／lamp 領域は別 range→range 拡張 env または trace run 分割・GPR/entity-x logging は write-trace と別系統）；**項目別 env ゲート（既定 OFF）／決定論影響（trace/dump のみ・state 不変→決定論的）／切り戻し（env OFF／code revert）／完了条件**を表で記録（mapping 補足14e）；scenario = jump＋walk＋hit＋attack＋multi-hit（lamp trigger）逐次。**整合チェック（Task 5）**: mapping 未解決節 world x／jump flag bullet 14e へ更新・Step 4 表 3 行更新（world x 型明確化／jump flag pointer アクセス／七星 7 段階カウンター訂正）・backlog（主線2 handoff のみ stale なし）／AGENTS（参照なし）／current-task.tsv＋task Status（task_manager 更新）。詳細: mapping 文档 Step 3 補足14e＋Step 4 準備表。

- **runtime 統合計測 run 実施試行（補足14g・2026-12-17・ユーザー承認済実施・y-watch 実装＋検証／battle phase stall）**: **y-watch 実装**: `PS2X_TRACE_GPR`（`ps2xRuntime/include/ps2_runtime.h` の `ps2TraceGuestWrite` inline store パフ hook・cached-bool gate・env 既定 OFF＝ゼロコスト／既定挙動不変・cap 32768 行・observation only・切り戻し＝env unset＋単一ファイル 33 行 revert）— P1 [0x01E76A00,0x01E76AC0)／P2 [0x01E76E80,0x01E76F50) tight 2 range watch・`(addr,value,size,op,pc,ra,sp)` → `[trace:gpr]`・VEH-based write-trace（`ps2_rdram_write_trace.cpp`・page/rip 集約のみ）と別系統→jump-flag write-trace（range 0x00317000）と競合しない。14c/14f「設計記録維持・実施せず」だった runtime GPR logging 診断の実装。**検証**: Run1（write-trace ON・tag `sstate_intg_1`）seat1 **458 行**／Run2（write-trace OFF・tag `sstate_intg_1r2`）seat1 **197**＋seat2 **197**＝**394 行** capture 成功（Run2 rc=4 ゼロ＝clean forward・seat2=P2 視点 lockstep 一致）。**writer family runtime 確認＝14c 静的と一致**: sub_0013AB40（最頻出・pc=0x13abd8/fc/ac20/ac44・ra=0x13ab8c・n=86-87）／sub_0013AD40（pc=0x13ae40/64/88/ac）／sub_0013A9E0（pc=0x13a9e8）／sub_0013B180（pc=0x13b1fc/08）＋ minor（0x131c68/0x135f4c/0x13ad94/e0c/e14/e1c）。**P2 block pre-battle 構造**＝0x1e76ea8-efc [4 float][0][1][0][half-float]（stride 0x18・4-float group=x-scale 値 679-985・sub_0013AD40 write）。**stall blocker**: 両 run **frame 5505／scene enum=2／inBattle=0（battle 未開始）で決定論 stalled**（scene enum 0→1(4627)→2(5505)・inBattle 全程 0）→ out.log（vsyncs 5120）19:35:16 以降進行停止（~6分 hard stall）→ 900s timeout exit 2（Run1）／manual kill（Run2・wall_s=358・runner 0 remaining 確認・dumps 5200/5400=32MB each@19:35:14-15 pre-battle）。**write-trace／y-watch 起因でない**（Run2 write-trace OFF で同一 stall・rc=4 ゼロは rollback storm 排除）。**battle phase 項目すべて判定不能**（field 級 y dip／P2 health／七星 lamp／world x scale／camera clamp — いずれも inBattle=1 必須）。**候補原因（14h 検証ミス確定で優先順位訂正）**: **(0) 最有力〔検証ミス確定〕: シナリオの battle entry preamble 欠落＋entry 前入力** — 実証済み entry 手順（task file 行163: `3000:3075@DOWN|4500:4540@START`・entry ~5505・B0=5600）から 14g シナリオは `3000:3075@DOWN` preamble 脱落＋RIGHT@5200 を **entry（~5505）前**配置 → stall が entry frame 5505/inBattle=0 で発生と整合（Run A は同 preamble＋RIGHT@6500=entry 後で完走 exit 0・entry ~5505 実測）。**(a) ninja dev exe 挙動**（Run A release_ltcg 完走・release-exe gate は dev exe 差警告）— **14g シナリオ非実証のため未検証**（preamble 欠落と交絡）、(b) シナリオ walk タイミング（5200 entry 前＝(0) 統合）、(c) 既存 GGPO pacing 脆弱性（通常後段 13000-15700・intermittent・今回 5505 決定論的なので低端圧）。**→ (0) 直した再 run（14h・実証済み部品合成）で切り分け中**: entry 到達（inBattle=1）なら (0) 確定・未到達なら (a)/(c)。推測は推測と明記（(0) 因果仮説は再 run 実測で確定）。**cam_world 保留**（camera 構造体 world position field 住所未同定・RE 障壁・A60 は clamp/transform 済みで raw でない・代替経路 sprite 直接測定＋w0/A60 照合も stall で阻止）。**jump-flag writer 分割保留**（write-trace range 0x00317000 は y-watch と別系統だが dedicated 低トラフィック run 要・理由明記）。**Next（14h 訂正）**: 検証ミス確定（preamble 欠落＋entry 前入力が最有力）→ **再 run（14h・実証済み部品合成・y-watch 14g 実装そのまま・新規コード変更なし）投入済**（tag `sstate_14h_1`・pid 11004・通知駆動）: P1 `3000:3075@DOWN|4500:4540@START|6500:6650@RIGHT|7100:7130@SQUARE|7300:7355@RIGHT|7370:7400@TRIANGLE+CIRCLE|7500:7555@RIGHT|7570:7600@TRIANGLE+CIRCLE|8200:8215@UP`／P2 `4500:4540@START`・battle entry 独立証拠（inBattle=1／HUD capture）必須・entry しなければ停止して原因記録（release rebuild 等重い route は実施せず）。結果は項目ごと根拠分離で完了後記録。詳細: mapping 補足14g/14h。

### 14i 分析: 構成差分／14h 凍結 timeline／onset 共通性／次 route 判断材料（2026-12-17・ユーザー自律継続指示・既存ログ／既存記録のみ・新規 run／release rebuild／コード変更なし）

- **項目1（構成差分）**: battle 機能的到達の全 run（Run A・Pa／Pf／Ph・E12 等・step2 base wrapper）は **release_ltcg ツリー exe 57,099,776B @11:57:59**（manifest 165b34faaac7f011・slug probe_stepdeep_build・flagcheck PASS・launcher default ExePath・-DevExe 無し・gate 通過）。**ninja dev exe で battle 機能的到達した実績は既存記録に存在しない** — ninja dev exe（56,099,840B @19:13:03・sidecar manifest 無し）は 14g／14h の 3 run のみで使用し全滅（inBattle フラグは evidence にしない: 14h は inBattle=1 だが機能凍結）。E13／E13b = entry 前 run（battle 証拠なし）。
- **項目2（14h timeline）**: 凍結 onset = **5505-5600**（actor store 停止 ~5600・title 画面 6000・seat1 peer divergence 5524・ping 固定 63982 converge せず／seat2 初期健康 ping 46-59 だが 5524 peer_frame rewind＋behind 負 drift）。capture 時系列 = 黒→title→SEGA presented→199X→黒→爆発（entry 後に boot／attract 系統が混在・機構 undetermined）。**候補 (c)（vanish／jump 追加 action）は timeline で反証**（onset の後に配置）・**dump I/O も反証**（divergence 5524 < 初回 dump 6500）。
- **項目3（onset 共通性）**: 14g／14h onset 同一 window（5505-5524）→ preamble 修正は **desync 本体を解消せず manifest（現れ方）を変えただけ**（hard stall → 完走 desync run）→ **preamble は判別因子ではなく 14g 候補 (0) 降格**。成功／失敗を clean に分離する因子の唯一 = exe／build（y-watch vs flag は交絡・y-watch 無しの ninja dev run 既存なし）。
- **項目4（route 材料）**: (a) release exe × 14h シナリオ（rebuild 不要・y-watch データ取得不可・~6-8 分）／(b) ninja dev exe × Run A 正確 minimal scenario（~2-4 分・pass 時 y-watch battle store 同一 run 取得）／(c) GGPO desync 調査（open-ended）。**推奨 = (b)**（最安の決定的切り分け＋rebuild 無しで y-watch data 取れる唯一の route・得るもの／失うもの・推奨が変わる条件は mapping 補足14i）・**実施はユーザー判断待ち**。
- 詳細: mapping 文档 補足14i（構成差分表・timeline・onset 共通性・route 材料＋推奨）。14g／14h 節は訂正・追記済。

### 14j route (a) 比較 run: release exe × 14h 同一シナリオ → battle 到達（2026-12-17・ユーザー判断・既存 release_ltcg exe・rebuild 無し・指示どおり停止）

- **run 前検証**: release exe 57,099,776B @11:57:59・sha256 = manifest 165b34faaac7f011 一致・flagcheck PASS・gate RELEASE_OK・**y-watch 無し**（バイナリスキャン absent・ninja dev HITS 対照・build は y-watch commit 73247dc より前）・runner free・asset／シナリオファイル未変更。
- **構成**: 14h 同一（シナリオ step2_14h_p1/p2・asset・StateLoadAt 4400・target 8500・dump 46・capture 22）＋差分 2 のみ: exe = release_ltcg／`PS2X_TRACE_GPR` 未設定（y-watch 無しのため no-op・唯一 env 差）。tag `sstate_14j_1`・pid 17868・wall 122s・両 seat exit 0。
- **確定（battle 到達・独立証拠）**: HUD capture（f6200 intro・f7100 ステージ戦闘・f8215 jump window airborne）＋**P2 health 192→183→189→155 変動**＋**camera A60 320→533.75→543.5→545.64→569.82→640（clamp）**＋peer converge（ping 16-74ms・rc=4 ゼロ）＋loop end inBattle=1。
- **確定（分岐結論）**: 同一シナリオが release exe で健康 → **14g/14h 失敗 = dev exe 側（ninja dev exe 嫌疑）**・シナリオ／session 構成／desync 側免罪・14h capture 異常も release では再現せず。
- **候補（残る・交絡）**: y-watch vs ninja dev build flag 分離不可（y-watch 無し ninja dev run と y-watch 入り release run が両方とも既存なし）。**route (b) と y-watch 入り release rebuild はユーザー判断待ち**（release で battle 到達も rebuild は実施せず停止＝指示）。
- **判定不能／不足証拠**: field 級 y dip 同定は依然 undecidable・**不足証拠 = y-watch battle-phase store**（経路 (i) route (b) pass／(ii) y-watch 入り release rebuild のみ）。
- **観察（判定ではない）**: dump 境界 u32 過渡値（P2 @7120/@7500・P1 @8260）= mid-write artifact・解釈せず。**利用可能データ（未解析）**: 14j dump に clean world-x（w0）時系列＋health／camera 変動あり → world x scale 検証等 future step で利用可。
- 詳細: mapping 補足14j（run 構成・証拠表・分岐結論・交絡・停止条件）。

### 14k 14j dump 解析／y-watch 静的監査／route (b) 十分性と (ii) 比較（2026-12-17・ユーザー自律継続指示・既存 dump／記録／ソース読取のみ・新規 run／rebuild／コード変更なし）

- **項目1（14j dump 解析）**: 確定 = clean w0 時系列（P1 0→753→758→868.32→1026.77・walk window 毎単調＋plateau）・A60 clamp 640 飽和（7370-8260 一定）・P2 health dense（192→183→189→155）・jump dip block transient（8240 変化／8260 復帰／P2 static）。判定不能 = k≈0.52（dA60/dw0 区間比非定数 0.28／0.64／0.0・Pd steady 1.0 再現せず・sprite screen-px 不足で dump 検証不能）・airborne 毎 frame dip（dump 8240 の 1 点のみ）・dip→field offset の writer provenance（dump は値のみ）・jump と walk の dip 切り分け（同一 block が両方で変化）。mid-write 類（P2 health 7482-7500 減少列・P1 @8260 u32 過渡・w0 7500→8190 増加・P2 w0 7450 live）は解釈せず記録。
- **項目2（y-watch 静的監査）**: ON 時 store 毎 = cached-bool＋range 比較 2 のみ・I/O（cerr＋endl 同期 flush）は range hit のみ（cap 32768）・store 毎 lock／alloc／整形なし → **14h の 64s ping／5505 onset を生む code 機構なし**（但し control run 無く empirical 分離不可・14g r2 で y-watch 非 stall 因子）。hit-rate 依存 I/O（battle ~1.4k 行/s 推測）のみ無視大経路・**負荷低減 env は OFF 以外なし**（range ハードコード）。build flag 差 = dev（/O2 /Ob2 /DNDEBUG・LTCG 無し・SSE2 既定・fp 既定 precise・unity OFF）vs release（/GL /LTCG・/arch:AVX2・/fp:fast・unity ON）→ 挙動差候補は未検証（推測）・y-watch と交絡。
- **項目3（route (b) 十分性）**: Run A 正確 minimal は **UP／jump 無し → airborne window 無し → field 級 y 同定に不足**。最小追加設計（実施しない）= UP 8200-8215＋jump window dump（8190-8260）＋jump window capture＋SQUARE/walk 維持＋target 8500・~2-4 分・判定基準 = HUD capture＋health/camera 変動＋peer converge＋y-watch dip store（addr＋value＋pc／ra）。**(b) vs (ii) 比較後 推奨 = (ii) y-watch 入り release rebuild**（14j 報告の (b) 先から変更・理由: Run A minimal は jump 不足／dev 0/3 battle 到達／14j が release baseline 健全実証 → (ii) が最も clean な single-variable 実験・heavy 20-40 分＋Strata 判断要）・次点 (b) cheap probe。**実施はユーザー判断待ち**。
- 詳細: mapping 補足14k（dump 解析表・監査・比較表＋推奨）。

### 14l route (b) run: ninja dev × Run A＋UP minimal → FAIL（battle 機能的未達・dev 3/3 scenario 非依存失敗確定）（2026-12-17・ユーザー判断 route (b)・rebuild／コード変更なし・指示どおり停止）

- **run**: tag sstate_14l_1・ninja dev（y-watch）＋-DevExe・TRACE_GPR=1・Run A minimal＋14k 最小追加（UP 8200-8215＋jump window dump/capture＋target 8500）・pid 18916・wall 336s・両 seat exit 0・inBattle=1 フラグ（unreliable）。
- **FAIL 独立証拠（4 系統）**: title capture（f6200／f8215・f5600 純黒・jump window capture = title 級サイズ）／y-watch 全 154 行 pre-battle・battle window store ゼロ（14h と同一行数）／dump 14 件全件 health 192／camera 320.00／**w0 0.00 一定**（world-x simulation 皆無）／seat2 divergence **5524**（14h seat1 と同一 onset・seat 側変動）＋rc=4 ゼロ（判別因子でないと確定）。
- **dev 側確定強化**: dev exe は 3 シナリオで失敗（14g stall／14h freeze／14l freeze）= scenario 非依存・release は 14j 健全＋battle → シナリオ側免罪は dev 側にも拡張。
- **判定不能／不足証拠**: field 級 y（y-watch battle store 欠・dev route 死・残る経路 (ii) のみ）／P2 health・七星 lamp・world x scale・camera clamp 判定不能（機能的 battle 無し）。
- **指示どおり停止**: (ii) y-watch 入り release rebuild へ進まず報告・実施はユーザー判断待ち。**推奨 = (ii)**（release 実証済・dev route 死・single-variable 実験・heavy 20-40 分＋Strata 判断要）／次点 = dev session 不安定 root cause 調査（機構候補 = dev build flag・推測）。
- 詳細: mapping 補足14l。

### 14m (ii) 実施準備の確定＋onset 5524 共通性＋判断選択肢の更新（2026-12-17・ユーザー自律継続指示・既存データ／静的確認のみ・新規 run／rebuild／コード変更なし・(ii) は判断待ちのまま）

- **(ii) 準備確定**: y-watch = vendor HEAD 73247dc 既入（release rebuild で自動同梱・新規パッチ不要）・vendor clean gate 通過見込み（status empty）・OFF 無変化確認 = code review 主＋checksum A/B 副次・切り戻し = env unset＋単一ファイル revert・dedicated BuildDir `PS2Recomp_unified_release_ltcg_ywatch`（判定 exe 非上書き・natfix/stall_verify 先行例）・所要 45-60min（Parallel=4・既往 45m8s/56min/1h2m18s）・RAM 実測なし＝見積り・Strata 非停止条件 (a) 延期 (b) 競合明示許可 (c) Parallel=1・wrapper 流用差分 = exe path＋-DevExe 削除のみ・判定基準＝HUD capture＋health/camera 変動＋peer converge＋y-watch battle store・fail 切り分け = onset 対照＋trace 行数＋KI-46 負荷分岐。
- **KI-46 hazard 記録**: per-frame cerr 書き込みは drop 誘発実績あり（0.3 frame/s・バッファ化で解消・原則「per-frame cerr 禁止」）→ y-watch per-hit cerr は battle rate で hazard 級・(ii) fail 解釈に必須（14h/14l は未顕在化＝限界）。
- **onset 5524 解析**: **frame 固定（session start 5505 比 +19・divergence mode）＝入力由来は反証**（onset に入力活発なし・14g stall は入力 window 5200-5350 と不一致・release が同一 gap で converge）。stall mode onset は +0..+8（mode 内固定）。build flag 候補 = perf 差（実測 3x）／LTCG・unity／fp:fast vs precise／AVX2 vs SSE2（交絡あり・root cause 断定せず・推測明記）。
- **判断選択肢更新**: 推奨 = (ii)（dev route 死＋準備確定）／次点 = その他（既存データ前進・Strata 延期時）／dev 調査 = 最下位。推奨変更条件 = Strata 不充足で前進 wanted→その他; dev 安定優先→調査; KI-46 risk 受容またはバッファ化承認→(ii) 今すぐ可。
- 詳細: mapping 補足14m。

### 14n dev minimal y-watch OFF 切り分け run: PASS（battle 到達）→ 差分因子 = y-watch ON（単一対比較）（2026-12-17・ユーザー判断・rebuild／コード変更なし・(ii) へ進まず停止）

- **run**: tag sstate_14n_1・ninja dev＋-DevExe・14l と同一構成（シナリオ step2_14l_p1/p2・asset・target 8500・dump 14／capture 11）・**変更点 = PS2X_TRACE_GPR 未設定のみ**（wrapper guard＋両 seat [trace:gpr] ゼロ行で OFF 実証）・pid 3176・wall 107s・両 seat exit 0。
- **PASS 独立証拠**: HUD capture（f6200 intro timer 77／f8215 airborne jump）＋camera 320→533.75→543.5→569.82＋w0 0→753→758＋P2 health 192→189＋peer 両 seat 健康（5524 divergence 無し）＋rc=4 = 1。
- **判定**: 確定 = 14n battle 到達＋OFF 実証／対比較（14l ON FAIL vs 14n OFF PASS・同一シナリオ）→ **差分因子 = y-watch ON**（n=1 per arm）。候補（主）= y-watch 計装側（機構候補 KI-46 級 = 推測・未検証）／候補（副）= dev flakiness（排除できず）。判定不能 = 機構・release＋ON・dev＋OFF 反復。不足証拠 = rate 切り分け run／release＋ON／dev＋ON 反復。
- **示唆と停止**: dev run は y-watch OFF 必須 → data 矛盾／y-watch ON は KI-46 級 risk（(ii) も同）→ バッファ化修正 = 候補コード変更（ユーザー判断・不適用）。**(ii) へ進まず停止**・実施はユーザー判断待ち。単一 run 過大一般化しない。
- 詳細: mapping 補足14n。

### 14o バッファ化 y-watch 実装＋dev 再測定 build（進行中・2026-12-17・ユーザー判断（バッファ化再測定）・vendor local commit＋runner_sources 同期）

- **実装**: `ps2TraceGuestWrite` の range hit を per-hit cerr+endl → 固定バッファ append へ（KI-46 pattern）: `TraceGprBuffer`（kCap=262144 ≈11.5MiB BSS・kValve=256 kill-safety valve bulk flush・exit destructor flush・`[trace:gpr:summary] cap=/total_stored=/dropped=/overflow=` 行・溢れ時 drop＋dropped 計上）。ログ行形式は v1 と同一・env 既定 OFF 不変（cached-bool gate）。frame は hook 内取得不可（global frame counter 不在＝不足証拠）。vendor commit 772fa3b（バッファ化）→ **C2246 修正 d4174b3**: MSVC は function-local クラスの静的データメンバ不可 → struct を namespace スコープへ移動（instance は function-local static のまま・単一インスタンス維持）。
- **OFF 既定不変の理由**: OFF 時は append 皆無 → count=0／dropped=0 → `flush(true)` が early return（summary 行なし）・store オーバーヘッドゼロ・挙動変化ゼロ（code review 確認済・checksum A/B 副次は未実施）。
- **build saga（dedicated BuildDir `scratch/build/PS2Recomp_unified_dev_noltcg_ninja_bufywatch`・既存 exe 非上書き）**: 失敗1 = background job の PATH に ninja/compiler 無し（configure fail）→ ツールチェーン絶対パス明示（作業中 cache と同一: ninja 8.3 path・cl/link 14.44.35207）。失敗2 = try-compile link の rc.exe/mt.exe 欠如（configure fail）→ configure を vcvars64 経由（cmd /c）＋guard を CMakeCache.txt → build.ninja（成功時のみ生成）へ変更。失敗3 = C2246（上記）→ struct namespace スコープ化＋単一 TU 検証（`game_overrides.cpp.obj` 再ビルド 22:04:51・598,005B）。**4 度目投入 pid 18420 進行中**（log `scratch/sstate_14o_build.log`・build.ninja 生成済みのため増分 build のみ）・保険 wakeup 22:49 JST。失敗 1/2 の部分 cache はゴミ箱退避済（kilo-safe-remove/rmdir）。
- **14o run は未実施**（build 完了後: wrapper `step2_14o_run.ps1`（14n 流用・exe path を dedicated dir へ・TRACE_GPR=1・tag sstate_14o_1）→ 投入）。
- 切り戻し: env unset＋vendor 単一ファイル（ps2_runtime.h）revert。

### 14p ユーザー指示（2026-12-17 22:05 JST）: dev 再測定完了後の .114 バッファ化 y-watch 入り release rebuild＋release 測定（指示済・14o 完了後に実施）

- **指示内容**: dev 再測定（14o）完了後、続けて .114 でバッファ化 y-watch 入り release_ltcg 構成を rebuild。pass/fail によらず次工程として実施。バッファ化 y-watch ソースを正とし、既存 release exe・判定用 exe を上書きせず dedicated BuildDir／別出力で保全。.114 の EpgDataCap_Bon 録画プロセスには触らない。録画・変換負荷や precheck で実施できない場合は無理に進めず状態と不足条件を記録し、実施可能な並行作業を進める。env 既定 OFF 維持＋OFF 時既定挙動不変を確認。診断コードはソース管理下＋理由・差分・決定論影響・切り戻しを記録。変更前に現状態をコミット保全し対象ファイルだけを明示ステージ。rebuild 後は 14l/14n と同一 minimal scenario で測定（同一 asset・StateLoadAt・target・dump/capture 位置・変更点は exe 構成とバッファ化 y-watch ON のみ）。battle entry 判定は inBattle フラグ単体でなく HUD capture＋health/camera/w0 変動＋peer 状態の独立証拠。pass 時 = field 級 y dip 同定（確定／候補／判定不能を根拠分離）＋P2 health・七星 lamp・world x scale・camera clamp を取得範囲で判定。fail 時 = dev との差分から残因子切り分け＋次 route 推奨を理由付き報告。推測を確定と書かない・未取得は不足証拠具体化・単一 run 過大一般化しない。S4/S5・zoom・診断poke・ハイジャンプ保留維持・Strata 停止しない。docs 整合チェックを完了条件・commit と push 同時（ソース含む）・完了報告に完了件数／総数と全完了か。
- **.114 recon（22:0x JST・読み取り）**: SSH は明示鍵 `kilo_build_relay`＋BatchMode 必須（plain `ssh fujim@192.168.2.114` = Permission denied publickey・decision 2026-12-01 正典どおり）。jobs dir 最新 = `stall_verify_114_run` 9:47:09（アクティブ relay job hors 確認不能だが build/run プロセス不在）／CPU 2%／RAM free 27,451,148/33,468,832 KB／C: free 1.4TB／**AmatsukazeGUI×2（pid 13716・14108）稼働**／EpgDataCap_Bon・AmatsukazeCLI・x264*・x265*・msbuild・ninja・cl・link・ps2EntryRunner 不在。
- **rebuild 計画（14o 完了後実施）**: 新規 dedicated profile＋buildDir（例 `PS2Recomp_unified_release_ltcg_114_bufywatch`・既存 `unified-release-ltcg-judge-114` の buildDir は .114 既存 judge exe 上書きになるため再使用しない）→ `add_*_profile*.ps1` 手順（Pure ASCII・WinPS 5.1・`check_relay_profiles.py` MATCH・commit）→ 投入は `background_build_remote.ps1 -Detached` を background_build で包む（launcher 直呼び禁止）→ 投入時 check_remote_host_state.ps1 自動ゲート（FAIL なら無理に進めず記録・指示どおり並行作業へ）→ heavy 初回 configure＋full LTCG 見込み 40 分超（ユーザー指示＝投入判断の明示承認）→ build-only profile は S4U headless 可。
- **測定計画**: .114 製 exe を .104 へ帰送＋manifest／flag check 検証後、14l/14n 同一構成（シナリオ step2_14l_p1/p2・asset・StateLoadAt 4400・target 8500・dump 14／capture 11・TRACE_GPR=1）で .104 local 2seat loopback（local runner 同時 1 本・直列）。判定 = HUD capture＋health/camera/w0＋peer 独立証拠。
- **状態**: 指示済・14o build/run 完了後に実施。.114 可用性 = idle＋headroom 確認済・AmatsukazeGUI 在籍は投入時ゲートが再確認（触らない・FAIL なら記録して待避）。

### 14p 並行作業（2026-12-17 22:1x JST・ユーザー指示「並行作業」・dev build／run 待ちを直列の空白にしない）

- **.114 release rebuild 並行投入（指示 1）**: dedicated profile `unified-release-ltcg-judge-114-bufywatch` 追加（`add_bufywatch_judge_profile_114.ps1` を share 配置→ssh 実行→added+verified・backup `profiles.json.bak-bufywatch-20261217`）→ precheck **PASS**（check_remote_host_state: cpu 1%／recording=False／free 26.8GB／next recording 1238 分先）→ `bufywatch_judge_114_build` 投入（pid 4840・-Detached・log `scratch/bufywatch_judge_114_build.log`）→ sync identity 確認（.114 vendor HEAD `d4174b3`＋ps2_runtime.h SHA256 `3af8d928…d5c66` 両側一致）→ profiles 正本 re-normalize（100→103 profiles・stall_verify の live 2 件も正規化・check_relay_profiles MATCH）→ 保険 wakeup 23:37 JST（`wku_284266442001wUrj5TvnL41quw`）。既存 release exe／判定用 exe は非上書き（dedicated buildDir・slug 分離）。
- **並行解析（指示 2・既存データのみ・`step2_14p_analysis.py`）**: dip field 候補表（P1 jump dip transient 参加 12 offset・全件 multi-purpose → field 級 y は dump 分離不可・P2 dip は本シナリオで取得不能）／P2 health 確定時系列（14j drop 5 回・14n 1 回・P1 常時 192）／七星 lamp 弱候補 2（0x00AAED68・0x00AAEDD0・14j のみ・確定ではない）／world x scale undecidable 再確認／camera clamp 640 確定。詳細・根拠分離: mapping 補足14p。writer provenance 照合形 = y-watch battle store（pc/ra）依存は不変（不足証拠具体化済）。
- **todo／backlog 整合（指示 3）**: backlog stale 再確認 = なし（step2 系項目不在・全項目条件待ち注記済）。mapping 未解決節は現状態と整合（lamp 弱候補は補足14p で更新注記）。
- **dev 側（指示 4・維持）**: sstate_14o_build（pid 18420）進行中・保険 wakeup 22:49 JST。S4/S5・zoom・診断poke・ハイジャンプ保留維持・Strata 非停止。
- **完了条件（指示 5）**: docs 整合済（mapping 補足14p＋本節）→ commit/push 同時（source 変更なしの今回の docs＋profiles 正本）・完了報告は件数付き。

### 14o run 結果: battle entry freeze（ユーザー目視＋ログ証拠・2026-12-17 22:2x JST・run は既存 timeout 手順で自然終了待ち・早急終了なし）

- **目視（ユーザー・独立証拠）**: 「対戦に入った瞬間に固まった」→ ログと整合: battle entry 5505（session established）直後で freeze・frame 5600（初回 dump/capture）に到達しない。
- **確定（freeze と symptom）**: seat1/seat2 とも `[scene-trace]` は 5505（enum=2）以降進行なし／**dump 0 件・capture 0 件**（初回 5600 未達・14l は 5600 以降の title 級 capture あり → 14o は 14l より早い onset）／seat2 `[ggpo] add_local_input failed rc=4` 約 30 回＋code=1006/1007＋`[ggpo:rollback] loaded=2 lastSaved=8 depth=6`＋`peer caught up at frame 5513` の後、同一 store 値の反復 cycle（rollback 再実行 loop）／seat1 は code=1005 frames_ahead=3 の後 trace cycle。**onset 5505-5513 = 14h/14l の onset 系統（5505-5524）と同一 window**。
- **確定（バッファ化 y-watch の挙動）**: valve flush により `[trace:gpr]` 行が出力された（y-watch ON 実証・pre-5600 store のみ）＝ battle phase store は未取得（freeze が 5600 前のため field 級 y は依然判定不能）。**行破損（値途中での改行混入・token 分割）=  concurrent flush の候補**（rollback 再実行スレッドと sim スレッドが range hook＋valve flush を並行実行・flush に mutex 無し）。行長 ~80-100B・log 成長 ~3.4KB/min（seat1 2015B@22:22:01→17,606B@22:26:37）・disk 余裕（S: free 5.3TB）→ 早急終了不要。
- **確定（保全）**: seat err/out log・run log・dump/capture dir は scratch に据え置き（保全時点では成長継続・timeout 自然終了予定・wrapper cap 960s；**superseded: ユーザー承認の manual kill で 22:33:52 停止・停止詳細は下記「停止」bullet**）。dump/capture は 0 件で凍結（追加保全対象なし）。snapshot は `scratch/runs/sstate_14o_1_preserve/` に固定。
- **候補（freeze 機構）**: (a) dev 側不安定系統（14h/14l onset と同一 window・y-watch 非依存の可能性）／(b) y-watch ON の range hook 自体（buffering で per-hit I/O は除去済 nevertheless freeze → KI-46 負荷仮説は弱化・hook の rollback 再実行毎のオーバーヘッド増 amplification 候補）／(c) rc=4 storm の結果側（freeze の symptom  rather than cause）。**機構断定不可（n=1 per arm・rate 計測なし）**。
- **判定不能**: freeze の root cause／buffering が I/O 負荷を十分下げたか（この run に rate 計測なし）／field 級 y dip（battle store 欠）。**不足証拠**: onset 窓の per-frame 進行ログ（scene-trace は遷移のみ出力）／peer stats 行／dump・capture（0 件）／interleaved 書き込みのスレッド帰属。
- **ソース修正の要否（指示）**: 今ターンは**コード変更なし**（証拠連鎖を保全）。候補修正 = valve flush の mutex 化＋total cap（無制限 growth 対策）・ adopted 時は **dev 側で再 build＋.114 へ再同期＋.114 再 build 要**（**in-flight の .114 build（pid 4840・bufywatch profile）は mutex 修正前のソース**＝修正を含めないことを記録）。
- **.114 並行（指示）**: bufywatch_judge_114_build（pid 4840）は継続・触及なし（in-flight ソースは pre-fix）。
- **停止（ユーザー承認 2026-12-17 22:33 JST・既存手順 = manual kill）**: 保全 snapshot 22:33:44（`scratch/runs/sstate_14o_1_preserve/`: seat1_err 41,020B／seat2_err 41,703B／seat1・seat2_out 各 18,126B／run.log 182B）→ runner pid 1244/7984 を Stop-Process -Force → wrapper 2584 と seat pwsh はその後自然終了（22:34 時点で残留なし・runner_remaining=0）。**停止時刻 ≈22:33:52 JST・方法 = manual kill（Stop-Process・ユーザー承認）**。wrapper 終了ログ（通知 22:34:40 検知・exit 1）= `SEAT_NONZERO_EXIT seat1=-1 seat2=-1 wall_s=738`＝manual kill の timeline と整合（22:21:30 start＋738s ≈22:33:48）。**summary 行なし（`[trace:gpr:summary]` 0 行）= kill 時 destructor 未実行・unflushed 残りは喪失（設計どおり: valve flush 分＝保全 log 集合が証拠集合）**。
- **停止後照合（確定）**: 保全 count = seat1 `[trace:gpr]` **384 行**／seat2 **383 行**（valve flush 分のみ・pre-5600 store）／rc=4 = seat1 **0**・seat2 **28**（storm の非対称）／summary 0／dump 0／capture 0（dir 不在）。**14l との違い（確定）**: 14l = title 固定＋5600 以降の capture 11 件（title 級）＋dump 14 件凍結値・symptom onset 5524 以降／14o = **5600 未満で freeze**（capture 0・dump 0）＋onset 5505-5513（14l より早い）＋rc=4 storm（seat2 28・seat1 0）。freeze frame = **5505-5513**（scene-trace 進行 5505 で停止・peer caught up 5513・以降同一値再実行 cycle）。
- **todo stale（指示）**: backlog は前ターン再確認済 stale なし・mapping 未解決節は現状態と整合（本節が 14o freeze を追加）。
- 詳細: mapping は変更なし（run 単位記録・address 級の新事実なし）。

### 14p .114 release rebuild 完了＋14p 測定 run 投入（2026-12-17 23:0x JST）

- **build 完了（確定）**: `bufywatch_judge_114_build` exit 0・36m14s（precheck PASS 投入・通知 22:59 JST）→ 成果物帰送: exe 57,259,520B @22:59:05 JST＋sidecar manifest＋`build-manifests/main_release_ltcg_114_bufywatch_build.json`（2,837B）→ dedicated BuildDir `PS2Recomp_unified_release_ltcg_114_bufywatch`（**.104 正典判定ツリー非上書き**）→ manifest: vendor HEAD `d4174b3` dirty=false・class release_ltcg・ltcg full・flagcheck PASS（/GL /LTCG arch:AVX2 fp:fast）・host DESKTOP-4KSUC1J・manifest_id `88f4bd4ad59b646c`・run-exe-gate RELEASE_OK。
- **run 前検証（確定）**: local exe sha256 `A3AAA3F7…481`＝manifest 一致・バイナリスキャン `[trace:gpr]` 2／summary 1／env 1＝バッファ化 y-watch あり。**in-flight build = mutex 修正前のソース**（flush thread-safety 候補修正を含まない・adopt 時は .114 再同期＋再 build 要＝記録済）。
- **14p 測定 run 投入**: tag `sstate_14p_1`・wrapper `step2_14p_run.ps1`（14n/14o 流用・**変更点 = exe = .114 bufywatch release LTCG（判定級のため -DevExe 無し）＋TRACE_GPR=1 のみ**）・14l/14n 同一構成（シナリオ／asset／StateLoadAt 4400／target 8500／dump 14／capture 11）・pid 14604・通知駆動。
- **判定基準（指示）**: battle entry = HUD capture＋health/camera/w0＋peer 状態の独立証拠（inBattle フラグ単体でなく）。pass → field 級 y dip 同定＋P2 health・七星 lamp・world x scale・camera clamp を取得範囲で判定／fail → dev との差分から残因子切り分け＋次 route 推奨。
- **attempt-1 失敗と修復（確定）**: attempt-1（pid 14604・23:39:41 投入）= **ggpo.dll が見つからない**エラーで失敗（ユーザー目視）＝成果物帰送が exe＋manifest のみで dedicated dir に runtime DLL が無かった（.114 Release dir には GGPO.dll 他 29 DLL あり）。→ runner 18640/17368＋wrapper 14604 を Stop-Process で停止（≈23:47 JST・runner_remaining=0）→ .114 Release dir の runtime DLL 29 個を local dedicated dir へコピー（GGPO.dll 71,168B @22:59:06 等）→ `-Force` で再投入（pid 6416・attempt-2）。**教訓: .114 exe 帰送時は同 dir の runtime DLL 一式を必ず伴行確認**（profile artifacts は exe/manifest のみ）。
- **build 結果の一次検証（監視ワーカー補足依頼・23:4x JST）**: terminal log `remote_run_terminal slug=bufywatch_judge_114_build state=done buildExit=0 runExit=0 exit=0`＋通知 exit 0＋detached stdout（build exit 0 @22:59:11・manifest 88f4bd4ad59b646c・run-exe-gate RELEASE_OK）＋local 成果物（exe 57,259,520B @22:59:05・sha256 `A3AAA3F7…481`＝manifest 一致）＝**成功確定**。**`.status` ファイルは確認時点で不在**（通知後 cleanup・ワーカー報告 exit:0 は terminal log と整合）。**判定用 exe 非上書き**: .104 正典 57,099,776B @11:57:59 不変／.114 judge 60,109,312B @2026-12-16 22:19:25 不変／bufywatch は dedicated dir のみ。source identity = manifest vendor HEAD `d4174b3` dirty=false。
- **14o 保全 log writer family 照合（並行解析・確定）**: seat1_err 保全 trace 384 行の pc family count = `13abd8/13abfc/13ac20/13ac44` = 70/70/69/69（sub_0013AB40 quad）／`13ae40/64/88/ac/0c/14/1c/dfc` = 各 8（sub_0013AD40）／minor = 131c68 16・135f4c 8・13ad94 4・200260 4・27dbcc 3・13a9e8 2・13b1fc/13b208 各 2・20ab78 1＝**14g／14c 静的 writer family 一覧と一致（pre-battle store・battle 窓は freeze のため欠）**。
- **todo stale**: 再確認＝なし（backlog 条件待ち注記済・mapping 整合）。

### 14p attempt-2 回収（release exe での freeze 再現）＋14q 単一プロセス 2P run（2026-12-17 23:4x JST・ユーザー判断「GGPO 2seat 再試行せず単一 run へ」＋「仮想コントローラ 2 台の single 2P」）

- **attempt-2 回収（確定）**: release exe（bufywatch LTCG）＋y-watch ON で **freeze 再現**: scene-trace 5505（enum=2）停止→battle entry 5505→`[trace:gpr]` valve flush cycle（14o と同一の interleaved 破損）／dump 0／capture 0／err log は valve flush で成長。保全 snapshot 23:47:41（`scratch/runs/sstate_14p_1_preserve/`: seat1_err 17,580B／seat2_err 18,663B／out 各 18,126B／run.log 196B）→ runner 13616/15956＋wrapper 6416 を Stop-Process（≈23:47:5x JST・runner_remaining=0）。count: seat1/seat2 `[trace:gpr]` 148/148 行・rc=4 seat1 0／seat2 34・summary 0（kill 時 destructor 未実行）・dump 0。
- **cross-exe matrix（確定）**: y-watch ON → dev（14o）と release（14p attempt-2）両方で battle entry freeze（onset 5505-5513）／OFF → dev（14n）と release（14j・シナリオ差 14h vs 14l あり）両方 pass → **freeze の判別因子 = y-watch ON（exe 横断）**・バッファ化は freeze を防がず → KI-46 per-hit I/O 仮説は弱化。
- **候補（freeze 機構）**: (a) valve flush 粒度の残余 I/O（KI-46 族: flush chunk は依然同期 cerr）／(b) concurrent flush 欠陥（両 run の interleaved 破損＝並行欠陥の証拠）／(c) rollback 再実行毎の hook オーバーヘッドによる storm amplification（弱）／(d) flakiness（弱・n=1 per arm）。**判定不能**（rate 計測なし）。
- **推奨（判断待ち）**: GGPO 2seat 再試行は放棄（ユーザー判断 22:47）→ **14q 単一プロセス 2P**（GGPO 無し → freeze しなければ GGPO 要因と計装要因を分離）で field 級 y 特定。コード修正 route（flush mutex＋rate 制限＋total cap）は 14q も freeze する場合、または GGPO 下で battle store が必要な場合の候補として記録。
- **14q 設計（投入済）**: 単一プロセス＋仮想コントローラ 2 台（source 検証済: main.cpp non-csSync single-machine path 2050-2057・P1=`PS2X_ONLINE_INPUT_FILE`／P2=`PS2X_ONLINE_INPUT_P2` inline・両ポート injection）／charselect sync・GGPO 無し／exe = .114 bufywatch release LTCG（**14p attempt-2 と同一 exe → 単一変数 = GGPO 無し**）／TRACE_GPR=1／state load 4400 asset／target 8700。
  - **入力 frame**: P1 `3000:3075@DOWN|4500:4540@START|6500:6650@RIGHT|7100:7130@SQUARE|8200:8215@UP`（実証部品＋接近＋hit＋P1 jump）／P2 inline `4500:4540@START|8300:8315@UP`（confirm＋P2 jump 分離 window）。
  - **停止 frame**: target 8700。**dump 20**: 5600,6200,7000,7100,7160,7240,8190,8205,8215,8225,8240,8245,8260,8290,8305,8315,8325,8340,8345,8360。**capture 12**: 5600,6200,7000,7100,7160,7240,8215,8225,8245,8315,8325,8345。
  - **独立確認**: 対戦到達 = HUD capture＋scene-trace enum=2＋health/camera/w0 変動／空中・着地 = capture（P1 8215/8225 vs 8245・P2 8315/8325 vs 8345）＋dump w0/dip 時系列／hit = P2 health drop＋lamp 候補 scan／P1・P2 分離 = per-player block address＋`[input:script] seat=P2` 行＋capture。
  - tag `sstate_14q_1`・pid 20008・通知駆動。**単一でも freeze する場合**: GGPO 要因と計装要因を分離できる形で症状・onset・記録量を残す（指示）。
- **attempt-1 失敗と修復（確定）**: exit 2・wall 2s = **GPU GS 初期化 fatal abort**（`pcsx2gs-fallback dll_load_failed path=pcsx2gs.dll err=126`→`[gs-backend] fatal ... no silent CPU fallback`）＝release bufywatch dir に pcsx2gs.dll が無く wrapper が GS env 未設定だった（2seat wrapper は GS env を既定で渡す）→ GS env 補完（backend=pcsx2・authoritative=1・DLL/RESOURCES/CACHE/VSYNC=0・online_seat_launch 既定鏡像）→ attempt-2 再投入（pid 15704）。**CPU フォールバック無し（ユーザー決定遵守）**。
- **attempt-2 回収（確定・23:5x JST・freeze と自動操作欠如の混同回避）**: ユーザー目視「フリーズ」＝**シミュレーション freeze ではない**: out log `[pcsx2gs-summary]` vsyncs 単調増（12288 まで）＝GS 描画継続＝simulation stepping。**自動操作欠如は別事実**: `[input:script] status=parse` 0 行／press 0 行／`[online] loop start` 0 行／scene-trace 0 行＝入力スクリプト・online loop・scene ログが一度も有効化されず＝**`PS2X_GGPO_MODE=online` 未設定 → 既定 run() 経路（スクリプト入力なし）**→画面が title/charselect で進まない＝freeze と誤認。y-watch は既定経路でもアクティブ: 検出可能 `[trace:gpr]` 84 行（interleaved 破損で一部行分割）／summary 0（kill・destructor 未実行）／保全 `scratch/runs/sstate_14q_1_preserve/attempt-2/`（err 9,533B・out 20,122B）／停止 ≈23:55:2x・runner_remaining=0。
- **構造的発見（確定・一次情報 main.cpp）**: 入力スクリプト／local-2pad／dump／capture 経路の有効化条件 = **`PS2X_GGPO_MODE=online`（main.cpp:451 ゲート）**＋P1=`PS2X_ONLINE_INPUT_FILE`／P2=`PS2X_ONLINE_INPUT_P2` inline（main.cpp:2050-2057 non-csSync single-machine path・両ポート injection）＋frame 基準 = local step の frameNo。**ただし battle phase（scene enum=2）は GGPO session start＋peer sync 必須（main.cpp:1778-1818: sync 失敗 = shutdown+break）**→ single process・peer 無しでは LOCAL phase が entry（~5505）まで進んでも battle を越えられない → single-process 構成では「対戦デモ progression」を ON/OFF いずれの armでも検証不可。
- **ON/OFF 対照（進行中）**: attempt-3 = ON＋GGPO_MODE=online（pid 13128・入力注入と LOCAL phase 進行の確認用）→ 完了後 attempt-3b = OFF（差分は PS2X_TRACE_GPR のみ）で LOCAL phase 進行等価性を確認。両 arm等価なら single-process の静止は y-watch 起因でない。battle freeze 因子は GGPO＋y-watch ON の combo のまま（14o/14p vs 14j/14n）。
- **attempt-3 結果（確定）**: 入力経路は有効化確認（`[input:script] status=parse seat=1 source=file entries=5`＋`seat=P2 source=env entries=2`＋`[online] loop start target_frames=8700`＋rdram-dump 20 有効化）→ **frame 0 で LOCAL step failed**：`[step] deterministic scheduler mode required (PS2X_SCHED_DETERMINISTIC=1)` → loop end frames=0・exit 0・wall 3s。**欠落 env = PS2X_SCHED_DETERMINISTIC=1**（online step loop の必須 gate・2seat wrapper は設定済）→ wrapper に追加＋`-TraceOff` switch 追加（ON/OFF 対照の差分を PS2X_TRACE_GPR のみに限定）→ attempt-4（ON・pid 5700）投入。battle entry での session break（peer 無し）は構造的発見どおり予期・LOCAL phase の入力注入と進行確認が目的。
- **attempt-4 結果（確定）**: 入力注入**確認**: `[input:script] seat=1` press/release（DOWN 3000・START 4500）＋**`seat=P2` press START 4500**（P2 inline 適用）＋state-load 4400 ok＋scene-trace enum=1@4623→**enum=2@5501（battle entry）**→session start（port 25500）→**waitForPeerSync timeout 30000ms（peer never reached RUNNING）**→`peer sync failed at battle entry frame=5501`→loop end frames=5501・exit 0・wall 47s＝**構造的 break（peer 無し）を予期どおり再現**。`[trace:gpr]` 0 行（本 arm の LOCAL phase で range store 無し・記録）・dump 0・capture 0（初回 5600 > 5501）。→ single-process 構成では battle を越えられないことを ON arm で確定。**y-watch は single-process で freeze/stall を生じない**（clean exit・freeze 非観測）。
- **attempt-4b 結果（確定）**: `-TraceOff`（差分は PS2X_TRACE_GPR のみ）・exit 0・wall 46s（23:58:32→23:59:18 JST）。err.log 47 行: 入力注入確認（seat=1 entries=5・seat=P2 entries=2・press DOWN 3000・START 4500 両 seat）＋state-load 4400 ok＋scene-trace enum=1@4623→enum=2@5501＋GGPO session start（port 25500）＋waitForPeerSync timeout 30000ms＋peer sync failed at battle entry frame=5501＋loop end frames=5501。**`[trace:gpr]` 0 行（OFF 確認）**。out.log: 描画継続（vsyncs 5120）まで break なし。**attempt-4（ON）との等価性確認**: enum 進行・5501 break・peer sync timeout・exit code・wall 全て同一 → **y-watch ON/OFF は single-process 挙動に差ゼロ**。battle entry ブロックは構造的（peer 無し）で y-watch 非依存。14o/14p の freeze は y-watch＋GGPO combo 固有（y-watch 単独ではない）ことを OFF 側でも確定。

### 14r フレーム限定・集約 y-watch 実装（ユーザー判断 2026-12-17 23:59 JST・vendor f0c5913 local・runner_sources 同期 772 files）

- **理由**: 全期間・hit ごと明細記録（14o/14p）は GGPO＋y-watch ON combo で freeze 再現＋concurrent flush 破損（interleaved）＋log 無制限成長の defect あり → ユーザー判断でフレーム限定・集約形へ。
- **差分（+105 行・2 ファイル）**: ps2_runtime.h = `TraceGprAggSlot`/`TraceGprAgg`（固定 512 slot・(addr,pc,ra) キー・count/first/last/min/max・溢れ drop 計上）＋`extern g_ps2TraceGprAgg`/`g_ps2TraceGprFrame`＋hook 内 agg 分岐（window＋side 限定・**整数書き込みのみ**・文字列化／動的確保／flush／mutex 無し・**exit destructor での一括出力**）。ps2_runtime.cpp = backing 定義＋step() の deterministic gate 後に `++g_ps2TraceGprFrame`。
- **env 仕様（既定 OFF）**: `PS2X_TRACE_GPR_AGG=1`＋`PS2X_TRACE_GPR_WIN="start,end"`（frame window）＋`PS2X_TRACE_GPR_SIDE=p1|p2`。OFF 時 = 明細モード・既定挙動とも不変（独立 gate・cached-bool）。
- **決定論影響**: counter 増分と整数集約は observation-only（挙動変化なし）・window 中 I/O ゼロ・出力 exit のみ → 決定論／同期への影響なし。切り戻し = env unset または 2 ファイル revert。
- **window 具体化（実証シナリオ由来）**: P1 = UP 8200-8215／airborne 8215-8240／着地 8240-8260 → **WIN 8150-8300・SIDE p1**（全 frame > entry 5501＝対戦到達後に有効化）。P2（別 run）= UP 8300-8315 → **WIN 8250-8400・SIDE p2**。
- **検証**: dev bufywatch ツリー増分 rebuild **完了**（sstate_14r_build・exit 0・38s・2026/12/18 0:03:12 JST）→ exe 56,101,376B（旧 56,100,352B・+1,024B）→ build log `[1/4] ps2_runtime.cpp.obj` 再コンパイル確認＋`.lib` 内 findstr `PS2X_TRACE_GPR_AGG`／`PS2X_SCHED_DETERMINISTIC` 両方 hit → 集約コードリンク確認（exe 直 findstr は 56MB binary 制約で不発だが lib 経由で十分）。attempt-4b（OFF 対照）**等価性確認済**（14q 節参照・y-watch ON/OFF 差ゼロ・5501 構造的 break）。**集約 smoke run 投入**: `sstate_14r_smoke`（pid 18304・~0:05 JST）= dev bufywatch exe（f0c5913）＋PS2X_TRACE_GPR_AGG=1＋WIN 8150-8300＋SIDE p1＋single-process（14q 同一構成・差分は TRACE_GPR→TRACE_GPR_AGG+WIN+SIDE のみ）→ 期待: 5501 構造的 break 同一＋clean exit（集約コード非侵入性確認・window 未到達のため slot 0）。**結果（確定・00:10:04 JST）**: exit 0・wall 47s・err.log 47 行＝attempt-4b（OFF）と構造的完全一致（入力注入 5+2 entries・state-load 4400 ok・enum=1@4623→enum=2@5501・peer sync timeout 30s・loop end 5501）。`[trace:gpr]`／集約出力 **0 行**（window 8150-8300 未到達・slot 0・destructor 無出力＝設計どおり）。**集約コード非侵入性確認**: frame counter 5501 frames 増分無 クラッシュ・window check 全 store 正当却下・destructor clean exit・OFF 対照と機能的等価（read_ms 644 vs 56 = dev exe timing 差・機能差なし）。
- **構造的制約（attempt-4 確定の carry）**: single-process・peer 無しは battle を越えられない（peer sync break・frame 5501）→ single-process では jump window 計測不能 → **測定ホストは判断点**: (A) no-session local-battle flag（dispatch 未検証）／(B) 2seat GGPO loopback（battle 進行実証済・集約形は window 中 I/O ゼロで KI-46 負荷族を除去）→ **推奨 (B)**（新規コードリスクなし・freeze 因子の I/O 側に対応）／(A) は single-process 忠実の代替（dispatch 検証要）。固まる場合の切り分け対象 = 範囲判定 hook 自体／集約処理／frame 有効化処理（指示）。
- **次 route 推奨（判断待ち）**: (i) **y-watch 負荷分離 run**: `PS2X_TRACE_GPR=2` = buffer-only（cerr flush 無し）＋buffer mutex（interleaved 破損修正）追加・dev rebuild（~2 分）・GGPO ON で 14o 同等再 run → I/O 負荷 vs hook overhead の分離・**推奨**（最安の決定的分離・env gate・既定 OFF 不変・ KI-46 族への直接答）。(ii) local battle code flag（battle entry で session skip）: GGPO storm 無しで store 取得可だが step dispatch（main.cpp:2080 else 帰属）未検証＝変更リスク高・fallback。(iii) 2seat GGPO＋y-watch OFF = store 無し＝field-y デッドエンド。**freeze しない最小構成が確認できるまで field 級 y を同一 runへ詰め込まない（指示遵守）**。
- **todo stale**: 再確認＝なし。

### 14s local play + state restore: 入力無効化の根本原因と修正（2026-12-18・ユーザー判断: 測定は state restore 経路で進行）

- **背景**: ユーザー目視「START が遅すぎてデモが始まる」→ v1/v2/v3 調査（state load 有・無・START 間隔違い）。
- **証拠（v1-v3・capture/scene-trace）**: capture = title（"PRESS START BUTTON"）／charselect 風 interlude（技リスト・PLAYER 2 SHIN・f7000/f7100）／title 復帰。scene-trace enum: v1/v2 0→1@8190→2@8214・v3（state load なし）0→1@6703→2@7107 → **attract デモ cycle（title→char intro→demo battle→title）**であり実対戦ではない。inBattle=1 は demo battle 由来＝inBattle フラグ単独判定は不可（ユーザー指示どおり独立証拠ゲート）。
- **対照（14n・実証経路）**: state-load 4400 ok → enum=1@4627 → enum=2@5505（session established・inBattle=1）＝**実証経路の対戦到達は load 後 START@4500 が駆動**。
- **asset 自己診断**: `asset_4400_vs2p_p2.bin` の rdram scene quad @0x30bfc1 = [0,0,0,0]（**title 状態**・rdram blob offset = 20・wBytes 形式 state_dump.cpp:1060 由来）→ snapshot は title 状態を保存；対戦到達は snapshot の scene に依存しない。
- **根本原因1（確定・一次情報 main.cpp:502-513）**: local play `lpParse` が `ev.mask` を**初期化せず** `ev.mask & ~bm` を未初期化値で計算 → 全 window の mask が無効（意図ボタン bit 欠落）→ guest はスクリプト入力を一切受けない → attract cycle残留。**online parser は正しい**（E16 log `mask=0xffef`）。
- **根本原因2（潜在・main.cpp:394）**: `lpRdram` を loadState 前にキャッシュ → restore 後 scene-trace／rdram-dump が stale buffer を読む危険。
- **修正（最小・single/online 分離維持・GGPO/online 経路不変）**: (1) LpEvent 生成時 `ev.mask = 0xFFFFu` 初期化；(2) loadState 後 `lpRdram = runtime.memory().getRDRAM()` refresh。
- **保全コミット**: vendor `7138549`（修正前 4 ファイル: CMakeLists.txt／main.cpp／debug_window.h／debug_window.cpp・third_party 除外・`.gitignore:29 ps2xRuntime/src/runner/*` のため debug_window は force-add）。修正コミットは verification 完了後。
- **検証（進行中）**: fix build `sstate_localplay_fix_build` → v5 run（`docs/ai/tmp/step2_localplay_test_run_v5.ps1`・state-load 4400＋14q 入力＋captures 4700/5000/5300/5600/6000…＋dumps health/x/camera 用）→ 対戦到達の独立証拠 = HUD capture（health bar/timer）＋health(0xAB0D78)／P2 x(0x1E5445C)／camera(0x1E53778) 変動＋scene-trace enum 1@~4627・2@~5505 相当（`docs/ai/tmp/step2_v5_evidence.py`）。
- **測定経路（ユーザー判断 2026-12-18）**: 集約 y-watch 測定は local play + state restore 経路で進行（本修正が前提・START 連打タイミングで測定を止めない）。snapshot なしの START 短間隔連打による正式シングル経路（v4 dense tap・`docs/ai/tmp/step2_localplay_v4_p1/p2.txt`・period 60/press 20・3100-6480）は**別途**直すが測定の前提条件にしない。
- **位置づけ（ユーザー補足 2026-12-18・優先順位修正）**: local play／シングル対戦は**検証用として使いやすいこと＋気まぐれに1人遊びできる程度**が目的。完成度を上げる作業に時間を使わない。今夜の主線 = ① state restore 経路での集約 y-watch 測定（本命・すぐ測定に入れる形を優先）→ ② semantic state 不足分 → ③ online 回帰確認 → ④ 余力で性能側。正式シングル経路（v4 dense tap）は**後回し**（気まぐれ遊び程度で十分）。
- **v5 検証結果（確定・2026-12-18 01:00:45 JST・fix build exe 0:54:29）**: exit 0・wall 51s。scene-trace **enum=1@4623→enum=2@5501**（実証 online 14n の 4627/5505 と等価）＋battle entry 5501＋loop end 8700 inBattle=1＋全入力登録（DOWN 3000／START 4500 両 seat／RIGHT 6500／SQUARE 7100／UP 8200／P2 UP 8300）→ **ev.mask 修正で local play のスクリプト入力が有効化**。対戦到達の独立証拠: (1) HUD capture f8225 = health bar（P1/P2・notch）＋match timer 47＋BOOST/AURA ゲージ＋KENSHIRO/RAOH 名＋**P1 airborne sprite**（jump window 8215-8245 内）；(2) rdram healthP2(0xAB0D78) **192@5600→183@7160**（SQUARE 7100 ヒット landed）→189；(3) camera(0x1E53778) **514.416→661.517@8205**（jump window）；(4) P1 x(0x1E76A78) 758.000@7000（RIGHT approach 後）・P2 x(0x1E5445C) 1000.468@8305。VS intro（CHALLENGER・f5600/f6000）と battle HUD（f8225）を区別して記録。
- **集約 y-watch 測定（進行中）**: P1 = `sstate_agg_yw_p1_v5`（pid 4280・WIN 8150-8300・SIDE p1・state restore 4400）→ 完了後 P2 = WIN 8250-8400・SIDE p2。runner 直列遵守。
- **v5 y-scan（build 待ち並行解析・`step2_v5_y_scan.py`・v5 dump 8190-8290・y-watch 不要）**: P1 block dip hump 再現 = `0x01E76A1C` 726→521（airborne dip）→726 復帰／`0x01E76A24` 762→640→762 inverse hump／`0x01E76A18` small dip／A20/A30/A34/A38/A3C も変動。J1 の per-player isolation と整合・14p dip 候補 offset と重複。mapping 文档 line 206「per-player y は 0x01E76 に無い」は**superseded 注記済**（独立ホストで再現）。**field 級 y は依然 undecidable**（px anchor 不在・multi-purpose offset）→ provenance（pc/ra）は集約 y-watch 再 run で取得。
- **集約 y-watch P1 結果（確定・`sstate_agg_yw_p1_v6`・exit 0・wall 62s・01:18:29 JST・exe 56,122,368B）**: `[trace:gpr:agg] slots=55 dropped=0`（overflow なし・**明示 print 修正で出力到達確認**）。writer provenance 取得: per-frame store 群 = pc `0x13ac9c/0x13acc0/0x13ace8/0x13ad0c`・ra `0x13ab8c`（guest 関数 `sub_0013AB40_0x13ab40` 内部・generated part_001:123481）が P1 block の 4 offset group（a18/a30/a48/a60・stride 0x18 の entity 群）へ float store。count 302/254/228/212 = window 151 frame への per-frame store（group 毎に有効 frame 差）。初期化群 = pc `0x13af2c/50/78/9c`・ra `0x13aee4`（`sub_0013AD40_0x13ad40`・entity pool iteration・count 38/32/28/26）。flag 群 = a0e/a0c/a14 等（zero/1・count 151/38/32…）。
- **field 級 y 判定（P1・candidate 昇格・推測明記）**: **`0x01E76A1C`（writer pc 0x13acc0・ra 0x13ab8c）= per-player 垂直位置の最有力 candidate**: v5 y-scan の dip 形状（grounded 726 復帰・airborne 521-571 dip）と agg の min/max（0x43fb8ccc≈503〜0x443f4000）が一致・dip が airborne window に限定・grounded 厳密復帰。**`0x01E76A24`（pc 0x13ad0c）は pose confound**: 8205（takeoff 直前）と 8245（着地）で spike（987/985）= animation 駆動量であり pure y でない可能性（v5 y-scan series）。**units/scale 不明・screen px 未観測のまま**（Probe A/Px の px anchor 不在は不変）→ field 級 y = **candidate（推測）**。不足証拠 = px anchor（密 capture + shadow 分離の再挑戦または Probe B runtime y 出力）または guest sub_0013AB40 store 意味の逆アセン（generated label space に 0x13ac9c ラベル不在で直接読めず・Ghidra 側要）。
- **集約 y-watch P2 結果（確定・`sstate_agg_yw_p2_v6`・exit 0・wall 92s・01:20:27 JST）**: `slots=80 dropped=0`。writer provenance: per-frame store pc `0x13abd8/0x13abfc/0x13ac20/0x13ac44`・ra `0x13ab8c`（P1 と同一 caller `sub_0013AB40`・per-player unrolled store）。**per-player isolation pair 成立**: P2 jump（UP 8300-8315・airborne 8315-8345）で P2 block 全 4 sub-block（ea8/eac/eb0/eb4・ec0/../ed8/../ef0/.. の +0..+c）が dip／inverse hump（`0x01E76EAC` 708→743→594.5→503→613.5→743・`0x01E76EB4` 987→983→636.5→575→649.5→983 等）かつ **P1 block static**；P1 jump（v5/P1 run）は逆（P1 block dip・P2 block static）。**global/camera y**: `0x00308B80` 0→139.5→190→59.5→0／`0x00308B84` 146.6→202.4→240→158→146.6／`0x00308B8C` 984→914→889→954→984 = 両 jump で hump（J1/J2 の global 結論と整合）。
- **field 級 y 判定更新（P2 追加・candidate 昇格・推測明記）**: **offset+4 field（P1 `0x01E76A1C`／P2 `0x01E76EAC`・writer pc 0x13acc0／0x13abfc・ra 0x13ab8c）= per-player 垂直位置の最有力 candidate**（両側 jump で airborne 限定 dip＋grounded 厳密復帰＋per-player isolation 双方向）。offset+0/+8（a18/a20・ea8/eb0 等）は小幅変動、offset+c（a24/eb4 等）は pose confound（takeoff/着地 spike）。**units/scale 不明・screen px 未観測**（px anchor 不在は不変）→ field 級 y = candidate（推測）。不足証拠 = px anchor（密 capture＋shadow 分離再挑戦／Probe B）または guest sub_0013AB40 store 意味の Ghidra 逆アセン。
- **online 回帰確認（確定・PASS・`sstate_onlinereg_1`・exit 0・wall 66s・01:24:26 JST）**: 2seat GGPO loopback・y-watch OFF・target 6000。seat1/seat2 とも scene-trace enum=1@4627→enum=2@5505＋peer synchronized（RUNNING）＋`[online] battle entry frame=5505 session established`＋`loop end frames=6000 inBattle=1`＋exit 0 → **local play／集約 y-watch／明示 print の変更が online 経路に回帰を与えていない**（gate 設計どおり・env 既定 OFF）。
- **docs 整合チェック（記録・2026-12-18 待機中並行）**: 検索した正典入口と直した箇所 = (i) プロジェクト AGENTS.md: 該当記載なし＝stale なし；(ii) backlog.md: 該当記載なし＝stale なし；(iii) decisions/: **新規** `2026-12-18-measurement-route-state-restore-local-play.md`（測定 route・local play 位置づけ・優先順位・深夜監視判断ルール・_Exit 欠陥修正・build 落とし穴）；(iv) `reference/semantic-state-mapping.md`: **補足 14s 追加**（v5 独立証拠・dip hump 再現・line 206 superseded 注記・整合チェック記録）；(v) `reference/input-controller-104-test-procedure.md`／`ggpo-rollback-design.md`: "local play/local player" 記載は launcher 前例／GGPO API 文脈で無関係＝stale なし；(vi) current-task.tsv: task_manager 経由更新済；(vii) todo: 優先順位再編済（測定鎖が先・v4 後回し）。
- **欠陥発見（確定・2026-12-18）**: **全 exit 経路が `std::_Exit(0)`**（main.cpp:779 local play・2737 online・他多数）→ **静的デストラクタ実行されず `~TraceGprAgg(){print();}` が発火しない** → 集約 y-watch の出力はどの経路でも到達不能。14r smoke の「destructor 無出力＝設計どおり（slot 0）」解釈は**訂正**: slot 0 と _Exit による無出力は区別不能だった（smoke では window 未到達だったため slot 0 が真因のつもりだったが、_Exit でも 0 行になるため両方不可分）。→ **実証（fix build 前の exe で）**: `sstate_agg_yw_p1_v5`（01:02:51 JST・exit 0・wall 46s）は battle entry 5501＋loop end 8700＝window 8150-8300 通過だが **`[trace:gpr:agg]` 0 行**（err 4,018B）＝slot 集約は内存で起きたが出力されず＝欠陥実証。→ **修正**: local play cleanup で `std::getenv("PS2X_TRACE_GPR_AGG")` ゲート付き明示 `g_ps2TraceGprAgg.print()`（_Exit 前・OFF 時追加行なし・決定論影響なし＝観測のみ）。fix build `sstate_aggprint_build` 投入→ **exit 1・C2065 'g_ps2TraceGprAgg' 未定義（main.cpp:782）** → **PCH stale が根本原因**: `cmake_pch.cxx.pch` = 2026-12-17 22:05:52（集約 y-watch の header 変更より古）で、unity TU（main.cpp を含む）の `ps2_runtime.h` が PCH 旧版で提供され extern が存在しない。`ps2_runtime.cpp` は PCH なし別 target のため header 変更後も正常コンパイルで、以降の build（0:54 等）が成功していた（main.cpp が新シンボルを参照しないため露見せず）。**対処**: `cmake_pch.cxx` touch で PCH 再生成 → `sstate_aggprint_build2` 投入（pid 19256）。**恒久の build 落とし穴**: header 追加シンボルを unity TU 側（main.cpp 等）で参照する場合、`cmake_pch.cxx` の touch（または pch 削除）が必須（unity_0_cxx.cxx touch とは別に必要）。明細モード（s_traceGprBuf）の summary も同様に destructor 依存だが、明細は valve 256 で run 中 flush 済（14q の 84 行観測）のため測定用途には集約のみ修正で足りる。再 run（P1/P2）は fix build 後。
- **todo stale**: 再確認＝なし（優先順位は todo 側へ反映済: 測定鎖が先・v4 は priority low/後回し）。

### 14t route 5: base-struct diag 実装＋build 落とし穴 3/4（PCH stale）根本原因と fix（2026-12-18）

- **動機**: field 級 y は 5 route 失敗（px anchor ×2: skin centroid pose confound／shadow mislock・physics float scan ×2: 0 candidates・static caller 追跡: register-computed offset で静的 walk 不可）で undecidable のまま。不足証拠 (b)「base struct writer の意味（物理積分かどうか）」を直接観測する route = **base-struct diag**: per-frame store（sub_0013AB40・pc 0x13ac9c/acc0/ace8/ad0c・ra 0x13ab8c）の **base pointer（$s0/GPR16）と base float 6 値（f0/f4/f8/fc/f10/f14）を per-frame 1 行で記録**し、airborne window で放物線（定加速度）になる series を world-y 物理 field として分離する。
- **実装（ps2_runtime.h L455-506・観測のみ）**: env `PS2X_TRACE_GPR_BASELOG=1` ゲート（独立・既定 OFF）／`PS2X_TRACE_GPR_WIN`・`_SIDE` 共用／window・side 制限／per-frame 1 行／exit 時出力（明示 print 修正は集約 y-watch と共有）。出力形式 `[trace:base] frame=<n> base=0x<hex> vals=<f0 f4 f8 fc f10 f14>`。base pointer = `_mm_extract_epi32(ctx->r[16], 0)`。期待行数 ~151（WIN 8150-8300・151 frame）。
- **build 失敗 3 回と根本原因（確定・恒久化済: decisions 2026-12-18 measurement-route 節「build 落とし穴」3/4）**:
  - build1（`sstate_baselog_build`・exit 0・3s）= `ninja: no work to do`。**落とし穴 3（unscanned rule）**: 全 compile rule が `deps=msvc`／showIncludes 不在で header 依存を追跡しない → header のみ編集では増分リビルド発生せず。
  - build2（`ps2_runtime.cpp` touch）= `ps2_runtime.cpp.obj`（別 target `ps2_runtime.dir`・PCH 不使用）は新 header で再コンパイルされ diag 文字列を持つが **exe に diag なし**（56,122,368B・不変）。
  - build3（lib+exe clean relink・`kilo-safe-remove`）= exe は diag なし・サイズ不変 → stale lib member 仮説棄却。
  - **map 解析（`ps2EntryRunner.map`）**: agg static（aggEnabled/aggWinC/aggSideC）は `ps2_recompiled_functions_part_000.cpp.obj` 帰属・**base static（baseLog*/blWin/blLast/blSide）は 0 件** → リンクは生成パートの旧 hook にバインド。
  - build4（caller 10 パート touch・6m25s）= 10 パート再コンパイル＋relink したが **part_000.cpp.obj は AGG+WIN あり・BASE なし** → 再コンパイル後も旧 header 参照。
  - **根本原因（確定）= 落とし穴 4（PCH stale）**: `cmake_pch.hxx`（6 header を absolute path で include・ps2_runtime.h 含む）が precompile され、PCH バイナリ `cmake_pch.cxx.pch`（189,988,864B）は **1:07:38** 建造で header 編集（1:38:49）より古い。unscanned のため PCH 側 header 依存も未追跡で自動再生成されない。**`/Yu` TU（生成パート 16・unity）は PCH から旧 `ps2_runtime.h` を読み、`ps2_runtime.cpp`（PCH 不使用別 target）だけが disk の新 header を読む** = obj だけ diag を持つ非対称。
  - **fix**: `cmake_pch.cxx`（PCH 生成 edge の explicit input・空ファイルで `/FI` 経由 .hxx force-include）を 2:20:55 touch → **build5（`sstate_baselog_build5`・exit 0・9m45s）**: PCH 2:21:13 再生成＋**全 16 パート（part_000-016）再ビルド**＋exe relink 2:30:49（**56,123,904B・+1,536B**）→ 検証 PASS: binsearch で exe に `PS2X_TRACE_GPR_BASELOG`／`[trace:base]`／`PS2X_TRACE_GPR_AGG`／`PS2X_LOCAL_PLAY` 全 FOUND・map で base static 出現（baseLog 2／blWin 3／blLast 1）。
- **恒久教訓（decisions へ反映済）**: header 改了修後の build 検証は (1) 全 caller TU touch、(2) **`cmake_pch.cxx` touch（PCH 再生成 trigger）**、(3) **exe/obj のバイナリ検索＋map static 帰属で反映実確認**の 3 点セット。findstr は PE に信頼できない（較正で `PS2X_LOCAL_PLAY` も missing 報告）→ `docs/ai/tmp/step2_binsearch.ps1`（ASCII 部分文字列・`;` 区切り `-PatternList`）を使用。
- **run 投入（`sstate_baselog_1`・pid 16232・2026-12-18 02:34:42 JST）**: wrapper `docs/ai/tmp/step2_baselog_run.ps1` = local play（`PS2X_LOCAL_PLAY=1`＋`PS2X_SCHED_DETERMINISTIC=1`）＋state restore 4400（`asset_4400_vs2p_p2.bin`）＋`PS2X_TRACE_GPR_BASELOG=1`＋WIN 8150-8300＋SIDE p1＋14q 入力（P1 `step2_14q_p1.txt`・P2 inline `4500:4540@START|8300:8315@UP`）＋target 8700＋GPU GS env（v5 wrapper と同一パス実在確認済）＋TICK_US 2000。完了は bg-build-notify 通知駆動。
- **判定基準（run 完了後）**: `[trace:base]` 行数 ~151 確認 → base pointer の安定性（window 内一定か・entity 切替あるか）＋base float 6 series の airborne window（8215-8245 相当）での放物線性（2 次差分が定加速度）判定 → **world-y 物理 field を bone field（animation delta）から分離**。判定不能なら不足証拠を具体化し次 route（Ghidra headless: sub_0013AB40 store 意味の逆アセン）へ。
- **run 結果（確定・`sstate_baselog_1`・exit 0・wall 299s・02:39:41 JST 完了・`[trace:base]` 151 行＝WIN 8150-8300 完全カバー・frame gap 0）**:
  - **base pointer**: dominant `0x01e5146c`（112 frame・P1 entity base・$s0=sub_0013AB40 arg a1）／garbage `0x00a88218`（35 frame・vals 0/-nan・$s0 capture artifact: jump 中は毎 4 frame・once-per-frame guard が P1 block 最初の write の $s0 を拾うため entity base でない write を捕捉）＋`0x01e51440`（4 frame・dominant −0x2c 隣接）。
  - **slot 構成（dominant base）**: f0(base+0x00)=816.5 定数／**f4(base+0x04)=垂直動的光量**／f8(base+0x08)=816.5 定数／fc(base+0x0c)=垂直 companion／f10/f14(base+0x10/0x14)=0 定数。ground baseline 8150-8205＝f4=984.0 一定。
  - **放物線判定（厳密・`step2_baselog_parabola.py`・arc 8208-8242・27 点）**: **f4 = 完全弾道放物線**: 2 次最小二乗 fit **accel=1.1000/frame²・quad RMS=0.0000**（linear RMS=52.3 弃却）＋連続 triplet 全区間 d2=+1.100 一定（9 triplet・grounded 復帰まで）。**固定時間刻み積分の重力積分そのもの**（position+=velocity・velocity+=accel の exact quadratic）。ground 984→dip min 794.0@8225（jump height 190 units）→recovery 984。**fc(base+0x0c) も同加速（1.1）放物線・RMS 0.0000**＝f4 の前フレーム値 companion（velocity 導出用・fc(t)=f4(t-1)・8229 で確認: fc=800.3=f4@8228）。
  - **結論＝route 5 成功**: **entity base 構造体（$s0=0x1e5146c）の +0x04 field = world-y 物理 field（弾道・定加速度 1.1/frame²）を bone field（P1 block 0x1e76aXX への write 出力・pose-coupled）から分離**。hook 設計自体が分離を実証: diag は P1 block write をトリガに $s0（entity base）の struct を読む → entity base = 物理 source・P1 block = 派生 pose 出力。f4 の exact ballistic（RMS=0）は screen projection ではなく物理積分状態（world-space）を示唆（camera 変換なら exact ballistic を壊すため）。
  - **残る制約（field 級 y 確定には未充足）**: (a) **entity base pointer（0x1e5146c）の安定性未確認**（heap か固定 entity pool slot か・rollback には決定論的住所が必要・$s0 は per-frame capture）／(b) **units/scale 未確定**（jump height 190 units が px か world unit か・world x scale undecidable と同系統の問題）／(c) ~~per-player isolation 未確認~~ → **P2 run で確認済（下記）**／(d) coordinate 規約（screen-y 風 down-positive か world-y up-positive か・exact ballistic は world 積分を示唆するが未確定）。
- **P2 run 結果（確定・`sstate_baselog_p2_1`・exit 0・wall 274s・02:48:09 JST 完了・`[trace:base]` 151 行＝WIN 8250-8400 完全カバー・gap 0）**:
  - **per-player isolation 確認**: P2 entity base `0x01e51558`（126 frame・$s0=sub_0013AB40 arg a1・SIDE=p2 トリガ）の **+0x04 field = 完全弾道放物線**（accel=1.1000/frame²・quad RMS=0.0000・linear RMS=51.2 弃却・arc 8308-8342・連続 triplet 全区間 d2=+1.100）。+0x0c も同加速放物線（companion）。garbage base 25/151（0xa88120 21・0x1e5152c 4）。
  - **P1/P2 構造的同型**: P1 base `0x1e5146c`／P2 base `0x1e51558`＝**別住所・両方 +0x04 が弾道垂直 field**。jump 軌道は**同一形**（945.3→794→960.6・dip 190・accel 1.1）で **frame が 100 offset**（P1 UP 8200-8215／P2 UP 8300-8315 の入力差と一致）＝同一ジャンプ物理（標準化）を per-player entity 構造体が別々に積分。grounded 時 f4=984.0 両 player 共通（ground 基準）、horizontal field（+0x00/+0x08）は player 別値（P1 816.5／P2 963.13）。
  - **住所安定性の strong hint**: **P2−P1 base 差 = 0xEC = 236 bytes = record size**（AGENTS.md「record 236 bytes」）→ entity 構造体が **236-byte record 配列**（base + idx*236）である可能性が高い。固定配列なら rollback 用決定論的住所。ただし **データポイント 2 点＋record manager（0x2FC4C0）とは別領域**のため stride 確定は未（Ghidra で sub_0013AB40 a1 出自＋配列 base/stride 確認要）。garbage 隣接 base（P1 0x1e51440／P2 0x1e5152c＝dominant −0x2c）は record 内サブポインタ候補。
  - **結論更新**: **route 5 完全成功＝per-player world-y 物理 field（entity base +0x04・弾道・accel 1.1/frame²）を bone field（P1/P2 block 0x1e76aXX/0x1e76eXX 派生 pose）から分離し、P1/P2 両 player で isolation 確認**。field 級 y は **candidate → 有力確定へ**（残るは住所安定性 stride 確定・units/scale・coordinate 規約）。
- **Ghidra 住所安定性確認（確定・`S:\AppS\Ghidra_PS2` headless・project hokuto_ee_ent・EntityBaseTrace.java・`work/entity_base_trace.txt`）**: sub_0013AB40（FUN_0013ab40）decompile＋caller 3 件＋getter FUN_001cdbe0 で entity 構造を完全解明:
  - **sub_0013AB40 意味**: `FUN_0013ab40(uint *param_1, float *param_2, ...)`＝**bone/pose 再構築**。param_1（$a0→$s1）= 出力 struct（[3]=bone count・[4]=skeleton pointer・[6..9]=出力 position・stride 6 uint=24B）／**param_2（$a1→$s0＝baselog capture の entity base）= base position（float\*）**: `*param_2`=param_2[0]=X base・**`param_2[1]`=param_2[1]=Y base**。書き込み `puVar3[7] = (float)(int)*(short*)(uVar1+6) * fStack_8 + param_2[1]`＝**bone delta（int16・skeleton）× scale ＋ Y base** → **param_2[1]（base+0x04）= world Y 基底そのもの**（bone は base 相対 delta）。mirror 分岐（param_4[0x38]&1）は符号反転版。
  - **entity base の出自（caller 3 件すべて一致）**: param_2 = **entity 構造体 + 0x2c**。FUN_0013bef0: `iVar7+0x2c`（iVar7=param_3）／FUN_001cd480: `iVar6+0x2c`／FUN_00138e40: `uVar13+0x2c`。→ **baselog capture base（0x1e5146c）= entity 構造体（0x1e51440）+ 0x2c**。「garbage」base 0x1e51440/0x1e5152c は entity 構造体ベース自身（+0x2c ではない write を捕捉）。
  - **entity 構造体取得（固定テーブル駆動）**: FUN_00138e40 line 583-587 `auStack_20[4]=FUN_001cdbe0(0); auStack_20[5]=FUN_001cdbe0(1)`＝**player index（0/1）getter**。getter decompile: **`FUN_001cdbe0(int idx) { return *(uint32_t*)(idx*4 + iGpffff8450 + 0x40); }`**＝**固定 gp 相対ポインタテーブルから entity 構造体 pointer を読出**。`iGpffff8450` は gp−0x7BB0＝**0x2FC4C0（record manager ベース・AGENTS.md 正典）**にデコード（0xffff8450 signed=−0x7BB0）→ **entity pointer テーブル = 0x2FC500（P1）/0x2FC504（P2）= record manager +0x40**（静的・fixed）。
  - **住所安定性＝確定（決定論的）**: entity 構造体は **236-byte record**（P1 0x1e51440／P2 0x1e5152c・差 0xEC=236=record size・**stride 確定**）で、**固定 gp 相対テーブル（0x2FC500+idx*4）から player index で参照**＝決定論的住所（rollback 使用可）。**world Y field = entity 構造体 + 0x30（= entity base + 0x04）= P1 0x01E51470／P2 0x01E5155C**。extractor は (a) runtime でテーブル 0x2FC500+idx*4 から解決（general）または (b) 固定構成で 0x1e51470/0x1e5155c hardcode。
  - **coordinate 規約（補強）**: param_2[1]（Y base）は bone 再構築の world/animation space 基底（`bone_delta*scale + Y_base`）＝**物理積分状態（world-space）を strongly 支持**（screen projection ではない）。値は jump で減少（984→794）＝down-positive 規約（Y 軸下方向正・または screen 連動基底）だが、exact ballistic（accel 1.1/frame²・RMS 0）は重力積分そのもの。units/scale（190 units）は依然未確定。
  - **制約解決状況**: (a) **住所安定性＝解決（固定テーブル駆動・236 record stride 確定・決定論的住所）**／(d) coordinate 規約＝**world-space 物理 field 確定（strongly・down-positive 規約のみ残）**／(b) units/scale＝**未確定（残・密 capture run 要）**／(c) isolation＝確認済。→ **field 級 y は「決定論的住所の world-y 物理 field」として確定（units/scale のみ残）**。
  - **次 step**: units/scale 確定（密 capture run で jump 高さ px 照合・secondary・world x scale undecidable と同系統）＋semantic state 構造体実装準備へ反映（entity Y field 住所 0x1e51470/0x1e5155c・record stride 236・テーブル 0x2FC500）。Ghidra 住所追跡は完了（決定論的住所確認済・再 run 確認は任意＝決定論的 scheduler 既知のため tautological）。
- **entity 構造体スキャン（確定・`step2_entity_struct_scan.py`・v5 rdram dump 既存データのみ・新規 run なし・jump flag 缺口解決）**: P1 構造体 0x1e51440／P2 0x1e5152c（各 236B record）を grounded（P1 8190/8260/8290・P2 8290/8360）vs airborne（P1 8215/8225/8240・P2 8315/8325/8340）で差分。**per-player 垂直物理状態一式を確定（P1/P2 同一レイアウト・別住所・isolation 確認）**:
  - **+0x30 = Y 位置（f32・弾道）**: P1 0x1e51470／P2 0x1e5155c。v5 dump で再現: grounded 984.0→airborne 844.5/794.0(apex)/924.5→grounded 984.0（P1/P2 同一軌道・100 frame offset）。
  - **+0x38 = 前フレーム Y（companion・f32）**: P1 0x1e51478／P2 0x1e51564。baselog fc と一致（855.6/794.1/908.1）。
  - **+0x78 = grounded/airborne 状態フラグ（u32）**: P1 0x1e514b8／P2 0x1e515a4。**bit0: 1=grounded・0=airborne**（apex 8225/8325 で bit14=0x4000 副状態）。→ **jump flag はグローバル 0x00317000-118（multi-purpose）でなく entity 構造体内 per-player に存在**（jump flag 缺口解決・0x00317000 は別系統として残置）。
  - **+0x80 = 垂直速度（f32・vy）**: P1 0x1e514c0／P2 0x1e515ac。grounded 0.0→上昇 −11.1→apex −0.1→下降 +16.4・**加速度 +1.1/frame²（Y 位置の 2 階差分と一致＝重力）**。down-positive 規約（上昇で負）。→ **rollback 用垂直物理状態 = 位置(+0x30)＋速度(+0x80)＋grounded(+0x78) で完全**（速度は位置の 1 階微分・積分整合は sparse dump 近似・密データで精査可）。
  - **+0x10 = action/state フラグ**: P1 0x1e51450／P2 0x1e5153c。grounded 0(P1)/1(P2)→airborne 0x00090000/0x00090001（bit12/15＋bit0 player 差）。
  - **+0x68/+0x70 = rdram pointer**: P1 +0x68=0x00aaf9ec/+0x70=0x01275dbc・P2 +0x68=0x00ab1a0c/+0x70=0x01b1060c（+0x68 は 0x00aaxxxx＝health 近傍 pointer・health 連動候補・secondary）。
  - **units/scale（残・secondary）**: jump height 190 units・vy 初期 −11.1・accel 1.1/frame²・airtime ~34 frame（apex ~17 frame）。px 換算は sprite anchor 信頼性限界で未確定（world x scale undecidable と同系統）。**semantic state 抽出（save/restore）には raw 値で十分＝units は解釈用のみ（rollback ブロックでない）**。
  - **結論**: **field 級 y は「entity 構造体 +0x30（per-player・決定論住所・world-y 物理・速度 +0x80・grounded flag +0x78 付き」として完全確定**。jump flag 缺口も entity 構造体 +0x78 で解決（per-player grounded flag）。残るは units/scale（解釈用・secondary）と七星 lamp（ユーザー保留）のみ。
- **match timer rdram address 特定（確定・`0x0030B2BC` u8 秒カウントダウン・三重証拠）**: dump スキャン（`step2_timer_scan.py`・globals 領域 0x00300000-0x00320000＋health/HUD 領域・単調減少＋R²>0.9 フィルタ）で **globals 側の唯一候補 `0x0030B2BC`**（health/HUD 領域は候補 0）。系列 [68,66,65,64,64,48,47,47,…,45,45] が **HUD capture と 3 点完全一致**（f7000=68／f8215=47／f8345=45・capture_f7000/f8215/f8345.png 視認）＋slope −0.0168（≈1/60 frame＝1 秒/60 フレーム）＋R²=0.9990。**Ghidra TimerRefTrace（headless・参照のみ）: 0x30b2bc への参照 3 件すべて `FUN_00129320` 内＝READ `lw v1,0xc(s0)`＋WRITE `_sw`/`sw s6,0xc(s0)`＝read-modify-write カウントダウンパターン**。**三重証拠（dump 減少＋HUD 3 点一致＋Ghidra RMW）で timer = `0x0030B2BC`（u8 秒・FUN_00129320 更新）確定**。推測ではない（値変化＋独立証拠一致）。
- **entity 水平方向確定（hwalk 最小測定・`step2_hwalk_run.ps1`＋`step2_hwalk_analyze.py`・歩行中連続 dump 6500-6520）**: v5 dump は歩行区間（RIGHT 6500-6650）内に dump 無しで水平速度／前フレーム X が判別不能 → **最小測定**（state restore 4400＋P1 RIGHT 6500-6650＋連続 dump 6500-6520・P2 は START のみ対照・exit 0・27 dump）。**結果**: **X=+0x2c**（歩行 480→528・**+3.0000/frame 一定**・起動 5 frame 後から移動）／**前フレーム X=+0x34**（歩行中 1 フレーム遅延＝X[f-1]・静止時は現値と等しい＝v5 スキャンで「X 重複」に見えたのは静止時のみ）／**水平速度=+0x7c**（f32・静止 0・歩行 3.0）。**Y と対称レイアウト確定: X（+0x2c 現位置/+0x34 前位置/+0x7c 速度）・Y（+0x30 現位置/+0x38 前位置/+0x80 速度）**。**P2 対照（歩行なし）= X 定数 800・速度・前位置とも変化なし（+0x5c カウンタのみ）→ P1 の変化は歩行起因と確認**。歩行速度 +3.0/frame・総変位 480→816.5=+336.5≈112 frame×3.0 整合（RIGHT 150 frame−起動 5−減速）。
- **units/scale（解釈用 secondary・未確定維持）**: raw 力学は確定（X 速度 3/frame・Y 速度初期 −11.1・重力 1.1/frame²・歩行等速・ジャンプ高さ 190 units）。**px 換算は未確定**（sprite px anchor 信頼性限界・world x scale undecidable と同系統）。**save/restore は raw 値で十分＝units は解釈用のみ（rollback ブロックでない）**。**七星 lamp は保留維持**（ユーザー指示）。既定化・方針変更は行わない。
- **.114 online seat blocker 本診断（root cause 特定・2026-12-18・blocker は環境制約として残置）**: 事前確認 PASS（.114 host gate recording=False・free 26.7GB・.114 GS dll/resources/python/firewall 25500-25501 あり・dev tree exe sidecar manifest flagcheck PASS＝gate RELEASE_OK）。**seat1(.104・release-ltcg・peer .114:25501)＋seat2(.114・dev exe・peer .104:25500) 同時起動 run**: seat1 は session started（`peer=192.168.2.114:25501`・delta-save ON）後 **`waitForPeerSync: timeout after 90000ms (peer never reached RUNNING)`＋`loop end frames=6501 inBattle=0`** で自己終了（exit 0）＝peer 未接続・対戦未到達。**seat2 は runner が headless で GLFW window 作成直後に abort**: フォアグラウンド完全出力で `launch-runner: operation=run result=failure exit= fail_at=runner`・out log 572B は `WARNING: GLFW: Failed to determine Monitor to center Window` で終端・**stderr 空**・12/15 stale log と同一内容＝常時同箇所失敗。**原因＝headless .114 に表示 window が無く runner が window 作成で abort（空 stderr のため「サイレント終了」に見えた）**。接続待ち／引数／ポート／firewall ではなく **runner 側 headless 表示制約**。**harness/launcher 側最小修正では解消不能**（virtual display／インタラクティブセッション or headless runner mode のコード/方針変更＝ユーザー判断）。判定 exe／正典 release exe 非上書き・録画プロセス非接触維持。対戦到達は独立証拠（seat1 session＋seat2 window-abort）で判定（フラグ単独不使用）。
- **todo stale**: 再確認＝なし。

### f140714 後続: +0x18/+0x5c/+0x68/+0x70 絞り込み＋.114 cross-host 再実行（2026-12-18・オフライン／静的のみ・runner 変更なし・field 確定なし）

- **解析**: `tools/analysis/entity_candidate_narrow_scan.py`（docs/ai/tmp/step2_18_5c_ptr_scan.py から工具化）＋出力 `docs/ai/tmp/step2_18_5c_ptr_scan_out.txt`（v5 dump 全 23 frame）＋Ghidra `entity_base_trace`（FUN_001cd480／FUN_0013ab40／FUN_001cdbe0）静的照合。結果は `reference/semantic-state-mapping.md` **補足 14v** に根拠／未確認分離で記録（補足 14u の blind spot 3 bullet を supersede）。
- **要点**: **+0x5c** = per-frame 条件付き tick counter（単位=frame・hit landing／jump start／landing で reset・位置/速度 accumulator ではない・「i32 負域」は u32 誤読 artifact）／**+0x18** = chunky な per-player event counter（per-frame でない・距離/速度/hp/input duration 比例でない・意味・単位未確認）／**+0x68/+0x70** = per-player per-phase substructure pointer（idle/press/airborne/landing の 4 variant・nested pointer・target content は phase 内 stable・raw pointer は instance 間非移植 → indirect capture = 指先 content 保存または phase id＋base 再導出・target 意味未確認）。
- **.114 cross-host 再実行（使用）**: precheck PASS（cpu 0%・recording=False・free 26.7GB・next recording 881 分先・python あり）→ `C:\Build\hokuto_xcheck` に dump 23 件＋スクリプトコピー・py 実行・出力 diff = dump-dir 行のみ＝**identical**（cross-host 再現性確認）。録画プロセス非接触・判定 exe 非上書き・build/probe なし。.114 側 scratch コピー（dump 736MB）は `C:\Build\hokuto_xcheck` に保全（削除は別判断）。
- **units/scale secondary・七星 lamp 保留維持（変更なし）**。field 確定（+0x18/+0x5c/+0x68/+0x70 の意味）には runtime 証拠（write-trace／GPR logging）要＝別判断。

### f140714 後続 4 項目: +0x68/+0x70 bounded 実測＋+0x5c gating/+0x18 writer 静的深掘り＋性能感度＋.114（2026-12-18・オフライン dump／静的解析のみ・runner 変更なし・probe/build なし・field 意味確定なし）

- **Task 1（+0x68/+0x70 bounded capture）**: 5 variant（entry/idle/press/air/land）per-player pointer 値・head window ≥4096B phase 内 stable（idle multi-frame 7+8+14 frame／airborne 3 frame／press/landing/entry single-sample＝未計測）・nested depth=2 hop（+0x68 depth1=ELF-static 0x001F-0x0020xxxx・data 0x27BDFFxx／+0x70 depth1=per-player heap・data 0x00080005）。**+0x68 depth1 は idle/press/air/land で P1/P2 同一 address・content diff=0（player 横断 shared slot）・entry のみ per-player**／+0x68 head template 共有（prefix 1320-1496B＋diff 413B 一定・entry は prefix=0）／+0x70 head cross-player 共有なし（prefix=0）・depth1 content 部分的共有（prefix 4-20・diff 4-120/256）。long-range: idle pair 再出現 content ID（canonical slot 永続）。保存量 ceiling: scheme (a) observed 43,520 B/player（window-cap・sparse caveat・sharing/delta で削減）／scheme (b) action id＋決定論的 base（導出則確定・後述）＝content 追加 0 だが load 時 heap 再構築前提（template static 性未確認）。**方式決定はしない**。
- **Task 2（+0x5c gating／+0x18 writer／導出則・静的＋dump 照合）**: increment 鎖確定（driver FUN_001cd000 → FUN_001cd480 → FUN_001cd640 mode word gate ∧ slot timer gate）。gate query 身元 raw-disasm 確定（**P=[0x2FC490]=0x00A8DEA0**・FUN_001b5ec0=[P+0x24C]・FUN_001b5e70=[P+0x254]>0・FUN_001b6650=byte[P+2]≠0?1:[0x308978]&2・slot ptr table=[0x2FC508+idx*4]・timer A=short[slot+0xF2]・timer B=short[slot+0x10C]・type_entry=DAT_0030BA48+idx*0x40 hash 決定論的）。dump 照合: 全 battle frame で mode=0x0FFF・+0x08 b0/b1/b2=1・+0x20 bit=0・gE70=0・timer A/B=0・pend=-1 → **全 gate pass**（walk 0.3/frame の block 元は sample 間の slot timer・specific query は runtime 要）。reset 側確定（transition FUN_00280e50 callers×265／spawn FUN_001ce2d0 callers×392／init FUN_001cfd40・hit ~7125 reset 観測）。**+0x18 = [P+0x24C] の transition 時点 snapshot**（±1-3・phase 内 freeze・event jump・gF18 単位未確定）。**+0x68 導出則 42/42 MATCH**: `+0x68 = *(*(rec+0x64)+4) + u16(rec+0x12)*0x10`・action id 対応 idle=0/press=8/air=9/land=11/entry=97(P1)/231(P2)・per-player base 差=type_entry 差（type=0/1）。+0x70 導出則 static 確定（`*(type_sub+0x40+action*4)`・bounds 付・dump 直接照合は type_sub 未特定で未実施）。**14v 訂正**: FUN_00208270 条件 !=0 → ==0（increment は slot timer 非活性時）。
- **Task 3（性能感度）**: `tasks/2026-12-17-post-c1-step-prof-probe.md` に記録済（battle window 16,495 frame・dispatch+idle point 4.83-4.85ms/F・range [3.61,5.31]・share [57.7%,85.0%]・dominant 結論堅牢・分割優先順位 P1-P4・旧 12.7K/frame は分母 15500 基準で訂正 11.9K/frame）。**[2026-12-18 再計算検証・`tools/analysis/p1_p3_bound_recompute.py`・read-only]**: range [3.61,5.31]/width 1.70/share [57.7%,85.0%]/**point 4.83 再現 PASS**（c1b1 実測 iopFlush 0.4723 基準・RPC 0.0346/tgs 0.9086 訂正値使用でも 4.8335→4.83）。point 中間値 4.85 は旧 RPC 0.0368（分母 15500・post-c1:67 訂正前基準）→ 訂正 RPC 0.0346（分母 16495・post-c1:70）適用後 midpoint point = **4.856 → point 範囲 4.83-4.86**（delta 0.006・記録側更新）。P3 iopFlush [0,0.708] width 0.708 再現 PASS（c1b1 calls/frame 472.31×1.5µs 上限・probe 基準では 0.702・avg_us=0 run）。
- **Task 4（.114）**: precheck PASS（cpu 0%・recording=False・free 26,717MB・next recording 858 分先）＋dump 同一性（3 件 SHA256 一致）＋cross-host 実行（bounded diff=2 行 dir 行のみ／crossvariant diff=0＝**identical**）。録画非接触・判定 exe 非上書き。
- **記録**: `reference/semantic-state-mapping.md` **補足 14w**（Task 1＋Task ・根拠／runtime 要／未確認の分離・14v supersede/refine＋訂正マーカー）。詳細は 14w を正典とする。
- **units/scale secondary・七星 lamp 保留維持・field 意味確定しない・方式決定しない（変更なし）**。runtime 証拠（walk gating specific query／+0x18 other writer／write-trace）は別判断。

### 後続 5 項目: scheme(b) 前提検証＋type_sub 特定＋413B 分類＋gF18/timer writer＋boot バイアス probe 設計＋.114（2026-12-18・オフライン dump／静的解析／.114 cross-host のみ・runner 変更なし・probe/build なし・field 意味確定なし・方式決定なし）

- **Task 1（scheme(b) 前提＋type_sub 特定）**: type_entry を hash key で特定 → type_sub=\*(type_entry+0x34)（P1 0x012759E0／P2 0x01B10200）→ **+0x70 導出則 `\*(type_sub+0x40+action*4)` の dump 直接照合 21/21 MATCH（P1/P2）**（14w「type_sub 未特定→照合未実施」解消）。**【訂正 14w】** type table は **heap**（base=[0x30BA48]=0x01E47E80・ELF static でない）／**rec+0x64 ≠ \*(type_entry+0x10) MISMATCH（両 player）** → **+0x68 は (type,action) 経由で現行 type table から再導出不能＝scheme(b)「+0x68 追加 0」前提は崩壊**（rec+0x64/state_base 4B 保存要・+0x70 のみ再導出可）。**full snapshot=rdram 全体直列化**（`runner_sources/runner/state_dump.cpp` writeGameState → heap＋BSS byte 単位復元 → 再導出不要・scheme(b) 再導出は semantic/partial load のみ relevant）。**slot struct builder=FUN_0020d4c0←FUN_00123020 初期化**（FUN_0011f210 heap 0x2020B×2・[0x2FC508] pointer table）。type table base の書き込み元は未特定（未確認）。
- **Task 2（安定性＋413B 分類）**: press/landing/entry は **single-sample 確定**（dump 内に同 variant 他 frame 無し・拡張不能）。**413B diff=per-player**（P1 idle vs P2 idle common_prefix 1496B＋diff offset 1496-3870 散在）／**別 phase は prefix=0**（per-phase・press/air/land は combat template 共有 prefix=1）。
- **Task 3（gF18/timer writer→runtime query 最小化）**: **gF18=[P+0x24C] 単位=frame counter**（FUN_001b4460 が gate 通過 frame 毎 increment・FUN_001b6ea0 が reset 0/300）。**timer A(+0xF2)=event-driven**（FUN_00131d40←FUN_00131650 が action event で 0xc 設定）。**timer B(+0x10C)=per-frame decrement**（FUN_002067b0 clamp 0・request-driven 設定は FUN_001b4460 経由 P+0x210 代入/P+0x20c 加算）。+0x254=timer B decrement まで frame 数。→ **specific query は「walk frame（dump 間）で timer A/B どちらが >0 か」に収斂**（per-frame timer log 要・write-trace は +0xF2/+0x10C に絞込）。
- **Task 4（boot バイアス・性能側）**: frame_prof は **単一 cumulative dump のみ** → **point 推定不能**。bound（R_battle≥R_boot 仮定）battle-only transfer+GS ∈ **[0.909,1.212] ms/F**。**P1+P2 probe 設計具体化**（P2=最安: battle entry で既存 cumulative snapshot・P1=新規 timing: eeScheduler->run＋dispatchGuestBranch phase 境界・env 既定 OFF・**【訂正】7799 は runGapTest STEP loop であり main loop でない**）。詳細は `tasks/2026-12-17-post-c1-step-prof-probe.md`。
- **Task 5（.114）**: precheck PASS（cpu 1%・recording=False・free 26730MB・next recording 812 分先）＋**cross-host 再実行 identical**（`step2_type_sub_verify2_114.py` → +0x70 21/21・rec+0x64 MISMATCH・bounds 231/243 = .104 と完全一致）。録画非接触・判定 exe 非上書き。
- **記録**: `reference/semantic-state-mapping.md` **補足 14x**（5 項目・根拠／runtime 要／未確認の分離・14w 訂正マーカー）。詳細は 14x を正典とする。
- **field 意味確定しない・scheme(a)/(b) 採用しない・runner 変更/probe/build/既定化 なし・units/scale secondary・七星 lamp 保留（変更なし）**。runtime 証拠（walk timer specific query／rec+0x64 乖離原因／type table base 書き込み元）は別判断。

### 後続 7 項目: 自律オフライン解析（scheme 定量化＋rec+0x64 追跡＋portability＋timer log 設計＋性能定量化＋.114）（2026-12-18・オフライン dump／静的解析／.114 cross-host のみ・runner 変更なし・probe/build なし・field 意味確定なし・scheme 採用なし）

- **項目1（scheme(a)/(b) 比較表）**: scheme(b) 訂正を定量化 — 最小 **4B**（+0x68 state base・rec+0x64 ≠ type table +0x10 → 再導出不能）。+0x70 は 0B（再導出可・21/21）。scheme(a) は上限 43,520B/player。比較表（保存量／load時再構築前提／成立条件／堅牢性／full snapshot 関係／portability）は **mapping 補足 14y 項目1**。**採用決定はしない**（ユーザー判断・template static 性未確認）。
- **項目2（rec+0x64 乖離＋type table base 追跡）**: spawn `rec+0x64=*(type_entry+0x10)` 確定（instance vtable +0x0=enter callback／+0x4=state base）。rec+0x64 は **116 writers**（乖離の静的切り分け不能）。type table base [0x30BA48] 書き込み元は **未特定**（access pattern 不明・静的 dead end）。乖離証拠: dump rec+0x64 は有効 state base、現行 type table +0x10 struct は +4=0（無効）→ type table が spawn 後再初期化／rehash された仮説（未確認）。**最小 runtime ログ設計完成**（offset／timing／判定条件・probe 未実施）。詳細 mapping 14y 項目2。
- **項目3（cross-instance portability）**: **v5 ≡ step2_Ph（同一 asset/config battle）一致** — type table base/keys/sub/content 同一・record address 同一・pointer 値同一（p64/p68/p70）→ **決定論的 heap（移植）**。lp_v3/14h は pre-battle/非battle（empty/garbage）で比較不能。lp_v3 heap base 相違（0x00ABF720）→ config 依存で変動しうる。**2P portability は同一 config で確認**（v5/Ph とも 2P で一致）；cross-machine 未検証。詳細 mapping 14y 項目3。
- **項目4（timer A/B 判別可能性）**: v5 variant＋**hwalk per-frame（6501-6520）** slot timer A/B = **全 frame 0** → **offline 判別不能**（14w「inter-sample timer」仮説は既存データで未確認）。**per-frame timer log 最小設計完成**（frame 範囲／出力形式／判定式: stall∧timerA>0→A gating・stall∧timerB>0→B gating・stall∧両0→timer A/B ではない）。**probe 実施しない**。詳細 mapping 14y 項目4。
- **項目5（性能定量化）**: P2 bound（battle-only transfer+GS [0.909,1.212]・width 0.303）≈ 0.35ms shortfall の 86% → shortfall 帰属には P2 point snapshot＋P1（dispatch vs idle・band 1.70）が要る。詳細は `tasks/2026-12-17-post-c1-step-prof-probe.md` 項目5 節。
- **項目6（.114）**: precheck PASS（cpu 1%・recording=False・free 26726MB・next recording 799 分先）＋**cross-host portability/timer 読取 identical**（`portability_timer_check_114.py` → v5 type table/record/timer = .104 一致）。録画非接触・判定 exe 非上書き。
- **項目7（整合＋commit/push）**: 正典入口整合チェック＋対象明示ステージ＋commit/push 同時＋報告（完了／総数＋判断待ち推奨）。
- **field 意味確定しない・scheme(a)/(b) 採用しない・runner 変更/probe/build/既定化 なし・units/scale secondary・七星 lamp 保留（変更なし）**。runtime 証拠（rec+0x64 乖離 write-trace／type table base 書き込み元／per-frame timer log／template static 性）は別判断。

### 後続 6 項目設計（項目1-2）: runtime 証拠統合ログ＋semantic state 構造体 実装可能仕様（2026-12-18・設計のみ・probe/コード変更/runner 変更/実装着手なし）

#### 項目1 — runtime 証拠取得の統合設計（最小 run で証拠 4 項目 E1-E4 を同時判定）

**証拠項目（統合・14x/14y の runtime 要項目から）**:
- **E1 rec+0x64 乖離原因**: spawn 後、rec+0x64（offset 0x64）を変更する writer はどれか（or type table +0x10 が変化するか）。（14y: 116 writers・静的切り分け不能）
- **E2 type table base [0x30BA48] 書き込み元**: いつ／誰が書くか。（14y: access pattern 不明・静的 dead end）
- **E3 timer A/B walk gating**: walk 中に tick を block する timer（>0）はどれか。（14y: 全 dump timer=0・offline 判別不能）
- **E4 template static 性**: type table＋state table template が static／再構築可能か（scheme(b) 成立条件）。（14y: 未確認）

**単一 run 統合（最小 run 数）**: battle run 1 本で 4 計装同時（env `PS2X_SEMANTIC_EVIDENCE=1`・既定 OFF）。E2 は init/boot phase 要: run が StateLoadAt（asset load）を使う場合 [0x30BA48] は load 時に書かれる可能性 → 最早期から計装；捕捉しなければ **cold boot run +1**。→ **最小 1 run（E1/E3/E4＋E2 load 捕捉時）／1-2 run（E2 cold boot 追加時）**。

**ログ内容**:
- E1（write-trace）: rec+0x64 書込時 `[ev1] f=<frame> player rec+0x64=0x<val> caller_pc=0x<pc> *(type_entry+0x10)=0x<val>`；＋ 1/61 sampling で現行 rec+0x64＋*(type_entry[0/1]+0x10)。
- E2（write-trace）: [0x30BA48] 書込時 `[ev2] f=<frame> [0x30BA48]=0x<val> caller_pc=0x<pc>`（init phase）。
- E3（per-frame）: `[ev3] f=<frame> s0[A B] s1[A B] P1[act tick] P2[act tick]`（項目4 形式・slot=[0x2FC508]→+0xF2/+0x10C）。
- E4（per-frame or 1/61）: `[ev4] f=<frame> type_sig=<hash type_entry[0/1] key/sub/sub_act head> state_sig=<hash +0x68 指先 head 64B>`（template 署名）。

**env ゲート／OFF 時不変**: `PS2X_SEMANTIC_EVIDENCE=1` で有効；unset/0 → 全計装 inert（読取/log/atomics 無し）→ 既定挙動不変（ScopedNs/stepDeep と同 pattern）。OFF 時不変確認: OFF で run し state hash を既存 baseline と比較（一致必須）。

**overhead 見積り**: E1/E2 write-trace＝rare（spawn/init）→ 小。E3 per-frame＝4 u16 読取＋1 log 行 ≈ 1-5µs/frame × 22000 = 22-110ms 総（step 6.249ms/frame の <0.1%）。E4 署名＝~100B/frame hash ≈ 0.5µs/frame（1/61 なら更少）。**合計 <0.1-0.5% of step（rdtsc 不要）**。ログ量 ~1.5MB/run（E3 22000 行×60B＋E4/E1/E2 少）。

**決定論ゲート**: 計装は read-only 観測（guest state 書込なし）。ゲート＝evidence ON run の state hash（ramHash/ctxHash）が OFF baseline と一致（DETERMINISTIC）；不一致 → 計装が実行に影響（使用前に fix）。既存 probe と同一の nonimpedance ゲート。

**成功／失敗判定証拠**:
- E1 成功: write-trace が rec+0x64 を ≠ *(type_entry+0x10) に書く PC を特定、or type table +0x10 変化を特定。失敗: writer 不能 → rec+0x64 struct content trace へ拡張。
- E2 成功: [0x30BA48] 書込 timing（init）＋値を捕捉。失敗: 書込なし（state load が設定）→ cold boot run or state load trace。
- E3 成功: timer A/B >0 が tick stall frame と相関 → gating 特定。失敗: stall 全 frame timer=0 → gating は timer A/B ではない（+0x254／FUN_001b6650 へ拡張）。
- E4 成功: template 署名が battle 中 stable → scheme(b) template 条件支持。失敗: 署名変化 → template 動的（scheme(b) さら崩壊）。

**切り戻し**: env-gated probe-only；judgment build 前に計装除去（SAVE_PROFILE/STEP_DEEP 同方針）。roll back＝計装除去（恒久変更なし）。env 既定 OFF → 判定 run 无影響。

**.114 適用可否**: E1-E4 は非性能（観測）→ .114 適用可（headless relay・2026-12-16 並行方針: 非性能検証は .114）。条件: (a) .114 precheck（録画非接触）；(b) 判定 exe 非上書き → 別 probe build；(c) 決定論ゲートは .114 実行可（再現性）。.104 runner 直列（local 1 本）→ evidence run は .114 並行可。

**所要 run 数と時間見積り**: probe build（増分 ~2-5 分）＋統合 run 1 本（~270s・22000 frame）＋ゲート比較＝**~15-25 分**（1 run）。E2 cold boot 追加時: **+~10-15 分**（1-2 run 計 ~20-35 分）。.114 cross-host（optional）: +~15-25 分。

#### 項目2 — semantic state 構造体 実装可能仕様（実装着手時そのまま使える粒度・runner 変更/実装着手なし）

**確定 field（capture/restore 対象）**: 位置 X(+0x2c)/prevX(+0x34)/velX(+0x7c)・Y(+0x30)/prevY(+0x38)/velY(+0x80)・grounded(+0x78 bit0)・action(+0x10/+0x12)・type(+0x04 u16)・gender(+0x0C bit0・type_entry hash key 決定)。**[2026-12-18 監査補足] round timer `0x0030B2BC`（u8・guest static・battle 中単調減少 68→45）＋ health P1 `0x00AAED58` / P2 `0x00AB0D78`（u8・+0x68 band instance band）を追加** — 既存確定一覧（mapping line 630＋`tools/analysis/semantic_state_offline_verify.py` TIMER/HP1/HP2・semantic hash 入力に既包含）への漏れ → 整合。action +0x12（u16 variant id・scheme(b)・mapping:741）⊂ +0x10 u32（script hash は u32@+0x10 で両方覆盖）。

**機構確定・意味未確定 field（raw capture・解釈しない）**: +0x18（gF18 snapshot）・+0x5C（tick）・+0x64（instance vtable pointer）・+0x68（state table pointer）・+0x70（phase substructure pointer）。意味確定は別判断（runtime 証拠 E1-E4）。capture＝raw bytes（安全）・restore＝raw 書戻し（round-trip）。

**capture 範囲（per player）**: entity record **236B 全**（最安全・未確定 field 含む）or 最小 subset（確定＋機構 field）。pointer 指先: +0x64 struct（instance vtable +0x0 callback/+0x4 state base）・+0x68 指先（state table head）・type_sub(+0x34) action table・type_entry — semantic 依存（pointer 有効性）。**template（type table/state table 共有部分）は capture しない**（決定論的 heap v5≡Ph＋再構築可能 → 再導出/参照・14y 項目3）。**[2026-12-18 監査補足] (i) slot struct 追加**: [0x2FC508]/[0x2FC50C] pointer 先・0x2020B/player — 使用 offset **+0x7C（pending transition action）/+0x88/+0x8C（pending params）/+0xF2（timer A）/+0x10C（timer B）/+0x130（frame counter）**（mapping:788）を capture（E3 gating 観測＋rollback の pending transition/frame counter に必要・subset ~24B/player；full 0x2020B/player 選択でも 2P=16KB で KB級維持）。(ii) **template vs per-instance 明確化**: type_entry/type_sub/state table（type table・state table 共有部分・P1/P2 state_head 先頭 4 値同一を .114 検証済）= template → **capture せず再導出/参照**；per-instance 動 capture = **+0x64 struct content（8B・P1 0x00AB0CAC/P2 0x00AB2CCC per-player 住所）＋ health（0x00AAED58/0x00AB0D78）**。原文「type_sub action table・type_entry — semantic 依存」は本明確化に置換（template 項目は capture 対象外）。

**capture/restore 順序**: capture＝(1) record 236B → (2) per-instance 動 pointer 指先（+0x64 struct 動なら・entry 固有 content）。restore＝**(1) pointer 指先構造体を先（pointer 有効化）→ (2) record**。固定 address（決定論的 heap）→ restore＝同一 address 書込。構造体を record 参照より先。

**漏れ検出（semantic hash ∥ full crc 連言）**: checkpoint 毎に **semantic hash**（capture state: record＋per-instance pointer 指先から）と **full crc**（full rdram 32MB）を並行計算。**漏れ＝full crc が変わるが semantic hash が変わらない**（未 capture state 存在）。semantic restore（rollback）後: full crc' 再計算 — **合格＝full crc' == full snapshot restore 時 crc かつ semantic hash stable**。不一致 → 漏れ → full snapshot fallback。**[2026-12-18 監査補足] (i) semantic hash 入力＝capture 範囲自体**（record 236B 全＋slot 使用 offset＋TIMER/HP u8×3＋per-instance 指先 content）— hash は capture するものと一致させる（未 capture の template を hash に入れない）。既存 precedent: `semantic_state_offline_verify.py:51-59`（8 field u32＋TIMER/HP1/HP2 u8・sha256）／full crc precedent: 同 script zlib.crc32 32MB＋runner 内既存 r011Fnv1a ramHash（`EeScheduler.cpp:1133-1139`・PS2X_STATE_HASH 経路）流用可。(ii) 連言漏れ検出は実証済（mapping:630 blind spot: 確定 field 外 1bit 反転 → semantic hash 不変 ∧ full crc 変化）。(iii) **restore fidelity 合格条件明確化**: full crc' == snapshot full crc **かつ semantic hash' == snapshot semantic hash**（原文「semantic hash stable」→ snapshot hash との一致に明確化）。(iv) 周期 full snapshot の間隔 N＝実装 parameter（未決定・implementation 判断へ引き継ぎ）。

**full snapshot fallback**: semantic capture を主とし、**full rdram snapshot（32MB）を周期安全網**（N frame 毎 or 漏れ検出時）。desync 検出（semantic hash ∥ full crc 不一致）時 rollback は full snapshotへ復元。目標＝KB級主＋full snapshot 安全網で漏れ保険（semantic task §目的「KB級抽出＋漏れ検出＋安全網で実対戦 desync しない水準」）。

**env ゲート**: `PS2X_SEMANTIC_STATE=1` で有効；既定 OFF（＝full snapshot 挙動・不変）。OFF 時 semantic 計装 inert（項目1 と同 pattern）。

**受入テストと合格条件**（実装受入ゲート）:
- テスト: localplay 2P run（v5 シナリオ）semantic capture ON＋rollback/再実行。
- **(a) 決定論**: semantic hash が rollback 再実行で stable（同一 state → 同一 hash）。
- **(b) 漏れなし**: semantic hash ∥ full crc 連言 — full crc が変わり semantic hash が不変の frame 無し；semantic restore 後 full crc が full snapshot restore と一致。
- **(c) desync なし**: semantic state で実 2P 対戦が desync しない（seat 間 checksum 一致）。
- **(d) KB級**: semantic capture ≪ 32MB（目標 KB級；2 record×236B＋per-instance 指先 ≈ 数 KB）。
- **(e) OFF 時不変**: env OFF → state hash が full snapshot baseline と一致（不変）。
- 5 条件全て PASS＝実装受入。いずれか失敗 → fix or full snapshot fallback。

#### 項目2（第四批具体化）— full-slot 主計画候補 仕様（設計のみ・実装着手/scheme 採用決定なし）

第三批／第四批 cross-frame 定量（full-slot は subset が欠落する in-band 1–81B を capture・in-band 漏れ発火 subset 9/9→full-slot 0/9）を受け、full-slot（16,947B）を主計画候補として具体化。**scheme 採用（full-slot vs subset vs (a)/(b)）・実装着手は決定しない** — 承認後そのまま着手できる粒度の仕様材料。

**capture レイアウト（11 seg・16,947B 内訳・round-trip 検証済・`semantic_roundtrip_verify.py` build_capture full_slot=True）**:

| seg | 数 | サイズ | 住所／内容 |
|---|---|---|---|
| slotptr | 2 | 8B | [0x2FC508]/[0x2FC50C]（band base pointer・各 4B） |
| slot band | 2 | 16,448B | sp0=0x00AAECC0／sp1=0x00AB0CE0 → 各 0x2020B（per-player instance band・used offset +0x7C/+0x88/+0x8C/+0xF2/+0x10C/+0x130・health +0x98・p64 struct +0x1FEC・state_head +0xD2C・band_rest を全量覆盖） |
| timer | 1 | 1B | 0x0030B2BC（round timer u8） |
| health | 2 | 2B | 0x00AAED58/0x00AB0D78（u8・band 内） |
| p64 struct | 2 | 16B | rec+0x64 値住所（P1 0x00AB0CAC／P2 0x00AB2CCC・各 8B・band 内） |
| record | 2 | 472B | 0x01E51440/0x01E5152C（各 236B・entity record 全量） |
| **計** | **11** | **16,947B** | unique 覆盖 16,929B（health/p64 は band 内・18B 重複） |

**restore 順序（structures-first・固定 address・決定論的 heap v5≡Ph）**: (1) slotptr（band base pointer）→ (2) slot band 0x2020×2（instance band 全量・health/p64/state_head/used 含む）→ (3) timer → (4) record 236×2。band を record の前に（pointer 指先構造体を先に有効化）。restore＝同一 address 書込。

**semantic hash 入力範囲**: ＝ full-slot capture セット（record 236×2＋slot band 0x2020×2＋timer 1＋slotptr 8；health/p64 は band 内）。sha256 over 連結 capture bytes（precedent: `semantic_roundtrip_verify.py:98-99`／`semantic_state_offline_verify.py:51-59`）。hash 入力は capture 範囲と一致（未 capture の template／outside bone を入れない）。

**漏れ連言と full snapshot fallback 発火条件**:
- 連言（漏れ検出）: checkpoint 毎に semantic hash（full-slot capture セット）∥ full crc（32MB rdram）。**漏れ＝full crc 変化 ∧ semantic hash 不変**（capture 外 state 変化）。full-slot では in-band state（band_rest 1–81B）を capture → in-band 変化は semantic hash を変化させ検出（漏れでない）→ **in-band 漏れ発火 0/9**（subset は 9/9）。outside（bone/secondary 0x01E76xxx＋non-state）は非 capture → outside 変化で連言発火（9/9・両計画同一）。
- restore fidelity 合格条件: semantic restore 後 **full crc' == snapshot full crc ∧ semantic hash' == snapshot semantic hash**。不一致 → 漏れ → full snapshot fallback。
- full snapshot fallback トリガー: (i) restore fidelity 失敗（full crc' != snapshot crc）、(ii) desync 検出（seat 間 checksum 不一致）、(iii) 周期 N frame（D3 推奨 N≥300＋漏れトリガー・amortized ~0.011 ms/F）。fallback 時 full rdram snapshot（32MB）から復元。
- **設計論点（項目1・ここでは決定しない）**: outside bone/secondary（143,489–960,031B/pair）は毎 frame 変化する → semantic hash が outside を除外すると、outside 変化で連言が発火する。実 rollback（決定論的再導出）では bone は entity state から同一再導出 → full crc 一致 → 発火しない **だがこの前提は実装時検証要**（E1-E4/rollback test）。bone が決定論的に再導出されないなら連言発火 → fallback（安全だがコスト大）。outside bone を semantic hash に含めるか再導出許容とするかは実装判断へ引き継ぎ（scheme 採用決定はしない）。

**env ゲート（既定 OFF）**: `PS2X_SEMANTIC_STATE=1` で有効；既定 OFF（＝full snapshot 挙動・不変）。OFF 時 semantic 計装 inert（項目1 E1-E4 と同 pattern）。OFF 時不変確認: OFF で run し state hash を既存 baseline と比較（一致必須）。

**決定論ゲート**: 計装は read-only 観測（guest state 書込なし）。ゲート＝evidence ON run の state hash（ramHash/ctxHash）が OFF baseline と一致（DETERMINISTIC）；不一致 → 計装が実行に影響（使用前に fix）。既存 probe と同一の nonimpedance ゲート。

**受入条件（実装受入ゲート・full-slot）**: テスト＝localplay 2P run（v5 シナリオ）semantic capture ON＋rollback/再実行。(a) 決定論: semantic hash が rollback 再実行で stable。(b) 漏れなし: 連言 — in-band で full crc 変化 ∧ semantic hash 不変の frame 無し；semantic restore 後 full crc' == full snapshot restore crc ∧ semantic hash' == snapshot hash。(c) desync なし: 実 2P 対戦が desync しない（seat 間 checksum 一致）。(d) KB級: full-slot 16,947B ≪ 32MB（0.05%・KB級 ✓）。(e) OFF 時不変: env OFF → state hash が full snapshot baseline と一致。5 条件全て PASS＝実装受入。

**subset 案との比較（サイズ・漏れ頻度・memcpy/hash コスト解析的見積り）**:

| 項目 | subset（539B・21seg） | full-slot（16,947B・11seg） |
|---|---|---|
| capture サイズ | 539B | 16,947B（unique 16,929B） |
| in-band 漏れ発火 | 9/9（band_rest 1–81B 欠落） | 0/9（band 全量 capture） |
| outside 漏れ発火 | 9/9（bone） | 9/9（bone） |
| memcpy/checkpoint | ~0.05µs（539B @~10GB/s） | ~1.7µs（16,947B @~10GB/s） |
| semantic hash | ~0.3–0.5µs（539B sha256 @~1-2GB/s） | ~8–17µs（16,947B sha256） |
| full crc（32MB・両計画同一） | dominant（checkpoint 毎・ms級） | dominant（同一） |
| in-band state リスク | band_rest stale → desync リスク | なし（band 全量 capture） |

- コスト結論: full-slot の subset 比追加コスト＝semantic hash +~8–16µs＋memcpy +~1.6µs／checkpoint＝**full rdram crc（dominant・両計画同一）比 <0.3%**・step 6.249ms/frame 比 ~0.03% → 無視可能。見返りに **in-band 漏れリスク除去（subset 9/9 → full-slot 0/9）**。
- **full-slot＝主計画候補**（per-player 主 semantic state 全量＋match timer を覆盖・KB級・in-band 漏れ 0）。subset＝次点（サイズ小だが in-band band_rest 1–81B 欠落 → 高頻度 fallback／desync リスク）。**ただし scheme 採用（full-slot vs subset vs (a)/(b)）は決定しない** — 判断材料；採用はユーザー判断＋実装検証（E1-E4/rollback test）へ引き継ぐ。

### 後続6項目 裏取り／監査／runbook（2026-12-18・オフライン／読み取り専用／.114 precheck FAIL→.104 相当実施＋延期記録・probe/コード変更/build/実装着手なし）

- **項目1 静的裏取り（E1-E4 設計 × 実ソース read-only 照合）**:
  - **一致確認**: env ゲート pattern（`ps2_frame_prof.h:36-49` ScopedNs inert／`:140-144` stepDeepEnabled cached getenv・usage `RPC.cpp:521-524`／`ps2_runtime.cpp:1939-1941`／`ps2_memory.cpp:29-34`）／state hash ramHash/ctxHash（`EeScheduler.cpp:25/44`・`:1133-1154`・launcher 既定 100 `launcher_win32.cpp:331`）／StateLoadAt（`main.cpp:673-681` PS2X_STATE_LOAD_AT/PATH・`:730-747` frame load→`runtime.loadState` 737・**rdram buffer swap→lpRdram refresh 740**）／runGapTest STEP loop ≠ main loop（`ps2_runtime.cpp:7637` runGapTest・`:7788-7799` STEP loop vs `run()`@4485→`eeScheduler->run()`@4529）／`dispatchGuestBranch`@1926／KI-42 write-trace facility 既存（`ps2_rdram_write_trace.cpp:292-306` gate/range・start `ps2_memory.cpp:390` rdram 確保後＝init 前・dump 結線済 `main.cpp:367/2742/2943/2964`）／offsets 全 dump readable（.104/.114）。
  - **訂正 C1（E1/E2 write-trace 機構）**: 設計「write-trace＝rare（spawn/init）→小」は KI-42 facility の粒度では不成立 — facility は **page 粒度 aggregation**（(page, RIP module offset) count＋first-instruction snapshot＋dirty-mark state・**frame stamp 無し**・linker /MAP で offline symbolize・heavy＝per-write trap＋single-step replay・header:20-33）。rec page 0x01E51000 は P1/P2 record（0x01E51440-0x01E51618）＋per-frame hot field（X/prevX/velX/Y/prevY/velY）共有 → full-run page trace は heavy（rare ではない）。window 制御（ResetWindow/SetWindowActive・header:37-43）は **runGapTest path のみ**（`ps2_runtime.cpp:7858/7911`）→ localplay path 配線要（判断点 D2）。**訂正: E1/E2 は sampling-first**（per-frame [0x30BA48]／rec+0x64／*(type_entry[0/1]+0x10) 値 sampling → onset frame＋which side 特定・cheaper）＋KI-42 は optional「who」follow-up（E2 RANGE=0x30ba48-0x30ba4c static page・hot 性低リスク。host loadState 書込も VEH trap 対象・frame 間＝replay 並発なし→header caveat の miss 条件に該当せず）。E1 rec page trace は既定 OFF（D2）。
  - **訂正 C2（E3/E4 挿入箇所 未記載→明記）**: localplay loop `main.cpp:691-770`（`PS2X_LOCAL_PLAY=1`・`:373/388`・モード優先 380）内で `runtime.step()`（`:755-759`）**直後**の frame 境界。guest 読取は `lpRdram` 経由（state load 時 `:740` refresh 済値を使用）。
  - **訂正 C3（build 所要）**: 設計「増分 ~2-5 分」は **ninja dev ツリー**の数値。release LTCG 実測 ~15-30 分（post-c1:42・probe_stepdeep_build pid 2108）。証拠 run は非性能 → **既定 ninja dev 増分**（~2-5 分・合計 ~15-30 分）／release route ~25-45 分（証拠を判定 exe で取る場合のみ・非必須）。runbook §1.6。
  - **補足（E2 本命候補）**: v5 recipe は **STATE_LOAD_AT=4400 使用**（`docs/ai/tmp/step2_localplay_test_run_v5.ps1:22`・asset `scratch/runs/vs2p/asset_4400_vs2p_p2.bin`）→ [0x30BA48] の「writer」第一候補は host loadState（timing 同定 = `[state-load] frame=` log `main.cpp:741`）。runbook §1.4/§1.5。
- **項目2 仕様自己整合検証（既存 dump＋既存スクリプト照合・結果記録）**:
  - **欠落発見→項目2 本文中に「監査補足」で訂正済**: (i) 確定 field 一覧に **round timer `0x0030B2BC`（u8）＋ health P1 `0x00AAED58`／P2 `0x00AB0D78`（u8）** が欠落 — 既存確定一覧（mapping:630）と `tools/analysis/semantic_state_offline_verify.py`（TIMER/HP1/HP2・semantic hash 入力 :56-58）に既包含だった → 追加。(ii) capture 範囲に **slot struct**（[0x2FC508]/[0x2FC50C]→+0x7c/+0x88/+0x8c/+0xf2/+0x10c/+0x130・mapping:788）が欠落（E3 gating＋rollback の pending transition/frame counter に必要）→ 追加（subset ~24B/player・full 0x2020B/player でも 2P=16KB で KB級）。(iii) **template vs per-instance pointer の曖昧さ**（「type_sub/type_entry — semantic 依存」vs「template は capture しない」）→ 明確化（type_entry/type_sub/state table = template・capture せず再導出/参照。per-instance 動 capture = +0x64 struct content 8B（P1 0x00AB0CAC/P2 0x00AB2CCC）＋health）。(iv) hash 入力＝capture 範囲自体（precedent: script:51-59・sha256 8 field u32＋TIMER/HP u8。runner 内 r011Fnv1a ramHash `EeScheduler.cpp:1133-1139` 流用可）／restore fidelity 合格＝full crc' == snapshot crc **かつ semantic hash' == snapshot hash**（「stable」を明確化）／周期 full snapshot 間隔 N＝実装 parameter（未決定・D3 引き継ぎ）。
  - **整合確認（矛盾なし）**: X/prevX/velX/Y/prevY/velY/grounded/action offset（script OFF dict＋mapping:598/615/805）／type+gender→key（mapping:789 `type|(gender&1)<<16`・dump P1 0/0→0x0・P2 1/1→0x10001 整合）／+0x18=gF18 snapshot（mapping:904）／+0x5c tick（mapping:804/805＋14y portability tick=347/763）／+0x64/+0x68/+0x70（mapping:804/827＋14x/14y）／action +0x12（u16 variant）⊂ +0x10 u32／KB級目標（2×236B＋8B×2＋slot subset <1KB・full slot 選択でも 16KB）／capture→restore 順序（固定 address・構造体先→record・整合）／漏れ検出連言（mapping:630 blind spot 実証＋本セッション .104 再実行で再現）。
  - **.104 再実行検証（2026-12-18・read-only）**: `semantic_state_offline_verify.py` = mapping:630 と整合（grounded/Y OK・action/health 変化点一致・health P2 7160 outlier→189 stable・漏れ連言再現: 確定 field 外 bit flip → semhash 不変 ∧ fullcrc 変化／確定 field P1+Y → semhash 変化）。**timer monotonic VIOLATION flag は既知の battle 開始 init（0→68@f7000・mapping:630「scenario 正常・field 定義違反でない」裁定済）**。`design_offsets_verify_104.py`（docs/ai/tmp）: 全 offset readable=True（E1-E4＋audit field: TIMER=68/HP1=192/HP2=192@7000・slot +0x7c=0xFFFFFFFF/+0x130=1338・mapping:788 整合・state_head P1/P2 先頭 4 値同一）。
- **項目3 runbook**: **`reference/semantic-evidence-probe-runbook.md` 新設** — E1-E4 実施＋性能 probe P2→P1→P3 を「承認後そのまま実行できる粒度」で文書化（事前確認チェックリスト/.114 precheck・録画非接触・判定 exe 非上書き/build 手順（nested commit・clean gate）・v5 recipe inline（env 一式＋P1 入力内容＋投入コマンド・tmp archive 後も再実行可）・sampling ログ形式・E 毎成功/失敗判定・決定論ゲート・切り戻し・所要時間・判断点 D1-D3・証拠 file:line 一覧）。**実施・build はしていない（ユーザー承認待ち）**。
- **項目4 整合監査**: 数値・判断待ち一覧・推奨の入口間照合 — **43,520B/413B/4B/0.303/86%/1.70/0.708/0.909-1.212/6.249 が mapping(740/949/956)/semantic task(900/919/923)/post-c1(86-96)/current-task.tsv(25-26)/decision-brief(3/108-111) で一致＝矛盾なし**。判断待ち一覧: semantic task Next Action (1)-(4) = decision-brief 項目11 11a-11d 一致／post-c1 Next Action（probe 実施可否）は decision-brief 項目9 参照＋runbook で追跡。所要時間「~15-35 分」（設計/decision-brief/tsv）vs runbook「~15-30 分（ninja dev route）」＝route 差で矛盾なし（release route ~25-45 分は runbook §1.6 に明記）。decision-brief 詳細参照に runbook pointer 追加（stale 解消）。memory-bank-guide 正典一覧に semantic-state-mapping＋runbook 未登録だった → 追加（検出性）。
- **項目5 .114**: precheck 05:49 JST PASS（cpu 1%・recording=False）→ design offsets verify 実行（E1-E4 readable=True）／**06:01 JST precheck FAIL**（EpgDataCap_Bon ×4 recording-active・verdict=DELAY-OR-RUN-ON-104）→ **拡張検証（audit field 追加版）は .104 相当で実施**（dump byte-identical 確認済・33,554,432B×24＋verify2_114 identical 実績 → transitive に有効）＋**拡張 .114 再実行は延期**（precheck PASS 時に再実施・録画プロセス非接触）。
- **未実施（判断待ちのまま）**: probe 実施／コード変更／build／既定化／field 意味確定／scheme 採用／semantic 構造体実装着手。runbook §1/§2 はユーザー承認待ち。

### 後続6項目（第二批）: .114 再precheck FAIL延期／round-trip検証／E1-E4 analyzer／P2再計算／D1-D3精査（2026-12-18・オフライン／読み取り専用／.114 接触なし・probe/コード変更/build/実装着手なし）

- **項目1 .114 再試行**: 06:10 JST 再precheck = **FAIL**（EpgDataCap_Bon pid=10560 recording-active・verdict=DELAY-OR-RUN-ON-104・推移: 05:49 PASS→06:01 FAIL→06:10 FAIL）→ **.114 へそれ以上接触しない**（指示遵守）。延期理由＝recording-active（録画プロセス非接触制約）。**次回条件**＝precheck PASS（recording=False・cpu<threshold・free_mem≥2048MB）→ 拡張版 `design_offsets_verify_114.py`（audit field: TIMER 0x30B2BC/HP1 0xAAED58/HP2 0xAB0D78 u8＋slot +0x7c/+0x88/+0x8c/+0x130）再実行＋.104 結果と照合（期待: identical・dump byte-identical 確認済 33,554,432B×24）。拡張 field の .104 検証は完了済（`design_offsets_verify_104.py` readable=True・TIMER=68/HP=192/192@7000・slot +0x7c=-1/+0x130=1338）。
- **項目2 capture/restore round-trip 検証**: `tools/analysis/semantic_roundtrip_verify.py`（新設・read-only・v5 dump 4 frame 7000/7160/8215/8360）— capture セット＝仕様（監査訂正後）: record 236B×2＋slot pointer×2＋slot 使用 offset×2（+0x7c/+0x88/+0x8c/+0xf2/+0x10c/+0x130）＋TIMER/HP1/HP2 u8＋p64 struct 8B×2。**capture 総量＝subset 539B（21 seg）／full-slot 16,947B（11 seg）**・4 frame 一致。**結果 ALL OK**: round-trip fidelity OK（全 capture addr を dirty→restore→byte 同一＋semantic hash 一致）／**capture 内反転 10 sample 全検出**／**capture 外反転＝semantic hash 不変 ∧ full crc 変化（漏れ連言 OK・full-slot 計画では slot band 内 addr は capture 対象→検出される側）**／**p64 stable（P1 0xab0cac／P2 0xab2ccc・全 frame 一定）**。**レイアウト発見**: health=slot+0x98・state head=slot+0xD2C・p64 struct=slot+0x1FEC（P1/P2 同一 offset → slot struct＝per-player instance band・full-slot capture＝instance band 全量の superset・subset 計画は health/p64 を明示 capture・template は非 capture で整合）。**KB級確認**（subset 539B≪32MB・full-slot 16.5KB も KB級）。
- **項目3 E1-E4 解析プロトタイプ**: `tools/analysis/e1_e4_log_analyze.py`（新設・機械判定 SUCCESS/PRE-RUN/NO-WRITE/RUN-CONSISTENT/FAIL/INDETERMINATE）＋合成 fixture 自己テスト **14/14 PASS**（`--selftest`・E1×4/E2×3/E3×3/E4×4）。**runbook 補正（判定への不足項）**: (i) [ev4] 形式に **act field＋per-player ssig**（`ssig_P1`/`ssig_P2`）追加 — +0x68 entry は action 由来（mapping:827）→ (player, act) 群での安定性判定に act 必須・単一 ssig では判定不能だった。(ii) E3 **slot↔player mapping は analyzer が両 mapping（s0↔P1／s0↔P2）を相関から推定**（計装時未固定で OK）。(iii) E1 **live ヒューリスティック**（p64≠0 ∧ t10≠0）＋**PRE-RUN 分岐**（初 live frame で既に乖離→snapshot/load 側）。(iv) E2 **[ev2] 行に RIP 無し**明確化（「who」＝KI-42 aggregation table・/MAP symbolize）。→ runbook §1.4（形式＋補正注）／§1.5（判定更新）／§3（analyzer・round-trip・P2 再計算 pointer）更新済。
- **項目5 P2 再計算**: `tools/analysis/p2_bound_recompute.py`（新設・docs/ai/tmp 版も同一）— 既存 probe seat log から抽出・再計算: entry 5505／total 22000／battle 16495／vifgif_ns 17,564,332,000＋gscaller_ns 2,425,124,400（line 34285）／rpc battle_ns 570,321,600／dispatch battle 194,850,242／iopFlush battle 7,724,342 → **0.909/1.212/0.303/0.0346/11.8K/468 全再現 PASS（9/9）**。**seat2 独立計算 [0.900,1.201] width 0.300**（seat1 と ±0.003 内・recorded 値は seat1 由来＝seat1/seat2 は独立 runner instance で counter 非共有）。**P2 が解決する量**＝battle-entry snapshot → battle delta = R_battle×battle_frames → point ms/F＝delta_ns/1e6/battle_frames（現行 cumulative は boot+battle 混合 → point 不可・bound のみ・runbook §2.1）。
- **項目4 D1-D3 精査**: decision-brief 項目11 **11e 追加** — D1 build 出力（(a) release ツリー増分＋build 前 exe copy backup を「判定挙動不変」解として推奨／(b) 別出力ディレクトリを「ファイル非接触」厳密解・full build ~30-60 分見積り）／D2 rec page trace（(a) sampling-only 既定推奨・YAGNI／(b) window 配線 ~0.5-1 日＋決定論ゲート必須）／D3 full snapshot N（(iii) sparse periodic N≥300＋漏れトリガー推奨・amortized ~0.011 ms/F・N=60 は budget 44% で過大）。各 選択肢・所要・決定論/判定exe/録画影響・切戻し・推奨＋理由。**決定はしない**。
- **未実施（判断待ちのまま）**: probe 実施／コード変更／build／既定化／field 意味確定／scheme 採用／実装着手／**.114 接触（recording-active・延期）**。runbook §1/§2 はユーザー承認待ち。

### 後続6項目（第三批）: .114 拡張検証 PASS／analyzer 23/23＋衝突チェック／cross-frame restore／P1・P3 再計算／整合監査（2026-12-18・オフライン／読み取り専用・.114 は precheck PASS のみ接触・probe/コード変更/build/実装着手なし）

- **項目1 .114 拡張検証（PASS・.104≡.114 一致）**: 06:21 JST precheck = **PASS**（cpu 0%・recording=False・free 26,725MB・next 754min）→ 拡張版 `design_offsets_verify_114.py`＋`semantic_state_offline_verify_114.py` を .114 で実行 → **.104 と結果完全一致**: 全 addr readable／TIMER=68・HP=192/192／slot +0x7c=-1・+0x130=1338／offline_verify grounded・Y OK／action・health 一致／timer VIOLATION＝既知 battle init／漏れ連言再現。**cross-host identical 確認**（dump byte-identical・SMB 転送 23 frame・py 実行）。録画非接触・判定 exe 非上書き。
- **項目2 analyzer 頑健性拡張＋衝突チェック**: `tools/analysis/e1_e4_log_analyze.py` selftest **23/23 PASS**（第二批 14/14 から境界ケース 9 件追加: 1/61 sparse sampling・欠落行・E3 all-gapped→INDETERMINATE・mid-start PRE-RUN/onset・state-load ok=0 非相関／行順独立／隣接 frame）。**env 名・ログ接頭辞衝突チェック**: `PS2X_SEMANTIC_EVIDENCE`／`PS2X_SEMANTIC_STATE`／`PS2X_STEP_PHASE_PROF`・`[ev1]`〜`[ev4]` はソース未使用＝**衝突なし**（既存 `[state-load]`/`[step-deep]`/`[step-prof]` との重複もなし）。runbook §1.4 補正注＋§3 analyzer 行を 23/23・衝突チェックへ更新／decision-brief 11c を 23/23 へ更新。
- **項目3 cross-frame restore シミュレーション**: `tools/analysis/semantic_crossframe_restore.py`（新設・read-only・v5 dump frame 7000→8215 cross-frame）→ **ALL OK**: capture 元 semhash==source ✓・書戻し先 fullcrc!=target ✓・**漏れ連言条件実証**（cross-frame restore は leak flag にならない／capture 外反転は flag／capture 内反転は検出）。**capture 動的小計数（7000→8215）**: rec_P1 19B／rec_P2 10B／slot_used 2+2B／timer 1B／health 1B／p64 0B（stable）／**band_rest 67B（7000→7160 は 51B）が分散**（27/19 offset グループ・slot band 内の capture 外 offset）／**state_head 0B diff**（template static の弱い支持・E4 部分的証拠）。**含意**: subset（539B）は band_rest 分散により漏れ連言 fallback 高頻度リスク → **full-slot（16.5KB・KB級）が実用主計画候補**（漏れ検出確度の向上・コストは KB級 memcpy）。
- **項目4 P1・P3 bound 再計算（再現 PASS・記録側 1 件更新）**: `tools/analysis/p1_p3_bound_recompute.py`（新設・read-only・c1b1 log line 34289＋probe seat log）— **P3 width 0.708 再現 PASS**（c1b1 calls/frame 472.31×1.5µs 上限・probe 基準では 0.702・avg_us=0 run）／**P1 band [3.61,5.31] width 1.70 再現 PASS**（upper=6.249−0−RPC−tgs_low、lower=6.249−0.708−RPC−1.9（tgs 極限上限・conservative envelope）／share [57.7%,85.0%]／**point 4.83 再現 PASS**（c1b1 実測 iopFlush 0.4723 基準・4.8335））。**point 中間値 4.85 は記録側 stale**: post-c1:67 の 4.85 は旧 RPC 0.0368（分母 15500・訂正前基準）→ 訂正 RPC 0.0346（分母 16495・post-c1:70）適用後 midpoint point = **4.856 → point 範囲 4.83-4.86**（delta 0.006）。**記録側更新済**: post-c1:67 訂正注＋本 task Task 3（性能感度）注記追加（4.83-4.85→4.83-4.86）。
- **項目5 整合監査（朝の判断材料）**: decision-brief 全項目（1-11）×backlog×current-task.tsv×task file 照合 — **項目1（stall）stale 訂正**: 「実装承認待ち」→ 実装承認済（2026-12-17）＋P1 完了（ゲート FAIL anomaly KI-20261217-50）／P2・P3 保留（native-first 優先）＝stall task Status/Next Action・backlog と整合化（結論行の推奨順序最初の一歩にも訂正注追加）。**判断待ち一覧は過不足なし**（項目1-11＋周縁注記 line 138 で網羅・解消済み項目の残留なし）。他項目（2-10）は状態・数値・推奨とも整合。
- **未実施（判断待ちのまま）**: probe 実施（E1-E4・P2→P1→P3）／コード変更／build／既定化／field 意味確定／scheme 採用／実装着手／D1-D3 決定。runbook §1/§2 はユーザー承認待ち。

### 後続6項目（第四批）: crossframe 全frame拡張／.114照合／full-slot仕様／analyzer異常系／probe判定基準／decision-brief最終確認（2026-12-18・オフライン／読み取り専用／.114 は precheck PASS のみ接触・probe/runnerコード変更/build/既定化/実装着手/scheme決定なし）

- **項目1 crossframe restore 全frame拡張**: `tools/analysis/semantic_crossframe_restore.py` 拡張（単一ペア→全 23 frame・9 ペア: short 8240→8245／8205→8215／7160→7200・short-med 8305→8345・medium 7100→7160／8215→8290・long 6000→7000／7000→8215／5600→8360；DUMP_DIR を argv 可能化）。per-frame 分類（pre-battle 5000/5500 未初期化／action 変化点 P1 6000・8205・8215・8245・8260・P2 6000・8305・8315・8345・8360／命中点 P2 7160 hp192→183・7200 183→189・P1 命中なし／airborne P1 8215・8225・8240・P2 8315・8325・8340）→ **ALL OK: True（9 ペア×subset/full-slot restore simulation 全成立・semhash==src・fullcrc!=tgt・連言条件）**。**定量化（判断材料・方式決定なし）**: (i) 漏れ連言発火（blindspot>0）subset 9/9・full-slot 9/9；**in-band 発火（band_rest+state_head blindspot）subset 9/9・full-slot 0/9（full-slot は band 全量 capture）←決定的差異**；outside 発火（bone/secondary）subset 9/9・full-slot 9/9。(ii) band_rest 動的小計数（band 内で subset 見逃し・full-slot capture）: short 1–17・short-med 7・medium 20–51・long 24–81（overall 1–81B・9/9 ペア >0・frame 距離＋event activity（action/hit/jump）増）。(iii) **state_head（band+0xD2C 64B）diff=0 全 9 ペア→template static（当該領域の強い支持）・fallback driver に非該当**。(iv) pointer（slot/p64）stable 9/9。(v) subset blindspot=total−captured: short 183942–193910・medium 143540–230149・long 275625–960112；full-slot blindspot=outside のみ: 143489–960031B/pair。(vi) **full-slot 覆盖範囲**=rec＋band 全量(0x2020×2・incl used/health/p64/state_head/band_rest)＋timer＝per-player 主 semantic state 全量＋match timer；subset 見逃し in-band 1–81B を capture（in-band advantage）。(vii) **residual gap（両方見逃し）**=outside bone/secondary(0x01E76xxx)＋non-state rdram=143489–960031B/pair（entity state から再導出可・secondary）。(viii) subset 高頻度 fallback 条件=band_rest>0（in-band 動的）→ subset semantic hash は in-band state に盲 → 連言発火 → full snapshot fallback；全 9/9 battle ペア充足。(ix) 設計論点（項目2・ここでは決定しない）=outside bone/secondary を semantic hash に含めるか・再導出で許容か。
- **項目5 .114 照合**: precheck 06:44 JST = **PASS**（cpu 0%・recording=False・free 26,661MB・next recording 18:55 JST/731分先・verdict=safe-to-launch-114-run）→ SMB 転送 → `py semantic_crossframe_restore.py C:\Build\hokuto_xcheck\dump`（23 frame・.104 と byte-identical）実行 → **.104 と結果完全一致**（in-band 発火 subset 9/9・full-slot 0/9／band_rest 1–81／state_head 全0／pointer 9/9／blindspot 範囲一致／ALL OK True）。**cross-host 再現性確認**（byte-identical dump→同一結果）。録画非接触・判定 exe 非上書き（読み取り専用スクリプト）。
- **項目2 full-slot 主計画候補 仕様具体化（設計のみ）**: → 後続6項目設計 §「項目2（第四批具体化）— full-slot 主計画候補 仕様」に記録。capture レイアウト **11seg/16,947B 内訳**（slotptr 8B＋slot band 16,448B＋timer 1B＋health 2B＋p64 struct 16B＋record 472B・unique 覆盖 16,929B・health/p64 は band 内）／restore 順序（slotptr→band 0x2020×2→timer→record・structures-first・固定 address）／semantic hash 入力＝full-slot capture セット（capture 範囲と一致・template/outside 除外）／漏れ連言＋full snapshot fallback 発火条件（**in-band 漏れ 0/9・outside 9/9**・設計論点＝outside bone/secondary 再導出の決定論検証要・ここでは決定しない）／env ゲート `PS2X_SEMANTIC_STATE` 既定 OFF／決定論ゲート（read-only・state hash OFF baseline 一致）／受入条件 (a)決定論-(b)漏れなし-(c)desyncなし-(d)KB級 16,947B≪32MB-(e)OFF時不変／subset 比較（サイズ 539B vs 16,947B・in-band 漏れ 9/9 vs 0/9・memcpy ~0.05→~1.7µs・hash ~0.5→~17µs・full-slot 追加コスト <0.3% of full rdram crc＝無視可能）。**full-slot＝主計画候補・subset＝次点だが scheme 採用（full-slot vs subset vs (a)/(b)）・実装着手は決定しない**（判断材料・ユーザー判断＋実装検証 E1-E4/rollback test へ引き継ぎ）。
- **項目3 E1-E4 analyzer 入力異常系**: `tools/analysis/e1_e4_log_analyze.py` 拡張 — `integrity_check()` 新設（**重複 frame 行**／**frame 順序逆転**（gap は合法＝1/61・逆転は不正）／**壊れ行**（[evN] マーカーありRX parse 失敗＝field 欠落・数値でない値）→ 該当証拠を **INDETERMINATE「data integrity」** へ（誤判定ではなくフォールバック））＋ **E2 ev 行のみ（[state-load] 行なし）→ SUCCESS(mid-run) だが caveat 付与**（load-writer 独立未確認・run が StateLoadAt 使用ならログ完全性確認・cold-boot は無しで合法）。selftest **34/34 PASS**（既存境界 22＋新規異常系 12: E1 重複／逆転／壊れ non-hex＋欠落・E3 逆転・E4 重複・空ログ×4（E1-E4）→ INDETERMINATE・E2 ev-only→SUCCESS＋caveat）。runbook §1.5 判定表に異常系 handling 追記（(i)重複(ii)逆転(iii)壊れ(iv)空ログ(v)E2 ev-only caveat）／§1.4・§3 の stale「23/23」記載を **34/34** へ更新。**probe 実施・runner 変更なし**。
- **項目4 性能 probe 判定基準 事前固定**: runbook §2.5 新設 — P2→P1→P3 の数値成功基準を事前固定（shortfall ~0.35 ms/F 基準・P2 width 0.303≈86%）: **P2** battle transfer+GS point 残存 ≤0.05（width 0.303→≤0.05・~84% 縮小・≈0.909→boot バイアス最小／≈1.212→boot 汚染 分岐）／**P1** dispatch+idle 各残存 ≤0.10（band 1.70→各 ≤0.10・~94% 縮小・idle_point≥0.35→idle 側 反証）／**P3** iopFlush point 残存 ≤0.02（width 0.708→≤0.02・~97% 縮小・point<0.1→negligible／>0.5→主要 contributor）／**sampling overhead 上限** ≤3% of step（≤0.19 ms/F・目標 ≤1%）超過→無効・再計装／**再 run 条件** 6 項目（state hash 不一致／overhead>3%／正規化残差>0.05／point 残存>閾値／battle 窓未達／point 物理 bound 外）。**P4（vifgif sub-split）は既存ログから不可**: probe ログ frame_prof は単一行 cumulative（`vifgif_ns=17564332000 gscaller_ns=2425124400`・line 34285）単一集約 counter（gVifGifNs）で GIF/VIF/DMA sub-component・per-frame/battle 粒度なし・c1b1 に frame_prof 行なし → GIF/VIF/DMA sub-counter＋battle-entry snapshot（P2 相当の新規計装）要・**スクリプト化しない（元データなし）**。**probe 実施/build/既定化なし**。

### 後続6項目（第五批）: outside bone/secondary 再導出オフライン定量化／full-slot manifest validator／analyzer fuzz／P4 設計＋parser プロトタイプ／decision-brief 照合（2026-12-18・オフライン／読み取り専用／probe 実施・runner 変更・build・既定化・実装着手・scheme 決定なし）

- **項目1 outside bone/secondary（0x01E76xxx）再導出のオフライン定量化**（`tools/analysis/semantic_outside_bone_quantify.py` 新設・全 C(23,2)=253 ペア＋隣接 22 ペア full-rdram diff・読み取り専用）: full-slot は entity 状態（rec 236B×2＋band 0x2020×2＋timer）を capture するが派生 pose/animation scratch（0x01E76xxx・world_x/gait/bone-x/jump-dip・bone=bone_delta×scale＋Y_base・sub_0013AB40・task 補足 line 869）は capture しない → 第四批残った再導出論点の定量化。**結果（判断材料・方式決定なし）**: (i) **bone/secondary ページ（0x01E76000-0x01E76FFF・4KB）は 89.9% stable（3683/4096B・template）・dynamic 413B（10.1%）は per-player pose block（0xA18-0xF40）に集中**。(ii) 全 253 ペア bone_page_diff 0-406B（mean 137.6）・block 別 P2_jump 最大（mean 31.5/84B）／P1_x 最小（mean 12.3/60B）。(iii) action 対応: action 変化時 mean 156.6（201 ペア）vs 同一時 mean 64.1（52 ペア）→ bone は action 遷移で大きく動くが idle でも動く（animation-time 追従）。(iv) **決定的 prior: entity-static（action/pos/hp 不変）17 ペア中 16 が bone 変化・ただしその 16 は全て gF18（rec+0x18）／tick（rec+0x5c）＝rec 内 capture 済み driver も変化・gF18/tick も static で bone が変わった案例は 0/253** → bone は capture 済み entity 状態（tick/gF18 frame counter）駆動の強い支持＝再導出可能の可能性。(v) bone/secondary は total outside の 0.00-0.06%（隣接 full-rdram diff 78,912-13,170,700B・outside は non-bone rendering/scratch が支配）→ bone は漏れ寄与 minor。(vi) closest-entity ペア（captured_diff=0）は pre-battle のみ（trivial・全ゼロ）・全 battle ペアは captured_diff>0（tick 進行）→ semantic hash は常に相違→連言は bone staleness 単独では発火しにくい。**制約**: gF18/tick 意味は未確定（判断待ち 11b）・相関は再導出の証明ではない・23 sparse frame（密 capture ならより決定版）→ **確定は実装時 rollback test（ここではしない）**。**rollback test 事前固定**: 判定条件＝frame T で full-slot entity 状態を restore し T+k へ再導出/forward-simulate・bone/secondary ページが実 T+k スナップショットと byte-identical → 再導出確認；必要 frame＝全 action/位相クラス×2 player（idle/walk/jump-prep/airborne/apex/descent/landing/hit-onset/hit-recovery）≈16 frame 以上（既存 23 dump が充足）・k=1 と k=transition を test；発火率閾値＝連言（semantic hash 不変 ∧ bone/full crc 変化）が rollback frame の ≤1%・>1% → bone に uncaptured driver → semantic hash に bone/secondary 追加 capture or full-snapshot fallback 許容。**乖離時軽減は安価**（dynamic 413B／ページ 4KB／per-player block ~1.3KB capture で KB級維持）。**scheme 採用・実装着手は決定しない**。

- **項目2 full-slot 仕様→segment manifest 機械可読化＋validator（設計のみ）**: `tools/analysis/semantic_capture_validator.py` 新設 — full-slot（11seg）／subset（21seg）capture 仕様を機械可読 segment manifest（各 segment name/addr/size/cstep/restore_step/depends_on/contained_in）化・round-trip 検証済 build_capture（`semantic_roundtrip_verify.py`・slotptr→band/used→timer→health→p64→record・health/p64 は band 内）と一致。**validator check（オフライン・構造）**: (1) size 合計 full-slot 16,947B／subset 539B 一致；(2) unique 覆盖 full-slot 16,929B／subset 539B；(3) overlap は許容 health/p64-in-band のみ（full-slot 4 regions・18B: health_p1/p64_p1⊂band_p1・health_p2/p64_p2⊂band_p2／subset 0B disjoint）；(4) restore 順序依存（slotptr<band<record・structures-first・依存違反 0・health/p64 は band と同 step を contained_in で許可）；(5) hash 入力範囲=capture 範囲（build_capture concat 16,947B total／16,929B unique・rdram 外 0・bone/secondary ページ侵入 0 → outside bone を hash に含めない）。**全 PASS（full-slot＋subset）**。**自己テスト 6/6 PASS**（valid full-slot/subset pass／corrupt A band size+1→size_total FAIL（band_p1/p2 重複も検出）・corrupt B p64→health offset→overlap FAIL（health_p1/p64_p1 unexpected）・corrupt C record rstep=0→restore_order FAIL（record が band に依存だが band が後）・corrupt D bone_leak seg→hash_range FAIL（bone 4B 侵入））。**subset vs full-slot 差分（数値）**: seg 11 vs 21・size 16,947 vs 539B（31.4x）・unique 16,929 vs 539・band 領域覆盖 16,448 vs 58B（subset は band 16,390B 欠落・in-band 漏れ発火 subset 9/9 vs full-slot 0/9・第四批）・overlap 18B vs 0。**scheme 採用（full-slot vs subset vs (a)/(b)）・実装着手は決定しない** — 判断材料のみ。
- **項目3 E1-E4 analyzer property/fuzz 拡張（検証のみ・probe 実施/runner 変更なし）**: `tools/analysis/e1_e4_log_analyze.py` に `fuzz_test()` 追加（固定 seed 20261218・80 iteration）— ランダム合成ログ（ev1〜ev4 混成）に行順シャッフル／重複／欠落／壊れ行（RX 失敗）／極端値（0／0xFFFFFFFF）の 5 種 mutation を適用し 2 property を検証: **(P1) analyze()はいかなる入力でも例外を投げない（crashes=0）**；**(P2) integrity_check が某 key に flag（重複／逆転／壊れ）を立てたら該 key 判定は必ず INDETERMINATE（violations=0・SUCCESS/FAIL/PRE-RUN/RUN-CONSISTENT への誤判定なし）**＋判定文字列は有効集合 {SUCCESS,FAIL,PRE-RUN,RUN-CONSISTENT,NO-WRITE,INDETERMINATE} に常に収束。実測: mutation 298 回（shuffle:80／dup:40／drop:33／corrupt:29／extreme:36）・integrity-cases 187（全→INDETERMINATE）・extreme-cases 36（全 parse 可・crash なし）・crashes=0・violations=0 → **fuzz property PASS**。**既存 34/34（境界 22＋異常系 12）維持**（selftest ALL PASS: True・出力の 2 FAIL 行は verdict-FAIL 期待テスト（E3 fail(all timer 0)／E4 fail(tsig change)）で check 失敗ではない）。runbook §1.5 に (vi) property/fuzz 行＋「34/34 維持＋fuzz property」反映。**probe 実施・runner 変更なし**。
- **項目4 P4 設計（設計のみ）＋P2→P1→P3 parser/判定プロトタイプ（§2.5 機械判定可否確認）・probe 実施/build/既定化/runner 変更なし**:
  - **P4（vifgif sub-split）最小計装設計（設計のみ・実装/probe/既定化なし）**: 現状況＝`gVifGifNs` 単一 atomic（`ps2_frame_prof.cpp:27`）＋`PS2X_PROF_VIFGIF` macro（`ps2_frame_prof.h:213`・ScopedNs `:36` depth guard `tVifGifDepth`・nowNs accumulate・env gate `enabled()` cached）＋計測 site `ps2_memory.cpp`（DMA 2206/2519/2546）＋`ps2_vif1_interpreter.cpp`（VIF 87/100/291）＋per-frame delta `ps2_runtime.cpp:4731`＋cumulative 出力 `frame_prof:430`（単一集約・sub-split 不能が第四批確認）。**挿入箇所**＝gVifGifNs 並列に sub-counter 3（`gGifNs`/`gVifNs`/`gDmaNs`）追加・既存 site を分類で routing（ps2_memory→DMA／ps2_vif1→VIF／GIF 境界→GIF）・per-component depth guard（tGif/tVif/tDma・cross-component ネストは内側帰属）・gVifGifNs は合計として維持（後方互換）。**集計粒度**＝cumulative（既存）＋per-frame delta（ps2_runtime:4731 相当・sub-counter 毎）＋battle-entry snapshot（`main.cpp:2280` markStepDeepBattleEntry 相当・battle-only＝cumulative−snapshot・P2 と同機構・boot バイアス除去）。**overhead 見積り**＝同一 nowNs() 読取（新規計測点なし・accumulation 先 routing のみ）＋atomic fetch_add ×1→×3（marginal）＋per-component depth guard thread_local（marginal）＋battle snapshot 3×u64（battle 毎 1 回・negligible）→ 既存 vifgif overhead＋~10-20% 見積り・**step 6.249比 <1%（目標）〜<3%（上限）**。**env 既定 OFF**＝`PS2X_PERF_VIFGIF_SUB=1`（stepDeepEnabled cached getenv pattern・OFF 時 inert＝既存 gVifGifNs 合計のみ）。**決定論ゲート**＝read-only 観測（clock 読取＋counter 書込・guest state 書込なし）・ON run state hash==OFF baseline（DETERMINISTIC）・不一致→fix 後使用。**判定（future run・実施は別判断）**＝sub-counter per-frame＋battle 値が安定（決定論）→ battle/boot split で支配 sub-component（GIF/VIF/DMA）特定（P2 transfer+GS 合計の refinement・優先低）。
  - **P2→P1→P3 parser/判定プロトタイプ**: `tools/analysis/perf_probe_judge.py` 新設 — 期待ログ形式（`[step-prof] probe_summary phase=P2/P1/P3 point=<ms>F width=<ms>F`＋overhead/normalization/gate 行・既存 `[step-prof]` 規約（c1b1:34289）整合の prospective 設計・probe 未実装のため形式は設計）＋parser＋§2.5 機械判定（P2 width≤0.05／P1 dispatch&idle width≤0.10／P3 width≤0.02・overhead≤3%（目標 1%）・正規化 residual≤0.05・RC1-6・帰属統合 T+D+I+F+RPC==6.249）。**合成 fixture 自己テスト 15/15 PASS**（PASS fixture（points 和=6.249・attribution 成立）／各閾値 FAIL＋RC（P2 0.060・P1 dispatch 0.120・P3 0.030・overhead 4.5%・norm residual 0.071）／RC1 state hash=0／RC5 battle 窓（inBattle=0＋frames 8000<16495）／RC6 physical bound（negative point＋attribution>step）／empty・junk・NaN ログ no crash）。**§2.5 基準の機械判定可能を確認**（parser が全必要量を抽出し全閾値＋RC 条件を人解釈なしで適用）。**probe 実施・build・既定化・runner 変更なし**。
- **項目5 .114 照合（validator/analyzer/judge 自己テスト・precheck PASS→実行→.104 一致・録画非接触/判定 exe 非上書き）**: precheck 07:25 JST = **PASS**（host DESKTOP-4KSUC1J・cpu 1%（threshold 50）・recording=False・free 26,670MB・next_recording 18:55 JST/689 分先・verdict=safe-to-launch-114-run）→ スクリプト 3 種 SMB 転送（`\\192.168.2.114\Build\hokuto_xcheck\`・semantic_capture_validator.py／e1_e4_log_analyze.py／perf_probe_judge.py）→ .114 で `py` 実行 → **.104 と結果完全一致**: validator self-test 6/6＋full-slot/subset PASS／analyzer 34/34 維持＋fuzz property PASS（seed 20261218・crashes=0・violations=0・integrity-cases 187・extreme-cases 36・mutations 298 — 固定 seed＝Python random決定論→cross-host 同一数列）／perf_probe_judge self-test 15/15 PASS。**cross-host 再現性確認**（self-contained・dump 不要・読み取り専用自己テスト）。**録画プロセス非接触・判定 exe 非上書き**。
- **項目6 decision-brief 朝の判断材料 最終確認（第四批反映確認＋第五批 Item1 prior 反映・判断変更なし）**: 項目11＋結論部＋Status＋未確認節を照合 — **第四批反映確認済**（Status 第四批 note／項目11 ヘッダ／11a 第四批更新／11c 34/34／11e probe 基準＋P4 不可／詳細参照）。**第五批反映**: (i) 未確認節「outside bone/secondary 再導出の決定論」エントリ更新 — 第五批項目1 offline prior 追加（bone/secondary ページ 89.9% stable・entity-static 16 bone 変化は全例 gF18/tick（capture 済み）変化・gF18/tick static で bone 変化 0/253 → 再導出可能の prior favourable・確定は実装時 rollback test・gF18/tick 意味未確定・rollback test 事前固定・乖離時軽減安価・scheme 採用決定なし）。(ii) 11a 第五批更新 note 追加（outside bone prior favourable＝full-slot 再導出性・full-slot＝主計画候補不変・scheme 採用は依然ユーザー判断待ち）。(iii) Status 第五批 note 追加（項目1 prior／validator 6/6／fuzz 34/34＋PASS／P4 設計＋parser 15/15／.114 照合一致 — 実施・判定はいずれもユーザー判断待ち・scheme/実装決定なし）。**判断待ち一覧は過不足なし**（項目1-11＋周縁注記 line 141 で網羅・各項目推奨＋理由あり・第五批は新規判断項目追加せず（項目11 材料の refinement のみ））。結論部推奨順序は不変（第五批は判断に踏み込まない）。**判断そのものの変更なし（材料更新のみ）**。

### 検証準備（2026-12-18・ユーザー指示「方式決定をしない検証準備を進める」→ **同日中に scheme (b) 本命採用（条件付き）決定**: 本節の検証結果は採用条件（全面static確認＋rollback test）の判定根拠となる）: 全面static確認設計＋第一批 coverage run／rollback test設計／E3主ゲート再解析／.114 precheck／ドキュメント整合

- **スコープ（ユーザー指示）**: scheme (a)/(b) 採用・field 意味確定・semantic 実装着手・既定化は**範囲外**。実施内容: todo stale 解消（前セッション完了項目→completed）／ドキュメント整合（stale→最新・判断変更なし）／全面 static 確認の設計＋実施可能なら実施（sampling run・analyzer 判定まで・決定論ゲート併設）／bone/secondary rollback test 設計（実装しない）／E3 主ゲート機構の既存ログ再解析＋必要時最小取得設計／.114 precheck＋同時検証（FAIL/不可なら非接触で延期記録）／対象ファイルのみ明示ステージ commit/push＋報告（完了数/総数＋判断待ち推奨）。
- **項目0（.114 precheck・2026-12-18 09:11 JST・読み取りのみ）**: precheck **PASS**（`check_remote_host_state.ps1`・SSH `fujim@192.168.2.114`・host=DESKTOP-4KSUC1J・cpu 1%（threshold 50）・recording=False・free 26,640MB（min 2048）・next_recording 584 分先・verdict=safe-to-launch-114-run・録画プロセス非接触）。**ただし .114 は本タスクの sampling run に参画不可 → 延期（非接触で記録）**: (a) .114 に計装 exe 無し — vendor ツリーは `d4174b3` で分岐・ev 計装（`3de11b3`）＋ localplay mask 修正（`7138549`）は .104 local のみ; (b) .114 に ninja/cl が PATH 不在（relay build profile は release-LTCG recipe のみ・ソース同期＋heavy build ~36 分要）; (c) **headless runner window blocker 未解決**（backlog・GLFW window 作成 abort・解消はユーザー判断）。cross-host 検証価値も.low（第五批で analyzer/validator/judge の cross-host 一致検証済・決定論は host 非依存）。
- **項目1（scheme (b) 全面 static 確認の設計＋判定基準 事前固定）**: → **runbook §1.7**（設計正典・基準事前固定・入力 inline・tmp archive 後も再実行可）。要点: 分母＝action id space bounds 231（P1）／243（P2）（静的列挙・mapping:876・action id=rec+0x12・action table=type_sub+0x40+action*4）→ **全 id 網羅は非現実的・目標＝対戦到達可能な全 action class**（coverage 率＝観測 distinct id/bounds は報告のみ）; 取得＝入力シナリオマトリクス（第一批 C1-C5・既存 frame-tagged 機構・全入力 entry 後 ≥6200・preamble/state-load/target は seed 同一）＋ act 列挙（ev4 和集合）＋ state-load 活用（secondary・asset 単一のため第一批は不使用）; 判定基準＝tsig 全 run 一定 ∧ 各 (player,act) 群 ssig stable（single-sample は保留計上せず）∧ class coverage 報告＋**決定論ゲート全 run 必須**（ON/OFF state hash 一致・不一致ペアは無効）; 成功＝(i)+(ii)＋class gap なし → **scheme (b) template static 前提が全面で成立**（scheme (b) 本命採用（条件付き）は 2026-12-18 決定済・本確認は採用確定条件1・採用確定は条件1全充足＋条件2 rollback test 通過待ち）。**第一批はユーザー指示により承認済 sampling run として投入**: `semev_cov_chain`（pid 17128・2026-12-18 09:13 JST・log `scratch/semev_cov_chain.log`・status `scratch/semev_cov_chain.status`・C1/C2/C4/C3/C5 × ON/OFF＝10 run 直列・最初の非ゼロ exit で停止・通知駆動）— run 前 exe＝バッファ化 dev exe 56,126,976B @08:38:19（**不変・本批は build なし**・runner 空き確認済・S: free 5.3TB・録画非接触・判定 exe 非上書き）。結果→下記「第一批 coverage run 結果」 subsection（完了通知後）。
- **項目2（E3 主ゲート機構の再解析・既存ログ・読み取り専用・`docs/ai/tmp/semev_reanalyze.py`＋`semev_tick_series.py`）**: `scratch/runs/semev_ev/semev_ev_err.log` 再解析（ev3 3199 行・ev4 3181 行・frames 5501-8699）。**結論**:
  - **E4 14 群詳細（coverage baseline）**: P1＝act 0（idle・2528）／8（3）／9（38）／11（4）／21（walk・150）／97（entry・433）／103（SQUARE 攻撃・25）; P2＝act 0（2943）／8（3）／9（38）／11（4）／41（hit-react・20）／97（49）／231（entry・124・5519-5642 の P2 固有 entry 系→97 へ遷移）。全群 ssig distinct=1・tsig distinct=1（全 run 一定）。
  - **timer A＝event-driven gate 確定**: SQUARE 攻撃/被弾イベント（7106-7114）で**両 slot** timer A 設定（s0A/s1A 同時 >0・9→0 countdown 観測）・A>0 中 tick freeze（stall 7107-7115・8 frame が A>0 と相関＝analyzer A=8）。timer B は本シナリオでゼロ発火（全 frame B=0・request-driven path P+0x210/P+0x20c 非発火）。
  - **「walk 0.3/frame」は misattribution（mapping:797 解釈訂正・superseded 注記済）**: walk 区間（act=21・6502-6651）は **1.000/frame・block 無し**。旧計測（6000→7000 P1=0.300／P2=0.456・**per-frame run で完全再現**＝cross-run 一致確認）は **span 平均**であり・低 rate は **VS intro phase**（5500-6500）由来: entry-phase stall（5502-5522・18f）＋ intro stall（6119-6399・141f・**every-other-frame 正則 0.5/frame・両 player 同期**）＋ phase 遷移 reset（P1 10 回／P2 9 回・walk 開始/終了・攻撃・被弾・jump・着地）。intro の stall 159/168 frame は **frame 自体で timer A/B=0** → 「gate 鎖で time-varying な唯一の要素は slot timer」は **反証**（walk 非 block・intro stall は slot timer ではなくない）。
  - **intro-phase stall の帰属＝scene phase 駆動（推測・機構未確定）**: slot timer ではなく（per-frame A=B=0）・dump sample 点（5600-8360 全 42 行）でも +0x254（gE70）=0・FUN_001b6650 入力（byte[P+2]=0・[0x308978]&2=0）不活性・+0x20 bit=0 → **既存 gate 鎖要素のいずれにも帰属不能**; every-other-frame 正則性＋両 player 同期＋act=0（idle）→ VS intro animation phase 駆動が最も整合な説明。
  - **拡張要否＝不要（現時点）**: E3 の原質問（walk gating）は「walk 非 block＋timer A＝攻撃/被弾イベントゲート」で解消; intro-phase stall は scene phase 駆動（tick 意味未確定 11b・semantic capture は tick を raw capture → gating 機構は capture/restore/rollback に影響しない）。**+0x254/FUN_001b6650 への拡張は行わない**（sample 点不活性＋slot timer per-frame 反証＋正則パターンは counter gate でない）。
  - **最小取得設計（11b で intro gating 機構が要った場合・未実施）**: ev3 フィールド拡張 window-limited run — `[ev3]` 行に gF18（[P+0x24C]・P=[0x2FC490]）／rec+0x20 bit4／rec+0x00 mode word／[P+0x254]／byte[P+2]／[0x308978]&2 を追加・window＝5500-6500（intro）＋7100-7130（攻撃対照）・target 8700・コード変更（ev3 行拡張）＋ninja dev 増分＋ON/OFF ゲート必須・env 既定 OFF 不変。
- **項目3（bone/secondary 再導出 rollback test 設計・実装しない）**: → 下記 subsection（第五批 事前固定基準の統合・検証手順具体化・受入条件 (a)-(e) 対応）。
- **項目4（ドキュメント整合・判断変更なし）**: decision-brief 11c 推奨（保留→実施済）＋Status bracket（E1-E4 実施済）＋項目11 ヘッダ（第五批／E1-E4 反映）; backlog 朝の判断材料項目（項目11 note を E1-E4 実施済＋残判断一覧へ更新）; runbook §1.7 新設（全面 static 確認設計＋判定基準 事前固定）; semantic-state-mapping :797 訂正注（walk 0.3/frame misattribution・timer A イベントゲート確定・superseded）; 本節新設。AGENTS.md（semantic 記載なし）／memory-bank-guide（前セッション更新済・行24 現行）／current-task.tsv（前セッション更新済・本作業後に再更新）は stale なしを確認。

#### 第一批 coverage run 結果（2026-12-18 完了）＋採用条件判定

**run**: `semev_cov_chain`（pid 17128・09:13 JST 開始）— C1/C2/C4/C3/C5 × ON/OFF＝**10 run 全 exit 0**（09:13:08–09:21:28・log `scratch/semev_cov_chain.log`・status exit:0）。run 前 exe＝バッファ化 dev exe 56,126,976B @08:38:19（不変・本批 build なし）。録画非接触・判定 exe 非上書き。

**per-run 判定**（`e1_e4_log_analyze.py` 無変更・`docs/ai/tmp/semev_cov_analyze.py`）:
- **E4 SUCCESS × 6/6**（SEED＋C1-C5 ON）: type_sig 全 run 一定（`0xf74a92d4`）＋ state_sig 群内 stable。群数/run: SEED 14／C1 24／C2 14／C4 11／C3 15／C5 21。
- E2 SUCCESS × 6（tb f=66 guest 書込・KI-42 table）／E1 PRE-RUN × 6（既知・p64/t10 別フィールド）。
- E3: SUCCESS 5/6（SEED/C1/C4/C3/C5・A=8/54/20/8/36・B=0・mixed gating）／**C2 FAIL**（「all stall frames timer A/B==0」）— 項目2 再解析結論（intro/phase 駆動 stall は slot timer でない）と整合。**E3 は (b) の核心前提ではない（核心は E4）**。

**cumulative（6 ON logs 和集合）**: **54 (player,act) 群 — 全群 ssig distinct=1・unstable 0**。single-sample 1 群（P2 act=81・n=1・C1）は保留計上（stable にも fail にも計上しない・§1.7 基準どおり）。P1 24 ids／P2 30 ids。

**決定論ゲート**（`r011_state_hash_compare.py`・ON vs OFF 同入力）: **5/5 DETERMINISTIC**（C1-C5・`fields_first_diff={}`・全 30 field 一致・common vblank 84-92）。

**coverage（報告のみ・合否ゲートではない）**: P1 観測 24/231＝**10.4%**（新規 id: 4,5,6,15,16,24,113,115,117,139,143,144,146,151,159,164）／P2 観測 30/243＝**12.3%**（新規 id: 4,5,6,24,32,33,42,44,45,69,71,77,79,81,82,83,89,90,91,94,96,111）。**class gap 残**: ブースト dash／投げ／ノックダウン／wakeup／挑発／stage gimmick（未脚本化）＋未観測キャラ固有 id。

**採用条件判定**（ユーザー決定 2026-12-18: scheme (b) 本命・確定条件＝全面static確認＋rollback test 通過）:
- **条件 1（全面（全action）static 確認）: 部分充足** — 基準 (i) tsig 一定 ✓／(ii) 群 ssig stable ✓（観測 54 群）／決定論ゲート ✓・だが coverage 10.4%/12.3% で class gap 残 → 「全面」は未充足。補完路＝C6+ 入力拡張／静的 table 列挙（type_sub+0x40+id*4 全 id）／他 state asset。「全action」の scope 裁定（全 id か対戦到達可能 class 全称か）はユーザー判断待ち。
- **条件 2（bone 再導出 rollback test）: 未実施** — host 側 capture/restore＋harness 実装が前提（設計正典 `reference/semantic-implementation-design.md` §2.4＋§8 harness＋本 task rollback test 設計 subsection・ゲストコード改変 0 期待）。**実装着手承認済（2026-12-18・コード変更は次工程）**。
- **結論**: (b) 本命採用は記録・**採用確定は未定**（条件 1 部分充足・条件 2 未実施）。**(a) 堅牢代替は保持**（条件失敗時 fallback）。

**タグ記録**: `checkpoint/old-format-ggpo-20261218`（タグオブジェクト `5d69c48`・ユーザー作成・HEAD `c64e205` 上・旧形式 GGPO 実装時の状態）を 2026-12-18 origin へ push（`git ls-remote` で `5d69c485d11e588b16b2ce5543ef23c005564c39 refs/tags/checkpoint/old-format-ggpo-20261218` 確認）。**タグの指すコミットは変更しない**（c64e205 のまま）。

#### 第二批 coverage run 結果＋静的 table 列挙＋.114 cross-host（2026-12-18 完了）＋実装着手承認の記録

**第二批 run**: `semev_cov2_chain`（pid 1616・09:33-09:45 JST）— C6/C7/C8/C9 × ON/OFF＝**8 run 全 exit 0**（log `scratch/semev_cov2_chain.log`・status exit:0・CHAIN SUMMARY 確認＋成果物 mtime/size 実確認: ON 1.17-1.28MB／OFF 66-69KB・ack 済）。run 前 exe＝バッファ化 dev exe 56,126,976B @08:38:19（不変・build なし）。録画非接触・判定 exe 非上書き。入力は CAL コマンド表（本 file 較正フェーズ設計・established 8/10）＋ブースト機構（構え空溜め 10%/cycle・R1 ≥100% 発動・CAL i9 対照）basis:
- **C6 ブースト dash 溜め**: 構え（214+C）×12 cycle（6400-7085・60f cycle・E2 late window 実績パターン）＋R1 7200-7210・target 7800。
- **C7 ノックダウン＋wakeup**: 接近＋グレイブシュート（SQUARE+TRIANGLE・CAL i8 launch 実績）7000-7010・P2 wakeup 押し 7300/7500・target 8000。
- **C8 挑発探索**（入力文書なし・exploratory と明記）: 4 ボタン hold 7000-7030＋R1+R2 hold 7300-7330・target 7900。
- **C9 コマンド拡張**: 闘気（236+A）／飛衛拳（623+B）／龍撃虎（214+A）窓 7000/7300/7600・target 8200。

**第二批解析**（`docs/ai/tmp/semev_cov2_analyze.py`・analyzer 無変更）:
- **E4 SUCCESS 4/4**（C6 10 群／C7 16 群／C8 10 群／C9 22 群・全 0 single-sample・tsig 一定）／E2 SUCCESS ×4（tb f=66 guest 書込）／E1 PRE-RUN ×4（既知）／E3: C7/C8/C9 SUCCESS（A=31/12/20）・**C6 FAIL**（stall 全 timer=0＝phase 駆動 stall 再解析と整合・E3 は (b) 核心前提でなく E4 が核心）。
- **決定論ゲート 4/4 DETERMINISTIC**（C6-C9 ON/OFF・`fields_first_diff={}`・全 30 field 一致・common vblank 78-82）。
- **class 到達証拠（act id 出現＝独立証拠・意味は未確定 11b・視覚確認は本 run 不在）**:
  - **ブースト dash: 到達（証拠あり）** — P1 act **30** が R1（7200-7210）直後 **f7202-7249**（n=48）に出現。CAL i9 対照（gauge <100% で R1＝無発動）vs C6（12 cycle 溜め ≥100%＝id 30 出現）の差分＝ゲージ依存発動と整合。確度中〜高。
  - **ノックダウン: 到達（既存 id）** — P2 launch 連鎖 **71(43f)→77(28f)→79(17f)→94(5f)→96(27f)→0**（f7018-7138・~120 frame）＝グレイブシュート launch→airborne→down→復帰。id 71/77/79/94/96 は第一批既知（C3/C5）→ **ノックダウン固有の新 id は無し**（既存 id で表現）。
  - **wakeup: 証拠不足（試行済・タイミング不一致）** — P2 は f7138 に既に復帰（96→0）・押し（7300/7500）は復帰後 → wakeup id 未観測。押しは actually P2 攻撃を発生（103@7301・113@7502＝P2 新規）＋P1 hit-react（41@7307・43@7509＝43 は P1 新規）。**C10 候補＝94/96 窓（f7106-7137）内押し**。
  - **挑発: 試行済（探索 2 パターン）・class 同定証拠なし** — probe A（4 ボタン）＝既存 151 のみ・probe B（R1+R2）＝**新 id 102**（f7302-7335・n=34）出現も挑発帰属不能（入力文書なし・意味未確定）→ 証拠不足記録（推測で埋めない）。
  - **C9 コマンド拡張: 3 コマンド全到達** — 闘気→**158**（f7016-7030）／飛衛拳→**161＋162**（f7317-7330）／龍撃虎→**156**（f7617-7630）（各 P1 新規・方向列過渡状態 4/5/21/24 も観測）→ CAL established コマンドの runtime 確認。
  - **投げ／stage gimmick: 未試行（入力・機構文書見つからず）** — 証拠不足として記録・推測で埋めない。
- **累計 coverage（第一批＋第二批＋seed）**: P1 **30/231＝13.0%**（第二批新規: 30,102,156,158,161,162）／P2 **32/243＝13.2%**（新規: 103,113）。

**静的 table 列挙**（`tools/analysis/semantic_action_table_enumerate.py` 新設・読み取り専用・鎖: tb=[0x30BA48]→type_entry=tb+idx*0x40→type_sub=+0x34→bounds=i16(+0x10)→entry=u32(+0x40+id*4)・rec base P1=0x01E51440／P2=0x01E5152C）:
- **v5 dump（23）**: 23/23 解決・battle 21 frame（tb=0x1E47E80・pre-battle 5000/5500 は tb=0xABF720 で sub=0 使用不可）→ **P1 231 id／P2 243 id 全 entry 有効ポインタ（zero=0）・frame 間不変（changed=0）**・sub=0x12759E0（bounds 231）／0x1B10200（bounds 243）＝mapping:879 再現。
- **rec+0x70 vs entry(act) 直接照合**: v5 P1/P2 **各 21/21 MATCH・MISMATCH 0** → **mapping:838/861 未確認項目解消**（「type_sub address 未特定→+0x70 dump 直接照合未実施」）。
- **cross-run（4 独立 run/dir）**: v5 ≡ step2_Ph（23 frame・MATCH 23/23）≡ step2_J1（16・MATCH 16/16）≡ vs2p_rddump（解決 1 frame・MATCH 1/1）— **P1/P2 全 id byte-identical（CROSS-DIR IDENTICAL）・同一キャラ（P1 (0,0)／P2 (1,1)）・同一 sub/tb アドレス**。
- **列挙不能（記録）**: sstate_localplay_v3（20）＝tb=0xABF720 だが sub=0（当該 recipe で table 解決不能）／sstate_14h_1（46）＝sub=0＋rec base 不一致（char 読取 30070＝garbage）→ 比較不能。**他キャラ構成（type≠0/1）の dump 不在**（既存 asset は P1 type0／P2 type1 のみ）→ 全 id 列挙は本キャラ構成で充足、他キャラは未充足。
- **.114 cross-host**: precheck **PASS**（09:41:26 JST・host=DESKTOP-4KSUC1J・cpu 1%・recording=False・free 26,670MB・next_recording 554 分先・verdict=safe-to-launch-114-run）— **SSH 正攻法**: remote 展開コピー `C:\Build\relay\check_remote_host_state.ps1` を ssh 経由実行（canonical＝`tools/run/check_remote_host_state.ps1`・**.104 ローカルで canonical path を実行すると .104 自身を確認する**（local path 実行で host=DESKTOP-2FQON5Q 確認＝2026-12-18 実測）・runbook §0 記載を訂正済）。v5 dump（736MB）＋スクリプトを SMB 転送（`\\192.168.2.114\Build\hokuto_xcheck\`）→ .114 `py` 実行 → レポート **.104≡.114 IDENTICAL（diffs=0・14 行・DIR 行除く）**。録画プロセス非接触。

**条件1 判定更新（採用確定条件「全面（全action）static 確認」に対して）**:
- **static 側（全 id 側）: 充足** — 全 231/243 id entry が有効ポインタ＋frame 間不変＋**4 run 横断 byte-identical**＋rec+0x70 直接照合全 MATCH＋.114 cross-host 一致。ユーザー推奨 scope「静的 table 列挙で全 id 側を補完」は**完了**。
- **runtime 側（class coverage）**: P1 13.0%／P2 13.2% 観測・到達 class＝第一批（walk/jump/攻撃/guard/hit-react/entry／必殺 4）＋第二批（**ブースト（証拠あり）**／ノックダウン（既存 id）／必殺 3 コマンド）・**証拠不足**＝wakeup（タイミング不一致・C10 候補）／挑発（帰属不能）／投げ・stage gimmick（文書なし）＋未観測 id 過半（キャラ固有/稀状態・static 側は列挙で充足済）。
- **scope 裁定**: ユーザー「最終 scope 裁定は結果を見てから」→ 材料は上面・**裁定はユーザー待ち**。推奨＝「対戦到達可能 class 全称」の運用定義（全 id 側は列挙充足済）＋wakeup C10 再試行（任意補完）。

**実装着手承認の記録（ユーザー指示 2026-12-18）**: semantic 実装の着手を許可。条件＝(1) 旧/新形式切替（env/設定・**既定は旧形式**・新形式 env OFF 既定・既定化は別判断・タグ `checkpoint/old-format-ggpo-20261218`＝旧形式保持点）(2) 切替機構／旧経路保持が新旧いずれの実行でも余分な per-frame overhead を持ち込まない（分岐は起動時／セッション開始時確定・hot path なし・**判定基準は実装前に事前固定**＝設計文書 §7・旧形式単独時との A/B 実測: save/load 時間・メモリ・step 時間・基準超過 → 原因＋対策案報告・既定化しない）(3) **bone 再導出 rollback test を実装とセットで実施**（harness 設計＝設計文書 §8・第五批 事前固定基準）＋採用確定条件の充足判定更新。ゲストコード改変は 0 件見込み維持（必要時は理由・差分・決定論影響・切り戻し・env ゲートを明示してから進行）。決定論ゲートを各段階で確認。**A/B 判定基準 事前固定済（設計文書 §7: C-a inertness＝B-old vs A state hash DETERMINISTIC／C-b step Δ≤+0.05 PASS・+0.19 上限・超過 FAIL／C-c save・C-d load Δ≤+0.05/+0.10／C-e peakWS Δ≤+10MB/+30MB／C-f 新形式 reference arm・battle 窓 target 22000 loopback・.104 only・release LTCG・各 arm ≥2 サンプル）**。**コード変更は次工程（未着手）・設計＋基準固定まで完了**。

#### bone/secondary 再導出 rollback test 設計（設計のみ・実装しない・第五批 事前固定基準の統合）

**目的**: full-slot 方式の「outside bone/secondary（0x01E76xxx）は非 capture だが決定論的に再導出される」前提を検証する — semantic restore＋forward 再シミュレーション後、bone/secondary ページが実 T+k と byte-identical かつ漏れ連言発火率 ≤1%。**設計のみ（実装は実装時・scheme 採用＋実装着手判断後）**。

**事前固定（第五批・decision-brief 未確認節＋本 task 第五批項目1・変更なし）**: 判定条件＝restore 後再導出 bone ページが実 T+k と **byte-identical**; 必要 frame≈16 以上（全 action/位相クラス×2P: idle/walk/jump-prep/airborne/apex/descent/landing/hit-onset/hit-recovery・k=1＋transition）; 発火率閾値＝漏れ連言（semantic hash 不変 ∧ bone/full crc 変化）が rollback frame の ≤**1%**（>1% → bone に uncaptured driver → bone/secondary capture 追加 or full-snapshot fallback）。

**検証手順（具体化）**:
1. **参照集合**: (action/位相クラス × player) 毎の実 T+k スナップショット — bone ページ（0x01E76000-0x01E76FFF・4KB×2P）＋ full crc（32MB rdram）＋ semantic hash（full-slot capture セット・`semantic_capture_validator.py` manifest 11seg/16,947B）。既存 23 sparse dump＋coverage run dump（rdram dump 付与時）を初期参照に使用可（密/連続が望ましい）。
2. **restore＋再シミュレーション**: frame T で full-slot capture を書戻し（restore 順序: slotptr→band 0x2020×2→timer→record・structures-first・`semantic_capture_validator.py` 依存順）→ **k frame forward 再シミュレート**（k=1＋transition frame・同一入力列・決定論 scheduler・同一 exe/recipe）→ T+k での bone ページ＋full crc'＋semantic hash' を取得。
3. **判定**: (a) bone ページ（再シム T+k）== bone ページ（実 T+k）byte-identical?（per player・per class・16+ frame 全件）; (b) full crc' == 実 full crc（T+k）?; (c) semantic hash' == snapshot hash（capture 集合不変・restore fidelity）; (d) **漏れ連言発火率** =（semantic hash 不変 ∧ bone/full crc 変化的 frame）／rollback frames ≤**1%**?
4. **受入条件との対応（項目2 full-slot (a)-(e)）**: 本 test は主に **(b) 漏れなし**（連言発火 ≤1%＋restore fidelity full crc'==snapshot crc ∧ semantic hash'==snapshot hash）と **(a) 決定論**（再シミュレーションで semantic hash stable）に対応; (c) desync（実 2P 対戦・seat 間 checksum）は本 test の範囲外（online run 要・実装時受入）; (d) KB級（16,947B≪32MB）は静的に成立済; (e) OFF 時不変は別ゲート（env OFF state hash baseline 一致）。
5. **fallback 発火との対応**: (d) >1% または (a) 不一致 → **bone に uncaptured driver あり** → 選択肢＝(i) bone/secondary ページの capture 追加（dynamic 413B／ページ 4KB／per-player block ~100B 級・KB級維持）or (ii) full-snapshot fallback 許容（高頻度・高コスト）— **いずれを取るかは実装時判断（ここでは決定しない）**。連言発火（full snapshot fallback トリガー (i) restore fidelity 失敗）は本 test の発火率と同一意味論（bone staleness → 漏れ → fallback）。
6. **prior（第五批・参考・証明ではない）**: オフライン 253 ペア — bone ページ 89.9% stable・entity-static 17 ペア中 16 の bone 変化は全例 gF18/tick（capture 済み）変化を伴い・gF18/tick static で bone 変化 0/253 → 再導出可能の prior favourable。**相関は再導出の証明ではない・本 test で確定（実装時）**。

**実施前提（実装時・本 task では実施しない）**: semantic capture/restore 計装実装（env `PS2X_SEMANTIC_STATE`・既定 OFF・項目2 仕様）＋ rollback 再シミュレーション harness（save@T→restore→同一入力再実行）＋ rdram dump/bone ページ取得チャネル。設計正典: `reference/semantic-implementation-design.md`（ホスト側／ゲストコード改変の分割・ゲストパッチ 0 期待・パッチ追跡テンプレート付き・§6 切替機構・§7 A/B 基準・§8 harness）。**実装ゲート: scheme (b) 本命採用（条件付き）決定済・実装着手承認済（2026-12-18・コード変更は次工程）**。

## 関連

- `reference/approach-native-rethink-design.md`（native-first 設計・§3.2 semantic 領域特定・§14 確定計画）
- `reference/semantic-evidence-probe-runbook.md`（E1-E4 証拠 run＋性能 probe P2→P1→P3 の実行 runbook・承認待ち・2026-12-18 新設）
- `reference/semantic-state-mapping.md`（semantic state マッピング正典・補足 14x/14y）
- `tasks/2026-12-17-post-c1-step-prof-probe.md`（主線 step1＝step 再プロファイリング probe・前提）
- `reference/ghidra-ee-environment.md`（Ghidra 解析環境・Step 3）
- seat log: `scratch/probe_stepdeep_104_p1_e_off_a1_seat{1,2}_err.log`（probe data・full top-64）

### 検証結果（2026-12-18・A/B 測定＋rollback test）

**Rollback test（採用確定条件2）**: `semev_rollback_T7100`（T=7100 K=16・release exe manifest `ea4fa58ef3107a91`）— **verdict=PASS**: restoreOk=1 fidelityOk=1 resimOk=1 boneMatch=1 crcMatch=1 semMatch=1 conjFires=0 conjRate=0（≤1% 基準充足）・refSem==resimSem（`0xbc132bad0c3208c5`）・refCrc==resimCrc（`0x68b00e0d0d5bed13`）・rollback 後も実行は 8700 frame まで正常継続（exit 0・46s）。capture frame=7100 valid=1 bytes=16947。ログ: `scratch/semev_rollback_T7100_K16_err.log`（判定行 `[semantic:rollback]`）。

**A/B 測定（§7 事前固定基準・2サンプル/arm・vs2p_fight_run T=22000・seat1・armA=3de11b3 / armBC=89bc332）**:
- **C-b step Δ=−448µs / C-c saveState Δ=−9µs / C-d load Δ=−205µs / C-e peakWS Δ=−4.6MB — 全 PASS（B-old は A より遅くない）**。ただし noise 支配（A_s2 step avg ~8.0ms・C_s2 wall 484s の outlier あり・方向は安全側＝negative delta）。
- **C-a inertness: FAIL（事前固定のまま）** — `sched` が vblank 100 で相違（A=`e20dffbc2dd9c072` vs B=`ae304fa148027b7a`・各 arm 内 2 サンプルで完全一致＝systematic）。**guest 可視フィールド全項目（ram/ctx/eeCycle/heapEnd/parts_*24/rng）は全共通 vblank で IDENTICAL → guest inertness は実証済み**。sched 相違の原因＝**サンプリング点でのホスト側 scheduler 過渡内部状態**（`EeScheduler.cpp:1156-1175` scalars: m_sliceEndCycle/m_nextDeadlineCycle/m_currentThreadId/ready queue 長/deadline・pending 数等＋per-thread tid/pc32/status/priority/waitReason＋semaphore/eventflag）— vblank 境界サンプリング時点の処理stage race の artifact・guest 挙動への影響なし（guest fields 全一致・対戦進行一致・rollback resim 一致）。`parts_sextra`（host 関数ポインタ handler.handler/gsVSyncCallback 含む・`EeScheduler.cpp:3969-4022`）は A/B で IDENTICAL → handler アドレス不変（**layout 依存は存在しない**・仮説は否定）。**ゲート修正（inertness を guest 可視フィールドに限定・sched 除外＋根拠記録）はユーザー判断待ち（§7 事前固定基準の変更）**。
- **C-f（reference・pass/fail なし）: contaminated** — per-load cerr 観測ログ（`ggpo_session.cpp:1400` `[ggpo:semantic] load frame=`・std::cerr unitbuf 即時 flush）が load を stall: C load avg 651ms（s1・n=13）/1901ms（s2・n=47）vs A/B 4-10ms（C min 5.1ms＝非ログ load は通常速度）→ KI-44/ev 教訓（本機 WriteFile ~0.5s/frame・`decisions/2026-12-17-semantic-ev-observability-fix.md`）の再現。resim cascade（load 数 15→47）→ wall 484s outlier。**semantic 観測の整合性は実証**: C_s1 `[ggpo:semantic]` 12 行すべて fidelity=1 leakConj=0（liveSem==savedSem・liveCrc==savedCrc）。**fix＝観測ログのバッファ化（承認範囲内 flaw 修正・observation path・env ゲート・semantic mode のみ）＋ C 再測定（rebuild ~43分）**。
- **決定論ゲート**: 同一 exe ON/OFF 87/87（C1-C5・既存）＋ A_s1 vs A_s2 DETERMINISTIC（`r011_state_hash_compare.py`・本ラウンド検証）＋ cross-build guest fields 全一致（本ラウンド）→ **guest 決定論は実証**。cross-build `sched` 相違は host 側 sampling artifact（上記）。

**実行環境注記**: A/B・rollback は .104 local（正典 exe・release LTCG）。.114 ゲートは PASS（12:11:39 JST・cpu 0%・recording False・free 26658MB）だが cross-host rollback は今回不実施（.114 に semantic exe 無し・build ~40分・runOnly は Interactive principal 要・headless S4U リスク・主線は .104 で完結）。判定 run の既定 exe＝.104 正典。

### 裏取り（2026-12-18・静的／ソース検証のみ・新規 run なし・rebuild なし）

**C-a: sched の save/restore 対象可否＋相違要素絞り込み＋systematic 説明**
- **sched は save/restore 対象でない — state hash サンプリング／出力専用**: semantic capture＝11 guest RDRAM segment（`semantic_state.h:48-73`・slotptr 0x002FC508/C・timer 0x0030B2BC・health 0x00AAED58/0x00AB0D78・record 0x01E51440/0x01E5152C・bone 0x01E76000・slotBase/p64 obs・typeTable・計 16,947B）— **host scheduler 状態（EeScheduler の m_threads/m_semaphores/m_readyQueues 等）は capture 対象外**。`fp.schedHash`（`EeScheduler.cpp:1175-1233`）は emission 専用（`:4037` `[r011:state-hash] sched=`）で save/restore consumer ゼロ。rollback harness は guest segment のみ capture/restore・scheduler 状態は resim で再生成。→ **sched は observation fingerprint であり、save/restore 経路一切非関与**。
- **相違要素の絞り込み（既存ログ＋ソース）**: vblank=100 A_s1 vs B_s1 — eeCycle=491529900／heapEnd=0x1fcb180／ram=0x3a1f300ee7ee1cc0／ctx=0x7d2dca8fd0b1c27a／rng=0x89cd31291d2aefa4 全一致・**state-parts 行は byte-identical**（parts_sched/parts_ready/parts_pending/parts_deadline/parts_alarm/parts_sextra 等全一致）・**top-level sched のみ相違**（A=0xe20dffbc2dd9c072 vs B=0xae304fa148027b7a）。parts_sched（schedPartsHash・`:3866-3875`）は sliceEndCycle/nextEventCycle/runningThreadId/next*Id を含むが一致 → **当該 scalars は同一**。相違は schedHash 固有構成要素に絞り込まれる: **m_nextDeadlineCycle（:1159）・m_currentThreadId（:1160・runningThreadId と異なる場合）・container sizes（deadlines/pendingInvocations/semaphores/eventFlags/alarms/readyQueues[q].size・:1166-1173）・per-thread pc32/status/priority/waitReason（:1192-1200）・semaphore count/waiters.size（:1213-1216）・eventflag bits（:1229-1230）**。parts_pending/parts_alarm＝FNV offset basis（empty・両者）→ pendingInvocations.size()=0・alarms.size()=0 は同一。
- **相違要素の正確な特定は既存ログから不可**（final hash のみ emission・per-component 出力なし）。**特定に必要な最小計装（実施しない）**: env フラグ（例 `PS2X_R011_SCHED_DETAIL=1`）背後の per-component emission — 各 [r011:state-hash] サンプルで scalars 配列（17 値）＋per-thread 行（tid/pc32/status/priority/waitReason）＋semaphore 行（id/count/waiters）＋eventflag 行（id/bits）を出力 → A・B 各 1 run を vblank 100 まで実行し component を diff。~2 run＋小規模コード追加。
- **systematic と artifact の両立（systematic＝arm 内 2 サンプル完全一致、race 説明との両立）**: A_s1==A_s2・B_s1==B_s2 → schedHash は **exe の決定的関数**（wall-clock noise ではない）→ A vs B の相違は systematic（per-exe 再現）。従来の「sampling race」表述は不正確 — **正確には決定論的 stage/state ずれ**（race は非決定論を示唆するが A_s1==A_s2 で否定）。vblank 境界サンプリングは、各 exe の host 実行プロファイル（コードレイアウト → フレーム内 host 操作順序 → サンプリング時点でどの内部状態が live か）の決定的関数である処理 stage の host scheduler 内部状態を捉える。本命仮説: **m_currentThreadId**（サンプル時点の host が "current" とマークするスレッド — host 操作順序により per-exe 決定論的・guest 不可視: guest thread context は同一、current マークの前後は guest 状態を変えない）。**behaviorally inert** の証拠: (1) guest fields（ram/ctx/eeCycle/rng/heapEnd）全共通 vblank 一致、(2) 全 parts_* content 一致、(3) rollback resim bone/crc/sem 一致、(4) 対戦進行一致、(5) pending/alarm 両者 empty。systematic（per-exe 決定論）＋ inert（guest 影響なし）は両立 — 決定論的＝guest 影響ありではない。
- **C-a ゲート修正はユーザー判断待ち（§7 事前固定基準の変更）**: 推奨＝inertness ゲートを guest 可視フィールドに限定（sched 除外＋根拠記録）。理由: guest inertness 実証済・sched 相違は behaviorally inert な host 側 sampling 状態。代替（per-component 再現調査）は重く価値低（上記最小計装＋2 run 要）。

**C-f: 観測ログバッファ化の最小修正案＋再測定確認項目＋実コスト判定基準**
- **原因確定**: `ggpo_session.cpp:1400` `[ggpo:semantic] load frame=` は load 毎 raw `std::cerr << ... << std::endl`（~10 の << 演算＝unitbuf 下で ~10 flush/load）— C_s1 は 12 行/13 load（ログ付き load ~700ms 毎・min 5.1ms＝非ログ load は通常速度）→ load avg 651ms/1901ms vs A/B 4-10ms。KI-44/ev 教訓再現（本機 WriteFile ~0.5s/frame）。resim cascade（load 数 15→47）→ wall 484s outlier。
- **既存バッファリングパターン（repo 内・対応対象）**: (i) ev 計装集約 — `ggpo_session.cpp:365` `std::ostringstream evLine;` ＋ :430 `flushStallBuf()` run-end one-shot flush；(ii) seat log — :802 `std::ostringstream line;` ＋ :432 `flushSeatLog()`（"317s was dominated by ~1.3s/frame unbuffered [ggpo:seat] writes... accumulate in memory, one-shot flush at run end"）；(iii) KI-44 emission — `EeScheduler.cpp:4026+` "buffer the emission into one string and write it once"（ostringstream → single write）。[ggpo:semantic] load log:1400はいずれのパターンも未使用（load 毎 raw cerr）＝flaw。
- **最小修正案（バッファ化・既存パターン対応）**: 主案＝メンバ `std::ostringstream` に集約（evLine :365 / seat :802 と同型）＋ run-end flush 一覧（:429-434）に `flushSemanticLoadLog()` 追加で one-shot 書き込み — per-load 観測を single flush で保持。代替／補完＝**anomaly-only**（ログを `if (!semFidelity || !crcFidelity || leakConj)` でゲート — clean load は無出力; C_s1 12/12 clean → 0 行; ~1 行変更・clean 時 stall 完全除去）。いずれも observation path のみ・env ゲート（semantic mode）・guest 不変。
- **修正後 C 再測定で確認すべき項目（記録・実施しない）**: (1) load avg が A/B レベル（~4-10ms）に復帰 — ログ付き load ~700ms 消滅；(2) n（load 数）が ~15 に戻る（47 の resim cascade 解消）；(3) wall が run 毎 ~30s に戻る（484s outlier 解消）；(4) 観測保持 — anomaly 行（fidelity=0/leakConj=1）は引き続き出力、またはバッファ行が run-end flush；clean-run 検証（fidelity=1 leakConj=0）は run-end flush で可能；(5) peakWS/saveState/step が A/B と不変（semantic capture 16,947B は negligible）。
- **semantic mode 実コスト判定基準案（再測定判定用）**: load avg ≤ ~2× A/B（A/B 4-10ms＋semantic 検証 hash ~4-8ms → ≤~20ms 想定）；saveState avg ≤ A/B＋~5ms（semantic capture＝16,947B 書き込み＋semanticHash/fullRdramHash ~ms）；step avg ≈ A/B（per-step overhead なし — 切替は ctor/セッション開始・hot path 不変）；peakWS ≤ A/B＋~1MB（capture buffer negligible）。load avg がこれら超 → 実 semantic overhead 有（調査）；範囲内 → C-f は純粋にログ artifact。
- **.114 非接触記録（本指示・2026-12-18）**: 本指示の裏取りは静的／ソース検証＋既存ログ解析のみ（新規 run・rebuild 禁止）→ .114 で検証可能な該当作業なし（裏取りは全て local のソース／ログ照合）→ **.114 非接触**（録画プロセス非接触制約＋判定 exe 非上書きを維持）。前回 .114 ゲート PASS（12:11:39 JST・cpu 0%・recording False・free 26658MB）は検証結果節「実行環境注記」に記録済（cross-host rollback は今回不実施・主線は .104 で完結）。

### C-a ゲート修正＋C-f fix 実施＋C 再測定（2026-12-18・検証完了・§7 全 PASS）

**C-a ゲート修正（§7 変更・ユーザー承認済・実施済）**: inertness ゲートを guest 可視フィールド（ram/ctx/eeCycle/heapEnd/parts_*24/rng）に限定し top-level `sched` を除外＋根拠記録（sched は save/restore 対象外・state hash emission 専用・behaviorally inert — 裏取り節参照）。`tools/analysis/r011_state_hash_compare.py` に `--exclude <csv>` 追加（除外 field は EXCLUDED_DIFF として報告・verdict 不参加）。**検証（既存 A/B ログ・新規 run なし）**: A_s1/A_s2 vs B_s1/B_s2 `--exclude sched` → common_vblanks=220・EXCLUDED_DIFF {sched}・**verdict=DETERMINISTIC `fields_first_diff={}`** → C-a PASS（guest inertness 実証）。

**C-f fix（vendor `df2d2e5`・local のみ／upstream push 禁止）**: `ggpo_session.cpp:1400` の per-load `[ggpo:semantic]` cerr（~10 の `<<`＝unitbuf 下 ~10 flush/load）→ メモリバッファ化（`m_semanticLoadBuf`＋append counter＋valve 256＋`flushSemanticLoadLog()` destructor 435 run-end flush＋stub no-op 1863）— KI-46 sibling pattern（checksum 1148-1168／seat 802／evLine 365 と同型）。observation path のみ・env ゲート（semantic mode）・guest 不変。**高速事前チェック**（ninja dev 増分・対象 TU compile＋link・exit:0・31秒）PASS → **Release LTCG rebuild**（`semev_cf_release_build`・exit:0・38分・exe 57314304B @13:45:42・manifest `3fb50484d01a2530`・run-exe gate RELEASE_OK／flagcheck PASS・Strata 維持 normal 増分）。

**C 再測定**（`semev_c_remeasure`・2 サンプル・asset 4400 vs2p・target 22000・release exe `df2d2e5`・.104 local・armBC/ 旧判定 exe 非接触・新 exe `semev_cf/` バックアップ済）:
- **Timing PASS**: load avg **9231/7931µs（9.2/7.9ms・n=3/16）** ≤~20ms ✓（旧 contaminated 651/1901ms 解消）；saveState **1202/1189µs** ≤ A/B（1232/1223µs）＋5ms ✓；step **6839/6697µs** ≈ A/B（7575/7127µs）✓；peakWS **1852.6/1887.1MB** ≤ A/B（1890.9/1886.3MB）＋1MB ✓。wall **265/256s**（旧 484s outlier 解消）。
- **rollback 数 normal 化**: 旧 13/47 → 新 3/16（stall が余計 rollback を誘発していた＝fix 効果の整合証拠）。
- **決定論ゲート**: s1 vs s2 `--exclude sched` → hashes=220・common_vblanks=220・全 guest fields＋全 parts_*（parts_sched 含む）identical・**verdict=DETERMINISTIC `fields_first_diff={}`**。
- **semantic 観測**: `[ggpo:semantic]` 行 **0**（`[ggpo:cfg] semantic_state=ON` で mode ON 確認）。flush 機構は checksum（16499 行全出現・valve 16384＋destructor flush 残 115 行＝destructor 実行）で実証 → 0 行は **short clean run で valid semantic load append 無し（buffer 空）**・flush regression ではない。semantic fidelity は独立検証済（rollback test fidelityOk=1／semMatch=1＋旧 C 12 行 fidelity=1 leakConj=0）。
- **C-f 判定: PASS**（timing 基準全充足＋決定論ゲート PASS）。

→ **design §7 全項目 PASS（C-a〜C-f）＋rollback test PASS（条件2 充足）。semantic state 実装（scheme (b)）の検証は完了。** 残るはユーザー判断項目（条件1 scope 裁定／既定化／wakeup C10／11b／11e）。既定化は実施しない（既定は旧形式・新形式 env 既定 OFF 維持）。

### semantic 観測 in-run 検証（2026-12-18・harness vehicle 不一致＋0 行 cause isolation＋観測 path 健全性）

**指示**: `[ggpo:semantic]` load 行の in-run 出力（fidelity/leakConj＋load stall なし）を確認。提案 vehicle＝rollback harness（T=7100 K=16）。

**harness run（`semev_rollback_cf`・df2d2e5 release exe・T=7100 K=16・semantic ON・armBC/ 判定 exe 非接触・旧ログ `semev_rollback_T7100_K16_err.ea4fa58.log` バックアップ済・exit:0・43s）**: `[semantic:rollback]` 3 行 **verdict=PASS**（restoreOk/fidelityOk/resimOk/boneMatch/crcMatch/semMatch=1・conjFires=0）・capture frame=7100 valid=1（battle entry 5501 後）・semHash `0x86bd1d895c68d2cb`／fullCrc `0x2b08d3a4fdc3bc53` が**旧 ea4fa58 と完全一致** → **C-f fix（df2d2e5）は semantic capture/restore を壊していない（regression PASS）**。ただし **`[ggpo:semantic]` 行 0** — **vehicle 不一致確定**: harness＝localplay（`main.cpp:684-883` が captureFullSlot/restoreFullSlot を直接呼出・onLoadGameState/GGPO session 非経由）→ `[semantic:rollback]` verdict 行的み出力・`[ggpo:semantic]` load 行は**生成しない**。

**0 行 cause isolation（新 C s1:3／s2:16 rollback 全滅・3 候補）**:
- **flush path 除外**: checksum（s1 16499／s2 16523 行全出現）が KI-46 同型 buffering＋run-end flush 稼働を実証（`[ggpo:semantic]` も同型・destructor flush＋valve 256）。
- **capture valid 判定 除外**: harness valid=1（battle 7100）＋旧 C 12 valid 行（frames 707-8657・fidelity=1 leakConj=0）＋**df2d2e5 差分で capture 無変更確定**（変更は destructor flush `:432`／`flushSemanticLoadLog` 新設 `:1003`／onLoadGameState 出力 buffer 化 `:1408`／stub `:1860` のみ；`semSlot->semantic.valid` 条件 `:1402`・onSaveGameState capture `:1292-1294`・semantic_state.cpp captureFullSlot/resolveLayout いずれも**未変更**・行フォーマット同一）→ 「C-f fix が capture を壊した」（regression 仮説）は**確定で否定**。
- **append 条件（`semSlot->semantic.valid` `:1402`）＝停止点**: rollback 19 回全て valid=false。capture ロジックは ea4fa58 と同一（旧 C が 707-8657 で valid 実証）＋ring 上書きは valid=false を説明しない（上書き先も ≥707 なら valid=true）→ 新 C の rollback は **valid 範囲外**。**(推定・未確定 — fast env は PS2X_ONLINE_INPUT_LOG off・rollback frame 非記録): 状態初期化前（<~707・初期 sync バースト）**。旧 C は stall が valid frame（707+）の rollback を誘発（12 行）；C-f fix が stall 除去 → 新 C の自然 rollback は初期化前 invalid frame に集中 → 0 行。

**観測 path 健全性（合成証明）＋ gap**: mechanism は実証済（旧 C 12 行＝capture＋check＋emission の end-to-end 実証）＋df2d2e5 の capture/check は ea4fa58 とコード同一（差分確定）＋flush 実証（checksum 同型）＋capture valid 実証（harness）→ **観測 path は df2d2e5 で健全（defect ではない）**。**gap**: df2d2e5 自身の `[ggpo:semantic]` 行実証は未取得 — clean loopback の rollback は初期化前（valid append 無し）；実 online（valid frame の network rollback）なら出力するが loopback は再現しない。df2d2e5 での実証は valid-frame rollback を生む run 要（loopback では安定しない）。**load stall なし 検証済**: 新 C load avg 9231/7931µs・max 10508/11431µs（旧 651/1901ms 解消）；ただし新 C は valid rollback 0 → semantic 書き込み 0 で stall fix は実 semantic 行で stress 未実施（load は無条件に clean）。

**結論**: `[ggpo:semantic]` 観測 path は健全（capture＋check＋flush 実証）；0 行は append 条件未充足（invalid-frame rollback）で flush/capture flaw ではない；harness はこの行種の検証 vehicle にならない（localplay path・`[semantic:rollback]` は別経路だが fidelity は独立検証済）。

### 条件1 scope 裁定確定＋task2/task3 指示（2026-12-18 ユーザー決定）

- **条件1 scope 裁定＝確定**: scope＝「対戦到達可能 class 全称＋全 id 静的補完」、**条件1＝確定（充足）扱い**（以前の「部分充足／scope 裁定ユーザー待ち」は superseded）。採用確定条件（1＋2）両方充足（条件1 確定＋条件2 rollback PASS）。正典: `decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`「条件1 scope 裁定の確定」節＋design §（line 87 更新済）。
- **既定化＝まだしない（別判断）**: 既定は旧形式・新形式 env 既定 OFF 維持。**既定化判断の前に task2 実証 run が必須**（新 exe df2d2e5 の `[ggpo:semantic]` load 行実証＋semantic 書き込み込み load stall 確認）。
- **task2 指示（ユーザー決定）**: loopback vs2p＋input logging（.104 local 2seat・semantic ON＋battle 入力＋`PS2X_ONLINE_INPUT_LOG`・`-SessionAt ready`＋非対称入力＋frame_delay 最小＋target battle entry+~2000）で **1 run**。受入条件＝`[ggpo:semantic]` load 行 1 行以上（frame 明記・fidelity=1・leakConj=0）＋load avg/max と stall 有無（旧 651/1901ms 級でない）＋rollback/invalid 回数。**0 件の場合は rollback 先フレーム実測で原因確定して報告・次方式（.114 LAN／人工遅延計装等）は判断待ち**（自己判断で進行しない・合成証明受け入れにも切り替えない）。
- **task3（wakeup C10）＝任意補完（並行・非ブロック）**: ノックダウン 94/96 窓（f7106-7137）内の押しで 1 run、wakeup class 証拠取得。

### task3 wakeup C10 結果（2026-12-18 実施・negative・入力発火検証済・次方式は判断待ち）

- **構成**: .104 localplay（ninja dev exe・flush 修正 0a4da45 同梱・dev exe は性能比較対象外）＋ ON（`PS2X_SEMANTIC_EVIDENCE=1`）/ OFF（決定論ゲート基準）直列 2 run・exit 0/0・elapsed 1分22秒。P1＝C7 踏襲（接近＋グレイブシュート SQUARE+TRIANGLE 7000-7010・target 8000・`docs/ai/tmp/semev_c10_p1.txt`）／P2＝`4500:4540@START|7106:7116@SQUARE|7122:7132@CROSS`（C7 の 7300/7500 押しを 94/96 窓 f7106-7137 内へ移設）／v5 recipe（state load 4400・GS pcsx2・STATE_HASH 100）。
- **決定論ゲート＝PASS**: `tools/analysis/r011_state_hash_compare.py` ON vs OFF → `verdict=DETERMINISTIC fields_first_diff={}`（両 80 hashes・common_vblanks=80・全 30 field 一致: ctx/eeCycle/heapEnd/parts_*/ram/rng/sched）＝E1-E4 計装非干渉（read-only）。
- **wakeup 証拠＝未取得（自動復帰・窓内押し無効）**: ON log [ev4] per-frame — P2 連鎖 79(f7100-7105)→94(f7106-7110・ssig_P2=0xaa6cc348)→96(f7111-7137・ssig_P2=0xbc68b1ae 一定)→0(f7138 自動復帰・ssig_P2=0xf04f665)。**窓内 P2 押し（SQUARE 7106-7116／CROSS 7122-7132）でも p2act 変化なし・ssig_P2 一定＝wakeup roll/攻撃不発生**。
- **入力発火検証（script-miss でない）**: ON log に `[input:script] P2 frame=7106 press SQUARE`＋`P2 frame=7122 press CROSS` 存在＝押しは入力層へ到達。ただし p2act 不変 → **解釈確定: ノックダウン状態（94/96）中のボタン入力はゲーム側で無効化（hit-stun）＝wakeup は自動復帰（96→0）**。
- **判定**: C10 仮説（窓内押し→wakeup 証拠）は **不支持**。wakeup class は依然証拠不足（復帰は自動遷移で独立 action class でない／ノックダウン中ボタンは無効）。他入力（方向 roll／復帰フレーム精密タイミング／他ボタン）での取得 or「wakeup＝自動遷移（独立 class 不在）」の確定は **ユーザー判断待ち**（自己判断で進行しない・task2 0 件時規律と同趣旨）。
- **成果物**: `scratch/semev_c10_on_err.log`（1219285B・E1-E4 証拠行）／`scratch/semev_c10_off_err.log`（66322B）／脚本 `docs/ai/tmp/semev_c10_run.ps1`＋`semev_c10_p1.txt`（tmp・gitignore・archive 対象）。

### task2 vs2p 実証 run 結果（2026-12-18 実施・PASS・受入基準全て充足）

- **構成**: .104 local 2seat loopback（`online_seat_launch`・同時起動・csSync start barrier 534ms）＋flush 修正 judge exe（`scratch/build/PS2Recomp_unified_release_ltcg_114`・vendor 0a4da45・manifest `e5c25fe1f2892641`・flagcheck PASS・run-exe-gate RELEASE_OK）＋**DLL 29 個隣接**（.114 ビルドツリー由来・GGPO.dll 71168B 等・サイズ一致検証済）＋semantic ON（`PS2X_SEMANTIC_STATE=1`）＋frame_delay=1（最小・指示）＋target 8500（battle entry+~2000・指示）＋StateLoadAt 4400（`asset_4400_vs2p_p2.bin`）＋csSync=1（battle entry 前提・task:145/:162）＋ObsChecksum＋InputLog＋SceneTrace。**非対称入力**: seat1＝実証済み mash `vs2p_mash_p1.txt`（entries=345・DOWN@3000+START@4500+RIGHT@5600+SQUARE mash 5760+）／seat2＝`4500:4540@START|5600:5750@LEFT`（確認＋接近のみ・受動・entries=2）。
- **SessionAt 逸脱（ユーザー報告済）**: 指示の `-SessionAt ready` は**未設定＝既定 battle entry trigger を使用**。根拠: `decisions/2026-12-15-phase-b-charselect-snapshot-redesign.md`:129/:147 **ready-barrier trigger 不発検証済**（state9c done 値 {0x13,0xd} 未達 → `sessionTrigger = trusted && scene==2 && doneEdge` 恒常 false → session 開始せず save n=0/inBattle=0 → 廃止推奨）＋current code も同分岐（main.cpp:2396 ready・doneEdge 必須 vs :2400 既定・検証済有効経路）。本 run は entry-gate `checksum MATCH frame=5505 → starting GGPO` で session 開始を確認。
- **r1 失敗の根本原因と修正**: r1（16:47・seat1 exit=2・600s timeout）は**両 seat ログ 0 バイト**＝起動前ハング。根本原因＝`_114` ツリーに exe＋manifest のみ返却（relay artifact return 仕様）で **Windows DLL 解決は exe ディレクトリ起点** → ロード時ハング（`semev_rollback_test_run.ps1`:50-53/:61 の隣接要件が先人已知・task2 wrapper 未実装だった）。修正＝.114 ビルドツリーから DLL 29 個コピー＋wrapper 書き換え（csSync＋seat2 確認入力＋DLL 隣接 precheck＋manifest id 検証＋60s boot check＋seat exit gate 非ゼロ throw）。r2 boot check OK（out 18226B×2／err 153184/149192B）。
- **受入基準判定（:1250・全 PASS）**:
  - **load 行**: seat2 **66**＋seat1 **1**（≥1 ✓）／frame 明記（session 相対 256-2986＝battle 窓内 valid-frame）／**全行 fidelity=1 leakConj=0（違反ゼロ・rg `fidelity=0|leakConj=1` → 0 match）**／全行 liveSem==savedSem＋liveCrc==savedCrc（restore fidelity）。
  - **load timing**: `[ggpo:timing] load n=66 us min/avg/max=5273/8123/11287`＝**avg 8.1ms／max 11.3ms** — 旧 contaminated 651/1901ms 級でない（約 1/80〜1/170）／**stall なし**。
  - **rollback/invalid**: **seat2=66／seat1=2**（非対称実証: seat1 mash 攻撃 → seat2 予測乖離・rollback は被攻撃側に集中）／**invalid=0**（両 seat parse invalid=0）。
  - **run 終了**: `loop end frames=8500 inBattle=1`（target 到達・対戦状態）／exit 0/0／elapsed 1分33秒。
- **flush 修正の実効実証＋:1242 gap 解消**: 66 行 < valve（`kSemanticLoadFlushEvery`=256）→ run-end 明示 flush（main.cpp:3012・commit 0a4da45）で全行生存。:1240-1242 の「clean loopback rollback は初期化前 invalid に集中・0 行」gap は**非対称入力で valid-frame rollback を誘発**することで解消（seat2 の受動予測が seat1 の攻撃で連続破綻 → battle 窓内 valid rollback・loopback でも実証可能）。capture/check は df2d2e5＝ea4fa58 コード同一（:1242）・0a4da45 で実証（flush 修正は +1 行 observation のみ）。
- **既定化判断材料**: **既定化判断の前提（valid-frame rollback 実証 run）＝充足**（66 行・fidelity=1・leakConj=0・load stall なし・flush 修正実効実証）。既定化自体は別判断（既定旧形式・env 既定 OFF 維持・:1249）。
- **成果物**: `scratch/semev_vsf2p_r2_seat2_err.log`（149192B・primary evidence）／`semev_vsf2p_r2_seat1_err.log`（153184B）／out.log 各 18226B／wrapper `docs/ai/tmp/semev_vsf2p_run.ps1`（r2 版・tmp・gitignore）／r1 ゼロログは対照証拠として残置（`semev_vsf2p_seat{1,2}_{out,err}.log` 0B）。

### task3 wakeup C11 方向 roll 検証結果（2026-12-18 実施・窓内証拠なし → wakeup＝自動遷移 確定・復帰時乖離は観察記録）

- **決定根拠**: ユーザー決定 2026-12-18「方向rollだけ追加検証 — ノックダウン窓（f7106-7137）で方向入力（必要ならボタン同時）を試し、wakeup class の証拠が出れば取得、出なければ『wakeup＝自動遷移（独立class不在）』で確定して記録。決定論ゲートも併せて確認」。
- **構成**: C10 踏襲（同一 P1 タイムライン `semev_c10_p1.txt` 流用＝ノックダウン連鎖再現・同一 dev exe・同一 asset・ON→OFF 直列・target 8000・v5 recipe）。P2＝`4500:4540@START|7106:7110@LEFT|7111:7116@RIGHT|7117:7122@UP|7123:7128@DOWN|7129:7133@DOWN+SQUARE|7134:7137@RIGHT+TRIANGLE`（窓内 6 分割＋ボタン同時）。方向トークンはソース検証済（main.cpp:461-464 localplay lpMask／:1249-1252 online パーサが UP/RIGHT/DOWN/LEFT サポート・`+` 結合は SQUARE+TRIANGLE 実績）。exit 0/0・elapsed 1分22秒。
- **入力発火検証（全 7 press 確認）**: ON log `[input:script] P2` — START 4500＋LEFT 7106＋RIGHT 7111＋UP 7117＋DOWN 7123＋DOWN+SQUARE 7129＋RIGHT+TRIANGLE 7134＝方向入力は入力層へ到達（script-missではない）。
- **決定論ゲート＝PASS**: `r011_state_hash_compare.py` ON vs OFF → `verdict=DETERMINISTIC fields_first_diff={}`（両 80 hashes・common_vblanks=80・全 30 field 一致）＝E1-E4 計装非干渉＋方向入力の決定論破壊なし。OFF log は [ev4] 非存在（EVIDENCE=0 確認）。
- **窓内 wakeup class 証拠なし（方向入力は hit-stun で無効）**: [ev4] f7106-7137 の p2act/ssig_P2 が **C10 と完全一致** — 79(f7100-7105・ssig 0x45ec3271)→94(f7106-7110・0xaa6cc348)→96(f7111-7137・0xbc68b1ae 一定)。**全 press frame（7106/7111/7117/7123/7129/7134）で p2act 変化・ssig_P2 乖離なし**＝C10 のボタン所見（hit-stun 中入力はゲーム側無効化）が方向入力にも適用。
- **復帰時乖離の観察（f7138+・窓外・state 身份不明・clean な方向rollではない）**: C11 復帰 f7138 p2act=149(ssig 0xcd528f34)→f7142 150(ssig 0x348bbdf0・f7249+ まで 100+ frame 持続)＋**P1 も乖離**（p1act 0→76@f7150・ssig 0x170a9081→77@f7189・ssig 0xc1235721）。C10 は f7138 p2act=0(ssig 0xf04f665＝neutral・安定)・P1も 0 維持。**C11/C10 とも f7995-7999 で neutral 復旧**（p1act=0・p2act=0・ssig 0xf04f665）＝乖離は**遷移的**。乖離は決定論的（ON=OFF gate PASS）かつ C11 の窓末入力（RIGHT+TRIANGLE 7134-7137・復帰の1fr前）と相関（C10 最後入力は CROSS →7132・復帰の6fr前）→ **復帰時入力バファリング推定**（ late 入力が復帰時に一時的 action 状態を誘発）。149/150/76/77 は既知ノックダウン連鎖（71/77/79/94/96/0）に非存在＝身份不明・復帰後発生＋遷移的＋P1 反応伴う＝**wakeup class（窓内方向roll）ではない**。
- **判定**: **ノックダウン窓（f7106-7137）内で wakeup class 証拠なし →「wakeup＝自動遷移（独立class不在）」で確定**（復帰タイミング f7138 固定・方向入力は C10 ボタンと同様無効）。復帰時乖離（149→150＋P1 76→77・遷移的・身份不明・バファリング推定）は観察として記録 — 窓内 wakeup ではなく復帰後状態の差であり、条件1（対戦到達可能 class 全称＋全 id 静的補完）の確定には影響しない。149/150 の身份（action table 照合）は別調査候補（現スコープ外・判断待ちではないが非ブロック）。
- **成果物**: `scratch/semev_c11_on_err.log`（1220838B・[ev4] 2481 行 f5519-8000）／`semev_c11_off_err.log`（66499B）／out.log 各 18212B／脚本 `docs/ai/tmp/semev_c11_run.ps1`（tmp・gitignore）。
