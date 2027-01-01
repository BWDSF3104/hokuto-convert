# sub_001D5720 jalr spin mechanism (2027-01-02)

Static analysis of generated code
(ps2_recompiled_functions_part_007.cpp, sub_001D5720,
0x1d5720-0x1d5770):

- `a0` = handler index. Table base = 0x2E0000 - 0x73EC
  = 0x2D8C14; entry = table[a0 << 4]. Entry == 0 ->
  return.
- Gate: `v1 = [gp - 0x7BA4][+0xC4]`; gate == 0 ->
  return. Otherwise `jalr $a0` (0x1d5754), then return.
- The handler pointer in the spin is 0x1e1f10 /
  0x1e1f20 (word=0x03E00008, `jr $ra`, unregistered),
  so graceful-return returns immediately and the
  caller re-dispatches. The loop exits only when the
  gate flag `[gp-0x7BA4][+0xC4]` is cleared by
  another thread (the signaling/pump side).

## Candidate check
- 0x1e2150 and 0x1e2160 are already registered in
  generated code (`jr $ra` labels). The earlier
  candidate hypothesis does not match the observed
  targets; the observed targets are 0x1e1f10 /
  0x1e1f20.
- Registering 0x1e1f10/0x1e1f20 would only replace
  graceful-return with an identical `jr $ra` — pure
  symptom avoidance, and the spin would persist
  because the gate flag never clears. Prohibited.

## Fix direction
The root is the signaling thread that should clear
the gate flag not progressing (the known sema-pump /
main-thread-wait family, cf. 2026-12-04 main-run18
classification: sema4/sema10 wait). This is not a
single-line fix and not a generator-side stub
registration. Unblocking the signaling thread is a
separate investigation; until then, session-2 speed
cannot be restored and 40000-frame completion stays
unreached.

Unchecked: session-2 final state, 40000-frame
completion, physical controller.
