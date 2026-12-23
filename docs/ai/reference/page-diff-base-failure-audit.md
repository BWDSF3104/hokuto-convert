# PS2X_PAGE_DIFF_BASE 失敗原因監査（2026-12-24・コード実査）

§6.155（2026-12-22）: ON で load p50 約 +700µs 悪化、決定論 seat mismatch
18,236/18,502（frame 266 から持続的乖離）。原因分類は「dirty ページ判定
取りこぼし疑い」。

## 静的監査結果

- 書き込み記録: `rdram-write-path-audit.md` で網羅監査完了。全書き込み経路が
  `ps2MarkRdramDirty` を通り、base-union bitmap（`g_ps2RdramDirtyBitmapBase`）
  も同関数内で記録される（`ps2_memory.h:140`）。**取りこぼしは記録側に無い。**
- anchor 寿命: full base save（`ps2_runtime.cpp:6875`）と full `loadState`
  （`ps2_runtime.cpp:7297`）で base bitmap をクリア（再基準化）。
  base-diff save（`ps2_runtime.cpp:6842`）は収集ページを個別にクリアし、
  `loadStateBaseDiff`（`ps2_runtime.cpp:7627`）は base bitmap を維持する
  （diff origin は前 base のまま・逐次適用前提）。
- chain restore（`ggpo_session.cpp:1549`）は full anchor へ戻ってから
  base-diff／delta を順序適用する。anchor が無い場合は `return false`。

## 未確定の要因（静的では特定不能）

- `ps2MarkRdramDirty` の早期 return（`ps2_memory.h:117`）は
  `g_ps2RdramDirtyTracking` OFF のとき base bitmap 記録も飛ぶ。既定 ON のため
  通常は無関係だが、`PS2X_RDRAM_DIRTY=0` 環境では page-diff が壊れる。
- base bitmap の収集時クリア（`ps2_runtime.cpp:6859`）はページ単位で
  収集と同時にクリアするため、収集中に書き込みが割り込むと取りこぼす
  可能性は理論上ある（単一スレッドの guest 実行では発生しない）。
- frame 266 からの持続的乖離は、特定の base 区間で dirty ページが
  1 ページでも漏れた場合の典型的な症状と整合するが、どの経路かは
  実測診断（base-diff 適用後の live と saved の差分診断）無しには特定できない。

## 再試行の前提（rdram-dirty-partial-restore-design.md の条件追加）

1. anchor 寿命の実測診断（`PS2X_LOAD_DECOMP` 相当の base-diff 適用後
   memcmp 診断）を先行し、dirty ページ判定の取りこぼしを実測で排除する。
2. `PS2X_RDRAM_DIRTY=0` との併用を禁止する（base bitmap 記録が飛ぶ）。
3. 上記 1・2 が満たされるまで再試行しない（実装条件として追加）。
