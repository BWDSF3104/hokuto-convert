# rdram 書き込み経路網羅監査（2026-12-24・コード実査・完了）

対象: `m_rdram` への全書き込みが `ps2MarkRdramDirty` を通るか。
`rdram-dirty-partial-restore-design.md` の実装条件 1（網羅監査）の完了記録。

## 経路表

| 経路 | 書き込み箇所 | `ps2MarkRdramDirty` | 判定 |
|---|---|---|---|
| guest store 8/16/32/64bit | `PS2Memory::write8/16/32/64`（`ps2_memory.cpp:1115/1163/1229/1286`） | 有り（各直後） | 記録あり |
| guest store 128bit | `PS2Memory::write128`（`ps2_memory.cpp:1350`） | 有り（1352・`inRange` throw 時は未記録＝書き込み自体も未実行） | 記録あり |
| scratchpad→rdram DMA コピー | `ps2_memory.cpp:1903`（chunk 単位） | 有り（1906） | 記録あり |
| IPU 出力 | `ps2_memory.cpp:2225`（quadword） | 有り（2228） | 記録あり |
| IOP host 書き込み | `ps2_iop_host.cpp:172/195` | 有り | 記録あり |
| guestCalloc ゼロフィル | `ps2_runtime.cpp:3786` | 有り（3788） | 記録あり |
| runtime ハンドラ（handler／zero／probe） | `ps2_runtime.cpp:3936/4449/4478/4500` | 有り | 記録あり |
| VIF／GIF | `ps2_vif1_interpreter.cpp:95/299`・`ps2_memory.cpp:2337/2633` | 読み取りのみ（rdram はソース・書き込み先は VU メモリ／GS） | 対象外 |
| save／load コピー・診断読み取り | `ps2_runtime.cpp:6862/6880/7240/7559/8209/8453/8510/8698/8722` | 復元側は `resetRdramDirtyTracking` で再基準化・診断は読み取り | 対象外 |

## 結論

直接書き込み（`m_rdram[...]`／`m_rdram +`／`getRDRAM() +`）は上表の
書き込み経路のみで、いずれも `ps2MarkRdramDirty` 後に記録される。
**網羅監査は完了**。`rdram-dirty-partial-restore-design.md` の条件 1 は
満たされた。条件 2（フォールバック）・3（新 env）・4（dirty 率 30% 未満の
事前固定閾値）の確認と実装判断が残る。

なお `PS2X_PAGE_DIFF_BASE` の §6.155 失敗（決定論崩壊）は書き込み記録の
取りこぼしでは説明できない（記録は網羅されている）。原因は dirty ページ
集合の寿命／anchor 管理側（base-union bitmap のリセットタイミング等）の
可能性が高く、再試行では anchor 寿命の監査を先行する。
