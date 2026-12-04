# その26 両調査の次手（ユーザー判断確定）

**Date**: 2026-12-04  
**Status**: 採用  
**Supersedes**: 一部の「host-fps-1000 は FPS gate として廃止」記述の适用范围。FPS 改善目的では廃止を維持し、クラッシュ調査 run の高速化テスト設定としてのみ限定的に再評価する。  
**Related**:
- `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md` その9 / その25
- `docs/ai/decisions/2026-12-01-host-fps-1000-abolition.md`
- `docs/ai/decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md` その27 / その28
- `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md`

## 1. 主線 jump-in: `PS2X_HOST_TARGET_FPS` 決定論 A/B を次単点前に再確認する

現在実行中の `apply_2165f0_fullenv_run` の terminal 判定後、新しい jump-in 単点適用へ進む前に、現在の main scratch 系統で `PS2X_HOST_TARGET_FPS` A/B を行う。

目的:
- `PS2X_HOST_TARGET_FPS` が、クラッシュ調査 run の壁到達時間を短縮するテスト設定として使えるかを、現在の candidate 適用済み main scratch で再確認する。
- 目的は FPS 改善ではなく、決定論維持の確認だけ。

手順:
1. main scratch の `PS2X_HOST_TARGET_FPS` env 読み取りが現在のビルドで有効か確認する。無効または欠落している場合のみ復活させて増分ビルドする。
2. 正典 env を揃えたまま、以下を短時間早期停止 run で比較する:
   - unset control
   - `PS2X_HOST_TARGET_FPS=1000`
3. 両 run は `PS2X_R013_TARGET_VBLANK` を同一の比較深度へ設定し、wall 終端まで走らせない。
4. 判定:
   - `[r011:state-hash]` 軌跡が全字段一致: 採用。以後のクラッシュ調査用検証 run では高速化テスト設定として使用可。
   - 不一致: 不採用として記録し、main scratch env 読み取りの扱いと `.114` 側 host-fps-1000 系プロファイル残骸の除去を後続 Kilo 側まとめで行う。

禁止:
- 目視確認用には使わない。
- FPS 計測や FPS 改善効果の判定には使わない。

## 2. FPS/GPU 線: 候補 B `image path display-only tee` を承認

判断表その28の candidate B を承認する。

前提:
- gate3 / gate4 で `readback`、`local-to-host`、`StoreImage`、CSR / SIGLBLID / EXTDATA / EXTWRITE read はいずれも 0。
- raw byte 総量は `image` が支配的: `imageBytes=22,440,373,952`。
- CPU frontend authority は維持側で state compare `DETERMINISTIC` を保てる。

採用範囲:
- CPU frontend / GS frontend の authoritative 制御はそのまま維持する。
- `IMAGE` packet だけを display-only GPU consumer へ tee する。
- `packed` / `reglist` / authority packet（SIGNAL / FINISH / LABEL / TRXDIR）は CPU 側維持のままとする。
- GPU consumer の完了を guest 状態へ戻さない。

固定 control:
- 固定 control は LTO OFF / ninja 系統の現行 FPS control を使う。
- 判定窓は最低 `demo:9000-13700` と `common:100-23300` を取る。

採用ライン:
- `state compare DETERMINISTIC` を必須とする。
- visual gate を必須とする。
- fixed control に対し `host_avg +25%` 以上を GPU consumer 拡大の採用ラインとする。
- `host_avg +10%` 未満なら候補 A（CPU authoritative 維持）に戻し、GS 派生案は打ち切る。
- `+10%` 以上 `+25%` 未満は採用ではなく、改善候補の方向性のみ記録して次の小候補を判断する。

必須観測:
- `state compare DETERMINISTIC`
- `host_avg` by window
- visual frame / screen confirmation
- tee consumed bytes
- readback non-zero detector
- local-to-host produced/consumed bytes
- `sceGsExecStoreImage` call count

Remote gate 名案:
- `fps_gpu_display_image_tee_5`

## 3. return stub 一括路線の終了

return stub の一括路線、特に選択肢 (C) を含む一括拡大案は、r016 での厳密形状一致 0 件をもって「基準未達で終了」とする。

以後:
- 形状外 stub や new missing target は単点サイクルの材料へ戻す。
- その25 項目4の提案準備は不要になったものとして閉じる。
- 一括生成・一括登録は行わない。

## 4. 入力自動入力シナリオ

Stage 0 は既存の記録順を維持し、現在の main 検証 run の後に進める。

次手順:
- main jump-in 検証 run 終端判定後、Stage 0 入力受領確認用短時間 run 手順を実施する。

## 実施結果（hostfps A/B・2026-12-04）

unset control:
- slug: `main_hostfps_unset_2_run`
- elapsed: `14分41秒`
- log: `scratch/main_hostfps_unset_2_run.log` (`908,670` bytes @ `09:04:14`)
- dump: `scratch/r013_hostfps_ab_unset_2` 10 点
- meta: `reason=target-vblank vblank=13723 elapsed_s=878.125 dma/gif=7459 allocFailCount=0`

candidate `PS2X_HOST_TARGET_FPS=1000`:
- slug: `main_hostfps_1000_2_run`
- elapsed: `14分31秒`
- log: `scratch/main_hostfps_1000_2_run.log` (`908,517` bytes @ `09:19:34`)
- dump: `scratch/r013_hostfps_ab_1000_2` 10 点
- meta: `reason=target-vblank vblank=13700 elapsed_s=867.626 dma/gif=7459 allocFailCount=0`

state compare:
- `main_hostfps_unset_2_run` vs `main_hostfps_1000_2_run`: vblank `100..13700`, all fields identical, `DETERMINISTIC`.
- `apply_2165f0_fullenv_run` vs `main_hostfps_unset_2_run`: vblank `100..13700`, all fields identical, `DETERMINISTIC`.

wall time:
- unset: `878.125s`
- hostfps 1000: `867.626s`
- difference: `-10.499s`, about `1.20%` faster.

判断:
- `PS2X_HOST_TARGET_FPS=1000` は現在の main scratch candidate 適用済み系統で決定論を壊さない。
- ただし wall time 効果は小さい。FPS 改善目的ではなく、クラッシュ調査 run の高速化テスト設定としてのみ採用する。
- 目視確認用・FPS 計測用には引き続き使わない。
