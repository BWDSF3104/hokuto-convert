# dense capture 比較と r10 投入前チェックリスト（2026-12-28）

**Date**: 2026-12-28

## 共通（投入前に機械確認）

- [ ] `.114` の relay profiles.json が最新か: `tools/build/profiles/relay-profiles.json` を同期し、投入プロファイルの runCommand に `-ExePath`（job-local exe）が含まれていることを確認する（古い profiles.json で共有 exe が走る事故の再発防止）。
- [ ] 前ジョブの `.status` / local-mirror（`scratch\<slug>_run.status`）が終端（done）であることを 1 回確認する。待ち状態を書く前に local-mirror を必ず確認する。
- [ ] 投入スクリプトは既定の `background_build_remote.ps1` のみ。コマンドは `-Slug <slug> -Profile <profile>` の形。
- [ ] 完了通知は bg-build-notify（ntfy → プラグイン → セッション）。通知が届かなくても local-mirror の終端 exit 行があれば完了済みと扱う。ポーリング・同期待ち・スリープ禁止。

## dense-capture-release-114

- プロファイル: `dense-capture-release-114`（build+run、Release LTCG、local play・deterministic、target 5000、capture 500-5000 step 250、入力 `vs2p_mash_p1.txt`、StateLoadAt/asset/nav なし）。
- 同一シナリオ照合: dev `capture_render_start.ps1` と条件差分ゼロ（記録 `2026-12-28-dense-capture-condition-diff.md`）。
- 判定基準: 描画/黒の分布を数値比較（dev: 描画のみ f2500, f3750, f4750, f5000）。同分布なら共通問題、全描画なら dev 固有欠陥。記録 `2026-12-28-dense-capture-judgment-criteria.md`。
- 投入条件: frame32 診断完了後（`.114` Release exe の再ビルドを汚さないため）。

## gate 通過時のタグ付き commit（ユーザー指示 2026-12-28）

- 厳密 gate・VS2P・depth>=4／>=8 bracket 充足・参照比較正常を一度通ったら、その時点のソースを commit し、状況が分かるタグ（日付と確認内容を含む、例: `gate-pass-20261229-vs2p-depth8`）を付けて push する。
- 記録は evidence・exe ハッシュ・シナリオ条件とセットで残す。正常を確認したタイミングでは未コミットのまま進めず、戻れる地点を作る。

## r10（hist_current_ggpo_livegen_114_r10_hold8）

- プロファイル: `hist-current-ggpo-livegen-114-r10-hold8`（build+run、RemoteInputHoldFrames 8、FrameDelay 2、target 14000、capture 807 点、-ReferenceDir = r9 証拠）。
- 同一シナリオ照合: r9 と 8 項目一致（mode・target・capture・StateLoadAt/asset・入力 hash・nav・seat・決定論）。差分は注入機構のみ（記録 `2026-12-28-ggpo-reference-scenario-diff.md`）。
- gate 条件: `visual_gate_check.ps1` の scenario-match（差分で FAIL）＋ `-ReferenceDir` 参照比較必須。depth>=4/depth>=8 strict bracket は post-session のみ。
- 投入禁止条件: 画面が同一シナリオ参照（r9）との比較で正常と判定できるまで投入しない。`test_remote_input_hold.ps1` の post-session 比較 PASS が前提。
