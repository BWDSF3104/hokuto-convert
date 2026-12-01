# 2026-12-01 Review local build memory判定: 114移行保留

**Superseded by**: `docs/ai/decisions/2026-12-01-local-review-build-stop-threshold-relaxed.md`

## 背景
ユーザー指示: メモリ不足が原因なら `192.168.2.114` にビルドさせる。

## 実測（2026-12-01 17:01 JST）
- local Review stub build: `review_giant_stub_build_1`, `bgp_230944bfb0010vez5S0XbBHD4q`, status running。
- cl PID `13436`: CPU `1209.41s`, WorkingSet `441,622,528` bytes, Private `719,044,608` bytes。
- local FreePhysicalMemory: `7,590 MB` / Total `65,470 MB`。
- obj progress: `scratch/build/PS2Recomp_review/ps2xRuntime/ps2EntryRunner.dir/Release` に `17:01:06`〜`17:01:09` の obj 生成継続。
- remote FPS gate `fps_remote_gate_host_fps_1000_1`: 16:44 から state=building で稼働中。

## 判断
- 現行 Review stub build はメモリ不足による停止ではない。`.114` へ移行しない。
- 旧 giant/split 失敗は巨大 switch 単一 translation unit の compiler complexity が主因候補。OOM/C1001/C1060/cl abort logは未取得。
- `.114` は FPS remote gate 稼働中のため、Review remote build は現在のFPS測定と競合させない。

## 移行条件
- Review local build が `cl` private 5GB超 + obj 5分無更新 + FreePhysicalMemory 2GB未満、または明示的 compiler OOM/abort を出したら、local build停止後 `.114` remote Review build候補として投げる。
