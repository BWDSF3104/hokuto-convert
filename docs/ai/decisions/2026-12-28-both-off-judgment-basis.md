# both-off判定の根拠（2026-12-28 03:35:20）

**判定**: d09ce14の表示FAIL（有効な不合格）。invalid_runではない。

## 条件の成立（実物根拠）

- exe: `A940747CAE09A9E759C24FAA5E5E20C09E5DDA27C03104BCDFD3CB217CC3FBC4`・56,512,512 bytes・`check_run_exe.py` RELEASE_OK・flagcheck PASS。
- source: profileで明示した `d09ce14586feb7961c9bb6892fa23443ac5690d7`（2026-12-20T07:57:26+09:00）。manifestに明示。
- extracted: run.logで `extracted-hash-check: PASS (5 major files)`。SLPM/module.pak/ioprp310/hk_i.idx/hk_b.bin のhash一致。
- 入力: P1 `51621E…`・P2 `B0B658…` で18日と同一。state assetは両seatで `[state-load] frame=4200 ok=1`。
- capture条件: 17 frames（1000〜13990）・target 14000 到達（両seat loop end frames=14000）・17 capture生成。
- CDエラー: 両seat err.logに `sceCdSearchFile failed` なし。

## session／inBattle／rollback／表示

- session: 両seat `session_established=0`・`session_frame=0`・`[online] battle entry` 行なし。
- inBattle: 両seat `loop end frames=14000 inBattle=0`。
- rollback: 両seat `rollback_lines=0`・`[ggpo:rollback]` 行なし。
- 表示: 両seatの17 captureは全て純黒（2337 bytes・mean_lum=0・black_ratio=1）。メインセッションで f6000・f13990 を直接Readし純黒を確認した。

## なぜinvalid_runではないか

- 18日invalid_runの条件不成立はextracted不完全（`sceCdSearchFile failed` 反復）によるものだった。本runはextracted hash・exe・source・入力・state-load・target到達がすべて成立している。
- session不成立は、画面がstate-load直後から黒のまま対戦へ遷移しない結果として発生しており、条件の欠落ではなくd09ce14の挙動そのもの。18日reacquire2では同条件でbattle entry f5501・session成立したため、差はsource（d09ce14）側にある。
- したがって両レバーOFFでも黒化が残ることは、既定ONの2レバーが原因でないことを示す有効な不合格として扱う。

## 留意点

- 本runのexeはregen生成物でビルドしたもの。生成物差異が黒化の別原因になりうるため、live生成物での再ビルド（`hist-20261220-livegen-build-114`）で検証する。

## livegen結果（2026-12-28 04:27:19）

- live生成物で再ビルドしたexe（`BB7D0FDD…`・57,348,608 bytes・RELEASE_OK）で両レバーOFF検証を行った結果、両seat session established f5501・inBattle=1・rollback 8/6・17 captureすべて表示正常（直接画像確認: DECIDE THE DESTINY・GOD FIST BLOW・PLAYER SELECT）。visual gateのFAILはrollback bracket不足2件のみ（loaded=2・loaded=101）。
- 判定: 黒化要因はregen生成物だった。hand-written d09ce14と両レバーは原因ではない。単独レバー検証は不要とし、両レバー既定（ON）の対照（`hist-20261220-ggpo-livegen-114`）で既定挙動の正常性を確認する。

## 既定対照結果（2026-12-28 04:41:23）

- 両レバー既定（ON）でも両seat session f5501・inBattle=1・rollback 18/2・表示正常（直接画像確認）。FAILはseat1 bracket不足（loaded=2）1件のみ。
- 黒化要因はregen生成物であり、両レバーは原因ではないと確定した。次は現行ソース（`ef3a601`・`PS2Recomp_unified_release_ltcg_114` exe）で17 frames同条件の検証を行う。
