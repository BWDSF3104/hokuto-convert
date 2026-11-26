# Ghidra / PS2 Emotion Engine 解析環境（常設参照）

導入日: 2026-11-26
決定記録: `docs/ai/decisions/2026-11-26-ghidra-ee-analysis-environment.md`
検証記録: `docs/ai/tasks/2026-11-26-ghidra-ee-analysis-env.md`

## 構成

| 項目 | 値 |
|---|---|
| 導入先 | `S:\AppS\Ghidra_PS2` |
| JDK | Eclipse Temurin 25.0.5.1+2 LTS → `S:\AppS\Ghidra_PS2\jdk25\jdk-25.0.5.1+2` |
| Ghidra | 12.2 → `S:\AppS\Ghidra_PS2\ghidra\ghidra_12.2_PUBLIC` |
| EE 拡張 | ghidra-emotionengine-reloaded v2.1.39 → `S:\AppS\Ghidra_PS2\ghidra\ghidra_12.2_PUBLIC\Ghidra\Extensions\ghidra-emotionengine-reloaded` |
| Ghidra プロジェクト | `S:\AppS\Ghidra_PS2\projects` |
| 自作スクリプト・報告 | `S:\AppS\Ghidra_PS2\work\scripts` / `S:\AppS\Ghidra_PS2\work\*.txt` |
| 言語 ID | `r5900:LE:32:default` |
| gp ベース | `0x304070`（Ghidra `_mips_gp0_value`） |

グローバル `PATH` / `JAVA_HOME` は未変更（`java` は Oracle 16.0.2、`JAVA_HOME` は空）。`JAVA_HOME` は起動スクリプトがプロセス内でのみ設定する。

## 起動

```powershell
S:\AppS\Ghidra_PS2\launch\ghidraRun.cmd
```

## headless 解析（新規 import）

```powershell
S:\AppS\Ghidra_PS2\launch\analyzeHeadless.cmd S:\AppS\Ghidra_PS2\projects <proj名> -import "S:\Documents\Kilo_Commons\HokutoConvert\scratch\extracted\SLPM_666.60" -processor "r5900:LE:32:default" -scriptPath "S:\AppS\Ghidra_PS2\work\scripts" -preScript AddBssBlock.java -postScript R010Xrefs.java "S:\AppS\Ghidra_PS2\work\out.txt"
```

- 言語指定のフラグは `-language` ではなく **`-processor`**。
- 既存プロジェクトの再処理は `-process SLPM_666.60 -noanalysis`。

## 導入時に必須の手順

1. EE 拡張の release zip には `r5900.sla` が無い。次で生成する（生成しないと `r5900:LE:32:default` が選べない）。

```powershell
$env:JAVA_HOME="S:\AppS\Ghidra_PS2\jdk25\jdk-25.0.5.1+2"; & "S:\AppS\Ghidra_PS2\ghidra\ghidra_12.2_PUBLIC\support\sleigh.bat" r5900.slaspec r5900.sla
```

2. 既定 ELF インポートは PHDR0 の filesz 分（`0x100000..0x2FC37F`）だけをマップする。`0x2FC380..0x39AFFF`（memsz 末尾）が無いと gp 相対グローバルや `0x364A70` 等への Reference が作られない。`AddBssBlock.java`（preScript）で補う。

## 自作スクリプト（`work\scripts`）

| スクリプト | 役割 |
|---|---|
| `AddBssBlock.java` | preScript。未マップ領域 `0x2FC380..0x39AFFF` にブロック作成 |
| `R010Report.java` | 関数境界・caller/callee・間接 jump・decompile を対象アドレス一覧で出力 |
| `R010Xrefs.java` | gp 相対アクセス（`-0x7aa8(gp)` 形式）を正規表現で抽出し READ/WRITE 分類 |
| `DumpFunctions.java` | 全関数の `name,start,end,size` を CSV 出力（PS2Recomp との比較用） |
| `DumpRange.java` | 指定アドレス範囲の命令と参照をそのまま出力（照合用） |

## Ghidra 側で得られるもの（PS2Recomp 静的解析に無いもの）

- syscall ラッパーの SCE 名（`SignalSema` / `sceSifSetDChain` など）と decompiler 出力の syscall 番号（例 `syscall(0x78)`）。PS2Recomp 生成コードの `handleSyscall` 引数は `0x0000` のまま。
- PS2 ハードウェア領域のメモリマップ（`registers.io` / `vu0.code` / `vu1.data` / `registers.gs` / `iop_ram` / `scratchpad` / BIOS）。
- gp 相対グローバルの全アクセス一覧（gp 相対命令 4,055 件・distinct offset 406 件）と READ/WRITE 分類。
- 関数の caller / callee / 間接 jump の一覧と、個別関数の C 擬似コード。
- SCE SDK 関数名の Function ID 適用（例 `FlushCache`）。

## 出力ファイル（`S:\AppS\Ghidra_PS2\work`）

- `r010_ghidra_report.txt` — 対象アドレス一覧の関数境界・caller/callee・間接 jump・decompile
- `r010_gp_slots.txt` — gp 相対アクセスの抽出と READ/WRITE 分類
- `ghidra_functions.csv` — 全関数の `name,start,end,size`（PS2Recomp 比較用）
- `dump_27f5a0.txt` / `dump_1cebf0.txt` — 指定範囲の命令と参照（照合用）
- `headless_log*.txt` — 解析ログ（実行された analyzers と所要時間）

比較側の出力はプロジェクト側 `scratch/`（gitignore 対象）:
- `scratch\r010_ps2recomp_function_bounds.txt` — PS2Recomp の関数境界
- `scratch\r010_ghidra_vs_ps2recomp.txt` — 境界比較・名前付き関数一覧

## 再実行の最短手順

1. 新規解析（import + 自動解析 + gp 抽出）: 上の headless コマンド 1 本。約 70 秒。
2. 既存プロジェクトでスクリプトだけ再実行: `-process SLPM_666.60 -noanalysis -postScript <script>.java <out>`。
3. PS2Recomp との比較: `python docs/ai/tmp/r010_compare_ghidra_ps2recomp.py`。

## Ghidra 側の注意点（実測）

- gp 相対アクセスは Ghidra は絶対アドレスへ変換しない。命令は `-0x7bb0(gp)` 形式のまま残るため、`getReferencesTo(0x2FC4C0)` は 0 になる。抽出は命令テキストの gp 相対走査で行う。
- delay slot の命令は mnemonic が `_sw` / `_lw` のように `_` 付きで出る。分類は前置 `_` を除いて行う。
- 関数ポインタや `eret` でしか到達しないアドレス（`0x27F5D0`・`0x10C640`）には関数を作らない。命令自体は逆アセンブルされている。
- `.mdebug` が無い ELF では STABS Analyzer（型・グローバル復元）は効かない。本タイトルは stripped。
- VU microcode の逆アセンブルは拡張 v2.0.0 で削除済み。VU0 マクロモードのみ。
- Ghidra は `%APPDATA%\ghidra\ghidra_12.2_PUBLIC\` と `%LOCALAPPDATA%\ghidra\fscache2` を使う。
