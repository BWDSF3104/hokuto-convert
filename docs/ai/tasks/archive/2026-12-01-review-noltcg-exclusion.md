# Review開発ビルドのLTCG非依存化と巨大関数 exclusion 検証

**Status**: 完了
**Next Action**: 本タスク完了。remote review LTCG link停止状態は docs/ai/decisions/2026-12-01-remote-review-ltcg-link-stop-status.md で追跡し、Review exclusion検証の再runはこのタスクでは行わない。
**Date**: 2026-12-01
**Origin**: remote received
**Source**: 2026-12-01-review-noltcg-exclusion.md
**Received**: 2026-12-01

受領プロジェクト：HokutoConvert

受領は次の形で、受領プロジェクトを --root で明示して行うこと：
`task_manager --root "S:\Documents\Kilo_Commons\HokutoConvert" receive --file "2026-12-01-review-noltcg-exclusion.md"`
報告は受領プロジェクトの reports/ へ作成し、完了後はそのプロジェクト側で commit と push まで行うこと。

## 目的

R004 第3段階（Ghidra関数境界での再生成と比較）を進めるにあたり、Review 系統のビルドが2つの異なる停滞に止められている。

1. ローカル側：巨大な単一 translation unit `FUN_001cc430_0x1cc430.cpp`（62,574,371 bytes、1,616,652行、case 200,965個）のコンパイルが終わらない。実測では通常ビルドで約6時間回しても .obj は 0 bytes のまま、`/Od` の isolated 検証でも24分以上で .obj 未生成（Private 約9.5GB）。switch を 4096-case 単位に割る分割実験も `/O2` で失敗済み。
2. リモート側（.114）：別系統のビルドはコンパイルを終えたが、フルLTCGリンクが数時間級になっている（こちらは参考値の計測として完走させる方針が決まっており、本タスクでは触らない）。

方針の正本はプロジェクト自身の判断記録である次の2件とする。着手前に必ず読むこと。
- `docs/ai/decisions/2026-12-01-review-giant-od-split-hybrid-policy.md`
- `docs/ai/decisions/2026-12-01-review-giant-entry-split-o2-failed-exclusion.md`（最新の実働指定：exclusion build experiment を scratch で行う）

本タスクでは、開発・検証用のビルドをフルLTCGから切り離し（ビルド系統の2分離）、巨大関数を除外した検証用ランナーを確立して、dispatch 調査・動作検証を再開できる状態にする。性能測定・最終ビルド用のLTCG系統は別系統として保持する。

なお、本タスクのビルド実行は Common_Operations の重量級ビルド用ラッパー `background_build_heavy.ps1` の初回実運用を兼ねる。初回サイクルの監視（停止・復帰の成否確認）と、復帰失敗時の復旧は、発行側が SSH 経由で行う。

## 前提・制約

- 変更前に、受領プロジェクトの現状態をコミットして保全すること。
- 変更対象ファイルの差分が必要分のみで内容が正しいことを確認すること。コミット時は対象ファイルだけを明示的にステージすること。
- .114 で実行中の `review_ghidra_rebuild_remote_1`（フルLTCGリンク中）には触らないこと。待機中の fps 系統ジョブもそのままにすること。
- 巨大 source `FUN_001cc430_0x1cc430.cpp` そのものを CL.exe で再コンパイルする試行を繰り返さないこと。entry switch chunk 分割を「解決済み」として Review build へ適用しないこと（いずれも判断記録で禁止済み）。
- 巨大 source を main crash vendor や FPS vendor へ持ち込まないこと。vendor 分離（main crash／FPS／Review）は維持すること。
- 開発ビルド（非LTCG）の結果を、FPS測定やLTCGあり環境との性能比較に使用しないこと。
- 既存の実行中ランナーや既存ビルド成果物を壊さないこと。作業は独立したビルドディレクトリと scratch で行うこと。
- ビルドの実行は Common_Operations の `scripts\background_build_heavy.ps1` を使い、起動は受領したエージェント自身の Kilo セッションの中から行うこと。初回サイクルの監視と復帰失敗時の復旧は発行側が SSH 経由で行うため、復帰確認が失敗した場合はスクリプトの再試行（1回）までに留め、それ以上の起動試行は繰り返さないこと。
- heavy サイクルが停止前の中止（idle タイムアウト等）で終わった場合は、理由を報告に記録したうえで、通常の `background_build.ps1`（Strata 稼働中、並列度は空きメモリに合わせて調整）へ切り替えてビルドを継続してよい。

## 実施項目（全6件）

1. **保全コミット**：本タスクの変更に着手する前に、HokutoConvert の現状態をコミットして保全する。対象ファイルだけを明示的にステージし、関係のない未コミット差分を巻き込まないこと。

2. **LTCG非依存の開発ビルド構成**：開発・検証専用の独立したビルドディレクトリを新規に作成し、次の構成でビルドできるようにする。
   - コンパイル側の `/GL` を無効化し、リンク側の `/LTCG` も使用しない（`/GL` 付き .obj が混ざると、`/LTCG` を外してもリンク時生成が自動で走るため、両方を外すこと）。
   - 通常の Release 最適化（`/O2` 等、コンパイル単位ごとの最適化）は可能な限り維持する。
   - 既存の `/GL` 付きオブジェクトやライブラリを流用せず、全対象をこの構成で新規にコンパイルする。
   - vendor 側の元ファイル（`ReleaseMode.cmake` 等）は変更せず、構成の分離方法はビルドディレクトリ側で完結させること。採用した分離方法は報告に明記する。
   - 実際の cl／link コマンドライン（応答ファイルまたはビルドログ）で、`/GL` と `/LTCG` が含まれていないことを確認する。
   - 全対象のコンパイル実行は `background_build_heavy.ps1 start` で行い（使用した slug は報告に明記する）、完了通知を受けてから後続の確認と項目3以降に進むこと。

3. **FUN_001cc430 の exclusion ビルド**：項目2の開発ビルドで、巨大関数 `FUN_001cc430` をビルド対象から除外した検証用ランナーを作る。
   - `register_functions.cpp` 等にある当該関数への参照先には、診断用の stub／sentinel を置き、未解決シンボルを残さないこと。
   - sentinel に到達した場合は、そのことが診断出力（ログ・カウンタ等）で判別できるようにすること（誤った実行として静かに通さない）。
   - 除外によって影響を受ける dispatch candidate の範囲（当該関数に依存していた候補）を特定し、件数と根拠を記録すること。

4. **検証ゲート**：項目3のランナーで次をすべて確認する。
   1. LTCGなしで EXE が生成されること。
   2. 起動・初期化が正常に完了すること。
   3. 必要な dispatch 候補が供給されること。
   4. terminal blocker と heap 状態が取得できること。
   5. 同一条件の再実行で state hash 比較が成立すること。
   6. 除外による未解決参照・不正な dispatch がないこと（sentinel 到達の有無を含む）。

5. **ビルド系統の分離の維持**：開発ビルド（非LTCG）と性能測定・最終ビルド（LTCGあり）を別々のビルドディレクトリとして保持し、取り違えが起きないよう、開発ビルド側のディレクトリ名または構成メモで判別できる状態にする。以後の Review 系統の調査・検証は開発ビルドを使う前提を、プロジェクト内の適切な場所（判断記録またはタスク報告）に明記する。

6. **報告**：受領プロジェクトの `reports/` へ報告ファイル `2026-12-01-review-noltcg-exclusion-report.md` を作成し、commit と push まで行う。

## 報告に必ず含めること

- 「完了した件数／総数（全6件）」と「すべて完了したかどうか」。
- 項目2：開発ビルドのディレクトリ名、`/GL`・`/LTCG` を外した分離方法、コマンドラインで確認した証跡。
- 項目3：stub／sentinel の実装方法と到達検出方法、除外で影響する dispatch candidate の件数と根拠。
- 項目4：検証ゲート6項目それぞれの結果（数値やログの要点を含む）。
- ビルドの実績所要時間（コンパイルとリンクを分けて記録。今後の参考値とする）。
- heavy サイクルの実績：使用した slug、Strata の停止・復帰の時刻、復帰確認（max_model_len の一致）の結果。フォールバック（通常の `background_build.ps1` への切替）を使った場合は、その事実と理由。
- 未実施の項目がある場合は、その理由を明記する。

## Verification

- 報告: `reports/2026-12-01-review-noltcg-exclusion-report.md`
- Review exclusion build: `review_noltcg_exclusion_build_2` / `exit:0` / 5時間4分17秒 / exe `99,109,376` bytes @ `2026-12-02 03:22:33`
- Boot probe: `review_noltcg_exclusion_2_bootprobe_before_run` / `exit:0` / `after-initialize`, `after-loadelf`, `before-run` 確認
- Runner candidates: `review_noltcg_exclusion_2_run1` / `run2` / `candidate_count=1` (`0x0011F570`, hits=3), audit PASS
- State hash: `review_noltcg_exclusion_2_hash2_run1` vs `review_noltcg_exclusion_2_hash2_run2` / `verdict=DETERMINISTIC`, vblank=2, `fields_first_diff={}`
- Sentinel: 未到達。巨大関数参照の sentinel 到達証拠なし。

## 状態更正（2026-12-01 23:07 JST）

- `review_ghidra_rebuild_remote_1` について、local poller の `run.log missing` 表示は remote job 自体の失敗ではない。poller 検知時点では link 継続中だった。
- 同 remote job は 2026-12-01 23:47:26 JST に `state=stopped` へ遷移し、link プロセス・EXE・`run.log` は未生成。stop コマンドは dispatch.log に無く、`.114` の再起動も無く、原因は中継ログに記録されていない。
- この remote LTCG build/link は `.114` 側の FPS 参照系統であり、Review Stage3 の local exclusion / GhidraRebuild 継続判断には紐付けない。参照: `docs/ai/decisions/2026-12-01-remote-review-ltcg-link-stop-status.md`。
