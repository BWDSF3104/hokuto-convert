# 性能調査の計測場所 = .104 local（ユーザー決定）

**Date**: 2026-12-15
**Status**: 確定（ユーザー決定 2026-12-15・受領 07:59 UTC）

## 決定

新規の性能調査（perf-investigation・`docs/ai/tasks/2026-12-15-perf-investigation.md`）の計測場所は **.104 local（本端末）Release LTCG** とする（ユーザー決定 2026-12-15）。

## 理由

既存の steady 基準値（12.6-13.8ms/frame・.104 local 実測・追加74 h-run）と同じ機・同じ条件で直接比較し、改善幅を判定できるようにするため。.114 remote は決定論的でなく .104 steady 基準と比較不能で、「どれだけ改善したか」を判定できない。

## 旧規則との関係

AGENTS.md の「FPS 調査は local runner 禁止で、必ず `.114` remote job で処理する」（実行環境節＋R004 dispatch candidate loop 節）は、旧 FPS 調査線（決着済み・ツリーは `scratch/vendor_unified` へ統合）・R004 candidate loop の文脈の規則。今回の新規性能調査は例外として、ユーザー決定により `.104` local を計測する。AGENTS.md の規則文言は実態に合わせて整理済み（例外注記を追加・本 decision を参照）。

## 範囲と条件

- 範囲: 本性能調査（perf-investigation）に限る。その他の FPS/dispatch 調査は別途決定がない限り旧規則（`.114`）に従う。
- 判定は Release LTCG・dev exe 性能比較禁止。
- local runner は同時 1 本・他の run と直列化（競合させない）。
- 調査・計測用ビルドは dedicated 出力先＋manifest（判定用 exe を上書きしない・計測用変更を判定用 build へ混入させない）。
- 順序: item2（完了）→ 設定ファイル化（config-file）→ 本性能調査（ユーザー指示 2026-12-15 07:10）。