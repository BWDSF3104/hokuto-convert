# R010 実装方式比較と最終アーキテクチャ案

**Status**: 進行中
**Date**: 2026-11-26
**Next Action**: Return target=0x0 は callback sentinel として分類済み。次は R003 syscall 候補分類、R004 warning 分類、R006 GIBM 解析を並行し、CD invalid path / dynamic entry の次の実質 blocker を特定する。Phase 06 は保留。

## 意図 / 背景

方式 A（PS2Recomp 静的再コンパイル主体）／B（再コンパイル＋独自置換）／C（ゲームロジック再実装）を、選定基準 1〜6 で比較し、再現性が高く開発コストの低い方式を提案する。方式は事前に固定しない。

## 調査結果 / 変更内容

### 比較（根拠は R001・R007・R008・R009 の確定情報）

| 基準 | A: 再コンパイル主体 | B: 再コンパイル＋独自置換 | C: ロジック再実装 | D（追加候補）: PCSX2 上にロールバック |
|---|---|---|---|---|
| 1. 原作挙動一致 | 高（原作コードそのもの） | 高（CPU 部は原作コード） | **中**（観測範囲のみ。バスケ・永久コンボ等のバグ挙動の再現が困難） | 最高（エミュレーション） |
| 2. 対戦システムの再現可能性 | 中（GS/VU・スタブ依存） | 中〜高 | 高（自作で制御） | 高 |
| 3. 実装工数 | 大（GS/VU 未完成・ゲーム固有スタブ） | 大〜中 | 大（演出・音声・アニメの再構築） | 中（PCSX2 フォーク＋決定論化） |
| 4. 高画質化の自由度 | 中（GS 命令再現に依存） | **高**（GS 描画を自作に置換） | **最高**（最初から高解像度） | 中（内部解像度アップスケール頼み。AI 補完は後処理） |
| 5. ロールバック適合性 | 低〜中（guest 全体の状態保存＋意味論修正が必要） | 中（simulation/presentation 分離を作れば可） | **高**（状態を最初から直列化可能） | 低〜中（PCSX2 の save state 再実行一致性が未検証） |
| 6. 保守性 | 中（PS2Recomp 本体が急成長中・API 不安定） | 中 | 高 | 低（上流追随の負担大） |

### 暫定推奨（Phase 05 での最終確定まで暫定扱い）

**主軸: 方式 B（EE 実行コードは PS2Recomp で再コンパイル、GS 描画・音声・入力は Windows 向け自作に置換、simulation と presentation を最初から分離）**
**フォールバック: 方式 C（B がゲートで失敗した場合）**
**追加評価: 方式 D（PCSX2 上のロールバック。仕様書の A/B/C に無い候補として追加提案。ユーザー承認が必要）**

理由:
1. 本作は「バグ込みのゲーム性」が愛されているタイトル（バスケ・永久コンボ・即死コンボ）。方式 C はこれらの**バグ挙動まで再現するコスト**が顕著に高い（R007 で確認）。原作コードを動かす A/B が「原作と同じ入力列で同じ状態」に最も近い。
2. 高画質化（REQ-007/008）は GS 描画の差し替えを要求する。A のままでは GS 命令再現の性能・正確さに縛られる。B は GS 層を自作に置き換えることで高解像度・AI 素材差し替え・UI ベクター化の自由度を得る（R008 で、本作の GS 映像モード書き換えの前例＝640×448→640×480 改造が確認済み）。
3. ロールバック（REQ-005）は B でも成立するが、**R009 の決定論性 5 試験を合格する必要がある**。PS2Recomp の既知の乱数・SIMD・VU・スケジューラ問題（R001）が直接の障害であり、修正量の見積もりが Phase 02 の実測後に必要。

### Phase 05 の分岐ゲート（客观的条件）

| ゲート | 条件 | 不合格時の分岐 |
|---|---|---|
| G1（Phase 02） | 本タイトル ELF で decode 失敗 0 かつ `ps2xRuntime` でブート到達 | 方式 C 主軸へ切替（D を並行評価） |
| G2（Phase 03） | 再コンパイル版で対戦 1 試合完走・PCSX2 とフレーム比較で一致 | 方式 C 主軸へ切替 |
| G3（Phase 08） | 決定論性 5 試験（R009 定義）全合格 | GGPO 実装へ進まない（C での再実装を検討） |
| G4（方式 D 評価） | PCSX2 の save state → 同一入力再実行で状態一致 | 方式 D 棄却 |

### 現状のゲート進捗（2026-11-26）

- G1: boot loop 到達まで解消候補。decode failures 0 は達成。`SetupThread` exclusion を `sp-stackSize..sp` にした実験版 run24 では `EeScheduler:missing-target branch_pc=0x28e514 ra=0x6` が 0 件になり、run24 ログの `run:tick` は 182 行で最終 tick `21840` まで boot loop が継続した。残存 `guest-branch:missing-target Return target=0x0` は callback sentinel として分類済みで、対戦画面到達・PCSX2 一致は未検証。
- G1 blocker 候補評価: `SetupThread(stack=-1, size=0x10000)` が main `$sp=0x1FF0000` を作りつつ callback exclusion を上側 `[0x1FF0000,0x2000000]` に置いているため、callback invocation stack `0x1FEFFF0` が main stack の下側使用領域と重なる。PS2Tek/Play! の参照で main stack は RAM 上位の予約領域として扱われることを確認した。run22 の main `$sp=0x1feffb0` / saved `$ra=0x1feff80` からは実際の使用領域は `0x1FF0000` の下側にあるため、隔離案は exclusion/reserve を main stack 予約領域 `[0x1FE0000,0x1FF0000)` または使用領域と重ならない下側へ移す方向で評価する。第一候補は `SetupThread` の exclusion を `sp-stackSize..sp` にし、callback stack を `0x1FE0000` 以下へ確保する案。runtime の heap hard limit `0x1F00000` と callback floor を静的評価した範囲では `0x1FDC000..0x1FE0000` 確保は衝突しない。実装承認は別途必要。
- G2: 未実施。PCSX2 未導入・フレーム比較未実施。
- G3: 未実施。決定論性 5 試験未実施。
- G4: 未実施。PCSX2 save state 一致性未検証。
- 暫定方式 B は維持。ただし G1 の runtime blocker が解消するまで Phase 06 には進まない。
- 2026-11-26 実験: `SetupThread` exclusion を `sp-stackSize..sp` に変更した結果、callback stack overlap 候補による `branch_pc=0x28e514 ra=0x6` は解消し、tick 10680 まで boot loop が継続した。詳細は `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md`。残存 `Return target=0x0` は `docs/ai/known-issues/KI-20261126-08-ps2entryrunner-return-target-zero.md` として分離した。

### 技術スタックの暫定確定（R001 実測に基づく是正）

- **C++20 に修正**: PS2Recomp は C++20（MSVC 中心にテスト）・CMake 3.20+・SSE4/AVX。仕様書の C++23 は PS2Recomp と統合する上で利得が確認できないため、**B 採用時は C++20 に合わせる**（Phase 06 で確定）。
- 静的解析: Ghidra（PS2Recomp 推奨手順・ExportPS2Functions.java あり）＋ Capstone。
- 描画: Direct3D 11 は「GS 置換層」として暫定維持。PS2Recomp 側の GS 実装は未完成のため統合利得なし（R001）。
- 通信: GGPO（pond3r/ggpo・MIT）を第一候補。UDP/P2P、必要時リレー。
- テスト: GoogleTest ＋ PS2Recomp 同梱 `ps2x_tests`（repo root で実行すること。#351 指摘）。

## Verification

- 比較表の各評価は R001（PS2Recomp 実測情報）・R007（AC 版・バグ挙動）・R008（GS 改造前例）・R009（GGPO 要件）の確定情報に基づく。
- 未確定: G1/G2/G4 の実測（ISO 未受領）。方式 D の PCSX2 決定論性は未検証。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（方式確定まで保留）
- [x] `decisions/2026-11-26-provisional-architecture-b-with-gates.md` を作成
