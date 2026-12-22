# judge ビルド所要時間の記録（timeout 事前見積もり用）

`unified-release-ltcg-judge-114`（Release＋LTCG・.114）の実測所要時間。投入時の timeout 見積もりはこの表の係数を使う。

## 実測記録

| slug | 開始時刻（JST） | 完了時刻（JST） | 所要時間 | ビルド対象 | 備考 |
|---|---|---|---:|---|---|
| `unify_fixed2_judge` | 2026-12-22 18:02 | 2026-12-22 18:40 | 約 39 分 | generated 17 parts 全量 | 増分なし（新規 sync） |
| `stage2_1f6290_judge` | 2026-12-22 21:07 | 2026-12-22 21:44 | 約 37 分 | part_008 変換 | 増分（part_008 のみ再コンパイル） |
| `stage2_1f6290_revert_judge4` | 2026-12-22 22:10 | 2026-12-22 22:48 | 1 時間 14 分 | part_008 復旧 | stale object 削除後の強制再コンパイル（LTCG 再リンク） |
| `stage2_21d6f0_judge` | 2026-12-23 00:26 | — | — | part_009 変換 | 進行中（完了後に記入） |

## 要因の切り分け（`stage2_21d6f0_judge`・2026-12-23）

- ビルド対象は part_009 のみ（増分）。`ps2_recompiled_functions_part_009.cpp` の再コンパイル後、残り時間の大半は LTCG のコード生成＋最終リンク（~59MB exe・`--parallel 4`）。
- .114 側の負荷は precheck で PASS（CPU 21%・録画なし・空きメモリ 7,587MB・22:01 時点）。ビルド自体には触れない。
- 見積もり係数は「増分 40 分・強制再コンパイル 80 分・全量 90 分」を維持し、完了後に本表へ追記する。

## 事前見積もり係数

- 増分ビルド（1 part 変更・object 未削除）: **40 分**を基準に timeout を設定する。
- 強制再コンパイル（stale object 削除後）: **80 分**を基準に設定する。
- 全量再ビルド: 90 分を基準に設定する。
- 見積もりは `background_build_remote.ps1` の profile `runTimeoutMinutes` と一致させること（profile 側が短いと launcher timeout で kill される）。
