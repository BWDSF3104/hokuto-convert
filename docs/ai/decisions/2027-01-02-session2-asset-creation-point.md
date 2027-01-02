# Session-2 asset creation point (2027-01-02)

.104 job stop is lifted (user correction).

Asset creation point: guest frame 18000, i.e. the
new-session start region under the new design
(battle end -> session close -> charselect-sync
resync barrier at frames 17381-17384 -> new
session, battle 2 entry 18023). Dumping at 18000
captures the pre-new-session state including the
record-manager lifecycle state accumulated during
battle 1, which is the suspected missing element
for the sema 10 signal stop at 29824.

Asset creation is one normal-speed pair run
(TargetFrames 18010, seat1 StateDumpAt 18000).
Diagnostics then load from frame 18000 instead of
replaying demo/title/battle 1. First check:
does the stall (sema 10 signal stop ~29824)
reproduce from the loaded asset? If not, the
missing element is itself the discriminating
evidence.
