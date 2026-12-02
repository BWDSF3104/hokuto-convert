# 巨大 head overlay と RANGE_OVERLAP audit の扱い（0x27e7f8 再付着判断・2026-12-02）

## 背景

build_1 の LNK2019 解消のため backup 巨大 body `FUN_0026d860_0x26d860.cpp`（`0x26d860-0x28fc37`・11,245,729 bytes）を review generated へ復元overlayした。この領域内には part 側 split body（`FUN_0027e7d0_0x27e7d0` など）も存在し、領域が重複している。

## 実測

- loopfix2（`[391676] // 0x27e7f8` を `FUN_0027e7d0_0x27e7d0` へ再付着）の post-audit: 1 problem
  `RANGE_OVERLAP 0x27e7f8 is contained by 2 parsed ranges: FUN_0026d860_0x26d860(0x26d860-0x28fc37), FUN_0027e7d0_0x27e7d0(0x27e7d0-0x27e803)`
- loopfix1 の `0x2900c0` は巨大 range の終端 `0x28fc37` より外（`0x2900c0 > 0x28fc37`）で overlap 不发火（再 audit PASS 実測）。
- 巨大 body 内に `case 0x27e7f8u: goto label_27e7f8` と同一命令（`ld $ra, 0($sp)` @FUN_0026d860_0x26d860.cpp:166554-166556）が実在。split body（part_013:97438-97441）と命令内容は同一（同一 ELF 領域由来）。

## 方針（判断）

- 観測された loop 入口点の再付着では **table slot の選択を権威**とし、landing 命令が巨大 body・split body で同一の場所については `RANGE_OVERLAP` 警告を **overlay 期間の構造既知状態として受理**する（受理根拠: 上記の実測照合。ゲート PASS 化のため監査を改変しない）。
- これは恒久解ではない。恒久解は backlog P0 のまま: combined 頭区間生成修正 + split 境界ベース `register_functions.cpp` 再生成。再生成完了時点で巨大 body overlay を退役し audit 完全 PASS へ復帰する。
- 巨大 body は link シンボル確保専用に維持する。

## 影響・リスク

- 巨大領域内部の fan-in slot（例 `0x27e7e0/0x27e7e8/0x27e7f0/0x27e800` = head 参照のまま）は、その slot 経由の dispatch 時に同型ループを起こし得る。今回の観測（entry `0x27e7d0` 連続実行 → landing `0x27e7f8`）では internal slot を踏まない。次の loop 観測が出た場所から 1 件ずつ再付着する通常運用を維持する。
- overlay 領域の semantics は「split body 未反映・旧 semantics 保持」の注記を task 記録に維持する（項目5 ゲート解釈に反映）。
