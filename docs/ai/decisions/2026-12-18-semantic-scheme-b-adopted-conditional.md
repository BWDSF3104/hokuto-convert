# semantic state scheme (b) 再導出方式を本命採用（条件付き）＋旧形式 GGPO 状態タグ

**Date**: 2026-12-18
**Status**: 決定済（ユーザー決定 2026-12-18）
**対象**: decision-brief 項目 11a「scheme (a)/(b) 採用 — 判断待ち」の決着

## 決定

**semantic state 保存方式として scheme (b) 再導出方式を本命として採用する。**

- **採用確定条件（両方の通過が必要・未充足のため採用は「本命」時点）**:
  1. **全面（全 action）static 確認** — runbook §1.7 基準（tsig 全 run 一定 ∧ 各 (player,act) 群 ssig stable ∧ class coverage 報告＋決定論ゲート全 run 必須）。第一批（C1-C5・2026-12-18）で手法・安定性は確認済、coverage gap 残（部分充足）。
  2. **bone 再導出 rollback test 通過** — 第五批 事前固定基準（restore 後再導出 bone ページが実 T+k と byte-identical・必要 frame ≈16 以上・漏れ連言発火率 ≤1%）。完了・**PASS**（2026-12-18・verdict=PASS・全項目一致・conjRate=0・harness 実装済 nested 89bc332・§8・T=7100 K=16・詳細: semantic task 検証結果節参照）。
- **scheme (a)（content 保存・上限 43,520B/player・導出依存なし）は堅牢代替として保持** — 条件 1・2 いずれかが失敗した場合の fallback。
- **既定化は都度判断のまま**（derive 挙動を env 既定にするかは別ユーザー判断・本決定に含まない）。**(2026-12-18 superseded: 既定化決定済み — semantic ON 既定・`0` で旧形式へ即時戻し・詳細「既定化決定」節参照)**

## 根拠（証拠・2026-12-18 時点）

- **E4 SUCCESS × 6 run**（SEED＋C1-C5・coverage 第一批）: type_sig 全 run 一定（`0xf74a92d4`）＋ 54 (player,act) 群すべて ssig stable（single-sample 1 群＝P2 act=81 は保留計上）→ template static 前提が対戦到達可能部分集合で成立。
- **決定論ゲート 5/5 DETERMINISTIC**（C1-C5 ON/OFF・`fields_first_diff={}`・全 30 field 一致）→ 計装 nonimpedance。
- **容量優位**: (b) 最小 4B（＋0x68 state base＋entry content）vs (a) 43,520B/player。
- **outside bone prior favourable**（第五批: gF18/tick static で bone 変化 0/253）— 支持だが証明ではない（rollback test 完了・PASS 2026-12-18・再導出可能性実証）。
- C2 の E3 FAIL は再解析結論（intro/phase 駆動 stall は slot timer でない）と整合 — E3 は (b) の核心前提ではなく E4 が核心。

## 条件状況（2026-12-18・第一批結果照合）

- **条件 1（全面 static 確認）: 部分充足** — 観測 class（P1 24/231=10.4%・P2 30/243=12.3%・54 群）で基準 (i)(ii) 充足。class gap 残: ブースト dash／投げ／ノックダウン／wakeup／挑発／stage gimmick（未脚本化）＋未観測のキャラ固有 id。補完路＝C6+ 入力拡張／静的 table 列挙／他 state asset（runbook §1.7）。
- **条件 2（rollback test）: 充足** — 完了・PASS（2026-12-18・verdict=PASS・全項目一致・restoreOk/fidelityOk/resimOk/boneMatch/crcMatch/semMatch=1・conjRate=0・harness 実装済 nested 89bc332・§8・T=7100 K=16・詳細: semantic task 検証結果節参照）。

## 実装設計要件（ユーザー指示 2026-12-18）

実装設計の変更箇所は「**ホスト側（runner の capture/restore/再導出）**」と「**ゲストコード改変**」に明示分割する。ゲストコード改変が必要な場合は理由・差分・決定論影響・切り戻し・env ゲートを付けたパッチとして追跡可能な形で設計に含める。設計正典: `docs/ai/reference/semantic-implementation-design.md`（現状期待: ゲスト改変 0・ホスト側のみ・パッチ数 0）。

## タグ: 旧形式 GGPO 状態 checkpoint

- 注釈付きタグ `checkpoint/old-format-ggpo-20261218`（タグオブジェクト `5d69c48`）を HEAD `c64e205` に作成（ユーザー・2026-12-18・旧形式 GGPO 実装時の状態記録）。
- **2026-12-18 origin へ push 済**（`git ls-remote` で `5d69c485d11e588b16b2ce5543ef23c005564c39 refs/tags/checkpoint/old-format-ggpo-20261218` 確認）。**タグの指すコミットは変更しない**（c64e205 のまま）。

## 実装着手承認（ユーザー指示 2026-12-18）

semantic 実装の着手を許可。条件:

1. **旧/新形式切替**: env/設定で旧形式／新形式を切替、**既定は旧形式のまま**（新形式は env OFF 既定・既定化は別判断）**(2026-12-18 superseded: 既定反転済み — 新形式 ON 既定・`=0` で旧形式へ即時戻し・詳細「既定化決定」節参照)**。タグ `checkpoint/old-format-ggpo-20261218`（5d69c48・c64e205・origin push 済）＝旧形式状態の保持点。切替機構／旧経路保持は新旧いずれの実行時にも余分な per-frame overhead を持ち込まない（分岐は起動時／セッション開始時確定・hot path なし）。
2. **A/B 実測**: 判定基準は実装前に事前固定（`reference/semantic-implementation-design.md` §7: C-a inertness gate＝B-old vs A state hash DETERMINISTIC／C-b step Δ≤+0.05 ms/F pass・+0.19 上限／C-c save・C-d load Δ≤+0.05/+0.10／C-e peakWS Δ≤+10MB/+30MB／C-f 新形式 reference arm・battle 窓 target 22000 loopback・.104 only・release LTCG・各 arm ≥2 サンプル）。基準超過 → 原因＋対策案報告・**既定化しない**。
3. **rollback test を実装とセットで実施**（`reference/semantic-implementation-design.md` §8 harness・第五批 事前固定基準 変更なし）＋採用確定条件の充足判定を更新。 — 完了: rollback test PASS（2026-12-18・条件2 充足・採用確定条件の充足判定更新済）。
4. ゲストコード改変は 0 件見込み維持；必要時は理由・差分・決定論影響・切り戻し・env ゲートを明示してから進行。決定論ゲートを各段階で確認。

## 条件状況更新（2026-12-18・第二批＋静的 table 列挙 完了）

- **条件 1（全面 static 確認）**: **static 側（全 id 側）充足** — 全 231/243 id entry有効ポインタ＋frame 間不変＋4 run（v5/step2_Ph/step2_J1/vs2p_rddump）横断 byte-identical＋rec+0x70 直接照合全 MATCH（mapping:838 未確認解消）＋.114 cross-host IDENTICAL（precheck PASS・SSH 正攻法）。runtime 側＝class coverage P1 13.0%/P2 13.2%・ブースト（証拠: id 30 が R1 直後 f7202-7249）／ノックダウン（既存 id 連鎖 71→77→79→94/96）／必殺 3 コマンド（156/158/161/162）到達・wakeup（タイミング不一致・C10 候補）／挑発（帰属不能・id 102 出現も）／投げ・stage gimmick（文書なし）＝証拠不足。**scope 裁定 確定（ユーザー決定 2026-12-18）**：条件1＝確定（対戦到達可能 class 全称＋全 id 静的補完）— 下記「条件1 scope 裁定の確定」節参照。
- **条件 2（rollback test）**: 完了・PASS（2026-12-18・verdict=PASS・全項目一致・conjRate=0・harness 実装済 nested 89bc332・§8・T=7100 K=16・詳細: semantic task 検証結果節参照）。
- **(a) 堅牢代替**: 保持（変更なし）。

## 条件1 scope 裁定の確定（2026-12-18 ユーザー決定・上記「条件状況更新」の scope 裁定待ちを置き換える）

- **ユーザー裁定**: 条件1 の scope ＝「**対戦到達可能 class 全称＋全 id 静的補完**」で確定。**条件1＝確定（充足）扱い**（以前の「部分充足／scope 裁定ユーザー待ち」は superseded）。
- **採用確定条件（1＋2）状況**: 条件1（全面 static 確認）＝**充足** — 全 id 静的補完完了（全 231/243 id 有効ポインタ＋4 run 横断 byte-identical＋rec+0x70 全 MATCH＋.114 cross-host 一致）＋対戦到達可能 class coverage（walk/jump/攻撃/guard/hit-react/entry／必殺 4／ブースト／ノックダウン／必殺 3 コマンド到達。wakeup＝C10 再試行進行中・任意補完、挑発/投げ/stage gimmick＝証拠不足だが scope 裁定により非ブロック）＋条件2（bone 再導出 rollback test）＝**PASS** → **採用確定条件両方充足**。
- **既定化＝別判断（まだしない・ユーザー決定 2026-12-18）**: 既定は旧形式・新形式 env 既定 OFF 維持。**既定化判断の前に task2 実証 run が必須** — loopback vs2p＋input logging（.104 local 2seat・semantic ON＋battle 入力＋`PS2X_ONLINE_INPUT_LOG`）で新 exe（df2d2e5）の `[ggpo:semantic]` load 行実証＋semantic 書き込み込み load stall 有無を確認。**0 件の場合は rollback 回数／rollback 先フレーム／capture valid・invalid 内訳を実測で確定して報告し、次の方式（.114 live online 等）へ自己判断で進まず判断待ち・合成証明での受け入れにも自己判断で切り替えない**（ユーザー決定 2026-12-18）。**(superseded 2026-12-18: task2 実証 run 完了＋既定化 決定・実装・回帰 全項目 PASS — 詳細「既定化決定」節参照)**
- **wakeup C10 再試行（task3）＝任意補完（並行・非ブロック）**: ノックダウン 94/96 窓（f7106-7137）内の押しで 1 run、wakeup class 証拠を取得。条件1 確定をブロックしない。

## 既定化決定（ユーザー決定 2026-12-18・実装＋回帰 全項目 PASS）

- **決定**: semantic 新形式を**既定**化する。従来の「既定は旧形式のまま／既定化は別判断」（「決定」節・「実装着手承認」条件1・「条件1 scope 裁定の確定」節の既定化待ち記述）は **superseded**。
- **制約（ユーザー指定）**: (1) env による旧形式への戻しを保持し即時戻し可能（`PS2X_SEMANTIC_STATE=0`）。(2) 切替機構が hot path に per-frame overhead を持ち込まない（セッション開始時確定を維持）。(3) 回帰検証は自律進行。(4) build は .114 優先。(5) blocking wait／ポーリング禁止。(6) 回帰で問題が出たら既定切替を確定せず旧形式既定へ戻し原因＋数値報告。
- **実装**: `envSemanticEnabled()` 既定反転（unset/empty→ON・`=0`→OFF）。切替はセッション構築時一度のみ解決（hot path に getenv なし）。`[ggpo:cfg] semantic_state=` ON/OFF 構成ログ追加。stale コメント訂正。vendor nested commit `b446f36`（local のみ・push 禁止）。高速事前チェック PASS（35s）。
- **build**: .114 Release LTCG `semev_defaultflip_114`（exit 0・~35分・clean gate PASS HEAD `b446f36`）。成果物 manifest_id `29d943ba2ecfdf23`・flagcheck pass（class `release_ltcg`・ltcg full）・exe sha256 `ab31fa95…`・DLL 29 個隣接維持。
- **回帰**（`semev_defaultreg`・.104 local 2seat loopback vs2p・exit 0・5分8秒・manifest `29d943ba2ecfdf23`）:
  - Mode A（既定・env なし）: `[ggpo:cfg] semantic_state=ON`・`[ggpo:semantic]` load 行 fidelity=1/leakConj=0/live==saved（seat2 50・seat1 1）・`fidelity=0`/`leakConj=1` 0 match・invalid=0・stall なし（step max ~210ms）・load avg 9.0ms/max 13.7ms。
  - Mode B（`=0` 旧形式）: `[ggpo:cfg] semantic_state=OFF`・`[ggpo:semantic]` 行なし（旧形式 inert）・clean exit・load avg 6.4ms。
  - **決定論（ON vs OFF）**: `r011_state_hash_compare.py` 両 seat → `verdict=DETERMINISTIC fields_first_diff={}`（85 vblank 100..8500・全30 field 一致）＝**既定反転はゲーム状態を変更しない**。
  - **性能**: step ~7.8-8.0ms/frame（~8.0ms 基準整合）・semantic load avg ~9.0ms（task2 r2 8.1ms ≈・汚染級 651/1901ms でない・flush 修正実効）。rollback 数差（seat2 50 vs 87）は local loopback タイミング artifact（state hash 一致で無関係確定）。
- **結論**: 回帰 全項目 PASS・問題なし・既定化確定。戻し点＝`PS2X_SEMANTIC_STATE=0`（旧形式）またはタグ `checkpoint/old-format-ggpo-20261218`。
- **AGENTS.md**: 「既定は旧形式」記述は既定化により stale だが write-protected のため未変更（報告にて更新を提案・ユーザー承認待ち）。

## 関連

- decision-brief 項目 11a（`docs/ai/tasks/2026-12-17-decision-brief.md`）
- semantic task 検証準備節＋第一批 coverage run 結果 subsection（`docs/ai/tasks/2026-12-17-semantic-state-extraction-probe.md`）
- runbook §1.7 全面 static 確認（`docs/ai/reference/semantic-evidence-probe-runbook.md`）
- 実装設計（`docs/ai/reference/semantic-implementation-design.md`）