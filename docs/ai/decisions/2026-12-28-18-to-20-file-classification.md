# 18日→20日の21ファイル差分分類

**Date**: 2026-12-28
**Range**: nested `b446f36..d09ce14`（19 commit・21ファイル・1281 insertions / 32 deletions）

## 分類

### 表示経路（step / dispatch / load trigger）

- `ps2xRuntime/src/main.cpp`（239行）: shutdown flush、CD registry sidecar（既定OFF）、IOP gate（既定OFF）、早期load pre-loop（loadAt==0のみ）、MC trigger（`PS2X_STATE_LOAD_AT=mc`のみ）、perf probe。
- `ps2xRuntime/src/lib/ps2_runtime.cpp`（72行）: dispatch fast mech（既定OFF）、f-1 transition flag（既定OFF）、`loadStateDelta` のapplyRemainder分離（load-chain既定OFF）。
- `ps2xRuntime/src/lib/Kernel/EeScheduler.cpp`（35行）: IOP gate（既定OFF）、perf probe。
- `ps2xRuntime/src/lib/ps2_memory.cpp`（61行）: f-1高速経路（既定OFF）、DMA prof（既定OFF）。
- `ps2xRuntime/src/lib/Kernel/Stubs/MemoryCard.cpp/.h`: MC read completion trigger（`mc`指定時のみ）。
- `ps2xRuntime/src/lib/Kernel/Stubs/Helpers/Support.h`（70行）: CD registry sidecar（既定OFF）。

### save/restore

- `ps2xIOP/src/emulator/core/iop_memory.cpp/.h`・`ps2xIOP/include/ps2x/iop/iop_state.h`: iop.ram page-diff（既定ON・両レバーOFFで検証済み）、page probe（既定OFF）。
- `ps2xIOP/src/emulator/core/iop_spu2.cpp`: SPU2 RAM save skip（既定ON・両レバーOFFで検証済み）、rollback fade（既定OFF）、audio probe（既定OFF）。
- `ps2xIOP/src/emulator/iop_emulator.cpp`: SPU2/audio probe（既定OFF）。
- `ps2xRuntime/src/runner/ggpo_session.cpp/.h`: load-chain final-remainder（既定OFF）、semantic load-check（既定OFF）、semantic fullCrc（既定OFF）、semantic capture（既定OFF）。
- `ps2xRuntime/src/runner/semantic_state.cpp/.h`: fullCrc/capture gate（既定OFF）。

### 生成物

- なし。`ps2xRecomp`・`ps2xAnalyzer` の変更なし。生成物はELF由来で、18日live生成物とd09ce14手書きコードの組み合わせはgenerator不変の範囲で成立する（`check_generated_origin.py` で検証）。

### その他（観測のみ）

- `ps2xRuntime/src/lib/ps2_frame_prof.cpp/.h`・`ps2xRuntime/include/ps2_runtime.h`・`ps2xRuntime/include/runtime/ee_scheduler.h`・`ps2xRuntime/include/runtime/ps2_memory.h`: perf probe計装（既定OFF・read-only）。

## both-off livegenでも黒い場合の次の切り分け（推測ではなく仮説）

**結果（2026-12-28）**: both-off livegen は表示正常だったため、以下 1〜4 の切り分けは不要となった。黒化要因は陳腐化した生成物（`CA416D12…`）で、live 生成物（`677606D4…`）で解消した。

1. **OFFゲートの見落とし**: 既定ON2件以外はpresence判定で未設定時OFFを確認済み。残る常時実行経路はshutdown flush（cerrのみ）とCD registry sidecar（既定OFF）で、表示経路に直接効く変更は確認されていない。
2. **OFFゲート内のrestore経路の副作用**: page-diff restore（`ramDirtyPages` 空時のlive RAM継承）やSPU2 skip restoreは、OFF時は従来経路に戻るはずだが、両レバーOFFでも黒い場合はこの仮説は否定される。
3. **commit bisect**: 中間commit（例 `4627461` IOP gate導入前後）でRelease LTCGをlive生成物でビルドし、両レバーOFF同条件で検証する。黒化が入るcommit区間を特定してから原因を追う。
4. **生成物**: livegenでも黒ければ生成物差異は原因でない。regen生成物との差異は既にliveで排除済み。
