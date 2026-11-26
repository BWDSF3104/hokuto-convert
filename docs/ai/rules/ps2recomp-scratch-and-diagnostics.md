# Rule: PS2Recomp scratch 運用とランタイム診断

**Status**: 有効（恒久ルール）

## PS2Recomp と生成物

- PS2Recomp は `scratch/vendor/PS2Recomp/` に置き、**本家リポジトリは変更しない**。patch 適用は `scratch/` 内に限定する。
- 調査 clone の固定 SHA: `ccc1655f4fe015b1615eb1a5d63e15acf6d69561`（2026-11-24 の `main`）。
- vendor への変更は `tools/analysis/patches/ps2recomp-scratch-modifications.patch` に patch レコードとして恒久化する。再クローン時は `docs/ai/reference/ps2recomp-scratch-environment.md` §0.1 で再適用する。生成物（`ps2_recompiled_functions.cpp`・`register_functions.cpp`）は patch に含めない。
- **診断観測を追加・変更した場合は、同じ commit で patch レコードを再生成する。** patch が実際の `scratch/` 状態とズレると恒久記録は陳腐化する。再生成:
  `git -C scratch/vendor/PS2Recomp diff --output=tools/analysis/patches/ps2recomp-scratch-modifications.patch -- <変更ファイル一覧>`
- 生成 C++（原作実行コードの派生物）はコミットしない。置き場は `scratch/ps2recomp_out_skip/` と `scratch/build/PS2Recomp/`。
- 対象 ELF `scratch/extracted/SLPM_666.60` は読み取り専用。
- 解析設定（PS2Recomp の TOML）は `tools/analysis/config/` にコミットする（`scratch/` に置かない）。報告・独自実装コードもコミット対象。

## ランタイム診断（観測専用）

- 原因調査に必要な観測専用コードは `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` の `dispatchGuestBranch` に追加してよい。**git 管理外・scratch 内のみ**。
- 観測専用ブロックは必ず件数 cap（4〜24）を持つこと。無限ログを出さない。
- 機能動作・guest 制御フロー・スケジューラ・生成コードは変更しない。診断は「読む」だけ。
- 診断で得た恒久事実（住所・値・分岐条件）は `docs/ai/reference/` へ転記する。ログファイル自体は正典にしない。
- 診断タグと対象住所の一覧: `docs/ai/reference/guest-heap-allocator-layout.md` §7。

## 禁止事項（原因調査の範囲）

- 症状回避だけの修正（loop 回避、NULL を仮オブジェクトで埋める、callback 強制実行）
- 初期化順序の根拠なき変更、heap 容量の根拠なき増量
- allocator / runtime の大規模改修、生成済み guest コード・ELF・IRX の変更
- 修正実施は `docs/ai/decisions/` の判断資料に対するユーザー判断後

## スクリプトの置き場

- 恒久スクリプト（再利用する解析・検証スクリプト）は `tools/analysis/`（git 追跡対象）。タスク固有のものは `tools/analysis/<task>/`（例 `tools/analysis/r006/`）へ置く。
- アクティブタスクの Verification 節が参照するスクリプトは、`docs/ai/tmp/` に置いたままにしない。`tools/analysis/<task>/` へ恒久化する（`docs/ai/tmp/` は 7 日以上更新なしで削除される）。
- `docs/ai/tmp/` は使い捨て（7 日以上更新なしで削除）。正典として引用しない。
- 出力は `scratch/*.txt`（git 管理外）。必要な抜粋は恒久ファイルへ転記する。

## 関連

- `docs/ai/reference/ps2recomp-scratch-environment.md`（再構成手順・期待結果）
- `docs/ai/reference/guest-heap-allocator-layout.md` §7（診断の追加手順と hang signature）
- `docs/ai/rules/canonical-pointer-rule.md`
- `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md`
- `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md`
