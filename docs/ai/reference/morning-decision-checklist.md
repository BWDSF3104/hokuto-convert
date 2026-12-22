# 朝報告の判断事項一覧・暫定判断最終確認材料（2026-12-23・全件確定）

2026-12-23 ユーザー最終確認により、判断事項 6 件は推奨どおり全件確定した。判断待ちは残っていない。

## 判断事項一覧（全件確定）

| # | 判断事項 | 確定内容 | 根拠 |
|---|---|---|---|
| 1 | unify fixed 生成物（`f2bc5729…`）の既定化 | **確定** | 全ゲート PASS（§6.132）・stage 2 変換 5 件がその上で実証済み・戻し手順は実コマンド列で検証済み |
| 2 | iop delta 既定 ON | **確定**（§6.174・全ゲート PASS） | 全ゲート PASS（§6.171・§6.174）・saveDelta 210.5→96.0µs・戻しは env `=0` 即時・bit 一致 |
| 3 | PGO 既定化 | **投入しない**（BLOCKED 維持・§6.94） | instrumented exe 即死で `.pgc` を書かない。再検証しない |
| 4 | ホールパンチ（NAT 外部接続）実装時期 | **性能主線完了後** | 設計済み状態を維持し、今は実装に入らない |
| 5 | stall 乖離機構の個別調査 | **FULL_CRC 弁別 run の結果で特定してから判断** | 今は個別調査に入らない |
| 6 | `vendor/new-ggpo` 同期 | **マイルストーン時に実施** | 今は同期しない。`vendor/unified` は凍結維持 |

## 確定内容の記録先

- unify 既定化: `decisions/2026-12-23-unify-default-on-provisional.md`（確定扱いへ更新・「暫定」「朝の最終確認待ち」の記述は残さない）。生成物の差し替えは不要。戻し手順は `docs/ai/tmp/restore_stage1_parts.ps1` のまま明記。
- iop delta 既定 ON: `decisions/2026-12-23-iop-delta-default-on-provisional.md`（確定へ揃え・§6.174 採用記録と整合）。戻しは `PS2X_IOP_DELTA=0`。
- PGO／ホールパンチ／stall／vendor 同期: 本ファイルと `backlog.md` の決着済み一覧に記録。

## 主線継続（現行順序表どおり）

インライン化 1 件目 `sub_0020D340` の judge 判定（manifest 照合→harness 両モード→verify→step 比較）→ pc-shadow pilot → 次点群 → scheduler delta → load 診断 probe。効果が確認できなければ残りのインライン化は投入停止、回帰したら取り消す。各段ゲート必須・投入直前に現行 live から staging 再構築すること。
