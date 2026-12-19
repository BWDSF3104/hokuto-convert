# IOP gate — 既定 OFF 維持・perf 計測用 probe 止まり（ユーザー決定 2026-12-19）

**Date**: 2026-12-19　**Status**: ユーザー決定確定（判断待ち項目から除外）

## 決定

**`PS2X_IOP_GATE` は既定 OFF 維持、perf 計測用 probe 止まりとする。既定 ON 化はしない。EE 中立な部分凍結の再設計も行わない。**

## 理由（機構確定済み・task §6.2）

gate は battle EE 状態を変更する挙動変更であり、pure step 削減ではない:

- battle iopFlush: OFF 7,061,208 calls（avg 952ns）→ ON 0 calls（step 効果は実証）。
- 決定論ゲート: ON/OFF seat1vsseat2 全窓 mismatch=0（両 arm 内部決定論は保持）。ON vs OFF は session frame 1 から乖離（frame=0 のみ一致）。
- 機構: チェックサム frame 番号は guest frame ではなく GGPO session frame。boot/guest 状態は ON/OFF 完全同一（entry-gate `0x15adf9999b186a51`・state-load rdram・boot log・capture 全一致）。freeze 下の最初の step（session frame=1）で IOP 実行を skip した結果、EE RDRAM が乖離する。「battle RPC は audio/host 扱い・IOP freeze は EE 中立」仮説は棄却。
- UI/HUD 差（ユーザー観測）はこの EE state 乖離の現れ。

## 影響

- コード: `PS2X_IOP_GATE`（nested commit 4627461・main repo mirror 同期済）は env ゲートで tree 残留・既定 OFF＝bit-identical 従来経路。削除不要。
- 検証フレーミング: IOP gate の部分凍結（EE 中立部分のみ凍結する再設計）は対象にしない。次対象は別候補（SPU2 RAM save 省略・task §6.3）。
- 判断待ちからの除外: 本決定により IOP gate の既定化判断は不要。次対象の既定 ON 化判断のみユーザー側へ戻す。
