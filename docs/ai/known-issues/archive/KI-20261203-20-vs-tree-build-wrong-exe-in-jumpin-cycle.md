# KI-20261203-20: jump-in 単点サイクルで VS/MSBuild ツリーを呼ぶと増分ビルドが重く exe も更新されない

**Status**: Resolved with workaround（正典コマンドを `AGENTS.md` §「ビルド実行経路の使い分け」と手順へ明記済み）
**Date**: 2026-12-03
**Slug**: ki-20261203-20-vs-tree-build-wrong-exe-in-jumpin-cycle

## 症状（実測）

- `main_apply1fb180_build_1` を `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner`（`AGENTS.md` §R004 恒久運用の「fast control build」行どおり）で起動 → ログ冒頭が `MSBuild のバージョン 17.14.60`、`ps2_recompiled_functions_part_013..016.cpp` まで大量再コンパイル。80 秒経過後も `state=running`。
- 一方 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `57,108,480 bytes / LastWriteTime 2026-12-02 08:38:43` のまま = 現行ビルドがまだ触っていない。
- 採取 run が実際に起動するのは別ツリーの exe: `scratch/build/PS2Recomp_main_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`（run3 使用時点 `56,746,496 bytes / 2026-12-03 04:25:01`）。`tools/analysis/r004/main_run_capture_fullenv.ps1` L11 がこのパスを直接起動する。
- 結果、exe 更新日時確認が「現行適用が反映されたか」の判定に使えず、完了待ちも不要に長くなる（誤停止 1 件: `main_apply1fb180_build_1` を停止。理由 = サイクルが使わないツリーのビルド）。

## 原因

- `scratch/build/PS2Recomp` は VS ジェネレータ（MSBuild・非 unity）のツリー。生成済み guest コード（`ps2_recompiled_functions_part_*.cpp`）を大量に再コンパイルするため、増分でも分単位では済まない。
- 単点サイクル（audit PASS → 増分ビルド → 採取 run）が使う exe は ninja 系の `PS2Recomp_main_dev_noltcg_ninja` 側にあり、VS ツリーの exe は run が読まない。
- `AGENTS.md` §R004 恒久運用の「fast control build `scratch/build/PS2Recomp` を既定」と §「ビルド実行経路の使い分け」の新条が指すツリーが食い違っていた（§重要事項の住所表は `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` を run 成果物としていた）。

## 対処（適用済み）

- 恒久コマンド: `pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build`（`--target ps2EntryRunner --parallel 8`・BuildDir `scratch/build/PS2Recomp_main_dev_noltcg_ninja`）を `background_build.ps1`（通常経路）で起動する。`AGENTS.md` §「ビルド実行経路の使い分け」に jump-in サイクルのツリー指定行を追記。手順正典 `docs/ai/reference/r004-jump-in-gap-loop.md` §標準手順3 にも同じ禁止・実測を記載。
- exe 判定は `scratch/build/PS2Recomp_main_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe` の更新日時・サイズで行う（run が読む実体）。
- 実測（同一サイクル・ninja ツリー）: `main_apply1fb510_build_1` 1分3秒 / `main_apply1fb290_build_1` 1分20秒（unity_0 と part_008 再コンパイル → link）。

## 未解決点

- `AGENTS.md` §R004 恒久運用の「fast control build `scratch/build/PS2Recomp` を既定」行と §必須住所の実行コマンドは、ユーザー承認範囲外のため未変更（新条が優先することだけを §「ビルド実行経路の使い分け」に明記した）。統一するなら AGENTS.md 側の書き換え承認が要る。
