# 性能 probe 判定の扱い＋dispatch 最適化主線へ移行

**Date**: 2026-12-18
**Status**: 決定済（ユーザー指示 2026-12-18 13:22 JST）
**対象**: 性能 probe（task 2026-12-17-post-c1-step-prof-probe・runbook `reference/semantic-evidence-probe-runbook.md` §2）の判定処理＋次主線（dispatch 最適化調査）の方向付け。

## 前提（probe 結果・2026-12-18 完了）

性能 probe ON/OFF run（asset 4400 vs2p・target 22000・loopback 2seat・.104）＋解析完了。機械判定（`tools/analysis/perf_probe_judge.py`）は FAIL/RE-RUN（hard 5/9・RC3/RC4/RC6）。実測（seat 平均・ms/frame）: step 6.485（14s stall outlier 含む）／transfer+GS 0.709（width 0.007）／dispatch 5.095（width 0.422）／idle 0.230（width 0.022）／iopFlush 0.369（width 0.101）／RPC 0.019。**phase 合計 6.422 は実測 step 6.485 と残差 −0.063 で整合（分解完備）**。dispatch は step の 79% を支配。overhead −4.07%（noise 内・≤3% 合格）。決定論ゲートは未充足（wrapper が state-hash 系 env 未設定）。

## 決定（ユーザー 2026-12-18・推奨どおり）

判断待ち3件を以下どおり決定する:

1. **正規化の参照値は実測 step 基準（runごと）へ更新する。**
   - 固定値 6.249（post-c1:84）との連続性が切れる点は本記録に明記する（この項がその明記）。
   - 根拠: phase 合計 6.422 ms/F は実測 step 6.485 ms/F と残差 −0.063 で整合するが、固定 6.249 とは +0.173 乖離し、乖離の主因は参照値の古さ（新 semantic 構成の実測 step が 6.249 と異なる）。固定値据え置きでは正規化検査が毎回 FAIL し判定がノイズ化する。
   - 影響: runbook §2.0「正規化不変条件: sum(phases)+idle == step 6.249」および §2.5 の正規化基準は、実測 step 基準（per-run）へ更新する。6.249 は post-c1 時点の歴史的参照値として記録は残す。

2. **width 超過は当面 point 値で解釈し、精密な width が必要になった時だけ再 run する。**
   - 対象: P1 dispatch width 0.422（閾値 0.10）／P3 width 0.101（閾値 0.02）。
   - 根拠: 帰属が dispatch 支配（step の 79%）で明確。width 超過は 2seat 同時実行の CPU コンテンション＋サンプリングノイズによるものであり、帰属結論（dispatch 集中）は覆れない。
   - 再 run のトリガー: shortfall（~0.35ms）の微細帰属（dispatch か idle か 0.1ms 単位）が必要になった時点。

3. **再 run 時には wrapper へ state-hash 系 env を追加し、ON/OFF の state hash 一致で計装の非干渉（nonimpedance）を検証する。**
   - 根拠: 今回の wrapper（`tools/run/probe_battle_run.ps1`）は state-hash 系 env（`PS2X_STATE_HASH` / `PS2X_ONLINE_OBS_CHECKSUM` 等）を設定しておらず、計装が guest state を変えない直接証拠が取れていない。
   - 実装方針: wrapper へ env 追加（ON/OFF 両モード共通・probe 計装 nonimpedance の証拠として）。state-hash 計装自体のオーバーヘッドは別ゲートで検証済み。

## 次主線: dispatch 最適化調査

- **目標**: dispatch 5.095 ms/F（step の 79%）の内訳を分解し、削減候補を効果推定・リスク・決定論影響とともに提示する。
- **オンライン最優先**: オンライン時パフォーマンスが最優先。シングルにしか効果のない案は主候補にせず保留候補として保持する。
- **自律進行の範囲**: 調査・測定・検証は判断待ちにせず自律進行。実装の既定化・方針・優先順位の変更はユーザー判断を仰ぐ。
- **実装条件**: 候補の実装に入る場合は env ゲート既定 OFF・決定論ゲート・ソース管理条件を通す。heavy build が必要な場合は明示指示を仰ぐ。
- **追跡**: task `2026-12-18-dispatch-optimization-investigation`（新設）。性能残 bound（~0.35ms shortfall）の追跡もここへ反映する。

## 関連

- probe runbook: `docs/ai/reference/semantic-evidence-probe-runbook.md` §2（実施承認 2026-12-18 §2.0a）。
- probe 判定器: `tools/analysis/perf_probe_judge.py`（selftest 15/15 PASS）。
- glue 脚本: `tools/analysis/perf_probe_summary_build.py`（生ログ→probe_summary）。
- hot 関数の静的解析: `docs/ai/reference/semantic-state-mapping.md` Step 3 エントリ。