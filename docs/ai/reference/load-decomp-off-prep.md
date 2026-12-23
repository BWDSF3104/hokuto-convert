# load_decomp OFF 対照 投入準備（2026-12-24・事前固定）

投入コマンド（verify ON 判定＋再起動完了後・.114 ゲート PASS のみ）:

```powershell
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug load_decomp_verify_off -Profile load-decomp-verify-off-114 -Detached
```

投入前確認: `python tools/build/check_relay_profiles.py` → `MATCH`。
脚本は `tools/rollback_gate/load_decomp_verify_off_114.ps1`（sync 対象で
`runOnly` でも judge／SyncOnly の同期で届く）・vendor チェック `c8bfb94`。

## ±5% の適用方法

- 比較対象: ON arm と OFF arm の `[ggpo:timing] load` 行の `avg`（両 seat）。
- 判定式: `|ON_avg − OFF_avg| / OFF_avg ≤ 5%`（seat 別に判定し、両 seat 合格で
  「probe のオフ時性能影響なし」とする）。
- 必須ゲート（ON と同条件）: 両 seat の `[online] loop end frames=8500`・
  checksum mismatch=0／3,002 frames・`[load-decomp]`／`[gs-dirty]` 行が
  出力されないこと。
- 分岐: ±5% を外れた場合は probe 計装のオフパスを精査（cached bool 分岐のみ
  であることの再確認）。決定論崩壊時は probe を即時 OFF 復帰（既定 OFF のまま）。

## 記録様式

`load-decomp-verdict-template.md` の OFF 対照表に ON／OFF の load avg・差・
±5% 判定を記入し、task ファイル §6.186 に併記する。
