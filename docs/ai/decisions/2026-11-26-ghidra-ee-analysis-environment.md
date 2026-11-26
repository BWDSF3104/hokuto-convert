# Ghidra / PS2 Emotion Engine 解析環境の選定と環境分離

**日付**: 2026-11-26
**対象**: 既存 PS2Recomp 解析環境を補完する独立バイナリ解析環境
**状態**: 導入完了（解析品質評価は `docs/ai/tasks/2026-11-26-ghidra-ee-analysis-env.md`）

## 決定

| 構成要素 | 採用版 | 根拠 |
|---|---|---|
| Ghidra | 12.2（`ghidra_12.2_PUBLIC_20261016.zip`） | 2026-10-22 リリースの最新安定版。SHA-256 `2c2cd776db3c1f6a097ba418922378ac3649cadd5e844a6f5f088ae628a7be67` |
| JDK | Eclipse Temurin 25.0.5.1+2 LTS（x64 JDK zip） | Ghidra 12.2 の公式要件が Java 25 64bit 完全 JDK。Adoptium が公式に列挙する LTS 配布元。SHA-256 `849d380ab0a64d9098e7d3a2de28beb73841c3b255c8284f019ccd8748c5eb5b` |
| EE 拡張 | ghidra-emotionengine-reloaded v2.1.39（`ghidra_12.2_PUBLIC_20261029_...zip`） | v2.1.39 の changelog が "Added support for Ghidra 12.2"。Ghidra 12.2 向けビルド asset を使用。SHA-256 `68a5657c54252ebd6075ebeb26d7bdec1881d18da4d053f62d9a040cb1de70c6` |

互換性は導入前に GitHub API / Adoptium API で asset 名と SHA-256 を取得し、3 点（Ghidra 12.2 ↔ JDK 25 ↔ EE reloaded 12.2 build）が一致することを確認した。既存の Oracle JDK 16.0.2 は Ghidra 12.2 の要件を満たさないため使わない。

## 環境分離の方針

- 導入先は `S:\AppS\Ghidra_PS2`（ユーザー指示）。プロジェクト本体・`scratch/`・PS2Recomp 環境とは分離する。
- グローバルな `PATH` / `JAVA_HOME` は変更しない。導入後も `java` は Oracle 16.0.2、`JAVA_HOME` は空のままを実測で確認した。
- `JAVA_HOME` は `launch\ghidraRun.cmd` / `launch\analyzeHeadless.cmd` が起動するプロセスツリー内でのみ設定する。
- Ghidra 解析結果は `S:\AppS\Ghidra_PS2\projects` に保存し、対象 ELF（`scratch/extracted/SLPM_666.60`）は読み取り専用（Ghidra がプロジェクト内へコピーして取り込む）。
- インストーラー・zip 等のバイナリはコミットしない。Git に載せるのは `docs/ai/` の記録のみ。
- Java の自動更新は導入しない。セキュリティ更新は手動で Adoptium の LTS 更新を確認する運用とする。

## 導入で判明した必須手順

- EE reloaded の release zip にはコンパイル済み `r5900.sla` が同梱されない。導入後に Ghidra 同梱の `support\sleigh.bat` で `r5900.slaspec` → `r5900.sla` を生成する必要がある（本環境では 43,149 B、警告 `8 NOP constructors found`・エラーなし）。これを怠ると `r5900:LE:32:default` が選択できない。
- 拡張は Ghidra インストール側の `Ghidra\Extensions\` に配置する（`%APPDATA%` 側だと他の Ghidra 12.2 と共有される）。

## 解析上の前提（Ghidra 側の制約）

- Ghidra の既定 ELF インポートは PHDR0 の filesz 分（`0x100000..0x2FC37F`）だけをマップし、memsz 末尾 `0x39AFFF` までを未マップに残す。`0x2FC380` 以降の gp 相対グローバルは Reference が作られないため、未マップ領域のブロック作成が前提になる。
- 本 ELF は `.mdebug` を持たないため、拡張の STABS Analyzer（型・グローバル復元）は適用できない。
- 拡張 v2.0.0 で VU microcode の逆アセンブルは削除済み。VU0 マクロモードのみ対応。
- Ghidra は関数ポインタや `eret` でしか到達しないアドレス（例 `0x27F5D0`、`0x10C640`）に関数を作らない。PS2Recomp の順次関数化とは前提が違う。

## 影響範囲

- 既存 PS2Recomp 生成物・ソース・ビルド設定・Python / Java 環境への変更はゼロ。
- 新規コミット対象は `docs/ai/` の記録のみ。
