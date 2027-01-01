# 画面確認ゲートとチェックポイント固定（恒常ルール）

由来: 2026-12-24（`ggpo_battle_visual_20261224_2` で最終フレーム
純黒を機械判定で検出・デモ画面を対戦ルート確認と誤認しないための
固定化）。ルール文の追加だけでは完了としない: 対応脚本とテストを
揃えた時点で初めて有効。

## 画面確認の機械ゲート

- `pwsh -NoProfile -File tools/run/visual_gate_check.ps1 -EvidenceDir <dir>`
  が必須。判定は次の全て:
  メニュー／バトル中／最終フレーム／ロールバック前後のキャプチャ
  存在、黒画面判定（輝度平均・分散・色数）、ロールバックログの
  有無、manifest／run_summary ハッシュ一致。
  1 つでも欠ければ非ゼロ終了し、evidence 内に `gate_result.json`
  を書く（キャプチャ・manifest・ログは改変しない）。
- 黒画面サンプルで落ち、正常キャプチャで通ることを
  `tools/run/tests/test_visual_gate_check.ps1` で実証済み。
- **既定化・性能主張の更新は、該当 evidence の
  `gate_result.json` が PASS の場合に限る。** PASS ファイルが
  無い・FAIL の evidence を根拠にした既定化は禁止する。
  画面確認はメニュー・バトル中・最終フレーム＋ロールバック
  前後を既定とし、checksum 一致だけで正常としない。

## チェックポイント固定

- evidence 置き場は `scratch` から分離した `evidence/<slug>/`
  （gitignore 対象）。slug 重複・既存 evidence への上書きは
  脚本が拒否する（`ggpo_battle_visual_run.ps1`・`launch_job.ps1`
  の `-EvidenceSlug` 検証）。
- 台帳は `docs/ai/checkpoints/ledger.json`。
  `tools/run/checkpoint_register.ps1` は gate PASS の evidence
  のみを登録し、表示正常コミット・生成物ハッシュ・
  キャプチャハッシュ・ルート種別（demo/battle）・判定結果を
  固定する。デモ証拠を対戦ルート（battle）として登録できない。
  `tools/run/checkpoint_verify.ps1` は欠落・不一致で fail する。
- 復旧ポイントはタグで明確化する。
  対戦ルート表示正常が確認できたコミットへ注釈付きタグ
  `checkpoint/recovery-battle-visual-YYYYMMDD` を付け、
  タグメッセージに evidence manifest ハッシュ・exe sha256・
  ルート種別・キャプチャ判定結果を明記して push する
  （`tools/run/checkpoint_tag.ps1`）。
  デモ表示のみの地点は復旧ポイントと呼ばず、
  `checkpoint/demo-visual-YYYYMMDD` と分ける。

## 判別力原則と段階分け（2026-12-24 追加条件）

- **減らすのは判別力のない重複だけ。判別力のある確認は減らさない。**
  負担は確認を減らすのでなく、確認を機械化して速くすることで解く。
- **段階分けは昇格境界が機械で止まる場合のみ可。**
  診断 run は黒画面判定の軽い版でよいが、診断結果を既定化・
  性能主張へ昇格させる手順は `tools/run/promotion_check.ps1`
  を通す。`gate_result.json` が無い・FAIL・台帳未登録の
  evidence は昇格できず `promotion_receipt.json` も書かれない。
  昇格境界を機械で止められない間は段階分けをしない。
- **代表フレームのみの画像判別は、全フレームに機械統計
  （黒画面・分散・色数）が掛かっている場合のみ可。**
  `gate_result.json` の `png_stats` が全キャプチャをカバー
  することをテストで担保する。統計が掛かっていない
  フレームの代表判別は禁止する。

## ルート種別・生成物アーカイブ・迂回記録

- **ルート種別は自己申告でなくランナーメタデータで機械照合する。**
  `checkpoint_register.ps1` は session established・
  `[ggpo:rollback]`・loop end `inBattle=1`・バトルキャプチャ
  から route を導出し、申告と不一致なら登録を拒否する。
- **正常時点の生成物アーカイブ置き場は
  `evidence/<slug>/archive/generated/`。** タグとハッシュだけでは
  復元できないため、登録時に生成 parts（＋register）実体を
  コピーして固定し、`checkpoint_verify.ps1` がアーカイブの
  ハッシュも照合する。アーカイブ済みの上書きは拒否する。
- **入口迂回は記録に残す。** `launch_job.ps1` の preflight 拒否は
  全て `docs/ai/launch-attempts.jsonl` に追記される。
  `background_build.ps1` の直接呼び出しは入口迂回であり、
  記録されない投入は認めない（`launch_job` 経由のみ）。

## 投入入口の 1 本化

- ローカルジョブの投入入口は `tools/run/launch_job.ps1`。
  投入前機械検証（パス長・必要ファイル・ビルド環境・
  ソース一覧・脚本パース・同一コミット由来・tmp 配下禁止・
  evidence slug 未使用）を通らない投入はしない。
  C++ の事前コンパイルは行わない。直接
  `background_build.ps1 start` を呼ぶ経路は廃止とする
  （.114 remote は `background_build_remote.ps1` のまま）。

## エビデンス条件・判定・サムネ一覧（今後の取得分）

- 新規取得は `tools/run/ggpo_battle_evidence_run.ps1` と
  `tools/run/evidence_metadata.ps1` を使う。manifest に
  `mode`（`single`／`ggpo_2seat`）、`judgment`（`pending`／`normal`／
  `abnormal`／`FAIL`）、`source_state.commit`・`source_state.date`・
  `source_state.tree`、`exe`、`capture_conditions`、`seat_configuration`、
  `inputs` を明示する。seat構成・入力をログから推測しない。
- evidence フォルダ直下に `summary.txt` を必ず作り、モード・判定・
  ソースcommit/date・exe・capture条件・入力ハッシュを1画面で読める形にする。
  `contact_sheet.png` にサムネ一覧を添える。基本は画像15枚で、比較する
  系統間で capture frames／count／method・input・target_frames を揃える。
- サムネは概観用で、正常／異常の最終判定の代替にしない。画像は
  メインセッションで直接Readし、`normal`＝正常、`abnormal`＝異常、
  `FAIL`＝機械 gate／run failure を記録する。サブエージェントは使わない。
- 既存 evidence は書き換え・後付けしない。新ルールは `evidence_schema=2`
  の新規取得分から適用し、`-Finalize` も schema 2 以外を拒否する。
  18日・20日・現行の各系統は source・build・log・画像・summary を分離し、
  記録上も系統を分ける。18日 evidence にも新明示欄・summary・サムネを適用する。
