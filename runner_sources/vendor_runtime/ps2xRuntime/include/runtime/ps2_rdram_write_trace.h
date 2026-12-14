#pragma once

#include <cstdint>

// KI-42 diagnostic (docs/ai/known-issues/KI-20261209-42-delta-marking-gap-boot-window.md):
// page-protected rdram write capture via a vectored exception handler. Identifies the
// writers that bypass the §14.1-A dirty-page marking inside the boot-window gap extent
// (the delta-save completeness gap: writes land in rdram but never reach the dirty
// bitmap, so saveStateDelta misses them and the reconstructed state diverges).
//
// Environment gate (default OFF — diagnostic opt-in, per the M4 gate rule):
//   PS2X_RDRAM_WRITE_TRACE=1                 enable capture
//   PS2X_RDRAM_WRITE_TRACE_RANGE=start-end  hex guest rdram offsets, inclusive-exclusive
//                                           (default 0x8d2000-0x91c000 = KI-42 gap extent)
//
// Mechanism: after the rdram allocation the page-aligned superset of the range is set
// PAGE_READONLY. A VEH handler catches write access violations, aggregates
// (guest page, RIP module offset) counts with a first-instruction snapshot, temporarily
// flips the page PAGE_READWRITE, single-steps (TF) the faulting store, and restores
// PAGE_READONLY. The aggregate table is dumped to stderr by ps2RdramWriteTraceDump()
// — call it before std::_Exit (which skips atexit handlers and destructors) — or by
// ps2RdramWriteTraceStop(). Symbolize RIP offsets offline against the linker /MAP
// output (generated recompiled-function names embed their guest address).
// Each entry also records the dirty-bitmap mark state at trap time (markedFirst= at the
// first trap, unmarked= count of traps where the page was not marked): entries with
// unmarked>0 are candidate writers that bypassed §14.1-A marking (the delta-completeness
// gap discriminator). Host paths that mark AFTER the write also show unmarked>0 — audit
// the stack-scan callers to tell them apart from never-marking writers.
//
// Caveats: diagnostic only and heavy (per-write trap + replay); a host thread writing
// the range concurrently with an in-flight replay may be missed (one pending-restore
// page); writes to the page-aligned sliver outside the exact range are replayed but
// not aggregated.
void ps2RdramWriteTraceStart(const uint8_t *rdramBase, uint64_t rdramSize);
void ps2RdramWriteTraceStop();
void ps2RdramWriteTraceDump();
// KI-42 phase correlation: the DELTA determinism test brackets the segment window
// (base vblank -> check vblank) so the capture isolates the divergent-window writes.
// ResetWindow() clears boot-era aggregates at the base snapshot; SetWindowActive(false)
// stops aggregation after the segment loop (speed-loop writes excluded). Page protection
// and store replay stay active regardless of the window flag (diagnostic only).
void ps2RdramWriteTraceResetWindow();
void ps2RdramWriteTraceSetWindowActive(bool active);
