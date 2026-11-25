# R009 GGPO 適合性・決定論性評価

**Status**: 完了
**Date**: 2026-11-26
**Next Action**: PCSX2 保存状態の再実行一致性試験の設計を ISO 受領後に実行

## 意図 / 背景

GGPO 統合の前に、原作（PCSX2 基準）および再コンパイル候補（PS2Recomp）がロールバックの前提である決定論性・状態保存・復元を満たせるかを評価する。GGPO を組み込むだけでは完成しない。

## 調査結果 / 変更内容

### 確定（GGPO 公式 Developer Guide・pond3r/ggpo・MIT）

ゲームエンジンが満たすべき 3 条件:
1. シミュレーションが完全決定論的（同一状態＋同一入力で 1 フレーム進行が全プレイヤーで同一）
2. ゲーム状態が完全にカプセル化され、シリアライズ可能
3. 描画せずに 1 シミュレーションフレームの load / save / 実行が可能

追加要件（同ガイド）:
- 乱数は完全決定論的であること。seed を frame 0 で両プレイヤー一致させ、**RNG の状態をゲーム状態に含める**こと（ロールバックで再生成回数が変わっても同一値になる）
- game state と non-game state（レンダラ・テクスチャ・ルックアップテーブル・音声データ・コードセグメント）を分離。これらは保存不要
- 状態保存は「次の決定論的状態に影響しうる全値」を捕捉する（位置・タイマ・RNG 状態・アニメーション状態（ゲームが読む場合）・隠しカウンタ）
- 演出系（パーティクル・SE）は gameplay に影響しないなら「発生した」という状態だけ保持し、誤予測時にキャンセルする手法が標準

前例: GGPO は 2006 年にエミュレーター（FinalBurn Alpha）でロールバックを実証している。**エミュレーターへのロールバック統合は実績あり**（Tony Cannon / ggpo.net）。

### 決定論性の既知の敵（PS2Recomp 経路・R001 の issue 実測）

| 要因 | 内容 | 対策候補 |
|---|---|---|
| 乱数 stub | `rand()` が 15bit（newlib は 31bit）／host `std::rand` 使用で seed 消失・RAND_MAX 変化 | guest 側 newlib 乱数を独自実装し状態を save/load に含める |
| ホスト SIMD | SSE のシフト回数マスク（`sa & 15`）が PS2 の意図と異なる命令あり（#434） | 該当命令をスカラー実装へ置換＋命令単位の一致テスト |
| VU0/VU1 意味論 | VRNEXT 等の R レジスタ、VU1 の上位/下位命令の vf0 タイミング | 意味論の是正＋VU 出力のハッシュ比較 |
| EE スケジューラ | 同優先度スレッドの time-slice（原作 kernel はしない） | 原作順序への統一（決定論的順序の固定） |
| 分岐・delay slot | BC0T/BC0FL 系の誤り | 命令単位の回帰テスト |
| 浮動小数 | PS2 FPU/VU の丸めがホスト IEEE754 と一致する保証 | **未検証**。不一致時は固定小数点化または FPU 再現が必要 |
| 描画・音声の二重実行 | ロールバックで再実行される | 描画/音声は presentation 層へ分離し、simulation の副作用にしない |

### 状態保存の原理的評価

- PS2Recomp の runtime は guest memory（32MB RDRAM・16KB scratchpad・EE I/O・GS レジスタ window・VU memory window）と CPU context（GPR/PC/HI-LO/COP0/COP1/VU0 マクロ状態）を明示的に保持する設計。**原理的には save/restore 可能**。
- ただし IOP（R3000A IRX 実行・DMA・SIF）・GS の進行状態・VU1 のパイプライン状態まで保存対象に含められるかは未確認。保存漏れは desync として現れる。
- PCSX2 経路（原作基準の観測）は save state があるが、**保存状態からの再実行が同一状態になるかは未検証**（PCSX2 自体の dynarec・スレッド・音声同期が決定論性を保証しない可能性）。

### 合格試験の定義（Phase 08 ゲート）

1. 同一初期状態から同一入力列で N=600 フレーム進行 → 最終状態ハッシュ一致（同一プロセス内・プロセス間・マシン間で各 3 回）
2. 途中状態を保存 → 復元 → 同一入力で再実行 → 保存時点以降の状態ハッシュ一致
3. 保存→復元を 100 回繰り返しても漂移しない（RNG・タイマの漏れ検出）
4. 描画・音声を無効化した headless 実行で 1 フレーム step が可能
5. ローカル 2 プロセスでのロールバック試験（意図的な入力遅延・予測誤りで rollback 発生）で desync 0

**この 5 項目のいずれか未合格のままオンライン対戦の本実装へ進まない。**

## Verification

- 一次情報: `github.com/pond3r/ggpo`（MIT・README・doc/DeveloperGuide.md）、`ggpo.net`（FinalBurn Alpha 統合の歴史）、SnapNet/words.infil.net の技術解説を取得。
- PS2Recomp の決定論性リスクは R001 の issue 実測（#406/#440/#441/#434/#439/#397/#435/#393）に基づく。
- 未実施: 実環境での決定論性試験（ISO・PCSX2・PS2Recomp ビルドが未整備）。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（task_manager end 済み）
- [x] `known-issues/KI-20261126-02-ps2recomp-determinism-gaps.md` を作成
