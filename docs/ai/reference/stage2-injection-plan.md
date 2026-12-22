# stage 2 投入計画（judge 判定後の順序表・2026-12-23）

前提: iop delta judge（nested `7d5f6b9`）の判定が PASS の場合に開始する。FAIL の場合は iop delta を取り消してから本計画に入る。live generated の現行 aggregate は `8f37a60d…`（fixed2 + `sub_0021D6F0`）。

## 投入順序表

| # | 関数 | part | exclusive share | reads/writes | direct | spills | 期待寄与（step） | 備考 |
|---:|---|---|---:|---:|---:|---:|---|---|
| 1 | `sub_0028DAA0_0x28daa0` | 014 | 未測定（静的のみ） | 616/240 | 0 | 0 | −20〜−80µs（推定） | spill 0・最も安全。preconvert PASS |
| 2 | `sub_0023C8A0_0x23c8a0` | 010 | 5.5/4.7% | 469/248 | 57 | 57 | −20〜−60µs（推定） | preconvert PASS |
| 3 | `sub_00239440_0x239440` | 010 | 7.2/6.8% | 1292/751 | 144 | 144 | −30〜−80µs（推定） | 23c8a0 採用前提の `staging_239440_next` で再変換・preconvert PASS・期待 aggregate `571073bd…`・direct 多数で効果不確実 |
| 4 | `sub_001F7AD0_0x1f7ad0` | 008 | 12.9/14.8% | 1097/744 | 144 | 144 | −40〜−120µs（推定） | 23c8a0 採用前提の `staging_1f7ad0_next` で再変換・preconvert PASS・期待 aggregate `0f5259aa…`。239440 投入後（live `571073bd…`）は part_010 のみ stale のため投入直前に現行 live から再構築して aggregate を再算出。verify ラッパー `stage2_1f7ad0_verify_114.ps1`（`GeneratedHash` 必須・.114 配置・SHA256 照合済み）・force-rebuild-part008-114・share 最大・direct 多数 |
| 予備 | `sub_001E3480_0x1e3480` | 007 | 22.8/20.9% | 29/15 | 4 | 4 | 数 µs（本体小） | 現行 live（`3bfc842d…`）から `staging_1e3480_current` 再変換・preconvert PASS・aggregate `6af11d09…`・絶対利得微小 |
| 予備 | `sub_002920A0_0x2920a0` | 014 | 9.5/9.6% | 17/7 | 0 | 0 | 数 µs（本体小） | 現行 live（`3bfc842d…`）から `staging_2920a0_current` 再変換・preconvert PASS・aggregate `26b2b0f2…`・絶対利得微小 |

予備 2 件の旧 staging（`staging_1e3480_next`／`staging_2920a0_next`・`5d362f5f…` ベース）は**廃止扱い**。

予備 2 件の投入準備は完了（2026-12-23）: force-rebuild profile `force-rebuild-part007-114`・`force-rebuild-part014-114`（live 150 件目まで push 済み）、verify ラッパー `stage2_1e3480_verify_114.ps1`・`stage2_2920a0_verify_114.ps1`（`GeneratedHash` 必須引数・投入時の実 aggregate を渡す・.114 配置・SHA256 照合済み）。予備 2 件の投入順は #3・#4 判定後（1e3480 → 2920a0）。旧 `staging_1e3480`/`staging_2920a0` は旧 live ベースのため廃止扱い。

全候補とも staging コピー上で `stage2_preconvert_check.ps1` 全 PASS・等価性 drift 0（`stage2-trial-audit-results.md`）。期待寄与は計画見積もりで、採用判定は judge step 実測のみ。

## 1 件ごとの固定ゲート順序

1. 投入前に現行 live part を `docs/ai/tmp/live_backup_<fn>_part_<NNN>.cpp` へ退避し、live generated へ変換済み part をコピー（1 件のみ）→ aggregate を記録。
2. `smoke_compile_part.ps1 -Part <NNN>` PASS。
3. dev precheck（`background_build.ps1 start` → `ninja_main_dev_noltcg.ps1 -Mode build`）PASS。
4. force-rebuild（`force-rebuild-part0NN-114`・stale object 削除）→ judge（`unified-release-ltcg-judge-114`）→ manifest（vendor/generated/flagcheck）確認。
5. harness delta（`rb-harness-114`）→ harness full（`rb-harness-full-114`）: exit 0・1200 frames・`first_mismatch_frame=-1`。
6. 2-seat verify（`unify-fixed-verify-114` 相当・VendorPrefix/GeneratedHash を投入版に更新した profile）→ `verify_battle_established.py`（両 seat `inBattle=1`）→ `checksum_seat_compare.py`（mismatch=0）→ step p50/p95 を現行ベースライン（4,183/4,837µs）と比較。

## 回帰時の取り消し手順

step 悪化・harness FAIL・決定論 mismatch のいずれかで取り消す:

```powershell
# 1. 投入前に退避した未変換 part を live generated へ復旧
Copy-Item -LiteralPath docs/ai/tmp/live_backup_<fn>_part_<NNN>.cpp -Destination scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_<NNN>.cpp -Force
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> 投入前の aggregate（8f37a60d… 等）を確認
# 2. stale object を削除してから judge
background_build_remote.ps1 -Slug force_rebuild_part<NNN> -Profile force-rebuild-part<NNN>-114 -Detached
background_build_remote.ps1 -Slug <fn>_revert_judge -Profile unified-release-ltcg-judge-114 -Detached
# 3. verify で step 復旧を確認し、棄却理由を stage2-trial-audit-results.md に記録する。
```

`sub_001F6290` の棄却（step 4,183→10,340µs・§6.161）と stale object 再利用の事例（§6.161・force-rebuild 必須）を踏まえ、spill 監査 PASS だけでは採用しない。

## 完了条件

- 6 件中、step 非悪化かつ全ゲート PASS のもののみ live に残す。
- 投入結果を task ファイルに §6.17x として記録し commit+push する。
- depth 4 残差（model (a) −1,176µs・model (b) −956µs）への寄与を `depth-budget-table.md` に実測で差し替える。
