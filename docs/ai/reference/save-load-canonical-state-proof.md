# save/load の canonical state 保証（呼び出しグラフによる証明試行・2026-12-23・静的解析のみ）

`generator-level-pilot-verdict-branch.md` の「save/load の canonical state 保証は呼び出しグラフで証明する（stop・interrupt・error 経路を含む）」の検証。結論: **候補 2 件の閉包（候補＋4 callee＋caller `sub_001E01B0`）については全経路で materialize 後に呼ばれることが静的に示せる**。ただし C++ 例外 unwind と GGPO コアの callback 順序の 2 点は静的解析では証明できず、未証明として明記する。

## 1. save/load の呼び出し元

- 生成コード（17 parts）は `saveState`/`loadState`/`ggpoSession` を **1 件も参照しない**（grep 0 件）。ゲスト実行から save/load へ直接到達する経路はない。
- save/load は host 側 callback のみ: `ggpoSession_saveState`/`ggpoSession_loadState`（`ggpo_session.cpp:396,403`）→ `Ps2GgpoSession::onSaveGameState`（`:1157`）／`onLoadGameState`（`:1484` 以降）→ `_runtime.saveState`／`saveStateDelta`／`loadState`／`loadStateDelta`／`loadStateBaseDiff`。
- GGPO コアは `advance_frame`（`onAdvanceFrame` → `_runtime.step`、`ggpo_session.cpp:1742`）とは別 callback として save/load を発行する。step は同期的に `EeScheduler::run()` を終えてから返るため、save/load はゲスト関数実行の途中には入らない。**ただし「GGPO コアが advance と save/load をインターリーブしない」という順序保証自体はこのリポジトリのコードから証明できず、GGPO コア契約への依存として残る**（未証明①）。
- 診断用 self-test（`ps2_runtime.cpp:7923,8003` の `saveState`/`loadState`）も step 間・host 側のみ。
- canonical な ctx の置き場所は `EeScheduler` のスレッド context（`running->activeContext()`、`EeScheduler.cpp:1400`）であり、生成関数はその参照を受け取る。`saveStateRemainder`（`ps2_runtime.cpp:7078`）が `m_eeScheduler->saveState(out.scheduler)`、復元側（`:7253`）が `loadState` を呼ぶため、save/load は常にスレッド context 全体（`EeScheduler.cpp:708` の `ts.context = item.context`）を対象にする。

## 2. 生成コードの脱出経路と materialize

候補閉包の外部 `runtime->*` 呼び出し集合は `{dispatchGuestBranch, eeCheckpointDue, isStopRequested}` のみである（`check_candidate_dispatch.py`／`check_one_func.py` で全関数を確認）。`handleSyscall`・`SignalException`・`Load*`/`Store*`・`clearLLBit`・`vu0StartMicroProgram` は閉包内から到達しない。

| 脱出経路 | materialize 後の呼び出し | 証拠 |
|---|---|---|
| 通常 `return;`（候補 2 件ずつ） | return 直前に全量 spill＋`ctx->pc = pc_local` | `eeCheckpointDue`／`isStopRequested \|\| pc==0` ガードの return、direct call 後 `pc != 期待値` の return、JR `$ra` の return のみ。現行 ctx モデルでは `ctx->pc` を命令ごとに更新済みのため正本性は自明。pilot では return 挿入点の全数確認（候補は 2 件）でカバー |
| dispatch（候補は各 1 箇所、STRICT 有効時のみ） | dispatch 前に `ctx->pc` 同期＋spill | `dispatchGuestBranch` は `ctx->pc = targetPc`（`ps2_runtime.cpp:1985`）と checkpointDue 早期 return（`:2321`）・返値後の `ctx->pc` 読み取り（`:3186-3194`）しか ctx に触らない。dispatch 後の再入は entry `switch (ctx->pc)` で `pc_local` を初期化する設計 |
| stop／checkpoint | `eeCheckpointDue`／`isStopRequested` は純クエリ | `EeScheduler::checkpointDue`（`EeScheduler.cpp:1805-1882`）は cycle 進行・IOP flush・フラグ設定のみで ctx を書かない。`isStopRequested`（`ps2_runtime.cpp:4350`）は atomic 読取のみ。return を誘発した場合は通常 return 経路で materialize |
| interrupt | 生成コード内に独立した interrupt 境界はない | 生成関数は `EeScheduler::run()` ループ（`EeScheduler.cpp:1624,1637,1663`）と `dispatchGuestBranch`（`ps2_runtime.cpp:3147`）の 2 か所からのみ呼ばれ、どちらも呼び出し前に `checkpointDue` を検査する。割り込み（invocation）は関数実行の合間にだけ処理される |
| direct call（候補→4 callee、caller→候補） | call 前 live-out spill、後全量 reload | callee は entry `switch (ctx->pc)`、caller は call 後に `ctx->pc` を検査する（例 `ps2_recompiled_functions_part_007.cpp:26270-26274`）。現行モデルでは call 前後とも ctx が正本 |
| error（handler 経由） | 閉包内では発生しない | 候補閉包に handler 呼び出しが無い（上記外部 call 集合）。一般設計では handler 前全量 spill（`materialize-boundary-inventory.md`）が要る — 候補 pilot では不要だが、対象拡大時は必須 |
| host callback | 閉包内では発生しない | GS vsync 等の host callback は scheduler の invocation として関数実行の合間に処理される。生成コードの host 呼び出しは上記 3 種のみ |

## 3. delta load の中間状態

`loadStateDelta`／`loadStateBaseDiff`（`applyRemainder=false`、`ggpo_session.cpp:1554-1558`）は rdram ページ＋IOP のみを復元し scheduler context には触れないが、チェーンの最初に全量 `loadState`（`:1517`）が context を canonical に復元してから連鎖するため、中間状態でも ctx は正しい。最終フレームの load は全量 remainder を適用する。

## 4. 未証明の経路（明記）

1. **C++ 例外 unwind**: 生成関数が例外を投げると return 挿入点の spill が走らず shadow が失われる。`EeDispatcherTransfer` は `EeScheduler.cpp` 内（2142, 2431, 2853, 2873, 3510）のみで投げられ、候補閉包から到達可能な `runtime->*` には投げ元がないが、確保失敗（`bad_alloc` 等）や将来の handler 追加は静的には除外できない。pilot では harness/verify の mismatch=0 で実証し、生成器設計では「例外は生成関数境界を越えない」ことを前提条件として明記する。
2. **GGPO コアの callback 順序**: 上記 §1 のとおり、advance と save/load の非インターリーブは GGPO コア契約への依存で、このリポジトリの静的解析では証明できない。
3. **HI/LO・FPU**: pilot の shadow は GPR＋`pc_local` のみで、HI/LO・`ctx->f[]` は ctx のままである（`gpr-liveness-design.md`）。これらは現行モデルと同一の置き場所なので canonical 保証に影響しない。
