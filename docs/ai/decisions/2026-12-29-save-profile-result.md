# saveState 内訳測定結果（2026-12-29）

**Date**: 2026-12-29
**exe**: 計装入り Release LTCG（`scratch/build/prof_release/ps2EntryRunner.exe`）。`PS2X_SAVE_PROFILE=1`。GGPO loopback・VS2P・StateLoadAt 4200・target 14000・FrameDelay 8。exit 0・loop end frames=14000 inBattle=1。

## 実測

- saveFull n=239 avg_us=3062（32MB rdram コピー支配）。
- saveDelta n=7392 avg_us=225（dirty_avg_us=136・remainder_avg_us=89・dirtyPages_avg=216）。
- remainder sections us/save: scratchpad=1・iopRam=0・gsVram=0・gsRegs=0・eeTimers=0・tlb=0・ioRegisters=1・vuCodeData=4・codeRegions=0・rngCpuHeap=0・transient=0・rpcSifAudio=3・vuInterpreter=23・iopSubsystem=47・scheduler=9。
- battle window: saves=212（delta=205・full=7）・remainder us/save: iopSubsystem=64・vuInterpreter=23・scheduler=10・vuCodeData=5・ioRegisters=2・rpcSifAudio=3。

## 判定

- saveState の支配項は **rdram dirty-page コピー（136µs）** と **remainder（89µs）**。remainder 内では iopSubsystem（47-64µs）と vuInterpreter（23µs）が最大で、いずれも 100µs 基準未達。
- spu2.ram skip probe は saveState p50 で最大 -52µs（前回測定）。remainder の iopSubsystem（47-64µs）も単独では 100µs 未達。
- 100µs 以上の改善が見込めるのは dirty-page コピー（136µs）の削減のみだが、delta エンコーディングで既に最適化済み。次候補としては **load の peer-wait 除外**（候補 3）に移る。
- 既定化・性能主張更新は行わない。
