# PS2X_LOAD_DELTA_PAGES full モード（Delta=0）で frame 32 mismatch（未解決）

- 現象: `rb-harness-deltapages-full-114`（Delta=0・BaseDiff・FinalRemainder・IopFinal）で `first_mismatch_frame=32`・`pass=false`。BaseDiff 単独（FinalRemainder/IopFinal 無し）でも frame 32 で同じ失敗。baseline full（`rb-harness-full-114`）は PASS（`first_mismatch_frame=-1`）で、BaseDiff 系の組み合わせ起因と確定。
- delta モード（`rb-harness-deltapages-delta-114`・production の BASE_INTERVAL 運用相当）は PASS（depths 1/2/4/8・mismatch -1）。
- 仮説: full モードでは全 save が base となり、baseDiff save の union（`g_ps2RdramDirtyBitmapBase` 未 re-base）／chain restore の anchor 契約（`loadStateBaseDiff` は current == previous base 前提）が frame 32 の最初の base 間隔境界で崩れる。save 側 baseDiff branch は bitmap を消費しない設計のため、連続 baseDiff save の union 意味が chain と食い違う可能性が高い。
- 処置: `PS2X_LOAD_DELTA_PAGES` の既定化・full モードでの性能主張は停止。production 経路（delta モード）の `load-delta-pages-verify-114` で決定論を確認する。guest コード修正は native-first 承認範囲だが、再ビルド＋judge＋両モード再検証が必要なため別タスクで扱う。
