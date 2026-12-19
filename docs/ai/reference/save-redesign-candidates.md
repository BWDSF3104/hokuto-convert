# save 根本的に安くする設計調査（候補評価・probe 計画）（2026-12-17）

状態: **調査＋設計（コード変更なし・run なし・probe 計画のみ）・採用・既定化はユーザー判断**
作成: 2026-12-17（ユーザー指示・stall 検証 Phase 1〜4 と並行の調査・設計のみ）
タスク: `docs/ai/tasks/2026-12-17-save-redesign-investigation.md`
材料: `tasks/2026-12-16-perf-shortfall-candidates.md`（カウンタ実測・REMAINDER_PROF・rmd 系列）／`reference/ac-style-perf-candidates-investigation.md`（候補1-4 設計）／`reference/perf-candidates-beyond-c1.md`（§効果推定と採用確度 2026-12-17 更新）／`reference/ggpo-rollback-design.md`（Overhead A/B）／`tasks/2026-12-17-stall-vulnerability-investigation.md`（stall 機構）／`tasks/2026-12-15-perf-investigation.md`（run7 step 分解・run8b C3 917us・item2 v3 baseline・C1 adopted）

## 結論（1 行）

save 単体 ≤0.5ms/frame は **f-1（owned transition flag）＋e-1（spu2.ram 省略）＋e-2（iop.ram ページ差分化）の組合せ＋N=60 または a（CoW）で境界的に到達可能**（~380-400us/F 試算）だが、**depth 3／7 の予算（step+save ≤4／2ms）は save 設計単独では到達不可** — step 6.25ms が硬い律速で、**save をゼロにしても depth 1 が上限**（(D+1)×6.25 ≤16.67 → D ≤1.66）。最初に probe すべき 1 件は **f-1**。

## 1. save 費用の現行内訳（最新実測で確定）

### 1.1 per-frame 構成（本番・N=10 delta 主体・現行 exe vendor dc20313・battle 区間）

| 成分 | バイト | コスト | basis |
|---|---|---|---|
| step | — | **6249us/F** | C1 adopted 後 battle avg（perf task pre 計測1・OFF 6963 → C1 実効 -714us） |
| **save 合計** | — | **1208〜1235us/F** | r3 n10 s1/s2（1216.5/1208.4）・rmd_ctl A/B（ON 1234.8/1233.5・OFF 1197.0/1199.6） |
| ├ saveDelta（~873-879us × ~0.92 save/F →  amortized 807.6us/F） | | | r3 n10_s1: 15158×879us |
| │├ rdram dirty copy | 0.75MB（183p×4KB） | ~123us/save | pre 計測2（exclusive・dirty 123us/183p・max 4310） |
| │├ remainder copy | **6.307MB** | **~680us/save**（iopSubsystem 90%） | REMAINDER_PROF（m1=m2 一致）＋r3 save-prof（iopSubsystem 680us） |
| ││├ iop.ram | 2.000MB | 〜200us（iopSubsystem 内訳試算 ~85-113us/MB） | volatile（changed_frames 2999/3000） |
| ││├ iop.owned | 2.000MB | 〜200us | **static（changed_frames 0/3000）** — f-1 の標的 |
| ││├ iop.spu2.ram | 2.000MB | 〜200us | volatile（2975/3000）— e-1 の標的 |
| ││└ metadataSectors/sio2/scratch 他 | ~0.3MB | 小 | static 主体 |
| │└ collect/metadata/alloc | — | 〜76us | dirty bitmap 収集＋metadata（alloc/sync は無視できる: ring warm slot 再利用・single executor・no locks・コード照合済） |
| ├ saveFull（~3997-4046us × ~0.102 save/F → amortized 408.6us/F） | | | r3 n10_s1: 1687×3997us |
| │├ rdram full copy | 32MB | ~3.2-3.3ms（implied ~9.9GB/s） | saveFull 3997 − remainder 680 − misc |
| │└ remainder | 6.307MB | ~680us | full も remainder 込み |
| checksum（rdram hash） | 32MB | 2413-2451us（**診断 run のみ**・ObsChecksum ON） | r3 n10・**本番は遅延化され実質ゼロ**（ggpo_session.cpp:951-955・synctest のみ full coverage） |
| load | — | N=10 avg 6114-6656us・N=60 max 38-53ms spike | loadN 53-190（run 間 variance 劇的） |

**steady 合算**: step 6.25＋save 1.22 ≈ **7.47ms**＋その他 ~0.9ms（未プロファイル）≈ ユーザー背景「steady ~8.4ms/frame」— item2 v3 steady **9.6ms**（pre-C1・checksum 遅延化）− C1 adopted 0.95 ≈ **8.65ms** の推定整合（8.4 の正確な出典はユーザー見積り・§1.4）。

### 1.2 state サイズ（一般基準との差）

- delta entry **~7.057MB**（remainder 6.307＋dirty 0.75）／ring: N=10 ~0.44GB・N=60 ~0.88GB（delta entry basis の推算）。
- 一般 rollback 格ゲーは state **10〜50KB** → 現行は **MB 級（~100-700 倍）**。
- 注: ring 推算は理論値 — **実測 WorkingSet では remainder delta ON/OFF で常駐メモリ削減≈0**（slot buffer 永続・N=60 ON 2.28GB 対 OFF 2.25GB）。メモリ削減を挙げる候補は「entry サイズ減」と「実resident減」を区別して記録する。

### 1.3 目標予算の到達性（burst モデル: (D+1)×(step+save) ≤16.67ms）

一般基準の検証: depth 7 → step+save ≤16.67/8=**2.08ms**（「~2ms 以下」）／depth 3 → ≤16.67/4=**4.17ms**（「~4ms 以下」）— モデルはユーザー背景と整合。

| 目標 | 現行（7.47ms） | 必要値 | 到達性 |
|---|---|---|---|
| 現行の depth 上限 | D=1: 2×7.47=14.9ms ✓（ぎり）・D=2: 3×7.47=22.4ms ✗ | — | 「depth 1 がやっと予算内」と一致 |
| **save 単体 ≤0.5ms** | 1.22ms | -0.72ms | **組合せで境界的到達可**: f-1（-~0.18）＋e-1（-~0.18）＋e-2（-~0.10〜0.16）→ remainder ~155-255us/save → delta ~325us/F・full amortized ~355us/F（N=10）＝~680us/F で未達 → **N=60（amortized 58us/F）または a（full 消滅）で ~380-400us/F ✓**。単一候補または 2 件組合せでは不足 |
| **step+save ≤4ms（depth 3）** | 7.47ms | step ≤3.5ms（save 0.5 前提・-44%） | **save 設計単独では到達不可**（step 律速） |
| **step+save ≤2ms（depth 7）** | 7.47ms | step ≤1.5ms（-75%） | 遠い（step 律速） |

### 1.4 ユーザー背景数値の検証注記（2026-12-17 更新: 出典解消）

- **「dirty tracking 自体の費用 ~0.9ms/frame」— 出源解消**: **C3 run8b A/B 実測 917us/frame**（~12% of step・PS2X_RDRAM_DIRTY=0: step 7831→6914us・pre-C1・guest 模擬一致（eeTimers call 数一致）で検証済・perf task C3 記録）。静的解析 basis: **~229K RDRAM write/frame × ~4ns/write**（ps2MarkRdramDirty static inline）≈ 917us。**rdram 全域 marking・delta-save 必須・OFF/弱体化不可・安全削減 >0.5ms 機構なし**（C3 棄却）。旧記録「marking ≈0」（Overhead A/B ratio 0.9871・ggpo-rollback-design §TIMING・2026-12-09 gap-impl 期の wall 計測）は別期・別構成の実測で、**run8b（ newer・統制済）が現行基準**。semantic 領域限定 marking（reference/approach-native-rethink-design.md §3.1）は scope 縮小であり delta-save 意味論の弱化ではない（C3 棄却と矛盾しない・別機構）。
- **「steady ~8.4ms/frame」— 推定整合に更新**: item2 v3 end-to-end steady **~9.6ms/frame**（pre-C1・checksum 遅延化確定・perf task baseline）− C1 adopted 0.95ms ≈ **8.65ms** ≈ 背景値 8.4（推定整合）。8.4 の正確な出典はユーザー見積りのまま（記録に明示なし・推測と明記）。
- **「saveState ~2ms 級」— 出源解消**: item2 v3 **save avg 2052us**（saveState 2027＋checksum 15・checksum 遅延化版・pre-#2a・2026-12-15 bbcc266）≈「2ms 級」＝**歴史的数値**（pre-#2a）。現行 exe（post-#2a+C1）実測は **1208-1235us/F**（§1.1）。旧記録「saveState copy ~1354us・save avg 3866=saveState+checksum」は checksum 遅延化前の記録（§1.1 checksum 行と整合）。

## 2. 候補評価（a〜g・各 6 項目）

> 効果推定の数値は §1.1 の実測 basis からの試算（probe 未実施のものは見積り）。**採用確度は記録上の評価であり、採用・既定化はユーザー判断**。

### a. ページ単位 copy-on-write／逆delta化（既存 write barrier 活用）

- **機構**: 書込時に旧ページを退避（write barrier hook）→ 周期的 full save（32MB copy）を不要化し、write 基準の任意 frame 復元を可能に。既存の marking hook（`PS2Memory::write8/16/32/64/128` rdram 分岐・storeScalar ×3 site・scratchpad→rdram DMA copy・`EeScheduler::writeGuestU32`・`PS2IopHostAdapter::writeGuest`）に「old page 退避（未退避なら）を隣接」する形で載る。VirtualProtect/VEH 方式（棄却済み・診断 TU 専用）とは別物（ac-style 候補4 で区別済）。
- **save 削減見込み**: full amortization **408.6us/F → ~0**（full save 自体が消える）。ただし **write barrier hook cost 未計測** — **~229K RDRAM write/frame**（run8b C3 静的解析・marking 実測 917us・~4ns/write basis）が既知 → hook が write 毎の分岐＋初書込 page の退避判断なら ~数-十数ns/op × 229K = **~0.7-2.3ms/F の可能性**（見積り・hook プロトタイプ未計測）→ **削減 408us 対 hook cost の損益分岐はコスト側寄りの可能性**（採用確度は低のまま・probe 価値 = hook cost 実測＋経路網羅性監査）。
- **load・resim への副作用**: chain 構造が base 基準→write 基準に**大改修**（候補#1 と干渉・onLoadGameState chain walk 再設計）。load 側は任意 frame 復元可能になるが、退避 page 管理（eviction・ring との統合）の設計が要る。
- **メモリ影響**: 旧 page 保持＝現行 ring と同オーダー（追加増なし見込み・base slot 縮小で相殺可能性）。厳密値は未設計。
- **実装規模**: **L-XL**（write barrier hook＋chain 構造変更＋retention 再設計）。
- **決定論リスク**: **中〜高**（書込経路の網羅性未確認 — 全 rdram 書込が writeGuest/writeGuestU32/memcpy 経由か・直接 pointer write 漏れなしの監査未実施・KI-42 同類の marking 漏れリスク。hook が state 透明である必要）。
- **採用確度**: **低**（hook cost 未計測・経路網羅性未確認・規模大）。ただし **full save 消滅という構造的価値**は高く、long-term 方向候補として probe 価値あり（write op count 計測＋hook cost プロトタイプ）。
- 出典: ac-style 候補4／ggpo-gap-impl build2（marking 経路の特定・網羅性修正記録）／perf task「候補#1 trade-off 静的解析」。

### b. 非同期 snapshot（ページ凍結＋別スレッドコピー）

- **機構**: snapshot 取得を別スレッドへオフロード（凍結 or CoW ページで整合性確保）。
- **save 削減見込み**: main thread の copy wall をオフロード → save 1.22ms/F → **~0.2ms/F 級**（worker 側 copy＋同期 overhead ~10-50us/F）。ただし **凍結なしで整合性を保つには CoW（=a に合流）または double buffer** が要る。
- **load・resim への副作用**: rollback load と async copy の race（generation handshake 要）。GGPO は frame 毎に state 即時利用を要求 → slot 準備遅延が load 失敗経路に直結。single executor 原則（「single executor・no locks」コード照合済）との緊張。
- **メモリ影響**: double buffer なら +1 slot 級（rdram 32MB＋）／凍結方式なら増なし。
- **実装規模**: **L-XL**（スレッド化＋凍結/CoW＋lifecycle＋ring race 処理）。
- **決定論リスク**: **中**（snapshot が整合なら結果は bit 同一 — 決定論ゲートで検証可。ただし race バグは desync 級）。
- **CPU コア前提**: .104 は multi-core だが 2 seat プロセス＋Strata＋録画と競合（bandwidth も共有）。.114 headless は空いているが perf 判定は .104 のみ。worker の実効性能は host 依存で不安定。
- **採用確度**: **低**（整合性工数が重い・benefit は a と重複・single executor 原則緊張・コア競合）。現時点で非推奨。
- 出典: perf task pre 計測2（single executor 照合）／AC 版方式調査（ac-style 背景）。

### c. save 頻度削減＋不足分は resim で補う（keyframe モデル）

- **機構**: 2〜3 frame に 1 回 save（delta）→ rollback 時は最寄 saved frame から余分に再実行。
- **save 削減見込み**: delta save 頻度 1/2 → save/F **半減（1.22→~0.61ms/F）**・1/3 → ~0.41。
- **load・resim への副作用**: rollback target が unsaved frame なら最寄 saved まで re-sim → 実効 depth +1〜2。resim 増 = RB rate × 追加 depth × step。実測 basis: RB event rate ~0.57%/frame（94 load/16496F）× +1 frame × 6.25ms ≈ **+0.036ms/F**（紙上では削減 0.6 に対し小）。**ただし障壁**: (1) GGPO ライブラリは frame 毎 save state を要求（hole = findState 失敗 = 安全 abort・wrapper の chain walk も連続性前提「delta chain gap」）→ **ライブラリ改変（keyframe semantics）が必須**（ソース入手済 `scratch/ggpo_build_test`・MIT だが NAT ホールパンチと改変範囲が重複）。(2) **stall 増幅**: oscillation 時（stall 脆弱性）に re-sim バーストが増え pacing 悪化 risk。(3) 乖離機構(i)（unfilled slot 消費・SUPPORTED）との相互作用。
- **メモリ影響**: saved frame 数減 → ring 圧縮（**メモリ削減方向**・N=10 ring 64 維持で可）。
- **実装規模**: **L**（GGPO ライブラリ改変＋wrapper chain 変更＋depth budget 再設計）。
- **決定論リスク**: **高**（re-sim semantics 変更・library 改変・(i) 機構との相互作用）。
- **採用確度**: **低**（紙上の損益分岐は有利だが library 改変必須＋stall 増幅＋決定論リスク高）。d（resim 中間 save 省略）と排他でないが、d の互換性判明后再評価。
- 出典: ac-style 候補4（chain 構造）／perf task（RB rate・chain walk・stall 三重反証）／backlog NAT 項目（ggpo ソース入手済）。

### d. resim 中の中間 save 省略（最終 frame と確定 frame のみ save）

- **機構**: rollback 再計算時（onAdvanceFrame・現行は re-sim 毎に onSaveGameState 再呼出 — 309 duplicate save 実測）に中間 frame の save を省略し、最終 frame と確定 frame のみ保存 → re-sim バーストを D×(step+save) → D×step に（depth 7: 52.3→43.75ms・**-8.6ms**）。
- **save 削減見込み**: 通常 frame の save は変わらないが、**re-sim バースト時の save コストが除去**（stall oscillation 時こそ効く）。定量は re-sim frame 数依存（gate run: 309 re-save/16496F → 通常時 ~0.02ms/F・storm 時大）。
- **load・resim への副作用**: **GGPO 要件との両立が未検証**（ユーザー指示の論点）。両立条件: (1) rollback target になり得る frame（[last_confirmed, current] 窓）は全 frame に saved state が必要、(2) re-sim 中間 frame が将来の rollback target にならないこと（窓外なら可）、(3) **delta chain の連続性**（base から target への chain walk が hole を許さない — 中間省略は chain gap を生み得る）。「最終 frame と確定 frame のみ save」がこの 3 条件を満たすかは **GGPO ライブラリソース解析（scratch/ggpo_build_test・コード変更不要）＋ itrace resim 行解析（既存データ・`scratch/itrace_104_a1_*`）で判定可能**。
- **メモリ影響**: 減（save 書き込み回数減・ring 保持減の可能性）。
- **実装規模**: **M**（save policy 変更＋chain 整合処理＋GGPO semantics 検証）。
- **決定論リスク**: **中〜高**（target frame semantics・chain 整合・(i) unfilled slot との相互作用 — re-sim state の ring 上書きは乖離 compound 経路として記録済（309 re-save）。省略が compound を減らす方向か増やす方向は未判定）。
- **採用確度**: **低**（互換性未検証・chain gap 障壁）ただし **probe コストが最安**（ライブラリソース読解＋既存 itrace データ解析のみ・build/run 不要）→ 並行 probe 候補。
- 出典: perf task「静的診断 #5（309 frame 再 save・re-sim compound 経路）」／itrace 弁別結果（resim 行）／ggpo_session.cpp chain walk（onLoadGameState:1062-1103）。

### e. state 自体の削減（spu2.ram 省略・gsVram・iop 系・意味的に不要な領域）

- **既達成**: gsVram=0（P1a clear）・iopRam=0（#2a adopt・dead buffer）— **これ以上の削減余地なし**。
- **e-1 spu2.ram（2MB）省略**: audio 専用（SPU2 のみ read/write・`iop_spu2.cpp:636-689`）・checksum 対象外（rdram のみ）・**SPU2 IRQ 影響はコード追跡で解決済＝影響なし**（checkIrq は core/voice 状態依存・`iop_spu2.cpp:497-509`）。**save ~0.2ms/save（~0.18ms/F）削減見込み**（memcpy ~10GB/s 試算）＋ring slot 除去時 **~128MB/instance 削減余地の上限**（ring 64×2MB・GameState 構造変更・大が前提・save のみ省略では ring 減らず）。**未確定 3 件**: 逆DMA 読戻し（spu2.ram→iop.ram 逆経路・`iop_spu2.cpp:636-662`）・libsd ゲスト drvの spu2.ram 内容読取→EE 書戻し経路（極低可能性）・音声 artifact＋fade/resync 設計（fade-out/in 推奨・未実装・聴取確認要）→ **probe 必須**。**【採用・既定 ON 2026-12-20 ユーザー決定・task 2026-12-19-native-first-audit-replan §6.3/§6.5: A/B PASS・決定論ゲート 3/3・step+save 12.062→11.441ms・切り戻し `PS2X_SPU2_RAM_SAVE_SKIP=0`・音声 artifact は rollback 後 glitch 許容として採用】**。
- **e-2 iop.ram（2MB）ページ単位差分化**: **省略不可は確定**（RPC/pad/IOP driver data が EE 対戦状態へ影響・ac-style 候補1 で確定済）→ ページ単位 dirty tracking（IopMemory write 経路の bitmap 新設計）で changed page のみ copy。iop.ram は volatile（changed_frames 2999/3000）だが **changed page 分布は未計測**（probe: IOP write の page 分布）。2MB→changed 分（~20-40% 試算）→ **~0.10-0.16ms/save 削減見込み**（試算・probe 次第）。marking 完全性は KI-42 同類リスク。
- **対象外（記録）**: cdvd.metadataSectors（boot 後 static・base-only capture は GameState レイアウト再設計要・工数大リスク高）／vu code/data（16KB・小）／structured section（合計 ~0.5MB 級・mutation 監査困難）。
- **state サイズへの効き**: delta entry 7.057MB → e-1+e-2+f-1 成功時 **~2.5-3.5MB**（rdram dirty 0.75＋remainder 減後）→ ring 推算も同比例減（実 resident は別途計測要・§1.2 注記）。
- **load・resim への副作用**: spu2.ram 省略は audio のみ乖離（rdram checksum 不変見込み・ゲートで検証）。iop.ram ページ差分化は marking 完全性が要（漏れ→stale→乖離）。
- **実装規模**: e-1 **M**（probe 計装＋save 除外＋音声 fade 設計＋ゲート）／e-2 **M**（IOP ページ bitmap 新設計＋marking 監査）。
- **決定論リスク**: e-1 **低〜中**（audio 乖離のみ期待・rdram checksum 不変ゲート・libsd 経路未確認）／e-2 **中**（marking 完全性 KI-42 同類）。
- **採用確度**: e-1 **低〜中**（IRQ 解決済＋audio 専用裏付け・ただし net 未計測＋未確定 3 件＋音声設計未実装 → probe 通過条件付）／e-2 **低**（page 分布未計測・marking リスク）。
- 出典: ac-style 候補1（設計・IRQ 解決・未確認一覧）／REMAINDER_PROF 計測（volatile/static 分類）／perf task「既定化判断への含意」。

### f. dirty 追跡の粒度細分化（remainder delta の skip 率を上げる）

- **f-1 owned transition flag（本命・最小変更）**: 現行は m_owned への全 RAM write で flag 設定（write8/16/32 が `m_owned[phys]=1`＋`m_ownedDirty=true` を無条件）→ skip は「save 間隔内に RAM write ゼロ」時のみ発火＝**希少**（remainder delta net≈0 の直接原因・Task 2 静的所見）。修正: **flag を実 bitmap 遷移（0→1 への変化）時のみ設定**（または content-version tracking・resim-safe 維持: flag は snapshot 一部で restore 追従＝設計済・`iop_memory.cpp:65-121`）。**変更規模 ~5-10 行**（flag 設定 site・mutation site カバーは静的確認済: write8/16/32＋alloc/fill＋reset 全 site が flag 設定・KI-42 風の見落しなし・Task 2）。**basis**: REMAINDER_PROF で owned は **changed_frames=0/3000**（battle 窓で static）→ transition flag なら skip 発火 ~100% 可能性 → **owned 2MB copy skip ≈ ~0.2ms/save ≈ 0.18ms/F**。
- **f-2 iop.ram ページ単位 bitmap**: e-2 と同一機構（IOP write のページ単位 dirty tracking）→ skip 率向上で iop.ram 2MB copy 削減。marking 完全性リスクは e-2 と共通。
- **相殺（marking コスト）— 両ケース併記（2026-12-17 出典更新）**: (1) **旧記録: rdram dirty marking ≈0**（Overhead A/B ratio 0.9871・ノイズ範囲・ggpo-rollback-design §TIMING・2026-12-09 gap-impl 期 wall 計測）→ marking 増はほぼ無相殺。(2) **背景値 ~0.9ms/frame — 出源解消: C3 run8b 実測 917us/frame**（rdram 全域 marking・delta-save 必須・pre-C1・§1.4）→ ページ単位細分化の相殺 large・f の net は大幅減。**どちらでも f-1 は owned 2MB のみ対象（rdram marking 経路の追加なし）なので相殺が小さい** — f-1 は rdram marking を増やさない（owned flag の設定条件変更のみ）。f-2 は IOP write 経路に新 marking を追加するため (2) が効く可能性 → probe で IOP marking コスト計測必須。
- **save 削減見込み**: f-1 **~0.18ms/F**（owned skip・REMAINDER_PROF basis）＋ f-2 **~0.09-0.15ms/F**（iop.ram page・試算）。
- **load・resim への副作用**: f-1 は load 側も減（chain 復元每 remainder restore が skip 対象分縮む・候補#1 の load 側増加 +0.058-0.081 を相殺する方向・remainder delta 設計 §6 記録）。resim-safe: flag は snapshot 一部→re-sim が同一 skip 決定を再現（設計済）。
- **メモリ影響**: delta entry -2MB（owned skip 発火時）→ ring 推算減（N10 0.44→~0.31GB 等）— **ただし実 resident 減は未確認**（previous 実測: entry 減は resident に現れず・§1.2 注記）。
- **実装規模**: f-1 **S**（~5-10 行）／f-2 **M**（IOP ページ bitmap 新設計）。
- **決定論リスク**: f-1 **低**（resim-safe 設計済・mutation site カバー静的確認済・ゲート OFF vs ON cross-run で実証可能）／f-2 **中**（marking 完全性 KI-42 同類）。
- **採用確度**: f-1 **中**（basis 最強: owned static 0/3000・変更最小・resim-safe 設計済・前回失敗原因（skip 希少）を直接修正。ただし skip 発火率と net は probe＋再計測で確認必須 — 前回見積り失敗の先例）／f-2 **低**（page 分布未計測・marking コスト相殺不確実）。
- **注意（既存決定との関係）**: f-1 は remainder delta 化の **skip 前提を変える**（非既定化決定 2026-12-17 の原因「skip 希少」の直接修正）。決定 itself（非既定化）は覆さない — owned skip の有効性再評価は **再計測＋ユーザー判断** が必要。
- 出典: perf task「Task 2: remainder delta 静的確認」（flag 設定 site・resim-safe 設計・修正案的記述）／REMAINDER_PROF（owned 0/3000）／ggpo-rollback-design §TIMING（marking ≈0）。

### g. 棄却済み案の再確認（棄却理由が現行条件でも成立するかのみ・成立なら対象外）

| 棄却案 | 棄却理由（記録） | 現行条件での再確認 | 対象 |
|---|---|---|---|
| 圧縮 | 損益分岐ロールバック率 ~14.5% で悪化 | **成立**: delta 0.75MB copy 123us に対し lz4 圧縮＋展開 CPU が割高（~0.3ms 級）／full 32MB は lz4 ~10-30ms vs memcpy 3.2ms で大幅悪化 | 対象外 |
| save 並列 memcpy | bandwidth bound・効果限定的 | **おおむね成立**: delta 0.75MB/123us は並列化便益 <~60us/F・full 32MB（implied ~9.9GB/s・bandwidth bound 近辺）は amortized 408us/F で #1（N=60→58us/F）または a（full 消滅）と重複し便益小。※#1/a 不採用時のみ full 並列化は fallback だが bandwidth 上限残る | 対象外（注記のみ） |
| チェックポイント間引き | 損益分岐 ~14.5% で悪化 | **判明度不明**: 14.5% の導出根拠が記録になし・現行 RB event rate ~0.57%/frame は該当下回る → 字面上は棄却理由が成立しないが、**実体は候補 c**（GGPO ライブラリ semantics 障壁）→ c に統合し単独再掲しない | c に統合 |
| 非タイマー割込み coalescing | ~0.04ms のみ | **成立**: 便益が小さいまま | 対象外 |
| EE/IOP 並列実行 | 決定論リスク（順序・single executor） | **成立**: single executor 原則＋D3 静的カバーのみ | 対象外 |
| dirty 粒度変更（kGuestDispatchCycles） | advanceEeTimers 呼び出し回数を減らさない・scheduling にのみ影響 | **f とは別物**: 当該棄却は checkpoint/dispatch 粒度（kGuestDispatchCycles=8）で、f（dirty tracking 粒度・rdram/iop の mark 条件）は当該棄却の射程外 → **f は対象**（区別を明記） | f は対象 |
| VirtualProtect 方式 | VEH ページフォルト コスト（診断 TU 専用） | **成立**: 本番の書込毎 VEH は非現実 | 対象外（a の write barrier 変形とは別物・ac-style 候補4 で区別済） |

## 3. step 側が律速として残る点＋save=0 時の depth 上限（item 4）

- **save=0 の上限計算**: burst モデル (D+1)×step ≤16.67ms・step 6.25ms → D+1 ≤2.667 → **D ≤1.66 → depth 1 が上限**（D=1: 2×6.25=12.5ms ✓／D=2: 3×6.25=18.75ms ✗）。**save を完全にゼロにしても depth 1 止まり** → depth 3〜7 は step 側対策なしには到達不可。
- **step 必要値**: depth 3（step+save ≤4.17ms・save 0.5 前提）→ step ≤**3.67ms**（現行比 -41%）／depth 7（≤2.08ms）→ step ≤**1.58ms**（-75%）。step 6.25ms は C1 adopted 後（OFF 6.963 → -714us）— さらに下げるには step レベルの施策（別タスク・本調査のスコープ外・note のみ）。
- **stall との関係（推測・未確定）**: burst 超過（16.67ms）→ frame 落ち → peer-wait → pacing oscillation（stall 機構）という連鎖は**推測**（stall 調査 Phase 3 が W vs R で定量化中・因果確定は Phase 3 結果待ち）。save/resim 削減は burst を縮め stall risk を下げる方向には働くが、steady fps 高速化とは別軸（perf-candidates §stall 対策の区別注記参照）。

## 4. 推奨順序と最初の probe 1 件

> 推奨順序は本調査の評価（効果×確度÷工数）であり、**採用・着手はユーザー判断**。候補の列挙順は推奨を意味しない（global 規約）への明示的な推奨として記録する。

1. **f-1 owned transition flag — 最初の probe**（推奨理由: 変更最小 ~5-10 行・basis 最強（owned static 0/3000 → skip ~100% 可能性・~0.18ms/F）・resim-safe 設計済（flag は snapshot 一部）・mutation site カバー静的確認済・前回 remainder delta 失敗原因（skip 希少）を直接修正・ゲートパターン既存（.114 OFF vs ON cross-run））。
2. **e-1 spu2.ram 省略 probe**（設計済・probe 計画済（ac-style 候補1: IRQ trace＋iop.ram 域別＋CD streaming）・~0.18ms/F＋128MB 上限・IRQ 影響解決済・未確定 3 件は probe＋A/B ゲートで確定）。
3. **d resim 中間 save 省略の互換性分析**（probe コスト最安: GGPO ライブラリソース読解（`scratch/ggpo_build_test`・コード変更不要）＋既存 itrace resim 行解析 — e-1 probe と並行可）。
4. **e-2 iop.ram ページ単位差分化**（probe: IOP write の page 分布＋marking コスト計測）。
5. **a CoW／逆delta化**（probe: rdram write op count/frame 計測＋hook cost プロトタイプ・long-term 方向・full save 消滅の構造的価値）。
6. **c keyframe モデル**（d の互換性判明后再評価・library 改変＋stall 増幅 risk）。
7. **b 非同期 snapshot**（現時点非推奨: benefit が a と重複・整合性工数最重・single executor 原則緊張）。

## 5. probe 計画（最初の 1 件 = f-1・詳細）

- **変更案（設計のみ・実装はユーザー判断後）**: `iop_memory.h` write8/16/32 の `m_ownedDirty=true` を「`m_owned[phys]` が 0→1 迁移の時のみ」へ変更（または content-version tracking）。~5-10 行・env ゲートは既存 `PS2X_REMAINDER_DELTA` を流用（f-1 は skip 条件の修正であり新機構ではない）。
- **検証（probe・実装承認後）**: (1) **skip 発火率計測** — 既存 REMAINDER_PROF 計装を転用（changed_frames/skip 発火 count・.114 m1/m2 pattern・battle 窓）。(2) **counter A/B** — .104・N=10 OFF vs ON（SAVE_PROFILE=1・clean run・save-side 削減 ~0.18ms/F の実測確認・load variance 対策に sample ≥2）。(3) **.114 決定論ゲート** — OFF vs ON cross-run 全点一致（rate 1.0・drift 0・entry hash 0x15adf9999b186a51 基準）＋selfcheck（DEBUG=1・chain 整合）。(4) **判定基準は事前固定**（skip 発火率 ≥80% かつ save 削減 ≥0.15ms/F かつゲート PASS → owned skip 有効と確定・net≈0 なら f-1 棄却）。
- **次 wave**: e-1 probe（ac-style 候補1 の最小検証方法どおり: IRQ trace＋A/B 決定論ゲート＋音声 artifact 聴取）／d 分析（GGPO ソース読解＋itrace 解析・コード変更不要）。
- **実装ゲート**: probe → 設計確定 → **ユーザー判断（採用・既定化・実装開始指示）** — 自己判断で進めない。

### 5.1 f-1 probe 具体手順・判定基準（2026-12-19 具体化・コード変更なし＝実行準備のみ）

**前提**: f-1 実装（~5-10 行・env `PS2X_REMAINDER_DELTA` 流用）はユーザー判断事項。以下は実装承認後の実行手順と判定基準の事前固定（code 変更なしで準備）。

**手順（charselect VS 2P 基準・.104）**:
1. **基準（OFF）**: 現行 charselect asset（`scratch/runs/vs2p/asset_charselect_vs2p_p2.bin`・StateLoadAt=4200）で `probe_battle_run.ps1 -ProbeMode off`（SAVE_PROFILE=1・inert baseline）を N=10。save avg・remainder skip 発火 count を REMAINDER_PROF から抽出。
2. ** treatment（ON）**: f-1 実装 exe（env ゲート ON）で同手順 N=10。
3. **skip 発火率**: REMAINDER_PROF の changed_frames/skip 発火 count を OFF/ON 比較（basis: owned static 0/3000 → ON で skip ~100% 期待）。
4. **決定論ゲート**: .114（または .104）OFF vs ON cross-run・`state_checksum_compare.py` 全点一致（rate 1.0・drift 0・entry hash 基準）＋selfcheck（chain 整合）。
5. **判定基準（事前固定）**: **skip 発火率 ≥80% かつ save 削減 ≥0.15ms/F かつ ゲート PASS → owned skip 有効確定（f-1 採用候補）**／net≈0（skip 発火しても save 削減なし）→ f-1 棄却。load variance 対策に sample ≥2・clean run。

**note**: f-1 は rdram marking を増やさない（owned flag 設定条件変更のみ）ため相殺が小さい（§4）。probe で IOP marking コストは f-2 の問題（f-1 対象外）。

## 6. 既存記録との関係

- **remainder delta 非既定化（decisions/2026-12-17-remainder-delta-not-default.md）**: f-1 はその原因（skip 希少・dirty flag 粒度）を修正する設計。決定 itself は覆さない — owned skip 有効性の再評価は再計測＋ユーザー判断。
- **候補#1（full base 間隔延長）**: a／c は #1 と chain 構造で干渉。#1 の既定化は再計測待ちのまま（perf-candidates §候補#1）。
- **stall 検証（Phase 1 実行中・Phase 3/4 待ち）**: F/A3 は崩壊防止であり steady fps 高速化ではない（perf-candidates §stall 対策）。本調査の save/resim 削減は burst を縮める方向で stall risk に働くが（推測・§3）、steady fps 律速は step 側（§3）。
- **弃却済み一覧（g）**: 再確認結果は §2-g。checkpoint 間引きは c に統合。
- **アプローチ根本見直し（`reference/approach-native-rethink-design.md`・2026-12-17）**: semantic state 抽出（同 doc §3）は save scope 縮小の別機構 — dirty marking 917us は rdram 全域 marking の費用で、semantic 領域限定 marking は scope 縮小（delta-save 意味論の弱化ではなく C3 棄却と矛盾しない・§1.4）。本 doc の save 側候補（f-1 等）は独立に有効・並行キュー可能。

## 関連

- `docs/ai/tasks/2026-12-17-save-redesign-investigation.md`（本調査の task・記録）
- `docs/ai/reference/perf-candidates-beyond-c1.md`（候補の効果推定と採用確度 2026-12-17 更新）
- `docs/ai/reference/ac-style-perf-candidates-investigation.md`（候補1-4 設計・spu2.ram 128MB 上限）
- `docs/ai/tasks/2026-12-16-perf-shortfall-candidates.md`（カウンタ実測・REMAINDER_PROF・stall 三重反証）
- `docs/ai/reference/ggpo-rollback-design.md`（Overhead A/B: marking ≈0 — 旧記録・現行基準は run8b C3 917us・§1.4）
- `docs/ai/reference/approach-native-rethink-design.md`（アプローチ根本見直し設計・semantic state 抽出/gate 移行/ソース管理/可読性）
- `docs/ai/decisions/2026-12-17-remainder-delta-not-default.md`（remainder delta 非既定化）
**実行脚本（準備・2026-12-19）**: docs/ai/tmp/f1_probe_run.ps1 -Mode on|off -Slug <slug>（SAVE_PROFILE＋REMAINDER_PROF 共通・REMAINDER_DELTA が f-1 ゲート・capture 4300/4500/5600＝VS 2P 画面証拠・charselect asset 4200・判定基準は §5.1 事前固定のまま）。**f-1 実装前提**（未実装状態での ON run は現行 skip 挙動＝f-1 でない）。実行タイミングは候補B A/B と競合しない slots（.104 直列）。

**f-1 実装記録（2026-12-19・env ゲート既定 OFF・probe run 進行中）**:
- **実装**: ps2xIOP/src/emulator/core/iop_memory.cpp（nested 18ecd51・main 同期 b42618・push 済）。markOwned／free site の m_ownedDirty = true を **bitmap 実遷移（0→1／1→0）時のみ**へ。env PS2X_REMAINDER_F1（既定 OFF・cached bool＝起動時確定・hot path 再 getenv なし）。PS2X_REMAINDER_DELTA は従来挙動維持（f-1 と DELTA の同時 ON で f-1 skip 発動）。
- **理由**: 無条件 dirty により同一値再書き込みが skip を恒常抑制（skip 発火ゼロ実測済み・owned static 0/3000）。遷移限定で owned static 区間の skip 発火 ~100% 期待（§4 basis）。
- **決定論影響**: guest 状態不変（skip は save payload の owned 2MB 除外のみ・restore は base bitmap 継承＝resim-safe 設計維持）。ゲート OFF = 現行挙動そのまま。
- **切り戻し**: PS2X_REMAINDER_F1 unset（= OFF）で即復元。コード分岐は cached bool のみ。
- **compile check**: dev 増分 compile-only PASS（2 回の修正：vector iterator→data()・const 非化）。
- **probe**: §5.1 手順どおり実行中（OFF baseline＝dev exe・ON＝DELTA+F1・dev exe -DevExe・capture 4300/4500/5600）。判定基準（skip ≥80% かつ save ≥0.15ms/F かつゲート PASS）は実行結果後に記録。**既定化はしない**。

**f-1 probe 訂正と再実行計画（2026-12-19 ユーザー訂正・アーケード run は判定不使用）**:
- **誤り**: 初回 f-1 run（1_base_dev1・pid 19092）は 1_probe_run.ps1 が online_battle_start.ps1 を直接呼び、state-load（PS2X_STATE_LOAD_AT/PATH）未設定のため起動 nav の START 連打がメニュー先頭の**アーケード**を選んだ。**判定不使用**・run は停止（background_build stop・killed=9・部分ログ保全）。
- **恒久対策（実装済）**: (1) 1_probe_run.ps1／dma_prof_run.ps1 を 	ools/run/probe_battle_run.ps1 経由へ修正（StateLoadAt 4200・charselect asset・-DevExe パススルー）。(2) probe_battle_run.ps1 既定 StateLoadPath を sset_charselect_vs2p_p2.bin・既定 StateLoadAt 4200 へ変更・「charselect sync＝VS 2P 証拠」コメントを実態（モードは state-load asset とメニュー選択で決まる・charselect sync は 2P キャラ選択同期機構）へ訂正・-DevExe switch 追加。(3) 棚卸し: tools/run 他は clean（online_seat_launch の StateLoadPath 既定 "" は明示指定用・check_ggpo_firewall はコメントのみ）／docs/ai/tmp の旧 asset 参照脚本（bracket2・bisect・c1b1・c2a・collapse_*・badge・lan2・charselect_divergent・csync_verify 等）は**完了済み past run の throwaway 記録**のため改変しない（gitignore 対象・歴史記録）。(4) runbook（semantic-evidence-probe-runbook）の asset 既定を charselect asset へ更新・旧 asset は過去 run 用と明記。
- **再実行**: VS 2P で f-1 OFF／ON を probe wrapper 経由で再実行（capture 4300/4500/5600＝PLAYER SELECT 画面証拠・判定は VS 2P 数値のみ使用）。
