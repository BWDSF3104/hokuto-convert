# R004 命令対応率の測定

**Status**: 進行中（測定手法と判定基準を確定。実測はブロック中）
**Date**: 2026-11-26
**Next Action**: ISO 受領後に ps2xRecomp をビルドし ELF に対して decode 失敗を計数

## 意図 / 背景

PS2Recomp が本タイトルの ELF をどの程度翻訳できるかを、デコード可能率だけでなく**意味論の正確さ**と**実行到達**まで含めて測定する。「再コンパイルできること」と「ゲームが正常動作すること」を分離して判定する。

## 調査結果 / 変更内容

### 測定は 3 層に分ける（判定基準の確定）

| 層 | 測定内容 | 測定方法 | 合格基準（暫定） |
|---|---|---|---|
| L1 翻訳 | decode 失敗・Unhandled instructions | `ps2_recomp` を ELF に対して実行し出力を計数・opcode 別に集計 | decode 失敗 0（他タイトル実証で達成例あり） |
| L2 意味論 | 翻訳結果の値が PS2 と一致するか | 命令単位の回帰テスト（PS2Recomp 同梱 `ps2x_tests` ＋ 追加テスト）で不一致を列挙 | 不一致 0。既知の不一致（下表）は修正済みであること |
| L3 実行 | ブートして対戦画面に到達するか | `ps2xRuntime` で起動し PCSX2 とフレーム比較 | 対戦 1 試合を完走 |

**「命令対応表」は L1 だけでなく L2 の不一致を含む表として作成する**（decode できるが誤値の命令が実測で確認されているため）。

### 確定（PS2Recomp 側の既知の L2 不一致・2026-11 時点の open issue）

- `PSLLH/PSRLH/PSRAH` shift 16-31（#434）／`PADDUH/PSUBUH`・`PABSW/PABSH`・`PSLLVW/PSRLVW/PSRAVW`（#397）／`PROT3W`（#435）
- VU0 macro-mode `VRNEXT/VRGET/VRINIT/VRXOR`（#439）／VU1 interpreter の vf0 タイミング（#393）
- `BC0T/BC0TL` 常に不成立・`BC0FL/BC0TL` delay slot 無条件実行
- 過去修正例: MMI2 の `PMADDH/PHMADH/PMSUBH/PHMSBH` opcode 誤写（#194・2026-08 に修正）→ **修正が進行中であり、使うコミット時点の網羅性は固定できない**

### 参考実測値（他タイトル・issue #351）

- 4.89MB retail ELF・18,876 関数・**decode 失敗 0**・生成 7.31M 行（生成 51 秒）・MSVC unity ビルド 28.6 分・guest 実行到達
- 教訓: L1 は達成例あり。L3 は stub 134 設定（適用 133）＋ runtime の GS/VU 未完成が壁。生成コードの巨大さ（7.31M 行）はビルド時間・メモリ負荷として本プロジェクトにも乗る（`low_memory_mode` は単一出力 worker になる制約あり）

### 本タイトル特有の不確実性（未実測）

- ArcSys 2D 格闘はスプライト大量描画・alpha 合成・演出多用 → GS 命令依存が高く、GS 性能が「very bad」とされる現状の runtime では L3 が最難関と予測（**未実測**）
- VU0/VU1 の使用量（キャラ描画・エフェクト）未知 → R003 の命令集計で確定

## Verification

- 未実施（**ISO パス未受領**）。実施時は次を実行して表化する:
  1. `cmake -S . -B build` ＋ `ps2_recomp <exported>.toml` の stdout/stderr を `research/ps2recomp/` へ保存
  2. Unhandled instructions を opcode 別に集計 → `docs/RECOMPATIBILITY.md` の命令対応表へ反映
  3. `ps2x_tests` を実行し失敗命令を列挙（テストは repo root 外実行で失敗する報告あり #351 指摘。root で実行する）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（実測完了まで保留）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
