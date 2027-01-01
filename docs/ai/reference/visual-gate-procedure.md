# 画面確認ゲート手順（2026-12-24・既定化／生成物切替の回帰ゲート）

ユーザー指示（2026-12-24）: 既定化・生成物切替の回帰ゲートでは
画面キャプチャを既定で 3 点取り、画像判別してから既定化する。
2026-12-22 の指示にはキャプチャ判別が含まれていたが harness
脚本化の段階で落ちていたため、本手順で scripts と手順の両方へ
戻す。**checksum 一致だけでは正常としない。**

## 3 点の定義

| 点 | 取得条件 | 判別内容 |
|---|---|---|
| メニュー画面 | tick ≥ 4250 の最初の非黒キャプチャ（PLAYER SELECT／STAGE SELECT 等） | キャラ肖像・背景・UI テキストの描画・色異常なし |
| バトル中 | tick ≥ 9000 の最初の非黒キャプチャ（対戦キャラ・背景・HUD） | 対戦キャラ・背景・HUD の描画・崩れ／欠けなし |
| 最終フレーム | run の最後のキャプチャ | 上記＋黒化・静止（前点と完全同一）の有無 |

純粋な黒画面の PNG は 2,328 B。10,000 B 以下は機械的に黒扱い。

## ロールバック前後キャプチャ（既定・ユーザー指示 2026-12-24）

`PS2X_ROLLBACK_CAPTURE=1`（visual 脚本で既定 ON・`MIN_DEPTH=4`）で
depth ≥ 4 のロールバックごとに 3 点を取る:

| 点 | ファイル | 判別内容 |
|---|---|---|
| 巻き戻し直前 | `capture_rb_pre_<lastSaved>.png` | 巻き戻し前の表示（キャラ位置・背景・UI） |
| 巻き戻し先 | `capture_rb_load_<loaded>.png` | 復元直後の表示（黒化・崩れ・欠け） |
| 再実行後 | `capture_rb_post_<lastSaved>.png` | 再実行後の表示・pre との一致（決定論・キャラ位置の不整合） |

機械判定: depth ≥ 4 の完全な 3 点セットが少なくとも 1 組あり、
全点非黒かつ pre と post がバイト同一であること。
depth 4・8 の両方を確認すること（1 組だけではゲート PASS としない
— depth 4 と depth 8 のセットをそれぞれ画像判別する）。
`visual_gate_report.ps1` はロールバックセットを `gate_report.txt`
に列挙し、verdict は画像判別後に `PASS`／`FAIL` で記録する。

## 手順

1. judge 判定後、visual キャプチャ run を投入する
   （`.114`: `visual-battle-capture-on/off-114`・`.104`:
   `tools/rollback_gate/visual_battle_capture_104.ps1`）。
   tick は 250 間隔 dense（1000-22000）・TargetFrames 22000。
2. `tools/rollback_gate/visual_gate_report.ps1 -CaptureDir <dir>`
   を実行する。機械判定（3 点の存在・非黒・相異）が FAIL なら
   ゲート FAIL（exit 1）で既定化しない。
3. エージェント／人間が 3 点の画像を実際に判別する
   （ハッシュ照合の代替禁止）。キャラ・背景・UI・崩れ・欠け・
   色異常・フリーズ（前点と同一）の有無を `gate_report.txt` の
   `verdict=` に `PASS`／`FAIL` で記録する。
4. 3 点すべて PASS の場合のみ既定化（既定 ON）へ進める。
   1 点でも FAIL／PENDING の場合は既定化しない。

## 記録

- `gate_report.txt`（機械判定＋画像判別結果）とキャプチャ PNG の
  パスをタスクファイルへ記録する。
- 異常時は画像と再現条件（exe vendor head・env・tick）を添える。
- 既存の数値ゲート（harness delta/full・2-seat 決定論）は
  画面確認ゲートの代替にならない。

## 今後の evidence 取得の必須記録

- `tools/run/ggpo_battle_evidence_run.ps1` で取得する新規 evidence は、
  manifest にモード・判定・ソースcommit/date・exe・capture条件・seat構成・
  入力を明示する。フォルダ直下に `summary.txt` と `contact_sheet.png` を必ず
  残し、基本15枚のサムネ一覧を添える。
- 比較する系統では capture frames／count／method、入力、target_frames を
  同一にする。異なる点は推測せず manifest に明記する。
- 画像はメインセッションで直接Readし、サムネ一覧だけで正常判定しない。
  既存 evidence は変更せず、新しい明示欄・要約は新規取得分のみに適用する。
