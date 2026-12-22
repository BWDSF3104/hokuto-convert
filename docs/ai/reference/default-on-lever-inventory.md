# 既定ON化済みレバー棚卸し（2026-12-23）

各レバーの効果実測と戻し手順が記録に残っているかを確認した結果。

| レバー | 既定 | 効果実測 | 戻し手順 | 記録 |
|---|---|---|---|---|
| `PS2X_IOP_RAM_PAGE_DIFF` | ON | dirty fraction 中央値 0.0355（§6.100） | `PS2X_IOP_RAM_PAGE_DIFF=0` | task §6.100 |
| `PS2X_GGPO_BASE_INTERVAL` | 60 | anchor 32 で加重 save ~320µs（§6.114） | env で値指定 | task §6.114 |
| `PS2X_BASE_DELTA` | ON | base avg ~2,918µs／delta avg ~112µs | `PS2X_BASE_DELTA=0` | task §6.114 |
| `PS2X_REMAINDER_F1` | ON | remainder 110µs/save（§6.114） | `PS2X_REMAINDER_F1=0` | task §6.114 |
| `PS2X_CODEREGION_DELTA` | ON | codeRegions 14µs/save（§6.114） | `PS2X_CODEREGION_DELTA=0` | task §6.114 |
| `PS2X_SPU2_RAM_SAVE_SKIP` | ON | A/B 判定完了（§6.3・2026-12-20） | env 未設定で即復元（bit-identical） | task §6.3 |
| `PS2X_ONLINE_NAV` | `3500:75\|4500:75\|5500:75` | 対戦画面到達の安定化 | env で指定 | task §6.3 |

不足分: なし（全レバーに実測と戻し手順の記録あり）。
