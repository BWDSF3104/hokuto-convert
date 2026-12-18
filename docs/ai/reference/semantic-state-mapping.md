# semantic state mapping（アドレス↔意味対応表・主線2 Step 3-4 記録先）

**Status**: Step 3 進行中（ホット関数本体 7件＋絶対アドレス参照・境界マップ済／0x1fef000 書き込み元は未解決（動的 write trace 要）／推測は「推測」と明記・確定は Step 4 動的安全認後）
**Date**: 2026-12-17 作成
**出典**: task `2026-12-17-semantic-state-extraction-probe.md`（主線2）＋generated ソース静的解析

## 既知 fact（恒久住所・AGENTS.md 正典）

| アドレス／PC | 意味 | 備考 |
|---|---|---|
| 0x30bfc1 | scene enum（quad・stride 0x10・scene==2 が battle 窓・**enum 意味は下記訂正参照**） | host 側 runner 直読（main.cpp:784-793）・guest コード内に絶対アドレス参照なし |
| 0x2FC4C0（gp-0x7BB0） | record manager（record 236 bytes・sub_001CE6D0(idx)=pool+idx*236・link +0x5E/+0x60/+0x62） | guest は gp 相対アクセス・絶対アドレス参照なし |
| 0x3088D0 | ゲーム allocator 制御 block（end 0x3088D4 等） | generated part_000:126908/127099 で参照（FAST_READ32） |
| 0x2C7ED8 | dlmalloc state（top=[0x2C81E0]） | guest コード内参照は次ターンマップ |

### scene enum（0x30bfc1）意味の訂正（2026-12-19・VS 2P charselect asset 取得 run 実測）

既往記録（auto-op 系設計書・「0=attract/1=charselect/2=battle」）は **attract デモ flow** 由来で、VS 2P 実測とは enum=1 の解釈が衝突する。VS 2P flow（menu→VS 2P→PLAYER SELECT→VS intro→battle）の実測 capture＋scene-trace（task `2026-12-18-dispatch-optimization-investigation.md` §charselect asset 再取得）よる確定値:

| enum | 実測 screen（capture 証拠） | 備考 |
|---|---|---|
| 0 | title / menu / **charselect（PLAYER SELECT 選択グリッド）** | f3400 メニュー・f4200/f4400 PLAYER SELECT。旧「attract のみ」は不正確 |
| 1 | **VS intro / staging**（黒迁移＋キャラ確定後・f4623/f5000） | 旧「charselect」は実質この pre-battle staging（auto-op の「KENSHIRO/PUSH START」確認画面もここ） |
| 2 | battle（f5501・session 窓） | 既往と一致 |

**含意**: (a) キャラ選択グリッド（charselect）は enum=0 であり、enum=1 ではない。(b) scene enum は「画面」の 1:1 指標ではなく game の scene-phase 変数で、lobby(0)/staging(1)/battle(2) の大分類。menu/versus/アーケードの独立 enum への拡張は未実装（jump-in-auto-operation-design.md:228 既存）。(c) asset の scene quad=[0,0,0,0] は title だけでなく menu/charselect も含むため、scene enum 単独では lobby 内の画面を区別できない（capture 証拠が必須）。

## Step 3 エントリ（generated ソース静的解析・推測は「推測」と明記・候補変動自体を証拠にしない）

| PC／シンボル | dispatch share | 観測パターン | 意味（確定／推測） |
|---|---|---|---|
| 0x2920a0＝sub_002920A0 | 14.6% | 引数 2 件の float@+0x4 主比較＋int@+0x0 副比較→ -1/0/1 返却（part_014:55930-56039） | **推測**: 順序付け／選択ユーティリティ（per-frame 並べ替え・優先選択）。未確定 |
| 0x292d10＝sub_00292D10 | 8.1% | trunc(a0/16) 算術＋0x30000000 OR 合成＋`lw gp-0x797C`→`sd` 64bit 書込→`+0x10` bump・`sw` 戻し（part_014:59154-59247・小関数） | **推測**: バンプポインタ・スタック push ユーティリティ（gp-0x797C＝cursor・per-frame 16byte slot 積）。gp 相対 cursor は record manager（gp-0x7BB0）と同アクセス様式。未確定 |
| 0x293d10＝sub_00293D10 | 6.6% | float 定数 16.0（0x41800000）で引数 float 2件 scale→cvt.w.s truncate→slti 0x4001（16385）比較＋0x3FFF（16383）clamp（part_014:63195-63289〜） | **推測**: float 座標→14bit 固定小数点変換（clamp 0..16383）。**位置系状態の有力候補**（per-frame per-object 座標変換頻度）。未確定 |
| 0x25bc20＝sub_0025BC20 | hot | return stub: `jr $ra`＋delay slot `lw $v0, gp-0x7E00`（=0x2FC270）（part_012:7763-7797） | **推測**: 単一 global の getter stub（record pool 0x2FC4C0 の直前 0x2FC270）。per-frame 呼ばれ dispatch share 高。未確定 |
| 0x26da60＝sub_0026DA60 | hot | return stub: `jr $ra`＋delay slot `lw $v0, gp-0x7AE8`（=0x2FC588）（part_012:94030-94064）。隣接 sub_0026DA70 は同一アドレスへ `sw $a0`（setter・part_012:94069-94103） | **推測**: global 0x2FC588 の getter/setter ペア（record pool＋0xC8）。per-frame get/set で share 高。未確定 |
| 0x290f30＝sub_00290F30 | hot | `slti $a0,0xBB8`（index<3000 guard）→ base `lui 0x32`＋`addiu 0x2BA0`＝0x322BA0＋`index*64`→`lhu`（uint16 読出）→ return（part_014:50730-50809） | **推測**: stride 0x40・uint16@+0 のテーブル accessor（index 上限 3000）。per-frame per-entity 参照で share 高。データテーブル（技/フレーム/ステータス列）の有力候補。未確定 |
| 0x297c60＝sub_00297C60 | hot | loop: 配列 pointer v1・stride 0x20（`addiu $v1,0x20`）で a0 要素順に `lwc1` float→`c.lt.s f1,0.0`→負値なら a2++・a3 は総 iteration（part_014:77736-77825〜） | **推測**: stride 0x20 float 配列のスキャン（負値 count／閾比較）。per-object record（32byte slot）スキャンの有力候補。未確定 |

### 絶対アドレス参照（generated 内・guest コードから直接参照する rdram アドレス）

| アドレス | 参照元関数 | 観測 | 意味（推測） |
|---|---|---|---|
| 0x309A00 | sub_0028BA20（part_014:20510〜）・sub_0028BB50（20898〜） | FAST_READ32 単一 dword（20612/20780/21036/21073） | **推測**: 単一カウンタ／フラグ値（フレームカウンタか状態フラグ）。未確定 |
| 0x2E67D0-0x2E67F4 | sub_0028BC10（21151〜） | float 配列 8+ 件 FAST_READ32（21208-21283） | **推測**: per-object float 座標／パラメータ配列consumer（位置系有力候補）。未確定 |
| 0x2E64A0/0x2E64A4/0x2E64A8/0x2E64AA/0x2E6524/0x2E6528/0x2E652C 読出＋0x315970/74/78/7A 書込 | guest 領域 0x288328-0x2883a4（登録 entry sub_00287CB0@0x288318・register_functions slot 401604） | lw/lhu で 0x2E64xx-0x2E65xx ペア読出→sw/sh で 0x315970-7A 書込（ps2TraceGuestWrite 付き・part_014:2254-2349）＋gp-0x7A28（=0x2FC648）読出＋`sll 2` | **推測**: 構造体ブロック（0x2E64xx・float/uint16 ペア）を traced mirror 領域 0x31597x へ pack/copy する転送処理。位置・パラメータ mirror の有力候補。未確定 |
| 0x3088D0 | sub_0011F540（0x11f540-0x11f620・part_000:126875-127174・参照 126908/127099） | FAST_READ32（allocator 制御 block） | 境界マップ済。sub_0011F540＝**allocator 破棄関数**（AGENTS.md 既知 fact func_11F540 destroy）と整合 |

## Step 4 アドレス級動的安全認（第 1 ラウンド・2026-12-17・negative 結果）

- **probe**: `docs/ai/tmp/step2_addr_probe.py`（scratch・gitignore）で Run A dump を frame 比較。対象候補: 0x309A00・0x2FC588・0x2FC270・0x2E64A0/A4/A8/AA・0x2E6524/28/2C・0x315970/74/78/7A・0x2E67D0-F4（float 配列 10 件）・0x322BA0+i*64（uint16・i=0..7）。
- **結果（6200 vs 6500 および 6500 vs 7000・いずれも）**: 全候補 **static**（変動 dword なし）。0x2E64A4=0x50434947（ASCII タグ）・0x2E6524=0xFFFFFFFF・0x2E6528/2C=0x0000FFFF・0x2FC588=0x00308A50（ポインタ値）・0x322BA0 表は i=7 のみ 1・float 配列は全 0.0・0x31597x は全 0。
- **解釈**: 現行の静的候補は **接近移動（S1・capture f6500 離間→f7000 隣接）で変動する位置状態ではない**。位置状態は候補外（heap 領域 0x1Cxxxxx-0x1Fxxxxx または 0x2Cxxxx-0x2Dxxxx 等の動的/BSS 領域）の有力候補（**推測**）。
- **次**: Run A の S1 固有変動ページ（diff レポート 52 ページ）を page 級スキャンし、移動と整合する float ペア（片軸単調 delta）から位置アドレス候補を特定 → 本表へ昇格（推測明記のまま）。

### Step 4 アドレス級動的安全認（第 2 ラウンド・2026-12-17・位置候補特定）

- **手法**: `docs/ai/tmp/step2_pos_scan.py`（4KB page 級 float スキャン＋3 frame pair の単調性確認: 6200vs6500 walk 前／6500vs6650 walk 中／6650vs7000 walk 後・Run A dump）。
- **位置候補（推測）**: **0x1E55E2C/0x1E55E34（pair・stride 8）**: 114.78→128.62（d=13.84）が walk 中 window のみ変動・walk 前（6200vs6500）と walk 後（6650vs7000）static → P1 位置候補（軸同定未: x か y か）。**0x00A8A72C**: 115→128（d=13）同一単調性 → mirror／固定小数点または第 2 軸候補（0x1E55E2C との大小関係 13.84 対 13.0 未確定）。
- **除外**: 0x00A8C24C（115→137 は walk 後 idle で変動 → P1 位置でない。P2 位置候補は未解決）。0x01E41038 群（0→31.84→33.53 で両 window 変動 → animation／蓄積カウンタで位置でない）。0x1E41000/0x1E61000/0x1E62000 の 0→値群（stride 0x80/0x20・window 内の slot 初期化 → 効果／パーティクル slot 推測）。
- **mapping との関係**: sub_00293D10（float→14bit 固定小数点）と sub_00297C60（stride 0x20 float スキャン）は位置変換／スキャン consumer の有力候補。0x1E55E2C／0x00A8A72C との対応は未確定（Step 4 継続）。
- **未解決**: 軸同定（x/y）・pair partner（0x1E55E34）・P2 位置アドレス・固定小数点変換との関係・0x00A8A72C の意味（mirror か別軸か）。

### Step 4 アドレス級動的安全認（第 3 ラウンド・2026-12-17・E7 P2 walk・P2 位置候補）

- **手法**: step2_E7（seat2 LEFT walk 8200-8500・seat1 approach 後 idle・dump 8100/8500）を `step2_pos_scan.py` でスキャン（8100vs8500）。
- **cross-check**: 0x1E55E2C（P1 位置候補・第2ラウンド）は E7 で **static** → P1 slot は P2 のwalkに影響されず run 分離確認。
- **P2 位置候補（推測）**: **0x1E5445C/0x1E54464 pair（stride 8）**: 80.0→36.37（d=-43.63）＝左向きwalkで減少 → **P2 x 候補**。mirror: 0x00A8A3C8（80→37・d=-43）。
- **他候補pair（walk 対象オブジェクトのパラメータ slot か camera 関連・未確定）**: 0x1E533C4/CC（117.54→167.75・d=+50.22・mirror 0x00A8B250 118→168）・0x1E548FC/04（75.09→96.28・d=+21.19・mirror 0x00A891E0 75→96）・0x1E53774/7C（155.31→147.86・d=-7.46・mirror 0x00A8A064 155→148）。0xA8xxxx は 0x1E5xxxx pair の round 値 mirror（対応 4 件確認）。
- **軸同定（E8 で解決・2026-12-17）**: 0x1E5445C/64 ＝ **P2 x 軸候補確定（符号反転確認）**: LEFT walk d=-43.63（E7）／RIGHT walk d=+34.82（E8）。0x1E548FC は両方向同一 d=+21.19（方向非依存・x でない）・0x1E533C4/0x1E53774 は E8 static・E7 変動（方向依存・x でない）→ 意味は未確定（camera か他パラメータか）。0x1E55E2C は E7/E8 static（P1 slot 分離確認）。
- **E6 判定**: subagent バッチ返答待ち（G1〜G4）。

### Step 3 補足: sub_00293D10／sub_00292D10 本体（2026-12-17・推測は推測と明記）

- **sub_00293D10（0x293d10-0x293d80・part_014:63193-）**: **float→fixed-point packer**。f0=16.0f 定数 → f1=16×f12・f0=16×f13（mul.s ×2）→ cvt.w.s で int32 化 → 上限 clamp: 値 ≥16385（slti 0x4001 で判定）→ 0x3FFF（16383）に置換 → dsll32 で 2 つの 16-bit フィールドを upper/lower に pack。**推測**: 座標等の 2 成分量の fixed-point（1/16 単位・上限 0x3FFF＝14-bit 相当）変換。position 候補（0x1E55E2C／0x1E5445C は float32 ページ）とは別レイヤの符号化 → どのフィールドが x/y かは動的確認未実施。
- **sub_00292D10（0x292d10-0x292d60・part_014:59152-）**: **pack/store helper**。v1=trunc(arg0/16)（bgez 分岐: 非負は sra 4・負は addiu 0xF 後 sra 4＝trunc 除算）→ 64-bit 値 [upper=arg1・lower=0x30000000|trunc(arg0/16)] を sd で [gp-0x797C]（=0x2FC6F4）へ書き込み。**推測**: 0x30000000 tag 付き pack descriptor 書き込み。16 単位量子化は grid/tile 座標か fixed-point 入力の可能性。意味未確定。
- **cross-reference 未解決**: sub_00293D10 の pack 出力（int16 field）と position 候補 float32（0x1E55E2C/0x1E5445C）の対応は未確認（別符号化レイヤの推測のまま）。

### 第4ラウンド: E11 反証と新 flip family（2026-12-17・P1 walk run・推測は推測と明記）

- **E11 設計**: P1 LEFT 8200-8350 → RIGHT 8360-8500（P2 idle）・dump 8100/8350/8500。画面確認: P1 は左→右へ移動（入力有効）・P2 画面移動は camera pan のみ。
- **旧候補反証**: **0x1E55E2C/34 は E7/E8/E11 全 walk で static**（114.78/128.62 一定）→ **デッド候補・P1 位置候補から降格**（第2ラウンドの「変動」は別条件由来か）。**0x1E5445C/64**: P2 walk 反応（E7 36.37／E8 114.82）は維持するが **E11 で P2 idle かつ 8500 のみ 80→-21.43 jump** → 純粋 P2 x でない（boundary/reset event か shared 変数か未解決・caveat 付き候補へ降格）。
- **新 flip family（P1/P2 両 walk に符号反転で反応）**: 0x01E51730/738・0x01E5181C/824・0x01E51908・mirror 0x00A88354・0x00A88D04・0x00AAECC8。E11: 0→負→正（P1 LEFT/RIGHT）。E7（P2 LEFT）: 正→負。E8（P2 RIGHT）: 正→正増加。baseline が run 依存（E11=0・E7/E8=1.3969/11.175/22.35 等）→ **推測: 両者 x の和／平均型または共有 walk accumulator**。per-player x ではない。
- **P1 専用 walk slot**: 0x01E514BC: E11 のみ変動（0→-3.5→+3.0）／E7/E8 static → **P1  walk 反応 slot**（推測: P1 walk delta／velocity 系。値が画面移動 ~100px に対し小さいため正規化量か）。
- **shared/camera 候補**: 0x01E53778/80: E11 P1 LEFT で 160.23→104.50・E7/E8 P2 walk で 160.23→879.75（両 walk 反応・ huge delta）→ shared または camera 系（推測）。
- **未解決**: per-player 一意位置アドレスは依然未確定。次 probe（E12）案: 単独 walk × 密 dump（walk 中 50 frame 間隔）で monotonically ramp 形状の per-player x を抽出・あるいは 0x01E514BC 系と 0x01E5445C 系の交差で P1/P2 を切り分け。

### 候補条件評価（E12 準備・2026-12-17・ユーザー指示 3 条件）

**条件**: (a) walk 中単調変動、(b) walk 前後 static、(c) 相手 idle 時不変（他 player walk run で static）。確定条件を満たさない候補は候補止まり・意味付けは推測明記。

| 候補 | (a) walk 中単調 | (b) 前後 static | (c) 相手 idle 不変 | 状態 |
|---|---|---|---|---|
| 0x1E55E2C/34 | ✗（E11 walk で static） | （全体 static） | ✓ | **反証**（デッド候補） |
| 0x1E5445C/64 | ✓（E7/E8 monotonic） | ✓（E7/E8） | ✗（E11 P2 idle・8500 jump 80→-21.43） | 候補（caveat 付き）・純粋 P2 x として反証 |
| 0x01E514BC | 未確定（E12a 密 dump 待ち） | 未確定 | ✓（E7/E8 static） | 候補（P1 専用 walk slot・**推測**） |
| flip family 0x01E51730/738・0x01E5181C/824・0x01E51908・mirror 0x00A88354/8D04・0x00AAECC8 | ✓ 風（E7/E8/E11 walk で符号変動） | 未確定 | ✗（両 walk に反応） | 候補（shared 変数・**推測**: 両者 x の和／平均型）・per-player として反証 |
| 0x01E53778/80 | ✓ 風 | 未確定 | ✗（両 walk 反応・huge delta） | 候補（shared／camera 系・**推測**） |

- **per-player 一意位置候補の切り分けは E12（単独 walk × 密 dump）で実施中**: ramp 形状（walk 中単調＋前後 static）＋ cross-run isolation（own-walk で ramp・他 run で static）を満たすアドレスのみ per-player 候補へ昇格。それ以外は候補止まり。

### Step 3 補足2: 0x3088D0 境界マップと 0x1fef000 trace 手段（2026-12-17）

- **0x3088D0 参照境界**: part_000:126908／127099 の両参照は同一関数 **sub_0011F540（game allocator 破棄・func_11F540）** 内。境界 = part_000:126877-127175（次 header sub_0011F620 @127176）。意味整合: allocator 制御 block（base/end/size/used/free list）の破棄経路＝AGENTS.md 既知 fact と整合。
- **0x1fef000 静的 pointer scan**: ELF 静的範囲（0x100000-0x39B100）を u32 scan → pointer slot 2 件: **0x2C5060→0x1FFE000・0x2F8BE4→0x1FF0000**。いずれも dirty ページ base 0x1fef000 と不一致・generated 内に絶対参照および gp 相対参照（gp-0x3F010／gp-0xB48C）なし → static 特定は未決のまま。
- **trace 手段確定（KI-42 診断・env gate・コード変更不要）**: `PS2X_RDRAM_WRITE_TRACE=1`＋`PS2X_RDRAM_WRITE_TRACE_RANGE=start-end`（hex guest rdram offset・inclusive-exclusive）で capture 有効化・**stderr に caller PC 列表＋bytes dump**（ps2_rdram_write_trace.cpp:97-129）→ caller guest PC を function 境界へ mapping すれば書き込み元特定可。bad range 時 default 0x8d2000-0x91c000（:309）。VEH 失敗時 disable（:354）。
- **next**: trace run（RANGE=1fef000-1ff0000 近傍）は runner 単一遵守上 E12 完了通知後に投入。

### 第5ラウンド: E12 per-player ramp 候補確定（2026-12-17・単独 walk × 密 dump・推測は推測と明記）

- **手法**: E12a（P1 RIGHT walk）／E12b（P2 LEFT walk）各 dump 10 frame（8100-8700・walk 前後込み）を pair 分類: walk サンプル毎変動 count（moves）＋cross-run isolation（own-walk で ramp ∧ 他 run で static）。
- **per-player 候補（3 条件充足・shape 確定）**:
  - **P1**: 0x01E76A78/80/90/98/A8/B0（3 pair・stride 16）。E12a: 0,0 → walk 中単調上昇（468→993 等）→ walk 後 freeze；E12b: 全 0。**P1 位置候補（推測: x 系）**。
  - **P2**: 0x01E76F08/10/20/28/38/40。E12b: 0,0 → walk 中単調下降（722→199 等）→ freeze；E12a: 全 0。**P2 位置候補（推測: x 系・下降方向は E7 の P2 x 符号と整合）**。
  - **caveat**: pre-walk が 0 であり walk 開始時に初期値へ jump → **lazy-init**（walk まで書込ゼロ）の可能性。units 不明（画面 ~100px に対し ~993-1091）。6 slot 各意味（x の mirror／velocity／y 等）は未確定 → **axis 同定は jump run（y 分離）で**。
- **shared family（camera／midpoint 推測）**: 24 address が両 walk で符号反転 ramp（0x00308A60-AB0・0x00A88354/85C0/8B14/8D04・0x01E51730/81C/908/9F4/AE0・0x01E3EA38）→ P1 walk と P2 walk で正反応 = 片側固有でなく shared（camera／midpoint 推測）。per-player 位置候補から除外。
- **旧候補との関係**: 0x1E5445C/64（caveat 付き候補）と 0x01E514BC（P1 専用 walk slot 推測）は本ラウンドで per-player 位置候補ではないことを追加証拠（E12 cross isolation で shared／非 ramp）。0x1E76 系が現時点の唯一の per-player ramp 候補。
- **next**: jump run で y 分離＋axis 確定（x か y か）・0x01E76 slot 6 件の内訳。E13（0x1fef000 write trace）は runner 単一遵守で本ラウンド解析と並行投入済（pid 1232・完了通知駆動）。

### Step 3 補足3: E13 write-trace 結果（2026-12-17・0x1fef000 書き込み元・推測は推測と明記）

- **run 結果**: exit 1（SEAT_NONZERO_EXIT seat1=2 seat2=2・wall 905s＝cap 到達）→ **2 page range で 181,291,447 traps**（VEH overhead）で timeout 停滞。ただし **dump は exit 前に stderr へ flush 済**（main.cpp KI-42 flush）→ データ取得は成功。
- **取得データ**: writer line 17 種: early-boot（rip=0x33a3d8/0x33a509/0x33a669・frame 5-7／0x33e163・frame 34・callers=35062f0,314aca8,339d30,31553bd 等）＋ heavy per-frame writer（rip=0x3d0c1a/0x3d0eab/0x3d0ffc/0x3d1185・count 32-44・caller chain=35062f0,35062f0,318dcda,3507ab0 等）。bytes ペイロードも記録。
- **rip/caller の解釈**: **host module offset**（moduleBase 基準）。理由: 値が guest segment 上限 0x39B100 を超過（0x3d1185・0x35062f0 等）→ guest PC になり得ず・exe size（57,099,776B）内。→ 書き込み元は **host 側再コンパイルコード**。host offset → 再コンパイル guest 関数のマッピングには exe シンボル要。
- **シンボル状態**: ps2EntryRunner.pdb 存在（185MB・11:58:00）で exe（11:57:59）と同一ビルド一致。cdb/dumpbin は PATH になし・Windows Kits cdb なし・VS 18 Community の MSVC サブパス未確認。→ **マッピングは次ステップ**（pip pdbparse／VC 配下 dumpbin 探索／他 cdb）。再 run 不要（既存 dump で writer 線は揃う）。
- **再 run が必要になった場合**: target 縮小（8250 近傍）または 1 page range で overhead 抑制。

### Step 3 補足4: DIA マッピング解決（writer → 再コンパイル guest 関数・2026-12-17・install なし）

- **テーブル経路は棄却**: `register_functions.cpp` の `g_ps2RecompiledFunctionTable[507089]` は `= {}` zero-init（.bss）＋ `GeneratedFunctionTableInitializer` が runtime 充填 → **exe ファイル内に host pointer を持たない** → file scan による guest→host RVA 逆引きは不可。
- **DIA SDK cl ダンパ（BuildTools・新規 install なし）**: include\dia2.h＋lib\amd64\diaguids.lib＋bin\amd64\msdia140.dll。msdia140.lib 不在 → **LoadLibrary＋DllGetClassObject＋IClassFactory::CreateInstance**（COM 登録不要）＋ `IDiaSession::findSymbolByRVA(rva, SymTagFunction)`。工具: `docs/ai/tmp/step2_pdb_dia.cpp`＋`step2_build_dia.cmd`＋msdia140.dll コピー（gitignored）。
- **結果（E13 writer 24 RVA）**:
  - **rip 14 種すべてが再コンパイル guest 関数**: 0x24FED6/25000A/25017A→`sub_001037D8_0x1037d8`／0x33A045・33A176・33A2A7・33A3D8・33A509・33A669→`sub_0010CA08_0x10ca08`／0x33E163→`sub_0010CD18_0x10cd18`／0x3D0C1A・3D0EAB・3D0FFC・3D1185→`sub_001166B0_0x1166b0`。
  - caller: 0x314ACA8→`ps2BlockDiag::Guard::Guard`／0x24F9B0→sub_001037D8／0x339D30→sub_0010CA08／0x31553BD→`PS2Runtime::dispatchGuestBranch`／0x318DCDA→`EeScheduler::checkpointDue`／**0x3506B30・35062F0・350621C・35072B8・3507AB0 は PDB function symbol なし（unattributed・stack scan の stale word の可能性）**。
  - **整合性**: writer＝再コンパイル guest 関数 → guest コードが 0x1fef000-0x1ff0000（guest heap 上限近傍）へ書込を確認。guest 関数 4 件の semantics 特定は Steps 3-4 残項目。
- **E13 再 run 決定（target 縮小 8400→2500・TimeoutMs 900s 維持）**: E13 は 905s kill 時 frame 2895 到達 → 3.2fps・62.6k traps/frame（181,291,447/2895）。target 8400 完走 ≈2623s は測定域外外挿（trap rate 劣化で kill 再発リスク）。target 2500 ≈782s < 900s cap（13% margin）かつ kill 点以下の測定域内補間 → normal exit＋dump flush 完了の保証が強い。writer family はすべて frame ≤2366 までに出現（boot 2-34・steady 2364・late ≈1610）→ coverage 維持。**range は既 1 page（4KB）で縮小不可**。完了条件: normal exit＋dump 行数＝distinct 数＋最終行切断なし。投入: `step2_E13b_trace_run`（pid 10524・通知駆動）。

### Step 3 補足5: E13b 再 run 結果と PDB 工具選定結論（2026-12-17）

- **E13b 再 run 完了**（target 2500・wall 431s < cap 900s・normal exit code 0・ack 済）: **dump 完了条件充足**: writer 行 **244 = distinct 244**・最終行の bytes フィールド完全（切断なし）・total_traps 33,786,827。網羅不足（E13: distinct 549 対 14 行・途中切断）は解消。
- **244 distinct rip の DIA マッピング結果**: **215 件＝再コンパイル guest 関数**（E13 の主力 4 件 sub_001037D8/0010CA08/0010CD18/001166B0 を含む）＋ **22 件＝host runtime/stub/syscall helper**（Ps2FastWrite8/16/32/64/128・writeGuestBytes・writeCdSearchResult・ps2_stubs::__ieee754_rem_pio2f・sceGsSetDefDispEnv/DrawEnv・ps2_syscalls::GetOsdConfigParam・ReferSemaStatus 等）＋ **7 件＝unattributed**（rva 0xC46ECBC1〜0xC46ED86E＝exe RVA 範囲外の garbage／stale stack word 推測）。
- **writer 一覧（0x1fef000-0x1ff0000 書込元）**: guest 直接 store（215）＋ runtime fast-write 経路（22）。top family の semantics 特定＝Steps 3-4 残項目。
- **PDB 工具選定結論（候補比較）**: (a) **DIA SDK cl ダンパ＝採用**（install 不要・検証済・targeted RVA→name）／(b) llvm-pdbutil（公式アーカイブ clang+llvm-23.1.3-x86_64-pc-windows-msvc.tar.xz 860MB・sha256 `9ee6a2192fbb30c776415af529927f76ca6b5d1d55699bb1315f9878e610b5b8` 一致検証済・ダウンロード完了も**展開失敗（xz filter 不在）＋ユーザー指示で中止**）／(c) con2dis（Windows SDK 導入要）／(d) pdbparse（失敗・KeyError 62195）。**llvm-pdbutil 導入は中止**（DIA 解決済みのため二重導入不要・ユーザー指示 2026-12-17）。
- **整理**: S:\AppS のダウンロード 5 ファイル（tar.xz 901,331,280B・jsonl×3・23.1.8 の 9 バイト失敗ファイル）を `kilo-recycle-external <path> -Approved` でゴミ箱へ（承認範囲の正典経路。`kilo-safe-remove` はプロジェクト root 外を拒否するため不採用）。展開ディレクトリは不存在（展開失敗のため）。
- **pydia3 第一候補の補足指示**: 実施不要として扱う（DIA 解決済・ユーザー指示 2026-12-17）。
- **今後の PDB 工具**: 必要になった時点のエージェント判断で選定する（ユーザー指示 2026-12-17）。

### Step 3 補足6: PDB 工具選定最終記録（pydia3 導入＋マッピング工具は DIA・効率規則 2026-12-17）

- **選定（ユーザー推奨: pydia3 第一候補）**: 条件検証 = CPython **3.13** あり（py launcher。既定 `python` は 3.10.8 で要件 3.12-3.15 外）＋ DIA runtime 充足（`pydia3.DataSource(pdb_path)` が**構築時に session open**・load_data_from_pdb 不要＝「Session already opened」で確認）→ **導入**: `py -3.13 -m pip install pydia3` → **pydia3 0.2.1**（入手元 PyPI・home github.com/Michael-K-Stein/pydia・Windows x64・compiled .pyd）。
- **マッピング工具の選定（効率規則・ユーザー指示 2026-12-17）**: pydia3 は **RVA-targeted lookup を持たない**（DataSource メソッド = get_functions/get_enums/get_struct/get_typedefs の列挙系）→ RVA→関数名には**全関数列挙**（COM .pyd・数十万関数・分〜 tens 分）が必要。一方 **DIA SDK cl ダンパ**（docs/ai/tmp/step2_pdb_dia.cpp・BuildTools cl・install 不要）は `IDiaSession::findSymbolByRVA` の targeted 解決で秒・**既に 2 回実施済**（E13 24 RVA／E13b 244 RVA）→ **マッピング工具＝DIA cl ダンパ（既存）を継続**。pydia3 は今後の Python 側シンボル／型解析用に保持（構築形は DataSource(path)）。
- **効率の悪い方法しかない場合の記録（規則 2）**: 対象 = 「E13 writer RVA の関数名マッピングを pydia3 で実施」→ 非効率理由 = targeted API 不在のため全量列挙が必須（再実行コスト大）。代替 = DIA cl ダンパ（targeted・実施済結果を再利用）をマッピング工具として採用。llvm-pdbutil = 導入中止済（ユーザー指示 2026-12-17・二重導入回避）＋展開 block（xz filter 不在）のため不採用。
- **E13 writer マッピング結果（完了・DIA）**: E13 主力 14 rip → guest 4 件（sub_001037D8／0010CA08／0010CD18／001166B0）。E13b 完走 244 rip → **guest 215／runtime helper 22／unattributed 7**（0xC46Exxxx garbage）。
- **網羅不足の再 run 要否（切り分け完了）**: 再 run **要**（E13 の dump 途中切断は runtime 側・工具では解消しない）→ **E13b 実行・完了済**（target 2500・wall 431s・writer 行 244 = distinct 244・最終行切断なし）。この項目はクローズ。

### Step 3 補足7: E13b top writer family＋per-player jump 反応パラメータ block 発見（2026-12-17・自律継続）

- **top writer family（E13b dump を count 降順・DIA マッピングjoin）**:
  1. `Ps2FastWrite32`（rip 0x5289FD・count 10,448,834）／2. `Ps2FastWrite128`（0x528FA1・8,493,281）／3. `Ps2FastWrite64`（0x528C18・4,467,609）＝ **host runtime の fast store helper**（guest 書込の実 store が runtime helper 経路を通る）。
  4. `ps2_stubs::__ieee754_rem_pio2f`（0x31E02EF/0x31E0282・各 1,423,746）＝ guest stub（float 除算残差系・推測）。
  5. `sub_0026C4A0`（0x277B490/34D/208/05F・各 800,343）／6. `sub_00262750`（0x26958D5/783/652/503・各 256,681）／7. `sub_00260FE0`（0x266F47F/2BF・256,681）＝ **guest 関数**（semantics 静的解析は Steps 3-4 次対象・未着手）。
- **per-player jump 反応パラメータ block（広域スキャン 0x01E70000-0x01E80000 で発見・`step2_J_wide.py`）**:
  - **P1 block @ 0x01E76A18-A54**（J1・P1 jump で transient）／**P2 block @ 0x01E76EA8-EFC**（J2・P2 jump で transient）。stride-8 pair（int 係数＋float dip）。
  - **float dip 係数**: jump window 中減少→着地で baseline 復帰（screen-space 垂直位置候補・**推測**）。P1: A1C/A24/A34/A3C/A4C/A54（726→506.3 等）／P2: EAC/EB4/EC4/ECC/EDC/EE4/EF4/EFC（651.8→495.3 等）。int 係数（A18/A20/…／EA8/EB0/…）も jump 中変動（意味未確定）。
  - **per-player isolation 確認**: J1 で P1 block transient ∧ P2 block static／J2 で逆（both=0・J1-only 14・J2-only 22）。
  - **x 構造体（0x01E76A78-B0／0x01E76F08-F40・walk ramp）とは別 block**（jump で static・本 block は jump で transient）→ per-player 状態は x block と jump 反応 block に分割（推測）。
  - **旧結論の更新**: 「per-player y 未特定」は **dip 形状の見落とし**（hump filter のみ使用・neighborhood 範囲が狭かった）が原因 → 本 block が per-player y 候補。field 級同定（which dip = y）は capture の sprite 位置との cross-reference が次手順（推測明記のまま）。
- **工具注記**: step2_E13b_top.py の name join は throwaway 脚本のバグで "?" 表示のまま（names は Select-String で確認済・意味結論に影響なし）。

### Step 3 補足8: per-player y block field 級同定試行（既存データのみ・2026-12-17・未決）

- **タイミング相関は確認**: J1 montage（1x・`scratch/runs/step2_J_spot/J1_P1_montage1x.png`）で airborne 8215-8240／apex 8225-8230／landing 8245・8255 に接地復帰。dip float field の apex（最小値）= 8230・復帰 = 8255 → **sprite 垂直位置とタイミング一致**。
- **field 級 y 同定は既存データでundecidable**（根拠）:
  (a) dip 振幅（P1: 121.7-336.4・J2: 29.5-156.5）が sprite 上昇推定（~50-90px・montage 読み）と不一致 → screen-space px ではない。
  (b) per-player baseline 差（P1 726 系／P2 651.8 系）→ 共有 screen y 軸の同一 anchor でない。
  (c) 同一 block 内 dip field で振幅が field ごとに異なる（pose／segment 依存）→ 単一 y への縮約不能（shape のみでは）。
  (d) カラーマスク分割は既存 capture で HUD／背景汚染により失敗（mask top が全 frame で crop 上端）。
- **J1-only 14／J2-only 22 の非対称（P2 block 広い）**: 理由**未確認**。仮説: per-player record layout の segment 数差（P2 block 8 dip pair／P1 6）。確定には entity 構造 walk 要（未着手）。
- **最小限の追加 probe 設計（記録済・実行は次継続）**:
  - **Probe A（推奨・既存データ）**: baseline capture（f8190）の hip patch（purple/blue pants 領域）を template として per-frame NCC 探索（±150px）→ hip px 時系列 → dip field との**比例関係**（振幅比の一致）で y field 同定（絶対値でなく比例で）。
  - **Probe B（fallback・heavy）**: runtime 診断で entity y を出力する diagnostic run（コード変更・gate 注意）。
- **guest writer 3 関数の静的解析結果**:
  - **sub_00260FE0 = float4 コピー関数**（part_012:34277-）: `lwc1 $f0, off($a0)` → `swc1 $f0, off($a2)`（off 0/4/8/0xC）→ 16B float 構造体を src→dst copy。**推測**: per-object position/velocity 構造体コピー。writer rip = swc1 サイト。
  - **sub_00262750 = 多 case ゲームロジック関数**（part_012:41287-）: stack frame 0x170・entry case ≥15・register 経由 pointer 書込（sq/sw/sd）。同一 count 4 rip = **1 call あたり 4 store site**。
  - **sub_0026C4A0 = 大関数**（len 0x20E4・part_012:88031-）: 同一 count 4 rip = 1 call あたり 4 store site（unroll／逐次 store・**推測**）。
  - **0x1fef000 への書込内容**: 書込先は **caller 由来の register pointer**（絶対地址なし）→ 0x1fef000 落入りは caller の引数設定次第。**特定方法**: dump の caller 字段を DIA mapping（済・unattributed 含む）＋ caller 関数本体の静的読出で pointer 設定を追う。top 3 が host runtime helper（Ps2FastWrite32/128/64）のため **guest 側書き込み元特定には caller 情報が要る**（取得方法: trace caller 字段＋DIA＋静的 call-site 読出・新規工具 install 不要）。

### Step 3 補足9: camera/global 照合＋shared/flip family 再評価（2026-12-17・ユーザー補足指示・推測は推測と明記）

- **camera/global y 照合（J1/J2・`step2_J_camcmp.py`）**: cam 候補 0x00308B84 baseline 320・apex +51.5 @8225／0x00308B80 baseline 0。per-player dip field との比 (d-db)/(c-cb) は **frame ごとに非定数**（例 P1 A1C: -13.17/-5.29/-4.46/-3.96/-4.49/-5.31）→ **dip は camera y の線形変換ではない**（screen-space y として camera 変換の直関数を棄却）。apex タイミングは dip 8220-8230 vs cam 8225 → **位相同期（±1 サンプル）**。和・比の非定数＋per-field 振幅差（121-336）＋per-player isolation → **dip field = per-player 垂直動力学本体（world y 本体候補・推測）**、camera y = global camera transform（ground offset 320・apex +51.5）、影／投影派生係数は振幅差と isolation で棄却（推測）。**screen-space px y は未観測**（px anchor 不在 → Probe A（hip template NCC）が px 規模同定の次の手順）。
- **結論の根拠として camera 照合を明記**: per-player y 候補（dip field）の world y 本体解釈は **camera 照合（線形変換棄却＋位相同期）を根拠**とする。sprite 画面位置との相関のみでは camera 影響を分離できないため**単独では world y 確定の根拠にしない**（ユーザー補足指示遵守）。
- **shared/flip family 再評価（E12a P1 walk vs E12b P2 walk delta・全 22 address）**: **da = -db の完全非対称（等 magnitude）が全 address**（00308A60 ±320／AB0 ±640／AC0・B88 ±448.5／00A88354 ±32／01E51730 ±2／01E51908 ±32 等）→ **relative offset（x1-x2 符号差）が最近似的解釈**（P1 walk +Δ／P2 walk -Δ・等 magnitude）。midpoint／sum／camera x／shared accumulator は**同符号になるため棄却**。00AAECC8 は E12a/b とも static → flip family から除外（記録）。**[補足10 で superseded（2026-12-17）]**: relative offset 解釈と camera x 棄却は「camera delta が両 run で同符号」という前提に基づくが、E12a/E12b の mover 方向は mirror（P1 right／P2 left）であり mover 追従 camera は mirror になるべき＝前提誤り。また MS family の ±cap saturate は線形 relative offset（separation 増大 ~260 が見えるはず）を反証。詳細は補足10。
- **camera x・zoom・target・velocity・ステージ端 clamp の切り分け**: shared family に**同符号 delta の address なし** → camera x 候補は family 内に存在しない（camera x は mover 追従で同符号のはず）。zoom／target／velocity／clamp は既存データ（E12a/b・J1/J2）で**識別可能な signature 不在** → **不足証拠**: zoom 変動 run とステージ端 clamp イベント run。 **最小限の追加 probe 設計**: (i) ステージ端まで walk する単発 run（clamp 時 saturate する address を検出）、(ii) zoom 変動は入力方式未解のため保留（闇雲な全域探索はしない・ユーザー指示遵守）。**[superseded by 補足10（2026-12-17）]**: camera x 棄却は同符号前提の誤り（上項参照）。補足10 で A60 family = camera x 候補（idle sprite 画面 x 照合を根拠・clamp [0,640] 実測）。probe (i) の clamp 識別は補足10 で clamp 実測済（A60 saturate 640/0）に一部解決。

### Step 3 補足10: 横方向 camera 同定（主軸・2026-12-17・ユーザー訂正「横 camera 優先・縦は副次」・推測は推測と明記）

- **データ（既存のみ・新規 run なし）**: E12a/b dump 10 frame（8100-8700・`step2_E12x_series.py`）＋ capture 3 frame（8100/8350/8700・NCC template 追跡 `step2_E12x_cam.py`・ncc≥0.6 を usable とみなす）。E12a = P1 RIGHT walk（P2 idle）／E12b = P2 LEFT walk（P1 idle）。
- **camera x 変化の直接証拠（idle sprite 画面 x・ユーザー基準）**: E12a idle 側 P2 **dx=-112 @f8350**（ncc .64）／-164 @f8700（.53）。E12b idle 側 P1 **dx=+112 @f8350**（ncc .78）。**mirror 対称** → idle 側 world x 不変の前提で画面移動 = camera x 変化の直接証拠 ✓。
- **0x00308A60 family（A60/A78/A90・A98=A60+640・AB0=2×A60）= camera x 候補（world units・推測・idle sprite 照合を根拠）**: walk 期間中に定速 +90/60f の smooth follower（P1x block は irregular → player x の線形変換ではない）、run 間 mirror、**clamp 640（E12a）/0（E12b）= camera 座標の stage 端 clamp**。照合: **Δidle = -0.52×ΔA60 が f8350 で両 run ＋ E12a f8700（-164 vs 予測 -160）で成立** → screen px ≈ 0.5 × world（stage ~1280 world units ↔ screen 640）。式の形での切り分け: follower（smooth＋clamp）≠ midpoint（mover の半速・irregular になるはず）≠ separation（P1x irregularity の mirror）≠ walk accumulator（walk 終端＋clamp で停止）。
- **0x00308AC0/B88 = unclamped camera 変 variant（推測）**: A60 が clamp 後も移動継続（E12a 931→1021→1088.5／E12b 439→259→191.5）、clamp 前は A60 と定数 offset +322.25。
- **0x00308A88 = 定数 320（両 run・全 frame）→ camera x ではない**。0x00308B80 = walk 中 0。
- **MS family（0x00A88354/D04・0x01E51730/738・0x01E5181C/824・0x01E51908・0x01E3EA38）= capped signed offset（±2/±16/±32/±48 saturate）= camera lead/lag offset cap または deadzone offset 候補（推測）**: saturate は線形 relative offset を反証（separation 増大 ~260 なら線形に増加するはず）。0x00AAECC8 は両 run static → flip family 除外（補足9 記録維持）。
- **背景 scroll ≠ camera と 1:1**: bg_stairs/statue **∓200..208 @f8350**（ncc .95/.72）≈ idle 移動の 1.8-2 倍 → parallax >1 は物理的に不自然 → **stage 周期性による NCC aliasing 疑い**（parallax ~0.9 なら真の Δ ≈ ∓100 期待・stairs が 2 周期分 alias）。**3 frame では判定不可**; camera proxy は idle sprite を主、bg scroll は aliasing 注記付き副次証拠とする。
- **mover sprite 画面関係**: 未判定（E12a P1 +176 ncc .49 marginal・contact push の交絡疑い）。
- **E12b f8700 idle 側 non-asymmetry（-16 vs mirror 予測 +164）**: 未説明（contact push 仮説 vs NCC mislock）→ 判定不可 → probe (e)。
- **camera 追従条件**: deadzone delay なし（60f granularity・walk 開始 20f 後の 8220 で既に +18.75）／clamp ✓ [0,640]／midpoint 追従は式の形で棄却（推測）／zoom 未判定。**不足証拠＋最小限の追加 probe 設計**: (a) 両者同方向 walk（midpoint vs follower 切り分け）、(b) 非 clamp 区間での片側接近／離反（separation vs camera）、(c) 両者 stage 端到達（clamp 挙動）、(d) 密 capture（every 8f）＋非周期的 bg patch（parallax／aliasing 切り分け）、(e) push isolation（mover を idle 側に接近させて停止→f8700 型 asymmetry の contact push か camera か）。
- **縦方向は副次へ（ユーザー訂正）**: 0x00308B80/B84 は **camera y と決めつけない**。B84 = **方向非依存の global 量**（walk transient 0→278→98→94 が mirror run で同一＋J1/J2 jump hump が両 run で同一）→ camera y（jump hump＋walk bob）候補と global jump 連動／camera offset magnitude 候補が併存し未確定。B80 = walk 中 0・jump hump のみ → global jump 連動候補。**dip field との照合は横 camera 同定の後へ延期**（横 camera 候補 = A60 family は本補足で確定・dip 照合は残る副次作業）。
- **per-player x block（0x01E76A78-B0／F08-F40）= per-seat actor scratch**: 操作側 player のみ値保持（idle 側 = 0）→ 対称な world-position store ではない。world spawn 位置は本 block から読めない。P1x plateau 993／P2x plateau 199 = walk 終端停止位置（world units・推測）。
- **訂正記録**: 補足9 の「camera x 候補は family 内に存在しない」「relative offset 最近似」は **superseded**（同符号前提の誤り＋saturate による線形 relative offset 反証）。本ラウンドの訂正は **idle sprite 画面 x（capture）照合を根拠**とし、アドレスの反応形状単独では camera 確定の根拠にしない（ユーザー指示遵守）。

### 第6ラウンド: E16 UP=jump 確定・J1/J2 jump run y 分離（2026-12-17・推測は推測と明記）

- **jump ボタン確定**: E16 画面証拠（1x crop・`scratch/runs/step2_E16_spot/e16_p1_g1/g2.png`）: f8205/8210 接地→f8215 離陸 flash→f8220-8230 standing 領域不在（空中）→f8235/8240 空中→f8245 着地 pose→f8260 着地 flash→f8300 接地。**UP=jump**（takeoff ~8212／airborne 8215-8245／landing ~8260）。E14「UP 非 jump」は **superseded**（capture が airborne window を外れ＋0.5x montage 誤読）。E15 の 4 ボタン（R2/L1/L2/SELECT）は非 jump 維持。
- **J1/J2**: P1 単独 jump（J1・16:17:03-16:18:54）／P2 単独 jump（J2・16:21:50-16:23:32）。dump/capture 各 16 frame（8190-8270 step 5）。
- **0x01E76 系＋shared flip family は jump window 全 static** → **垂直移動に非反応**（E12 の walk ramp＝x/walk-phase 推測は維持）。0x01E5445C=80・0x01E55E2C=114.78 static。
- **global/camera y（J1・J2 両方で同 series hump）**: **0x00308B84**（320→371.49 apex 8225→320 放物線復帰・rise +51.5）＋**0x00308B80**（0→188.7→0・A6C の dip 188.7 と同 delta 連動）＋ dip 群 0x00308A6C（744→555.3→744）／0x00308AC4・0x00308B8C（984→889.65→984）。**per-player でない**（両 jump run で同 series）→ camera y／global y（推測）。
- **global jump-state flag（推測）**: 0x003170E4-17C／1EC-204／2BC-2D4／38C-3A4／40C-434／48C-4AC／504-524 の pair toggle（62000↔63000・61000↔62000・56000↔61000・45400↔55980・44300↔21999 等）＝両 run で同 toggle → global。0x01E618DC/0x01E619BC も両 run hump → 0x01E6 領域の global jump 連動状態（意味未確定）。
- **per-player y／velocity: 未特定**: float hump cross-diff（J1-only／J2-only）も整数 fixed-point hump cross-diff も per-player 候補を出さない（only 側は 0x0039Bxxx／0x003Exxx の per-frame scratch と pointer/spike noise が支配）。→ **per-player y は 0x01E76・shared family・0x00308 領域のいずれにも無い**（未解決・次の probe: 0x01E76 x 構造体隣接の低閾値スキャン、または record manager／既知 anchor 経由の構造体 walk）。
- **y/x/velocity 切り分け結果**: 0x01E76 系＝**x 系**（walk ramp・非垂直確定・操作側 player のみ live＝補足10）。shared family＝**camera x 候補（A60 family・補足10・idle sprite 照合を根拠）**＋capped offset（MS family・補足10）＋global flag（00317xxx）。**B84/B80 は camera y と決めつけない**（補足10: 方向非依存 global 量／jump 連動候補・縦は副次へ降格）。per-player y／velocity＝候補外（未解決）。

### Step 3 補足11: camera probe (a)/(e) 実施＋bg parallax＋caller 引数追跡（2026-12-17・推測は推測と明記）

- **Run（既存 runner・.104 直列）**: Pa（両者 RIGHT 8200-8500・exit 0・wall 124s・17:08:25-17:10:29 JST・dump 10＋capture 68 every 8f）／Pe（P1 RIGHT 8200-8600 into idle P2・exit 0・wall 102s・17:12:00-17:13:41・dump 9＋capture 53 every 8f）。script: `step2_Pa_run.ps1`／`step2_Pe_run.ps1`＋入力 `step2_Pa_p1/p2.txt`／`step2_Pe_p1/p2.txt`。解析: `step2_Pa_analyze.py`／`step2_Pe_analyze.py`（8f 連鎖 NCC・patch: P1/P2 torso＋bg_wallR＋bg_stairs＋bg_face）。
- **(a) 両者同方向（midpoint vs follower）**: **midpoint と P2-follower は Pe 対照で棄却**: Pa AC0 plateau 1179 = Pe AC0 plateau 1179、かつ P1x plateau ほぼ等（Pa 1085／Pe 1096）。midpoint なら Pa（P2 も 1147 へ walk）と Pe（P2 idle spawn）で plateau が異なるはず；P2-follower も同様。**camera = mover follower**；同時移動中（Pa）は P1-like transfer（plateau が P1 単独 run と一致・推測）；E12b（P2 単独 mover）で camera は P2 追従 → rule = 移動中 player 追従；**両者移動時の rule（P1 優先？）未確定 → probe (f) 非対称同時 walk（P1 早期停止／速度差）記録**。MS cap 32 は Pe/Pa とも separation 変化（274→62）に independent に saturate → cap は separation 比例でない。
- **(e) push isolation**: **contact push 確認**: Pe idle 側（P2）sprite が **camera plateau（f8428 以降・bg_wallR -186 で停止）after に cumulative +132 px（ncc 1.0）** = idle 側の world push（camera 停止済みのため screen 移動 = world 移動）→ **E12b f8700 idle 側 asymmetry（-16 vs mirror +164）は push として説明**（camera でなく mislock でもない）。push は P2x block に反映されない（=0）→ 補足10 の actor scratch 整合。contact window ~f8436-8524（walk 中）。
- **bg parallax／aliasing**: **stairs aliasing 仮説 withdraw**（密 track: Pe stairs≈wallR 0.99・Pa 0.93、2× ではない）。multi-layer parallax vs A60 Δ（Pa・stable ncc）: wallR≈1.0／stairs≈0.93／face≈0.64。Pe wallR は camera 停止後 marginal（ncc 0.47-0.99 dips）→ bg 結論は Pa のみ根拠。**E12a idle-vs-stairs 1.86 比は sprite plane k≈0.52 vs bg p≈0.93-1.0 の plane scale 差で説明**（aliasing でない）。
- **caller 引数追跡（sub_00262750／sub_0026C4A0・0x1fef000 書込）**: store 形状 = host `mov [rdi+rsi], reg` 系（bytes 字段から）= recompiled `WRITE**(ADD32(GPR,off))` → **dst = guest register base + offset（dynamic）**。chain: sub_00262750 ← **sub_00261470 内 JAL 14 site**（0x261544…0x262720・args: $a0=$s5 object（**count at [+0x38]**）・$a1=$s4 stride-8 array（$s0 が walk）・$a3=$s2・$a2=0）← **part_006 0x1CD034/0x1CD044 JAL 2 site = fcr31 dual call**（`[v0+0x78]==1.0` → $a0=1 mode-set（gp-0x7B38 書込後 early return）／else object pointer の update path）。trace `callers=` 字段 = host stack scan（351cf48/351dd10/35062f0/350621c = no symbol・2779ad0 = sub_0026C4A0 自身・318dcda = EeScheduler::checkpointDue）→ **guest caller は trace 字段から取れない**（静的識別で確定）。**不足**: part_006 entry の object pointer origins（未読）・runtime pointer 値と 0x1fef000 page 帰属・store site 4 件の host rip→guest pc mapping・store 時 value semantics。**閉じるには WRITE** dst guest address＋guest pc を logging する診断 run（Probe B 型）または part_006 entry の深い静的読出（timebox・未実施）**。**補足12: part_006 entry 読出済 → sub_001CD000 pass-through（$a0 object/$a1 array received）＋func_26DA60 $v0+0x78==1.0 mode call; callers = part_000 0x122FB0＋part_015 ×5; value semantics = field copy; 残 = per-caller origins・runtime pointer 値・rip→guest pc; 診断 run 設計記録済（env `PS2X_TRACE_STORE_ADDR` 既定 OFF・trace のみ・rollback env OFF/revert）・今回は実施しない**。
- **縦保留案（ユーザー指示 2026-12-17）**: 縦 camera は通常ジャンプで足りず**ハイジャンプ（下方向のあとジャンプ）probe が必要かもしれない**；必要性が出た場合のみの保留案として**今は実施しない**。**Probe A（hip template NCC・縦副次）は camera probe (a)/(e)/bg 完了後の次継続で queued**。

### Step 3 補足12: Probe A（縦副次）undecidable 確定＋camera probe (f) 判定＋caller chain 延伸（2026-12-17・推測は推測と明記）

- **Probe A（J1/J2 既存 capture のみ・`step2_ProbeA_analyze.py`）**: hip patch NCC（±150・baseline f8190）は**信頼外**: J2 は **jump 途中 sign flip +150→-150（mislock・ncc 0.52-0.66）**；J1 は **plateau +15 px（f8210-8250・ncc 0.62-0.69）で dip U 形状（apex 8235-8245）と不一致** → **field 級同定は既存 capture で undecidable**（scale/offset 比例関係成立せず）。dip U 形状自体は clean（P1 A1C/A24/A34/A3C/A4C/A54・P2 EAC/EB4/EC4/ECC/EDC/EE4/EF4/EFC）。**velocity field 未特定**（block 内に d(dip)/dt 形状の一致なし・int field は step 変化型）。**J1-only 14／J2-only 22 非対称 = block capacity 差**: P1 block 0x01E76A18-A54 = 15 slot（観測 float 12＋int 2）vs P2 block 0x01E76EA8-EFC = 21 slot（観測 float 16＋int 6）→ 行動非対称ではない。**不足証拠**: 信頼できる px 規模 vertical anchor（非周期 sprite part／every 2f 密 capture／shadow 分離）または Probe B（runtime y 出力）。**ハイジャンプ probe: 必要性具体化せず → 設計記録もしない（実施は保留のまま・ユーザー指示）**。
- **camera probe (f)（Pf run・exit 0・wall 99s・17:18:50-17:20:29 JST・dump 9＋capture 56・P1 RIGHT 8200-8350 早期停止 × P2 RIGHT 8200-8600・`step2_Pf_analyze.py`）**: 判定 = **P1-dominant weighted two-player target**: AC0 ≈ P1x + ~100 + 小さい P2x 寄与（w ≈ 0.06-0.12・非定数 → spring/lag・推測）；**clamp threshold AC0 ~1010-1045（stage 右端）**が run 間整合（Pf 8350@1043／Pe 8450@1006／E12a 8460@1021／Pa 8380@~1006）。**Pf bg freeze（f8336）= clamp onset であり P1 優先ではない**: P1 停止（8350）後も AC0 は P2 walk 伴い 1043→1076.5 継続 → **pure P1-follow も棄却**；midpoint（w=0.5）・pure P2-follow（w=1）も棄却。**clamp 飽和対照**: A60 plateau 640 = clamp 飽和（説明可能）だが **AC0 plateau 1179（Pa=Pe）= target convergence（飽和でない・AC0 unclamped）** → plateau 一致は mover/P1 等価 transfer の実質証拠。P2_torso tracking は marginal（mislock・ncc 0.67-0.97）→ Pf の sprite 側証拠は弱・結論は rdram ベース。**残**: weight/lag の正確な形（不足: 密 rdram または runtime 出力）。
- **caller chain 延伸（静的・timebox）**: 外枠 = **sub_001CD000**（part_006 125282-）: **pass-through chain** — update path は received $a0（object）／$a1（array）を sub_00261470 へそのまま渡す；**func_26DA60 戻り値 $v0 + 0x78 float == 1.0 → mode call（$a0=1・gp-0x7B38 書込後 early return）**（fcr31 branch）。sub_001CD000 callers = **part_000 0x122FB0（init 領域）＋ part_015 ×5（0x2A4864/2A4BF4/2A9EDC/2AC694/2BDD4C）**。**value semantics = field copy**（[rbx+0x20/0x50] → [rdi+rsi]・計算ではない）。**不足**: per-caller $a0/$a1 origins（timebox・未読）・runtime pointer 値と 0x1fef000 page 帰属・store site 4 件の host rip→guest pc。**診断 run 設計記録（今回は実施しない）**: 取得値 = per-store dst guest address＋guest pc＋source offset；env gate `PS2X_TRACE_STORE_ADDR` 既定 OFF；決定論 = trace のみ・state 変更なし；切り戻し = env OFF／code revert。静的 chain は現行 mapping 深度に充足 → 診断 run は instance 級 identification が要る場合の option。

### Step 3 補足13: camera velocity-driven 訂正＋Px anchor 3 経路失敗＋timer 特定＋Step 4 準備表（2026-12-17・推測は推測と明記）

- **Pd dense rdram（8f・19 dump・exit 0・wall 100s・17:32:10-17:33:50・Pe 入力）**: camera（a60/ac0）は walk 期間中 **定速 +12.0/8f（=1.5/frame）で線形移動**、walk 終端／clamp で停止。一方 **p1 block（0x01E76A78）は step 状増分**（474 jump → +13/+0/+59/+12/+36/+13/+0/+59…）で camera と独立。→ **camera = velocity-driven 定速 scroll（mover がいる間 walk 速度で積分・全 mover 停止で停止・A60 は [0,640] clamp＝stage 端）**。p1 block ≠ camera 参照（offset 非定数 83-145・stepped）→ p1 block は world x でなく量子化/anim 駆動量（候補・未確定）。
- **superseded（補足12）**: 「P1-dominant weighted two-player target w≈0.06-0.12」は **stepped block に対する position fit の artifact** として superseded（velocity 観測でモデルクラス訂正）。Pf の bg freeze = clamp onset（A60=640）で整合；Pf の AC0 継続上昇（P1 停止後 P2 walk）= **active mover 追従**で整合。**midpoint vs single-mover vs weighted は rate レベルで同速 mover なら区別不可**（定速 rate が同一）→ **position 参照（mover か midpoint か）は既存データで未確定**（不足: position-level anchor＝runtime 出力または stage 端 clamp 位置 vs player 位置の比較）。clamp 閾値「AC0 ~1010-1045」も superseded（clamp は A60=640 一定・AC0 at clamp は run 間変動 991-1114）。**Pf sprite 側証拠が弱い点は結論の限定として維持**。
- **Px-scale vertical anchor probe（Pv・J1 入力再利用・capture every 2f・41 frame・exit 0・wall 100s）3 経路とも失敗**: (1) **skin-head centroid**: jump 中 mask count 崩落（5524→1213・pose 変化）＋centroid が airborne crouch で baseline 下 +93px（pose confound）→ rise 系列が centroid 変位で jump height でない；(2) **shadow 分離**: shadow_y が jump 中 366（ground 394 より上）＝body dark 誤lock＋f8220-8234 n=0；(3) **dark silhouette bbox bottom**: threshold v<80 で window の 63% が dark（statue/背景重叠）→ bottom 常に window 端。**dip fit max_resid 18-180（dip 振幅 ~220 に対し）→ 比例関係不成立** → **field 級同定は capture segmentation では undecidable 確定（3 経路の証拠記録済）**。
- **Probe B = env-only で実施可能と確認**（コード変更不要）: `PS2X_RDRAM_WRITE_TRACE`（gate・既定 OFF）＋ `PS2X_RDRAM_WRITE_TRACE_RANGE`（range・default 0x8d2000-0x91c000）が runtime に実在（ps2_rdram_write_trace.cpp:298,306）→ **Pb run**（J1 入力＋range 0x1e76a00-0x1e76b00・trace のみ・state 変更なし・env gate 既定 OFF・rollback=env OFF）で y block の write site（rip+caller+bytes）を取得 → DIA map → recompiled 関数の store offset と照合して **write-site→guest 命令→field semantics** を決着させる経路を設計・実施中（検証範囲内＝env-only・trace-only）。
- **timer 特定（既存データ）**: **0x0030B2BC = round countdown**（int・E12a 10 dump で 49→39 monotonic ~1/s・画面 49→45（250f）と整合）→ **確定**。他候補（0x01E53758 等）は countdown でなく state flag（-1 に reset）。
- **caller per-caller origins（timebox 静的読出）**: part_015 0x2A4864 = **state machine setter**（[$s1+8] に state 2/3/5 書込＋[$s1+0xC]=0・args pass-through）；part_015 0x2A9EDC = **mode call**（$a0=1・helper 27EE10/27ED90 の後）；part_000 0x122FB0 = **[$s0+0x58] bit0 gated update call**（args pass-through）。→ mode/update＋gate flag は解決；**object pointer origins = entry pass-through（per-site 未解決）** → instance 級同定には runtime 値必要だが現行 mapping 深度には不要 → **診断 trace run（poke 含む値の直接変更）は実施せず設計記録のまま**（理由: instance identification は semantic 表に不要・診断 poke は保留案）。

## 補足 14b — Ph dense rdram run（2026-12-17・health probe・stable drop 識別）

- **Ph run**（step2_B 入力踏襲・S3 形・exit 0・wall 95s・dump 23（7080-7260 step 8）＋capture 5（7100/7160/7200/7240/7300））。**hit landing window = 7104-7168**（per-pair int spike 3369+ vs baseline ~300-470）。**capture: fill 短縮視覚確認**（health_p1 f7100 x80-120 = fill 色 → f7160 x80 = empty 色 (65,65,50)）= health 減少の独立証拠。
- **stable drop 抽出＋識別**（`step2_Ph_stable.py` 7104→7168／`step2_health_disc3.py` Run A/B 7100→7200）:
  - **0x00AAED58: Run B（P1 hit）192→186（-6）stable drop・Run A（P2 hit）不変（192→192）** → **P1 health 数値候補**（P1 固有・hit 連動・stable）。Ph window（7104-7168）では -10（window 依存の damage 蓄積・scale 未確認）。
  - 0x00AAF1D8: Run A 定数 533.5 vs B 86.5→33.9 = 値が無関係 → effect/pose scalar・health 棄却。0x00AAED6C: 両 run 16→0 = 共通 effect・棄却。
  - **Run A は [0x00AA0000,0x00AC0000] に stable drop 無し** → P2 health counter は同 region に無い・**P2 側 address 未特定**（P1 候補の mirror/base 相対探索が次ステップ）。
  - 0x00308A60 family・0x00308AB0 は方向依存 accumulator（§2）として health 棄却（再確認）。
- **fill 比相関未実施**（fill 開始 x 測定 vs 186/192=96.9%）・数値 192 の scale（full=192?）未確認・次ステップ。
- caller semantics: sub_0013AB40/AD40 = 事前計算 int→float copy（base×2 quad・stride-8 dip ではない）。stride-8 dip writer site は Pb trace 範囲に無い（base-register-only store）→ **per-player y field 級は未解決のまま**（host rip↔guest pc mapping・base runtime 値・stride-8 writer site 不足）。
- **Pb run（env-only・コード変更なし・検証範囲内と判断し自律実施・exit 0・wall 102s・17:34:45-17:36:28・range 0x1e76a00-0x1e76b00・pages=1・trace のみ・state 変更なし）**: y block の write site = **sub_0013AB40（4 store/frame family・host rip 0x749540/749880/749b94/749ed5・count 17084×4）**＋**sub_0013AD40（8-bit store・0x74e553/74e667・count 2072×2）**＋**sub_0013B180（init 書込・count 1×2・frame 4818-4819）**＋**sub_0013A9E0（count 6）**＋**sub_00200220（count 8）**＋runtime **Ps2FastWrite16/32**（helper 経由）＋garbage 0xc46ecxxx（unmarked・除外）→ **y block の rip→guest pc closure 達成（write-site family 特定）**。**field 級 offset 一致（どの store がどの dip field か）は sub_0013AB40 本体の store offset と y block offset の照合で next step**（field 級同定は候補のまま）。

## 補足 14c — fill 比相関・P2 health 候補・field 級 y 静的拡大（2026-12-17・補足14b の未解決項を supersede）

- **fill 比相関（Ph/A/B captures・`step2_fill_corr.py`・色校正: fill=赤優位 r≥g+30∧r≥b+30／empty=(65,65,50)±30）**:
  - **scale 1:1 確定**: f7100（full）y=50 行 RLE = **health_p1 F x79..270 = 厳密 192px／health_p2 F x369..560 = 厳密 192px** → **full health = 192 = 192px（1px=1 unit）**。interior 行（47-57）は flame texture bleed ~+8px（width = value+8）。
  - **bar は rdram 値を追従**: P1（Ph）interior width 200（192）→189（181 @7160）→195（186 @7200）→195-197（189 @7240-7300）= 値 ±1-2px texture noise。P2（Run A）195（192）→188（f7160・-7px）→194（f7240・regen）。
  - **depletion 方向**: P1 bar 左 edge 後退（x76→87・右 edge ~固定）／P2 bar 右 edge 後退（x561→554・左 edge 固定）= **mirror 対称**（interior 行 texture で ±2px jitter・正確 anchor は y=50 行要検証・minor）。
  - **recovery mechanic（新規発見）**: P1 health hit で 192→**181**（-11 @~7155）→ **+1/8f で再生→189 plateau（full-3）**（Ph f7160-7256: 181→182→…→189・plateau）。P2 も regen（Run A f7160 -7px→f7240 回復）。**両 player とも full-3（189）へ regen** = ゲーム mechanic（recoverable/chip health または stun-recovery gauge・bar も同期回復）→ **health は一方向減少でない**。
- **-10 vs -6 window 差: 解決（候補留保不要）**: Ph と Run B は**同一決定論曲線**（Ph f7200=186 = Run B f7200=186・入力同一）。差は pure に **window 端点＋regen**: Ph 7104→7168（192→182・hit 181＋regen +1）vs Run B 7100→7200（192→186・hit＋regen +5）。**実 hit damage = -11（192→181 @7160）**。14b の「window 依存 damage 蓄積」解釈は superseded（蓄積でなく regen）。
- **P2 health 候補 0x00AB0D78**（`step2_health_p2_scan.py`・bounded scan [0x00A80000,0x00AE0000]・filter: int 50-500・drop 3-20・Run A 降下 ∧ Run B 不変）: **唯一候補**（A:192→189・B:192 不変）。**P1 候補と同一 scale 192・P2 固有・hit 連動**（Run A captures f7160 P2 bar -7px＋f7240 regen = hit・recovery の独立証拠）。探索範囲根拠 = P1 候補 0x00AAED58 の同 region 近傍（0x00AAExxx UI/state 領域・±32KB 丸め・flip family 0x00AAECC8 を含む）→ **全域探索でない**。**damage 非対称（P1 -11 vs P2 -7/-3）**: Run A/B 入力は mirror 同一 SQUARE（7100-7130・移動方向のみ相違）→ damage 差は **hit 判定／position の gameplay 変数**（mapping 矛盾でない）・記録。P2 候補 = **中 confidence**（高頻度分解像には dense Run A trace 要・効率優先で新規 run 実施せず・secondary 問題）。
- **field 級 y 静的拡大（store offset 列挙・AB40/AD40/A9E0/00200220/B180）**:
  - **AB40**: $a1(GPR5)+24/28/32/36 float quad ＋ $a2(GPR6)+24/28/32/36 float quad（+0..4 由来 int→float・per-frame count 17084×4）。
  - **AD40**: $s3(GPR19)/$s4(GPR20)+24/28/32/36 float quad ＋ +16 int ＋ 16-bit +22 ＋ GPR5/6+0（count 2072×2）。
  - **A9E0**: $a0(GPR4)+8/12/16/20 float（2 group）＋ 16-bit +14/+1024（count 6・rare）。
  - **00200220**: GPR2+0/124/136/140/162 ＋ GPR6+4 ＋ GPR5+28/36（count 8・rare）。
  - **B180**: $a0/$a1+8/+10 16-bit（init）＋ FAST_WRITE32 static 0x30B2E0（timer 領域・y block でない）。
  - **dip float offset（P1 block A18 base）**: +4/+12/+28/+36/+52/+60（A1C/A24/A34/A3C/A4C/A54・** irregular**）。
  - **判定**: AB40/AD40 の regular quad（+24..36）は dip float と **+28/+36（A34/A3C）のみ重複**；dip の irregular offset（+4/+12/+52/+60）は **capture site の static immediate でカバーされず** → per-frame dip writer は **register-computed offset**（FastWrite helper rip 0x5286dd/0x5289fd count 5930/10360 高頻度 または sub_00261470 $a1/$s0 stride-8 array walker）→ **静的では決着不可**。
  - **field 級 y は静的拡大でも undecidable**。不足証拠（明記）: (a) **base register runtime 値**（$a1/$a2/$s3/$s4 がどの object/block を指すか）、(b) **FastWrite site の rip↔guest pc/C++ 行 mapping**、(c) **stride-8 dip writer の store offset**（register-computed・static immediate でない）。Runtime GPR logging 診断: **設計記録維持・実施せず**（ユーザー指示）。

## 補足 14d — world x scale anchor 試行＋jump flag／aura-seven 照合＋P2 health time 差（2026-12-17・既存データのみ・新規 run なし）

- **world x unit/scale anchor（試行・scale 候補は絞れない）**:
  - **Pd dense（P1x 0x01E76A78 vs A60 0x00308A60）**: dP1x/dA60 ratio **非定数**（0／35538／114688／16384／49152／17749… 8f 毎に激変）→ P1x block と camera accumulator の間に定数 scale 不在。
  - P1x block は walk 前 0（f8200-8208・actor 非live）→ walk 開始で populated（f8216+）= per-seat actor scratch（操作側のみ live・補足10 整合）。増分 shape は stepped/irregular（int 読取 +1139605504/+425984/+0/+1376256…；float 解釈 ~457-877 も非定速）→ **補足10/13「p1 block は world x でなく量子化/anim 駆動量」を再確認**。
  - walk 終端 plateau は run 間不同（Pe 1149829120／E12a 1148731392／Pf 1146667008 = run 依存 walk 終端・fixed stage 端でない）；A60 clamp（640）時 P1x は float 解釈 ~876-877（run 間近いが非同一・type/layout 曖昧）→ scale anchor 不十分。
  - **不足証拠（具体化）**: (a) **smooth world position 読出**（runtime entity x 出力）— P1x block は stepped/anim 駆動で camera と定数 scale 非定、(b) **P1x block のデータ型・field layout 明確化**（float vs int・which word = world x・現読取は mixed 構造: float-like 4 word＋int word）、(c) sprite 画面位置 vs P1x 相関（clean world x が先・sprite plane scale k≈0.52 は補足11 既知だが P1x が smooth world xでない）。→ **既存データで scale 候補は絞れない**。新規 run 実施せず（効率優先）。
- **jump state global flag（0x00317xxx 照合）**:
  - J1/J2 dumps（8190-8270・airborne 8225-8245）で 0x00317000-0x00318000 scan。**J1 候補 100／J2 候補 92／common 52／J1-only 48／J2-only 40**。
  - **00317000-00317058（stride-8・12 address）は J1/J2 両方 common**: base 99-110 → air -12（87-98）→ land +2（101-112）= jump 中に全体が shift する 12 連続 int array。
  - **ただし clean binary jump flag 不在**: toggle pattern は -12 shift＋復帰（+2 overshoot）で 0/1 state でなく、かつ **00317040-110 は walk/hit でも変化**（補足14 health 識別）→ multi-purpose（単一 jump flag でない）。
  - **jump state global flag = 候補のまま未確定**。不足証拠: (a) clean single-purpose binary flag address（0=ground/1=air）が 0x00317xxx 同定されず、(b) 00317000-058 array semantics（12 連続 int・jump 中 -12 shift）= pose/anim または jump physics array の可能性・entity 構造 walk 要、(c) runtime 確認。
- **aura／seven lamp semantics**: **既存データで undecidable**。不足証拠: (a) controlled lamp trigger run（lamp on/off を既知 rdram 状態変化で起こす）、(b) lamp 遷移中の dense rdram dump、(c) lamp 領域 address 候補。seven は binary（count semantics n/a・Step 4 表）だが trigger/制御 address 未知。E10 死兆星点灯確認済だが controlled trigger＋rdram 照合なし。
- **P2 health time 差（endpoint -3 vs bar -7px）**: **regen model で説明可能**。damage -7 @~7155 → bar -7px @f7160（damage 直後・regen 前 ✓）。regen +4（185→189）by 7200 → value endpoint -3 ✓。bar @f7240 = -1px ≈ cap ±2px texture noise。**P1 recovery model（cap full-3=189）と整合**。**ただし P2 recovery rate/cap 詳細は不確定**（P1: +1/8f cap 189／P2: +4 in 45f ≈ +1/11f・bar 7240 が ~191 示唆 → cap>189 または減速 regen の可能性）→ sparse Run A（rdram 7100/7200 のみ）で P2 recovery 詳細は不足。**dense Run A trace が P2 recovery rate/cap を決着させる** — ただし time 差自体は regen で説明済（dense trace 不要）。記録: time 差説明済；P2 recovery rate/cap = 不足証拠（dense Run A trace・新規 run 未実施・効率優先・secondary）。

## 補足 14e — jump flag 静的 walk＋P1x block FLOAT 明確化＋七星 lamp semantics／E10＋runtime 統合計測 run 設計（2026-12-17・静的・既存データのみ・新規 run／コード変更なし）

- **jump flag 候補 array 0x00317000-058 静的 entity/structure walk（Task 1）**:
  - **生成コードに絶対参照なし**（grep `317000/317008/…/0x3170` ヒットは register 即時数 `-0x3170` と code PC `0x1e76a0` の誤検出のみ・rdram データ地址参照ではない）→ **pointer アクセス領域・static absolute walk 不可**。writer/reader 関数は静的に特定できない。
  - **0x00317000-118 は multi-purpose 状態領域**: 00317000-058（stride-8・12 address）は jump 中 toggle（J1/J2 common・air -12/land +2）かつ 00317040-110 は walk/hit でも変化（補足14 health 識別）かつ 00317060-118 も jump 中変化（Task3 J1 候補）→ **single-purpose jump flag array でない**（jump/walk/hit 複数状態共有）。
  - 要素意味（pose/anim/jump physics）は静的に決定不能（value pattern: 12 連続 int・jump 中 -12 shift・複数仮説と整合）。**single-purpose binary flag: 静的に見つからず**。
  - 不足証拠（具体化）: (a) 領域が pointer アクセス → writer 特定には runtime write-trace（Pb 型 env-only・range 0x00317000）または entity 構造 walk（runtime pointer 値要）、(b) jump flag 切り分けは runtime 確認（jump 固有に toggle する address）、(c) 00317000-058 array semantics は entity walk 要。
- **P1x block 0x01E76A78-B0 field layout／型明確化（Task 2）**:
  - **型明確化: FLOAT 配列**（前ターンの int 読取 1.1B は**誤読** — 1139605504 int = 474.00 float の bit pattern）。block = [float w0-w3・int w4（pointer 19278xxx）・int w5（count=1）・float w6-w9・int w10（pointer）・int w11（count=1）・float w12-w13]。
  - **w0 = world x 位置候補（smooth 単調増 FLOAT）**: Pd walk w0 474→487→…→908（steady **+12/8f=1.5/frame**〔**検証訂正 14f**: 元「+60/8f=7.5/frame」は 40f 間隔増分（+60/40f・f8320→8360→8400）を 8f と誤読・walk 開始部 +13/+0/+59/… irregular = gait burst）→ **補足13「474 jump→+13/+0/+59」= w0 FLOAT（整合）**。
  - **補足10「P1x plateau 993／P2x plateau 199」= FLOAT w0（確定）**: E12a（P1 walk）P1x f8700 w0=**993.00**・E12b（P2 walk）P2x f8700 w0=**199.00**。**P1 idle（E12b）→ P1x block=0**（actor scratch・操作側のみ live・補足10 整合）。
  - **smooth world position は既存 dump で取得可能（w0 FLOAT）** — 前ターンの「smooth world position 不可／不足証拠」は**解消**（int 誤読が原因だった）。
  - walk 終端 plateau は run 依存（Pe 1096／E12a 993／Pf 867 = walk 距離依存・fixed stage 端でない）。w2/w6/w8/w12 も smooth 増（意味未明確: x/y/velocity/bone 候補）。w1/w3/w7/w9/w13 は plateau／oscillate（y 等他 field 候補）。
  - **ただし world x SCALE（w0→screen/stage unit）は既存データで未確定**: (a) w0 vs camera A60 定数比非定〔**検証訂正 14f**: 元「steady=0.2」は誤り — steady（pre-clamp f8320-8400）**dA60/dw0=1.0**（ΔA60=Δw0=+60/40f・camera が mover world x を 1:1 追従）・0.2 は過渡 burst 区間 f8272→8280（Δw0=59）の値・**post-clamp（A60=640 saturate）は dA60/dw0=0.52**・walk 初期 gait burst で 0.2-12 変動〕A60 は clamp [0,640]／transform 済み accumulator で raw world でなく、(b) w0 plateau=walk 終端（run 依存）で fixed stage 端座標でない、(c) A60 clamp（stage 右端）時 w0 は run により変動、(d) plane scale k≈0.52（補足11）は camera→screen 用で、w0（world）→screen は (w0 - cam_world)×k + offset 要・**cam_world 直接読出不能**（A60 は clamp/transform 済み）。**→ 補足14e の派生予測「k_w0=Δscreen/Δw0≈0.104」も誤り: 訂正 dA60/dw0=1.0 より Δidle/Δw0 = -0.52×1.0 = **-0.52（magnitude 0.52・pre-clamp steady）**・Task1 予測 0.104 は無効（検証訂正・ユーザー判断へ escalator）**。
  - 不足証拠（具体化）: (a) **cam_world**（unclamped camera world position・player/camera 運動分離）、(b) **fixed stage 端 world 座標**（stage 境界での w0）、(c) **w0 以外の field layout**（w2/w6/w8/w12 意味）、(d) w0→screen px mapping 同時検証（dense capture＋rdram は Pf/Pe 存在だが cam_world 分離要）。新規 run なし。
- **aura／seven lamp semantics＋E10（Task 3）**:
  - **E10 judgment（視覚・captures のみ・rdram dump なし）**: **七星 lamp = 7 段階カウンター**（7→6→…→0）・**被弾 1 回毎に 1 つ減灯**（rightmost→leftmost 順）・**hit から ~30-115f 遅 lag**・**全 7 消灯で死兆星点灯**（9120 ignition flash・9220/9320 steady lit star・"DEADLY FIST BLOW" cutin）。health は visual %（100→12）。
  - **Step 4 表「seven binary（count n/a）」訂正**: 七星 lamp は **7 段階カウンター**（各 lamp は binary on/off だが gauge は 7-hit counter）→ binary ではない。
  - **rdram address 同定不可**: E10 に rdram dump 無し（captures のみ）→ lamp 確認データから counter address 照合不能。Ph dense bounded scan（health UI 近傍 0x00AA0000-AE0000・small int drop-by-1 7160→7256＋exact 7→6 signature）= **候補 0** → lamp counter は health UI 近傍に無い（または Ph 1-hit／drop timing（hit+30-115f→~7185-7270・dump は 7256 まで）／lamp counter 位置で捕らえない）。
  - 不足証拠（具体化）: (a) **rdram dump 付き E10 型 run**（lamp drop 中の dense dump）、(b) **controlled trigger run**（N hits→N lamp drops・dense rdram で address 同定）、(c) lamp counter は visual-only（effect counter）可能性または未知 rdram 領域。controlled trigger run は不実施（ユーザー指示）。
- **runtime 統合計測 run 設計（Task 4・1 つに集約記録・実施せず・ユーザー判断待ち）**:
  - **1 run で取れるもの**（single instrumented run＋env gate＋rich scenario＋dense dump）: field 級 y（GPR logging）・world x smooth position（entity x＋cam_world 読出）・jump flag runtime 確認・camera clamp 位置照合（cam_world）・P2 health dense trace（dense rdram dump）・七星 lamp（scenario に multi-hit lamp trigger を含め＋lamp 領域 write trace）。
  - **別 run が要るもの**: write trace（`PS2X_RDRAM_WRITE_TRACE`）は range 限定 — y block（0x1e76a00）／jump flag（0x00317000）／lamp 領域は別 range → **range 拡張 env または trace run 分割**要（GPR/entity-x logging は write-trace と別系統）。
  - **項目別 env ゲート・既定 OFF・決定論影響・切り戻し・完了条件**:

    | 項目 | 手段 | env ゲート（既定 OFF） | 決定論影響 | 切り戻し | 完了条件 |
    |---|---|---|---|---|---|
    | field 級 y | AB40/AD40 store 時 GPR/base register logging | `PS2X_TRACE_GPR`（新設） | trace のみ・state 不変→決定論的 | env OFF／code revert | dip field offset→y block field mapping |
    | world x smooth position | entity world x（w0 source）＋cam_world 読出 | `PS2X_TRACE_ENTITY_X`（新設） | trace のみ | env OFF／revert | w0→screen scale 確定（cam_world 分離） |
    | jump flag | 0x00317000 range write trace | `PS2X_RDRAM_WRITE_TRACE`＋RANGE=0x317000 | trace のみ | env OFF | single-purpose jump flag address 特定 |
    | camera clamp | cam_world 読出（world x と同一） | `PS2X_TRACE_ENTITY_X` | trace のみ | env OFF | camera position 参照（mover/midpoint）確定 |
    | aura／seven lamp | controlled multi-hit trigger＋lamp 領域 write trace＋dense dump | `PS2X_RDRAM_WRITE_TRACE`＋RANGE=lamp 領域＋既存 dump | trace/dump のみ | env OFF | lamp counter address＋7 段階 semantics 確認 |
    | P2 health dense | Run A scenario の dense rdram dump（既存 dump 機構・計測 instrumentation 不要） | 既存 `PS2X_STATE_DUMP`／dump frames | dump のみ | n/a（コード変更なし） | P2 recovery rate/cap 確定 |

  - **scenario**: 単一 run で jump＋walk＋hit＋attack＋multi-hit（lamp trigger）を逐次 → 1 instrumented run で大半項目取得。**write trace range 分割が唯一の留意点**（y block／0x00317000／lamp 領域は別 range）。
  - **実施しない**（ユーザー判断待ち・コード変更もしない）。

## 補足 14f — w0 scale 検証誤り訂正＋P1x/P2x field 意味＋七星 lamp dump 棚卸し＋Step 4 構造候補（2026-12-17・静的／既存データのみ・新規 run／コード変更なし・step2_14f_fields.py）

- **Task 1: w0→screen scale 検証誤り訂正（検証誤り → ユーザー判断へ escalator）**:
  - **補足14e 検証誤り（訂正済）**: 元「w0 steady +60/8f=7.5/frame」「dA60/dw0 steady=0.2」は**誤読** — Pd dump f8320→8360→8400 は **40f 間隔**（8f でない）・Δw0=ΔA60=+60/40f → **steady dA60/dw0=1.0**（camera が mover world x を 1:1 追従）・w0 steady=+12/8f=1.5/frame。「0.2」は過渡 burst 区間 f8272→8280（Δw0=59）の値・**post-clamp（A60=640 saturate）は dA60/dw0=0.52**（ΔA60=31.25/Δw0=60）。walk 初期 gait burst で 0.2-12 変動。
  - **Task 1 予測 0.104 は無効**: k_w0=Δidle/Δw0 = (Δidle/ΔA60)×(dA60/dw0) = -0.52×1.0 = **-0.52（magnitude 0.52・pre-clamp steady）**・0.104 ではない。**訂正予測 k≈0.52 → ユーザー判断へ escalator**（Task 1 premise 0.104 無効。正しい照合対象: pre-clamp mover Δscreen/Δw0≈0（camera 追従で mover 画面中心固定）・post-clamp mover Δscreen/Δw0=plane scale k≈0.52・pre-clamp idle Δscreen/Δw0=-0.52）。
  - **直接測定の限界（sprite anchor 信頼性）**: 直接検証は sprite anchor 信頼性に限界: Probe A（hip NCC）信頼外（mislock・plateau 不一致）／Px anchor 3 経路失敗（pose confound・shadow mislock・bg 重叠）／**idle sprite NCC は単発 mirror 比較のみ機能（ncc .64-.78・時系列ではない）**／E12a 10 frame（sparse）／Pe capture 53f vs dump 9f 不一致＋push confound。→ **不足証拠扱い・確定扱わない**（ユーザー許容「anchor 信頼性不足なら確定扱わない」に従う）。直接検証希望時: dense idle/mover sprite 時系列（2-4f 毎）＋整合 dense rdram（w0/A60）＋非周期 bg＋push-free run 要（runtime run・保留）。
- **Task 2: P1x/P2x 残 field 意味切り分け（既存 dump・step2_14f_fields.py）**:
  - **ユーザー仮説確認**: w2/w6/w8/w12 = smooth 増（world-x 連動）／w1/w3/w7/w9 = plateau/oscillate（gait animation）＋w13 = 準定数（~798-799）。**定性仮説 supported**。
  - **w0 = world x（確定）**: Pd 474→908 smooth 単調増。E12a=993.00／E12b P2x=199.00／Pe=1096.00／Pf=867.00（walk 終端・run 依存）。
  - **w2/w6/w8/w12 = world-x 連動 x 座標（中 confidence）**: steady（Pd f8320-8440）で **w0 からの定数 offset: w2=w0+18／w6=w0+50／w8=w0+60／w12=w0+43**（Δ/Δw0=1.0）。ただし offset は global rigid でない（gait 遷移/walk 終端 frame で変動: Pe f8700 +18/+74/+84/+73・E12a +15/+85/+95/+78）→ **rigid body-part offset ではなく interpolated/predicted position（rollback lookahead）または gait 依存 hitbox/bone x（推測）**。world space（w0 追従・A60 camera ではない）は確認。
  - **w1/w3/w7/w9 = gait animation 値（中 confidence）**: walk cycle 同期 oscillate（w1 {752,787,907}／w3 {789,831,985}／w7 {781,801}／w9 {802,827}）。w13 準定数 {798,799}。
  - **w4/w10 = gait 同期切替 pointer（低-中 confidence）**: w4 {19278048,19278280}（Δ=232）／w10 {19278060,19278176}（Δ=116）が gait 同期で切替（animation frame/bone data 切替推測）。w5/w11 = 定数 1（substructure count）。
  - **P2x block layout は P1x と同一（確定）**: [float w0-w3・ptr w4・cnt w5・float w6-w9・ptr w10・cnt w11・float w12-w13]。E12b f8700 P2x: w0=199.0（補足10「199」確定）／w4=28281864／w5=1／w12=214.5（半整数 → 補間示唆）。
  - **block liveness**: P1x/P2x block は **actor walk/移動時のみ live**；idle（E12b P1）および**垂直 jump（J1/J2・P1x w0=0 全 frame・A60=320 一定）で zero** → **jump 状態相関は J1/J2 から不可（block 非 live）**。不足証拠: 水平＋垂直の forward jump（block live）run が jump 相関に要。J2 が P2 jump なら P2x 相関は未検証（P1x のみ抽出）。
  - **P2x w0 smoothness（Pf dense）**: 966.4→1128.4→1180.0→1148→1148→1147→1147→1151（上昇後 walk 終端 ~1150 plateau・sub-pixel 精度 966.4 等 → 補間済み world position）。A60 は f8350 で 640 clamp。
- **Task 3: 七星 lamp counter 既存 dump 棚卸し**:
  - **lamp drop window** = hit + 30-115f（E10 judgment）。window を跨ぐ既存 dump 棚卸し:
    - **Ph dense（7160-7240・~11 frame）**: 単一 hit の lamp drop window（hit ~7100-7130 → window ~7160-7245）を跨ぐ。**ただし Ph は単一 hit scenario**（health -11 ~5.7%）、E10 は 7-hit（lamps 7→0・health 100→12% 大 damage）— hit 種 differing 可能性。Ph bounded scan（health UI 近傍 0x00AA0000-AE0000・drop-by-1 7→20＋exact 7→6）= **候補 0**。
    - **Run A/B（step2_A/B_dump）**: dump 7100, 7200。7200 は window 内だが window 内 1 frame のみ（sparse・2-point 時系列で drop 検出不可）。
    - **E10**: 7-hit 確定（lamps 7→0）だが **rdram dump 無し（captures のみ）** → 照合不能。
    - **J1/J2**: jump scenario（hit なし・lamp drop 想定外）。
  - **結論: 既存 dump では証拠不足**。Ph は window 跨ぐ唯一の dense dump だが単一 hit＋bounded scan 候補 0；E10（最情報）は dump 無。lamp counter rdram 領域未特定（health UI 近傍に無い）＋データ型不明（int? bitmask?）＋Ph 単一 hit が lamp drop を起こすか未検証。
  - **必要 dump 条件（新規 run・保留）**: (a) **E10 型 7-hit scenario**（または controlled N-hit・N≥2 で signature 確認）、(b) **dense rdram dump 2-4f 毎** hit+0〜hit+130f カバー、(c) **複数 hit 数**（1/3/7 hits）で「N hits→N 減灯」signature 確認、(d) lamp 領域は事前同定不可 → dense dump＋controlled trigger の discovery run 後に確定 drop address 周辺を bounded scan。闇雲な全域探索禁止。
- **Task 4: Step 4 semantic state 構造候補設計（記録のみ・default化／方針変更なし）**:
  - **構造候補表**（per-player ×2＋global・型は struct pack 尺寸・rdram native とは別）:

    | field | addr（候補） | 型（pack） | size | confidence | 不足証拠 |
    |---|---|---|---|---|---|
    | P1 health | 0x00AAED58 | uint8（scale 1:1・max 192・regen 189・rdram int32） | 1B | **high（strong）** | — |
    | P2 health | 0x00AB0D78 | uint8 | 1B | 中 | dense trace（recovery rate/cap） |
    | P1 world_x | 0x01E76A78+0 | float32 | 4B | **high** | scale（cam_world 分離） |
    | P2 world_x | 0x01E76F08+0 | float32 | 4B | **high** | 同上 |
    | P1/P2 world_y | 未特定（y block field 級 undecidable・補足14c） | float32 | 4B×2 | **未特定** | GPR logging／entity walk |
    | P1/P2 velocity | 未特定 | float32 | 4B×2 | 未特定 | 同上 |
    | jump flag | 未特定（0x00317000-118 multi-purpose・補足14e） | bool | 1B×2 | 未特定 | write-trace 0x317000 |
    | seven lamp | 未特定（visual-only・Task3） | uint8（0-7） | 1B×2 | 未特定 | E10 型 dense dump run |
    | camera_x | 0x00308A60 | float32（accumulator clamp [0,640]） | 4B | 中（directed motion accumulator・推測） | clamp 位置 vs player 位置照合 |
    | round state | 未特定 | uint8 | 1B | 未特定 | — |
    | boost meter（S4/S5） | 未特定 | float32? | 4B | 保留（S4/S5 保留） | — |

  - **尺寸概算**: core 確定（health×2＋world_x×2＋camera_x）= 1+1+4+4+4 = **14B**。＋候補（world_y×2＋velocity×2＋jump×2＋lamp×2＋round＋boost）= 8+8+2+2+1+4 = 25B → **合計 ~39B（sub-KB）**。P1x/P2x full block（56B×2=112B）＋animation/effect substructure（w4/w10 pointer 先）を含めば **KB 級**（~0.1-1KB+）。**core semantic state は sub-KB・full entity 抽出で KB 級到達可**。
  - **未特定 field の漏れ検出／安全網への影響**: world_y/velocity/jump_flag/seven_lamp 未特定 → **rollback state hash に含められない** → 当該 field の state divergence（desync）を hash で検出不能 → **安全網（決定論チェック）に hole**。per-player y/jump は gameplay 重要（jump-in 攻撃・y 基準 hitbox）→ **hash hole は rollback online 実質リスク**。軽減: 当該 field を Step 4 動的安全認前に同定要（GPR logging／write-trace／E10 型 run = runtime run・保留）。**default化／方針変更は行わない（記録のみ・ユーザー判断待ち）**。

### Step 4 準備: semantic 項目同定状態表（2026-12-17・確定／候補・推測／未特定）

| semantic 項目 | 状態 | 根拠 | 不足証拠／次 probe |
|---|---|---|---|
| per-player world x | **型明確化: FLOAT 配列（補足14e・前ターン int 読取は誤読）／w0 = world x 候補（smooth 単調増・steady +12/8f=1.5/frame〔検証訂正14f: 元 +60/8f は 40f 増分誤読〕）／補足10「993/199」= FLOAT w0 確定** | Pd walk w0 474→908＋E12a P1x=993.00＋E12b P2x=199.00＋P1 idle（E12b）=0（actor scratch・操作側のみ live） | **smooth world position は既存 dump で取得可能（補足14d「不可」解消・int 誤読が原因）**；scale（w0→screen/stage）は未確定: dA60/dw0 steady=1.0 pre-clamp／0.52 post-clamp〔元 0.2 は検証誤り・14f 訂正〕・A60 clamp/transform 済み・cam_world 直接読出不能 → 不足証拠 = cam_world＋fixed stage 端座標＋scale 直接検証（sprite anchor 限界・14f）。**14f: field layout 部分明確化 — w2/w6/w8/w12 = world-x 連動 x（steady offset +18/+50/+60/+43・interpolated/predicted position または gait hitbox/bone x 推測）／w1/w3/w7/w9 = gait animation 値／w13 準定数／w4/w10 gait 同期切替 pointer／P2x layout は P1x 同一／block は walk 時のみ live（J1/J2 垂直 jump=zero → jump 相関は J1/J2 から不可）** |
| per-player world y | 候補・推測（dip U＝jump 連動・field 級未同定） | J1/J2 dip U＋Pv anchor 3 経路失敗＋Pb write-site family＋**静的拡大（補足14c: AB40/AD40 quad +24..36 は irregular dip +4/+12/+28/+36/+52/+60 と +28/+36 のみ重複）** | **field 級 undecidable（静的拡大でも・補足14c）**: per-frame dip writer は register-computed offset（FastWrite/walker）→ 不足 (a) base register runtime 値 (b) FastWrite rip↔guest pc mapping (c) stride-8 writer offset（runtime GPR 診断は設計記録維持・未実施） |
| camera x | 候補・推測（**directed motion accumulator**＝active mover 符号付き速度積分・clamp [0,640]・position 参照なし） | per-run rate single 1.5/f vs both 2.8/f≈2×＋Pf 停止後継続＋Run A/B mirror | midpoint/single 棄却済（補足14）; 残 = clamp 位置 vs player 位置の任意照合 |
| camera y／global jump 連動 | 候補（b84 方向非依存 global 量／b80 jump 連動） | E12a/b b84 同一＋J1/J2 hump | high-jump 必要性具体化時 probe（保留）／runtime |
| health | 領域確定（v7 health_p1/p2）／**P1 候補 0x00AAED58（strong・bar-tracked 1:1・scale 192 確定・hit -11・regen +1/8f→189 plateau）**／**P2 候補 0x00AB0D78（中・bounded-scan 唯一・同一 scale 192・P2 固有・hit 連動・bar -7px+regen）**／recovery mechanic＝ゲーム機能 | Ph dense run＋stable drop 識別＋fill 比相関（scale 1:1=192px・bar 追従）＋P2 bounded scan | damage 非対称（-11 vs -7）＝hit 判定 gameplay 変数；P2 time 差（bar -7px@7160 vs endpoint -3@7200）は regen model で説明済（補足14d）；P2 recovery rate/cap 詳細＝不足証拠（dense Run A trace・新規 run 未実施・secondary） |
| boost／gauge | 領域確定（boost_p1/p2 fill 視覚）／数値候補 | crop v7＋fill 観測 | S4/S5 仕様＝ユーザー判断保留 |
| aura／seven／round lamp | 領域確定（lamp 視覚）／**七星＝7 段階カウンター（補足14e E10 judgment: 被弾1回毎に減灯・rightmost→leftmost・hit+30-115f 遅 lag・全消灯で死兆星点灯・「binary」は訂正）**／rdram address 未特定 | crop v7＋E10 judgment（視覚・dump なし） | 不足証拠 = rdram dump 付き E10 型 run＋controlled trigger run（N hits→N 減灯）＋dense rdram。**14f Task3 棚卸し: Ph dense（7160-7240）は単一 hit window 跨ぐが単一 hit scenario＋bounded scan 候補 0／Run A/B は window 内 1 frame（sparse）／E10 dump 無／J1/J2 hit なし → 既存 dump で証拠不足。必要 dump 条件 = E10 型 7-hit＋dense 2-4f＋複数 hit 数（1/3/7）signature（新規 run・保留）** |
| timer | **確定（0x0030B2BC int countdown ~1/s）** | timer scan monotonic 49→39＋画面整合 | n/a |
| input flags | 確定（input reflection log＋scene trace） | scenario runs 全件 | n/a |
| jump state global flag | **候補・未確定（補足14e: 0x00317000-118 は jump/walk/hit 共有の multi-purpose 状態領域・生成コード絶対参照なし＝pointer アクセス→static walk 不可）** | J1/J2/E16＋静的 grep（絶対参照なし確認） | 不足証拠 = runtime write-trace（range 0x00317000）で writer 特定＋entity walk で array semantics＋jump flag 切り分け runtime 確認。**14f: P1x/P2x block は J1/J2 垂直 jump で zero → jump 状態相関は既存 J1/J2 dump から不可（block 非 live）・水平＋垂直 forward jump run 要** |
| push／contact | 確定（Pe idle 側 +132 px after camera plateau） | Pe | n/a |
| scene／battle state | 確定（scene enum 0x30bfc1） | scenario runs | n/a |
| stage 端 clamp | 確定（a60 saturate 640/0） | Pd/Pe/E12a/Pa | n/a |

### Step 3 補足14: field 級 y undecidable（store 形式/offset 不一致）＋camera = directed motion accumulator（midpoint 棄却）＋health 数値候補枯渇（2026-12-17・推測は推測と明記）

- **field 級 y（sub_0013AB40/AD40 静的読出）**: AB40 = **base ×2（GPR5/GPR6）あたり連続 4 float（+24/+28/+32/+36）**・値 = stack spill／事前計算 int の **int→float 変換 copy（FPU_CVT_S_W・READ32(GPR16+0/4) 由来）** → pose/param quad の copy 系統で **stride-8 dip pattern ではない**；AD40 = 同 quad ×2 base（GPR19/20）＋16-bit（+0xC/+0x16）＋int（+0x10）＋float @+0（READ32(GPR4+92/96/100)）；B180 = init（count 1）。**Pb trace の store は base-register-only 形（mov [r15],esi = ADD32(GPR,0)）** — AD40 末尾（GPR5/6+0）に存在するが AB40 の抽出 store に不在 → **host rip↔C++ 行 mapping 欠落**。**stride-8 dip pair（int+float）を書く store site は抽出範囲に無し → dip field は別 site（AB40/AD40 以外）または register-computed offset で書かれる可能性** → **field 級 y undecidable**：不足証拠 = (a) host rip↔guest pc/C++ 行 mapping、(b) base register の runtime 値、(c) stride-8 dip pattern の writer site。Next = runtime GPR/base logging 診断（runtime code change 系統: ソース管理下＋env gate 既定 OFF＋trace のみ＋rollback）の設計記録・今回は未実施（turn budget）または対象関数群拡大 offset 照合。
- **camera position 参照（既存データ先行）**: per-run directed rate: single mover 1.4-1.5/f（E12a/Pe/Pd）vs both movers 2.5-2.8/f（Pa/Pf pre）≈2× → **camera = directed motion accumulator（active mover の符号付き速度積分）**；**midpoint 棄却**（両者同速 walk なら midpoint rate = v ではなく 2v；Pf 停止後 rate 0.67/f ≠ midpoint 半減予測 0.52）；single mover 棄却（Pf 停止後継続＋倍化）；**clamp onset separation 変動（Pa 202／Pf 281）→ clamp は separation トリガーでない**；anim 由来代替は等速 walk では同値（moot）。A60/A80 family = accumulator（Run A 上昇／Run B 下降 mirror = mover 方向・pre-hit 320 両 run 同一）→ **先の「health 風 96→70」読みは accumulator の偶然一致と再解釈**（health 項参照）。
- **health 数値 semantics（S3 Run B＋Run A 識別）**: full-rdram diff 7100→7200: int drop 2308（noise 支配）；候補 = 0x002FC434（-10）・0x00317040-0x00317110 群（uniform -19/-11）・0x00317230/0x00317300/0x00317530・float 0x00AAF1D8（86.5→33.9）。**識別（Run A P2-hit vs Run B P1-hit）: Run B は候補全下降／Run A は上昇または不変 → 候補は direction-dependent position/accumulator 系統で per-player health でない**；0x003170D8/0x00317530 は両 run 下降だが drop 量不同（-7 vs -19／-168 vs -87）→ 等 damage でなく health でない。fill 幅測定は失敗（run 63/209=30% vs 期待 ~96%: 色 threshold 未校正）。→ **health 数値は既存データで読出不可（候補枯渇）**〔**superseded by 補足14b/14c**: Ph dense run が P1 候補 0x00AAED58・P2 候補 0x00AB0D78 発見・scale 1:1=192px 確定・recovery mechanic 発見・fill 色校正完了〕；元の不足証拠 = fill 色校正＋hit-landing 解像 dump pair（いずれも 14b/14c で取得）。**最小 probe: Ph run（S3 形 dense dump 7080-7260 step 8＋capture 7100/7160/7200/7240/7300・pid 9524・完了→補足14b/14c）**: dump pair 毎 full diff で health drop window＋address 特定；fill 校正は pixel 色サンプリング。（boost/S4/S5 は不変・保留。）

## 補足 14g — runtime 統合計測 run 実施試行（2026-12-17・y-watch 実装＋検証済／battle phase は stall で未取得・項目別結果）

**診断コード（ソース管理下・env 既定 OFF・observation only）**: `PS2X_TRACE_GPR` y-watch を `ps2xRuntime/include/ps2_runtime.h` の `ps2TraceGuestWrite`（inline store パフ hook）に実装。cached-bool gate（`getenv("PS2X_TRACE_GPR")!=nullptr`・**OFF 時 if-block skip＝ゼロコスト／既定挙動不変**・既存 `PS2X_WATCH_STACK_DIAG` と同型）・上限 32768 行。per-player actor block の tight 2 range を watch: **P1 [0x01E76A00,0x01E76AC0)／P2 [0x01E76E80,0x01E76F50)**（inter-player gap 除外・log 焦点化）。`(addr,value,size,op,pc,ra,sp)` → `[trace:gpr]` log。**目的** = register-computed store offset の runtime 解決（14c で static y-field undecidable の原因）— jump dip 値をどの guest address がどの pc/ra から受けるか。VEH-based `PS2X_RDRAM_WRITE_TRACE`（`ps2_rdram_write_trace.cpp`・page/rip/count 集約のみ・offset/値未記録）は**別系統**→ jump-flag write-trace（range 0x00317000）と競合しない。これは補足14c/14f で「設計記録維持・実施せず」としていた runtime GPR logging 診断の**実装**。差分 = ps2_runtime.h 単一ファイル・33 行追加（observation-only・実 write は caller が実行）。

**run 構成**: ninja dev exe（`PS2Recomp_unified_dev_noltcg_ninja`・y-watch 反映済・53.50MB@19:13）・2-seat loopback（`online_seat_launch`・StateLoadAt 4400・charselect sync・asset `asset_4400_vs2p_p2.bin`）・シナリオ P1 `4500:4540@START|5200:5350@RIGHT|6000:6020@UP|6500:6520@SQUARE|6700:6720@SQUARE|6900:6920@SQUARE`／P2 `4500:4540@START|6100:6120@UP`・`PS2X_TRACE_GPR=1`・Target 8000・dump 5200/5400。**Run 1** = write-trace ON（tag `sstate_intg_1`・rc=4×29）／**Run 2** = write-trace OFF（tag `sstate_intg_1r2`・rc=4 ゼロ・stall 原因切り分け用）。

**y-watch 検証（候補級・実 progress）**: store イベントcapture 成功 — Run 1 seat1 **458 行**（rc=4×29 rollback replay 込み）／Run 2 seat1 **197** + seat2 **197** = **394 行**（rc=4 ゼロ＝clean forward 実行・seat2=P2 視点で lockstep 一致）。**writer family runtime 確認＝14c 静的解析と一致**: sub_0013AB40（pc=0x13abd8/fc/0x13ac20/ac44・ra=0x13ab8c・最頻出 n=86-87）／sub_0013AD40（pc=0x13ae40/64/88/ac）／sub_0013A9E0（pc=0x13a9e8）／sub_0013B180（pc=0x13b1fc/08）＋ minor（0x131c68/0x135f4c/0x13ad94/e0c/e14/e1c）。**P2 block pre-battle 構造**: 0x1e76ea8-efc に [4 float][0][1][0][half-float] 繰り返し（stride 0x18）・4-float group = x-scale 値（679-985）・sub_0013AD40 が write。

**stall blocker（battle phase データ取得不能）**: 両 run とも **frame 5505／scene enum=2／inBattle=0 で決定論 stalled**（battle 未開始）。scene enum 進行 = 0（frame 0）→1（4627）→2（5505）・inBattle は全程 0。out.log（vsyncs 5120）は 19:35:16 以降進行停止（~6分 hard stall）→ 900s timeout exit 2（Run 1）／manual kill（Run 2・runner 0 remaining 確認）。**write-trace 起因でない**（Run 2 は write-trace OFF で同一 stall）・rc=4 ゼロ（Run 2）は rollback storm も排除。**inBattle=0 = battle 未開始** → walk/jump/attack 入力は battle 開始前にて無効化・battle phase 項目すべて未取得。**候補原因（14h 検証ミス確定で優先順位訂正・stall 切り分けは再 run 実施中）**: **(0) 最有力〔検証ミス確定〕: シナリオの battle entry preamble 欠落＋entry 前入力** — 実証済み entry 手順（task file 行163: `3000:3075@DOWN|4500:4540@START`・probe 実測 entry ~5505・B0=5600）から 14g シナリオは `3000:3075@DOWN` preamble を脱落＋RIGHT@5200 を **entry（~5505）前**に配置 → stall が entry frame 5505/inBattle=0 で発生と整合（Run A は同 preamble＋RIGHT@6500=entry 後で完走 exit 0・entry ~5505 実測）。**(a) ninja dev exe 挙動**（Run A は release_ltcg exe で完走・release-exe gate は dev exe 挙動差警告）— **14g シナリオが実証済みでなかったため未検証**（preamble 欠落と交絡・切り分け不能）、(b) シナリオ walk タイミング（5200 entry 前＝(0) に統合）、(c) 既存 GGPO pacing 脆弱性（stall-vulnerability-investigation・通常後段 frame 13000-15700・intermittent・今回は 5505 決定論的なので低端圧）。**→ (0) を直した再 run（14h・実証済み部品合成・y-watch 14g 実装そのまま）で切り分け中**: entry 到達（inBattle=1）なら (0) 確定・未到達なら (a)/(c) へ。**推測は推測と明記**: (0) の「preamble 欠落が原因」は scenario 逸脱が確定済みの因果仮説で、再 run 実測で確定する（未確定）。**〔14i 訂正・superseded〕** 14h（preamble 復元済）実測: **機能的 entry は依然未到達**（battle 機能的未達・全項目判定不能）かつ onset は同一 window（5505-5524 desync・actor store 停止 ~5600）→ (0)「preamble 欠落」は **scenario 逸脱として確定だが判別因子ではない**（preamble 復元で healthy entry は回復しない）→ **(a) ninja dev exe 挙動を最有力候補へ昇格**（成功／失敗を clean に分離する構成因子の唯一: battle 到達 run は全て release_ltcg exe・14g/14h のみ ninja dev exe で全滅・補足14i）、(c) GGPO desync は併発 manifest として残る（14h seat1 divergence 5524・converge せず）。**y-watch と ninja dev build flag（dev vs release LTCG）は交絡**（y-watch 無しの ninja dev run は既存に存在せず・既存データで分離不能）。

**項目別結果（14f 設計項目・確定／候補／判定不能・根拠分離）**:

| 項目 | 結果 | 証拠／不足証拠 |
|---|---|---|
| field 級 y GPR logging（y-watch 診断） | **確定（実装＋検証済）** | `[trace:gpr]` 458/394 行 capture・writer family（AB40/AD40/A9E0/B180）runtime 確認＝14c 静的と一致・observation-only／OFF ゼロ影响 |
| field 級 y dip 同定（which dip = y） | **判定不能（stall）** | battle phase 未到達（inBattle=0）→ dip 値 store 未取得。不足証拠 = battle 到達 run の y-watch データ（dip value + offset + pc/ra） |
| P2 health drop | **判定不能（stall）** | battle 未開始 → hit landing 無し。不足証拠 = inBattle=1 run の hit 後 dump（P2 候補 0x00AB0D78 時系列） |
| 七星 lamp | **判定不能（stall）** | hit 無し → lamp 減灯無し。不足証拠 = E10 型 7-hit＋dense 2-4f dump（14f Task3 条件・複数 hit 数 signature） |
| world x scale 検証 | **判定不能（stall）** | battle 内 walk 未実施 → clean world x（w0）時系列未取得。不足証拠 = battle 内 walk の w0 時系列＋sprite anchor 直接測定（Δscreen/Δw0） |
| camera clamp 照合 | **判定不能（stall）** | battle 内移動無し → w0/A60 clamp 跨ぎ未取得。不足証拠 = battle 内移動の w0+A60 時系列（clamp onset 照合） |
| cam_world（PS2X_TRACE_ENTITY_X） | **保留・不足証拠** | camera 構造体の world position field 住所未同定（RE 障壁・A60 は clamp/transform 済みで raw cam_world でない）→ 代替経路（sprite 直接測定＋w0/A60 照合）も stall で阻止 |
| jump-flag writer 特定 | **分割保留** | write-trace（range 0x00317000）は y-watch と別系統だが Run 1 で試行も stall・**理由明記の分割**: 低トラフィック dedicated run（battle 到達後・jump flag toggle window）で writer（rip）特定―y-watch とは別 run |

**決定論影響／切り戻し**: y-watch は observation-only（実 write は caller 実行）・env 既定 OFF（Run 2 が write-trace OFF でも stall = y-watch/write-trace 非起因を実証）→ **OFF 時既定挙動不変・決定論不変**（code review 検証: cached-bool gate＋追加のみ差分・OFF = if-block skip・既存 watch と同型で確立済 pattern）。empirical OFF run は budget/stall 因此見送り（code review で十分と判断）。**切り戻し** = env 未設定（`PS2X_TRACE_GPR` unset）＋コード revert（ps2_runtime.h 単一ファイル・33 行追加のみ・他ファイル無変更）。

**Next（stall 解消優先・battle phase データは stall 解消が前提）**: 候補経路 = (a) ninja dev exe の battle entry 検証（release_ltcg との比較・dev exe が battle 入らない可能性）、(b) シナリオ調整（walk を battle 準備後へ遅延・Run A タイミング 6500+ 整合）、(c) release_ltcg exe へ y-watch 反映 rebuild（heavy build 20-40 分・release-exe gate 準拠）。**本ターンは未実施（budget・stall 原因未確定のため route 選択はユーザー判断）**: どれで再 run するか＋release rebuild 要不要を判断待ち。**〔14i 更新〕** 14h は実施済（preamble 修正・機能的未達・ユーザー指示3 で停止）。次 route の判断材料＋推奨（**推奨 = (b) ninja dev exe × Run A 正確 minimal scenario**・理由・得るもの／失うもの・推奨が変わる条件は補足14i）を記録済・**実施はユーザー判断待ち**。

## 補足 14h — preamble 修正再 run（2026-12-17・run 完走したが battle 機能的未達・全項目判定不能・ユーザー指示3 で停止）

**再 run（14h・tag `sstate_14h_1`・preamble 修正・y-watch 14g 実装そのまま・新規コード変更なし・ninja dev exe）**: シナリオ P1 `3000:3075@DOWN|4500:4540@START|6500:6650@RIGHT|7100:7130@SQUARE|7300:7355@RIGHT|7370:7400@TRIANGLE+CIRCLE|7500:7555@RIGHT|7570:7600@TRIANGLE+CIRCLE|8200:8215@UP`／P2 `4500:4540@START`・dump 46・capture 22/seat・Target 8500。**結果 exit 0・wall_s=378・両 seat code=0・`[online] loop end frames=8500 inBattle=1`**（14g の hard stall（5505 凍結 inBattle=0）は解消・run 完走・5505 通過）。全 9 action 入力反映済（input reflection・DOWN/START/RIGHT/SQUARE/RIGHT/TRIANGLE+CIRCLE/RIGHT/TRIANGLE+CIRCLE/UP・mask 記録）。

**しかし battle 機能的未達（独立証拠の矛盾・visual 決定的）**:
- **visual**: captures f6000-f7585（実フレーム 405-502KB）は **title/attract 画面**（北斗の拳ロゴ＋「審判の双蒼星 拳豪列伝」＋copyright・**battle HUD/体力バー/キャラ戦闘 Pose 不在**）→ run は battle シーンに未到達（或いは title へ復帰）。f8180-8245（jump window）**blank（2-8KB）**・f7615 半 blank（21KB）・f8260 のみ実（385KB）。
- **ゲーム状態凍結**: P1 health 0x00AAED58=192／P2 health 0x00AB0D78=192／A60 camera 0x00308A60=320.00 **全フレーム 6500-7500 一定**（hit 7100 減少なし・walk 6500 camera 移動なし）→ 入力は注入済だが **ゲーム状態に未反映**（GGPO desync 凍結・推測）。
- **y-watch battle phase store ゼロ**: [trace:gpr] 全 154 行が **pre-battle 初始化**（log 行 54-237・RIGHT 6500=行1911 より前）に集中・P1 dip block 0x01E76A18-A54 無 store・battle phase（walk/hit/vanish/jump）store ゼロ → **y-watch jump dip 未取得**。
- **inBattle=1 フラグは visual と矛盾**: loop end inBattle=1 だが captures は title 画面（HUD なし）＋状態凍結 → フラグは unreliable（desync artifact・推測と明記）。

**結論: 全 battle-phase 項目判定不能**（y-watch jump dip／P2 health／七星 lamp／world x scale／camera clamp — battle シーン凍結・データなし）。**preamble 修正は 14g hard stall は解消した（run 完走・5505 通過）が、battle 機能的 entry は未達成**。

**根本原因（未確定・推測は推測と明記）**: run は title/凍結状態＋GGPO 深刻 lag（ping_ms 63982・local_behind）で停止。候補: (a) ninja dev exe の battle entry 挙動（Run A は release_ltcg exe で battle 到達・health drop 実測済・本 run は ninja dev で title 残留）、(b) GGPO desync/pacing 脆弱性（既存・本 run は freeze として顕在化・desync は entry 5505 開始＝最初の dump 6500 より前→dump I/O ではなし）、(c) シナリオ（vanish/jump 追加 action）。**preamble ではなし**（修正済・run 完走）。

**ユーザー指示3 どおり停止（entry 機能的未達）**: 再 run せず・release rebuild（heavy route）実施せず・判断材料として報告。**不足証拠 = 機能的 battle run**（battle シーン HUD capture＋health/camera 変動＋y-watch battle store＋jump window 実フレーム）。**次 route はユーザー判断待ち**: (a) ninja dev exe battle entry 検証（release_ltcg 比較）／(b) GGPO desync 調査／(c) シナリオ簡素化。zoom・S4/S5・.114・診断 poke・ハイジャンプ保留維持。Strata 停止しない。

**〔14i 追記・凍結 timeline と seat 乖離（既存ログ実測）〕**: 凍結 onset = **5505-5600**（actor block store 停止 ~5600・y-watch 154 行 = log 行 83-237・title 画面 6000 で確立・seat1 peer divergence **5524**（behind 7067・ping 117785→固定 63982・終端まで converge せず）／seat2 は初期健康（ping 46-59・behind 112→-5）だが **5524 に peer_frame rewind（5494→5475）**＋behind 負 drift（-1473@7000 等）→ 両 seat が session 健康について不一致 = desync 確認）。capture 時系列 = f5600 黒 → f6000-f7585 title（PRESS START＋copyright・HUD 無し）→ f7615「Presented by SEGA」→ f8180-8215 黒＋「199X」→ f8225-8245 黒 → f8260 爆発／cinematic frame → **entry 後に boot／attract 系統の画面が混在し battle timeline でない**（機構 undetermined: scene reset 行なし・crash 行なし・attract loop fallback か render pipeline 異常か＝推測）。**候補 (c)（vanish 7370／jump 8200 追加 action）は timeline で反証**（onset 5505-5600・title 確立 6000 の**後**に配置 → entry 未達の原因にはなり得ない）・**dump I/O も反証**（divergence 5524 は初回 dump 6500 より前）。対照 Run A: 同 5505-5512 garbage transient だが **5524 converge**（behind 0→-5・ping 12ms）→ divergence は 14h 固有。詳細: 補足14i。**〔14j 更新〕** 14h の失敗（機能的 entry 未達）は release exe 同一シナリオ比較（14j・battle 到達）で **dev exe 側に確定** — シナリオ／desync／session 構成側は免罪。y-watch vs build flag の交絡は残る（14j は y-watch 無し）。

## 補足 14i — battle到達 run と 14g/14h の構成差分・14h 凍結 timeline・onset 共通性・次 route 判断材料（2026-12-17・既存ログ／既存記録のみ・新規 run／release rebuild／コード変更なし）

**項目1 構成差分表（battle機能到達 run vs 14g/14h）**:

| run | exe | battle 機能的到達＋独立証拠 | シナリオ preamble | env 差 | target／dump／capture | 結果 |
|---|---|---|---|---|---|---|
| step2 base wrapper 系（A・B・C・C2・D・D2・E2-E12・E14-E16・CAL・J1/J2・Pa・Pb・Pd・Pe・Pf・Pv・Ph） | release_ltcg ツリー `PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe` **57,099,776B @2026-12-17 11:57:59**（sidecar manifest `165b34faaac7f011`・slug probe_stepdeep_build・vendor bf3d4ce・main b4f9789・flagcheck PASS・class release_ltcg・ltcg full・11:57:59 以降未変更＝LastWriteTime 検証）。launcher default ExePath（`online_seat_launch.ps1:40`）・-ExePath/-DevExe 無し・release-exe gate 通過 | **到達＋独立証拠**: Run A = HUD capture f6200（timer 77）＋P2 health drop＋camera 移動＋inBattle=1＋peer converge（ping 12ms @5524）／Ph = hit window 7104-7168＋fill 短縮 visual／E12a,b = walk ramp＋capture／E16 = airborne 8215-8245／J1/J2 = jump hump＋dump／CAL = 構え／コマンド visual／E10 = lamp／死兆星 visual／Pa・Pf・Pv・Pe・Pb・Pd = walk／camera／health visual＋dump | 実証済 `3000:3075@DOWN\|4500:4540@START`（step2_A_p1/p2 等） | CHARSELECT_SYNC／SCENE_TRACE／INPUT_LOG=1＋ObsChecksum・**TRACE_GPR/write-trace 無し** | target 7400-9000・dump 3-23・capture 3-68・frame_delay=2・GGPO port 25500/25501・charselect-sync 25502・StateLoadAt 4400 asset_4400_vs2p_p2.bin | exit 0（E13 のみ exit 2 kill @2895＝entry 前・E13b exit 0 target 2500＝entry 前・いずれも battle 到達 run でない） |
| 14g（sstate_intg_1／sstate_intg_1r2） | ninja dev `PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe` **56,099,840B @19:13:03**（**sidecar manifest 無し**・unified-buildonly profile）＋-DevExe | **未到達**: stall ~5505-5513・peer-stats  emission 無し・loop end 無し・out.log vsync 停止。Run1 = exit 2（900s timeout）／Run2 = manual kill（wall 358s） | **preamble 欠落**（START 4500＋RIGHT 5200 entry 前＋UP 6000＋SQUARE×3／P2 START＋UP 6100） | ＋TRACE_GPR=1（Run1 は write-trace ON・Run2 OFF） | target 8000・dump 5200/5400 のみ（各 32MB）・capture 未達（stall が 5600 前） | stall |
| 14h（sstate_14h_1） | 同 ninja dev exe＋-DevExe | **未到達（完走も機能凍結）**: 8500 frame exit 0・inBattle=1 フラグあるも title 画面＋health／camera 一定＋actor store 停止 ~5600 | **preamble 復元**＋追加 action（RIGHT 7300／T+C 7370／RIGHT 7500／T+C 7570／UP 8200） | ＋TRACE_GPR=1・write-trace OFF | target 8500・dump 46・capture 22・wall 378s | 完走も機能的未達 |

- **項目1 結論（独立証拠・inBattle フラグ used を evidence にしない）**: **ninja dev exe で battle 機能的到達した実績は既存記録に存在しない**。battle 機能的到達の全 run（Run A・Pa／Pf／Ph・E12 等を含む）は release_ltcg ツリー exe（57,099,776B @11:57:59）使用。ninja dev exe は 14g（2 run）／14h（1 run）の 3 run のみで使用し、全 3 run が機能的 entry 失敗。E13/E13b は entry 前 run（battle 証拠なし・いずれの方向にもならない）。
- 観察（因果ではない）: charselect-sync barrier = Run A 153ms vs 14h 18499ms（seat2 接続遅延・原因未調査）。

**項目2 14h 凍結 timeline（既存ログ実測・凍結 onset = 5505-5600）**:
- frame 0 enum=0（title／boot）→ 3000-3075 DOWN → 4400 state-load ok → 4500-4540 START → 4627 enum=1 → **5505 enum=2＋entry-gate MATCH（0x15adf9999b186a51＝Run A と同一）＋GGPO session established＋rc=4 ×28 burst＋peer-stats 初出（garbage: behind 536868／ping 2e9）**。
- 5513-5523: seat1 partial（behind 57→48・ping 805）／seat2 健康（behind 112→-5・ping 59）。**5524: seat1 divergence（behind 7067・ping 117785）＋seat2 peer_frame rewind（5494→5475）**。seat1 は 5525 から ping 固定 63982（behind 3837→865・終端まで converge せず）／seat2 は ping 46 だが behind 負 drift（-1473@7000 等）。対照 Run A: 5505-5512 garbage transient の後 **5524 converge**（behind 0→-5・ping 12ms）→ divergence は 14h 固有。
- ~5600: **actor block への store 最後**（y-watch 154 行・log 行 83-237）＋capture f5600 = 純黒。6000-7585 = title 画面（PRESS START＋copyright・HUD 無し）→ **game は 6000 で title に在る（battle ではない）**。6500-7500 dump = health 192/192・camera 320.00 一定（RIGHT 6500／SQUARE 7100 へ無反応）。7300-7600 追加 action は入力登録あるも状態反応なし。7615「Presented by SEGA」・8180-8215 黒＋「199X」・8225-8245 黒・8260 爆発／cinematic frame → **entry 後の render 時系列は boot／attract 系統の画面を含み battle timeline でない**（機構 undetermined: scene reset 行なし・crash 行なし・attract loop fallback か render pipeline 異常か＝推測）。8500 loop end frames=8500 inBattle=1（両 seat）。
- **候補 (c) 反証（timeline）**: vanish 7370／jump 8200（および RIGHT 7300／7500）は onset（5505-5600）および title 確立（6000）の**後**に配置 → **entry 未達の原因にはなり得ない**。onset 後の render 異常（7615-8260）を悪化させたかは**既存データで undecidable**（判別証拠なし）。**dump I/O も反証**: seat1 divergence 5524 は初回 dump 6500 より前。
- **凍結 onset = 5505-5600**（actor store 停止 ~5600・title 6000・seat1 divergence 5524）＝14g stall（5505-5513）および Run A session established と同一 window。

**項目3 14g／14h onset 共通性（stall 解消か manifest 変化か）**:
- 共通: onset window 同一（5505-5524）・scene 遷移＋entry-gate MATCH＋session established 同一（14g hash 0xbae771eae886a251＝scenario 差・Run A／14h は 0x15ad… 同一）・両方とも session 直後失敗。
- 相違: 14g = runner hard stall（進行停止・peer-stats emission 無し・timeout／kill）／14h = runner 完走（8500・exit 0）も session converge せず＋機能凍結。
- **結論: preamble 修正は desync 本体を解消せず、manifest（現れ方）を変えただけ**（hard stall → 完走 desync run）。onset は preamble で動かない（両方 5505-5524）→ **preamble は判別因子ではない**（14g 候補 (0) 降格・14g 節訂正参照）。成功／失敗を clean に分離する構成因子の唯一 = **exe／build**（release_ltcg vs ninja dev・dev vs release LTCG flag 差を含む＝推測）。y-watch と ninja dev flag は交絡（y-watch 無しの ninja dev run 既存なし・既存データで分離不能）。

**項目4 次 route 判断材料（実施せず・判断はユーザー待ち）**:
- **(a) release_ltcg exe × 14h 同一シナリオ**: rebuild **不要**（exe 既存・manifest flagcheck PASS・Run A は -DevExe 無しで gate 通過済）。判定可 = 14h シナリオが実証 exe で機能的 battle 到達するか（yes → シナリオ OK・ninja dev 嫌疑／no → 実証 exe でもシナリオ／GGPO 嫌疑）。判定不可 = y-watch battle store（exe は y-watch 以前・field 級 y／dip 取得不能）・y-watch vs ninja dev flag の分離（交絡）。cost = 単 run ~6-8 分（14h wall 378s・46 dump＋22 capture I/O・.104 直列）。合格証拠 = HUD capture（health bar／timer）＋health（0x00AAED58／0x00AB0D78）または camera（0x00308A60）dump 変動＋peer-stats converge（ping <~100ms・behind ~0-50）＋inBattle=1。
- **(b) ninja dev exe × Run A 正確 minimal scenario**（step2_A_p1/p2・dump 7・capture 7・target 8000・y-watch ON・-DevExe）: 判定可 = ninja dev exe が実証シナリオで機能的 battle 到達するか（yes → シナリオ追加／load 免罪＋**同一 run で y-watch battle store 取得**（field 級 y データ）・no → ninja dev exe 嫌疑確定）。判定不可 = 失敗時の y-watch vs build flag 分離（交絡）。cost = 単 run ~2-4 分（Run A 98s＋overhead・y-watch は 14g 軽負荷）。合格証拠 = (a) と同一＋y-watch battle-phase store 存在（jump window の P1／P2 block dip store）。
- **(c) GGPO desync 調査入口（5505 scene 遷移）**: 入口 = Run A（converge）／14h（diverge）／14g（stall）の session 直後 window 5505-5600 既存ログ比較（peer-stats 軌跡・rc=4=PREDICTION_THRESHOLD 処理・frame_delay pacing）→ ggpo_session.cpp session-start path（stall-vulnerability-investigation 先行事例は 13000-15700 intermittent＝別 window）。判定可 = desync が ninja dev build の session start で構造的か。cost = ログ解析無料・診断 run は open-ended（GGPO root cause = 継続調査）。判定基準 = (a) と同一。
- **推奨 = (b)**（推奨と明記）。理由: 単 run ~2-4 分で生きている 2 仮説（exe vs シナリオ）の最安の決定的切り分け、かつ**rebuild 無しで y-watch battle data を取れる唯一の route** — pass なら主線目標（field 級 y）を同一 run で前進、fail なら ninja dev exe 嫌疑確定で release rebuild 判断へ誘導。得るもの: 決定的切り分け＋y-watch データ可能性。失うもの／コスト: ~2-4 分 run・fail 時も y-watch vs flag 分離は交絡のまま。次点 (a): (b) pass 後に 14h 追加 action が原因かの確認、または (b) fail 後に 14h シナリオそのものでの exe 確認に使用。得るもの: 14h シナリオでの exe 確認。失うもの: y-watch データは**永遠に**取得不可・y-watch／flag 分離不能。fallback (c): (a)(b) 両方 fail（実証 exe での desync）なら GGPO root cause 調査へ。推奨が変わる条件: ユーザーが 14h シナリオ再現データを y-watch データより優先する場合 (a) が本命。**〔14j 更新〕** ユーザーは **(a) を選択**（推奨 (b) ではなく）。結果: release exe × 14h 同一シナリオ → **battle 到達**（14j）→ 分岐結論 = **dev exe 側**・シナリオ／desync 免罪。(b) と y-watch 入り release rebuild は依然ユーザー判断待ち。

## 補足 14j — route (a) 比較 run: release exe × 14h 同一シナリオ → battle 到達（2026-12-17・ユーザー判断・既存 release_ltcg exe・rebuild 無し）

**ユーザー判断**: 14i の推奨 (b) ではなく **(a)** を選択: 既存 release_ltcg exe で 14h と同一シナリオの比較 run。**run 前検証（記録）**: release exe 57,099,776B @2026-12-17 11:57:59・sha256 `4D5D5718…B186` = sidecar manifest `165b34faaac7f011`（slug probe_stepdeep_build・vendor bf3d4ce・main b4f9789）一致・flagcheck PASS（/GL /LTCG arch:AVX2 fp:fast）・gate **RELEASE_OK**（-DevExe 無し）・**y-watch 無し**（exe バイナリスキャン `[trace:gpr]`／`PS2X_TRACE_GPR` 両 absent・ninja dev exe は両 HITS の対照検証済・build 11:57:59 は y-watch commit 73247dc @19:52:37 より前）・runner プロセス free・asset（46,911,950B @12-16 4:57:38）と step2_14h_p1/p2 は 14h 以降未変更。

**run 構成（14h 同一＋差分 2 のみ）**: tag `sstate_14j_1`・シナリオ step2_14h_p1/p2（同一ファイル）・asset_4400_vs2p_p2.bin・StateLoadAt 4400・target 8500・dump 46（同一リスト）・capture 22（同一リスト）・frame_delay／ポート既定・CHARSELECT_SYNC／SCENE_TRACE／INPUT_LOG=1＋ObsChecksum。**差分**: (1) exe = release_ltcg（rebuild 無し）、(2) `PS2X_TRACE_GPR` 未設定（release exe に y-watch 無し・no-op のため unset・唯一の env 差）。dump/capture ディレクトリは tag 差のみ（14h 証拠保全）。

**run 結果（pid 17868・start 20:44:04・end 20:46:06・wall_s=122・両 seat exit 0・`[online] loop end frames=8500 inBattle=1`）**:
- **確定（battle 到達・独立証拠）**: HUD capture f6200 = battle intro（THE TIME OF RETRIBUTION＋health bar／timer 77／BOOST・AURA）／f7100 = ステージ戦闘（HUD＋timer 66）／f8215 = jump window airborne（HUD＋timer 47＋jump dust）・dump 46（各 33,554,432B）・**P2 health 変動 192→183（@7160・SQUARE 7100-7130 hit）→189（recovery）→155（@8190・後続 hit）**・P1 health 192 一定（Run A と同 pattern）・**camera A60 変動 320.00→533.75（@6650 walk）→543.50→545.64→569.82→640.00（@7370 以降・clamp 到達）**・peer-stats 5505 から健康（seat1 behind 2-6・ping 29-74ms／seat2 behind 1-3・ping 16ms・converge）・**rc=4 ゼロ**・scene 遷移＋entry-gate MATCH 同一（0x15adf9999b186a51）。
- **確定（分岐結論・ユーザー条件）**: 同一シナリオが release exe で健康 → **14g/14h の失敗原因は dev exe 側（ninja dev exe 嫌疑）に確定**・シナリオ（14h 正確版）と session 構成（46 dump／22 capture／target 8500）は免罪・GGPO desync／シナリオ側は 14g/14h の主因でない。14h の capture 異常（title／SEGA／199X／爆発）も release exe では再現せず（22 capture 全実フレーム 300-508KB）。
- **確定（y-watch 欠如）**: `[trace:gpr]` ゼロ行 = release exe に y-watch 無し（バイナリスキャンと整合・env 未設定）。
- **候補（残る・交絡）**: y-watch と ninja dev build flag（dev vs release LTCG）の分離は依然不可 — 14j は y-watch 無し・14h は y-watch＋ninja dev; y-watch 無し ninja dev run と y-watch 入り release run は両方とも既存に存在しない。**route (b)（ninja dev × Run A minimal scenario・y-watch ON）と y-watch 入り release rebuild はどちらもユーザー判断待ち**。
- **判定不能／不足証拠**: field 級 y dip 同定は依然 undecidable — **不足証拠 = y-watch battle-phase store（dip value＋offset＋pc/ra）**・取得経路は (i) ninja dev exe の battle run（route (b)・pass 必須）または (ii) y-watch 入り release rebuild（heavy・ユーザー判断待ち）の 2 のみ。14j dump には y-watch store 無し。
- **観察（判定ではない）**: dump frame 境界の u32 過渡値（P2 @7120=983223・@7500=3801251・P1 @8260=2949312・f32 読取 0.00）= dump（non-quiescent 境界）の mid-write artifact で解釈しない; 意味ある読取は間の安定値（192/183/189/155・camera float）。P1 u32 過渡 @8260 = P1 hit か dump race の候補・判定せず（本ターン追求せず）。
- **利用可能データ（本ターン未解析）**: 14j dump は release exe 上の clean world-x（w0）時系列＋health／camera 変動を含む → world x scale（k≈0.52）検証等 future step で利用可・本ターンは scope 外で未解析。**〔14k 更新〕** 補足14k で解析済（区間比 dA60/dw0 非定数 0.28／0.64／0.0・k≈0.52 は dump 検証不能・dip transient は 3 dump で確定・mid-write 列は解釈せず）。
- **指示どおり停止**: release で battle 到達も **y-watch 入り release rebuild は実施せず**・停止して報告・当該判断はユーザー待ち。S4/S5・.114・zoom・診断 poke・ハイジャンプ保留維持。Strata 停止しない。

## 補足 14k — 14j dump 解析（w0／A60／health／dip）・y-watch 静的監査・route (b) 十分性と (ii) 比較（2026-12-17・既存 dump／記録／ソース読取のみ・新規 run／rebuild／コード変更なし）

**項目1 14j dump 解析（46 dump・`step2_14j_worldx.py`）**:
- **確定（clean w0 時系列）**: P1 w0（0x01E76A78 float32）は walk window 毎単調＋plateau: 0.00@6500 → 753.00@6650 → 758.00@7060-7240 → 868.32@7370-7500 → 1026.77@8190-8260。P2 w0（0x01E76F08）は 7450 から live（1009.11→958.89）＝P2 walk 入力無しなのに（候補: push／hit 交換・判定不能）。smooth world x は dump から取得可能を再確認（14d「不可」解消）。
- **確定（A60 clamp 飽和）**: A60 640.00 一定 7370-8260（clamp 飽和）・pre-clamp 320.00@6500 → 533.75@6650 → 543.50@7060-7100 → 545.64@7120 → 569.82@7160-7240。
- **確定（P2 health dense）**: 192@6500-7100 → 183@7160 → 189@7200-7402 → 155@8190-8260（安定読取）。P1 health 192 一定〜8240（8260 の 2949312 u32 過渡 = mid-write 類・解釈せず）。
- **確定（jump dip block transient）**: P1 dip block（0x01E76A18-A54）は 8240（airborne）で 8190（pre）値から変化し 8260（着地後）で 8190 値へ復帰 → transient 確定。P2 dip block は 3 frame 同一（idle static）。ただし **walk window の P1 dip も変化**（6500→6650→7370→7500）→ dip block は jump 専有でなく（gait 駆動変化あり）→ jump と walk の dip 切り分けは時間的 provenance 要。
- **確定（区間比・k≈0.52 は 14j で未確認）**: dA60/dw0 = 0.2839（walk 6500→6650）／0.6362（clamp onset 7240→7370）／0.0（飽和 7370→8190・ΔA60=0 で Δw0=158.46）→ **非定数**。Pd の「steady dA60/dw0=1.0」は 14j walk window で再現せず（0.28）→ camera 追従比は run 依存 → scale model は候補のまま。k≈0.52 の Δidle=-0.52×ΔA60（または post-clamp mover Δscreen/Δw0=0.52）は **sprite screen-px 時系列要 → dump に無く dump では判定不能**。
- **判定不能／不足証拠（dump 値から分離）**: (a) k≈0.52 検証の sprite screen-px 時系列（Δidle／Δscreen）— capture ベース tracking（Probe A 信頼性留保あり）; (b) airborne（8215-8245）の per-frame dip 値時系列 — dump 点は 8240 の 1 のみ → hump 形状解像不能; (c) dip→field offset 対応の writer provenance（pc／ra）— dump は値のみで writer 情報なし; (d) jump と walk の dip 切り分け（同一 block が両方で変化する）— 時間的 provenance 要。**(b)(c)(d) の唯一の証拠経路は y-watch battle-phase store（dip value＋offset＋pc／ra）** — dump 単独では埋まらない。
- **観察（解釈しない・mid-write／判定不能）**: P2 health u32 の 7482-7500 連続減少列（4849827→3801251・step ~-262144/4f）その後 155@8190 = mid-write artifact 類か実 multi-word update か判定不能・解釈せず。w0 の 7500→8190 増加（868.32→1026.77）は RIGHT hold 無し = vanish dash／jump 水平成分の候補・判定不能。P2 w0 の 7450 live も判定不能。

**項目2 y-watch 静的監査（ps2_runtime.h:245-283・コード読取のみ・変更なし）**:
- **store 毎挙動（ON）**: cached-bool gate（getenv 1 回）＋整数 range 比較 2 回（inP1／inP2）のみ。**I/O（std::cerr＋std::endl＝hit 毎同期 flush）は range hit の時のみ**・cap 32768 行。store 毎の lock／allocation／文字列整形なし・range 外 store に per-store I/O なし。OFF = if-block skip（ゼロコスト）。
- **14h peer-stats 異常との整合**: 14h hit = 154 行総量 → cerr＋endl 総コストは無視小 → **code に 64s ping／5505 onset を生む機構なし** → y-watch overhead を desync 原因とするのは code 監査では support されず（低確率）; ただし control run（y-watch 無し ninja dev）無く empirical 分離は不可（交絡）。14g r2（y-watch ON・write-trace OFF）が r1 と同一 stall → ninja dev 内では y-watch は stall 因子でない。
- **hit-rate 依存コスト（候補・推測）**: battle 到達 run で y-watch ON の場合、actor block store rate は 14g pre-battle burst ≈24 行/frame ≈1.4k 行/s（60fps）→ 行毎 cerr＋endl（同期 flush）µs-ms → frame budget 0.5-7.5% の pacing 影響可能性 — 未検証。**負荷を下げる既存 env は OFF 以外なし**（range は ps2_runtime.h:266-267 ハードコード・cap 32768・rate limit／batching／file redirect 無し）。
- **build flag 差（dev ninja Custom vs release_ltcg・manifest／CMakeCache）**: dev CXX = /DWIN32 /D_WINDOWS /MD /EHsc /O2 /Ob2 /DNDEBUG（/GL 無し・LTCG 無し・/arch:AVX2 無し→SSE2 既定・/fp:fast 無し→既定 precise・/Zi 無し・unity OFF）／release = /Zi /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre- ＋ /LTCG /OPT:REF /OPT:ICF・unity ON・ltcg full。挙動差候補: fp:fast vs precise（host FP contraction／reassociation）・AVX2 vs SSE2（FP 命令選択）・LTCG／unity（codegen／perf）。**guest-visible 決定論／挙動を変えるかは未検証（推測）** — dev vs release 乖離の機構候補であり既存 run では y-watch と交絡。
- **route (b)／(ii) で y-watch 負荷自体が desync 因子になり得るか**: code 監査上 per-store は無視小; hit-rate I/O のみ無視大経路（battle-phase hit rate）→ 両 route で y-watch ON によりその I/O 追加。(ii) は release = 14j 健全 baseline への single-variable 追加（clean 実験）; (b) は dev = baseline 未知（dev は battle 到達未実証）→ fail 時曖昧。

**項目3 route (b) 十分性と (ii) 比較（実施しない）**:
- **Run A 正確 minimal scenario（DOWN 3000-3075／START 4500-4540／RIGHT 6500-6650／SQUARE 7100-7130）: UP／jump 無し → airborne window 無し** → y-watch の jump dip store 未取得 → **field 級 y 同定には不足**。
- **最小追加（設計のみ・実施しない）**: UP 8200-8215（E16 実証 jump window: takeoff ~8212／airborne 8215-8245／landing ~8260）＋ jump window dump（8190／8205／8215／8225／8240／8245／8260）＋ jump window capture（8205／8215／8225／8245 airborne visual）＋ SQUARE 7100-7130 維持（health 証拠）＋ walk 6500-6650 維持（camera 証拠）＋ target 8500。P2 jump（seat2 UP 8200-8215）は P2 dip cross-check 用 option（P1 のみで P1 dip block には最小十分）。
- **所要時間**: ~2-4 分（Run A 98s ＋ jump window dump／capture overhead）。
- **判定基準**: 独立 = HUD capture（battle intro／stage）＋ health／camera 変動（dump）＋ peer converge（ping <~100ms）; データ = jump window の y-watch battle-phase dip store が addr＋value＋pc／ra 付きで存在。
- **(b) vs (ii) 比較**: (b) ninja dev × Run A＋jump minimal（y-watch ON・-DevExe）: cost ~2-4 分・今すぐ実施可; 交絡解消なし（y-watch vs flag 交絡・dev baseline 未知）; y-watch 負荷 risk = dev 上の hit-rate I/O（未検証）; データ利得 = dev が battle 到達する場合のみ（未実証 0/3）→ 不確実; fail 時の情報 = dev battle-incapable 確定（jump シナリオ込み）。(ii) y-watch 入り release rebuild: cost heavy 20-40 分＋**Strata 衝突**（ユーザー: Strata 停止しない → Strata 稼働中の heavy build = RAM 圧迫規則 → Strata 判断または延期要）; 交絡解消 = データ妥当性について yes（release = 14j 実証 baseline・y-watch single-variable 追加）; y-watch 負荷 risk = release 上の hit-rate I/O（未検証だが baseline 健全実証済）; データ利得 = 高（release は battle 到達実証済 14j）; dev 側説明は前進させない（14j で帰属済）— ただし dev 側はデータ目標ではない。
- **推奨 = (ii) y-watch 入り release rebuild**（推奨と明記・**14j 報告の (b) 先から変更**・理由: 新情報 = (1) Run A minimal は jump window を含まず元の (b) scope では不足のまま、(2) dev exe は battle 到達 0/3 で (b) のデータ利得が不確実、(3) 14j が release baseline 健全を実証 → (ii) はデータ妥当性について最も clean な single-variable 実験）。得るもの: 高確率の y-watch データ＋交絡解消。失うもの／コスト: heavy 20-40 分＋Strata 判断（現制約では Strata 停止不可 → 延期またはユーザー判断）。次点 (b): cheap probe ~2-4 分＋fail 時 dev incapability 確認。推奨が変わる条件: heavy build が今すぐ不可（Strata）またはユーザーが cheap probe を優先する場合 (b) 先。

## 補足 14l — route (b) run: ninja dev × Run A＋UP minimal → **FAIL**（battle 機能的未達・dev 3/3 scenario 非依存失敗確定）（2026-12-17・ユーザー判断 route (b)・rebuild／コード変更なし）

**run**: tag `sstate_14l_1`・ninja dev exe（y-watch入り 56,099,840B @19:13:03）＋-DevExe・`PS2X_TRACE_GPR=1`・シナリオ = Run A 正確 minimal（step2_A_p1/p2）＋14k 最小追加（UP 8200-8215＋jump window dump 7／capture 4＋target 8500）・pid 18916・start 20:58:45・end 21:04:21・wall_s=336・両 seat exit 0・`[online] loop end frames=8500 inBattle=1`。
**実施前十分性確認（14k 前提・記録）**: Run A minimal は airborne window 無し → 不足確定 → 最小追加 = E16 実証 UP 8200-8215＋jump window 位置（dump 8190/8240/8260 = 14h 実証、8205/8215/8225/8245 = 新規位置だが dump 機構は 14h dense 範囲で実証、目的は airborne 跨ぎ dip 値 cross-check、capture 8205/8215/8225/8245 = 14h 実証位置）＋target 8500。差分は wrapper header に明記。y-watch store 取得は dump 非依存（per-store ライブログ）＝dump/capture は cross-check・独立証拠用。
**FAIL（独立証拠・4 系統）**:
- **確定（battle 機能的未達）**: capture f6200 = title（ロゴ＋copyright・HUD 無し）／f8215 = title（PRESS START）／f5600 = 純黒（2328B）／jump window capture（8205-8245）= title 級サイズ（468-483KB・14j battle 級と別）→ game は title／attract から出っていない。
- **確定（y-watch battle store ゼロ）**: `[trace:gpr]` 全 **154 行が pre-battle**（bracket 0 = 初回 capture anchor 前。walk [6500,7000)／hit [7100,7240)／jump [8205,8260) window いずれも store ゼロ）→ field 級 y dip 同定不能（14h と同一）。**154 行 = 14h と同一行数**（同 exe・同一 pre-battle 入力 DOWN+START → pre-battle store pattern 決定論的）。
- **確定（dump 凍結）**: 14 dump 全件で P1/P2 health 192／A60 camera 320.00／**w0 0.00 一定**（walk window 6500-6650 を含め world-x  simulation 皆無）→ guest 状態は title 状態で凍結。
- **確定（session divergence onset 5524 = 14h と同一）**: seat2 は 5505-5523 健康（behind 1-2・ping 5-23ms）→ **5524 divergence**（behind 7173・ping 119547→固定 63162/63451）＝14h の seat1 divergence（5524・behind 7067・ping 117785）と同一 onset frame・同一 garbage signature。**divergence onset 5524 は dev run 両方で同一（seat 側が変動: 14h=seat1・14l=seat2）**。seat1 は 5505-5544 健康後 behind -65..-84 @5600-5619（ping 165・mild drift）→ 両 seat が session 健康で不一致 = desync。
- **確定（rc=4 は判別因子でない）**: 14l rc=4 ゼロ = 14j（release 健全）と同・14h 28／Run A 38 と対照 → rc=4 の有無は健全／凍結を分離しない。
**dev 側確定の cross-scenario 強化（14j 結論の補強）**: ninja dev exe は **3 異なるシナリオ**で失敗（14g = 14f シナリオ hard stall 5505-5513／14h = 14h シナリオ freeze／14l = Run A＋UP minimal freeze）→ **dev の online session 不安定は scenario 非依存**・release exe は 14h シナリオで健全＋battle 到達（14j）＋既往 step2 全 run（release）。**シナリオ側の免罪は dev 側にも拡張**（14l シナリオは minimal＋実証追加で健康な release では問題なしのはずが dev では凍結）。
**判定不能／不足証拠**: field 級 y dip 同定（**不足証拠 = y-watch battle-phase store** — dev route は 3/3 失敗で死に・残る経路は (ii) y-watch 入り release rebuild のみ）／P2 health・七星 lamp・world x scale・camera clamp = 本 run 判定不能（機能的 battle 無し・七星 lamp は rdram address 未特定のまま・camera clamp は本 run 未到達）。
**指示どおり停止（fail）**: **y-watch 入り release rebuild へ進まず**・停止して報告・(ii) の実施はユーザー判断待ち。**推奨（判断待ち向け・推奨と明記）= (ii) y-watch 入り release rebuild**。理由: release は 14j で battle 到達実証済・dev は 3/3 scenario 非依存失敗で y-watch data の dev route が死んでいる・(ii) は健全 baseline への single-variable 追加で最も clean。得るもの: field 級 y の y-watch data＋交絡解消。失うもの／コスト: heavy 20-40 分＋Strata 判断（現制約では Strata 停止不可 → 延期またはユーザー判断要）。次点 = dev exe session 不安定の root cause 調査（divergence onset 5524・機構候補 = dev build flag（fp:precise／SSE2／LTCG 無し）が session pacing に影響 = **推測**）— y-watch data 自体は取れない。推奨が変わる条件: dev 不安定の解明／修復を優先する場合、または heavy build を今すぐ却下する場合。

## 補足 14m — (ii) 実施準備の確定＋divergence onset 5524 共通性解析＋判断選択肢の更新（2026-12-17・既存データ／静的確認のみ・新規 run／rebuild／コード変更なし・(ii) はユーザー判断待ちのまま）

**項目1 (ii) y-watch 入り release rebuild の実施準備（確定記録・実施なし）**:
- **y-watch の release への入れ方**: ソース管理下パッチ = ps2_runtime.h 単一ファイル 33 行（commit 73247dc・**vendor HEAD に既入 → release rebuild で自動同梱・新規パッチ不要**）。env 既定 OFF（getenv cached gate）。vendor clean gate: `git -C scratch/vendor_unified/PS2Recomp status --porcelain` = empty・HEAD 73247dc（build 時点 clean・vs_main_release_ltcg.ps1:36-44 の gate 通過見込み・実施時に再確認）。
- **OFF 時既定挙動不変の確認方法**: (a) 主 = code review（additive-only 差分＋cached-bool gate が既存 watch と同型・14g で確立済 pattern・14g code review 検証済）、(b) 副次 option = release exe 上の OFF run checksum A/B vs baseline（determinism gate 既存・14g は budget/stall を理由に empirical OFF run を見送った — 両方記録・主 = code review）。
- **切り戻し**: env unset（既定 OFF）＋ code revert（ps2_runtime.h 単一ファイル 33 行のみ）— 14g 記録と同。
- **正典 background_build 手順**: `background_build.ps1 start <slug> -Command "pwsh -NoProfile -File tools/build/vs_main_release_ltcg.ps1 -BuildDir scratch/build/PS2Recomp_unified_release_ltcg_ywatch -Slug <slug>"`（wrapper が CMakeCache 不在なら auto-configure＋build＋post-build manifest＋run-exe gate まで実施）。dedicated BuildDir = `scratch/build/PS2Recomp_unified_release_ltcg_ywatch`（新ディレクトリ・先行例 natfix `..._natfix`／stall_verify 新ディレクトリ）→ **判定 exe（PS2Recomp_unified_release_ltcg）は上書きしない（保全）**。
- **所要時間と RAM**: 既往 release LTCG elapsed 45m8s（csync_frametag・Parallel=4・Strata 非停止）／~56min（chkdefer）／1h2m18s（natfix3）→ (ii) ≈ **45-60min（Parallel=4）**。RAM = **記録に実測なし → 見積り**（LTCG compile＋link peak・iobj 385MB 級・link フェーズ数 GB）＝推測／未計測と明記。
- **Strata 停止しない前提の稼働可否条件**: AGENTS.md 規則「Strata 稼働中に RAM を削る heavy 並列コンパイルを回さない」→ Strata 稼働中の Parallel=4 heavy build = 規則違反 → 条件: (a) Strata idle まで延期して Parallel=4（45-60min）、(b) ユーザーが RAM 競合を明示許可（Parallel=4）、(c) 今すぐ Parallel=1（非並列・見積り 1.5-3h・peak RAM 低減だが単一プロセス heavy＝解釈依存）。3 件とも記録・判断 = ユーザー。
- **14l scenario/wrapper 流用**: step2_14l_run.ps1 流用可・exe 切替時の差分 = (1) -ExePath → dedicated release ywatch exe、(2) **-DevExe 削除**（release-exe gate 対象・wrapper post-build manifest flagcheck PASS → gate 通過見込み）、(3) env 据え置き（TRACE_GPR=1 が release で初めて意味を持つ）。シナリオ／dump／capture／target は 14l リストのまま。risk 注記: 14l シナリオは release 未検証（部品は個別実証: 14h シナリオ on release=14j・Run A on release・UP jump window E16 on release）。
- **判定基準**: 独立 = HUD capture（battle intro／stage＋jump window airborne）＋ health／camera 変動（dump: P2 health 0x00AB0D78・A60 0x00308A60）＋ peer converge（ping <~100ms）＋ inBattle; データ = y-watch battle-phase store（jump window の addr＋value＋pc／ra）。
- **fail 時の切り分け手順**: step1 = onset frame 対照（5524 dev signature か新規か）＋ trace 行数（battle store 有無）＋ capture／dump（battle 到達か）→ 分岐: (a) divergence onset が初回 battle-phase trace 行（y-watch cerr 開始）と一致 → **y-watch 負荷嫌疑（KI-46 級）** → 次 = release で y-watch OFF の同一シナリオ run（14j 構成再現 ~2min）で release 健全確認＋y-watch バッファ化（コード変更・ユーザー判断）後に再試行、(b) onset 無しだが freeze → シナリオ嫌疑、(c) 健全 → 14l シナリオの release 問題解消・データ解析へ。
- **KI-46 hazard 記録（y-watch 負荷の根拠）**: per-frame cerr 書き込みは drop を誘発の実績あり（peer-stats 0.3 frame/s 落差・バッファ化 f322610／0fd7b9a で解消・KI-46 原則「per-frame cerr 書き込み禁止・集約のみ」）→ y-watch の per-hit cerr＋endl は **battle hit rate（14g pre-battle burst ≈24 行/frame 估算）で KI-46 hazard 級** → (ii) fail 解釈に必ず含める（純推測ではない: KI-46 実績が根拠・但し 14h/14l は battle 未到達のため同 load が顕在化した実績は無し＝限界）。

**項目2 divergence onset 5524 共通性解析（既存ログのみ）**:
- **onset 直前 timeline 比較（14g/14h/14l）**: 3 dev run とも scene 0@0→1@4627→2@5505・session start 5505・**onset に入力イベント活発なし**（14h/14l: 入力 gap 4540→6500 が 5524 を含む; 14g: 入力 gap 5350→6000 が stall onset 5505-5513 を含む・RIGHT 5200-5350 は終端済）。peer: 14h seat1 garbage 5505-5512→partial 5513-5523→divergence 5524; 14l seat2 健康 5505-5523→divergence 5524（seat1 は健康→mild drift -65..-84）; 14g は peer-stats emission 前 stall。release（Run A/14j）: 同一 session start 5505・同一入力 gap・**5524 で converge／健康** → onset は frame 5524 自体固有でなく **dev build の session 挙動が start 後 ~+19 frame で顕在化**。
- **入力由来か frame 固定か**: **frame 固定（session start 5505 比 +19・divergence mode）**・入力由来は反証: (a) 全 dev run で onset に入力活発なし、(b) 14g stall onset（5505-5513）は自身の pre-entry 入力 window（5200-5350）と不一致、(c) release が同一 gap・同一 frame で converge（入力 gap は十分条件でない）。stall mode（14g）の onset は divergence mode（+19）より早期（+0..+8）→ dev 失敗 mode は変動するが onset は mode 内で session start 比固定。
- **build flag 候補（session pacing 影響・静的絞り込み）**: 候補 = (1) **perf 差**（dev wall 336-378s vs release 122s 同程度 frame → dev ~3x 低速 → pacing／frame budget headroom 差・根拠 = 実測 wall_s）、(2) **LTCG／unity**（inlining／codegen → perf＋timing-sensitive path 挙動・根拠 = flag 差＋実測 perf）、(3) **fp:fast（release）vs precise（dev）**（runner／GGPO pacing コードの FP 丸め差・根拠 = flag 差＋release 健全／dev divergence の方向整合・限界 = FP 丸め的直接証拠なし・perf と交絡）、(4) **AVX2 vs SSE2**（FP 命令選択／丸め・weak 候補・根拠 = flag 差・限界 = 直接証拠なし）。除外 = /Zi／Oi／Gy／Gw／GF／Zc:inline／GS-／Qspectre（runtime pacing 影響なし）。**root cause は断定せず・推測は推測と明記**（全候補は perf と交絡・切り分け run 存在なし）。
- **y-watch 負荷候補（KI-46 級）**: 項目1 fail 切り分け参照 — per-hit cerr＋endl は battle rate で KI-46 hazard 級（実績根拠）・14h/14l では未顕在化（battle 未到達）・(ii) fail 解釈の候補。

**項目3 判断選択肢の更新（1・2 の結果を踏まえ）**:
- **(ii) y-watch 入り release rebuild**: cost = 45-60min heavy＋Strata 条件（a/b/c）＋dedicated BuildDir（判定 exe 保全）＋準備確定済（項目1）; 得るもの = field 級 y の y-watch data（実証済 release baseline への single-variable 追加・データ妥当性の交絡解消）; 失うもの = 時間＋Strata 判断＋KI-46 負荷 risk（fail 解釈に必須）。
- **dev exe session 不安定 root cause 調査**: cost = open-ended（GGPO 内部・onset frame 固定 dev 固有 = 構造的）; 得るもの = dev online 安定の解明／修復（現時点で dev ベース online run の必要性は低い — jump-in cycle は single-seat で影響なし）; 失うもの = y-watch data; open-ended risk 高 → **優先度低下**（dev online route は 3/3 失敗＋release 実証で deprioritize 済）。
- **その他（field 級 y 保留・他項目へ）**: cost = 低（既存データ）; 得るもの = 限定的（14j dump の world-x w0 解析は可だが scale k は sprite px 要（Probe A 信頼性留保）・camera clamp＋P2 health dense は 14j 取得済・七星 lamp は新規 dump run 要）; 失うもの = field 級 y の indefinite 延期。
- **推奨 = (ii)**（推奨と明記・理由: 14l で dev route が 3/3 scenario 非依存失敗で死に・項目2 が onset の dev 構造化を確認・項目1 が準備を確定 → field 級 y の高利得経路は (ii) のみ）。得るもの／失うもの = 上記。**次点 = その他**（Strata 条件で (ii) が延期される場合に既存データ項目へ前進）。dev 調査 = 最下位（dev online 安定自体が目標の場合のみ）。**推奨が変わる条件**: Strata 条件不充足で今すぐ前進 wanted → その他; dev online 安定を優先 → 調査; ユーザーが KI-46 負荷 risk を明示受容（または y-watch バッファ化準備を承認）→ (ii) を今すぐ実施可。

## 補足 14n — dev minimal y-watch OFF 切り分け run: **PASS**（battle 到達）→ 差分因子 = y-watch ON（単一対比較）（2026-12-17・ユーザー判断・rebuild／コード変更なし・(ii) へ進まず停止）

**run**: tag `sstate_14n_1`・ninja dev exe（56,099,840B @19:13:03・不変確認）＋-DevExe・シナリオ = step2_14l_p1/p2（14l と同一ファイル）＋asset／StateLoadAt 4400／target 8500／dump 14／capture 11・TimeoutMs 900000 は 14l と同一・**変更点 = PS2X_TRACE_GPR 未設定（y-watch OFF）のみ**・wrapper guard（env 存在時 throw）・pid 3176・start 21:22:15・end 21:24:02・wall_s=107・両 seat exit 0・loop end frames=8500 inBattle=1（フラグは証拠に不使用）。
**env 未設定の実証**: 両 seat err log の `[trace:gpr]` **ゼロ行**＋wrapper guard → y-watch OFF 確定（ON run の 14h/14l 154 行・14g 394 行と対照）。
**PASS（独立証拠）**:
- **HUD capture**: f6200 = battle intro（THE TIME OF RETRIBUTION＋health bar／timer 77）／f8215 = ステージ HUD（timer 47）＋**P1 airborne**（jump dust）→ jump window airborne 視覚確認。capture サイズ = 14j と同一battle 級（f6200 304628 等）。
- **数値（dump 14 件）**: **camera A60 320.00→533.75（@6650 walk）→543.50→569.82**／**w0 P1 0.00→753.00（@6650）→758.00**（world-x simulation 稼働）／**P2 health 192→189（@7200・SQUARE 7100-7130 hit）**／P1 health 192 一定〜8240（@8260 の 2949312 u32 過渡 = 14j @8260 と同一 artifact・解釈せず）／jump window dump 8190-8260 一定（jump は world x／camera を変えない）。
- **peer**: **両 seat 健康**（seat1 behind 1-4・ping 5-57ms・**5524 divergence 無し**／seat2 behind 3・ping 22ms @6000）／rc=4 = 1（seat1 のみ）／wall 107s（healthy speed・freeze run の 336-378s と対照）。
**判定（ユーザー分岐どおり・根拠分離）**:
- **確定**: 14n（dev＋y-watch OFF＋14l シナリオ）で battle 到達（上記独立証拠）／y-watch OFF 実証（両 seat ゼロ行）。
- **確定（対比較）**: 14l（dev＋y-watch ON＋同一シナリオ）FAIL（title freeze／divergence 5524）vs 14n（dev＋y-watch OFF＋同一）PASS → **同一構成での差分因子 = y-watch ON**（単一対比較・n=1 per arm）。
- **候補（主）**: y-watch 計装側が dev freeze の原因（ON 3/3 失敗: 14g／14h／14l vs OFF 0/1 失敗: 14n）。機構候補 = **KI-46 級**（pre-battle burst rate の cerr 書き込みが session drop を誘発・14h/14l の pre-battle 154 行）＝**推測・未検証**（14k 監査: range 外 per-store I/O なし・154 行と 5524 onset の直接因果証拠なし）。
- **候補（副）**: dev session の flakiness（14g/14h/14l の失敗が決定論でない可能性・14n の単一 pass では flakiness を排除できず・n=1）。
- **判定不能**: 機構（y-watch 負荷 rate の切り分け run 無し・rate limit の既存 env なし＝OFF/二元のみ）／y-watch ON が release session を壊すか（未検証）／dev＋OFF の反復安定性（n=1）。
- **不足証拠（具体化）**: (a) y-watch 負荷 rate 切り分け run（hit rate 低減版・既存 env なし）、(b) release＋y-watch ON run（未検証）、(c) dev＋ON 反復 run（flakiness 確認）。
**示唆と停止**: dev run で y-watch data を取るには y-watch OFF が必要 → **data 矛盾**（dev run では y-watch data 取得不可）／y-watch ON run は KI-46 級 risk を含む（将来の (ii) release rebuild での battle rate ~24 行/frame も同）→ **y-watch バッファ化修正（KI-46 pattern: メモリ蓄積＋終端 flush＋kill-safety valve）は候補の準備コード変更 = ユーザー判断・今回は不適用**。指示どおり **y-watch 入り release rebuild へは進まず**・停止して報告・(ii) = ユーザー判断待ち。単一 run 結果は過大に一般化しない（n=1 per arm・対比較を主証拠に・flakiness 副候補は排除せず）。

## 未解決（Step 3-4 残）

- dirty 集中領域 0x1fef000（heap 終端近傍・38%）の書き込み元: **writer 一覧は網羅済（Step 3 補足4・5・DIA マッピング）**ただし **frame≤2500 範囲限定の留保**（E13b window。battle 後期（frame>2500）の writer 集合は未観測 — E13 の 8400-target run は frame 2895 で kill 済 dump は不備）。244 distinct rip → guest 215／runtime helper 22／unattributed 7（0xC46Exxxx garbage）。主力 guest 4 件（sub_001037D8／0010CA08／0010CD18／001166B0）含む。**triage 済（Step 3 補足7・8）: top family = Ps2FastWrite32/128/64（host runtime fast store）＋ ieee754_rem_pio2f stub；guest 3 関数は sub_00260FE0=float4 copy まで特定、sub_00262750／sub_0026C4A0 は store-site 級・caller 引数追跡残**。**残: 0x1fef000 書込内容の caller 引数追跡＋top family semantics 完成**（Steps 3-4）。静的 immediate 構成不在・pointer slot 2 件不一致は従来どおり（Step 3 補足2）。upper heap の per-frame scratch/work buffer 推測は維持。
- **per-player y／velocity**: 候補 block 発見済（Step 3 補足7・P1 @ 0x01E76A18-A54／P2 @ 0x01E76EA8-EFC・isolation 確認済）。**camera 照合済（Step 3 補足9）**: dip field は camera y の線形変換でない（比非定数）＋apex 位相同期 → **world y 本体候補（推測・camera 照合を根拠）**、screen-space px y は camera 変換の直関数として棄却、sprite 相関のみでは確定しない。**field 級同定（which dip = y）は既存データで undecidable**（Step 3 補足8・根拠 a-d）。**〔superseded〕残: Probe A（hip template NCC 比例同定・推奨）または Probe B（runtime 診断）で field 級同定＋velocity 切り分け＋J1-only/J2-only 非対称の理由確認** → Probe A 実施済（補足12・hip tracking 信頼外で undecidable 確定）／Probe B 実施済（補足13・write-site family 特定）／J1-J2 非対称解決（block capacity 差 15 vs 21 slot）。field 級現状は下記「per-player y field 級」参照（補足14c 静的拡大済・なお undecidable）。**縦は副次へ降格（ユーザー訂正 2026-12-17）**: dip 照合は横 camera 同定（補足10・候補 = A60 family）の後続作業; B80/B84 は camera y と決めつけない（方向非依存 global 量／jump 連動候補）。**〔superseded〕Probe A は camera probe (a)/(e)/bg（補足11・完了）後の次継続で queued** → Probe A は補足12 で実施済（hip tracking 信頼外・undecidable）。**ハイジャンプ（下方向のあとジャンプ）probe は必要性が出た場合のみの保留案（ユーザー指示 2026-12-17・今は実施しない）**。**補足12: Probe A 実施済 → hip tracking 信頼外（J2 mislock sign flip・J1 plateau vs dip U 不一致）で field 級同定 undecidable 確定**; J1-only/J2-only 非対称 = block capacity 差（15 vs 21 slot）; velocity 未特定; 不足証拠 = px 規模 vertical anchor または Probe B; ハイジャンプは必要性具体化せず設計記録もしない。**補足13: Px anchor 3 経路失敗（skin centroid pose confound・shadow mislock・dark silhouette 背景重叠）→ Probe B（env-only・コード変更なし）実施: y block write-site family 特定（sub_0013AB40 4 store/frame・sub_0013AD40 8-bit・sub_0013B180 init）→ rip→guest pc closure 達成・field 級 offset 一致が next step**〔補足14c: field 級 offset 一致実施済（静的拡大 AB40/AD40/A9E0/00200220/B180 store offset）→ quad +24..36 は irregular dip（+4/+12/+28/+36/+52/+60）と +28/+36 のみ重複・irregular offset は static immediate 未カバー → per-frame dip writer = register-computed offset（FastWrite/walker）→ **静的拡大でも undecidable**。下記「per-player y field 級」参照〕**。
- **camera x 候補（A60 family）の残る未確定点（補足10・補足11 で更新）**: **(a)/(e)/(d) は補足11 で実施済**: midpoint／P2-follower 棄却（Pa vs Pe plateau）→ mover follower・両者移動 rule 未確定（probe (f) 非対称同時 walk）・**push 確認（E12b f8700 asymmetry = contact push）**・bg multi-layer parallax（Pa: wallR 1.0／stairs 0.93／face 0.64）・stairs aliasing 棄却。**残**: zoom（separation 連動・入力方式未解で保留）・mover sprite 画面関係の unit 整合（**補足14d: P1x scale 候補は絞れず** — dP1x/dA60 ratio 非定数・P1x stepped/anim 駆動（world x でなく量子化量）→ 不足証拠 = smooth world position runtime 読出＋P1x field layout/型明確化＋sprite vs P1x 相関（clean world x が先））。**補足12: probe (f) 実施済 → P1-dominant weighted two-player target（w≈0.06-0.12・spring/lag・推測）＋clamp threshold AC0 ~1010-1045**; Pf bg freeze = clamp onset（P1 優先でなく）; pure P1/P2-follow・midpoint 棄却; AC0 plateau 1179（Pa=Pe）= convergence（clamp 飽和でなく実質証拠）; 残 = weight/lag 正確形（密 rdram または runtime 出力要）**〔superseded: weight/lag model は position-fit artifact（補足13）→ camera = directed motion accumulator（補足14・Step 4 表参照）〕**。**補足13: Pd dense（8f）で velocity-driven 定速 scroll（+12/8f・stepped p1 block と独立・offset 非定数 83-145）に訂正 → weighted target（w≈0.06-0.12）は position-fit artifact として superseded・position 参照（mover vs midpoint）は rate レベルで区別不可のため未確定・clamp は A60=640 一定（AC0 threshold 説も superseded）**。
- **health 数値（補足14c・更新）**: **P1 候補 0x00AAED58（strong）**: scale **1:1 確定（full=192=192px・y=50 RLE 厳密）**-bar 追従（width=value+8px texture bleed）・hit **-11**（192→181 @7160）・**recovery +1/8f→189 plateau（full-3）**・P1 固有（Run A 不変）。**P2 候補 0x00AB0D78（中）**: bounded scan [0x00A80000,0x00AE0000] 唯一・同一 scale 192・P2 固有（Run B 不変）・hit 連動（Run A bar -7px＋regen）・damage 非対称（P1 -11 vs P2 -7/-3）＝hit 判定/position の gameplay 変数（mapping 矛盾でない）。**window 差 -10 vs -6 は解決**（同一決定論曲線・Ph f7200=Run B f7200=186・regen による端点差・実 damage=-11）。**recovery mechanic = ゲーム機能**（両 player・full-3 へ再生・bar 同期）。棄却済: 0x00308A60 family（方向依存 accumulator）／0x00AAF1D8（effect scalar）／0x00AAED6C（共通 effect）。**残**: P2 high-freq 分解像は dense Run A trace（新規 run・効率優先で未実施・secondary）。
- **per-player y field 級（補足14c・静的拡大済）**: write-site family（AB40/AD40/B180/A9E0/00200220）特定＋**store offset 列挙済**: AB40/AD40 = regular quad +24..36（int→float copy）、A9E0 = +8..20、00200220 = +0/28/36/124..、B180 = init。**dip float は irregular offset（+4/+12/+28/+36/+52/+60）→ AB40/AD40 quad は +28/+36 のみ重複・irregular offset は static immediate でカバーされず** → per-frame dip writer は **register-computed offset**（FastWrite helper rip 0x5286dd/0x5289fd 高頻度 または sub_00261470 $a1/$s0 stride-8 walker）→ **静的拡大でも undecidable**。不足証拠 = (a) base register runtime 値、(b) FastWrite site rip↔guest pc/C++ 行 mapping、(c) stride-8 dip writer の store offset（register-computed）。**Runtime GPR logging 診断＝実装済（補足14g・`PS2X_TRACE_GPR` y-watch・env 既定 OFF・writer family AB40/AD40/A9E0/B180 runtime 検証済・capture 458/394 行）**；field 級 dip 同定はなお undecidable（統合 run は 14g stall／14h 完走も機能凍結・battle phase dip store 未取得・onset 5505-5600・判別因子 = exe／build 候補・補足14i）；14j: release exe × 14h 同一シナリオ → battle 到達で dev exe 側確定だが **14j に y-watch 無し → field 級 y は依然 undecidable**・不足証拠 = y-watch battle-phase store（route (b) か y-watch 入り release rebuild・いずれもユーザー判断待ち・補足14j）；14k: 14j dump で jump dip block transient は 3 dump 点で確定（8240 変化・8260 復帰・P2 static）だが walk window dip も変化し airborne 毎 frame dip（dump 1 点のみ）＋writer provenance（pc／ra）は依然欠 = **y-watch store 経路のみ**・k≈0.52 の sprite px 検証も dump では不能（補足14k）。**〔補足14t 更新・field 級 y 前進〕**: route 5 base-struct diag（`PS2X_TRACE_GPR_BASELOG`）で **per-player entity base 構造体（P1 `0x01E5146C`／P2 `0x01E51558`・sub_0013AB40 $a1・差 236=record size）の +0x04 field = 完全弾道放物線（accel 1.1/frame²・quad RMS 0.0000・P1/P2 isolation 確認済）を bone field（P1/P2 block 派生 pose）から分離確定** → 「writer provenance 欠・undecidable」は **superseded（物理 field は特定済）**。残る制約 = (a) entity 住所安定性（236-byte record 配列 base/stride 確定要・Ghidra caller 追跡）／(b) units/scale（190 units）／(d) coordinate 規約（down-positive・exact ballistic は world 積分示唆）。詳細 補足14t。
- **per-player world x scale（補足14e 更新）**: **型明確化: FLOAT 配列（前ターン int 読取は誤読）・w0 = world x 位置候補（smooth 単調増・steady +12/8f〔検証訂正14f〕）・補足10「993/199」= FLOAT w0 確定**。**smooth world position は既存 dump で取得可能（14d「不可」解消）**。ただし scale（w0→screen/stage）は未確定: dA60/dw0 steady=1.0 pre-clamp／0.52 post-clamp〔元 0.2 は検証誤り・14f 訂正 → **訂正 k_w0=Δidle/Δw0≈0.52・Task1 予測 0.104 無効（検証訂正・ユーザー判断へ escalator）**〕・A60 clamp/transform 済み・cam_world 直接読出不能・w0 plateau run 依存（walk 終端≠stage 端）。不足証拠 = (a) cam_world（unclamped camera world position・player/camera 分離）、(b) fixed stage 端 world 座標、(c) scale 直接検証（sprite anchor 限界・14f）、(d) w0 以外 field layout の正確な意味（14f: w2/w6/w8/w12 = world-x 連動 x 確定・interpolated/predicted または gait hitbox/bone x 推測・w1/w3/w7/w9 = gait animation・block は walk 時のみ live・J1/J2 垂直 jump=zero）〔14g/14h: 統合 run 試行→14g stall／14h 完走も機能凍結（onset 5505-5600・判別因子 = exe／build 候補・補足14i）・scale 検証は依然不可・clean world x 時系列未取得；14j: release exe × 同一シナリオ → battle 到達・clean world x（w0）時系列を dump で利用可能（補足14k 解析済: 区間 dA60/dw0 非定数 0.28／0.64／0.0・Pd steady 1.0 再現せず・k≈0.52 は dump 検証不能・sprite px 不足）〕。
- **jump state global flag／aura-seven lamp（補足14e 更新）**: jump flag = **0x00317000-118 は jump/walk/hit 共有 multi-purpose 状態領域・生成コード絶対参照なし＝pointer アクセス→static walk 不可・single-purpose binary flag 静的見つらず**。aura/seven = **七星 lamp は 7 段階カウンター（E10 judgment: 被弾1回毎減灯・rightmost→leftmost・hit+30-115f 遅 lag・全消灯で死兆星点灯・「binary」訂正）・rdram address 未特定（E10 dump 無・Ph bounded scan 候補 0）**。不足証拠 = jump flag: runtime write-trace（range 0x00317000）＋entity walk（**14f: P1x/P2x block は J1/J2 垂直 jump で zero → jump 相関は既存 dump から不可・forward jump run 要**）；aura/seven: rdram dump 付き E10 型 run＋controlled trigger run（N hits→N 減灯）＋dense rdram（**14f Task3: Ph dense は単一 hit window 跨ぐが候補 0／E10 dump 無／Run A/B sparse → 証拠不足・必要 dump 条件 = E10 型 7-hit＋dense 2-4f＋複数 hit 数 signature・新規 run 保留**）。controlled trigger は不実施（ユーザー指示）。
- Step 2 シナリオ候補（S1/S2/S3/S6 有効・S4/S5 保留＋再設計）との動的照合＝Step 4（推測は推測と明記したまま確定へ昇格）。

## 補足 14p — 並行既存データ解析（14j/14n dump）＋.114 release rebuild 並行開始（2026-12-17・ユーザー指示「並行作業」・解析は既存データのみ・build 投入のみ新規）

- **dip field 候補表（P1 block・既存 dump のみ・`step2_14p_analysis.py`）**: jump dip transient 参加 offset（14j apex 8240／14n apex 8215-8225・8260 復帰）= `+0x00/+0x04/+0x08/+0x0C/+0x18/+0x1C/+0x20/+0x24/+0x30/+0x34/+0x38/+0x3C`（float 欄）・static = `+0x14/+0x2C`・pointer 風 = `+0x10/+0x28`（19272xxx）。**ただし参加 offset は全件 walk window でも変化 = multi-purpose** → field 級 y の dump 分離は不可（14c/14k の undecidable と整合）・offset 毎 phase 差（14j apex 8240 vs 14n 一部 8225）= pose 依存（14c 整合）。**P2 block: jump window 変化は pointer 風 field（+0x10/+0x28/+0x40）のみ・dip field は jump 中 static（本シナリオで P2 は jump しない）** → P2 dip 候補は既存 dump から取得不能。**不足証拠 = y-watch battle store（writer provenance pc/ra）は依然**。
- **P2 health（確定）**: `0x00AB0D78` u8 時系列・14j: 192→183@7120→189@7200→169@7410→166@7430→163@7462→155@8190（drop 5 回）・14n: 192→189@7200。P1 health `0x00AAED58` は両 run 常時 192（P1 hit なし）= hit は P2 側のみ（14c の P2 hit 連動と整合）。
- **七星 lamp 候補（弱・新增）**: 0x00AA0000-0x00AE0000 bounded scan（u8・hit+30-115f lag window で 1 減 decrement・他 dump で一定）で 14j に 2 候補: `0x00AAED68`（8190:1→8240:0）・`0x00AAEDD0`（8190:2→8240:1）。**弱さの理由**: イベントペア 1 回のみ・bounded 領域・値 1/2 の小整数で semantics 未確認・14n は候補なし（その drop は -3 = 複数 hit または regen で -1 signature 不成立）。**候補（確定ではない）**・不足証拠 = controlled trigger run（N hits→N 減灯）＋より広／密な scan＋lamp visual 照合。
- **world x scale（undecidable 再確認）**: dA60/dw0 ratio 非定数（14j: 0.284/1.95/0.636/0.0・14n: 0.284/1.95）= 14k と整合・sprite px が必要。
- **camera clamp（確定）**: 14j A60 は 7370 以降 36 dump frame で 640.0 飽和（max=640.0）= clamp 値 640 確定・14n max 569.82 で飽和なし。
- **.114 release rebuild 並行開始（14p 指示）**: dedicated profile `unified-release-ltcg-judge-114-bufywatch`（buildDir `scratch\build\PS2Recomp_unified_release_ltcg_114_bufywatch`・slug `main_release_ltcg_114_bufywatch_build`・正典 wrapper vs_main_release_ltcg.ps1・S4U headless・**.104 正典判定ツリーと .114 既存 judge exe 非上書き**）追加（`add_bufywatch_judge_profile_114.ps1` share 配置・added+verified）→ precheck **PASS**（cpu 1%・recording=False・free 26.8GB・next recording 1238 分先・AmatsukazeGUI×2 は gate 対象 process 外）→ `bufywatch_judge_114_build` 投入（pid 4840・-Detached）→ sync identity: .114 vendor HEAD `d4174b3`＋ps2_runtime.h SHA256 `3af8d928…d5c66` 両側一致。profiles 正本 re-normalize（100→103・stall_verify の live 2 件も同時に正規化）・check MATCH。
- **todo/backlog 整合**: backlog stale 再確認 = なし（step2 系項目は backlog 不在・P0/P1/P2 いずれも R004/R006/GGPO/profiles 等の条件待ち注記済）。mapping 未解決節は現状態と整合（per-player y field 級 undecidable・lamp address 未特定・scale undecidable）— 本節が lamp 弱候補 2 件の更新を追加。

## 補足 14s — local play + state restore 経路・P1 block dip hump 再現・docs 整合チェック（2026-12-18・v5 dump のみ・新規 run なし）

- **v5 run（local play・state restore 4400・fix build exe・01:00:45 JST）**: 対戦到達独立証拠 = scene-trace enum=1@4623→enum=2@5501（実証 online 14n の 4627/5505 と等価）＋HUD capture f8225（health bar・timer 47・BOOST/AURA・KENSHIRO/RAOH・P1 airborne sprite）＋health P2(0xAB0D78) 192@5600→183@7160（SQUARE 7100 hit）→189＋camera(0x1E53778) 514.416→661.517@8205（jump window）＋P1 x(0x1E76A78) 758.000@7000。VS intro（CHALLENGER・f5600/f6000）と battle HUD（f8225）を区別。
- **P1 block dip hump 再現（`step2_v5_y_scan.py`・v5 dump 8190-8290・y-watch 不要）**: `0x01E76A1C` 726→765→**571.5→521→639.5**→761→726→726（airborne 8215-8245 で dip・grounded 復帰）／`0x01E76A24` 762→987→**690.5→640→753.5**→985→762→762（inverse hump）／`0x01E76A18` 791.5→751.5→767.5→735.5→761.5→791.5（small dip）／A20/A30/A34/A38/A3C も同 window 変動。**J1（per-player isolation・round 5）と整合**: P1 jump で P1 block dip transient・P2 block（0x01E76E80-F50）は本 window で static（P2 jump 8300-8315 は dump 範囲外）。14p の dip 候補 offset（+0x00/+0x04/+0x08/+0x0C/+0x18/+0x1C/+0x20/+0x24/+0x30/+0x34/+0x38/+0x3C）と重複。
- **round 6「per-player y は 0x01E76 に無い」結論（line 206）の注記**: 本再現は独立ホスト（local play single process）＋独立 mode で dip hump が再現することにより、line 206 の cross-diff 結論を **superseded（dip field = per-player 垂直動力学候補は維持）**。ただし line 206 の cross-diff noise 所見（pointer/spike noise 支配）は方法論メモとして残す。**field 級 y 同定は依然 undecidable**（Probe A/Px の px anchor 不在・14p の multi-purpose offset 所見のまま不変）→ writer provenance（pc/ra）は集約 y-watch P1/P2 run（state restore 経路・再投入済）で取得する方針。
- **P2 集約 y-watch + isolation pair（2026-12-18・`sstate_agg_yw_p2_v6`・slots=80 dropped=0）**: P2 jump（UP 8300-8315・airborne 8315-8345）で P2 block 全 4 sub-block が dip／inverse hump（`0x01E76EAC` 708→503→743・`0x01E76EB4` 987→575→983 等）・P1 block static；P1 jump は逆（round 5/14s と整合）。writer provenance: per-frame store pc `0x13abd8/0x13abfc/0x13ac20/0x13ac44`・ra `0x13ab8c`（P1 の `0x13ac9c/acc0/ace8/ad0c` と同一 caller `sub_0013AB40` の per-player unrolled store）。global/camera y hump（`0x00308B80/B84/B8C`）は両 jump で観測（J1/J2 整合）。**field 級 y candidate = offset+4 field（P1 0x01E76A1C／P2 0x01E76EAC）**（airborne 限定 dip＋grounded 厳密復帰＋isolation 双方向・推測明記）。units/scale 不明・px 未観測のまま（px anchor 不在不変）。
- **docs 整合チェック（2026-12-18・待機中並行）**: 正典入口の検索と更新 = (i) プロジェクト AGENTS.md: 測定/y-watch/local play 記載なし＝stale なし；(ii) backlog.md: 当該記載なし＝stale なし；(iii) decisions/: 測定ホスト／local play 経路の決定エントリ不在 → **新規作成**（2026-12-18-measurement-route-state-restore-local-play.md）；(iv) 本 mapping 文档: 補足 14s 追加（本節）；(v) reference/input-controller-104-test-procedure.md・ggpo-rollback-design.md の "local play/local player" 記載は launcher 前例／GGPO API の文脈で tonight の変化と無関係＝stale なし；(vi) current-task.tsv: task_manager 経由更新済；(vii) todo: 優先順位再編済（測定鎖が先・v4 正式シングル経路は後回し）。
- **semantic state 構造体実装準備（2026-12-18・設計のみ・実装なし・ユーザー主線項目・14t/Ghidra 更新済）**: 確定・候補・未特定を分離した record 案 = **per-player**: health u8（P1 `0x00AAED58`・P2 `0x00AB0D78`・full=192=192px 1:1 確定）／**world-y 物理状態一式（確定・14t・entity 構造体 +0x2c base 基準）= Y 位置 f32 +0x30（P1 `0x01E51470`／P2 `0x1e5155c`・弾道 accel 1.1/frame²）＋垂直速度 f32 +0x80（P1 `0x01E514c0`／P2 `0x1e515ac`・vy・gravity 積分）＋grounded/airborne フラグ u32 +0x78（P1 `0x01E514b8`／P2 `0x1e515a4`・bit0 1=grounded）＋前フレーム Y +0x38・決定論住所: 固定 gp 相対テーブル `0x2FC500+idx*4`（record manager 0x2FC4C0+0x40）から player index で解決・entity 構造体 = 236-byte record（P1 0x1e51440／P2 0x1e5152c・stride 確定）**※units/scale は解釈用のみ（save/restore raw 値・rollback ブロックでない）・bone field 候補（P1 `0x01E76A1C`／P2 `0x01E76EAC`・offset+4・pose-coupled 派生）は物理 field とは別層（bone 再構築出力）／x f32 candidate（P1 `0x01E76A78` family・P2 `0x01E5445C`/`0x01E76F08` family・world x scale undecidable）／pose field 群（+0x18/+0x20/+0x24・multi-purpose・field 級未分離）。**global**: camera x（A60 family・clamp [0,640] 確定）／camera y global hump（`0x00308B80/B84/B8C`）／**match timer u8 秒（確定・`0x0030B2BC`・FUN_00129320 RMW・HUD 3 点一致・dump スキャン＋Ghidra 三重証拠）**。**flag**: **jump/grounded flag 解決（14t）= per-player grounded フラグ entity 構造体 +0x78 bit0（P1 `0x01E514b8`／P2 `0x1e515a4`・1=grounded 0=airborne・決定論住所）**（グローバル `0x00317000-118` multi-purpose は別系統として残置・jump flag 単独では不要）／七星 lamp 未特定（弱候補 `0x00AAED68/DD0`・controlled trigger 要・ユーザー保留維持）。**実装着手条件**: ~~field 級 y の px anchor または Ghidra store 意味確定~~ → **world-y 物理 field＋jump/grounded flag は確定済（Ghidra 住所安定性＋world-space 積分＋entity 構造体スキャン・14t）**・残るは units/scale（解釈用のみ・密 capture・secondary）のみ（着手はユーザー判断・ tonight は準備のみ）。

## 補足 14t — route 5: base-struct diag（不足証拠 (b) 直接観測）＋build 落とし穴 3/4（unscanned header 依存・PCH stale）根本原因 fix（2026-12-18）

- **動機**: field 級 y の不足証拠 3 点（(a) px anchor・(b) base struct writer の意味＝物理積分か・(c) units/scale）のうち **(b) を直接観測する route = base-struct diag**。per-frame store（sub_0013AB40・pc 0x13ac9c/acc0/ace8/ad0c・ra 0x13ab8c・generated part_001:123481）の base pointer（$s0/GPR16）と base float 6 値（f0/f4/f8/fc/f10/f14）を per-frame 1 行で記録し、airborne window で放物線（定加速度）になる series を world-y 物理 field として bone field（animation delta 再構築）から分離する。
- **実装（ps2_runtime.h L455-506・観測のみ・既定 OFF）**: env `PS2X_TRACE_GPR_BASELOG=1` 独立ゲート／`PS2X_TRACE_GPR_WIN`・`_SIDE` 共用／出力 `[trace:base] frame=<n> base=0x<hex> vals=<f0 f4 f8 fc f10 f14>`／base pointer = `_mm_extract_epi32(ctx->r[16], 0)`／exit 時明示 print（_Exit 欠陥修正と共有）。期待行数 ~151（WIN 8150-8300）。
- **build 失敗 3 回 → 根本原因（PCH stale・恒久化済）**: (1) build1 = `ninja: no work to do`（**落とし穴 3: unscanned compile rule — 全 rule が `deps=msvc`／showIncludes 不在で header 依存未追跡 → header のみ編集では増分リビルド発生せず・caller TU の手動 touch 必須**）；(2) build2 = `ps2_runtime.cpp` touch で obj/lib のみ新シンボル（別 target `ps2_runtime.dir`・PCH 不使用）、exe 不変；(3) build3 = lib+exe clean relink でも exe 不変（stale lib 仮説棄却）；(4) map 解析 = agg static は part_000.cpp.obj 帰属・base static 0 件；(5) build4 = caller 10 パート touch 再接続でも part_000.obj に BASE なし → **根本原因 = 落とし穴 4: `cmake_pch.hxx` が `ps2_runtime.h` を precompile、PCH バイナリ（190MB）が header 編集より古く unscanned のため自動再生成されず、`/Yu` TU は PCH から旧 header・`ps2_runtime.cpp` だけ disk の新 header を読む非対称**。
- **fix（build5・成功）**: `cmake_pch.cxx`（PCH 生成 edge の explicit input・`/* generated by CMake */` の空ファイルで `/FI` 経由 .hxx force-include）touch → PCH 再生成（2:21:13）→ 全 16 パート再ビルド → exe 56,123,904B（+1,536B・2:30:49）→ binsearch（`docs/ai/tmp/step2_binsearch.ps1`・findstr は PE に信頼できない）で `PS2X_TRACE_GPR_BASELOG`／`[trace:base]` 全 FOUND＋map base static 出現（baseLog 2／blWin 3／blLast 1）。**恒久の検証 3 点セット**: caller TU touch＋`cmake_pch.cxx` touch＋exe/obj バイナリ検索と map static 帰属で反映実確認。
- **run（`sstate_baselog_1`・投入 02:34:42 JST・完了 02:39:41 JST・exit 0・wall 299s）**: local play＋state restore 4400＋BASELOG=1＋WIN 8150-8300＋SIDE p1＋14q 入力＋target 8700。`[trace:base]` 151 行（完全カバー・gap 0）。
- **route 5 結果（確定・world-y 物理 field 分離成功・P1）**: dominant base `0x01e5146c`（P1 entity・$s0=sub_0013AB40 arg a1・112 frame）の **+0x04 field = 完全弾道放物線**（2 次 fit accel=1.1000/frame²・**quad RMS=0.0000**・linear RMS=52.3 弃却・連続 triplet 全区間 d2=+1.100）＝固定時間刻み積分の重力積分そのもの。ground 984→dip 794@8225（height 190）→recovery 984。+0x0c も同加速放物線（前フレーム値 companion・velocity 導出）。garbage base 39/151 frame（0xa88218・jump 中毎 4 frame・$s0 capture artifact）。**結論: entity base 構造体 +0x04 = world-y 物理 field（bone field 0x1e76aXX＝派生 pose 出力から分離・hook が P1 block write をトリガに $s0 struct を読む設計が分離を実証）**。
- **P2 isolation 確認（`sstate_baselog_p2_1`・WIN 8250-8400・SIDE p2・完了 02:48:09 JST・exit 0・151 行）**: P2 entity base `0x01e51558`（126 frame）の **+0x04 = 完全弾道放物線**（accel=1.1000・quad RMS=0.0000・arc 8308-8342）。**P1/P2 構造的同型**: 別住所・両方 +0x04 弾道垂直 field・jump 軌道同一形（945.3→794→960.6・dip 190・accel 1.1）で frame 100 offset（入力差と一致）＝同一ジャンプ物理を per-player entity が別々積分。grounded f4=984 共通・horizontal（+0x00/+0x08）は player 別（P1 816.5／P2 963.13）。**住所安定性 strong hint: P2−P1 base 差 = 0xEC = 236 bytes = record size** → entity 構造体が 236-byte record 配列（base+idx*236）の可能性（固定配列なら rollback 決定論住所）。ただしデータポイント 2 点＋record manager（0x2FC4C0）別領域のため stride 未確定。**残る制約**: (a) entity 住所安定性／(b) units/scale（190 units）／(d) coordinate 規約。(c) per-player isolation は **確認済**。
- **Ghidra 住所安定性確認（確定・headless project hokuto_ee_ent・EntityBaseTrace.java）**: sub_0013AB40（FUN_0013ab40）= **bone/pose 再構築**（param_2（$a1→$s0＝entity base）の `param_2[1]`=Y base に bone delta(int16)×scale を加算し出力 struct へ write → **base+0x04 = world Y 基底そのもの**）。**entity base = entity 構造体 + 0x2c**（caller 3 件一致）。entity 構造体は **`FUN_001cdbe0(idx)` = `*(uint32_t*)(idx*4 + 0x2FC500)`**（**固定 gp 相対テーブル・record manager 0x2FC4C0+0x40・player index 0/1**）から取得＝**決定論的住所**。**entity 構造体 = 236-byte record（P1 0x1e51440／P2 0x1e5152c・stride 236 確定）**。**world Y field = entity 構造体 + 0x30 = P1 0x01E51470／P2 0x01E5155C**。**制約 (a) 住所安定性＝解決（固定テーブル駆動・236 record stride・決定論的）・(d) coordinate＝world-space 物理 field 確定（down-positive 規約のみ残）・(b) units/scale＝未確定（残・密 capture run 要）**。→ **field 級 y は「決定論的住所の world-y 物理 field」として確定（units/scale のみ残）**。extractor は runtime でテーブル 0x2FC500+idx*4 解決（general）or 固定構成 hardcode。
- **entity 構造体スキャン（確定・v5 rdram dump 既存データのみ・`step2_entity_struct_scan.py`・jump flag 缺口解決）**: P1 構造体 0x1e51440／P2 0x1e5152c（236B record）を grounded vs airborne 差分。**per-player 垂直物理状態一式を確定（P1/P2 同一レイアウト・別住所・isolation 確認）**: **+0x30=Y 位置（f32・弾道・P1 0x1e51470／P2 0x1e5155c・984→794→984 再現）／+0x38=前フレーム Y（companion）／+0x78=grounded/airborne フラグ（u32・bit0 1=grounded 0=airborne・apex bit14=0x4000・P1 0x1e514b8／P2 0x1e515a4）／+0x80=垂直速度（f32・vy・grounded 0→上昇 −11.1→apex −0.1→下降 +16.4・accel +1.1/frame²＝重力・down-positive）／+0x10=action flag（gnd→air 0x00090000）／+0x68/+0x70=rdram pointer（+0x68 health 0x00aaxxxx 近傍・secondary）**。**jump flag はグローバル 0x00317000-118（multi-purpose）でなく entity 構造体 +0x78 bit0（per-player grounded flag）に存在**（jump flag 缺口解決・0x00317000 は別系統残置）。**rollback 用垂直物理状態 = 位置(+0x30)＋速度(+0x80)＋grounded(+0x78) で完全**。**units/scale は解釈用のみ（save/restore は raw 値で十分・rollback ブロックでない）・sprite anchor 信頼性限界で未確定（secondary）**。→ **field 級 y 完全確定（entity 構造体 +0x30・per-player・決定論住所・速度・grounded flag 付き）**。
- **match timer 特定（確定・`0x0030B2BC` u8 秒・三重証拠）**: dump スキャン（`step2_timer_scan.py`・globals 0x00300000-0x00320000＋health/HUD・単調減少＋R²>0.9）で唯一候補 `0x0030B2BC`（health/HUD 領域候補 0）。系列 [68,66,65,64,64,48,47,…,45] が **HUD capture 3 点完全一致**（f7000=68／f8215=47／f8345=45）＋slope −0.0168（≈1/60 frame）＋R²=0.9990。**Ghidra TimerRefTrace: 参照 3 件すべて `FUN_00129320` 内（READ `lw v1,0xc(s0)`＋WRITE `_sw`/`sw s6,0xc(s0)`）＝RMW カウントダウン**。**dump 減少＋HUD 一致＋Ghidra RMW の三重証拠で確定（推測でない）**。
- **entity 水平方向確定（hwalk 最小測定・連続 dump 6500-6520）**: v5 は歩行区間 dump 欠落で不足 → 最小測定（restore 4400＋P1 RIGHT 6500-6650＋連続 dump・P2 対照）。**X=+0x2c（歩行 480→528・+3.0/frame 一定）／前フレーム X=+0x34（1 frame 遅延）／水平速度=+0x7c（f32・静止 0・歩行 3.0）**。**Y と対称: X(+0x2c/+0x34/+0x7c)・Y(+0x30/+0x38/+0x80)**。P2 対照 = 変化なし → 歩行起因確認。**units/scale は解釈用 secondary（px 未確定・raw は十分）・七星 lamp 保留維持**。

## 補足 14u — semantic state 構造体実装準備（設計・2026-12-18・実装着手はユーザー判断・ tonight 実装なし）

**確定済み field 一覧（住所＋解決方法）**:

| 対象 | field | 住所（P1／P2） | 型 | 解決方法 |
|---|---|---|---|---|
| per-player entity（236-byte record・record manager 0x2FC4C0） | X 位置 | +0x2c（0x01E5146C／0x01E51558） | f32 | テーブル `0x2FC500+idx*4`（`FUN_001cdbe0(idx)`）で runtime 解決 or 固定構成 hardcode |
| 〃 | 前フレーム X | +0x34（0x01E51474／0x01E51560） | f32 | 〃 |
| 〃 | 水平速度 | +0x7c（0x01E514BC／0x01E515A8） | f32 | 〃 |
| 〃 | Y 位置 | +0x30（0x01E51470／0x01E5155C） | f32 | 〃 |
| 〃 | 前フレーム Y | +0x38（0x01E51478／0x01E51564） | f32 | 〃 |
| 〃 | 垂直速度 | +0x80（0x01E514C0／0x01E515AC） | f32 | 〃 |
| 〃 | grounded flag | +0x78 bit0（0x01E514B8／0x01E515A4） | u32 | 〃（jump/grounded 兼用・per-player） |
| 〃 | action flag | +0x10（0x01E51450／0x01E5153C） | u32 | 〃（secondary） |
| global | match timer | `0x0030B2BC` | u8 秒 | 固定住所（`FUN_00129320` RMW・HUD 一致） |
| global | health | `0x00AAED58`／`0x00AB0D78` | u8（full=192） | 固定住所 |
| global | camera x／y hump | A60 family／`0x00308B80/B84/B8C` | — | 固定住所（clamp [0,640] 確定） |

**未確定項目の扱い**: **units/scale px**＝解釈用 secondary（save/restore は raw 値で十分・rollback ブロックでない・sprite px anchor 信頼性限界で未確定）＝**抽出ブロックせず raw で保存・解釈のみ後回し**。**七星 lamp**＝弱候補 `0x00AAED68/DD0`・controlled trigger 要＝**ユーザー保留維持・抽出対象外**。

**抽出漏れ検出（checksum 照合）**: 確定 field 群の **semantic hash** と **full rdram checksum** を並行照合し、semantic state に漏れがあるか検出（`reference/approach-native-rethink-design.md` の漏れ検出器どおり＝semantic hash ∥ full checksum）。漏れ検出時は full snapshot fallback へ。

**安全網（full snapshot fallback）**: semantic state が漏れた／検証不能な場合の復元元として **full rdram snapshot（32MB・既存 `PS2XGSD1` asset 経路）** を維持。semantic state は「高速 save の補助」であり full snapshot を置換しない（full snapshot 安全網維持・2026-12-18 既定 ON）。

**実装時に通す env ゲート・決定論ゲート**: 抽出は **env ゲート（`PS2X_SEMANTIC_STATE`・2026-12-18 既定 ON・`=0` で旧形式/挙動不変）**。実装後は **決定論ゲート（state compare DETERMINISTIC・common range）**＋**semantic hash ∥ full checksum 照合**を通すこと。headless（.114）で回す場合は `reference/headless-seat-feasibility.md` の env ゲート headless（案 A・既定 OFF）と併用。

**実装着手はユーザー判断**（ tonight は設計のみ・実装なし・既定化なし）。**[2026-12-18 更新: 実装着手承認済（ユーザー指示・条件付: 旧/新形式切替 env 既定旧＋A/B 基準 事前固定＋rollback test セット・詳細: `tasks/2026-12-17-semantic-state-extraction-probe.md` 検証準備節＋`reference/semantic-implementation-design.md` §5-§8・コード変更は次工程）]** **[2026-12-18 追記: 実装完了＋既定化完了 — semantic ON 既定（`=0` で旧形式へ即時戻し）・回帰 ON vs OFF state hash DETERMINISTIC（両 seat・全30 field）・vendor `b446f36`・詳細: decision「既定化決定」節]**

**オフライン検証（2026-12-18・`tools/analysis/semantic_state_offline_verify.py`・runner 変更なし・既存 v5 dump 全 23 frame）**: 確定 field 一覧（P1/P2 entity X/prevX/velX/Y/prevY/velY/grounded/action＋timer `0x0030B2BC`＋health `0x00AAED58`/`0x00AB0D78`）を全 frame 抽出し既知確定値と照合＝**grounded/Y 整合 OK**（gnd=1→Y=984・gnd=0→Y<=984・P1 airborne 8215/8225/8240・P2 8315/8325/8340 と弾道整合）。**action 変化点はジャンプ位相と整合**（P1 [0,0x80000,0x90000,0xb0000,0x610000]・entry 5600/settle 6000/jump 8205-8260；P2 同形＋bit0）。**timer**: battle 内（7000+: 68→45）単調減少 OK；**0→68（frame 7000）は battle 開始時 init（pre-battle 5000-6000 timer=0 未開始）＝scenario 正常・field 定義違反でない**。**health**: P1 0→192（entry）安定・P2 0→192（entry）→被弾後 189 安定（17 frame）；**7160=183 の単発 outlier は read-timing transient（hit-flash）＝field 定義エラーでない**（stable=189）。**漏れ検出 blind spot 実証**: 確定 field 外の 1bit 反転（random rdram 0x200000/0x1000000/0x400000＋entity 非 field byte +0x20）で **semantic hash 不変・full crc のみ変化**；確定 field（P1+Y）反転では semantic hash 変化。**→ semantic hash 単独では確定 field 一覧外の全 byte の変化を検出不能（blind spot）; 漏れ検出は「semantic hash 不変 ∧ full crc 変化」の連言で確定 field 外の変化を bound する**（full snapshot fallback と併用）。**units/scale secondary・七星 lamp 保留維持**。

**blind spot 縮小オフライン解析（2026-12-18・`tools/analysis/entity_record_change_scan.py`・全 23 frame・runner 変更なし・field 確定なし）**: P1/P2 entity 236-byte record の確定 field 外 word の frame 間変化を分類。**battle 中に変化する dynamic 候補（追加 field 候補・根拠/未確定点分離）**:
- **+0x18**（phase-linked・歩行 6000/7000/7160 とジャンプ 8205-8260/8305-8360 で増分・P1 431→2585／P2 171→2685・per-player 別値）: 候補＝イベント/歩行・ジャンプ連動 counter（animation/walk-cycle か step/input counter か）。**未確定点: 正確な意味（animation frame か counter か distance か）**。
- **+0x5c**（steady-continuous・ほぼ毎 frame 小 deltas・i32 負域・P1/P2 両方）: 候補＝sub-frame accumulator（sub-tick 位置/velocity 補正か timer か）。**未確定点: 意味と単位**。
- **+0x68/+0x70**（phase-linked・grounded/airborne 遷移で変化・pointer 値 0x00AAXXXX/0x0127XXXX/0x01B1XXXX）: 候補＝bone/animation pointer（grounded と airborne で差す pose/bone データ指針）。**未確定点: pointer 解決先; raw pointer 値は instance 間非移植＝indirect capture 要**。
- **+0x6c**（P1 のみ・単発 transient 7000 のみ）: scratch/temp 疑い・**除外**。
- **battle-entry で初期化され一定の残**（+0x00/+0x04/+0x08/+0x24/+0x50/+0x54/+0x60/+0x64/+0x74/+0xb4(1.1)/+0xb8(0.3)/+0xbc/+0xc4/+0xc8/+0xcc/+0xd0/+0xe8: 5600 のみ変化・以降 constant）: dynamic state でなく **config/identity/pointer**（rollback 価値低・dynamic field 候補でない）。
- **結論**: dynamic blind spot は +0x18/+0x5c/+0x68/+0x70 に絞れるが**意味はいずれも未確定**（field 確定はしない・runner 変更なし）。漏れ検出は引き続き semantic hash（確定 field）∥ full crc（全 rdram）の連言で bound（確定 field 外は semantic hash 盲点）。

## 補足 14v — entity record dynamic 候補 +0x18/+0x5c/+0x68/+0x70 の絞り込み（f140714 後続・2026-12-18・オフライン／静的のみ・runner 変更なし・field 確定なし）

**データ／方法**: v5 dump 全 23 frame＋`tools/analysis/entity_candidate_narrow_scan.py`（docs/ai/tmp/step2_18_5c_ptr_scan.py から工具化）＋出力 `docs/ai/tmp/step2_18_5c_ptr_scan_out.txt`＋Ghidra `entity_base_trace`（FUN_001cd480／FUN_0013ab40／FUN_001cdbe0）静的照合。**cross-host 再実行 identical**（.114 precheck PASS・recording 非接触・判定 exe 非上書き・`C:\Build\hokuto_xcheck`・diff は dump-dir 行のみ）。**supersede**: 補足 14u の blind spot 3 bullet（+0x18/+0x5c/+0x68/+0x70）は本補足で refinement（候補仮説を更新・未確定点は未確定のまま）。

### +0x5c（refinement: per-frame 条件付き tick counter・単位=frame・位置/速度 accumulator ではない）

- **根拠**:
  - i16 view: 連続区間 delta_u16 == frame gap（ratio=1.000・950 frame idle 7240→8190 含む）→ per-frame tick。
  - 条件付き: 一部 window で ratio<1（P1 6000→7000=0.300・P2=0.456・8205→8215=0.700・8245→8260=0.733・P2 mirror）→ 増分が state で gating。
  - reset（小値へ復帰）: 両 player at hit landing（~7160: P1 447→32・P2 863→33）／per-player at jump start（P1 8205: 1062→2・P2 8305: 1163→2）and landing（P1 8245: 34→1・P2 8345: 34→1）／battle entry 近傍 start（5600=79・pre-battle 5000/5500=0＝record zero）。
  - 位置/速度でない: X/Y/velX/velY delta と相関なし（airborne は弾道で velY≠0 だが ratio 1.000／walk は X ramp だが ratio 0.3/0.456 ≠ vel 形状）。「i32 負域」（0xFFFF00xx）は u32 を i32 読取した artifact・i16 view は小正値。
  - 静的照合: FUN_001cd480（entity_base_trace）が short +0x5C を条件付き increment（(uVar3&0x600)!=0 ∧ (+0x08 bit0==0 ∨ FUN_00208270(+0x0E)==0)）→ 条件付き tick と整合；reset は同関数外（state 遷移側）。【訂正 2026-12-18・補足 14w: 当初記載 "FUN_00208270(+0x0E)!=0" は誤り。decompile（FUN_001cd480/FUN_001cd640）では slot timer 非活性（==0）のとき increment。】
- **単位候補**: **frame（tick）**。
- **未確認**: gating 条件の正確な形（FUN_001cd640 uVar3 & 0x600／+0x08 bit0／FUN_00208270 のいずれが効くか）／reset trigger の全集合（hit・jump start・landing 観測・他未知）／意味（stance/move window の frame 数か・未知）。

### +0x18（refinement: chunky な per-player event counter・per-frame でない・距離/速度/hp 比例でない）

- **根拠**:
  - セグメント内 static（例 P1 7160-8190 一定 1465・950 frame）＋離散 state event での chunk 増分: intro 終端（~6000: P1 431/P2 171）／round start（~7000: 990/575）／hit（~7160: 1465/1464 両）／per-player jump start（8205: +1075 / 8305: +1176）／airborne（+3）／landing（+38/+42）／post-landing（+4）。
  - mirror だが非同一（hit で 475 vs 889・press で 1075 vs 1176）→ per-player だが shared でない。
  - f32 view = denormal（~0）→ 整数 u32 counter で float でない。
  - per-frame でない（950 frame idle static）；X/Y/vel delta 比例でない（walk 6000→7000 dX=336.5 に対し d18=559）；hp 比例でない（P1 damage 0 だが 7160 で d18=475＝own attack event）；raw input duration 比例でない（press 15 frame で +1075）。
- **候補（推測）**: 未知単位での cumulative action/animation timeline または event counter。
- **未確認**: 意味と単位（animation frame 蓄積か／move script position か／effect/particle id か）。

### +0x68/+0x70（refinement: per-player per-phase substructure pointer・nested pointer・target は phase-stable）

- **根拠**:
  - per-instance pointer（P1≠P2・entry 後全 frame）；pre-battle zero（record zero）；battle entry（5600）で一度設定・6000 で idle 値へ再設定；idle 中 static。
  - phase 切替は per-player jump 序列で 4 variant: idle → press（8205/8305）→ airborne（8215-8240/8315-8340）→ landing（8245/8345）→ post-landing idle 値へ復帰（8260/8360）。＝grounded/airborne だけでなく press/landing も含む。
  - target band: +0x68 → 0x00AAxxxx-0x00ABxxxx（mid-low band・health 0x00AAED58/0x00AB0D78 と同一 64KB 領域）；+0x70 → per-player subregion 0x0127xxxx（P1）/ 0x01B1xxxx（P2）。
  - target head = さらなる pointer（nested chain: +0x68 target head → 0x001FFxxx-0x002000xx pair／+0x70 target head → 同一 per-player 領域 +8 stride pair）。
  - target content は phase 内 stable（idle head は 6000-8190 と 8260-8360 で一定／airborne head は 8215-8240 で一定）→ per-phase canonical variant slot（idle target は landing 後 reuse）。
- **indirect capture portability 結論**:
  - raw pointer 値 = instance address（per-player・heap/mid-low）→ **instance 間非移植**（address space は instance 依存）。
  - 指先 content = phase-stable variant data → portability のため: (a) 指先領域 content を保存（bounded・per-phase）または (b) phase/state id ＋ per-instance base を保存し load 時 pointer を再導出；nested pointer は bounded 再帰 copy または canonical 再導出要。
  - **未確認**: target の正確な意味（animation/mesh/bone variant table か）／target が instance 間で per-phase canonical slot か（v5 は単一 instance → cross-instance 未検証）／nesting 深度。
- **静的照合**: entity base = record+0x2c・FUN_001cdbe0 table 0x2FC500（既知）；+0x68/+0x70 は entity_base_trace で名前付きでない → 意味は未確定のまま。

### まとめ（根拠／未確認の分離）

- **根拠**: 各 field の counter 形状・reset/switch event・band・nested pointer・phase stability・cross-host identical（上記）。
- **未確認（全て）**: +0x18 の意味/単位；+0x5c の gating/reset/意味；+0x68/+0x70 の target 意味/canonicity/nesting；cross-instance portability 検証（単一 instance）。
- **field 定義確定はしない・runner 変更なし・units/scale secondary・七星 lamp 保留維持**。

## 補足 14w — +0x68/+0x70 bounded capture 実測＋+0x5c gating/+0x18 writer/+0x68・+0x70 導出則の静的深掘り（f140714 後続 4 項目 Task 1/2・2026-12-18・オフライン dump／静的解析のみ・runner 変更なし・probe/build なし・field 意味確定なし）

**データ／方法**: v5 dump 全 23 frame（`scratch/runs/sstate_localplay_v5_dump/rdram_<frame>.bin`・record P1 `0x01E51440`／P2 `0x01E5152C`）＋スクリプト `docs/ai/tmp/step2_18_68_70_bound_scan.py`（WIN=4096・NEST_WIN=256・MAX_DEPTH=6・PTR_MIN=0x1000）／`step2_18_68_70_crossvariant.py`／`step2_field_derivation_check.py`＋出力 `step2_18_68_70_bound_scan_out.txt`（276 行）／`step2_18_68_70_crossvariant_out.txt`（71 行）／`step2_field_derivation_check_out.txt`＋Ghidra 静的解析 4 報告（`S:\AppS\Ghidra_PS2\work\`・ELF 読み取り専用・リポジトリ外）: `entity_field_writers.txt`（全 listing scan・450,416 命令）／`entity_target_decompile.txt`（75KB・spawn/transition/driver/dispatcher）／`entity_target_decompile2.txt`（導出鎖 9 関数）／`entity_target_decompile3.txt`（gate query 3 関数）／`entity_global_addr.txt`（生ディスアセンブル・gp 相対住所確定）。**cross-host identical**（.114 precheck PASS・recording 非接触・判定 exe 非上書き・`C:\Build\hokuto_xcheck\dump`・bounded diff=2 行は dump-dir 行のみ／crossvariant diff=0）。**supersede/refine**: 14v の「+0x5c gating 条件の正確な形不明」→ 構造確定＋dump 照合（本節）；14v「+0x68/+0x70 再導出則未確認」→ 導出則確定（本節）；14v +0x5c 静的照合の `FUN_00208270(+0x0E)!=0` 記載は誤り→ **==0** に訂正済（14v 内【訂正】マーカー参照）。**意味は全て未確定のまま**（機構＝誰が何を書くかのみ確定）。

### Task 1: +0x68/+0x70 indirect capture bounded 実測

#### 5 variant と pointer 値（per-player・battle 中のみ・pre-battle 5000/5500 = record zero）

phase 序列は 14v の 4 variant（idle/press/airborne/landing）＋entry（5600）の 5 種で確定。dump frame との対応: P1 entry@5600・idle@6000-8190/8260-8360・press@8205・air@8215-8240・land@8245；P2 entry@5600・idle@6000-8290/8360・press@8305・air@8315-8340・land@8345。

| variant | P1 +0x68 | P1 +0x70 | P2 +0x68 | P2 +0x70 |
|---|---|---|---|---|
| entry | 0x00AAFFFC | 0x01277088 | 0x00AB287C | 0x01B13624 |
| idle | 0x00AAF9EC | 0x01275DBC | 0x00AB1A0C | 0x01B1060C |
| press | 0x00AAFA6C | 0x01275F5C | 0x00AB1A8C | 0x01B10770 |
| air | 0x00AAFA7C | 0x01275F84 | 0x00AB1A9C | 0x01B10798 |
| land | 0x00AAFA9C | 0x01275FF4 | 0x00AB1ABC | 0x01B107FC |

band: +0x68 → 0x00AA-0x00ABxxxx（~11.2MB・health/slot struct と同一 instance band）；+0x70 → per-player subregion（P1 0x0127-0x0128xxxx ~19.4MB／P2 0x01B1-0x01B2xxxx ~27.3MB）。idle head（P1 0x00AAF9EC／P2 0x00AB1A0C）は Task 2 の導出則で state table **base そのもの**（action=0）であることが後述の照合で確定。

#### head window 安定性（within-run・multi-frame 証拠）

- **idle**: ≥4096B stable — P1 run2 7 frame（6000/7000/7100/7160/7200/7240/8190）＋P1 run6 8 frame（8260-8360）＋P2 run2 14 frame（6000-8290）全 ID。
- **airborne**: ≥4096B stable — 3 frame（P1 8215/8225/8240・P2 8315/8325/8340）ID。
- **press／landing／entry**: single-sample dump（各 1 frame）→ **phase 内安定性は未計測**（window 内 obvious 不安定なしだが multi-frame 証拠なし）。
- nested depth0/depth1 window（256B）は全 multi-frame run で ID。

#### nested chain（depth=2 hop・指先 data）

chain 構造: head（pointer target）→ head 内 offset に depth1 pointer → depth1 target = 非 pointer data。**全 variant で depth=2 hop**（depth3 以降は非 pointer → 停止）。

- **+0x68 chain**: depth1 = ELF-static band（0x001FCA30-0x002000D0 ~2.0-2.1MB・ELF segment 内）。depth1 内の data = **0x27BDFFxx**（P1: entry 0x27BDFFE0／idle 0x27BDFFD0／press 0x27BDFFC0／air 0x27BDFFB0／land 0x27BDFFC0・P2 entry 0x27BDFFF0）— stack 値風（$sp／saved register  pattern・**意味未解釈**）。depth1 address: idle 0x002000D0・press 0x001FF9A0・air 0x001FF5A0・land 0x001FF1A0（press→air→land stride 0x400・idle は press +0x730）・entry P1 0x001FCA30／P2 0x0023F800。
- **+0x70 chain**: depth1 = per-player mid-low band（P1 0x01282C34-0x01285F28 ~19.5MB／P2 0x01B1EB18-0x01B2DD3C ~27.3MB・heap）。depth1 内の data = **0x00080005**（全 variant・両 player 同一 — bitfield/flag 風・**意味未解釈**）。depth1 address は variant ごとに different（P1: idle 0x01282C34／press 0x0128329C／air 0x01283318／land 0x012834C4／entry 0x01285F28）。

#### cross-variant 比較（template 共有構造・`step2_18_68_70_crossvariant_out.txt`）

**P1 vs P2 同一 variant（head window 4096B）**:
- **+0x68 head（idle/press/air/land）**: common prefix **1320-1496B**＋その後 **diff=413B 一定** → per-player は shared template の copy＋固定 offset の 413B player-specific 領域。**entry は prefix=0 diff=2222**（template 共有なし）。
- **+0x68 depth1**: idle/press/air/land は **P1/P2 同一 address（SAME-ADDR）かつ content diff=0/256** → **nested substructure は player 横断で variant ごとの global shared slot**（ELF-static depth1 が両 player から参照）。**entry depth1 のみ per-player**（0x001FCA30 vs 0x0023F800・diff=223/256）。
- **+0x70 head**: prefix=0・diff 2757-3173/4096 → **cross-player template 共有なし**（fully per-player）。
- **+0x70 depth1**: address per-player・content **prefix=4-20B 同一＋diff 4-120/256** → 内容のみ部分的 template 共有（press は diff=4/256＝98.4% 同一）。

**player 内 cross-variant（head window）**:
- +0x68: press/air/land 相互 diff **892-1216/4096**（~70-78% byte 共有・prefix=1）／idle vs 他 1425-1773／entry vs 他 1653-2709。→ press/air/land は high template 共有、idle/entry は low。
- +0x70: 全 pair prefix=0・diff 2089-2961/4096（~28-49% 共有）。depth1 content prefix=4・diff 88-126/256。
- notes（出力より）: diffbytes>0 everywhere → variant は固有 content を保持（完全共有なし）。large common prefix → scheme (a) の delta-from-idle 保存 feasible。

#### long-range と transition

- **long-range**: idle pair（head+depth1）は jump 序列後（8260-8360）に再出現し content ID（run2 と同一）→ **idle slot は canonical・jump 全体をまたいで永続**（14v の「phase-stable」確認＋長距離）。
- **transition 時 old target content**: jump 系列の全 phase 遷移で old target window content は変化なし（ID）→ phase 切替は old variant content を書き換えない。例外: entry→idle（5600→6000）P1 +0x68 old content が diff@3549（partial・window 後方）。
- **new vs old**: 遷移先の new target は old と content 不同（diff@0 または diff@1 — press→air/air→land は byte 1 から差分＝head がほぼ同一だが別 slot）。

#### 保存量 ceiling（scheme 別・observed・window-cap・sparse-sample caveat）

- **scheme (a) 指先 content 保存**: observed ceiling per-player = **43,520 B**（5 variant × 2 field × (head 4096 + depth1 256)）。sharing 反映で削減: +0x68 depth1 は 4 variant が player 横断 shared（global 1 部＋entry のみ per-player×2）／+0x68 head は template prefix（1320-1496B）共有＋413B diff の delta 保存 feasible。**window cap（4096/256）以降の extent は未観測**（sparse sampling・true required extent 未確定）。
- **scheme (b) action id＋決定論的 base 再導出**: variant id = record+0x12（u16・記録済み）＋導出則は静的確定（Task 2 後述・42/42 MATCH）→ **content 追加保存 0**。ただし state table base は per-instance heap（0x00AAF9EC/0x00AB1A0C ~11.2MB・ELF 外）を指す → load 時再導出には当該 heap 領域の再構築要。**template が static ELF から再初期化可能かは未確認**。
- **意思決定はしない**（両 scheme の事実記録のみ・採用はユーザー判断）。

#### Task 1 未確認

target（head/depth1）の意味／window cap 以降の extent／sample 間の content 変化（sparse）／cross-instance portability（v5 は単一 instance・実コントローラ 2P ではない）／depth1 data（0x27BDFFxx・0x00080005）の意味／+0x68 head の 413B diff 領域の内容／entry action id の per-player 差（97 vs 231）の根拠。

### Task 2: +0x5c gating／+0x18 writer／+0x68・+0x70 導出則（静的鎖＋dump 照合）

#### +0x5c increment 鎖（構造確定・code level）

```
FUN_001cd000 (driver・callers×20)
  record manager list 走査: FUN_001ce600() head → puVar5[3] next → FUN_001ce6d0(idx) = pool + idx*236
  loop A: thunk_FUN_001ce880(rec)==0 の record に対し rec+0xd0 function pointer 呼出（失敗→FUN_001cc870 cleanup）
  loop B: tick — skip 条件 = thunk_FUN_001ce880(rec)!=0 ∨ (FUN_001b6650()≠0 ∧ (rec+0x24 & 0x10)!=0)
          skip でなければ FUN_001cd480(rec)
  loop C: FUN_001cd1a0(rec) ＋ FUN_001cd2f0(rec)（FUN_001cd2f0 は FUN_001cd640 の caller）

FUN_001cd480 (tick・sole caller = driver):
  increment short rec+0x5C の条件:
    (1) FUN_001cd640(rec) & 0x600 != 0   （mode word gate）
    ∧ (2) ((rec+0x08 bit0)==0 ∨ FUN_00208270(rec+0x0E)==0)   （slot timer gate）

FUN_001cd640 (mode word・callers: FUN_001cd2f0/FUN_0020dcf0/FUN_001cd480):
  default = rec+0x00 & 0xFFFFFFAF（init 値 0x0FFF → 0x0FAF & 0x600 = 0x600 ≠ 0 → **default ON**）
  override（全て 0x600 を消す = tick OFF）:
    +0x20 bit6        → 0
    +0x20 bit24       → 0x4800
    (+0x08 bit0 ∧ FUN_00208270(rec+0x0E) ∧ !(+0x20 bit13)) → 0x4050
    (+0x08 bit1 ∧ FUN_001b5e70())                          → 0x4000
    (+0x08 bit2 ∧ FUN_00206860(rec+0x0E))                  → 0x4000
```

**14v 訂正**: 14v line 651 は `(uVar3&0x600)!=0 ∧ (+0x08 bit0==0 ∨ FUN_00208270(+0x0E)!=0)` と記載 → decompile では **FUN_00208270==0（slot timer 非活性）のとき increment**。14v 側に【訂正 2026-12-18】マーカー済み。

#### gate query の身元（raw disassembly で確定・`entity_global_addr.txt`）

Ghidra decompiler の `iGp<offset>` シンボル naming は絶対住所へ直接-anchor できない（decompile 表記 `iGpffff8420 + 0x24c` は**二重参照**を意味した）。生ディスアセンブルで確定:

- **P = [gp-0x7BE0] = [0x2FC490]**（entity management struct pointer・dump 値 **0x00A8DEA0**・全 frame 一定）。
- `FUN_001b5ec0()` = **[P + 0x24C]**（+0x14/+0x18 の source・dump: increasing counter・battle 中 79→2702・~1/frame で増減）。
- `FUN_001b5e70()` = **[P + 0x254] > 0**（override path 4 gate・dump: **0 に一定** → path 4 は全 frame inactive）。
- `FUN_001b6650()` = byte[P+2] != 0 ? 1 : `FUN_0011fd70()`；`FUN_0011fd70()` = **[0x308978] & 2**（dump: byte[P+2]=0・[0x308978]=0x1 → &2=0 → **FUN_001b6650=0・driver skip は全 frame inactive**）。
- `FUN_0020d340(idx)` = **[0x2FC508 + idx*4]**（slot struct **pointer** table・stride 4・base 0x2FC508・dump: slot0=[0x2FC508]=**0x00AAECC0**（P1）・slot1=[0x2FC50C]=**0x00AB0CE0**（P2）・全 frame 一定）。record+0x0E = slot idx（P1=0・P2=1）。
- `FUN_00208270(idx)` = **short[slot(idx) + 0xF2] > 0**（idx<0 → slot 0/1 両方 check・timer A）。
- `FUN_00206860(idx)` = **short[slot(idx) + 0x10C] > 0**（timer B・override path 5）。
- slot struct（pointer target・offset は usage から確定）: +0x7C pending transition action（dump: **-1 一定**）／+0x88,+0x8C pending params／+0xF2 timer A（dump: **0 一定**）／+0x10C timer B（dump: **0 一定**）／+0x130 frame counter（dump: ~1/frame 増・P2 のみ ~7116 で reset 観測）。**[2026-12-18 round-trip 検証補足・`tools/analysis/semantic_roundtrip_verify.py`] slot band レイアウト**: health=slot+**0x98**（HP1 0x00AAED58=slot0+0x98／HP2 0x00AB0D78=slot1+0x98）・state head（+0x68 指先 head）=slot+**0xD2C**（P1 0x00AAF9EC／P2 0x00AB1A0C）・p64 struct=slot+**0x1FEC**（P1 0x00AB0CAC／P2 0x00AB2CCC）— **P1/P2 同一 offset → slot struct（0x2020B）＝per-player instance band**。full-slot capture（0x2020B/player）は instance band 全量の superset（health/state head/p64 struct 内包）；subset 計画は health/p64 を明示 capture・state head（template）は非 capture（band 内に在るが content は template・P1/P2 先頭 4 値同一検証済）。
- type entry table: `FUN_00147610`/`FUN_00147660` = `FUN_00123c40(0x30BA5C, type | (gender&1)<<16)` hash probe（open addressing・count@[0x30BA5C]・key array@[0x30BA5C+0x10]）→ **type_entry = DAT_0030BA48 + idx*0x40**（ELF static・0x40B/entry・決定論的）。

#### +0x5c gating の dump 照合（23 frame × 2 player・`step2_field_derivation_check_out.txt`）

全 battle frame（5600-8360・42 行）で一定: **mode(rec+0x00)=0x00000FFF**／**+0x08 bit0/bit1/bit2=1**／**+0x20 bit6/bit13/bit24=0**／**+0x24 bit4=1**／**gE70=[P+0x254]=0**／**byte[P+2]=0**／**[0x308978]&2=0**／**timer A(slot+0xF2)=0**／**timer B(slot+0x10C)=0**／**pend(slot+0x7C)=-1**。

→ **全 dump frame で increment 条件は全て pass**（gate 1 default ON・override path 1/2 は +0x20 bit=0 で不活性・path 4 は gE70=0 で不活性・driver skip は FUN_001b6650=0 で不活性・gate 2 は timer A=0 で pass・path 3/5 は timer A/B=0 で不活性）。

**walk 区間の 0.3/frame は sample frame では説明不能**: tick rate 実測 = idle 1.000/frame（P1 7160-8190: 32→1062・950 frame）／walk 6000→7000 P1 **0.300**（47→347）・P2 **0.456**（307→763）／transition 直後 partial（8205→8215 P1 0.700・8245→8260 0.733）／reset は各 phase 遷移＋hit（~7125: 両 player tick reset・P2 slot counter のみ reset・P1 は継続）。dump frame（6000/7000）では timer A/B=0 だが、その **間の ~700 frame（未 sampling）で ~70% が block 必要** → gate 鎖で time-varying な唯一の要素は **slot timer（A=+0xF2／B=+0x10C）**。

**[2026-12-18 runtime 証拠訂正・E1-E4 証拠 run per-frame 再解析（`docs/ai/tmp/semev_reanalyze.py`／`semev_tick_series.py`・semev_ev_err.log ev3 3199 行・詳細: semantic task 検証準備節）]** 上記「walk 区間の 0.3/frame」は **misattribution**（span 平均の帰属誤り）: walk 区間（act=21・6502-6651）は **1.000/frame・block 無し**。6000→7000 の低 rate（P1 0.300／P2 0.456・per-frame run で完全再現＝cross-run 一致確認）は **VS intro phase**（5500-6500）由来 — entry-phase stall（5502-5522）＋ intro stall（6119-6399・**every-other-frame 正則 0.5/frame・両 player 同期**）＋ phase 遷移 reset。intro の stall 159/168 frame は **frame 自体で timer A/B=0** → 「gate 鎖で time-varying な唯一の要素は slot timer」は **反証**（walk は非 block・intro stall は slot timer でない）。**timer A = event-driven gate 確定**: SQUARE 攻撃/被弾イベント（7106-7114）で **両 slot** timer A 設定（9→0 countdown 観測）・A>0 中 tick freeze（stall 7107-7115・8 frame 相関）。timer B は本シナリオでゼロ発火（request-driven path P+0x210/P+0x20c 非発火）。intro-phase stall は既存 gate 鎖要素に帰属不能（+0x254／FUN_001b6650 入力は dump sample 点不活性・per-frame A/B=0）→ **scene phase（VS intro animation）駆動が最も整合な説明（推測・機構未確定）**。下項「runtime 証拠要」（walk frame で block するのは timer A か B か）は本 run で解消: **walk は非 block・timer A = 攻撃/被弾イベントゲート**。

- **静的に確定**: gate 構造全体／default ON／dump sample frame では全 gate pass／path 1・2・4 と driver skip は sample 時点で不活性／+0x08 bit0=1 が gate 2 を FUN_00208270（timer A）に縮約。
- **runtime 証拠要**: walk frame で block するのは timer A か timer B か（dump 間隔 100 frame では timer A/B=0 のみ観測・per-frame timer 値要）。thunk_FUN_001ce880（driver guard・unexplored）も念のため残置。
- **tick の意味は未確定**（stance/move window の frame 数か・未知のまま）。

#### reset 側（+0x5C=0・確定）

- **FUN_00280e50（state transition・callers×265）**: LAB_00281090 で `rec+0x5C = 0` ＋ 同時書込み（後述 +0x18/+0x68/+0x70/+0x12/+0x24）。old state exit callback = `(*(old+0x68)+0xc)(rec, 0, new_action)`（old +0x68 ≠0 時）／new state enter callback = `(*(*(new+0x68)+0x0))(rec, 0, 0)`。→ **+0x68 は state table pointer（vtable 風: +0x0=enter・+0xc=exit）**。
- **FUN_001ce2d0（spawn／creation・callers×392）**: `rec+0x5C = 0`（spawn 時 reset）＋ +0x14/+0x18=FUN_001b5ec0()＋ +0x2c/+0x30=param1/param2（spawn X/Y）＋ +0x34/+0x38=copy＋ +0x54=param3＋ +0x64=*(type_entry+0x10)＋ +0x0c/+0x0e=(short)param5＋ +0x04=(short)param4（type）＋ +0xe8=alloc(0x30)（param_8&0x100）＋ +0xc4（param_8&2）／+0xcc（param_8&0x20→FUN_0013b180/FUN_0013ad40 frame table）＋ param_8&8 で FUN_00280e50 呼出。
- **FUN_001cfd40（record init/clear）**: +0x00=0xFFF・+0x08/+0x18/+0x5c/+0x68/+0x6c/+0x70/+0x0e/+0x20/+0x2c/+0x30/+0x34/+0x38=0・+0x52=1・link(+0x5e/+0x60/+0x62)=0xFFFF・+0x24=0x10・+0xc0/+0xc2=0xFFFF・+0x50=0xFFFF。
- **dump 観測の reset event**: tick reset は phase 遷移毎＋hit（~7125・両 player）。P2 slot counter（+0x130）のみ ~7116 reset（P1 は継続）→ 非同期側。
- **entity 帰属未確認の raw zero-store**: `sw zero,0x5c(v0)` word variant（FUN_001a1970/0x12f790/0x1311c0/0x1a1de0 等）＝larger object layout・record 帰属未確認。FUN_001b2d10（`sh zero,0x5c(s2)` @0x1b2e98）＝param_1 が +0x400 領域の large object（record 参照は FUN_001ce6d0(*(u16*)(obj+0x0A)) 経由だが store base s2 の帰属未確認・callers×25）。

#### +0x18 writer（code level 確定＋dump 照合）

- **code**: spawn（FUN_001ce2d0）と transition（FUN_00280e50）の両方が `rec+0x18 = FUN_001b5ec0() = [P+0x24C]` を書込む（+0x14 も spawn 時同値）。
- **dump 照合**: +0x18 live 値 ≠ 現在の [P+0x24C]（全 battle frame DIFF）→ **+0x18 = 遷移時点の [P+0x24C] snapshot**。証拠: transition 直後 frame は差 ±1-3（press@8205: f18=2540 vs gF18=2543・tick=2／land@8245: 2581 vs 2583・tick=1／P2 press@8305: 2640 vs 2643・tick=2）／phase 内 freeze（7160-8190 一定 1465/1464）／event 毎 jump（hit ~7125: 990→1465・press +1075/+1176・air +3・land +38・post-landing +4・14v の event 増分と一致）／entry@5600: f18=0=gF18@battle-start（~5521）。
- **[P+0x24C]（gF18）= increasing global counter**（battle 中 79→2702・~1/frame で増減するが walk 区間 0.86/frame に減速観測 → **pure frame counter でない・単位未確定**）。
- **other writer**: +0x18 の全変更元は未確定（raw scan +0x18 writer 関数 422・entity-like 294・post-landing +4 のように transition 外 increment もあり FUN_001f3ce0（FUN_001b5ec0 ×4 呼出・raw +0x18 zero×2 @0x1f40b0/0x1f4440）等の関与可能性）。**write-trace 要**。
- **demote（entity 帰属未確認）**: FUN_001d15c0（single caller FUN_001d1580・param_1 array offset が 236B record を超過＝larger object）／FUN_001e44a0（+0xe0 field・large stack buffer）／FUN_001b2d10／FUN_0019eb00／FUN_001e3500／FUN_0019dbe0／FUN_00284510 — raw +0x18 store はあるが **record 帰属未確認**（sub-object/larger object 想定）。
- **FUN_001f3ce0（transition dispatcher・callers×7）**: record+0x0E → slot struct 読取・+0x130 counter++・pending（+0x7C/+0x88/+0x8C）→ FUN_00206280(slot)==0 条件で FUN_00280e50 trigger・FUN_001b5ec0 ×4・FUN_0020bb00/FUN_0020ba40 state query。raw +0x18 zero×2 は decompile が array 形式で rendering され直接未確認。
- **+0x18 の意味/単位は未確定**（snapshot counter・gF18 の単位も未確定）。

#### +0x68/+0x70 導出則（静的確定＋dump 照合 42/42 MATCH）

**導出鎖（code level）**:
```
rec+0x04 (type u16・spawn param4) ＋ rec+0x0C bit0 (gender・spawn param5 bit0)
  → FUN_00123c40 hash(0x30BA5C) → type_entry = DAT_0030BA48 + idx*0x40  (ELF static・決定論的)
  → rec+0x64 = *(type_entry + 0x10)   (spawn 時 setting・dump: P1 0x00AB0CAC／P2 0x00AB2CCC・stable)
  → +0x68 = FUN_00281260(rec, action) = *(*(rec+0x64) + 4) + action * 0x10
       （state table base = *(*(rec+0x64)+4)・stride 0x10 = state entry・+0x0 enter／+0xc exit callback）
  → +0x70 = FUN_00270610(*(type_entry+0x34), action) = *(type_sub + 0x40 + action*4)
       （bounds = (short)(type_sub+0x10)-1・type_entry+0x34==0 または bounds 外 → 0・未設定）
  → action = rec+0x12 (u16・transition 毎書込み・dump: idle=0／press=8／air=9／land=11／entry=97(P1)/231(P2))
```

**dump 照合（`step2_field_derivation_check_out.txt`・42/42 valid row MATCH）**: `+0x68 == *(*(rec+0x64)+4) + u16(rec+0x12)*0x10` が全 battle frame・両 player で成立。idle head（0x00AAF9EC/0x00AB1A0C）= state table base そのもの（action=0）／press = base+0x80／air = base+0x90／land = base+0xB0／entry = base+0x610(P1)/base+0xE70(P2)。**per-player base 差（~8KB）= type_entry 差**（P1 type=0・P2 type=1・rec+0x0C bit0 不同 → hash key 不同 → 別 type_entry → 別 state table base）。
- **+0x70 dump 照合**: obs70 は variant 毎 stable（導出則は static 確定・dump での直接照合は type_sub address 未特定のため未実施 — type_entry+0x34 → type_sub chain の dump 読取は未実施）。**[2026-12-18 解消: `tools/analysis/semantic_action_table_enumerate.py` — type_sub 特定済（P1=0x012759E0／P2=0x01B10200・bounds 231/243）＋rec+0x70 vs entry(act) 直接照合 4 run 全 MATCH（v5 21/21・step2_Ph 23/23・step2_J1 16/16・vs2p_rddump 1/1 各 player・MISMATCH 0）＋全 231/243 id entry 有効ポインタ＋frame 間不変＋4 run 横断 byte-identical（.104≡.114 IDENTICAL）]**
- **scheme (b) への含意**: +0x68/+0x70 は **(type, action id) の決定論的関数**として静的確定 → 14v「再導出則未確認」は解消。action id（rec+0x12）・type（rec+0x04/+0x0C）は record 内に既存入り → **pointer 再導出は追加 content 保存なしで可能**。ただし state table base は per-instance heap（~11.2MB band・ELF 外）を指すため、load 時の heap 領域再構築（template 再初期化）が前提になるか、template の static 性が確認が必要（**未確認**）。

#### 静的に確定した範囲／runtime 証拠が必要な範囲（分離）

**確定（static＋dump 照合）**:
- +0x5c increment 鎖の全構造（driver→FUN_001cd480→FUN_001cd640 gate・query 身元・slot struct offset・type entry table）。
- gate 入力 field の dump 値（mode=0x0FFF・+0x08 b0/b1/b2=1・+0x20 bit=0・gE70=0・byte[P+2]=0・timer A/B=0・pend=-1・全 sample frame）→ sample frame では全 gate pass。
- reset 側（transition/spawn/init）・reset event（phase 遷移＋hit）。
- +0x18 = [P+0x24C] の transition 時点 snapshot（±1-3・phase 内 freeze・event jump）。
- +0x68 導出則 42/42 MATCH・+0x70 導出則 static 確定・action id 対応（idle=0/press=8/air=9/land=11/entry=97,231）。
- +0x68 depth1 の player 横断 shared slot（4 variant）・+0x68 head template 共有（prefix 1320-1496＋413 diff）＋entry のみ非共有。

**runtime 証拠要（write-trace／per-frame timer／GPR logging）**:
- walk frame（0.3/frame）で block する specific query（timer A=+0xF2 か timer B=+0x10C か・dump 間隔では timer A/B=0 のみ観測）。
- thunk_FUN_001ce880（driver guard）の挙動（unexplored）。
- +0x18 の全 writer 集合（transition 外 increment・post-landing +4 等）／[P+0x24C]（gF18）の正確な単位と増減規則。
- +0x68/+0x70/+0x5c/+0x18 の**意味**（field 確定は別判断・本節はいずれも機構のみ）。
- state table base heap 領域の template 再初期可能性（scheme (b) load 時再導出の前提）。
- cross-instance portability（単一 instance・実 2P 未検証）。

#### Task 2 未確認

slot struct の生成元／type_sub（type_entry+0x34）の content／+0x70 の dump 直接照合（type_sub address 未特定）— **2026-12-18 解消: 列挙スクリプト（全 id entry有効ポインタ＋frame 間不変＋4 run 横断 byte-identical＋rec+0x70 全 MATCH・semantic-action-table-enumerate.py 参照）**／gF18 の単位／+0x18 other writer／timer A・B の walk 中挙動／tick の意味／+0x24 bit4（0x10）の clear 条件（dump では全 frame set・driver skip は FUN_001b6650=0 で不活性だが bit4 単独の lifecycle 未観測）。

### まとめ（Task 1＋Task 2・根拠／未確認の分離）

- **根拠**: bounded scan 5 variant・nested depth=2・shared slot・cross-variant template 構造（Task 1）＋ Ghidra 静的鎖（driver/tick/mode/gate/reset/spawn/transition/導出則）＋ dump 照合（導出則 42/42 MATCH・gate 入力全 frame・+0x18 snapshot 差 ±1-3・tick rate 1.000/0.300/0.456/0.700/0.733）＋ cross-host identical（Task 2）。
- **未確認（全て）**: field の**意味**（+0x18/+0x5c/+0x68/+0x70 全て・機構のみ確定）；walk gating の specific query；+0x18 other writer；gF18 単位；scheme (b) load 時 heap 再構築前提；cross-instance portability；window cap 以降の extent；depth1 data の意味。
- **field 定義確定はしない・runner 変更なし・probe/build なし・方式決定（scheme a/b 採用）しない・units/scale secondary・七星 lamp 保留維持**。

---

## 補足 14x — 並行解析 5 項目（14w 後続・2026-12-18・静的＋dump＋.114 cross-host・実装なし）

**データ／方法**: v5 dump 全 21 frame（`scratch/runs/sstate_localplay_v5_dump/rdram_<frame>.bin`）＋ Ghidra headless（`EntityBuilderWriters.java`／`EntitySetters.java`・`S:\AppS\Ghidra_PS2\work\`・出力 `entity_builder_writers.txt`／`entity_setters.txt`）＋ `docs/ai/tmp/step2_type_sub_verify2.py`（+0x70 導出則 dump 直接照合）＋ `runner_sources/runner/state_dump.cpp` 読取＋ .114 cross-host 再実行。**runner 変更／probe／build／既定化なし**。Task 4（性能）詳細は post-c1 task 側。

### Task 1 — scheme (b) 前提: +0x68 導出則の load 時再導出と type_sub 特定

**type_sub 特定＋+0x70 dump 直接照合（14w line 835/858「未確認」→ 解消）**:
- type_entry は **hash key**（type | gender<<16・`FUN_00123c40(0x30BA5C)`）で特定: P1 key=0x00000000→idx=0（T=0x01E47E80）／P2 key=0x00010001→idx=1（T=0x01E47EC0）。
- **type_sub = \*(type_entry+0x34)**: P1=0x012759E0（bounds=231）／P2=0x01B10200（bounds=243）。
- **+0x70 導出則 `\*(type_sub+0x40+action*4)` の dump 直接照合: P1 21/21 MATCH・P2 21/21 MATCH**（全 21 frame・action=idle/press/air/land/entry・`step2_type_sub_verify2.py`）。14w「type_sub address 未特定→照合未実施」は解消。

**【訂正 14w line 825】type table は ELF static でなく HEAP**: `[0x30BA48]` = 0x01E47E80（heap base pointer・BSS 変数）。type_entry table 本体は heap（count=128・keys=0x01E4A0C0・stride 0x40）。14w「DAT_0030BA48 + idx\*0x40（ELF static）」は誤り — BSS にあるのは base pointer 変数で、table content は heap。

**【訂正 14w line 826/836・重要】rec+0x64 ≠ \*(type_entry+0x10) → scheme (b) の +0x68 再導出は崩壊**:
- spawn（FUN_001ce2d0）は code 上 rec+0x64 = \*(type_entry+0x10) を書くが、**dump の rec+0x64（P1 0x00AB0CAC／P2 0x00AB2CCC）は \*(type_entry+0x10)（P1 0x002E4860／P2 0x002E4890）と一致しない**（MISMATCH・両 player）。加え \*(rec+0x64+4)=state base（0x00AAF9EC／0x00AB1A0C）だが \*(\*(type_entry+0x10)+4)=0 → **別 struct**。
- 含意: +0x68 導出が依存する instance struct（rec+0x64）は **現行 type table から (type, action) 経由で再導出不能**。14w line 836「pointer 再導出は追加 content 保存なしで可能」は **+0x68 に成立しない**（rec+0x64 または state base/+0x68・4B 保存が要る）。**+0x70 のみ type_sub 経由で再導出可**（type table 安定前提・21/21 検証済）。
- rec+0x64 と type table +0x10 の乖離原因は未確定（spawn 後変更／type table 再構築／別 spawn 経路）→ **write-trace 要**。

**full snapshot 復元範囲（`runner_sources/runner/state_dump.cpp`・writeGameState line 1003）**: **rdram 全体**を直列化（full or delta: rdramDeltaEncoded+rdramDirtyPages+rdramDirtyData）＋ scratchpad/iop/gs/vif/dma/eeTimers/tlb/vu/heap blocks/scheduler 等 → **full snapshot は heap（type table＋instance 領域＋state table）＋BSS を byte 単位復元 → 再導出不要**（pointer 自体が復元）。scheme (b) 再導出が relevant なのは **semantic/partial load のみ** — その場合 type table（heap）を snapshot に含めるか再構築が必要。14w line 836「load 時 heap 領域再構築前提」は **full snapshot 経路では不要**。

**slot struct builder（14w line 858「slot struct の生成元」→ 解消）**: **FUN_0020d4c0（callers=FUN_00123020 ゲーム初期化）** が slot pointer table `[gp-0x7B68=0x2FC508]` を構築: `FUN_0011f210`（ゲーム allocator）で **0x4040B（=2×0x2020・slot struct 0x2020B×2）** ＋ 0x5d8B×2（`[gp-0x7B70=0x2FC500]`／`[gp-0x7B78=0x2FC4F8]`・stride 0x2ec）＋ DAT_0030cde0（0x818B×3）を確保し初期化。slot struct（+0xF2/+0x10C 含む）は **heap・初期化時に確保**。
- type table base `[0x30BA48]` の書き込み元: absolute scan 0 hit・gp+0x79d8 scan も gp-0x79d8(=0x2FC698) と lwc1 false positive のみ → **type table base の書き込み元は未特定**（FUN_00123020 初期化列の内部と推定されるが specific function 未追跡・**未確認**）。

### Task 2 — single-sample variant 安定性＋413B diff 分類

**安定性（press/landing/entry single-sample 確定）**: 既存 dump 内に同 variant の他 frame は **存在しない**（P1 act=8 は 8205 のみ・act=11 は 8245 のみ・act=97 は 5600 のみ；P2 act=8 は 8305 のみ・act=11 は 8345 のみ・act=231 は 5600 のみ）→ **拡張不能**（追加 dump は別 run 判断・制約として記録）。

**413B diff 分類（`step2_scheme_b_type_sub_check.py`）**:
- **per-player 差**: P1 idle vs P2 idle（同 phase・別 player）= common_prefix **1496B** ＋ diff **413/4096B が offset 1496-3870 に散在** → 14w line 846「head template 共有（prefix＋413 diff）」は **per-player（キャラ種）差**であると確定（per-phase ではない）。
- **per-phase 差**: P1 idle vs P1 press/air/land（同 player・別 phase）= **common_prefix=0**（別 table・diff 1650-1773）。press/air/land 相互は prefix=1・diff 892-1216（combat template 共有）。

### Task 3 — +0x18 other writer／gF18 単位／slot timer A・B writer（静的追跡→runtime query 最小化）

**gF18（[P+0x24C]）単位 = frame counter（14w line 814/858「単位未確定」→ 整理）**:
- **FUN_001b4460（callers=FUN_00288850・per-frame entity mgmt update と推定）**: `[DAT_002fc490+0x24c] += 1`（**gate 通過 frame 毎に increment**・条件 FUN_001b6650()==0 ∧ [DAT_002fc490+3]==0）。→ gF18 = **gate 通過 frame  counter**（walk 区間 0.86/frame は gate 非通過 frame が有ることを示す・14w 観測と整合・単位=frame）。
- **FUN_001b6ea0（callers×3・round/struct reset）**: `[P+0x24c] = 0`（FUN_002c1580()==0）or `= 300`（≠0）→ **gF18 は round 開始／キャラ切替等で reset（0 or 300）**。slot field も bulk reset。
- other +0x24C writer: FUN_00122490／FUN_001b71b0（zero）・FUN_00152ba0（v1）・FUN_001b4460（increment）。+0x18 = 遷移時点の gF18 snapshot（14w line 813 確定）→ **+0x18 の値 source（gF18）の書き込み元は特定**。

**slot timer A（+0xF2）writer＋周期（14w line 858 → 解消）**:
- **FUN_00131d40（callers=FUN_00131650・action event handler）**: `*(param_7/param_8+0xf2) = 0xc`（**timer A=12 設定**・両 slot）＋ 条件的に lookup 値（DAT_002c8b10..1c・+0x84 差 ±4 clamp）加算＋ FUN_0020a680/FUN_0020a850(0x41c80000) state check。→ **timer A は event-driven（action 遷移/hit 等で 12 設定）・free-running でない**。
- FUN_002081d0（FUN_001b4460 から毎 frame 呼出）: +0xF2 書込/clear（timer A per-frame 処理）。FUN_002081b0／FUN_00240520（zero）。FUN_002082e0（query FUN_00208270 近傍・s1 書込）。

**slot timer B（+0x10C）writer＋周期（14w line 858 → 解消）**:
- **FUN_002067b0（callers=FUN_001b4460・per-frame）**: `short[slot+0x10c] -= 1`（**毎 frame decrement・clamp 0**・param<0 で両 slot／else 単一 slot）。→ **timer B は per-frame decrement counter**。
- **FUN_001b4460**: timer B の **request-driven 設定** — `[P+0x210]≠0` → `slot+0x10c = [P+0x210]`（代入）＋consume（zero）；`[P+0x20c]≠0` → `slot+0x10c += [P+0x20c]`（加算）＋consume。→ 他 code が mgmt struct +0x210（代入）/+0x20c（加算）request field 経由で timer B を設定。
- FUN_00206840（zero・query FUN_00206860 近傍）。
- **+0x254 counter**（FUN_001b5e70()=[P+0x254]>0 gate）: timer A==0 時 FUN_001b4460 が [P+0x254] を decrement；0 到達 → FUN_002067b0（timer B decrement）。→ **+0x254 = 「timer B decrement までの frame 数」counter**。

**runtime query 最小化（静的→runtime）**: dump frame では timer A/B=0（14w line 842・全 gate pass）。walk block（0.3/frame）は **dump frame 間**に発生。静的に timer A=event-driven（FUN_00131d40）・timer B=per-frame decrement（FUN_002067b0）＋request-driven 設定を特定 → **specific query は「walk frame（dump 間）で timer A（+0xF2）／timer B（+0x10C）のどちらが >0 か」に収斂**（per-frame timer log 要・write-trace はこの 2 offset に絞られる）。

### Task 4 — frame_prof boot バイアス（性能側・詳細 post-c1 task）

- **point 推定不能**: frame_prof は **単一 cumulative dump のみ**（probe log line 34285・vifgif_ns=17564332000 gscaller_ns=2425124400・窓分割なし・c1b1 log に無し）→ 1 式 2 未知（R_boot/R_battle）・boot バイアス point 推定不能。
- **bound（R_battle ≥ R_boot 仮定）**: battle-only transfer+GS ∈ **[0.909, 1.212] ms/F**（上限=boot=0: 19.99e9/16495=1.212）→ dispatch+idle battle-only ∈ [4.55, 4.85]。vifgif は boot loading DMA で仮定 uncertain。
- **P1+P2 probe 設計具体化**（詳細 post-c1 task・実施は別判断）: P2（battle split）=**最安** — battle entry で gVifGifNs/gGsCallerNs cumulative を snapshot（markStepDeepBattleEntry/SaveProfileSnapshot 既存 pattern 踏襲）・dump は battle delta（新規 timing 不要）。P1（dispatch vs idle）=新規 timing — EE scheduler frame loop（m_eeScheduler->run()・run()@4529 呼出）＋ dispatchGuestBranch@1926 の phase 境界・rdtsc batch/sampling <1-3%。Both env 既定 OFF・OFF 時 inert・roll back=計装除去。**【訂正】14w/post-c1「vblank loop ps2_runtime.cpp:7799」は runGapTest の STEP 決定論 loop であり main frame loop ではない**（main loop=run()@4485→m_eeScheduler->run()）。

### Task 5 — .114 cross-host

- **precheck PASS**（`check_remote_host_state.ps1`・host=DESKTOP-4KSUC1J・cpu=1%・recording=False・free_mem=26730MB・next_recording 812min 先・verdict=safe-to-launch）。
- **cross-host 再実行 identical**: `step2_type_sub_verify2_114.py`（DUMP_DIR=C:\Build\hokuto_xcheck\dump・byte-identical 33,554,432B×24）を .114 実行 → **+0x70 21/21 MATCH（P1/P2）・rec+0x64 MISMATCH（両）・type_sub bounds 231/243** = .104 と完全一致。決定論的 byte 解析は host 横断で再現。

### まとめ（5 項目・根拠／runtime 要／未確認の分離）

- **解消（14w 未確認→今回）**: type_sub 特定＋+0x70 dump 直接照合（21/21）／slot struct 生成元（FUN_0020d4c0←初期化）／gF18 単位（gate 通過 frame counter）／timer A・B writer＋周期（event／per-frame decrement）／413B=per-player 差／full snapshot=全 rdram（再導出不要）。
- **訂正（14w 誤記）**: type table ELF static→**heap**（line 825）／rec+0x64=\*(type_entry+0x10)→**MISMATCH**（line 826）／「content 保存なしで再導出可能」→**+0x68 は不成立**（line 836・rec+0x64/4B 保存要・+0x70 のみ再導出可）／vblank loop 7799→**runGapTest STEP loop・main loop でない**。
- **runtime 証拠要（絞込済）**: walk frame の timer A/B specific query（per-frame timer log・+0xF2/+0x10C に絞込）／rec+0x64 と type table +0x10 の乖離原因（write-trace）／type table base [0x30BA48] の書き込み元（未追跡）。
- **未確認（維持）**: field **意味**（+0x18/+0x5c/+0x68/+0x70・機構のみ確定）／cross-instance portability（実 2P 未検証）／+0x24 bit4 clear 条件／tick の意味／window cap 以降の extent。
- **field 定義確定はしない・runner 変更なし・probe/build/既定化なし・scheme (a)/(b) 採用しない・units/scale secondary・七星 lamp 保留維持**。

---

## 補足 14y — 後続7項目: 自律オフライン解析（14x 後続・2026-12-18・静的＋dump＋.114 cross-host・実装/probe/build/既定化/scheme採用/field意味確定なし）

**データ／方法**: v5 dump（`sstate_localplay_v5_dump`）＋ step2_Ph（`step2_Ph_dump`）＋ lp_v3（`sstate_localplay_v3_dump`）＋ hwalk per-frame（`sstate_hwalk_dump`）＋ Ghidra headless（`EntityRec64TypeBase.java` → `entity_rec64_typebase.txt`）＋ `docs/ai/tmp/portability_timer_check.py`（＋`_114.py` cross-host）＋ 既存知見（14w/14x）。**runner 変更／probe／build／既定化／scheme 採用／field 意味確定なし**。性能側（項目5）は post-c1 task 側。

### 項目1 — scheme(a)/(b) 保存量・load時再構築前提・成立条件 比較表（scheme(b) 訂正の定量化・採用決定しない）

**前提（14x 確定）**: +0x70 再導出可（21/21・type_sub=\*(type_entry+0x34）経由）／+0x68 は 4B 保存要（rec+0x64 ≠ \*(type_entry+0x10) → (type,action) 再導出不能）／413B diff=per-player（head template・prefix 1496B 共有）／full snapshot=全 rdram（state_dump.cpp → 再導出不要・scheme 便益は semantic/partial load 限定）／state table（depth1）は player 横断 shared template（idle/press/air/land）・entry のみ per-player（14w）。

| 次元 | scheme(a) content 保存 | scheme(b) 再導出（訂正後） |
|---|---|---|
| 保存量/player | **上限 43,520 B**（window cap: 5 variant×2×(4096 head+256 depth1)・14w 実測）。sharing/delta で削減: per-player unique ≈**413B**（head diff）＋shared template・sparse 実 diff < cap | **+0x68: 4B**（state base・rec+0x64 再導出不能）。**+0x70: 0B**（type_sub 経由再導出可・21/21）。type/gender/action: **0B**（record 既入 rec+0x04/+0x0C/+0x12）。**entry variant: per-player content**（shared template 不可・14w）。≈ **4B＋entry content＋（template 非再構築なら）413B diff** |
| load時再構築前提 | **なし**（content 直接復元） | (i) type table（heap base [0x30BA48]）が available/stable/再構築可（+0x70 用）。(ii) state table template（idle/press/air/land 共有）が再構築可（+0x68 指先用）。(iii) rec+0x64 乖離 → state base 4B 保存要（再導出不能） |
| 成立条件 | content 取得（window/dump）。robust・依存なし | template（type table＋state table）が static/再構築可；per-instance 動要素は state base＋entry＋413B diff に限定 |
| 堅牢性/リスク | **高**（導出依存なし・content 直接） | **中**: rec+0x64 乖離が instance struct の動性を証明 → +0x68 完全再導出不能；entry per-player → content 保存要；template static 性依存（**未確認**・write-trace 要） |
| full snapshot との関係 | full=32MB；scheme(a) 43KB は semantic subset（KB級削減） | full=32MB は再導出不要に；scheme(b) 便益は **semantic/partial load のみ** |
| portability（項目3） | raw address は非移植（heap config 依存）；保存 content は移植 | 再導出 pointer は template static 性依存；v5≡Ph で同一 config の address 決定論を確認 |

**訂正まとめ**: scheme(b)「content 追加 0」は**不成立** — 最小 4B（+0x68 state base）。「0B」が成立するのは rec+0x64 が type table から再導出可能な場合のみ（実際は不能: MISMATCH）。+0x70 のみ 0B（再導出可）。**採用決定はしない**（ユーザー判断）。差は template static 性／再構築可能性（未確認）に依存する。**[2026-12-18 更新: scheme (b) 再導出方式の本命採用決定済（条件付き・ユーザー決定 2026-12-18）— template static 性は E4 で確認済（tsig 一定＋54（player,act）群 ssig stable・6/6 run・coverage 第一批）。採用確定条件＝全面（全action）static 確認（部分充足: coverage P1 10.4%/P2 12.3%・class gap 残）＋bone 再導出 rollback test（未実施）。scheme (a) は堅牢代替として保持（導出依存なし・43,520B）。詳細: `decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`＋`reference/semantic-implementation-design.md`（ホスト側／ゲストコード改変分割）]**

### 項目2 — rec+0x64 乖離＋type table base [0x30BA48] 書き込み元の静的追跡＋最小ログ設計

**静的追跡結果（`entity_rec64_typebase.txt`）**:
- **spawn（FUN_001ce2d0）確定**: `rec+0x64 = *(type_entry+0x10)`（type_entry=`FUN_00147610(type, gender)`）。rec+0x64 struct = **instance vtable**（+0x0=enter callback 関数ポインタ・`(**rec+0x64)(rec)` 呼出・+0x4=state base）。`*(type_entry+0x10)==0` なら type_sub 経路へ fallback。type_sub=`*(type_entry+0x34)`（+0x24 check・+0x40=action table）。
- **rec+0x64 writers**: **116 関数**が offset 0x64 に書込（大半は `sw ...,0x64(sp)` stack false positive・実 record 書込: FUN_001cfd40（clear・zero）／FUN_00122490／FUN_001903c0/4c0/5d0/7a0／FUN_001a17f0/1de0／FUN_001d15c0 等）。**乖離原因の静的切り分けは不能**（writer 多すぎる）。
- **type table base [0x30BA48] 書き込み元: 未特定** — 0x30ba48（absolute）／0x79d8（gp+・正方向）／0xba48（下位16bit）を参照する命令なし。FUN_00123020（init）は gp-0x79d8（=0x2FC698・別アドレス）＋lwc1 false positive ×2 のみ。アクセス pattern 不明（lui+ori 分割／cache 経由の可能性）→ **静的 dead end**。
- **乖離の証拠**: dump rec+0x64=0x00AB0CAC（\*(rec+0x64+4)=0x00AAF9EC 有効 state base）対 現行 \*(type_entry[0]+0x10)=0x002E4860（\*(\*(type_entry+0x10)+4)=**0** 無効 instance vtable）。→ **仮説（未確認）**: type table entry+0x10 は spawn 後に変化した（再初期化／rehash）、または rec+0x64 が spawn 後に更新された。現行 type table +0x10 struct は +4=0（有効 instance vtable でない）→ type table が部分的に初期化／再初期化された状態の疑い。

**最小 runtime ログ設計（静的 dead end 部分・offset／timing／判定条件）**:
- **offset**: rec+0x64（entity record offset 0x64・u32・P1/P2）＋ type table base [0x30BA48]（u32）＋ type_entry[idx]+0x10（idx 0/1・u32）。
- **timing**: (i) init/boot（FUN_00123020 列 — [0x30BA48] はいつ書かれる？）(ii) spawn（FUN_001ce2d0 — spawn 時 rec+0x64=\*(type_entry+0x10)）(iii) state transition（FUN_00280e50 — rec+0x64 に触るか？）(iv) battle frame（定期 — battle 中に rec+0x64/type table は変わるか？）。
- **判定条件**:
  - spawn 時: rec+0x64 と \*(type_entry+0x10) を log — spawn 時等しい？spawn 時等しいが dump で相違 → spawn 後変更（rec+0x64 writer or type table 変化）。spawn 時相違 → type_entry 同定誤 or type table 変化。
  - battle 中: rec+0x64 を per-frame（or 変更時）log — どの関数／書込が変更するか？[0x30BA48] を per-frame log — type table base は変わるか？type_entry[idx]+0x10 を per-frame log — 変わるか？
  - **最小実装**: env-gated write-trace（rec+0x64（2 entity record の offset 0x64）＋[0x30BA48]＋type_entry+0x10（idx 0/1））。frame＋値＋（可能なら）caller PC を log。終端 dump。判定: spawn 時 vs dump 時値を比較；PC で writer 特定。
- **probe 実施はしない**（設計のみ・別判断）。

### 項目3 — cross-instance portability オフライン照合（`portability_timer_check.py`）

**方法**: 同シナリオの独立 run 間で type table＋record＋variant content を比較。候補: v5（`sstate_localplay_v5_dump`@7000）／step2_Ph（`step2_Ph_dump`@7160）／lp_v3（`sstate_localplay_v3_dump`@7000,8360）／14h（`sstate_14h_1_dump`@7160）。

**結果**:
- **v5@7000 ≡ step2_Ph@7160（both battle・同一 asset/config・KENSHIRO vs RAOH）**: type table base **同一**（0x01E47E80）・keys 同一（0x00000000/0x00010001）・sub 同一（0x012759E0/0x01B10200）・sub_act content 同一・record address 同一（0x01E51440/0x01E5152C）・**pointer 値同一**（P1 p64=0x00AB0CAC p68=0x00AAF9EC p70=0x01275DBC；P2 p64=0x00AB2CCC p68=0x00AB1A0C p70=0x01B1060C）。tick のみ相違（347/763 vs 29/28・動要素）。→ **pointer 指先／type table／variant content（template）は同一 asset/config の instance 間で移植（一致）— heap 確保は決定論的**。
- **lp_v3@7000,8360／14h@7160**: type table **empty**（key=0xFFFFFFFF）or garbage（14h rec typ=30070）・record zero/invalid → **pre-battle or 非battle 状態・比較不能**（比較すべき battle 状態が無い）。lp_v3 type_base=0x00ABF720（≠v5/Ph 0x01E47E80）→ **heap base は run config により変動しうる**（ただし lp_v3 は pre-battle・table 未充填）。
- **.114 = v5 の byte copy** → host 非依存（項目6: cross-host 読取 identical）。

**結論**: **pointer 指先／type table／variant content は同一 asset/config の battle instance 間（v5 ≡ step2_Ph）で一致（移植）** — 決定論的 heap（raw address も移植）。**heap base は異なる config で変動しうる**（lp_v3 base 相違・pre-battle）。pre-battle/非battle instance（lp_v3/14h）は比較不能。「実 2P 未検証」→ **v5/Ph は both 2P（P1/P2）で一致＝2P portability は同一 config で確認**；cross-machine（2 台コンソール）は未検証のまま（.114 は host copy で独立ゲーム instance でない）。

### 項目4 — timer A/B walk gating 判別可能性＋per-frame timer log 最小設計

**再確認（既存 dump）**: v5 variant frame（8190-8360・100 frame 間隔）＋ **hwalk per-frame（6501-6520・1 frame 間隔）** の slot timer A(+0xF2)/B(+0x10C) = **全 captured frame で 0**（両 slot・全 frame）。hwalk は P1 act=21（walk 相当）で tick が 1.0/frame 増減・timer=0。→ **timer A/B walk gating は既存 dump から判別不能**（captured frame で timer が >0 にならない）。14w「walk block 源=inter-sample slot timer」仮説は**既存データで未確認**（per-frame dump でも timer=0）。

**per-frame timer log 最小設計（probe 実施しない・設計のみ）**:
- **取得 frame 範囲**: +0x5c tick rate <1.0（stall frame）の walk/stall window 連続取得。最小: battle window（entry ~5505〜終端）or 具体的に walk phase（v5 の 0.3/frame window・stall を覆う 200-500 frame）。
- **出力形式**: per-frame 行: `[frame] s0[A=<u16 @slot0+0xF2> B=<u16 @slot0+0x10C>] s1[A=.. B=..] P1[act=<u16 @rec+0x12> tick=<u16 @rec+0x5C>] P2[act=.. tick=..]`。summary: stall frame 数・timer>0 相関。
- **判定式**: tick_delta = tick[f] − tick[f−1]。tick_delta==0（stall）∧ timerA>0 → **timer A gating**。stall ∧ timerB>0 → **timer B gating**。stall ∧ timerA==0 ∧ timerB==0 → **gating は timer A/B ではない**（他機構 — +0x254 counter／FUN_001b6650 gate／他へ query 拡張）。
- **overhead**: per-frame slot timer 2＋record tick 2 = u16 読取 4（cheap・clock 不要）。env-gated（既定 OFF・inert）。stderr log or ring buffer（終端 dump）。
- **slot struct 参照**: [0x2FC508]→slot0 ptr・[0x2FC50C]→slot1 ptr（FUN_0020d340）。timer A=slot+0xF2・timer B=slot+0x10C。
- **probe 実施はしない**（設計のみ・別判断）。

### まとめ（7項目・根拠／runtime 要／未確認の分離）

- **解消／定量化**: 項目1 scheme(a)/(b) 比較表（scheme(b) 訂正後 最小 4B・採用決定せず）／項目3 portability（v5≡Ph 同一 config 移植・決定論的 heap・2P 確認・cross-machine 未検証）／項目4 timer 判別可能性（全 dump timer=0 → offline 判別不能・log 設計完成）／項目6 .114 cross-host identical。
- **静的 dead end（runtime 証拠要）**: 項目2 rec+0x64 乖離原因（116 writers・静的切り分け不能）＋ type table base [0x30BA48] 書き込み元（access pattern 不明）→ **最小 runtime ログ設計完成**（offset／timing／判定条件・probe 未実施）。
- **未確認（維持）**: field **意味**（+0x18/+0x5c/+0x68/+0x70・機構のみ確定）／template static 性（scheme(b) 成立条件・write-trace 要）／+0x24 bit4 clear 条件／tick の意味／window cap 以降の extent／cross-machine portability（2 台コンソール）。
- **field 意味確定しない・runner 変更なし・probe/build/既定化なし・scheme (a)/(b) 採用しない・units/scale secondary・七星 lamp 保留維持**。

## field 意味確定の残件棚卸し＋確定手順・判定基準（2026-12-19・展望段階・probe 未実施）

**残件（機構のみ確定・意味未確定）**:
| 対象 | 現状 | 確定手順 | 判定基準 |
|---|---|---|---|
| record/slot field +0x18/+0x5c/+0x68/+0x70 | 機構のみ（+0x5c=tick 既知・他は推測） | frame-tagged 入力（walk/attack/jump）と field delta の相関 | 既知アクションと一貫変動＋≥2 run 再現 |
| Step3 関数意味（0x2920a0 順序／0x292d10 push／0x293d10 float→固定／0x25bc20・0x26da60 getter／0x290f30・0x297c60 accessor/スキャン） | 推測（静的解析） | 呼出文脈（引数・戻り値・consumer アドレス）の runtime 追跡 | 入出力が推測意味と整合＋consumer 状態と対応 |
| 位置候補 0x1E55E2C/34（P1）・0x1E5445C/64（P2 x 確定）・mirror 0x00A8xxxx | P2 x 軸確定・P1 軸未・mirror 大小関係未 | walk 方向別（E7 LEFT/E8 RIGHT）delta 符号＋mirror 対応 | 方向依存単調 delta＋mirror=round 対応（4 件確認拡張） |

**確定手順（共通）**: Step 4 アドレス級動的安全認（walk シナリオ・frame-tagged 入力・rdram dump diff・page 級スキャン）を継続。静的候補は接近移動で変動する位置状態ではないため、動的証拠（差分）で昇格する。

**判定基準**: 意味確定＝(a) 既知アクションと一貫変動（方向依存単調）＋(b) ≥2 run 再現＋(c) mirror/派生関係確認。未充足は「推測」維持・昇格しない。

## cross-machine portability 検証計画（2026-12-19・展望段階・実施なし）

**現状**: v5≡step2_Ph（同一 config・both 2P）移植・決定論的 heap・.114 cross-host identical（host copy・独立 instance でない）。**cross-machine（2 台コンソール／.104↔.114 独立 instance）は未検証**。

**前提条件**: 同一 exe/build（manifest 照合）・同一 asset/config・`PS2X_SCHED_DETERMINISTIC=1`・timing 非依存（frame 駆動）・録画プロセス非接触（.114 ホストゲート）。

**手順**: (1) machine A で battle run→semantic state dump＋state hash。(2) machine B で同一 config run→dump＋hash。(3) 両 hash＋semantic field 比較。(4) 不一致時: timing/CPU 依存か state 依存か config 依存かに切り分け（per-frame hash 系列の乖離 frame 特定）。

**判定基準**: 全 field＋state hash が machine 間一致＝portable（cross-machine 決定論性・D2 相当）。乖離＝not portable・乖離 frame と field を記録して原因（timing vs state vs config）を切り分け。

**失敗時切り分け**: 乖離が walk/入力同期窓に集中＝timing/同期依存；boot/初期化に集中＝config/heap 依存；battle 全体＝state 依存。各ケースで次の計装（per-frame hash・field dump）を追加して局別。
## portability 準備具体化と実施可能範囲の検証（2026-12-19・設計・実測は queue 待ち）

**具体化**: semantic state の住所は固定 gp 相対/絶対 rdram アドレス（entity 構造体 0x1e51440/0x1e5152c・record stride 236・固定テーブル 0x2FC500・field +0x2c/+0x30/+0x78/+0x80）＝host 側住所を state に含まないため機械非依存 by construction。検証手順 = (a) cross-machine state hash 一致（entry gate＋N=10 周期 checksum 実装後）・(b) cross-machine save/load（.104 dump → .114 load → hash 一致）・(c) rollback/resim cross-machine（同一 input stream で両機械の hash 系列一致）。

**実施可能範囲（既存証拠で検証済）**: LAN live .104↔.114 attempt 6 の gate MATCH 0xb7e8a4aed5564e3a（2026-12-16・entry gate）＝cross-machine entry state 一致は確認済。D3 PASS drift=0 は同一機械 evidence であり cross-machine の証拠ではない（区別して記録）。

**残（未実施・判断/queue 待ち）**: mid-battle cross-machine checksum（N=10 周期・実装後）・cross-machine save/load run（.114 ゲート＋.104 直列要）・rollback cross-machine。実施は .104 runner 直列と build 完了を前提に queue。
