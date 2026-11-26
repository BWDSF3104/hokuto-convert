# Rule: PCSX2 は CPU-only・長時間ビルドは待機しない

**Status**: 有効（恒久ルール・ユーザー指示由来）

## PCSX2

- ローカルエージェントが GPU を占有するため、調査で PCSX2 を使う場合は **GPU アクセラレーション・ハードウェアレンダリングを有効にしない**。CPU / software レンダリングで動作させる。
- PCSX2 の導入とバージョン記録は R005 / R009 の実測時に行い、`docs/ai/tasks/` の該当タスクと `docs/TEST_STRATEGY.md` へ記録する。

## 長時間ビルド・runner 実行

- foreground で待機しない。Kilo の `background_process` の `start` で開始し、監視で待機しない。
- 完了判定は次を併せて確認する。成果物の存在だけでは成功としない:
  1. プロセス終了と終了コード
  2. ビルドログ末尾
  3. 成果物の更新日時とサイズ
- 待機中はビルドと独立した読み取り中心の作業（静的解析・既存資料照合・記録）を進める。ビルド対象ソース・生成物・build directory を同時に変更・削除しない。
- 高頻度ポーリングと同じログの繰り返し確認をしない。

## 実コマンド（現行）

```text
cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner *> scratch\build_<slug>.log
& "scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe" "scratch\extracted\SLPM_666.60" *> "scratch\ps2EntryRunner_run<NN>_<slug>.txt"
```

- 成果物: `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe`
- 許容される既存警告: `LNK4006`（raylib / user32 重複定義）、`LNK4088`（/FORCE によるイメージ生成）
- runner はセッション終了前に `background_process` の `stop` で停止する

## 関連

- `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`（判断の記録）
- `docs/ai/rules/ps2recomp-scratch-and-diagnostics.md`
- `docs/TEST_STRATEGY.md` §「Phase 別の検証コマンド」
