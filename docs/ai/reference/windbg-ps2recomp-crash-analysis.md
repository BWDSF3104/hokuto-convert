# Reference: WinDbg を使った PS2Recomp クラッシュ解析手順

**Status**: 恒久手順（未実施。クラッシュ解析を開始するときに参照する）
**Created**: 2026-11-29
**Related**: `docs/ai/reference/r004-dispatch-candidate-loop.md`・`docs/ai/decisions/2026-11-29-crash-investigation-pdb-probe-ab.md`・`docs/ai/tasks/2026-11-29-hokuto-research-shiteki.md`

## 目的と基本方針

- WinDbg はネイティブ Windows コードのクラッシュ位置・例外・スタック・レジスタを取得するために使う。
- PDB・MAP・ソースは Windows 側の native code を C++ へ対応付けるために使う。
- PS2 側の `PC`・GPR・SP・RA・dispatch 履歴は別情報として取得し、native 情報と突き合わせて原因を追う。
- `0x23f6f0` のような guest address を WinDbg の native address と混同しない。`RIP` は host CPU の現在命令アドレスであり、PS2 の PC ではない。
- アクセス違反を起こした命令だけを原因と断定しない。不正なポインタや状態を上流で渡した可能性があるため、call stack とデータの流れを追う。

## 必須成果物と EXE / PDB / MAP 対応

各 candidate 構成ごとに EXE / PDB / MAP を分離して保存する。構成は少なくとも次:

- A: candidate none
- B1: generated only
- B2: register only
- B3: generated + register

推奨保存形:

```text
scratch/debug_artifacts/
  A_none/
    ps2EntryRunner.exe
    ps2EntryRunner.pdb
    ps2EntryRunner.map
  B1_generated/
    ps2EntryRunner.exe
    ps2EntryRunner.pdb
    ps2EntryRunner.map
  B2_register/
    ps2EntryRunner.exe
    ps2EntryRunner.pdb
    ps2EntryRunner.map
  B3_both/
    ps2EntryRunner.exe
    ps2EntryRunner.pdb
    ps2EntryRunner.map
```

- EXE に埋め込まれている PDB 名・パスに対応する PDB を同じシンボル検索経路に置く。
- `ps2EntryRunner.none.pdb` のような別名は記録用としては可だが、WinDbg 解析用には元の `ps2EntryRunner.pdb` 名前を維持した directory へコピーするほうが安全。
- 各成果物について SHA-256、生成時刻、サイズ、source commit、scratch patch、build log を記録する。

## 成果物 hash と実験条件

実験 1 回単位で次を保存する。

```text
experiment_id
candidate_mode
source_commit
source_patch_hash

exe_sha256
pdb_sha256
map_sha256
elf_sha256

build_log
build_flags
toolset_version

command_line
working_directory
environment_variables

exception_code
exception_address
exception_information
fault_address
faulting_module
faulting_thread

registers
call_stack
all_thread_stacks
disassembly
memory_region_information

runner_log
guest_pc
guest_gpr
guest_sp
guest_ra

crash_dump_path
crash_dump_size
```

## PDB が実際に読み込まれているかの確認

ビルド側で確認:

```powershell
dumpbin /PDBPATH ps2EntryRunner.exe
symchk /v ps2EntryRunner.exe /s .
```

WinDbg 側で確認:

```text
.symfix C:\HokutoDebug\SymbolCache
.sympath+ scratch\debug_artifacts\A_none
.srcpath+ S:\Documents\Kilo_Commons\HokutoConvert

!sym noisy
.reload /f
lmv m ps2EntryRunner
```

- `!sym noisy` はシンボル読み込み過程を詳細に出す。
- `lmv m ps2EntryRunner` で対象 exe のシンボル読み込み状況を確認する。
- PDB が正しく読めていない状態でソース行や関数名を信用しない。

## `/Zi` / `/GL` / `/Zo` の注意点

- `/Zi` は最適化を無効にしない。`/GL` と併用できる。
- 混同してはいけないのは Edit and Continue 形式の `/ZI` と `/GL` の組み合わせ。
- `/Zo` は最適化コードのデバッグ情報を補強する。MSVC では `/Zi` 指定時、通常 `/Zo` が既定で有効と考えられるが、実際のコンパイルコマンドで確認する。
- 今回の基本 build flags は Release 最適化を維持する:
  ```text
  /Zi /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre-
  ```
  linker:
  ```text
  /DEBUG:FULL /MAP /LTCG /OPT:REF /OPT:ICF
  ```
- まずこの Release 相当条件でクラッシュを再現する。別の診断ビルドは別実験として扱い、元クラッシュ再現用 exe を置き換えない。

## WinDbg 直接起動

クラッシュ後の attach より、起動前から WinDbg 配下で実行するほうが初期化段階の異常を取りこぼしにくい。

```powershell
windbgx.exe -logo scratch\debug_logs\windbg_A_none.txt `
  scratch\debug_artifacts\A_none\ps2EntryRunner.exe `
  scratch\extracted\SLPM_666.60
```

注意点:

- `-g` を付けると初期ブレークポイントを無視して走るため、最初の例外設定を確認するまでは付けない。
- `-o` は子プロセスも追うときに使う。今回の runner 単独実行では既定で不要。
- 作業ディレクトリは runner が必要とする `S:\Documents\Kilo_Commons\HokutoConvert` を維持する。
- 環境変数は実験構成ごとに固定し、記録する。

## 例外停止条件

- 最初は Second chance AV 停止を推奨:
  ```text
  sxd av
  g
  ```
  これは First chance AV では止まらず、アプリケーション側で処理されなかった最終例外で止める。
- First chance から追う必要がある場合:
  ```text
  sxe av
  ```
- First chance で止めた例外がアプリ側ハンドラーへ渡るべき場合:
  ```text
  gn
  ```
- `gh` を安易に使わない。`gh` はデバッガー側で例外を処理済みとみなし、発生命令から再開する可能性があり、本来の異常を隠すまたは故障命令を再実行させうる。

## クラッシュ時に最初に取得するコマンド

ライブデバッグ停止時:

```text
!analyze -v
.exr -1
r
kv
~* kv
ln @rip
lmv m ps2EntryRunner
ub @rip L10
u @rip L10
```

クラッシュダンプを開いた場合:

```text
.exr -1
.ecxr
!analyze -v
r
kv
```

- `.ecxr` は主にクラッシュダンプの例外コンテキスト復元用。ユーザーモード live debug での主要確認は現在例外スレッドの `r` / `kv`。
- `ln @rip` で native RIP 付近のシンボルを確認する。
- `ub` / `u` で faulting instruction 前後の逆アセンブルを確認する。

## アクセス違反の分類

`.exr -1` の `ExceptionInformation[0]`:

```text
0 = Read access violation
1 = Write access violation
8 = Execute access violation
```

- `ExceptionInformation[1]` はアクセスしようとしたアドレス。
- fault address については次で領域状態を確認:
  ```text
  !address <FaultAddress>
  ```
- Read AV: NULL / 不正構造体 / 破損参照の可能性。
- Write AV: 不正書き込み先 / 境界超過の可能性。
- Execute AV: 関数ポインタ・dispatch 先・戻り先の不整合の可能性。
- faulting instruction が直接の原因とは限らない。上流で不正なポインタ・index・state が作られた可能性を追う。

## ダンプ保存

ライブデバッグで AV 停止後に保存:

```text
.dump /ma scratch\debug_dumps\experiment_id_av.dmp
```

- `/ma` は全メモリ・ハンドル・アンロード済みモジュール情報を含む詳細ダンプ。
- ダンプにはゲーム RAM・パス・実行中データが含まれる可能性がある。GitHub へ commit・push・公開しない。ローカル専用フォルダで管理する。

## WER / PageHeap / TTD の使い分け

- WinDbg ライブデバッグ: 最初の直接捕捉に使う。
- WER LocalDumps: WinDbg を接続していない別実験で自動フルダンプ取得に使う。WinDbg と同時利用を前提にしない。
- WER LocalDumps の `HKLM` 設定は管理者権限が必要。通常 Release 再現用 exe を置き換えない。
- PageHeap: heap 破壊が疑われる場合の後続実験。メモリ配置と実行時間を変えるため、通常の Release PDB 再現後でないと使わない。
- TTD: 通常のダンプでは分からない過去の破損経路を追う最後の手段。記録・負荷が大きい。

## PS2Recomp 特有の native / guest 対応

WinDbg で native 側が停止した後は、次を突き合わせる。

1. native faulting function / call stack / register。
2. `lmv` で確認した exe/driver/module。
3. runner log の `[guest-branch:missing-target]`、`[EeScheduler:missing-target]`、`[r004:diag]`、PC・RA・SP・GPR。
4. PS2Recomp generated function。例: guest candidate `0x23f6f0` は `sub_0023F5D0_0x23f5d0` 内の label として生成される。
5. dispatch table: B1 では table slot は null、B3 では slot が generated function を指す。

特に注意:

- `last_pc=0x23f6f0` だけでは candidate 正常 dispatch を意味しない。candidate none でも同じ last_pc が観測されうる。
- dispatch 回数を数えず、entry 直後 PC・delay slot・命令遷移・後続進行を確認する。

## 実施順序

1. A baseline: `case=False label=False register=False`。
2. B1 generated only: `case=True label=True register=False`。
3. B2 register only は wrong prologue 危険が高い。B1/B3 を確認してから実施可否を判断する。
4. B3 both: `case=True label=True register=True`。
5. 各構成で boot probe logs を取り、初期化・loadELF・before-run での差を見る。
6. guest execution 実験は長時間 run が必要な段階に限定する。
7. AV が出たら WinDbg live debug で second chance AV を捕捉し、`.dump /ma` 保存。
8. native stack と guest dispatch log を対応付け、原因を generated code / table entry / runtime / external DLL / heap memory / driver へ分類する。
