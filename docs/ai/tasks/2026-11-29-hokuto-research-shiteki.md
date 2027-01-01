**Status**: 進行中（diag128で0x1fb5f0 apply/run完了。terminal 0x1fb510、vblank30700横ばい、DriveReview Stage3 grouping完了）
**Next Action**: R004 dispatch candidate loop（docs/ai/reference/r004-dispatch-candidate-loop.md）に従いdynamic entry供給の観測を継続。Stage3/Ninjaベンチマークは完了済みのため次アクションから外す
**Date**: 2026-11-29
**Origin**: remote received
**Source**: 2026-11-29-hokuto-research-shiteki.md
**Received**: 2026-11-29

長期タスク指示：PS2Recomp移植プロジェクトのクラッシュ原因特定・R010修正・R004 dispatch改善・R011決定性調査・性能改善

0. 全体目的と優先順位

現在の実験ブランチ "experiment/r010-callback-stack-isolation" において、PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』のWindowsネイティブ実行環境を安定させ、タイトル画面からゲーム本編へ進行できる状態を目指す。

現状は、PS2Recompによる静的再コンパイル、runnerの起動、PS2ランタイムの初期化、一定のゲーム処理進行までは実現しているが、動的ディスパッチの未解決、起動時アクセス違反、決定性の不足などが残っている。

今回から、クラッシュ調査の方法を変更する。

これまでのようにcandidateを登録して長時間runnerを実行し、ログの最後のPCを見て推測するだけではなく、Windowsの例外情報・クラッシュダンプ・起動フェーズごとの実行記録を取得し、実際に落ちた命令と呼び出し経路を確認する。

優先順位

優先度| 対象| 目的
P0| クラッシュ調査基盤| アクセス違反の例外アドレス・スタックを取得
P0| 起動フェーズ切り分け| initialize / loadELF / runのどこで落ちるか確定
P0| R010| 進行中のheap guardテストを完了し、安全性を確認
P1| R004| "0x23f6f0" candidateの因果関係を隔離実験で確定
P1| R011| state hashの不足を修正し、非決定性の発生源を特定
P2| 性能改善| 大幅な変更を避け、runtimeのホットスポットを改善
P2| その他の監査| stub誤分類、path問題、診断負荷、ドキュメント不整合等

実行中のビルド・テスト・runnerは保護すること。R010のテストを不必要に停止せず、クラッシュ調査は独立したbuild directoryとログを使って並行準備する。

一つの作業の完了待ちだけで全体作業を止めない。安全に独立実施できる作業はまとめて進める。

---

1. 作業開始時の状態確認

最初に、実際のローカル環境とGitHubの状態を確認する。

- Gitブランチ・HEAD・最新commit
- tracked working treeの変更
- scratch vendorとtracked snapshotの差分
- 現在の生成コード・register tableの内容
- 実行中のビルド・runner・unit testプロセス
- 既存の実行ファイル・ログ・statusファイル
- 各成果物の生成時刻とSHA-256
- 実際にビルドに使用したソースと設定

GitHub上の記録とローカル環境の実態を混同しないこと。

特に、ローカルでR004の"0x23f6f0"登録を戻した状態と、GitHub上のcommit履歴を区別する。現在のHEADの内容を実際に確認してから実験基準を決める。

既存成果物を上書きしない。ビルド・runnerの実行中プロセスを理由なく停止・再起動しない。

---

2. 最優先：Windowsアクセス違反の直接調査

2.1 現状と問題

過去の実験記録では次の結果になっている。

実験| "0x23f6f0" candidate| 結果
run105| 登録あり| "0xC0000005"
run106| 登録あり| "0xC0000005"
run107| 登録なし| "exit:0"

run105・106のログは約490バイトで、末尾には以下の警告が残っている。

"WARNING: GLFW: Failed to determine Monitor to center Window"

ただし、このGLFW警告はアクセス違反の発生地点を示すものではない。

これまでのログでは、以下が取得できていない。

- Exception address
- Fault address
- Faulting module
- Faulting thread
- Call stack
- CPU register state
- 例外が発生した初期化段階

この情報を取得できなければ、candidate登録、generated code、runtime初期化、GLFW/raylib、Audio、GPUドライバ、heap破壊などを確実に区別できない。

以後、クラッシュ原因の判断はログ末尾の警告や終了コードだけに依存しないこと。

2.2 WERによるクラッシュダンプ取得

Windows 10環境で、まずWindows Error Reporting（WER）のLocalDumps機能を用いて、"ps2EntryRunner.exe" のフルダンプを取得する。

候補の保存先は次とする。

"C:\HokutoCrashDumps"

設定の例：

$dump = "C:\HokutoCrashDumps"
New-Item -ItemType Directory -Force -Path $dump | Out-Null

$key = "HKLM:\SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\ps2EntryRunner.exe"
New-Item -Path $key -Force | Out-Null

New-ItemProperty -Path $key -Name DumpFolder -PropertyType ExpandString -Value $dump -Force
New-ItemProperty -Path $key -Name DumpCount -PropertyType DWord -Value 10 -Force
New-ItemProperty -Path $key -Name DumpType -PropertyType DWord -Value 2 -Force

実施条件：

- 既存のLocalDumps設定があれば、最初に内容を記録して保護する。
- 既存設定を無断で上書きしない。
- HKLM変更に管理者権限が必要な場合は、許可された手順で行う。
- 権限不足の場合は無理に回避せず、必要な操作だけをユーザーへ提示する。
- 実験終了後は追加した設定を整理し、既存設定を復元する。
- ダンプファイルはリポジトリへ入れない。
- メモリ内容を含むため、外部公開・pushしない。

WERでダンプが得られない場合は、WinDbgからの直接起動・attachなど代替手段を調査する。

2.3 ReleaseビルドにPDBを付ける

クラッシュの再現性を保つため、Debugビルドへの単純切り替えは行わない。

現在のRelease最適化を可能な限り維持したまま、デバッグシンボルを追加する。

基本方針：

設定| 方針
"/O2"| 維持
"/Ob2"| 維持
"/Oi"| 維持
"/GL"| 原則維持
"/LTCG"| 原則維持
"/Zi"| 追加
"/DEBUG:FULL"| リンク時に追加
"/MAP"| 追加を推奨
"/OPT:REF"| 維持
"/OPT:ICF"| 維持
"/arch:AVX2"| 現行条件を維持
"/GS-"| 最初の再現実験では変更しない

実際のCMake targetとコンパイルコマンドを調べ、"ps2_runtime"、runner、生成コードを含む必要なオブジェクトにシンボル情報が付くようにする。

特に、EXEだけでなく、クラッシュする可能性があるruntime・generated function側のPDB情報も確保する。

ビルド設定の変更が元のクラッシュ再現性に影響しないことを確認する。PDB追加前後で差が出る場合は、その差を記録する。

各実験の次の成果物を同一識別子で保存する。

- EXE
- PDB
- MAP
- ELF
- source commit
- build log
- 実行ログ
- SHA-256

EXEとPDBが完全に対応するよう管理する。異なるビルドのPDBを混ぜない。

2.4 WinDbgでの解析

ダンプ取得後、WinDbgで最低限次を確認する。

!analyze -v
.exr -1
.ecxr
r
kv
lm

必要に応じて次も確認する。

!address <fault_address>
u <exception_address-20>

確認内容：

1. ExceptionCode
2. ExceptionAddress
3. Access violationの読み取り・書き込み・実行の区別
4. Faulting module
5. Faulting thread
6. Call stack
7. 例外発生時のレジスタ
8. 不正なアクセス先アドレス
9. 関連する関数・メモリ領域

可能なら、faulting instructionを逆アセンブルし、ソースコード・PDB・MAPと照合する。

アクセス違反をC++例外の"catch(...)"で回復させる方針は採用しない。MSVCの通常のC++例外処理とSEHの違いを踏まえ、必要な例外情報を取得して原因を特定する。

安易に"/EHa"へ変更し、アクセス違反後も実行を続けるような実装は行わない。

2.5 ダンプ解析後の分類

原因を次のカテゴリに分類する。

- runner内部の登録テーブル・関数ポインタ
- generated code
- runtime初期化
- GLFW / raylib / OpenGL
- Audio関連
- GPUドライバ
- heap / stack / メモリ破壊
- その他の依存DLL
- 原因未確定

原因未確定の場合は、確定した事実と推測を分けて記録し、次の検証を定める。

---

3. 起動フェーズ別probeの実装

3.1 目的

これまでのR004調査は、通常の長時間runner実行に依存していた。

しかし今回のクラッシュは、ゲームの処理開始前に起きている可能性がある。

そのため、ゲーム実行ループに入らずに初期化・ELFロードまでを確認できる短時間probeを作成する。

3.2 現在の起動処理

"main.cpp"では、概ね次の順序になっている。

1. 実行ファイル引数・ELFパスの確定
2. "PS2Runtime"生成
3. "runtime.initialize()"
4. "runtime.loadELF()"
5. "[r004:diag] missing-stop-limit" の設定
6. "runtime.run()"
7. heap callback margin summary

"runtime.initialize()"内部では次の処理が行われる。

- "m_memory.initialize()"
- "syncCoreSubsystems()"
- "SetConfigFlags()"
- "InitWindow()"
- "InitAudioDevice()"
- "SetTargetFPS()"
- debug UI初期化

"[r004:diag]"のログは"initialize()"と"loadELF()"の後に出力される。

したがって、最後にGLFW警告が記録されたことだけでは、クラッシュがDISPLAY初期化より前か後かを判断できない。

3.3 起動probeの種類

以下を用意する。

Probe A：Runtime initialization only

"PS2Runtime"生成から"runtime.initialize()"完了までを実行する。

"runtime.loadELF()"と"runtime.run()"は実行しない。

目的：

- PS2メモリ初期化
- core subsystem binding
- Window初期化
- Audio初期化
- Debug UI初期化

これらの正常終了を確認する。

Probe B：ELF loading only

Probe Aに加えて"runtime.loadELF()"まで実行する。

"runtime.run()"は実行しない。

目的：

- ELF header解析
- PT_LOAD処理
- ゲストメモリへのロード
- ELF初期PCの設定
- 関連する初期化処理

のどこで異常が起きるかを調べる。

Probe C：Guest execution

Probe Bが成功してから実行する。

通常のR004診断機能を使用し、未登録targetの検出とdispatch進行を観測する。

通常実行への副作用を避けるため、probeは専用の起動引数または診断フラグで切り替えられるようにする。

通常のrunner起動方法は維持する。

probe終了時には既存runtimeの適切なshutdown処理を使用し、単純な強制終了でcleanupを省略しない。

3.4 初期化段階の詳細ログ

各処理の前後に即時flushされるログを追加する。

例：

[boot] enter=m_memory.initialize
[boot] exit=m_memory.initialize

[boot] enter=syncCoreSubsystems
[boot] exit=syncCoreSubsystems

[boot] enter=SetConfigFlags
[boot] exit=SetConfigFlags

[boot] enter=InitWindow
[boot] exit=InitWindow

[boot] enter=InitAudioDevice
[boot] exit=InitAudioDevice

[boot] enter=SetTargetFPS
[boot] exit=SetTargetFPS

[boot] enter=debugUiInitialize
[boot] exit=debugUiInitialize

[boot] enter=runtime.loadELF
[boot] exit=runtime.loadELF

[boot] enter=runtime.run

ELFロード内部についても、program header・segment単位で必要な境界を記録する。

可能なら以下も付加する。

- timestamp
- thread ID
- stage ID
- ELF segment番号
- address range
- 処理前後のメモリ範囲

ログを大量に出しすぎない。クラッシュ箇所の判別に必要な境界に限定する。

各probeの実行回数は複数回とし、再現性を確認する。

---

4. R004："0x23f6f0" candidateの因果関係を隔離検証

4.1 現在までの確定事項

記録されているcandidateは以下。

- address："0x23f6f0"
- 分類："REGISTER_BLOCK_ENTRY"
- function range："0x23F5D0–0x23FDD0"
- generated function："sub_0023F5D0_0x23f5d0"
- 追加case："case 0x23f6f0u"
- 追加label："label_23f6f0"
- register slot："327098"
- raw candidate audit：PASS
- combined audit：PASS
- tracked snapshot audit：PASS

run105・106ではcandidate登録ありで起動時アクセス違反が発生した。

run107はcandidate登録を戻した状態で終了コード0になった。

ただし、run107でも"last_pc=0x23f6f0"だった。

このため、次の点を厳守する。

"last_pc=0x23f6f0"になっただけではcandidateの正常実行・通過とは判断しない。

candidateなしのrun107でも同じPCが記録されているため、candidate登録によるdispatchと、単なる最後の未登録target報告を区別する。

また、現在の静的検証でアドレス・範囲が妥当でも、runtimeでの実行が正しいことは別途証明する必要がある。

4.2 A/B実験を生成コードと登録処理に分離する

候補登録の有無だけではなく、generated codeとregister tableの影響を分離する。

以下の構成で隔離ビルドを作成する。

構成| generated case/label| register table| 目的
A| なし| なし| baseline
B1| あり| なし| generated function変更の影響
B2| なし| あり| register table変更の影響
B3| あり| あり| candidate全体の影響

B1・B2では、まずProbe A/Bまでの起動・ロードを確認する。guest dispatchを実行する場合は、意図しないdispatchや未定義経路に入らないよう、実験の安全条件を確認する。

B3では起動・ELFロードが成功した後に、初めてguest executionでcandidateへの実際の到達を確認する。

実験形式

A → B1 → A → B2 → A → B3 → A の順で実施する。

各条件は少なくとも複数回実行し、結果にばらつきがある場合は再現性確認を行う。

各構成の条件：

- 同一の基準source commit
- 同一のELF
- 同一の起動引数
- 同一の環境変数
- 同一のcompiler/linker条件
- 同一の依存ライブラリ
- 同一のrunner設定

candidate変更以外の差分を作らない。

ビルドディレクトリは構成ごとに分離する。古いobject fileの使い回しや、異なる構成の生成物の混在を防ぐ。

各構成について以下を保全する。

- EXE hash
- PDB hash
- MAP hash
- ELF hash
- ソース差分
- build log
- boot probe log
- dump
- 実行結果

4.3 candidateの実際のdispatch確認

B3がProbe A/Bを通過した後、guest executionで以下を記録する。

- candidate entryへのdispatch回数
- candidate entryの実行記録
- entry直後のPC
- entry以降のPC遷移
- GPR / SP / RAの必要な状態
- branch delay slotの処理
- その後の処理進行状況
- run107との差

dispatchされた事実だけで成功扱いしない。

candidate entryから正しい命令列が実行され、処理が進行したことを確認する。

4.4 クラッシュ原因の判定

各構成の結果から次を切り分ける。

- B1だけ失敗：generated function変更の影響を重点調査
- B2だけ失敗：登録テーブル・関数ポインタ・初期化の影響を重点調査
- B3だけ失敗：生成コードと登録処理の組み合わせを調査
- すべて成功：過去のビルド差分・一時的要因・再現条件を調べる
- Aも失敗：candidate以外の環境差・runner・依存ライブラリ等を調べる

単発のAVだけでGitHub HEADのcandidate commitをrevertしない。

クラッシュダンプ・再現性・ソース差分を基に判断する。

---

5. クラッシュ原因ごとの追加調査

ダンプから原因が絞られた場合、次の方針を適用する。

5.1 登録テーブル・関数ポインタ

- tableの確保サイズ
- index計算
- slotの範囲
- 重複登録
- null / invalid function pointer
- 型と呼び出し規約
- 初期化順序
- 同時アクセスの可能性
- 登録先の関数が実際に存在するか

を確認する。

5.2 generated function

- caseとlabelの配置
- switch内の制御フロー
- PCと命令境界
- GPR初期状態
- SP / RA
- HI/LO
- branch delay slot
- 関数の呼び出し規約
- 関数途中からのentryに必要な前提条件

を確認する。

静的なentry addressの妥当性だけでなく、runtime contextの整合性を検証する。

5.3 GLFW / raylib / OpenGL / Audio

ダンプのfaulting moduleとcall stackから該当する場合のみ調査する。

最後のGLFW警告だけで原因扱いしない。

"InitWindow"、OpenGL context生成、Audio device初期化などを段階的に調べる。

5.4 heap / stack破壊

heapやstackが疑われた場合は、R010と関連するかを確認する。

必要なら別の診断用Release buildでMSVC AddressSanitizer等を検討する。

ASanは別ビルドとし、通常のReleaseクラッシュ再現用実行ファイルを置き換えない。

"/GS-"、"/Qspectre-"など既存設定を変更する実験は、元の再現条件を保全した上で別条件として扱う。

PageHeap等もメモリ破壊が疑われた場合に限定して使う。

---

6. R010：heap guard unit testとtracked統合

6.1 現在の報告状態

前回の記録では以下。

- "r010_heap_guard_diag63_tests"：build "exit:0"
- executable：
  "scratch\build\PS2Recomp\ps2xTest\Release\ps2x_tests.exe"
- guard0 test：
  name "r010_heap_guard_tests_guard0"
  PID "16736"
  log "scratch\r010_heap_guard_tests_guard0.log"
  status "scratch\r010_heap_guard_tests_guard0.status"

これは前回報告時点の状態である。最初に実際のプロセス・status・ログを確認し、既に終了していれば結果を確定する。

"exit:0"だけでテスト成功と判断しない。実際のテスト件数・成功件数・失敗件数を確認する。

6.2 guard0 / guard1

guard0の結果を確認後、"PS2X_GUEST_HEAP_GUARD=1"でも同じテストを実行する。

guard off/onそれぞれの条件とログを分離する。

失敗した場合は、追加testの不備、runtime修正の不備、無関係な既存test失敗を区別する。

6.3 必須テスト

1. malloc後にcallback stackをreserve
2. callback stack reserve後にmalloc
3. reallocの隣接free blockへのin-place拡張
4. callback topを下げた状態でのrealloc
5. 境界完全一致
6. 1アラインメント単位の重なり
7. mallocとcallback stack reserveの並行実行
8. guard off/on両方の動作
9. "excludeAsyncCallbackStackRange" の同期
10. mutexロック順序、デッドロック、再入可能性

特に以下を確認する。

- heap確保とcallback stack予約が互いの既存使用領域を考慮する。
- reallocのin-place拡張で検査が漏れない。
- check/reserve間のTOCTOUがない。
- 失敗時にheap metadataやcallback stack topが破損しない。
- watermark、minGap、guardHitsが正しい。
- guard offでも計測と境界検出が正常。
- guard onで重複を拒否・skipできる。
- mutex順序が全経路で整合している。

6.4 runner regression

unit test完了後、diag63のexeでrunner regressionを実施する。

run107と比較する項目：

- exit code
- last_pc
- DISPLAY初期化
- heapEnd
- maxAllocEnd
- callbackTop
- minGap
- allocFailCount
- guardHits
- guard mode

run107の記録値：

exit:0
last_pc=0x23f6f0
heapEnd=0x1fcb180
callbackTop=0x1fd8000
minGap=0x10e80
allocFailCount=0
guardHits=0
guard=off

比較のため、次の条件を必ず記録する。

- executable SHA-256
- ELF SHA-256
- 起動引数
- 環境変数
- build conditions
- log
- 終了状態

heap summaryの完全一致だけを合否条件にしない。実際の非重複、allocation failure、guard hits、minGap、既存runner動作への影響を総合評価する。

6.5 tracked snapshotへの統合

以下を満たした場合に限りscratch修正をtracked snapshotへ統合する。

- guard0 PASS
- guard1 PASS
- 必須boundary tests PASS
- runner regression PASS
- mutex・並行実行の安全性に重大な問題なし
- tracked差分レビュー完了

統合後も通常buildとunit testを再実行する。

scratchでのみ成功した内容をtracked反映済みと記録しない。

---

7. R011：state hashと決定性の改善

7.1 現在の状況

同一環境での反復実行において、RAM・CPU context・scheduler状態の早期発散が確認されている。

また、"PS2X_GUEST_VIRTUAL_CLOCK"や"PS2X_SCHED_DETERMINISTIC"の導入だけでは決定性が回復していない。

現時点ではNON_DETERMINISTICとして扱う。

7.2 実装前監査

実際の構造体と更新経路を確認する。

対象：

- "R5900Context"全フィールド
- GPR全体
- HI/LO、HI1/LO1、SA
- COP0 / COP1 / COP2
- FPU / VU0
- LL/SC予約状態
- "in_delay_slot"
- "branch_pc"
- EE thread状態
- scheduler ready queue
- pending invocation
- deadline / event / alarm
- semaphore / event flag
- IOP
- DMA / GIF / VIF / GS

ソースに存在するフィールド・型・意味を確認してから実装する。

7.3 canonical hash

raw struct hashingを廃止し、明示的なfield-by-field hashingに移行する。

- paddingを含めない
- 未初期化領域を含めない
- process固有pointerを直接含めない
- host依存データを含めない
- queueの要素と順序を含める
- eventやdeadlineを正規化する
- threadごとの状態を含める
- 同一状態から同じcanonical representationを作る

まずEE CPU contextとschedulerから実装する。

その後、IOP / GS / DMA / VIF / VU等へ段階的に拡張する。

7.4 snapshot整合性

ハッシュ対象を取得する際、状態が他スレッドから同時変更されないことを確認する。

CPUとschedulerのsnapshotが同じ論理時点を表すようにする。

既存のthread ownership、mutex、safe pointを監査し、安易にmutexを追加してdeadlockを誘発しない。

7.5 発散箇所の特定

同一のexe、ELF、入力、環境変数で複数回実行する。

以下を記録する。

- 最初に発散したvblank / frame
- 最初に異なるRAM region
- 最初に異なるCPU register
- 最初に異なるscheduler state
- 最初に異なるqueue item / order
- 発散直前PC
- 発散直前の実行経路

カテゴリ別hashとfirst-difference diagnosticsを用意する。

state hashが一致したことだけで決定性達成としない。

最終目標はSaveState/LoadStateとrollback再実行の一致である。

---

8. PS2Recomp生成物の性能改善

8.1 方針

ゲームコードや生成コードの大規模な書き換えを優先しない。

現在のRelease設定ですでに有効になっている最適化を確認し、同じ効果の設定を重複追加しない。

特に現在のPS2Recomp Release設定には、次のような最適化が含まれている。

- "/O2"
- "/Ob2"
- "/Oi"
- "/GL"
- "/LTCG"
- "/OPT:REF"
- "/OPT:ICF"
- "/arch:AVX2"
- "/fp:fast"

このため、単に最適化フラグを追加するだけで大きな改善が得られるとは考えない。

既存設定・実際のcompiler command・targetへの適用状況を確認してから判断する。

8.2 参考事例の確認

PS2Recomp利用例のRecomp-Dominationでは、GS描画処理のブロック単位最適化やVU1 interpreterの処理単位最適化により、描画場面で約4割、タイトル画面で約6割の性能改善が報告されている。

参考：
"https://github.com/pedrohenrique505/Recomp-Domination"

ただし、他タイトルの数値を本プロジェクトにそのまま適用できるとは限らない。

実装方式・データ形式・GSメモリ配置・測定条件を調べ、本プロジェクトのコードに適用できるか評価する。

8.3 現在のGS CPU backendを監査

現行の"gs_cpu_backend.cpp"には既に次の最適化がある。

- "classifyAlphaTest()"のinline化
- "WriteSpanFor()"によるピクセル処理のbatch化
- "DrawSprite()"のspan単位の処理
- raster workerによる並列化
- "ClearFramebufferNow()"の行単位・worker並列化
- texture page cacheによる処理
- 一部のSIMD処理

既存機能を把握せずに、同じ最適化を再実装しない。

特に、GSのPS2固有のVRAM swizzle、PSM、texture cache、alpha test、frame/depth mask等の意味論を壊さないこと。

8.4 性能測定

最初に診断有効・無効のcontrol buildを別々に用意する。

"PS2X_ENABLE_AGRESSIVE_LOGS=OFF" を含め、実際に診断負荷を除外できる設定を確認する。

同一ELF・同一条件で比較する。

記録項目：

- guest VPS
- host FPS
- EE処理時間
- GS処理時間
- IOP処理時間
- GS raster時間
- worker待機時間
- primitive数
- processed pixels
- ログ量
- CPU使用率

診断出力を減らすために、ゲーム処理やDMA/GIF/VIF/framebuffer更新を省略しない。

8.5 低リスクの性能実験

次を優先して隔離実験する。

1. "PS2X_GS_THREADS" の1、2、4、6、8等の設定比較
2. GS raster workerのスケーリング確認
3. "ClearFramebufferNow()"のpixel単位処理の改善余地
4. "CopyFrameToHostRgba()"等のframe readback経路
5. "DrawSprite()" / "DrawTriangle()"のspan処理
6. VU1処理系のhotspot
7. 生成EE関数のprofile結果

現在のコードで既に存在するbatch化や並列処理を評価し、さらに改善できる箇所だけを変更する。

"memcpy"による高速化は、GSメモリ配置が連続領域であることを確認した範囲だけに適用する。PS2のVRAM配置を無視して単純な連続コピーに置き換えない。

全体へ無条件に高最適化を適用せず、profile結果に基づいてホットスポットに限定する。

変更前後で描画結果・framebuffer・ゲーム進行が一致することを確認する。

8.6 性能改善の採用基準

- 同一環境・同一ELFで測定
- 複数回の再現性
- 実際のゲーム処理を省略していない
- 画面・メモリ結果が一致
- 診断負荷と実際の性能を分離
- 性能向上が計測誤差を超えている

効果のない最適化や、正確性を損なう最適化は採用しない。

---

9. 追加監査

主作業を妨げない範囲で次を継続する。

9.1 PS2Recomp analyzerのstub誤分類

現行TOMLのstub 159件を確認する。

各stubについて命令列、呼び出し元、引数・返り値の利用方法、host stub実装を照合する。

分類：

- 正当なライブラリstub
- ゲーム固有処理の誤分類
- 判定保留

対象は"scePad2Read"、"scePad2GetButtonProfile"、"scePad2GetState"、"sceSDC"、"sceMcInit"等を含む。

名前だけで判断しない。一括解除しない。隔離した生成環境で個別に比較する。

9.2 診断用static counterのスレッド安全性

runtime診断コードのstatic counterについて、実際の呼び出しスレッドを確認する。

本当に複数スレッドから共有されるものだけをatomic化・thread local化・mutex保護する。

全カウンタを機械的に変更しない。

9.3 invalid "0xFF" path

"CD.cpp"の"\\DATA\\HK_B.BIN;1"置換は暫定workaroundとして維持する。

以下を調査する。

- guest側path生成
- 文字列終端
- 文字コード
- buffer内容
- sprintf等のstub
- "HK_I.IDX"等への影響

根本原因を確定する前にworkaroundを削除しない。

9.4 PS2Recomp scratch patchの再現性

固定SHAのPS2Recompを基準に、scratch vendorとtracked snapshotを比較する。

patchに含まれない変更、再生成手順、依存関係を一覧化する。

クリーンな隔離cloneで再構築できることを確認する。

稼働中のscratchを再構成・破壊しない。

9.5 candidate ledgerとドキュメント

candidateごとに次を区別する。

- harvest済み
- static audit PASS
- generated code適用済み
- register table登録済み
- build済み
- runtimeでdispatch確認済み
- entry以降の処理通過確認済み

単なる登録や静的auditをruntime成功扱いしない。

---

10. ドキュメント・Git管理

作業の進展に合わせて以下を更新する。

- "AGENTS.md"
- "docs/ai/current-task.tsv"
- "docs/ai/tasks/2026-11-28-hokuto-audit-remediation.md"
- "docs/ai/tasks/2026-11-26-r004-instruction-coverage.md"
- "docs/ai/reference/r004-dispatch-candidate-loop.md"
- "docs/ai/reference/ps2recomp-scratch-environment.md"
- R010・R011関連のreference
- 必要なら"docs/ai/decisions/"

特に以下の不一致を解消する。

- AGENTS.mdに残るR004の古いblocker・run104状態
- run105/106のcandidate登録ありのAV
- run107のcandidate登録なしの終了コード0
- local snapshotとGitHub HEADの差
- diag63 buildとheap unit testの進捗
- R010 scratchとtrackedの差
- R011の決定性が未達成である事実

記録では必ず以下を区別する。

1. GitHub HEADに反映済み
2. tracked working treeの未commit変更
3. scratchだけで確認
4. build成功
5. unit test成功
6. runner完了
7. runtimeでの動作確認
8. ゲーム内での動作確認
9. 仮説
10. 再現性のある確定事実

ダンプや個人環境のパス、機密性のあるメモリ内容をGitHubへpushしない。

commit前にdiffを確認する。無関係な変更を混在させない。upstreamのPS2Recompへpushしない。

---

11. 自律作業方針

以下を厳守する。

- 現在進行中のR010 unit testや既存runnerを理由なく停止しない。
- クラッシュ調査は独立したbuild directory・ログ・実行ファイルで行う。
- 既存成果物・baseline・ログを上書きしない。
- 実験条件を記録し、再現可能にする。
- 一つの作業の完了待ちだけで停止しない。
- ビルド中は静的監査、ログ解析、テスト準備、ドキュメント整備を並行する。
- 単独で安全に進められる実装・検証を細かくユーザー確認待ちにしない。
- 一度に複数の原因候補を変更しない。
- 原因が不明なまま大規模revertしない。
- scratchでの成功をtracked統合済みと扱わない。
- 既存の承認済み方針を再度質問しない。
- 破壊的・不可逆・権限が必要な操作は安全性を確認し、必要な場合のみユーザーに判断を求める。

長時間のrunnerを使う必要があるのは、実際のguest executionやR004の進行確認など、長時間実行が必要な段階に限定する。

起動時クラッシュの調査はProbe A/Bとダンプ取得を優先し、不要な長時間runner実行を避ける。

---

12. 作業終了・次段階への移行条件

クラッシュ調査

- Release PDB付き再現環境が用意されている。
- WERまたは代替手段でダンプが取得できる。
- 例外コード・例外アドレス・fault address・module・thread・stackが確認できる。
- initialize / loadELF / runのどの段階か判定できる。
- candidateの変更による影響をA/Bで分離できる。
- 原因が確定した場合は局所修正と回帰試験が完了している。

原因が確定できない場合も、取得できた証拠と次の具体的な実験条件を残す。単なる推測で終わらせない。

R010

- guard0 PASS
- guard1 PASS
- 必須テストPASS
- runner regression PASS
- tracked統合可否の判断完了
- 統合後のbuild・test完了

R004

- "0x23f6f0"の起動時クラッシュ原因を再現性のある形で整理
- candidate登録の影響をgenerated codeとregister tableに分離
- 実際のdispatchとentry以降の処理進行を確認
- candidate維持・修正・撤回の判断根拠を記録

R011

- CPU contextとschedulerのcanonical hash実装
- snapshot整合性の確認
- 発散時点のfirst-difference取得
- IOP / GS / DMA等への拡張計画と実施状況を明確化

性能改善

- 診断無効control buildとの比較
- GS・EE・IOP等の負荷切り分け
- 低リスクの改善案を隔離検証
- 画面・メモリの正確性を維持した性能向上の確認

最終報告

以下を報告する。

- クラッシュの再現条件と原因
- ダンプ解析結果
- PDB・probeの成果
- R010のunit testとrunner regression結果
- R010のtracked統合結果
- R004 candidateのA/B実験結果
- R011の決定性調査結果
- 性能計測と改善結果
- 変更ファイル・commit hash
- push済み／未pushの区別
- scratchに残る未統合変更
- 次の優先作業

すべてが完了していない場合も、完了事項と未完了事項を分離して報告する。

最終目標は、runnerが終了コード0を返すだけではなく、PS2ゲームの処理を正しく再現し、タイトル画面からゲーム本編へ安定して進行できるWindows版を構築することである。

クラッシュ・メモリ破壊・dispatch不整合・非決定性を曖昧なまま放置せず、実際の例外情報、ソースコード、再現実験に基づいて解決すること。

## 実施記録（2026-11-29）

- `r010_heap_guard_diag63_tests_fix2` 完了: `exit:0`、test exe `scratch/build/PS2Recomp/ps2xTest/Release/ps2x_tests.exe` = `5,094,912` bytes @ `2026-11-29 14:17:52`。
- heap guard tests 完了: `r010_heap_guard_tests_fix2_guard0_diag` と `r010_heap_guard_tests_fix2_guard1_diag` が `exit:0`、`Total Tests: 529` / `Passed: 529` / `Failed: 0`。
- `scratch/vendor/PS2Recomp/ps2xTest/src/ps2_runtime_kernel_tests.cpp` の旧 test 定数誤りが原因で、runtime 側の失敗ではなかった。`reserveAsyncCallbackStack` overlap test の確保サイズを `0x00020000u` に、`guestRealloc` extension test の heapEnd期待値を `PS2_RAM_SIZE` に修正済み。
- VU0 macro test の失敗原因は test working directory からの相対探索不足。`scratch/vendor/PS2Recomp/ps2xTest/src/code_generator_tests.cpp` に `scratch/vendor/PS2Recomp/ps2xRecomp/include/ps2recomp/instructions.h` を candidate pathとして追加し、修正後 test 成功。
- diag63 runner regression を `r010_diag63_runner_guard0_diag` で起動中。log `scratch/r010_diag63_runner_guard0_diag.log` は `972,238` bytes @ `2026-11-29 14:35:53`、status は `running`。現行 log 末尾付近では `vblank=700`, `heapEnd=0x1fcb180`, `[r011:state-hash] vblank=700 eeCycle=3440709300` を確認済み。完了通知を待ち、run107 の `last_pc` / heap summary / harvest と比較する。
- R004 candidate 隔離用 helper を `tools/analysis/r004/r004_candidate_isolation_apply.py` に追加。現行 scratch vendor 状態 audit 結果は `case=False label=False register=False mode=A`。
- PS2Recomp scratch patch を `tools/analysis/patches/ps2recomp-scratch-modifications.patch` へ同期。`patch_files=15`, `verify_probe applied_files=15`, `gap_files=0`。
- PDB付きRelease probe準備用 script を `tools/analysis/crash/prepare_pdb_release_build.ps1` に追加。syntax check として vendor missing 分岐を実行し、configure 前終了を確認。実際の PDB build directory 作成は runner regression 完了後に行う。
- R011 component hash 拡張方針を `docs/ai/decisions/2026-11-29-r011-state-hash-component-fields.md` に記録。
- `scratch/vendor/PS2Recomp/ps2xRuntime/src/main.cpp` に `PS2X_BOOT_PROBE` による boot phase probe を追加。phase は `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` / `after-run`、env 名と一致した phase で停止する。diag63 runner 実行済みプロセスには影響せず、次回の PDB probe build へ反映予定。
- PDB付きRelease probe configure を `r010_pdb_probe_configure` として scratch build directory 別に開始済み。既存 diag63 runner の log/status はそのまま保護する。configure は `exit:0` / elapsed `4分45秒` / `scratch/build/PS2Recomp_release_pdb` 生成完了。
- diag63 runner regression `r010_diag63_runner_guard0_diag` 完了: `exit:0` / elapsed `16分2秒` / log `1,063,014` bytes @ `2026-11-29 14:43:17` / `tick=6360` / `last_pc=0x23f6f0` / `RA=0x280dd4`。heap summary は `heapBase=0x39b100 heapEnd=0x1fcb180 heapLimit=0x2000000 maxAllocEnd=0x1fcb180 callbackFloor=0x1f00000 callbackTop=0x1fd8000 minGap=0x10e80 worstGap=0xce80 blocks=3 allocCount=3 allocFailCount=0 guardHits=0 guardSkips=0 guard=off` で run107 と同一。log 末尾に `[run] exiting loop` を確認。
- run108 harvest 完了: `python tools/r004/r004_harvest_run_targets.py --log scratch/r010_diag63_runner_guard0_diag.log --out scratch/r004_candidates_diag63_run108.txt` で `candidate_count=1`。候補は `0x0023F6F0` / `REGISTER_BLOCK_ENTRY` / `registered=False` / `code_loc=True`。R010 guard regression と R004 blocker harvest は PASS。
- `r012_pdb_probe_build_diag64` を `scratch/build/PS2Recomp_release_pdb --target ps2EntryRunner` で開始。この build で boot probe と R011 component hash の compile を確認予定。candidate 状態は A のまま。
- 2026-11-29 15:55 時点の PDB build 状態: `r012_pdb_probe_build_diag64` は `state=running` / status `running`。`link` pid `10924` は CPU `7165.61` sec、WS `195,911,680` bytes まで進行。log size は `10,210` bytes のまま変わらず、エラーは未観測。長時間の理由は fresh build directory での全 generated code 再ビルドと `/GL` / `/LTCG` whole-program optimization、`/Zi` / `/DEBUG:FULL` / `/MAP` debug symbol 追加による link-time コスト。
- scratch vendor 変更は恒久 patch へ反映済み: `python tools/analysis/ps2recomp_patch_sync.py ...` 実測 `staged_files=15` / `patch_files=15` / `applied_files=15` / `gap_files=0`。patch には `ps2xRuntime/src/main.cpp` の boot probe と `ps2xRuntime/src/lib/Kernel/EeScheduler.cpp` の `[r011:state-parts]` component hash が含まれる。
- `r012_pdb_probe_build_diag64` 完了: `exit:0` / elapsed `59分4秒` / log `11,322` bytes @ `2026-11-29 16:00:42`。成果物: `ps2EntryRunner.exe` `56,139,776` bytes @ `16:00:38`, `.map` `34,878,021` bytes @ `16:00:39`, `.pdb` `163,172,352` bytes @ `16:00:39`。log error検索 0件、許容 warning は `LNK4006` と `LNK4088`。
- PDB exeで boot phase logs PASS: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` すべて `exit:0`。`after-initialize` で raylib DISPLAY/AUDIO初期化成功、`after-loadelf` で `0x100000-0x39b100` load成功、`before-run` 直前まで到達。初期 AV は初期化・ELF load 以前ではなく `run()` 以降の可能性が高い。
- PDB exeで candidate `none` の component pair 2 run 完了: `r013_pdb_statepair_diag64` / `exit:0`。run1 `1,036,656` bytes @ `16:16:00`, run2 `1,033,341` bytes @ `16:27:31`。両 run `last_pc=0x23f6f0` / `RA=0x280dd4` / heap summary 同一。compare: `hashes=124`, `vblank_range=100..12400`, `common_vblanks=124`, `verdict=DETERMINISTIC`, `fields_first_diff={}`。一致 field には `ctx`, `eeCycle`, `heapEnd`, `ram`, `sched`, `parts_cpu`, `parts_gpr128`, `parts_cop0`, `parts_cop1`, `parts_cop2`, `parts_vu0`, `parts_delay`, `parts_sched`, `parts_ready`, `parts_pending`, `parts_alarm`, `parts_deadline`, `parts_ram`, `parts_heapend` を含む。harvest は run1 / run2 とも `candidate_count=1` / `REGISTER_BLOCK_ENTRY`。
- 読み取り: `PS2X_SCHED_DETERMINISTIC=1` を設定した PDB exe 同一 env 反復では component hashレベルまで一致した。これは env 無し baseline の决定論性回復を証明しない。次は PDB exe で candidate `generated` / `both` の隔離 build/run を実施し、初期 AV が `0x23f6f0` の正しい switch entry 起因か、wrong prologue/table entry 起因かを切り分ける。
- candidate baseline 保存: `ps2EntryRunner.none.exe`, `ps2EntryRunner.none.pdb`, `ps2EntryRunner.none.map` を `scratch/build/PS2Recomp_release_pdb/ps2xRuntime/Release/` へコピー。SHA-256: exe `93B78016046646A2C851AE654D94FB7FD38BCEE45F4C43D873CA05F920FCE114`, map `09001A822D0466448FEDE47948D8E5F7B679788E8DC28F94BF6EB125F7D09CFC`, pdb `6B3A42AA6F556AF05A088EE2FCB1E14EC32C394557263E7CE60CA565EEEA9561`。runner logs: run1 `9551E3243971439C9337DEA54647EA51ACA56A53E894A13FB9D984CB13286AAD`, run2 `5A999B473B6E20F7CFDFEA97F3358385AC280C2E8140D61CBCD5C05233B35B7A`。
- `generated` 隔離 build 開始: `r014_pdb_generated_diag64`。candidate apply 後は `case=True label=True register=False audit=B1`。build 前 audit は `case=False label=False register=False mode=A`。
- `r014_pdb_generated_diag64` 完了: `exit:0`。log 末尾は `コード生成が終了しました。`、許容 warning `LNK4006` / `LNK4088`、error 検索 0件。candidate audit は `case=True label=True register=False mode=B1`。成果物: current exe `56,140,288` bytes @ `17:26:43`, map `34,877,825` bytes @ `17:26:44`, pdb `171,700,224` bytes @ `17:26:44`。
- WinDbg 解析用に debug artifact を original filename で保全: `scratch/debug_artifacts/A_none/ps2EntryRunner.exe|pdb|map`, `scratch/debug_artifacts/B1_generated/ps2EntryRunner.exe|pdb|map`。B1 hashes: exe `52AFD860F5826D7F281D44B664F9DC7194E6CB7EBC8F1E3157C48A4E634AF033`, map `CF5B3EB7C60BDCC6BACEAC11D968F59DEFBB684D585C9AA1CBFC8C470710A95E`, pdb `3D37927F5640DA8BA661FC3BC83DEE6B8363A3CC16AD37D1BB6761D40172D492`。
- B1 exe boot phase logs: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` すべて `exit:0`。log `scratch/boot_probe_B1_diag64_*.txt`。初期化・ELF load・before-run は candidate generated-only でも PASS。
- B1 full run 完了: `r015_pdb_b1_diag64_run` / `exit:0`。runner log `1,044,424` bytes @ `17:44:40`。末尾は `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x23f6f0` から `[r010:heap-callback-summary]`、`[run] exiting loop` まで到達。heap summary は A baseline と同一: `heapEnd=0x1fcb180` / `callbackTop=0x1fd8000` / `minGap=0x10e80` / `allocFailCount=0` / `guardHits=0`。
- B1 vs A baseline state compare: `r011_diag64_pair_run1.log` vs `r015_pdb_b1_diag64_run1.log` で `hashes=124`, `vblank_range=100..12400`, `common_vblanks=124`, `verdict=DETERMINISTIC`, `fields_first_diff={}`。一致 field は `ctx`, `eeCycle`, `heapEnd`, `ram`, `sched` と component `parts_*`。
- B1 harvest: `scratch/r004_candidates_diag65_b1_run.txt` は `candidate_count=1`, `0x0023F6F0 registered=False range=0x0023F5D0-0x0023FDD0 code_loc=True case=True label=True verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=3`。generated-only の case/label が scheduler table entry なしで `0x23f6f0` 通過状態を変えていない。初期 AV は B1 generated-only では再現しない。
- 次実験開始: `r016_pdb_both_diag64` で candidate `both` (`case=True label=True register=True`) build 実行中。目的は B3 の dispatch table entry 追加が初期 AV を再現するか確認すること。
- `r016_pdb_both_diag64` 完了: `exit:0` / elapsed `3時間30分45秒`。log 末尾は `コード生成が終了しました。`、許容 warning `LNK4006` / `LNK4088`、error 検索 0件。candidate audit は `case=True label=True register=True mode=B3`。成果物: current exe `56,140,800` bytes @ `18:33:19`, map `34,877,825` bytes @ `18:33:19`, pdb `172,257,280` bytes @ `18:33:19`。
- B3 artifacts を WinDbg 用に original filename で `scratch/debug_artifacts/B3_both/ps2EntryRunner.exe|pdb|map` へ保全。SHA-256: exe `B00414413F87F8A4C20345F7023CB3615E81D0677628C0DE8293481B7C56F2BF`, map `2FB3294E2A2A4282A3CD52C39506E2348F0B0AB782ECEE92E83B9DFBECFA7A7E`, pdb `58E8DC3554490B97A70121FDA89B67C3E15105DABB18C088B845362AA34F56D9`。
- B3 boot phase logs: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` すべて `exit:0`。B3 register table entry ありでも初期化・ELF load・before-run 前では AV 再現なし。
- B3 full run 完了: `r017_pdb_b3_diag64_run` / `exit:0`。runner log `1,036,859` bytes @ `2026-11-30 1:24:09`。末尾 `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x2394a0`, `Game thread returned. PC=0x2394a0 RA=0x280e2c`, `[r010:heap-callback-summary]` は `heapEnd=0x1fcb180` / `callbackTop=0x1fd8000` / `minGap=0x10e80` / `allocFailCount=0` / `guardHits=0` で A/B1 と同一。初期 AV は B3 でも再現せず、candidate `both` は `0x23f6f0` を通過して blocker を `0x2394a0` へ前進させた。
- B3 trace 内には `... -> 0x280d00 -> 0x23f6f0 -> 0x20d090 -> 0x20d340 -> 0x1cf990 -> 0x1b5ec0 -> 0x238480 -> ... -> 0x2394a0` が現れ、`0x23f6f0` dispatch 以降の進行が確認できた。
- B3 harvest: `scratch/r004_candidates_diag66_b3_run.txt` = `0x002394A0 registered=False range=0x00239440-0x0023A860 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=3`。
- B3 vs A baseline state-hash compare: `vblank_range=100..12400`, `common_vblanks=124`, `verdict=DETERMINISTIC`, `fields_first_diff={}`。ただしこれは state hash 記録区間まで一致する意味であり、最終 scheduler 到達 PC は A/B1 の `0x23f6f0` から B3 の `0x2394a0` へ変化している。
- 次 candidate `0x2394a0` を scratch vendor へ apply 済み: `ps2_recompiled_functions_part_010.cpp` に `case 0x2394a0u` / `label_2394a0`、register 1行追加。raw candidate audit PASS。
- diag67 candidate build 開始: `r018_pdb_diag67_candidate_2394a0_build`。既存 PDB build dir `scratch/build/PS2Recomp_release_pdb` を増分使用。candidate状態: `0x23f6f0` case/label/register と `0x2394a0` case/label/register が scratch vendor に入っている。
- `r018_pdb_diag67_candidate_2394a0_build` 完了: `exit:0` / elapsed `42分46秒`。log 末尾は `コード生成が終了しました。`、許容 warning `LNK4006` / `LNK4088`、error 検索 0件。成果物: exe `56,143,360` bytes @ `2:18:00`, map `34,877,828` bytes @ `2:18:00`, pdb `172,257,280` bytes @ `2:18:00`。
- diag67 artifacts を `scratch/debug_artifacts/diag67_23f6f0_2394a0/ps2EntryRunner.exe|pdb|map` に original filename で保全。SHA-256: exe `FE91B932CFE12E6AEE9892B25BBA0DEC7E2F3B73BBC069571378FA016803D4E3`, map `25EFC74C628D3B373B5314124C521B3E8053CD10F972DE54AAB1270D4C5A42CE`, pdb `17FC13ECD16201E373F13F0A8B2F7E0B55DD00EDEBF11B617B38F39C7C179C39`。
- scratch vendor の `ps2_recompiled_functions_part_010.cpp` に `case 0x2394a0u: goto label_2394a0;` と `label_2394a0:`、`register_functions.cpp` に `g_ps2RecompiledFunctionTable[320806] = sub_00239440_0x239440; // 0x2394a0` を確認。raw candidate audit PASS。
- diag67 boot phase logs: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` すべて `exit:0`。
- diag67 full run 完了: `r019_pdb_diag67_run` / `exit:0`。runner log `1,036,821` bytes @ `2:45:24`。末尾 `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x24f680`, `Game thread returned. PC=0x24f680 RA=0x280dd4`, heap summary は A/B1/B3 と同一。`0x23f6f0` / `0x2394a0` 関連 blocker を超えて scheduler 到達 PC が `0x24f680` へ前進した。
- diag67 harvest: `scratch/r004_candidates_diag67_run.txt` = `0x0024F680 registered=False range=0x0024F560-0x0024F780 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=3`。
- B3 vs diag67 state-hash compare: `vblank_range=100..12400`, `common_vblanks=124`, `verdict=DETERMINISTIC`, `fields_first_diff={}`。ただし scheduler 最終到達 PC は `0x2394a0` から `0x24f680` へ前進。
- 次 candidate `0x24f680` を scratch vendor へ apply 済み: generated part_011 `case 0x24f680u` / `label_24f680`、register slot `343454` / `sub_0024F560_0x24f560`。raw audit PASS。diag68 build 開始: `r020_pdb_diag68_candidate_24f680_build`。
- `r020_pdb_diag68_candidate_24f680_build` 完了: `exit:0` / elapsed `58分26秒`。log 末尾は `コード生成が終了しました。` と `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe`、許容 warning `LNK4006` / `LNK4088`、error 検索 0件。成果物: exe `56,145,408` bytes @ `2026-11-30 03:48:39`, map `34,877,828` bytes @ `03:48:40`, pdb `172,257,280` bytes @ `03:48:40`。artifacts を `scratch/debug_artifacts/diag68_24f680/ps2EntryRunner.exe|map|pdb` に original filename で保全。SHA-256: exe `16389EB39ACF45C044BCAFFDF6EB9A1E1C3CA5285FA320AF7F50D33D35FC520E`, map `480E55F83C1C2D74371A9B2241D15426FA2A06D2DAD1B5D9005A016CAFF80DE3`, pdb `617D4972C98A539B88F14C81113ED751231151DFC57FC0BECEAC10B0F63BEC5E`。
- diag68 boot phase logs: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` すべて `exit:0`。初期 AV は初期化・ELF load・before-run 以前では再現せず。
- diag68 full runner 完了: `diag68_24f680_run` / `exit:0` / log `1,058,150` bytes @ `2026-11-30 04:06:25` / final `[run:tick] tick=6120` / final `[r011:state-hash] vblank=12400` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x1e2160` / `Game thread returned. PC=0x1e2160 RA=0x1d575c`。heap summary は A/B1/B3/diag67 と同一: `heapEnd=0x1fcb180` / `maxAllocEnd=0x1fcb180` / `callbackTop=0x1fd8000` / `minGap=0x10e80` / `allocFailCount=0` / `guardHits=0`。
- diag68 harvest: `scratch/r004_candidates_diag68_run.txt` = `0x001E2160 registered=False range=0x001E20C0-0x001E2D80 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=3`。runtime source は `0x1d5754: jalr $a0`、scheduler `branch_pc=0x2889d8`。
- diag67 vs diag68 state-hash compare: `vblank_range=100..12400`, `common_vblanks=124`, `identical_fields` に `ram`, `ctx`, `sched`, `eeCycle`, `heapEnd`, 全 state-parts を含み `verdict=DETERMINISTIC`, `fields_first_diff={}`。ただし最終 scheduler 到達 PC は `0x24f680` から `0x1e2160` へ前進しており、vblank=12400 以降の dispatch 分岐は state compare で区別できない。
- 次 candidate `0x1e2160` を scratch vendor へ apply 済み: generated part_007 `case 0x1e2160u` / `label_1e2160`、register slot `231510` / `sub_001E20C0_0x1e20c0`。raw audit PASS。combined applied audit は `r004_candidates_diag49_59_applied.txt` + diag66/diag67/diag68 で `candidate_count=89` / `block_count=85` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag69_fast_1e2160_build` として `scratch/build/PS2Recomp` で開始。candidate iteration では PDB build を既定で再ビルドしない。
- `diag69_fast_1e2160_build` 完了通知: status `exit:0` / elapsed `3分42秒` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / error 検索 0件。許容 warning: `C4819`（`EeScheduler.cpp` のコードページ警告）、`LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,489,984` bytes @ `2026-11-30 04:27:59`。
- diag69 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag69 fast runner を `diag69_fast_1e2160_run` として起動。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。runner log は `scratch/diag69_fast_1e2160_run.log`、watch JSON は `scratch/diag69_fast_1e2160_run.watch.json`。
- diag69 fast runner 完了: status `exit:0` / elapsed `12分17秒` / progress `6120` / log `1,058,111` bytes @ `2026-11-30 04:46:19` / final `[r011:state-hash] vblank=12400` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x1e2150` / `Game thread returned. PC=0x1e2150 RA=0x1d570c` / heap summary は A/B1/B3/diag67/diag68 と同一。`0x1e2160` blocker は通過し、scheduler 到達 PC は `0x1e2150` へ前進。
- diag69 harvest: `scratch/r004_candidates_diag69_run.txt` = `0x001E2150 registered=False range=0x001E20C0-0x001E2D80 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x2889e8`、return RA は `0x1d570c`。
- diag69 state compare: `diag67` とも `diag68` とも `NON_DETERMINISTIC`。最初の差は `parts_sched` / `sched` が vblank100、`ram` / `parts_ram` が vblank200、`ctx` / `eeCycle` / `parts_cpu` / `parts_delay` / `parts_gpr128` が vblank2400。`heapEnd`, `ready`, `pending`, `alarm`, `deadline`, `cop0`, `cop2`, `vu0` は一致。原因は fast build track と candidate apply の組み合わせか scheduler core 側の分岐で未確定。
- 次 candidate `0x1e2150` を scratch vendor へ apply 済み: generated part_007 `case 0x1e2150u` / `label_1e2150`、register slot `231506` / `sub_001E20C0_0x1e20c0`。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 で `candidate_count=90` / `block_count=86` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag70_fast_1e2150_build` として `scratch/build/PS2Recomp` で開始。
- `diag70_fast_1e2150_build` 完了通知: status `exit:0` / elapsed `1分41秒` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / error 検索 0件 / 許容 warning `LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,489,984` bytes @ `2026-11-30 04:50:44`。
- diag70 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag70 fast runner を `diag70_fast_1e2150_run` として起動。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。runner log は `scratch/diag70_fast_1e2150_run.log`、watch JSON は `scratch/diag70_fast_1e2150_run.watch.json`。
- diag70 fast runner 完了通知: status `exit:0` / elapsed `11分42秒` / progress `5880` / log `1,051,698` bytes @ `2026-11-30 05:04:22` / final `[r011:state-hash] vblank=12400` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x1e2d30` / `Game thread returned. PC=0x1e2d30 RA=0x1cea3c` / heap summary は A/B1/B3/diag67/diag68/diag69 と同一。`0x1e2150` blocker は通過し、scheduler 到達 PC は `0x1e2d30` へ前進。
- diag70 harvest: `scratch/r004_candidates_diag70_run.txt` = `0x001E2D30 registered=False range=0x001E20C0-0x001E2D80 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x1cea34`、return RA は `0x1cea3c`。
- diag70 state compare: `diag69` vs `diag70` は `DETERMINISTIC` / `fields_first_diff={}`。fast control build track 同士では vblank100..12400 の state-hash が一致するため、diag67/diag68 (PDB track) 対 diag69/diag70 (fast track) の分歧は candidate apply 単独の原因ではなく build track 側の差として扱える。
- 次 candidate `0x1e2d30` を scratch vendor へ apply 済み: generated part_007 `case 0x1e2d30u` / `label_1e2d30`、register slot `232266` / `sub_001E20C0_0x1e20c0`。block 内の直接 callee `0x1d5af0` と source `0x1cea34` / return `0x1cea3c` は登録済み。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 で `candidate_count=91` / `block_count=87` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag71_fast_1e2d30_build` として `scratch/build/PS2Recomp` で開始。
- `diag71_fast_1e2d30_build` 完了通知: status `exit:0` / elapsed `1分31秒` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / error 検索 0件 / 許容 warning `LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,492,032` bytes @ `2026-11-30 05:07:53`。
- diag71 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag71 fast runner を `diag71_fast_1e2d30_run` として起動。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。runner log は `scratch/diag71_fast_1e2d30_run.log`、watch JSON は `scratch/diag71_fast_1e2d30_run.watch.json`。
- diag71 fast runner 完了通知: status `exit:0` / elapsed `11分45秒` / progress `6240` / log `1,054,493` bytes @ `2026-11-30 05:21:31` / final `[r011:state-hash] vblank=12500` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x24f670` / `Game thread returned. PC=0x24f670 RA=0x280f38` / heap summary は A/B1/B3/diag67/diag68/diag69/diag70 と同一。`0x1e2d30` blocker は通過し、scheduler 到達 PC は handler table 側の `0x24f670` へ前進。
- diag71 harvest: `scratch/r004_candidates_diag71_run.txt` = `0x0024F670 registered=False range=0x0024F560-0x0024F780 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x280f30`、return RA は `0x280f38`。runtime handler table では `s4primary_obj[0x68]=0xab201c`、`+0x0..0xc = 0x24f790 / 0x24f680 / 0x1fc9e0 / 0x24f670`。
- diag71 state compare: `diag70` vs `diag71` の common vblank `100..12400` は `DETERMINISTIC` / `fields_first_diff={}`。diag71 自体は `vblank=12500` まで進行。
- 次 candidate `0x24f670` を scratch vendor へ apply 済み: generated part_011 `case 0x24f670u` / `label_24f670`、register slot `343450` / `sub_0024F560_0x24f560`。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 で `candidate_count=92` / `block_count=88` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag72_fast_24f670_build` として `scratch/build/PS2Recomp` で開始。
- `diag72_fast_24f670_build` 完了通知: status `exit:0` / elapsed `1分27秒` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / error 検索 0件 / 許容 warning `LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,492,032` bytes @ `2026-11-30 05:28:29`。
- diag72 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag72 fast runner の初回起動コマンドに PowerShell env 構文 typo（`PS2X_GS_STATS=1"`）があり、runner log を作らず stale 状態になった。stale entry に対して `background_build stop` を実行し `state=not-running` を確認後、正しい env で同一名 `-Force` 再起動した。再起動 runner は pid `2060` で完了し、log は最終 `1,056,076` bytes @ `2026-11-30 05:42:51`。
- diag72 fast runner 完了: status `exit:0` / elapsed `11分55秒` / progress `6120` / log `1,056,076` bytes @ `2026-11-30 05:42:51` / final `[r011:state-hash] vblank=12500` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x24f020` / `Game thread returned. PC=0x24f020 RA=0x280e00` / heap summary は A/B1/B3/diag67/diag68/diag69/diag70/diag71 と同一。`0x24f670` blocker は通過し、scheduler 到達 PC は `0x24f020` へ前進。
- diag72 harvest: `scratch/r004_candidates_diag72_run.txt` = `0x0024F020 registered=False range=0x0024EE50-0x0024F560 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x280df8`、return RA は `0x280e00`。
- diag72 state compare: `diag71` vs `diag72` common vblank `100..12500` は `DETERMINISTIC` / `fields_first_diff={}`。fast track run 同士では candidate 追加後も vblank100..12500 の state hash が一致し、最終 scheduler PC だけが前進している。
- 次 candidate `0x24f020` を scratch vendor へ apply 済み: generated part_011 `case 0x24f020u` / `label_24f020`、register slot `343046` / `sub_0024EE50_0x24ee50`。block 内の直接 callee `0x124ca0` と scheduler source `0x280df8` / return `0x280e00` は登録済み。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 で `candidate_count=93` / `block_count=89` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag73_fast_24f020_build` として `scratch/build/PS2Recomp` で開始。
- `diag73_fast_24f020_build` 完了通知: status `exit:0` / elapsed `1分49秒` / log 23 lines @ `2026-11-30 05:46:24` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / 許容 warning `LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,492,544` bytes @ `2026-11-30 05:46:18`。`background_build status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。
- diag73 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag73 fast runner を `diag73_fast_24f020_run` として起動し完了。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。runner log は `scratch/diag73_fast_24f020_run.log` / 最終 `1,062,767` bytes @ `2026-11-30 06:06:00`。status は完了直後に stale `running` を返したが、log 末尾 `[run] exiting loop` と再 status `exit:0` で完了確認した。
- diag73 fast runner 完了: status `exit:0` / `tick=6360` / `[run:tick] pc=0x122fa0` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x24efc0` / `Game thread returned. PC=0x24efc0 RA=0x280f38` / heap summary は A/B1/B3/diag67/diag68/diag69/diag70/diag71/diag72 と同一。`0x24f020` blocker は通過し、scheduler 到達 PC は `0x24efc0` へ前進。
- diag73 harvest: `scratch/r004_candidates_diag73_run.txt` = `0x0024EFC0 registered=False range=0x0024EE50-0x0024F560 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x280f30`、return RA は `0x280f38`。handler table では `s4primary_obj[0x68]=0xab276c`、`+0x8 = 0x24f020` / `+0xc = 0x24efc0`。
- diag73 state compare: `diag72` vs `diag73` common vblank `100..12500` は `DETERMINISTIC` / `fields_first_diff={}`。diag73 自体は `vblank=12700` まで進行。
- 次 candidate `0x24efc0` を scratch vendor へ apply 済み: generated part_011 `case 0x24efc0u` / `label_24efc0`、register slot `343022` / `sub_0024EE50_0x24ee50`。block 内の直接 callee `0x1cdb50` は登録済み。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 で `candidate_count=94` / `block_count=90` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag74_fast_24efc0_build` として `scratch/build/PS2Recomp` で開始し完了。status `exit:0` / elapsed `1分26秒` / log 23 lines @ `2026-11-30 06:09:05` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / 許容 warning `LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,493,056` bytes @ `2026-11-30 06:09:05`。`background_build status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。
- diag74 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag74 fast runner を `diag74_fast_24efc0_run` として起動し完了。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。runner log は `scratch/diag74_fast_24efc0_run.log` / 最終 `1,057,305` bytes @ `2026-11-30 06:23:32` / status `exit:0`。
- diag74 fast runner 完了: status `exit:0` / elapsed `11分50秒` / `tick=6240` / `[run:tick] pc=0x122fa0` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x24efa0` / `Game thread returned. PC=0x24efa0 RA=0x280f38` / heap summary は A/B1/B3/diag67/diag68/diag69/diag70/diag71/diag72/diag73 と同一。`0x24efc0` blocker は通過し、scheduler 到達 PC は `0x24efa0` へ前進。
- diag74 harvest: `scratch/r004_candidates_diag74_run.txt` = `0x0024EFA0 registered=False range=0x0024EE50-0x0024F560 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x280f30`、return RA は `0x280f38`。handler table では `s4primary_obj[0x68]=0xab278c`、`+0xc = 0x24efa0`。
- diag74 state compare: `diag73` vs `diag74` common vblank `100..12700` は `DETERMINISTIC` / `fields_first_diff={}`。diag74 自体は `vblank=12800` まで進行。
- 次 candidate `0x24efa0` を scratch vendor へ apply 済み: generated part_011 `case 0x24efa0u` / `label_24efa0`、register slot `343014` / `sub_0024EE50_0x24ee50`。block 内末尾の direct jump target `0x1f7910` は登録済み。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 + diag74 で `candidate_count=95` / `block_count=91` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag75_fast_24efa0_build` として `scratch/build/PS2Recomp` で開始し完了。status `exit:0` / elapsed `1分25秒` / log 23 lines @ `2026-11-30 06:26:56` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / 許容 warning `LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,493,056` bytes @ `2026-11-30 06:26:56`。`background_build status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。
- diag75 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag75 fast runner を `diag75_fast_24efa0_run` として起動し完了。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。runner log は `scratch/diag75_fast_24efa0_run.log` / 最終 `1,058,461` bytes @ `2026-11-30 06:41:30` / status `exit:0` / elapsed `11分59秒`。
- diag75 fast runner 完了: `tick=6360` / `[run:tick] pc=0x122fa0` / final state hash `vblank=12800` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x2000c0` / `Game thread returned. PC=0x2000c0 RA=0x280dd4` / heap summary は A/B1/B3/diag67/diag68/diag69/diag70/diag71/diag72/diag73/diag74 と同一。`0x24efa0` blocker は通過し、scheduler 到達 PC は `0x2000c0` へ前進。
- diag75 harvest: `scratch/r004_candidates_diag75_run.txt` = `0x002000C0 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x280dcc`、return RA は `0x280dd4`。
- diag75 state compare: `diag74` vs `diag75` common vblank `100..12800` は `DETERMINISTIC` / `fields_first_diff={}`。
- 次 candidate `0x2000c0` を scratch vendor へ apply 済み: generated part_008 `case 0x2000c0u` / `label_2000c0`、register slot `262190` / `sub_001FAFF0_0x1faff0`。scheduler source `0x280dcc` / return `0x280dd4` は登録済み。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 + diag74 + diag75 で `candidate_count=96` / `block_count=92` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag76_fast_2000c0_build` として `scratch/build/PS2Recomp` で開始し完了。status `exit:0` / elapsed `1分30秒` / log 23 lines @ `2026-11-30 06:44:48` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / 許容 warning `LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,493,568` bytes @ `2026-11-30 06:44:48`。`background_build status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。
- diag76 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag76 fast runner を `diag76_fast_2000c0_run` として起動し完了。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。runner log は `scratch/diag76_fast_2000c0_run.log` / 最終 `1,058,625` bytes @ `2026-11-30 06:59:09` / status `exit:0`。
- diag76 fast runner 完了: status `exit:0` / elapsed `12分0秒` / `tick=6240` / final state hash `vblank=12800` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x1fca20` / `Game thread returned. PC=0x1fca20 RA=0x280dd4` / heap summary は A/B1/B3/diag67/diag68/diag69/diag70/diag71/diag72/diag73/diag74/diag75 と同一。`0x2000c0` blocker は通過し、scheduler 到達 PC は `0x1fca20` へ前進。
- diag76 harvest: `scratch/r004_candidates_diag76_run.txt` = `0x001FCA20 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x280dcc`、return RA は `0x280dd4`。
- diag76 state compare: `diag75` vs `diag76` common vblank `100..12800` は `DETERMINISTIC` / `fields_first_diff={}`。
- 次 candidate `0x1fca20` を scratch vendor へ apply 済み: generated part_008 `case 0x1fca20u` / `label_1fca20`、register slot `258694` / `sub_001FAFF0_0x1faff0`。candidate 自体は `jr $ra` return block、scheduler source `0x280dcc` / return `0x280dd4` は登録済み。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 + diag74 + diag75 + diag76 で `candidate_count=97` / `block_count=93` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag77_fast_1fca20_build` として `scratch/build/PS2Recomp` で開始し完了。status `exit:0` / elapsed `1分28秒` / log 23 lines @ `2026-11-30 07:02:21` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / 許容 warning `LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,493,568` bytes @ `2026-11-30 07:02:20`。`background_build status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。
- diag77 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag77 fast runner を `diag77_fast_1fca20_run` として起動し完了。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。runner log は `scratch/diag77_fast_1fca20_run.log` / 最終 `1,070,294` bytes @ `2026-11-30 07:17:54` / status `exit:0` / elapsed `12分50秒`。
- diag77 fast runner 完了: `tick=6840` / final state hash `vblank=13200` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x2452f0` / `Game thread returned. PC=0x2452f0 RA=0x2053e0` / heap summary は A/B1/B3/diag67/diag68/diag69/diag70/diag71/diag72/diag73/diag74/diag75/diag76 と同一。`0x1fca20` blocker は通過し、scheduler 到達 PC は `0x2452f0` へ前進。
- diag77 harvest: `scratch/r004_candidates_diag77_run.txt` = `0x002452F0 registered=False range=0x00245210-0x00245370 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x1b8918`、return RA は `0x2053e0`。
- diag77 state compare: `diag76` vs `diag77` common vblank `100..12800` は `DETERMINISTIC` / `fields_first_diff={}`。diag77 自体は `vblank=13200` まで進行。
- 次 candidate `0x2452f0` を scratch vendor へ apply 済み: generated part_011 `case 0x2452f0u` / `label_2452f0`、register slot `332986` / `sub_00245210_0x245210`。block 内の直接 callee `0x20d090` / `0x26f910` / `0x1ce910` は登録済み。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 + diag74 + diag75 + diag76 + diag77 で `candidate_count=98` / `block_count=94` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag78_fast_2452f0_build` として `scratch/build/PS2Recomp` で開始し完了。status `exit:0` / elapsed `1分27秒` / log 23 lines @ `2026-11-30 07:22:02` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / 許容 warning `LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,494,080` bytes @ `2026-11-30 07:22:01`。`background_build status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。
- diag78 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag78 fast runner を `diag78_fast_2452f0_run` として起動し完了。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。runner log は `scratch/diag78_fast_2452f0_run.log` / 最終 `1,073,019` bytes @ `2026-11-30 07:37:37` / status `exit:0` / elapsed `12分57秒`。status は完了直後に stale `running` を返したが、log 末尾 `[run] exiting loop` と再 status `exit:0` で完了確認した。
- diag78 fast runner 完了: `tick=6960` / final state hash `vblank=13500` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x247230` / `Game thread returned. PC=0x247230 RA=0x20d1e8` / heap summary は A/B1/B3/diag67/diag68/diag69/diag70/diag71/diag72/diag73/diag74/diag75/diag76/diag77 と同一。`0x2452f0` blocker は通過し、scheduler 到達 PC は `0x247230` へ前進。
- diag78 harvest: `scratch/r004_candidates_diag78_run.txt` = `0x00247230 registered=False range=0x002464A0-0x002474B0 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x20d1e0`、return RA は `0x20d1e8`。
- diag78 state compare: `diag77` vs `diag78` common vblank `100..13200` は `DETERMINISTIC` / `fields_first_diff={}`。diag78 自体は `vblank=13500` まで進行。
- 次 candidate `0x247230` を scratch vendor へ apply 済み: generated part_011 `case 0x247230u` / `label_247230`、register slot `334986` / `sub_002464A0_0x2464a0`。block 内の直接 callee `0x20d090` / `0x2a9550` / `0x2451c0` は登録済み。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 + diag74 + diag75 + diag76 + diag77 + diag78 で `candidate_count=99` / `block_count=95` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 次候補 fast control build を `diag79_fast_247230_build` として `scratch/build/PS2Recomp` で開始し完了。status `exit:0` / elapsed `1分27秒` / log 23 lines @ `2026-11-30 07:40:51` / log 末尾 `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe` / 許容 warning `LNK4006`, `LNK4088`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は `56,495,104` bytes @ `2026-11-30 07:40:50`。`background_build status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。
- diag79 fast boot phases 完了: `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` の各 log 末尾に `exit=0`。初期停止は boot probe 範囲では再現せず。
- diag79 fast runner を `diag79_fast_247230_run` として起動し完了。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。runner log は `scratch/diag79_fast_247230_run.log` / 最終 `1,075,154` bytes @ `2026-11-30 07:56:55` / status `exit:0` / elapsed `13分5秒`。
- 画面目視確認: タイトル画面から対戦デモへ入る時点のランナー終了は解消。ただし対戦デモ内ではまだランナー終了が観測される。ユーザー確認では、ここで言うクラッシュは runner 終了そのもの、ただし「デモが続けられなくなる異常終了」を指す。host 側では diagnostic stop により exit code `0` になるため、native access violation とは別扱いで追跡する。残課題は、ゲーム進行としては予期しないランナー終了をデモ完走まで遅らせる guest dispatch 経路の特定である。
- diag79 fast runner 完了: `tick=6960` / final state hash `vblank=13500` / `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x2472d0` / `Game thread returned. PC=0x2472d0 RA=0x13c6d0` / heap summary は A/B1/B3/diag67/diag68/diag69/diag70/diag71/diag72/diag73/diag74/diag75/diag76/diag77/diag78 と同一。`0x247230` blocker は通過し、scheduler 到達 PC は `0x2472d0` へ前進。
- diag79 harvest: `scratch/r004_candidates_diag79_run.txt` = `0x002472D0 registered=False range=0x002464A0-0x002474B0 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x13c5fc`、return RA は `0x13c6d0`。
- diag79 state compare: `diag78` vs `diag79` common vblank `100..13500` は `DETERMINISTIC` / `fields_first_diff={}`。
- 次 candidate `0x2472d0` を scratch vendor へ apply 済み: generated part_011 `case 0x2472d0u` / `label_2472d0`、register slot `335026` / `sub_002464A0_0x2464a0`。candidate 自体は `jr $ra` return block、return target `0x13c6d0` は登録済み。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 + diag74 + diag75 + diag76 + diag77 + diag78 + diag79 で `candidate_count=100` / `block_count=96` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- `diag80_fast_2472d0_build` 完了: `exit:0` / elapsed `1分30秒` / build log `2,672` bytes @ `2026-11-30 08:00:43` / fast exe `56,495,104` bytes @ `2026-11-30 08:00:42` / warning は `LNK4006`, `LNK4088` のみ。boot phases 4段階はすべて `exit=0`。
- `diag80_fast_2472d0_run` 完了: `exit:0` / elapsed `14分17秒` / log `1,088,046` bytes @ `2026-11-30 08:22:43` / `last_pc=0x1f89a0` / `RA=0x28112c` / heap summary 同一。
- diag80 harvest: `scratch/r004_candidates_diag80_run.txt` = `0x001F89A0 registered=False range=0x001F7AD0-0x001F8B30 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x281124`、return RA は `0x28112c`。
- diag80 state compare: `diag79` vs `diag80` common vblank `100..13500` は `DETERMINISTIC` / `fields_first_diff={}`。
- 次 candidate `0x1f89a0` を scratch vendor へ apply 済み: generated part_008 `case 0x1f89a0u` / `label_1f89a0`、register slot `254566` / `sub_001F7AD0_0x1f7ad0`。raw audit PASS。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 + diag74 + diag75 + diag76 + diag77 + diag78 + diag79 + diag80 で `candidate_count=101` / `block_count=97` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- 目視 perf 観測: 対戦デモでは低 FPS が支配的で、数秒だけ 60fps へ戻る時間帯が複数ある。diag80 の `[perf]` log では該当 high-FPS 復帰区間をまだ特定していない。GS / EE / logging / display upload の分離実験は perf 追跡として低優先で保持し、現行 candidate loop を優先する。
- `diag81_fast_1f89a0_build` 完了: `background_build.ps1 status` は `exit:0` / elapsed `1分42秒` / pid `3516`。build log `2,672` bytes @ `2026-11-30 08:33:53`、fast exe `56,496,128` bytes @ `2026-11-30 08:33:52`。build log は `ps2_recompiled_functions_part_008.cpp` を再コンパイルして `ps2EntryRunner.exe` を生成し、warning は `LNK4006` / `LNK4088` のみ。boot phases 4段階はすべて `exit=0`。
- `diag81_fast_1f89a0_run` 完了: `exit:0` / elapsed `13分0秒` / log `1,074,575` bytes @ `2026-11-30 08:53:05` / `last_pc=0x1ffd70` / `RA=0x28112c` / heap summary 同一。
- diag81 harvest: `scratch/r004_candidates_diag81_run.txt` = `0x001FFD70 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x281124`、return RA は `0x28112c`。handler table では `s4primary_obj[0x68]=0xab1b5c`、`+0x0..0xc = 0x1ffd70 / 0x1ffd20 / 0x1ffcd0 / 0x1ffc90`。
- diag81 state compare: `diag80` vs `diag81` common vblank `100..13500` は `DETERMINISTIC` / `fields_first_diff={}`。
- 次 candidate `0x1ffd70` を scratch vendor へ apply 済み: generated part_008 `case 0x1ffd70u` / `label_1ffd70`、register slot `261978` / `sub_001FAFF0_0x1faff0`。raw audit PASS。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 + diag74 + diag75 + diag76 + diag77 + diag78 + diag79 + diag80 + diag81 で `candidate_count=102` / `block_count=98` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- `diag82_fast_1ffd70_build` 完了: notification `exit:0` / elapsed `1分39秒` / pid `3860`。build log `2,672` bytes @ `2026-11-30 09:03:35`、fast exe `56,496,128` bytes @ `2026-11-30 09:03:34`。`background_build.ps1 status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。boot phases 4段階はすべて `exit=0`。
- `diag82_fast_1ffd70_run` 完了: notification `exit:0` / elapsed `14分44秒` / log `1,091,710` bytes @ `2026-11-30 09:19:48` / `last_pc=0x1f8970` / `RA=0x280e00` / heap summary 同一。
- diag82 harvest: `scratch/r004_candidates_diag82_run.txt` = `0x001F8970 registered=False range=0x001F7AD0-0x001F8B30 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x280df8`、return RA は `0x280e00`。
- diag82 state compare: `diag81` vs `diag82` common vblank `100..13500` は `DETERMINISTIC` / `fields_first_diff={}`。
- 静的 batch apply 実施: `scratch/r004_candidates_diag82_static_batch.txt` として `0x001F8970`, `0x001F8930`, `0x001FFCD0`, `0x001FFD20` を batch 登録した。根拠は diag82 runtime missing target と diag80/81 handler table dump、generated part_008 の instruction boundary。dry run PASS 後 apply し、static batch audit PASS。combined applied audit は diag49_59 + diag66 + diag67 + diag68 + diag69 + diag70 + diag71 + diag72 + diag73 + diag74 + diag75 + diag76 + diag77 + diag78 + diag79 + diag80 + diag81 + diag82 + diag82_static_batch で `candidate_count=106` / `block_count=102` / `func_start_count=4` / `total_problems=0` / `verdict=PASS`。
- `diag83_fast_batch4_build` 完了: notification `exit:0` / elapsed `1分36秒` / pid `15104`。build log `2,672` bytes @ `2026-11-30 09:24:48`、fast exe `56,497,664` bytes @ `2026-11-30 09:24:47`。`background_build.ps1 status` は status file lifecycle により `not-started` を返すが、log 末尾と exe metadata で完了確認した。boot phases 4段階はすべて `exit=0`。
- `diag83_fast_batch4_run` 実行開始: pid `6876` / log `scratch/diag83_fast_batch4_run.log` / status `scratch/diag83_fast_batch4_run.status` / wakeup `2026-11-30T00:46:36.416Z`。次 run で batch candidate の runtime 有効性を確認する。
- `diag84_fast_batch3_run` 完了: `exit:0` / elapsed `16分57秒` / progress `7080` / log `1,114,519` bytes @ `2026-11-30 10:22:14` / `last_pc=0x1f7e30` / `RA=0x280dd4`。harvest: `scratch/r004_candidates_diag84_run.txt` = `0x001F7E30` 1件。diag83 vs diag84 state compare: `DETERMINISTIC` / `fields_first_diff={}`。次 candidate `0x1f7e30` apply / raw audit PASS。combined applied audit: `candidate_count=117` / `block_count=107` / `func_start_count=10` / PASS。
- `diag85_fast_1f7e30_build` 完了: elapsed `2分9秒` / exe `56,498,176` bytes @ `2026-11-30 10:29:44`。boot phases 4段階 `exit=0`。`diag85_fast_1f7e30_run` 完了: `exit:0` / elapsed `13分22秒` / log `1,077,414` bytes @ `10:49:48` / `last_pc=0x1f7df0` / `RA=0x280e00`。harvest: `scratch/r004_candidates_diag85_run.txt` = `0x001F7DF0` 1件。diag84 vs diag85 state compare: `DETERMINISTIC`。candidate `0x1f7df0` apply / combined audit `candidate_count=118` / `block_count=108` PASS。
- `diag86_fast_1f7df0_build` 完了: elapsed `1分34秒` / exe `56,498,688` bytes @ `10:57:09`。boot phases 4段階 `exit=0`。`diag86_fast_1f7df0_run` 完了: `exit:0` / elapsed `17分17秒` / log `1,118,755` bytes @ `11:16:28` / `last_pc=0x1fdf10` / `RA=0x28112c`。harvest: `scratch/r004_candidates_diag86_run.txt` = `0x001FDF10` 1件。diag85 vs diag86 state compare: `DETERMINISTIC`。candidate `0x1fdf10` apply / combined audit `candidate_count=119` / `block_count=109` PASS。
- `diag87_fast_1fdf10_build` 完了: elapsed `1分44秒` / build log `2,672` bytes @ `11:20:54` / exe `56,498,688` bytes @ `11:20:53`。boot phases 4段階 `exit=0`。`diag87_fast_1fdf10_run` 完了: `exit:0` / elapsed `13分12秒` / log `1,076,481` bytes @ `11:38:27` / `last_pc=0x1fdd70` / `RA=0x280f38`。harvest: `scratch/r004_candidates_diag87_run.txt` = `0x001FDD70` 1件。diag86 vs diag87 state compare: `DETERMINISTIC`。candidate `0x1fdd70` apply / combined audit `candidate_count=120` / `block_count=110` / `func_start_count=10` PASS。
- `diag88_fast_1fdd70_build` 完了: elapsed `1分28秒` / build log `2,672` bytes @ `11:46:11` / exe `56,499,712` bytes @ `11:46:10`。boot phases 4段階 `exit=0`。`diag88_fast_1fdd70_run` 完了: notification `exit:0` / elapsed `17分51秒` / log `1,116,695` bytes @ `12:05:00` / `[run] exiting loop` あり / `last_pc=0x1fdd00` / `RA=0x28112c`。harvest: `scratch/r004_candidates_diag88_run.txt` = `0x001FDD00` `REGISTER_BLOCK_ENTRY` 1件。diag87 vs diag88 state compare: `DETERMINISTIC` / `fields_first_diff={}`。candidate `0x1fdd00` apply / raw audit PASS: generated part_008 2 edits、register line 1。
- `diag89_fast_1fdd00_build` 完了: notification `exit:0` / elapsed `1分29秒` / build log `2,672` bytes @ `12:12:27` / exe `56,499,712` bytes @ `12:12:27`。warning は `LNK4006` / `LNK4088` のみ。boot phases 4段階 logs すべて `exit=0`: `before-initialize` `179` bytes、`after-initialize` `2,592` bytes、`after-loadelf` `2,789` bytes、`before-run` `2,817` bytes。
- `diag89_fast_1fdd00_run` 完了: notification `exit:0` / elapsed `16分27秒` / log `1,109,619` bytes @ `12:34:38` / `[run] exiting loop` あり / `last_pc=0x1fdcf0` / `RA=0x280dd4`。diag88 vs diag89 state compare: `DETERMINISTIC` / `fields_first_diff={}`。harvest: `scratch/r004_candidates_diag89_run.txt` = `0x001FDCF0` `REGISTER_BLOCK_ENTRY` 1件。candidate `0x1fdcf0` apply / raw audit PASS: generated part_008 2 edits、register line 1。
- `diag90_fast_1fdcf0_build` 完了: notification `exit:0` / elapsed `1分26秒` / build log `2,672` bytes @ `12:39:17` / exe `56,499,712` bytes @ `12:39:16`。boot phases 4段階 logs すべて `exit=0`: `before-initialize` `179` bytes、`after-initialize` `2,592` bytes、`after-loadelf` `2,789` bytes、`before-run` `2,817` bytes。`diag90_fast_1fdcf0_run` 実行中: pid `4024` / log `scratch/diag90_fast_1fdcf0_run.log` / status `scratch/diag90_fast_1fdcf0_run.status` / wakeup `2026-11-30T04:01:11.907Z`。
- 追加 remote task を `docs/ai/tasks/2026-11-30-parallel-crash-safe-investigation.md` として登録。現行 build を保護する読み取り専用並行調査を開始し、一時報告を `scratch/parallel_review/parallel-crash-safe-review-2026-11-30.md` に作成。`0x2394a0` / `0x24f680` と `sub_00280D00` dispatch の静的解析、run105/106 と PDB A/B1/B3/diag67 の条件差、WER / WinDbg 次回準備を整理した。
- WinDbg 解析手順を恒久参照として `docs/ai/reference/windbg-ps2recomp-crash-analysis.md` に作成。EXE / PDB / MAP 対応、`.symfix` / `.sympath+` / `.srcpath+` / `!sym noisy` / `lmv`、`sxd av` / `sxe av` / `gn` の扱い、`.exr -1` の AV 分類、`.dump /ma`、native RIP と guest PC の分離、WER / PageHeap / TTD の使い分けを記録。
- R004 A/B 静的分離方針を `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md` と `docs/ai/reference/r004-dispatch-candidate-loop.md` へ追記済み。`register` 単体は table だけ先行登録して wrong prologue へ落ちる可能性が高く、`generated` と `both` を先に確認する。
- R011 component hash 反復比較用に `tools/analysis/r011/run_r011_component_pair.ps1` を追加。PDB exe 完成後、candidate `none` で 2 run を実行し `tools/analysis/r011_state_hash_compare.py` で `parts_cpu` / `parts_sched` / `parts_ready` / `parts_deadline` 等の first-difference を取得する。script syntax check として EXE_MISSING 分岐を実行済み。

## 指摘項目の進捗（2026-11-29 16:37）

- P0 クラッシュ調査基盤: 部分完了。PDB付きRelease build と EXE/PDB/MAP、baseline hash は完了。WER LocalDumps のフルダンプ取得は HKLM 管理者権限が必要で未実施。WinDbg解析に必要な exception/fault/module/thread/stack は未取得。
- P0 起動フェーズ切り分け: 完了。PDB candidate none exeで `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` すべて `exit:0`。初期 AV は初期化・ELF load 以前ではなく `run()` 以降の可能性が高い。
- P0 R010: scratch側完了。guard0/guard1 `529/529 PASS`、diag63 runner regression PASS、heap summary 同一、恒久 patch record sync 済み。tracked snapshotへの変更ファイルと patch 更新はローカル反映済みだが、tracked snapshot commit/build/test と正式統合判断は未完了。
- P1 R004: 部分完了。candidate A/B静的分離方針と helper 実装済み。`generated` candidate build は `r014_pdb_generated_diag64` で進行中。`generated` / `register` / `both` の runtime隔離run、dispatch確認、entry以降の処理進行確認、維持/修正/撤回判断は未完了。
- P1 R011: 部分完了。component hash出力と compare tool実装済み。`PS2X_SCHED_DETERMINISTIC=1` を使った同一 env 2 runでは `verdict=DETERMINISTIC` / `fields_first_diff={}`。env無し baseline反復の原因特定、IOP/GS/DMA等への拡張、SaveState/LoadState前提の検証は未実施。
- P2 性能改善: 未着手。診断無効 control build、GS worker scaling、span処理改善、VU1 hotspot profileは未実施。
- P2 追加監査: 部分着手。scratch patch再現性は `patch_files=15` / `gap_files=0` で同期検証済み。stub誤分類個別レビュー、診断static counter監査、`0xFF` path根本原因、clean cloneからのフル再構築は未実施。

## runner 待機中の並行実施（2026-11-30 diag91）

- `diag90` low-cost perf full report を生成済み: `scratch/ps2_perf_window_diag90_full_v5.txt`。demo `9000-13500` では host_avg `8.6` / guest_avg `10.4` / alone `87.8` / high `0` で、candidate 進行のみの FPS 改善効果は未確認。
- `diag91_fast_1fdcb0_run` 実行中に remote FPS build を監視: `relay_e2e_fps` は `building`, `detail=build`。remote log では `ps2_runtime.lib` 完成後 `ps2_recompiled_functions_part_000..016.cpp` のコード生成へ進行済み。local runner と remote build は分離済み。
- 静的解析で diag88 log の scheduler handler table `s4primary_hnd[0x68+0..0xc]=0x1fdd00 / 0x1fdcf0 / 0x1fdcb0 / 0x1fdca0` を確認。未登録の `0x1fdca0` を `scratch/r004_candidates_diag90_static_batch.txt` として apply し、audit PASS。次 build で exe へ反映する。
- 生成コード静的根拠:
  - `label_1fdcb0`: `func_122CD0` / `func_20D340` を経由して return。
  - `label_1fdd00`: `func_20D340`, `func_20B920`, `func_200CC0`, `func_205C90`, `func_1CFBE0` 系統を呼ぶ wrapper 候補。
  - `label_1fdd70`: `func_20D340` を呼んだ後、object field mask を更新して return。
  - すべて同一 `sub_001FAFF0_0x1faff0` 範囲内の dispatch wrapper 群。同一 dispatch 系統の static batch として根拠あり。

## diag95 完了と dispatch 改善反映（2026-11-30）

- `diag95_fast_1f8570_run` 完了: status `exit:0` / log `1,093,144` bytes @ `15:05:13`。final scheduler 到達は `last_pc=0x246570` / `RA=0x13581c`、`branch_pc=0x135814`。heap summary は同一。
- diag94 vs diag95 state compare: common vblank `100..13500` / `hashes=135` / `verdict=DETERMINISTIC` / `fields_first_diff={}`。
- harvest: `scratch/r004_candidates_diag95_run.txt` = `0x00246570 registered=False range=0x002464A0-0x002474B0 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`。
- evidence annotator: `scratch/r004_candidate_evidence_diag95.txt` = `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply 後は generated `case=True`, `label=True`, register comment `True`。
- generated 静的観測: `label_246570` は `sub_002464A0_0x2464a0` 内。prologue 内の直接 `jal` は `func_20D090` (`0x20d090`) と `func_1F3860` (`0x1f3860`) で、両方 register line 確認済み。candidate 自体の直接 callee は未登録 blocker を増やさない。
- region ranker: `scratch/r004_region_candidate_rank_246570.txt`。target range `0x2464A0-0x2474B0` の静的 candidate 7 件、未登録 6 件。高順位は `0x246500`, `0x247400`, `0x2472e0`, `0x246780`, `0x246870`, `0x2464f0`。runtime confirmed ではないため次 runner evidence まで一括 apply しない。
- `diag96_fast_246570_build` 完了: status `exit:0` / log `2,672` bytes @ `15:11:29` / fast exe `56,502,784` bytes @ `15:11:28`。boot phases 4段階すべて `exit=0`。
- `diag96_fast_246570_run` 完了: `exit:0` / elapsed `14分51秒` / log `1,093,367` bytes @ `15:28:00` / final `last_pc=0x239e50` / `RA=0x135764` / `[run] exiting loop`。完了確認後に insurance wakeup `wku_22b162166001YmxeC3Ms0MiUIP` を解除した。
- diag96 harvest: `scratch/r004_candidates_diag96_run.txt` = `0x00239E50 registered=False range=0x00239440-0x0023A860 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x13575c`、return RA は `0x135764`。
- diag95 vs diag96 state compare: common vblank `100..13500` / `hashes=135` / `verdict=DETERMINISTIC` / `fields_first_diff={}`。
- diag96 candidate `0x239e50` evidence annotator: `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply / post-apply raw audit PASS。
- remote `relay_run_fps_2` 完了: `state=done`, `exit=0`, `runExit=0`, `buildExit=0`, `runDetail=completed`, local artifact `scratch/relay_artifacts/relay_run_fps_2/run.log` `1,041,589` bytes @ `15:19:15`。remote側 blocker は `0x1f8570`。
- 追加 remote task を `docs/ai/tasks/2026-11-30-ps2recomp-dispatch-additional-investigation.md` として登録済み。
- `diag97_fast_239e50_run` 完了: `exit:0` / elapsed `14分49秒` / log `1,094,420` bytes @ `16:01:59` / `[run] exiting loop` あり。完了通知検知後に insurance wakeup `wku_22b34756c0016BTLOS00lL3r5N` を解除した。status file は `scratch/diag97_fast_239e50_run.status` ではなく `scratch/diag97_fast_239e50_run.notify-done` に `exit:0` が記録されていた。
- diag96 vs diag97 state compare: common vblank `100..13500` / `hashes=135` / `verdict=DETERMINISTIC` / `fields_first_diff={}`。diag97 は `vblank=13600` まで到達。
- diag97 harvest: `scratch/r004_candidates_diag97_run.txt` = `0x001FFC10 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`。runtime source は `branch_pc=0x281124`、return RA は `0x28112c`。
- diag97 evidence annotator: `scratch/r004_candidate_evidence_diag97.txt` = `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。apply 後は register line `g_ps2RecompiledFunctionTable[261890] = sub_001FAFF0_0x1faff0; // 0x1ffc10`。
- region ranker: `scratch/r004_region_candidate_rank_1ffc10.txt`。target range `0x1FAFF0-0x200220` の静的 candidate 129 件、selected 40 件。高順位は `0x1ffc10`, `0x1ffbc0`, `0x1ffb70`, `0x1fb000`, `0x1fb1a0`, `0x1ffe10`。
- 静的 batch 5 件 (`0x23a780`, `0x23a810`, `0x23a1e0`, `0x23a410`, `0x23a850`) は runner 待機中に scratch apply 済みだが、diag97 exe には未反映。diag98 build には反映されるため、diag98 結果は diag97 candidate `0x1ffc10` と同一 block static batch の複合効果になる。
- `diag98_fast_1ffc10_build` 完了: notify `exit:0` / elapsed `2分42秒` / pid `8076` / build log `2,713` bytes @ `16:13:33` / notify `exit:0` @ `16:13:39` / exe `56,509,440` bytes @ `16:13:33`。warning は `LNK4006` / `LNK4088` のみ。
- boot phases 4段階すべて `exit=0`: `before-initialize`, `after-initialize`, `after-loadelf`, `before-run`。
- `diag98_fast_1ffc10_run` 完了: status `exit:0` / notify `2026-11-30T07:28:07Z` / log `1,075,863` bytes @ `16:28:07` / `[run] exiting loop` あり / final `last_pc=0x1ffbc0` / `RA=0x280dd4` / `branch_pc=0x280dcc`。
- diag97 vs diag98 state compare: common vblank `100..13600` / `hashes=136` / `verdict=DETERMINISTIC` / `fields_first_diff={}`。同一 final vblank に到達。
- diag98 harvest: `scratch/r004_candidates_diag98_run.txt` = `0x001FFBC0 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`。
- diag98 evidence: `scratch/r004_candidate_evidence_diag98.txt` = `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。
- `0x1ffbc0` generated block: `label_1ffbc0` から prologue 後、直接 `jal` 先は `0x20d340`, `0x20d260`, `0x28eae0` で、3件とも register line 確認済み。candidate 適用は新たな未登録 callee を増やさない。
- candidate apply / audit PASS: generated part_008 `case 0x1ffbc0u` / `label_1ffbc0`、register line `g_ps2RecompiledFunctionTable[261888] = sub_001FAFF0_0x1faff0; // 0x1ffbc0`。
- `diag99_fast_1ffbc0_build` 完了: notify `exit:0` @ `16:34:50` / elapsed `1分19秒` / build log `2,672` bytes @ `16:34:49` / exe `56,509,952` bytes @ `16:34:48`。warning は `LNK4006` / `LNK4088` のみ。
- boot phases 4段階すべて `exit=0`: `before-initialize`, `after-initialize`, `after-loadelf`, `before-run`。
- `diag99_fast_1ffbc0_run` 実行開始: pid `3648` / log `scratch/diag99_fast_1ffbc0_run.log`。この run は `0x1ffbc0` 反映後の scheduler blocker 進行を確認する。
- remote `relay_run_fps_diag99` 送信済み: remote status `state=building`, updated `16:47:00`, profile `fps-pdb`, pid `9848`。local poller log `scratch/relay_run_fps_diag99.log`。
- remote `relay_run_fps_2` FPS parse 更新: report `scratch/ps2_perf_window_relay_run_fps2_v5.txt`。demo `9000-13500` host_avg `9.2` / low `70` / high `0` / alone `87.5` / upload `7.4` / transfer `2.3`。interactive remote run 経路は成功したが FPS pattern は local と同程度。
- local `diag98_fast_1ffc10_run` FPS parse 更新: report `scratch/ps2_perf_window_diag98_fast_1ffc10_v5.txt`。demo `9000-13600` host_avg `8.7` / low `82` / high `0` / alone `87.8` / upload `7.3` / transfer `2.3`。
- `diag99_fast_1ffbc0_run` 完了: notify `exit:0` @ `16:51:05` / elapsed `15分11秒` / log `1,096,761` bytes @ `16:51:05` / final `last_pc=0x1ffb70` / `RA=0x280e00` / `branch_pc=0x280df8` / `[run] exiting loop` あり / heap summary 同一。status file は lifecycle により未生成、`notify-done` で確認。
- diag98 vs diag99 state compare: common vblank `100..13600` / `hashes=136` / `verdict=DETERMINISTIC` / `fields_first_diff={}`。final vblank は同一。
- diag99 harvest: `0x001FFB70` 1件 / `REGISTER_BLOCK_ENTRY` / `runtime_confirmed=True` / `static_present=True` / `ghidra_present=False`。apply / audit PASS: generated part_008 2 edits, register line `g_ps2RecompiledFunctionTable[261850] = sub_001FAFF0_0x1faff0; // 0x1ffb70`。
- `label_1ffb70` 直接 `jal` 先 `0x122cd0`, `0x205c90`, `0x1cfbe0` はすべて register 済み。
- `diag99_fast_1ffbc0_run` FPS parse: demo `9000-13600` perf_samples `108`, host_avg `6.6`, low `108`, high `0`, alone `87.9`, upload `7.3`, transfer `2.3`, untracked/s `9.34`, prims/batch `187.1`。diag98 demo `8.7` より local 低 FPS は低下したが、machine load / deeper scene variation 可能性あり。remote diag99 baselineで比較する。
- `diag100_fast_1ffb70_build` 完了: notify `exit:0` @ `16:55:34` / elapsed `1分20秒` / build log `2,672` bytes @ `16:55:33` / exe `56,509,952` bytes @ `16:55:32`。boot phases 4段階 all `exit=0`。
- `diag100_fast_1ffb70_run` 実行開始: pid `13760` / log `scratch/diag100_fast_1ffb70_run.log`。
- `diag100_fast_1ffb70_run` 完了: status `exit:0` @ `17:12:28` / log `1,095,856` bytes @ `17:12:28` / final `last_pc=0x246870` / `RA=0x1b3158` / `branch_pc=0x1b3150` / heap summary 同一 / `[run] exiting loop`。
- diag99 vs diag100 state compare: common vblank `100..13600` / `hashes=136` / `verdict=DETERMINISTIC` / `fields_first_diff={}`。
- diag100 harvest: `0x00246870` 1件 / range `0x2464A0-0x2474B0` / `REGISTER_BLOCK_ENTRY` / `runtime_confirmed=True` / `static_present=True` / `ghidra_present=False`。
- diag100 candidate apply / audit PASS。register line `g_ps2RecompiledFunctionTable[334362] = sub_002464A0_0x2464a0; // 0x246870`。
- `label_246870` 直接 `jal` 先 `0x1f4c00`, `0x20d090`, `0x2464a0` はすべて register 済み。
- diag100 FPS parse: demo `9000-13600` host_avg `8.3`, low `89`, high `0`, alone `87.9`, upload `7.1`, transfer `2.2`, untracked/s `11.47`, prims/batch `199.4`。diag99 `6.6` から回復したが diag98 `8.7` には戻らず。
- `diag101_fast_246870_build` 完了: notify `exit:0` @ `17:17:19` / elapsed `1分25秒` / build log `2,672` bytes @ `17:17:14` / exe `56,511,488` bytes @ `17:17:14`。boot phases 4段階 all `exit=0`。
- `diag101_fast_246870_run` 完了: notify `exit:0` @ `17:34:23` / elapsed `15分44秒` / log `1,104,497` bytes @ `17:34:22` / final `last_pc=0x1ff9a0` / `RA=0x28112c` / `branch_pc=0x281124` / heap summary `allocFailCount=0` / `[run] exiting loop`。
- diag101 candidate `0x1ff9a0`: harvest `1` 件 / evidence `classification=A` / `runtime_confirmed=True` / `static_present=True` / `ghidra_present=False`。apply `2 generated edits, 1 register lines` / audit PASS。register line: `g_ps2RecompiledFunctionTable[261734] = sub_001FAFF0_0x1faff0; // 0x1ff9a0`。generated case/label 追加確認: `case 0x1ff9a0u: goto label_1ff9a0;`。
- diag101 direct callee 確認: `0x20d340`, `0x122cd0`, `0x20d290`, `0x200cc0`, `0x28f320`, `0x20b920` はすべて登録済み。scheduler handle probe では `s4primary_hnd[0x68+0x0]=0x1ff9a0`、`+4=0x1ff990`、`+8=0x1ff950`、`+c=0x1ff920`。
- diag100 vs diag101 state compare: `DETERMINISTIC` / common vblank `100..13600` / `fields_first_diff={}`。
- diag101 FPS window demo `9000-13600`: host_avg `7.1` / perf_samples `109` / guest_avg `8.2` / low `107` / high `0` / alone `87.1` / upload `7.8` / transfer `2.3` / untracked/s `9.40` / prims/batch `189.8` / boxpx `74295.8`。
- remote `relay_run_fps_diag99` 完了: local poller notify `exit:0` @ `17:33:05` / elapsed `47分14秒` / remote build exit `0` / remote run exit `0` / copied `run.log` `1,043,297` bytes @ `17:33:05` / final `last_pc=0x1ffb70` / heap summary stable。remote build は `fps-pdb` profile, remote exe `56,167,936` bytes @ `17:21:29`, PDB/map copied。
- remote diag99 FPS window demo `9000-13500`: host_avg `9.1` / perf_samples `74` / guest_avg `12.0` / low `71` / high `0` / alone `87.4` / upload `7.4` / transfer `2.3` / untracked/s `13.39` / prims/batch `197.1` / boxpx `74477.5`。
- remote diag99 state compare: remote relay2 vs remote diag99 は `DETERMINISTIC`。ただし local diag98/diag99 vs remote diag99 は `NON_DETERMINISTIC`: `parts_sched` / `sched` が vblank `100`, `ram` が vblank `200`, CPU/delay/gpr128 が vblank `2400` から分岐。remote FPS比較は remote profile内でのみ有効と扱う。
- `diag102_fast_1ff9a0_build` 実行開始: pid `16172` / log `scratch/diag102_fast_1ff9a0_build.log`。remote `relay_run_fps_diag101` 送信完了: local poller pid `9532` / log `scratch/relay_run_fps_diag101.log` / remote accepted @ `17:42:21` / state `building` / remote pid `11524` / build.log `1,161` bytes @ `17:42:40`。remote sync 対象は current scratch candidate `0x1ff9a0` 適用済み状態。
- `diag102_fast_1ff9a0_build` 完了: notify `exit:0` @ `17:42:38` / elapsed `1分27秒` / build log `2,672` bytes @ `17:42:33` / exe `56,511,488` bytes @ `17:42:32`。boot phases 4段階 all `exit=0`。
- `diag102_fast_1ff9a0_run` 実行開始: pid `17352` / log `scratch/diag102_fast_1ff9a0_run.log`。
- 待機中静的 review:
  - diag98 vs diag101 / diag99 vs diag101 state compareはすべて `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`。
  - diag98以降の candidate applyはterminal scheduler blockerを進めているが、sampled vblank `100..13600` の guest状態を変えていない。demo FPS差はlocal host load/build variant差として扱い、candidate反映効果はnext runの `vblank` 進行が進むまで断定しない。
  - 同一block次候補静的レビュー: `0x1ff990` 静的未登録・`jr $ra` 入口、`0x1ff950` 静的未登録・direct callee登録済み、`0x1fb000` 静的未登録・direct callees全部登録済み、`0x1ff920` generated case/labelあり register済み。runtime confirmedでないため一括applyしない。
  - local fast build CMake flagsとremote fps-pdb profile flagsが異なる。remote profile内再現とlocal fast再現は別track。remote/local cross-host FPS比較には同一profile runが必要。
- `diag102_fast_1ff9a0_run` 完了: notify `exit:0` @ `18:03:11` / status `exit:0` / log `1,097,503` bytes @ `18:03:10` / final `last_pc=0x1ff990` / `RA=0x280dd4` / `branch_pc=0x280dcc` / heap summary stable / `[run] exiting loop`。
- diag102 candidate `0x1ff990`: harvest `1` 件 / evidence `classification=A` / `runtime_confirmed=True` / `static_present=True`。apply `2 generated edits, 1 register lines` / audit PASS。register line: `g_ps2RecompiledFunctionTable[261730] = sub_001FAFF0_0x1faff0; // 0x1ff990`。
- diag102 static reviewとの整合: `0x1ff990` は `0x1ff9a0` apply後の scheduler handle probeで次候補として示唆され、diag102でruntime confirmed Aになった。
- diag101 vs diag102 state compare: `DETERMINISTIC` / common vblank `100..13600` / `fields_first_diff={}`。
- diag102 FPS window demo `9000-13600`: host_avg `7.5` / perf_samples `96` / guest_avg `9.3` / low `96` / high `0` / alone `88.3` / upload `7.0` / transfer `2.2` / untracked/s `10.78` / prims/batch `202.2` / boxpx `70792.9`。diag101 `7.1` から微小改善だが同一 guest状態のため host variation範囲として扱う。
- `diag103_fast_1ff990_build` 完了: notify `exit:0` @ `18:07:20` / elapsed `1分9秒` / build log `2,672` bytes @ `18:07:19` / exe `56,511,488` bytes @ `18:07:19`。boot phases 4段階 all `exit=0`。
- `diag103_fast_1ff990_run` 完了: notify `exit:0` @ `18:21:53` / elapsed `12分55秒` / log `1,074,065` bytes @ `18:21:53` / final `last_pc=0x1ff950` / `RA=0x280e00` / `branch_pc=0x280df8` / heap summary stable / `[run] exiting loop`。
- diag103 candidate `0x1ff950`: harvest `1` 件 / evidence `classification=A` / `runtime_confirmed=True` / `static_present=True`。apply `2 generated edits, 1 register lines` / audit PASS。register line: `g_ps2RecompiledFunctionTable[261714] = sub_001FAFF0_0x1faff0; // 0x1ff950`。
- diag102 vs diag103 state compare: `DETERMINISTIC` / common vblank `100..13600` / `fields_first_diff={}`。
- diag103 FPS window demo `9000-13600`: host_avg `8.7` / perf_samples `82` / guest_avg `10.9` / low `79` / high `0` / alone `87.9` / upload `7.3` / transfer `2.3` / untracked/s `12.61` / prims/batch `192.3` / boxpx `73446.6`。state compare同一のまま diag102 `7.5` -> `8.7` へ上昇。local host variation可能性を残す。
- `diag104_fast_1ff950_build` 完了: notify `exit:0` @ `18:27:29` / elapsed `1分21秒` / build log `2,672` bytes @ `18:27:24` / exe `56,511,488` bytes @ `18:27:24`。boot phases 4段階 all `exit=0`。
- `diag104_fast_1ff950_run` 実行開始: pid `17932` / log `scratch/diag104_fast_1ff950_run.log`。
- remote `relay_run_fps_diag101` 完了: local notify `exit:0` @ `18:28:58` / elapsed `46分41秒` / copied run log `1,046,297` bytes @ `18:28:40` / final `last_pc=0x1ff990` / heap summary stable / `[run] exiting loop`。remote artifacts exe `56,169,472` bytes @ `18:16:51`, PDB `172,265,472` bytes, map `34,883,388` bytes。
- remote diag101 harvest: final target `0x1ff990` は remote build時点では未登録候補だが、local現行では `ALREADY_REGISTERED` として確認。remote build反映時点は candidate `0x1ff9a0` まで適用済み、`0x1ff990` 未適用。
- remote diag101 FPS demo `9000-13500`: host_avg `9.1` / perf_samples `75` / guest_avg `11.8` / low `72` / high `0` / alone `87.5` / upload `7.4` / transfer `2.3` / untracked/s `13.22` / prims/batch `192.4` / boxpx `74577.9`。remote diag99 `9.1` とほぼ同じ。
- state compare:
  - remote diag99 vs remote diag101: `DETERMINISTIC`, common `100..13600`, fields diff なし。
  - remote relay2 vs remote diag101: `DETERMINISTIC`, common `100..13600`, fields diff なし。
  - local diag102 vs remote diag101: `NON_DETERMINISTIC`, first diff scheduler `100`, RAM `200`, CPU/delay/gpr128 `2400`。local fast trackとremote fps-pdb track分離維持。
- remote track結論: candidate `0x1ff9a0` 反映により remote terminal blockerは `0x1ffb70` -> `0x1ff990` へ進んだが、sampled stateとdemo FPS窓はremote diag99/relay2と同じ。candidate反映のFPS効果はまだremote profile内でも未確認。
- remote `relay_run_fps_diag102` 送信完了: local poller pid `9916` / log `scratch/relay_run_fps_diag102.log` / remote accepted @ `18:33:49` / state `building` / remote pid `2940`。remote sync対象は current scratch candidates `0x1ff9a0`, `0x1ff990`, `0x1ff950` 適用済み状態。remote profile内でさらに terminal blockerが進むか確認する。
- `diag104_fast_1ff950_run` 完了確認:
  - notify `exit:0` @ `18:43:13` / status `exit:0`。
  - log `1,091,213` bytes @ `18:43:13`。
  - final `last_pc=0x1ff5a0`, `RA=0x28112c`。heap summaryは `allocFailCount=0`、`[run] exiting loop`あり。
- diag104 candidate `0x1ff5a0`:
  - harvest `1`件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。
  - apply `2 generated edits, 1 register lines`。audit `PASS`。
  - register: `g_ps2RecompiledFunctionTable[261644] = sub_001FAFF0_0x1faff0; // 0x1ff5a0`。
  - direct callees `0x20d340`, `0x20d290`, `0x20d260`, `0x122cd0`, `0x28f320` は登録済み。
  - diag103 vs diag104 state compare: `DETERMINISTIC` / common vblank `100..13600` / `fields_first_diff={}`。
  - diag104 FPS demo `9000-13600`: host_avg `8.8`, perf_samples `83`, low `82`, high `0`, alone `87.8`, upload `7.3`, transfer `2.3`, untracked/s `12.52`, prims/batch `192.5`, boxpx `73248.9`。local candidate反映によるFPS有意差は引き続き未確認。
- diag105 candidate `0x1ff5a0` 反映後の local build/run 開始:
  - `diag105_fast_1ff5a0_build`: notify `exit:0` @ `18:49:12`。build log `2,672` bytes @ `18:49:04`、exe `56,511,488` bytes @ `18:49:03`。
  - `diag105_fast_1ff5a0_run`: pid `9104` / log `scratch/diag105_fast_1ff5a0_run.log`。
- `diag105_fast_1ff5a0_run` 完了確認:
  - notify `exit:0` @ `19:09:36`。
  - log `1,105,858` bytes @ `19:09:36`。
  - final `last_pc=0x1ff4a0`, `RA=0x280dd4`, `branch_pc=0x280dcc`。
  - heap summaryは `allocFailCount=0`、`[run] exiting loop`あり。
  - diag104 vs diag105 state compare: `DETERMINISTIC` / common vblank `100..13600` / `fields_first_diff={}`。
  - diag105 FPS demo `9000-13600`: host_avg `7.9`, perf_samples `95`, low `95`, high `0`, alone `87.6`, upload `7.4`, transfer `2.3`, untracked/s `10.91`, prims/batch `182.5`, boxpx `72587.4`。local variation。
- diag105 candidate `0x1ff4a0`:
  - harvest `1`件、evidence `classification=A`, `runtime_confirmed=True`, `static_present=True`。
  - apply `2 generated edits, 1 register lines`, audit `PASS`。
  - register: `g_ps2RecompiledFunctionTable[261414] = sub_001FAFF0_0x1faff0; // 0x1ff4a0`。
  - direct callees `0x122cd0`, `0x20d340`, `0x20d260`, `0x20cdd0`, `0x28eb00`, `0x20cdc0`, `0x1b6010` は登録済み。
- diag106 local build/run:
  - `diag106_fast_1ff4a0_build`: notify `exit:0` @ `19:14:27` / log `2,672` bytes @ `19:14:20` / exe `56,511,488` bytes @ `19:14:19`。
  - `diag106_fast_1ff4a0_run`: pid `8944` / log `scratch/diag106_fast_1ff4a0_run.log`。
- remote `relay_run_fps_diag102` 完了確認:
  - local notify `exit:0` @ `19:28:32` / copied run.log `1,053,110` bytes @ `19:28:23`。
  - remote terminal `last_pc=0x1ff5a0`, `RA=0x28112c`。local diag104 terminalと一致。
  - remote diag101/diag99 vs remote diag102 state compare: `DETERMINISTIC`, common `100..13600`。
  - remote demo `9000-13500`: host_avg `8.8`, perf_samples `79`, low `77`, high `0`。candidate反映でFPS窓は改善していない。
  - remote harvest: `0x1ff5a0` is `ALREADY_REGISTERED` in local current scratch。remote build時点の未登録候補到達証拠。
- `diag106_fast_1ff4a0_run` 完了確認:
  - notify `exit:0` @ `19:31:41` / log `1,092,747` bytes @ `19:31:41`。
  - final `last_pc=0x1ff3e0`, `RA=0x280e00`, `branch_pc=0x280df8`。
  - heap summary stable, `[run] exiting loop`あり。
  - diag105 vs diag106 state compare: `DETERMINISTIC`, common `100..13600`。
  - diag106 FPS demo `9000-13600`: host_avg `7.6`, perf_samples `94`, low `93`, high `0`。local variation。
- diag106 candidate `0x1ff3e0`:
  - harvest `1`件、evidence `classification=A`, `runtime_confirmed=True`。
  - apply `2 generated edits, 1 register lines`, audit `PASS`。
  - register: `g_ps2RecompiledFunctionTable[261366] = sub_001FAFF0_0x1faff0; // 0x1ff3e0`。
  - direct callees `0x122cd0`, `0x20d340`, `0x20d290`, `0x205c90`, `0x20bb30` は登録済み。
- diag107 build開始: `diag107_fast_1ff3e0_build` pid `1164`。次候補は `0x1ff3d0` が最も近い静的候補だが、run evidence待ち。
- remote `relay_run_fps_diag104` 送信: local poller pid `13564` / log `scratch/relay_run_fps_diag104.log`。current scratch candidatesは `0x1ff5a0`, `0x1ff4a0`, `0x1ff3e0` apply済み。remote profile内で次terminal blockerとFPS窓を確認する。
- `diag107_fast_1ff3e0_build` 完了: notify `exit:0` @ `19:36:58` / log `2,672` bytes @ `19:36:53` / exe `56,511,488` bytes @ `19:36:52`。
- `diag107_fast_1ff3e0_run` 完了: notify `exit:0` @ `19:57:28` / elapsed `14分51秒` / log `1,094,228` bytes @ `19:57:27` / final `last_pc=0x239300`, `RA=0x13581c`, `branch_pc=0x135814`。
- diag106 vs diag107 state compare: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。terminal blockerは `0x1ff3e0` から `0x239300` へ進行。
- diag107 candidate `0x239300`: harvest `1`件 / evidence `classification=A`, `runtime_confirmed=True`, `static_present=True` / apply `2 generated edits, 1 register lines` / audit `PASS`。register line `g_ps2RecompiledFunctionTable[320702] = sub_00239290_0x239290; // 0x239300`。
- diag107 FPS demo `9000-13655`: host_avg `7.1`, perf_samples `105`, low `105`, high `0`。terminal blocker進行のみでFPS窓改善なし。`diag108_fast_239300_build` 完了: notify `exit:0` @ `20:04:05` / log `2,672` bytes @ `20:04:00` / exe `56,513,024` bytes @ `20:04:00`。`diag108_fast_239300_run` 開始: pid `13656` / log `scratch/diag108_fast_239300_run.log`。
- `diag108_fast_239300_run` 完了: notify `exit:0` @ `20:20:56` / log `1,107,565` bytes @ `20:20:56` / final `last_pc=0x24d210`, `RA=0x1ce9e0`, `branch_pc=0x1ce9d8`。
- diag107 vs diag108 state compare: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。terminal blockerは `0x239300` から `0x24d210` へ進行。
- diag108 candidate `0x24d210`: harvest `1`件 / evidence `classification=A`, `runtime_confirmed=True`, `static_present=True` / apply `2 generated edits, 1 register lines` / audit `PASS`。
- diag108 FPS demo `9000-13600`: host_avg `6.6`, perf_samples `115`, low `115`, high `0`, alone `88.0%`。dispatch進行だけではFPS窓改善なし。
- FPS改善ソースを `scratch/vendor_fps/PS2Recomp` へ分離し、Step1診断カウンタとStep2 `QueuePrimitive` bounds-based置換を適用。
- `diag_fps_step2_configure` 完了: notify `exit:0` @ `20:32:36` / log `37,151` bytes / `scratch/build/PS2Recomp_fps/PS2RetroX.sln` `47,174` bytes @ `20:32:36`。
- `diag_fps_step2_fast_build` は aggressive logs ONのまま進めかけたため停止。`diag_fps_step2_reconfigure_off` 完了で `PS2X_ENABLE_AGRESSIVE_LOGS=OFF` をCMakeCacheで実測確認。`diag_fps_step2_off_build` pid `696` 開始。
- remote `relay_run_fps_diag104` 完了: `done` / `exit=0` / run log `1,045,125` bytes @ `21:14:26` / final `last_pc=0x239300`, `RA=0x13581c`。
- remote diag102 vs diag104 state compare: `DETERMINISTIC`。remote FPS demo `9000-13500`: host_avg `9.0`, low `71`, high `0`, alone `87.4%`。
- remote `relay_run_fps_diag105` 送信開始: local poller `relay_diag105_remote_poll` pid `10476`。remote sourceは current `scratch/vendor` の dispatch candidate `0x24d210` を含む見込み。GS Step2は `vendor_fps` 側のみで remote dispatch trackには混入しない。
- main dispatch treeへ一時的に入れた GS Step1診断カウンタは分離方針へ戻すため `scratch/gs_backend_diag109_step1_before.cpp` から元へ復元した。main vendorのGS診断/Step2はなし。
- external review `hokuto-convert-fps-fix-gs-cpu-backend-v3.md` 精査済み。推奨はStep1診断カウンタ先行、Step2 bounds-based batchingは隔離A/B後に判断。詳細: `docs/ai/reference/ps2-performance-baseline.md` §28、`docs/ai/backlog.md` P0。
- 2026-11-30 23:39 JST: ユーザー指示「クラッシュ調査とfps調査は常に並行で進めてください」。恒久方針: `docs/ai/decisions/2026-11-30-crash-and-fps-parallel-operation.md`。
- 実行反映: FPS build `diag_fps_step2_off_build` pid `696` と dispatch build `diag109_fast_24d210_build` pid `3792` を並行実行。remote dispatch `relay_run_fps_diag105` poller pid `10476` も並行。local runnerは同時起動しない。
- 2026-11-30 23:47 JST: ユーザー確認「114側はビルドに時間のかかるfps調査用、ローカルでクラッシュ調査の並行」。恒久マッピング: `docs/ai/decisions/2026-11-30-remote-114-fps-local-crash-parallel-mapping.md`。
- 修正反映: local crash runner `diag109_fast_24d210_run` pid `2164` 開始。remote `relay_run_fps_diag105` は remote FPS baselineとして扱い、dispatch candidate primary進行は local側で行う。remote GS Step2評価は local FPS variant確認後に `scratch/vendor_fps` をremote分離同期して行う。
- 2026-11-30 23:57 JST: 過去指示の重複/矛盾監査。`2026-11-30-crash-and-fps-parallel-operation.md` は `2026-11-30-parallel-crash-fps-relay.md` の重複として superseded 表示。`performance-investigation-permission-phase.md` と `runner-wait-perf-prep.md` の新規 perf build tree禁止は `fps-source-separation-external-review-v3.md` で分離条件付きに superseded 表示。`candidate-build-dual-track.md` の FPS低優先は「停止しない並行」へ refined 表示。AGENTS.md のユーザー指示表とR004運用へ正典ポインタ追加。
- `diag109_fast_24d210_run` 完了: notify `exit:0` @ `00:01:37` / log `1,107,164` bytes @ `00:01:37` / final `last_pc=0x1fc4c0`, `RA=0x280dd4`。heap summary stable。
- diag108 vs diag109 state compare: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。terminal blockerは `0x24d210` から `0x1fc4c0` へ進行。
- diag109 candidate `0x1fc4c0`: harvest `1`件 / evidence `classification=A`, `runtime_confirmed=True`, `static_present=True` / apply `2 generated edits, 1 register lines` / audit `PASS`。register line `g_ps2RecompiledFunctionTable[258350] = sub_001FAFF0_0x1faff0; // 0x1fc4c0`。
- diag109 FPS demo `9000-13668`: host_avg `7.5`, perf_samples `96`, low `94`, high `0`, alone `87.3%`。dispatch進行だけではFPS窓改善なし。
- `diag110_fast_1fc4c0_build` 開始: pid `15252`。`diag110_fast_1fc4c0_run` 開始: pid `6020` / `ps2EntryRunner` pid `13496`。
- `diag_fps_step2_off_build` 完了: notify `exit:0` @ `00:23:07` / elapsed `59分29秒` / log `5,587` bytes @ `00:22:34` / exe `scratch/build/PS2Recomp_fps/ps2xRuntime/Release/ps2EntryRunner.exe` `55,732,224` bytes @ `00:22:33`。warnings `LNK4006`, `LNK4088` はfast track常時。
- FPS成果未完了: local FPS variant runは dispatch runner `diag110` 実行中のため未開始。Step1/Step2の効果 (`alone_reasons`, `z_modes`, demo FPS, state hash, black_frames, 目視) は未測定。remote `vendor_fps` 分離評価は remote diag105 baseline完了後に実施予定。
- `diag110_fast_1fc4c0_run` 完了: notify `exit:0` @ `00:24:50` / elapsed `15分13秒` / log `1,099,691` bytes @ `00:24:08` / final `last_pc=0x1ff3d0`, `RA=0x280f38`。heap summary stable。
- diag109 vs diag110 state compare: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。terminal blockerは `0x1fc4c0` から `0x1ff3d0` へ進行。
- diag110 candidate `0x1ff3d0`: harvest `1`件 / evidence `classification=A`, `runtime_confirmed=True`, `static_present=True` / apply `2 generated edits, 1 register lines` / audit `PASS`。
- diag110 FPS demo `9000-13668`: host_avg `7.1`, perf_samples `108`, low `108`, high `0`, alone `86.6%`。dispatch進行だけではFPS窓改善なし。
- `diag_fps_step2_off_run` 開始: pid `5652` / log `scratch/diag_fps_step2_off_run.log`。local FPS variantの効果測定を開始。
- `diag_fps_step2_off_run` 完了: notify `exit:0` @ `00:35:17` / elapsed `9分3秒` / log `965,524` bytes @ `00:35:17` / final `last_pc=0x1fc4c0`, `RA=0x280dd4`。heap summary stable。
- FPS variant perf demo `9000-13600`: host_avg `12.7`, perf_samples `50`, low `34`, high `0`, black_max `1`, alone `0.0%`, upload `13.6%`, transfer `4.4%`。baseline diag109 demo `7.5` / alone `87.3%` に対し host_avg は改善したが、`serialBatch` 大と `flush_transfer` 2428/s 相当の多発フラッシュが見える。
- GS Step1診断: `alone_reasons frame_depth=0 reads_frame=0 reads_depth=0 self_alias=0`、`z_modes zte0=0 no_access=多数 read_only/write_only/read_write=0`。
- FPS variant vs diag109 state compare: `NON_DETERMINISTIC`。first diffs `parts_sched/sched` @ `100`, `parts_ram/ram` @ `200`, `ctx/eeCycle/cpu/delay/gpr128` @ `2400`, `parts_cop1` @ `13100`。GS Step2適用は guest scheduler/RAMへ影響している疑い。visual correctnessは未確認。
- 判断: FPS variantは速度改善候補だが、guest state分岐があるため main dispatch treeへ反映不可。vendor_fps側でさらに視覚/VRAM/決定論安全性を確認する必要がある。
- dispatch並行: candidate `0x1ff3d0` apply済み、`diag111_fast_1ff3d0_build` 開始 pid `13252`。
- `diag111_fast_1ff3d0_build` 完了: notify `exit:0` @ `00:38:21` / log `2,672` bytes @ `00:38:16` / exe `56,513,536` bytes @ `00:38:15`。`diag111_fast_1ff3d0_run` 開始: pid `10908`。
- 2026-11-30 00:50 JST: ユーザー指示「速度比較よりも早急なFPS向上が急務」。FPS向上は candidate runner wall time短縮に直結する優先事項。恒久: `docs/ai/decisions/2026-11-30-candidate-runner-fast-env-and-fps-priority.md`。
- 即時反映: AGENTS.mdのcandidate runner既定envをfast envへ変更。`PS2X_PERF_LOG` / `PS2X_GS_STATS` を既定でunsetし、`PS2X_R004_DIAG_STOP=1` / `PS2X_STATE_HASH=100` / `PS2X_GUEST_HEAP_GUARD=0` / `PS2X_SCHED_DETERMINISTIC=1` のみ。full diagnostic runは個別解析用へ分離。
- 次action: `diag111` run完了後は next dispatch runnerをfast envで実行。FPS側は dispatch runner非占有中に pure FPS control runまたはremote FPS baseline完了評価を進める。
- `diag111_fast_1ff3d0_run` 完了: notify `exit:0` @ `00:55:47` / elapsed `16分15秒` / log `1,111,017` bytes @ `00:55:47` / final `last_pc=0x1ff1a0`, `RA=0x28112c`。heap stable。
- diag110 vs diag111 state compare: `DETERMINISTIC`, common vblank `100..13700`, `fields_first_diff={}`。terminal blockerは `0x1ff3d0` から `0x1ff1a0` へ進行。
- diag111 candidate `0x1ff1a0`: harvest `1`件 / evidence `classification=A`, `runtime_confirmed=True`, `static_present=True` / apply `2 generated edits, 1 register lines` / audit `PASS`。
- diag111 FPS demo `9000-13668`: host_avg `7.1`, low `110`, high `0`, alone `87.2%`。dispatch進行だけではFPS窓改善なし。
- `diag112_fast_1ff1a0_build` 開始: pid `14792`。次 `diag112_fast_1ff1a0_run` は fast envで wall time短縮効果を実測予定。
- 2026-11-30 01:06 JST: ユーザー指示「fps調査側の成果をクラッシュ調査側に反映する場合、クラッシュ調査の解析に支障が出るものはまだ実施しないでください。その場合は保留バックログとして記録だけ」。恒久ゲート: `docs/ai/decisions/2026-11-30-fps-result-crash-analysis-nonimpedance-gate.md`。
- 反映: GS Step2 bounds-based batchingは `NON_DETERMINISTIC` と `flush_transfer` 多発のため保留バックログ。main dispatch treeへGS成果を入れない。fast candidate runnerは heap診断 `PS2X_CALLBACK_STACK_DIAG=1` を保持し、PERF/GSStatsのみ削る安全側へ修正。
- `diag112_fast_1ff1a0_build` 完了: notify `exit:0` @ `01:01:51` / log `2,672` bytes @ `01:01:47` / exe `56,513,536` bytes @ `01:01:46`。`diag112_fast_1ff1a0_run` 開始: pid `16488` (fast heap diag keep, no PERF/GSStats)。
