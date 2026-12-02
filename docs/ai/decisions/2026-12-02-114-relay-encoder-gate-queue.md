# 114 relay gate: Amatsukaze エンコード中は job が queued 待ち（失敗ではない）

作成日: 2026-12-02
種別: ユーザー指示（relay 運用仕様）

## 指示内容

- relay のゲート仕様として、`.114` 側で Amatsukaze エンコード実行中は job は `state=queued`（`blockedBy=encoder`）のまま開始されない。最大 6 時間待つ。これは正常な待ちであり失敗ではない。
- 送信の到達確認は dispatch.log だけでなく、job フォルダ（`C:\Build\jobs\<slug>\`）と `.status` の出現で行うこと。送信経路（`background_build_remote.ps1` の実行結果）を確認してから再送すること。

## 根拠

- 2026-12-02 深夜のユーザー実測: `fps_ninja_gate_1` は ssh start 前にローカル（.104 側）で停止しており（KI-20261202-21）、.114 には dispatch.log の start 記録・job フォルダ・プロセスともにゼロだった。その確認過程でゲート仕様を教示された。

## 適用

- FPS remote 送信（`background_build_remote.ps1`）後の到達確認手順: dispatch.log start 行 → job フォルダ → `.status`（queued/running）。queued は正常状態として扱い、ポーリングせず bg-build-notify / 保険 wakeup で待つ。
- 関連正典: `docs/ai/reference/r004-dispatch-candidate-loop.md` §「FPS remote送信正典コマンド」の運用（コマンド自体は変更しない）。
- AGENTS.md のユーザー指示表に行を追加する場合はユーザー承認を要る（AGENTS.md は write-protected）。