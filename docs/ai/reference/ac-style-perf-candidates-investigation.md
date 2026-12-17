# AC版方式 leveraged Windows移植の強み 候補4件調査（採用可能性判定・設計のみ）

状態: **調査＋設計（コード変更なし・実装ゲート待ち・probe実装は主線区切り後の判断事項）・2026-12-17: 効果推定／採用確度の統合更新は `reference/perf-candidates-beyond-c1.md` §「候補の効果推定と採用確度（2026-12-17 現行実測更新）」を正（候補1 spu2.ram 128MB 上限明確化・候補4 の候補#1 basis 訂正を本ファイルへ反映済）**
作成: 2026-12-17（深夜監視モード追加調査・ユーザー指示 2026-12-17 00:53 JST・build 待ち並行）
背景: AC版（Atomiswave／Flycast Dojo GGPO）方式調査の結果、Windows移植の強み（北斗の拳専用に、対戦状態へ影響しない範囲を保存・復元から切り離せること）を活かす候補を4件選定。棄却済み一覧（圧縮／チェックポイント間引き／非タイマー割込みcoalescing／save並列memcpy／EE・IOP並列実行／dirty粒度変更／VirtualProtect方式）とは別物だが、採用可能性は未証明のものを含む。**未確認の仮説を確定と書かない**（各候補の「未確認」に分離）。
関連: 主線 `docs/ai/tasks/2026-12-16-perf-shortfall-candidates.md`（remainder delta化・候補#1）／`docs/ai/reference/divergence-mechanism-i-fix-design.md`（乖離機構(i)）／`docs/ai/decisions/2026-12-16-periodic-checksum-n10-design.md`（周期checksum N=10）。

---

## 候補1: IOP／SPU2の意味的切り離し（採用可能性の高い順・1位）

### 機構とコード証拠（確認済）

- **saveStateRemainder**（`ps2_runtime.cpp:6705+`）: remainder section を保存。volatile 4.000MB＝**iop.ram 2MB＋iop.spu2.ram 2MB**（毎frame変動・copy維持が既存判断・REMAINDER_PROF 計測値）。static 2.071MB（iop.owned 2MB中心）は remainder delta（dc20313）で delta entry skip 済。
- **iopRam ミラー = dead buffer**（`ps2_runtime.h:579/582`「never written by emulation」・`saveStateRemainder` で `out.iopRam.clear()`＝#2a adopt済・`ps2_runtime.cpp:6724-6731`）。**実 IOP RAM は iopState（`IopMemory::m_ram`）**。GameState.iopRam ミラーは常時ゼロ。
- **spu2.ram（`IopSpu2::m_ram`・2MB）の読み手・書き手 = SPU2 のみ**:
  - `startDma`（`iop_spu2.cpp:636-662`）: toSpu 時 `m_iopRam`(iop.ram)→`m_ram`(spu2.ram) DMA、逆は `m_ram`→`m_iopRam`。
  - `pullAdmaBlock`（`iop_spu2.cpp:664-689`）: ADMA audio sample を `m_iopRam`(iop.ram)→`core.inputLeft/Right` 読込→`m_ram`(spu2.ram) base 0x2000+ へ mirror。
  - **EE／IOPロジックは spu2.ram を読み返さない**（audio 出力専用）→ 対戦状態（EE rdram／IO）へ影響しない範囲。
- **iop.ram（`IopMemory::m_ram`・2MB）は多重使用**:
  - IOP CPU program/data（PCがiop.ramアドレス空間・`iop_emulator.cpp:442` `physicalAddress(cpu.pc)`）。
  - **RPCデータバッファ**（EE↔IOP転送・`iop_rpc.cpp:310/580` `m_memory.ram().data()+physical` の writeGuest/readGuest）。RPCの構造化state（servers/queue・`captureState`/`restoreState` `iop_rpc.cpp:32-56`）は別保存だが、**転送データはiop.ram経由**。
  - audioサンプル（SPU2 ADMAがiop.ramから読込・`iop_spu2.cpp:646-680`）。
  - SIO2/padバッファ（**正確なiop.ram内位置は未確認**・RPC経由でEEへ配送・input-line調査「IOPはpadを読むがEEへ配送しない」配送legのIOP側バッファと整合）。
  - → **iop.ram省略はRPC/pad/IOP driver state stale化→EE対戦状態（入力）へ影響→省略不可**（域限定省略は未確認・probe要）。
- **CD（iop.cdvd.metadataSectors）**: 構造化map（`iop_cdvd.cpp:417-462` captureState/restoreState・remainder section `ps2_runtime.cpp:6096`）。boot／ファイルアクセス用・battle中はRAMロード済と**推測**（**battle中のCD streaming有無は未確認**）。
- **checksum対象範囲**: state-checksum＝**rdramのみ**（`ggpo_session.cpp:57` `ggpoSessionRdramHash64`／`:180`「per-frame rdram state checksum」・productionは遅延化 `:951-955`「DEFERRED when no consumer needs it」・synctestのみfull coverage partsHash+rdram `:513`）。**iop.ram/spu2.ramはchecksum対象外**→省略してもchecksum範囲は不変。

### 採用可能性判定

- **spu2.ram（2MB）: 省略可（audio専用・EE非干渉）**。voice構造化state（cores: statx/transferAddress/adma/inputLeft/inputRight）は保存継続（user前提・small/structured）。
- **iop.ram（2MB）: 省略不可（RPC/pad/IOP dataがEE対戦状態へ影響）**。域限定省略はbattle中未使用域の特定が要り、probeなしには判断不能（未確認）。
- **音声側の扱い（spu2.ram 省略時）**: rollback 後 SPU2 サンプル buffer（spu2.ram）が stale 化→音声 glitch/divergence（stale サンプルは新規 ADMA データで上書きされるまで残留）。**SPU2 IRQ 影響はコード追跡で解決＝影響なし**（推奨節: checkIrq は core 状態依存・spu2.ram 内容非依存）。音声処理設計: (a) **fade-out/in** — rollback 時フェードアウト・resync 後フェードイン（stale グリッチ回避・簡易・ゲスト依存なし・**推奨**）。 (b) **iop.ram からの再充填** — SPU2 ADMA サンプル source は iop.ram（非省略・intact）で restore 後 ADMA 状態復元→次 update で spu2.ram を iop.ram から断続的再充填（ただし断続的・stale 残留は上書きまで・即時ではない）。 (c) **一時的グリッチ許容** — 新規 audio ストリームで段階 resync（netplay の rollback 音声グリッチは通常）。**未確認: 正確な音声 artifact＋fade の知覚要否（聴取確認要）**。
- **checksum除外範囲**: spu2.ram/iop.ramは元々checksum対象外（rdramのみ）→変更不要。ただしsaveから除外する場合、GameState／ring構造と hash coverage check（`tools/analysis/ggpo_hash_coverage_check.py` EXCLUDED_FIELDS・現行 remDeltaMask 除外済）の整合要。

### 期待改善量（数値・見積り・確定しない）

- volatile 4.000MB中 **spu2.ram 2MB省略→save copy ~2MB/save削減**。memcpy ~10GB/s試算で **~0.2ms/save**（iopSubsystem 0.63-0.69ms/save中の一部）。
- 正味ms/frameはsave頻度依存（delta毎frame・full毎N frame）→ **probe実測要（見積り・確定しない）**。
- 対比: remainder delta（dc20313）はiop.owned 2MBをdelta entry skip済（~2.07MB/entry削減・ring N10 0.44→0.31GB）。spu2.ram省略は別2MB（volatile・毎frame変動でdelta化不可）→ **ring memory削減は限定的**（spu2.ramは毎frame変動・省略でsave copy削減のみ・ring slot除去はGameState構造変更で別変更・大）。

### リスク

- **決定論**: spu2.ram 省略→rollback 時 SPU2 サンプル buffer 乖離（audio のみ）→**EE 対戦状態不変（rdram checksum 不変: spu2.ram は checksum 対象外・IRQ は core 状態依存で不変）**。決定論ゲート（rdram checksum rate 1.0／drift 0）は通過見込み。**SPU2 IRQ 影響はコード追跡で解決＝影響なし（checkIrq は core/voice 状態依存・spu2.ram 内容非依存）**。残る未確認＝libsd ゲストの spu2.ram 読取→EE 経路（極低可能性・A/B ゲートで確認）。
- **性能**: save copy ~0.2ms/save削減（見積り・正味はprobe要）。
- **メモリ**: spu2.ramはGameState／ring slotに残る（save除外だけではring memory削減せず）。ring slotからspu2.ram除去は別変更（GameState構造変更・大・ring 64slot×2MB＝**128MB/instance 削減余地の上限**・2026-12-17 明確化: save のみ省略では ring memory は削減しない）。

### 最小検証方法

- **trace probe（何を数えるか・env ゲート・run 条件・判定基準）**:
  - (1) spu2.ram 読み手・書き手 count（SPU2 以外が読むか・期待: SPU2 のみ）。
  - (2) **SPU2 IRQ 発火 probe** — `m_irqInfo`／`EventIrq` 発火 count（per-frame・battle 区間）。env ゲート `PS2X_SPU2_IRQ_TRACE=1`（既定 OFF・KI-46 buffered・ゼロ overhead）。run 条件: battle 窓（scene=2）・N=10・vs2p fight（既存 pattern）。**判定基準: spu2.ram 保存 ON/OFF で IRQ 発火が同一（core 状態駆動）かつ rdram checksum 不変 → spu2.ram 省略可（audio のみ）。IRQ または rdram が変化 → 省略不可**。
  - (3) iop.ram 域別使用（RPC/pad/CD/audio/IOP driver・battle 中 access count）→ 域限定省略の実現性。
  - (4) battle 中 CD streaming 有無。
  - **A/B 決定論ゲート（主確認・probe 補助）**: spu2.ram 保存 ON vs OFF cross-run（rdram checksum rate 1.0・drift 0・gate hash 一致・entry hash 0x15adf9999b186a51 基準）＋音声 artifact 確認（聴取）。ゲート通過＋rdram 不変 → spu2.ram 省略可を確定。**probe 実装自体は主線区切り後の判断事項（user 指示・切り分け）**。
- **run条件**: battle窓（scene=2）・N=10・vs2p fight（既存pattern）・probe env gate（既定OFF・ZERO overhead・KI-46 buffered）。
- **A/B設計**: env gate（例 `PS2X_SPU2_RAM_SAVE=0`）でspu2.ram save/restore省略→決定論ゲート（OFF vs ON cross-run全点一致・drift 0・checksum rate 1.0・gate hash一致・entry hash 0x15adf9999b186a51基準）＋音声artifact確認。
- **probe実装自体は主線区切り後の判断事項（user指示・切り分け）**。

### 推奨と理由

**【2026-12-17 補足調査・決定打解決】推奨は「spu2.ram（2MB）のみ省略」で、省略は可能（audio 単独乖離・対戦状態へ波及しない）です。理由は以下のためです。**
- (1) spu2.ram は audio 専用で EE／IOP は読まない（コード証拠: SPU2 のみ read/write・`iop_spu2.cpp:636-689`）。
- (2) **SPU2 IRQ（`checkIrq`／`checkIrqAll`・`iop_spu2.cpp:497-509`）は core/voice 状態（`core.irqAddress`／`transferAddress`／`attr`／`blockAddress`／`admaHalf`＝保存・復元対象）に依存し、spu2.ram（`m_ram` サンプルデータ）内容には依存しない**（checkIrq は `core.irqAddress` と start/count 距離判定・call site 444/546/657/689-690 いずれも状態アドレスを渡す）→ spu2.ram 省略は IRQ 挙動を変えない。
- (3) IRQ 配送は `m_irqInfo`→libsd（IOP 側 audio ドライバ・kIrq=9・`iop_spu2.cpp:256-259`「libsd's handler reads which core fired」）が読み取り、IOP CPU は spu2.ram 内容を直接読まない（SPU2 RAM は SPU2 内部・SPU2 DMA／レジスタ接口経由）。
- → spu2.ram 省略は audio サンプル乖離のみで、IRQ／IOP／EE 対戦状態へ波及しない。rdram checksum も不変（spu2.ram は checksum 対象外・rdram のみ）。
- **残る未確認: libsd ゲストドライバが spu2.ram 内容を SPU2 読取コマンド経由で読み EE へ書き戻す経路（audio ドライバであり可能性は極低だがゲストコード未追尾）** — 実装前に A/B 決定論ゲート（rdram checksum 不変）＋音声 artifact 確認で確定する。probe 実装は主線区切り後の判断事項。
- 推奨が変わる条件: **SPU2 IRQ 影響はコード追跡で解決＝影響なし（checkIrq は core 状態依存）**。A/B 決定論ゲート（rdram checksum 不変）＋libsd 読取経路確認で EE 影響が判明→spu2.ram 省略不可（候補1 全体不成立）。iop.ram 域限定省略が probe で現実的（battle 中未使用域.large）→域限定採用検討。
- iop.ram（2MB）は省略不可です（RPC/pad/IOP dataがEE対戦状態へ影響・コード証拠: `iop_rpc.cpp` writeGuest/readGuest経由・`iop_emulator.cpp` PCがiop.ram）。

---

## 候補2: dirtyページだけの増分hash（2位）

### 現状とコード証拠（確認済）

- **rdram dirty page tracking既存**: `rdramDirtyPages`（vector<uint32_t>・page index）＋`rdramDirtyData`（bytes・4096/page）（`ggpo_session.cpp:1010/1042-1048`・`state_dump.cpp:1040-1041/1098-1099`）。delta saveはdirty page index+data保存。
- 平均dirty **~0.75MB/frame＝~183 page**（0.75MB/4KB・task file「avg 183p×4KB≈750KB」記録）。
- 本番checksumは遅延化で実質ゼロ（`ggpo_session.cpp:951-955`）。周期checksum照合N=10は方針採用（`decisions/2026-12-16-periodic-checksum-n10-design`・平均~0.27ms/frame試算・実装は性能改善検証後＋高速hash併用）。
- **dirty marking path（rdramDirtyPages設定箇所）は未確認**（save使用は確認・marking pathは要調査・KI-42 battle-window dirty marking gap同根源）。

### 設計（増分hash）

- **毎frame desync検出をほぼ無償化**: rdram dirty page（~183 page/frame）のページ別hash更新＋合成。
- **hash配列保持**: page index→hash配列（rdram 32MB/4KB＝8192 page × 8B hash＝64KB・global or ring slotごと）。
- **rollback load時の戻し方**: (a)配列snapshot（per-save page hash配列保存・delta entry+64KB）or (b)dirty再計算（load後dirty page再hash・chain適用每）。tradeoff: (a) memory+64KB/save・(b) load cost再hash。
- **remainder側をhash対象に含める範囲と費用**: remainder（scratchpad/iop.ram/spu2.ram/GS regs等）もhash対象に含めるか。含めるならper-save remainder hash（small/structured・費用はremainder size依存）。
- **初期hashの作り方**: boot時（captureInitialState）全rdram（8192 page）hash→初期配列。battle entry時（entry-gate）で基準hash。

### 周期checksum＋高速hash案との費用比較（数値）

- **周期checksum N=10＋xxHash64**: 32MB hash ~1-3ms ÷10＝amortized **~0.1-0.3ms/frame**（decisions document）・検出遅延最大10frame＝~167ms。
- **増分hash（dirty pageのみ）**: ~183 page/frame × page hash（4KB×~10GB/s＝~0.4us/page）＝**~73us/frame**＋合成（8192 page配列増分合成）〜0.1ms/frame order→**毎frame検出可能（周期N=10の10倍頻度）で ~0.1-0.2ms/frame**（見積り）。
- **比較**: 増分hashは毎frame検出（N=10より10倍頻度）でコストは同order（~0.1-0.2ms/frame）。**置き換え可能か**: 増分hashは毎frame検出＋コスト同order→周期checksumの置き換え候補（高頻度検出）。ただしhash配列保持（64KB global/slot）＋rollback戻し（snapshot or 再計算）のmemory/load cost追加。

### リスク

- **決定論**: hash配列のrollback整合（load時正しく復元）破綻→誤検出／見逃し。**dirty marking pathの完全性（marking漏れ→hash更新漏れ→誤検出）—KI-42 battle-window dirty marking gap同根源リスク（未確認）**。
- **性能**: ~0.1-0.2ms/frame（見積り・marking path hook cost追加要）。
- **メモリ**: hash配列 64KB（global）or 64KB/slot（ring 64slot＝4MB）。rollback snapshotなら+64KB/save。

### 最小検証方法

- dirty marking path確認（rdramDirtyPages設定箇所grep）→marking完全性監査（KI-42監査 continuation）。
- 増分hash unit: dirty page更新＋合成の決定論性（同一state→同一hash）＋rollback復元整合。
- A/B: 増分hash ON vs 周期checksum N=10、検出率（人工desync注入）・コスト（FRAME_TIMING）比較。

### 推奨と理由

**推奨は「当面は周期checksum N=10（既設計）を優先し、増分hashは毎frame検出が必須になった場合の拡張」として留保です。理由は、周期N=10の検出遅延（~167ms）がGGPO予測上限（GGPO_MAX_PREDICTION_FRAMES=8）＋marginで伝播限定に十分であり、増分hashはdirty marking path完全性（KI-42同根源リスク・未確認）＋hash配列rollback設計のcomplexityが高いためです。**
- 推奨が変わる条件: 毎frame desync検出が必須になった場合（周期N=10の検出遅延では伝播し続ける）or marking完全性が実測で確認済→増分hash採用検討（置き換えではなく高頻度拡張）。

---

## 候補3: 適応入力遅延／rollback予算（3位）

### 現状とコード証拠（確認済）

- **_frameDelay**（`ggpo_session.cpp:335/448` `ggpo_set_frame_delay`・startSession引数）。**現在frame delay 2**（user文面・online_seat_launch.ps1／Launcher.cs frame_delay=2）。
- **GGPO_MAX_PREDICTION_FRAMES=8**（ggponet.h:34・task file記録）。prediction threshold 8。
- frameDelayはsession開始前に設定必須（`ggpo_session.cpp:447`「Frame delay must be set before the first ggpo_synchronize_input」design §12.4）。
- rollback depth budget: ringSlots-N+2（候補#1 task file記録・N=10 ring64 budget≥36／N=60 ring128 budget≥70）。

### 設計（適応入力遅延）

- **試合開始時点でping＋実測step+save費用から入力遅延を決定**:
  - ping計測: 接続時（GGPO sync or 接続系段）RTT測定（PingTester方式UDP ping or GGPO peer-stats・`logPeerStats`）。
  - step+save費用実測: 起動時or battle entry時のframe budget計測（step ~2.9ms＋save delta ~1.0ms＋remainder・実測）。
  - 入力遅延決定: delay ≥ ceil(ping/16.7ms)＋rollback予算margin。
- **試合中の動的変更は対象外（理由明記）**: frameDelay変更は `ggpo_set_frame_delay`・**片側変更はsync破綻**→双方同一delay必須・動的変更はprotocol拡張（再交渉）要→対象外。
- **ノートPC級（単核約2倍遅い条件付き換算）rollback深度予算**: step 2倍遅→rollback re-sim時間2倍→必要depth増（re-simが窓内に収まるようdelay増 or depth増）。単核2倍遅条件でframe budget 16.7ms→実効~8.3ms（60fps維持ならstep+save≤8.3ms必要・**未確認: 実測frame budget**）。rollback depth予算＝ringSlots-N+2をre-sim時間2倍で再計算。

### 関係（frame delay 2／prediction threshold 8）

- 現在delay 2: ping ~30-100ms（外部）→delay 2frame＝33msはping未満→prediction error/rollback増加（外部接続時）。delay増（例ping/16.7+margin）が要るが、delay増は入力応答遅延（体感）→tradeoff。
- prediction threshold 8: GGPO_MAX_PREDICTION_FRAMES=8はprediction上限。delay 2＋threshold 8→rollback窓。ノートPC級2倍遅でre-sim 8frame×2倍時間→窓内re-sim可能か（frame budget確認・未確認）。

### 期待改善量（数値）

- 適応delayは性能改善ではなく**接続品質（rollback頻度／体感）改善**。ping低い（LAN ~1-5ms）ならdelay 2十分・ping高い（外部30-100ms）ならdelay増でrollback減（が体感遅延増）。
- 数値: LAN delay 2（現行）十分。外部 delay≥ping/16.7+2（例ping 50ms→delay≥5）。ノートPC級2倍遅: re-sim予算確認要（未確認）。

### リスク

- **決定論**: delay決定は接続時計測依存→seat間delay不一致はsync破綻→両seat同一delay合意要（start時交渉）。
- **性能**: delay増は入力応答遅延（体感）→rollback減とtradeoff。
- **メモリ**: なし（delayは設定値）。

### 最小検証方法

- ping計測 unit: 接続時RTT測定（loopback／LAN・mock）。
- delay決定ロジック unit: ping＋step/save cost→delay計算（入力／出力テスト）。
- 統合: LAN 2seat delay自動決定→sync確立＋rollback頻度（peer-stats）確認。**外部はユーザー決定時期（実external接続なし・mock/loopbackのみ）**。

### 推奨と理由

**推奨は「接続系実装時に適応delay（start時ping＋step/save cost→delay決定・動的変更は両seat合意要のため対象外）を実装」です。理由は、外部接続（ping 30-100ms）で現行delay 2ではprediction error/rollback増加し体感・同期品質が落ちるため、start時計測でdelayを環境適応させる価値があるためです。動的変更は片側変更がsync破綻を招くため対象外（`ggpo_set_frame_delay`は双方同一値必須・再交渉はprotocol拡張要）。**
- 推奨が変わる条件: LAN中心運用（ping~1-5ms）ならdelay 2十分で適応delay不要。

---

## 候補4: rdram逆delta化（予備・最後・メモのみ・4位）

### 現状とコード証拠（確認済・実現可能性のみ・実装計画まで踏み込まない）

- **Flycast差分方式をページフォルトでなく既存write barrierで実装する場合の実現可能性のみメモ**（user指示）。
- **rdram write path（既存・write barrier候補）**:
  - `EeScheduler::writeGuestU32`（`EeScheduler.cpp:4174-4185` memcpy `m_rdram+physical`）— EE→rdram書込。
  - `PS2IopHostAdapter::writeGuest`（`ps2_iop_host.cpp:150-164` rdram書込・ps2TraceGuestRangeWrite）— IOP→EE書込。
  - `ps2_memory.cpp:1838-1845` scratchpad↔rdram memcpy。
  - DMA経路: writeGuest（IOP host）経由。
- 棄却済み「VirtualProtect方式」（`ps2_rdram_write_trace.cpp:4/188` VirtualProtect/VEH・Windows diagnostic TU）とは**別物**（user明示）。candidate 4はページフォルトでなく**既存write barrier**（writeGuest/writeGuestU32/memcpy経路hook）。
- **DMA／memcpy経路で上書き前に旧ページを退避できるか**: writeGuest/writeGuestU32はrdram書込の単一経路（memcpy `m_rdram+physical`）→**上書き前に旧ページ退避可能**（write barrier hookでold page save）。ただし**経路網羅性（全rdram書込がwriteGuest/memcpy経由か・直接pointer write漏れなし）は未確認**。

### side-table（base＋delta chain）設計への影響

- 現行side-table: base（full・毎N frame）＋delta chain（dirty page・毎frame）。逆delta化（old page退避）は「base+delta」ではなく「write前old page」を保持する方向→**chain構造変更**（base基準でなくwrite基準）。
- 影響: delta chain復元（`onLoadGameState` base+delta適用）の構造変更。候補#1（full base間隔延長）と干渉（base間隔vs write基準退避）。

### 候補#1との費用対効果比較

- **候補#1（full base間隔N=10→60）**: net **0.161-0.211ms/frame実測済**（`c1_counter_eval.py`・save側削減0.242-0.269－load側増加0.058-0.081・COVERS不足分0.12・margin+0.041-0.091）。memory +~0.4GB/instance（ring128）。**[2026-12-17 訂正]** 現行 exe（dc20313）再評価: #1 単独 2サンプル平均 **+0.080ms/F**（range +0.058..+0.102）**BELOW shortfall 0.12** →「COVERS 実測済・確実」は superseded（round2 exe＋load variance 大・単run net 信頼不可）。詳細: `reference/perf-candidates-beyond-c1.md` §効果推定と採用確度。
- **逆delta化（write barrier old page退避）**: save側delta化（dirty pageのみ・base間隔依存せず毎frame small）。ただしwrite barrier hook cost（全rdram書込のold page退避判断）＋memory（old page保持）。
- **費用対効果**: 候補#1は実測済（net 0.161-0.211ms/F・COVERS）で確実。逆delta化はwrite barrier cost＋memory増で、候補#1ほど明確な改善保証なし（**未証明**・user文面「採用可能性は未証明のものを含む」）。
- **メモのみ（user指示・実装計画まで踏み込まない）**: 逆delta化は実現可能性（write barrier hookでold page退避可能・経路網羅性は未確認）のみ。候補#1（実測済・確実）を優先し、逆delta化は候補#1で不足分埋まらない場合の拡張候補として留保。

### 推奨と理由

**推奨は「候補#1（full base間隔延長・実測済net 0.161-0.211ms/frame）を優先し、逆delta化はメモ留保（実装計画立たない）」です。理由は、候補#1がカウンタ実測で不足分0.12ms/frameをCOVERS（margin+0.041-0.091）済みで確実であるのに対し、逆delta化はwrite barrier hook cost＋old page memory増で改善が未証明（経路網羅性も未確認）のためです。[2026-12-17 訂正]「候補#1 COVERS 確実」は superseded（現行 exe 2サンプル +0.080 BELOW・stall 修正後再計測要）→ 候補#1 優先の前提（不足分を確実にカバー）は崩れた。逆delta化はメモ留保のまま（改善未証明・採用確度低）。判断はユーザー判断のまま。**
- 推奨が変わる条件: 候補#1で性能不足が残る＋write barrier経路網羅性が実測で確認→逆delta化実現性検討（メモから設計へ）。

---

## 共通: 未確認一覧（確定と書かない・probe／実測で確定）

1. **候補1**: **SPU2 IRQ（checkIrqAll）影響はコード追跡で解決＝影響なし（core/voice 状態依存・spu2.ram 内容非依存・`iop_spu2.cpp:497-509`・2026-12-17 補足調査）**。残る未確認: libsd ゲストドライバの spu2.ram 内容読取→EE 書戻し経路（極低可能性・A/B 決定論ゲートで確認）。SIO2/pad バッファの iop.ram 内正確位置。battle 中 CD streaming 有無。iop.ram 域限定省略の現実性（battle 中未使用域）。spu2.ram 省略時の正確な音声 artifact＋fade/resync 設計（推奨 fade-out/in）。save copy 削減の正味 ms/frame（probe 実測要）。
2. **候補2**: dirty marking path（rdramDirtyPages設定箇所）の完全性（KI-42 battle-window dirty marking gap同根源）。hash配列rollback整合設計。増分hashの正コスト（marking hook追加）。
3. **候補3**: 外部ping実測（ユーザー決定時期・実external接続なし）。ノートPC級2倍遅条件のstep+save実測（frame budget）。両seat delay合意protocol（動的変更対象外の検証）。
4. **候補4**: rdram書込経路の網羅性（全書込がwriteGuest/memcpy経由か・直接pointer write漏れ）。write barrier hook cost。side-table構造変更影響。

## 位置づけ（別トラック・主線との関係）

- 本調査は**設計のみ**（コード変更なし・probe実装は主線区切り後の判断事項・user指示・runner/vendorコード変更なし）。
- 4候補はmainline優先順位でremainder delta検証(1)の後に接続（候補1＝remainder系の意味的切り離し・候補2＝checksum検出・候補3＝接続系実装時・候補4＝候補#1拡張留保）。
- 棄却済み一覧（圧縮／チェックポイント間引き／非タイマー割込みcoalescing／save並列memcpy／EE・IOP並列実行／dirty粒度変更／VirtualProtect方式）とは別物（user明示）。
- **採用可能性は未証明を含む**（候補1 spu2.ram IRQ未確認・候補4 経路網羅性未確認等）。実装は実装ゲート待ち＋主線区切り後。
- remainder既定化と候補#1既定化／形態はユーザー再判断事項のまま（自己判断で既定化しない・user指示）。
