# KI-20261211-43: runner boot creates up to 10k USER objects; quota exhaustion makes later CreateWindowExW fail with error 1158

## Status

open（調査中・生成元未特定）。badge 機能検証（2026-12-09-ggpo-online-stage task）中に発見。online/GGPO 本体（boot 後の window 生成を伴わない経路）には影響なし。

## Symptom

- runner process（ps2EntryRunner.exe・online 2-seat run）で boot 後ある時点以降の `CreateWindowExW` が **error 1158**（"The current process has used all of its system allowance of handles for Window Manager objects"）で失敗する run と成功する run が flapping する（2026-12-11 実測: test7/8/11/13/16 失敗・test10/12/14/15 成功・同一 exe 系・同一手順）。
- 失敗 run の badge ログ: `[conn-badge] show failed: create error=1158 then fallback=1158; disabled userobjects=10000` — **per-process user object 上限ちょうど 10,000**。
- 成功 run: user object は plateau ~4.9k〜5.9k で停止（badge show 時 4933/5878/5879 実測）。

## Evidence

- 外付けサンプラー（`docs/ai/tmp/win_sample.ps1`・GetGuiResources(pid, 1)・0.5s 間隔・test12 記録 `scratch/win_sample.log`）: seat process は **boot 数秒で 3688 → 5220（+~1.5k/0.5s）以后 flat**。battle 中（frame 6501〜8000）増加なし。
- 失敗 run は badge show 時（battle entry・frame 6501）に userobjects=10000 → boot burst が上限まで達した run では以降の window 生成が**恒常失敗**（bounded retry 5×400ms×2 段でも通過しない・上限は per-process 恒久）。
- error 1158 の retry は transient pressure には有効だが、上限到達 run には無効（実測）。
- layered child 生成は成功 run でも error 203 で失敗し opaque fallback に乗る（別現象・DWM 未実体化 parent の既知挙動・fallback で成立）。

## Impact

- boot 後 window を生成する機能（connection badge・将来の dialog 等）が、burst が上限に達した run では生成不能。
- GGPO online / loop 本体は boot 後の window 生成を伴わないため無影響（loop end 8000 完走・exit 0 を失敗 run でも確認）。

## Hypotheses (unverified)

- boot burst の生成元未特定。候補: raylib window/ImGui 初期化、pcsx2gs 初期化、CD/ISO 読み込み経路の per-item window/handle、IME/text service。GetGuiResources(gdi) は ~21 と低い → GDI ではなく USER object 側の生成。
- burst  size の run 間 variance（5.2k vs 10k）の説明も未確定（scene/timing 依存か、boot 経路の分岐か）。

## Next actions

- 生成元の特定: boot 期に user object を数える計装（CreateWindow 系フックまたは GetGuiResources の定期ログを runner 側へ組み込み）で burst のタイミングと呼び出し元を切り分け。
- 恒久対策候補: burst を生成する経路の特定と削減（window/handle の再利用・遅延生成）。上限到達 run では badge 等も生成不能になるため、対策前には badge の dump（オフスクリーン）で描画証拠を残す運用を継続。

## References

- task: `docs/ai/tasks/2026-12-09-ggpo-online-stage.md` §「接続モードバッジ」
- sampler log: `scratch/win_sample.log`（test12・gitignore 対象・再生成可）
- dump tool: `PS2X_CONN_BADGE_DUMP` env・`scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/net_conn_badge.cpp`