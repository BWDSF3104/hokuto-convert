# GGPO delta save gate ON（iso11 通過・2026-12-11）— M4 default-OFF hold を supersede

**Status**: 採用（2026-12-11・ユーザー事前承認済み即切替・scratch tree）
**決定**: `ggpoDeltaSaveEnabled()`（`scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/ggpo_session.cpp`）の default を ON 反転 — `PS2X_GGPO_DELTA` 未設定または ≠"0" で delta save 有効、`="0"` での明示的 opt-out（full saveState fallback）のみ無効化。

## 根拠

- **iso11 session 再検証 PASS（両側・2026-12-11 09:15 JST・job `ggpo_strata_iso_11` exit 0）**: seat1（.104）selfcheck **180/180 match=1・diffPages=0・missed page 0**、seat2（.114 errLog）**290/290 match=1・missed 0**。frames 197/198/199 の reconHash が両 seat 完全一致（0xd9f958075d227120 / 0x85d808d2d5bd3dcd / 0x6755f696fd2d7990・決定論的）。基準「両側 live==recon ＋ missed 0」達成。
- **page 907（0x38b000）delta gap 解消**: runtime write-trace（job `ggpo_strata_p907_trace2`）で culprit を **MC stub の unmarked rdram write-back** と確定 — `sceMcSync`（cmd/result 4B 書込み・MemoryCard.cpp:1238/1245）＋ `sceMcGetInfo`（info 4B×3・906/913/920）が `getMemPtr`+`memcpy` で `ps2MarkRdramDirty` 皆無・guest MC 管理系統 `sub_0029E8D0/E7E0` 起点・frames 197-199 両 seat 決定論的。trace の CRT AVX fill は `ps2_stubs::memset` の post-mark（LibC.cpp:199-203・benign・gap 非因）。
- **修正（KI-42 (a) 同形・targeted）**: `MemoryCard.cpp` に `markMcRdramWriteback` ヘルパ（bounds-checked・tracking OFF/scratchpad は no-op・guest コード非変更）を追加し全 8 MC guest-rdram write op に適用（sceMcSync×2・sceMcGetInfo×3・writeMcCString・GetDir bulk・sceMcRead fread）。
- **KI-42 boot-window marking gap は解決済み**（2026-12-10・CD.cpp readHostRange 経路の post-mark）。

## Supersede する決定

**2026-12-09 の M4 default-OFF hold**（`docs/ai/rules/runner-job-mistake-prevention.md`・ユーザー決定）を supersede。当該 hold は「delta path に未解決 gap（KI-42 boot-window marking gap・battle window 未検証）があるため、battle-window 検証通過まで session は full saveState を使う」と条件付きだった。既知 gap（KI-42 boot-window・page 907 MC）は解消済みであり、ユーザーが iso11（session 整合性：両側 live==recon＋missed 0）基準での即切替を事前承認（2026-12-11 指示）したため、default-OFF hold を置き換えて ON とする。

## 残課題・caveat（gate ON のブロッカーにしない）

1. **battle-window marking 完全性は未検証**（KI-42 残留 caveat）: iso11 が検証したのは session 窓（boot/attract・200f）であり battle 窓ではない。battle 窓での未知の marking gap は残る可能性 — **desync 検出（設計書 §7.6）がバックストップ**。対戦中に desync 検出時のみ battle 窓 marking 検証へ戻りユーザー判断を仰ぐ。
2. **KI-40（MC host 状態の save coverage 未カバー）は明示的に非ブロッカー**（ユーザー指示 2026-12-11「その件は置いといて切り替えて良い」）。MC host 状態（g_mcCommandPending/LastCmd/LastResult・open files）の save/restore 拡張は別.major 作業。
3. **ggpo_session.cpp の変更（save-time check 訂正 ＋ 本 gate 反転）は scratch tree のみ**: `vendor/unified`（repo 正典スナップショット）への sync は延期（残課題・2026-12-11 スコープで指示どおり非 sync）。runner は scratch tree からビルドされるため実効上の gate は ON。repo 正典への反映は将来のマイルストーン同期で行う。
4. **M4 rule 本文は依然 default OFF 記載**: 本決定で supersede されたが、rule ファイルの本文更新は本指示のスコープ外（ follow-up として記録）。