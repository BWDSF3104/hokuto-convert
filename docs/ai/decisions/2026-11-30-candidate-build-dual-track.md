# Decision: candidate build を fast control track と PDB diagnostic track へ分離する

**Date**: 2026-11-30
**Status**: Accepted
**Priority**: クラッシュ調査最優先。FPS 最適化は低優先。
**Refined by**: `docs/ai/decisions/2026-11-30-parallel-crash-fps-relay.md` and `docs/ai/decisions/2026-11-30-remote-114-fps-local-crash-parallel-mapping.md` — low priority means local crash loop is not stopped, but FPS investigation advances in parallel on remote/vendor_fps.

## 背景

- `r020_pdb_diag68_candidate_24f680_build` は `scratch/build/PS2Recomp_release_pdb` で `58分26秒` かかった。
- 原因は candidate 変更自体ではなく、PDB diagnostic build の `/DEBUG:FULL` / `/MAP` / `/LTCG` と巨大 Unity compilation unit が重なっていること。
- 旧 candidate loop の fast build 例では `scratch/build/PS2Recomp` を使い、候補 apply 後のビルドが数分程度で完了していた。
- candidate 1 件ごとに 45〜60 分かかる運用は調査速度として受け入れられない。

## 決定

R004 candidate progression は次を既定にする:

1. **fast control build**: candidate apply 後の通常ビルドは `scratch/build/PS2Recomp` を使う。
   - PDB / MAP 生成を前提にしない。
   - 候補登録、dispatch 進行、missing target harvest、候補選別を速く回す。
   - この track の結果は「候補の選別と進行確認」にだけ使い、クラッシュ再現の最終判断には使わない。
2. **PDB diagnostic build**: WinDbg / WER / exception record / native stack が必要になるとき、または候補挙動を診断ビルドで確認する必要があるときにだけ `scratch/build/PS2Recomp_release_pdb` を使う。
   - candidate apply 済み scratch vendor を同じ状態へ保つ。
   - diagnostic 用途の成果物として EXE / PDB / MAP を保全する。
3. **candidate iteration ごとに PDB build を再実行しない**。
   - 候補を 1 件追加するたびに full PDB build を走らせない。
   - PDB track は候補が runtime-confirmed になり、クラッシュ再現または native 解析が必要と判断したときに構築する。

## FPS / 低性能診断の方針

- FPS ボトルネックはクラッシュ調査より低優先とする。
- 調査を速めるために GS 実処理、DMA / GIF / VIF、frame buffer 診断を無効化して runner を速める方針は取らない。
- 低 FPS 原因追跡より、crash cause 追跡と candidate progression を優先する。

## 安全条件

- 実行中 runner / build / log / artifacts を停止・変更・上書きしない。
- PDB build dir が実行中または runner 使用中のときは、fast build configure を開始しない。
- fast build の成果物を PDB diagnostic 成果物と同じ名前で上書きしない。
- fast build で AV が出たら、原因確定は PDB track へ引き継ぐ。

## 検証基準

- candidate iteration 用 fast build は、候補 apply 後の `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner` が数分程度で完了することを確認する。
- PDB diagnostic build は候補選別ではなく解析必要時だけ実行し、elapsed time を記録する。
- candidate apply / audit 状態は `python tools/analysis/r004/r004_candidate_isolation_apply.py --root . --mode audit` と `python tools/r004/audit_register_symbols.py --candidate <candidate-file>` で確認できることを維持する。
