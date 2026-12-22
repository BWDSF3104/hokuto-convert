# 変換→ビルド投入の必須 precheck（recurrence-prevention・2026-12-22）

生成物へのポスト生成 transform（`apply_gpr_shadow.py` 等）を適用してから full precheck / judge ビルドへ進む前に、以下の 3 点を必ず fail-fast で確認する。2026-12-22 の dev precheck 失敗 2 件（変換スクリプトの閉じ括弧重複挿入、シンボル名の大文字小文字不一致 `ps2ShadowSpill` vs `Ps2ShadowSpill`）はこの段階で弾けた種類である。

1. **括弧バランス**: `python docs/ai/tmp/transform_precheck.py <transformed_part> <header>` の (a) 検査。文字列・コメントを除いた括弧深度が 0 で終わること。
2. **シンボル名照合**: 同スクリプトの (b) 検査。変換が参照するヘルパ／マクロ名がヘッダ定義と **大文字小文字まで** 一致すること。
3. **単体スモークコンパイル**: `pwsh -NoProfile -File docs\ai\tmp\smoke_compile_part.ps1 -Part <NNN>`。dev ninja build dir で対象 part のみを `vcvars64.bat` 経由でコンパイルする（直接 `ninja` 呼び出しは環境欠落で偽陰性を出す）。

いずれか失敗したら full precheck へ進まず、変換スクリプト／ヘッダを修正してから 1–3 を再実行する。変換後コードの差分は spill 監査（`audit_shadow_spill.py`）でも機械確認する。
