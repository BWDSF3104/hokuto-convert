# KI-20261126-12: analyzer_jump_tables 生成コードが request table wrapper を scePad2 stub と誤分類している

**Status**: Open
**Date**: 2026-11-26
**Related**: `docs/ai/tasks/archive/2026-11-26-r006-asset-formats.md`, `scratch/ps2recomp_out_analyzer_jump_tables/ps2_recompiled_functions.cpp`, `scratch/ps2recomp_out_skip/ps2_recompiled_functions.cpp`

## 症状

`scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` では `sub_0029A3C8` / `sub_0029A4A0` / `sub_0029A570` が `ps2_stubs::scePad2Read` / `ps2_stubs::scePad2GetButtonProfile` / `ps2_stubs::scePad2GetState` 呼び出しへ置換されている。一方 `scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp` では同じアドレスが `0x364A48 + index*0x334` table を参照し、`sub_0029A808` 経由で `sub_00299570` を呼ぶ request table wrapper として生成されている。

## 静的証拠

- `ps2recomp_out_analyzer_jump_tables` 側:
  - `sub_0029A3C8` は `ps2_stubs::scePad2Read` だけを呼ぶ。
  - `sub_0029A4A0` は `ps2_stubs::scePad2GetButtonProfile` だけを呼ぶ。
  - `sub_0029A570` は `ps2_stubs::scePad2GetState` だけを呼ぶ。
- `ps2recomp_out_skip` 側:
  - `sub_0029A3C8` は `0x364A48 + $s1*0x334` entry status `+4` を確認し、`sub_0029A808` -> `sub_0029A860` へ進む。
  - `sub_0029A4A0` は `sub_0029A570` 呼び出し後、`0x364A48 + $s1*0x334` entry status `+4` を確認し、`sub_0029A808` -> `sub_0029A8C8` へ進む。
  - `sub_0029A570` は `0x364A48 + $s1*0x334` entry status `+4` を確認し、`sub_0029A808` -> `sub_0029A930` へ進む。
  - `sub_002988D0` の `0x298984` から `sub_0029A3C8` が呼ばれる。

## 影響

- 現行 `ps2recomp_out_analyzer_jump_tables` 出力だけを追跡すると、`sub_00299570` / `sub_0029A808` の caller chain が `scePad2` stub で途切れる。
- R006 の `record +0x18` consumer 追跡では、`ps2recomp_out_skip` 側の request table wrapper chain を docs/static 候補として併用する必要がある。
- これは PS2Recomp の syscall / jump table override 候補が game 内 wrapper 関数へ誤適用されている可能性を示す。

## 候補

- `ps2recomp_out_skip` 側の実コードを docs/static の暫定正典として扱い、`0x364A48` table producer を追跡する。
- `ps2recomp_out_analyzer_jump_tables` の override 対象から `0x29A3C8` / `0x29A4A0` / `0x29A570` を除外する設定候補を docs/static で評価する。
- runtime 変更や再生成は、実装開始指示があるまで行わない。

## 2026-11-27 追加: request handler table との区別

- R004 で追跡している `0x2C8DB0` handler table target 群（`0x145750`, `0x145550`, `0x144f50`, `0x1451b0` など）は、この KI の `0x364A48` request table wrapper 誤分類とは別経路。
- ただし両方とも request / asset / DMA 経路に接続する可能性があるため、dynamic entry 登録で request handler へ到達した後は、`0x364A48` table producer 追跡と突き合わせる。

## 2026-11-27 追加: run57 動的証拠で asset completion wrapper 誤分類が実行経路上に出た

- `scratch\r004_gen_diag15_run57.log` line 2051 の trace に `0x2988D0`, `0x29A570`, `0x29A3C8`, `0x29A4A0`, `0x29A6B0` が観測された。
- 現行 scratch generated `scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp` では `sub_0029A3C8`, `sub_0029A4A0`, `sub_0029A570` が `ps2_stubs::scePad2Read`, `ps2_stubs::scePad2GetButtonProfile`, `ps2_stubs::scePad2GetState` へ置換されている。
- `scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp` では同じアドレスが `func_29A808`, `func_29A860`, `func_29A8C8`, `func_29A930`, `func_29A990`, `func_11A548` を呼ぶ request table wrapper として生成されている。
- したがって run57 の asset/RPC 完了 poll 経路は、実 wrapper ではなく pad stub を通っている可能性が高い。次実験では、隔離 scratch で `0x29A3C8` / `0x29A4A0` / `0x29A570` の generated body を `ps2recomp_out_skip` 側へ差し替え、`sub_002988D0` の status 取得と payload copy が変化するかを比較する。runtime 変更ではなく generated code 置換実験として扱い、baseline diff を保持する。

## 2026-11-27 追加: malloc wrapper 内の `sub_00102FB0` も stub 化されている

- `sub_00103058` は `func_10C9A0` 後に `func_102FB0` を呼び、その後 `func_10C9F0` へ抜ける malloc/cache wrapper 候補。
- 現行 scratch generated では `sub_00102FB0` が `ps2_stubs::sceSDC` へ置換され、stub は `setReturnS32(ctx, 0)` だけを行う。
- `scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp` では `sub_00102FB0` が COP0 TagLo と cache/sync を扱う guest code として生成されている。
- これは asset request buffer 確保経路に直接影響する可能性がある。asset wrapper 差し替え実験と同時ではなく、単独 diff として `sub_00102FB0` の skip 版置換実験を検討する。

## 2026-11-27 追加: memory card state check 内の `sub_001105C0` も stub 化されている

- `sub_0029E940` は `func_1105C0` を呼び、返り値 `-0x79`, `-0x78`, `-0x65`, `0` を state 値へ変換する memory card state check 候補。
- 現行 scratch generated では `sub_001105C0` が `ps2_stubs::sceMcInit` へ置換されており、stub は memory card root を作って `0` を返す。
- `scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp` では `sub_001105C0` が `0x2C7DCC` などの状態を読み、`func_102760` 等を経由する複雑な memory card init 候補として生成されている。
- run58 / run59 で memory card syscall 相当は成功しているため、この stub が即 blocker とは限らない。ただしタイトル画面前の state check が stub 値に依存している可能性があり、dynamic entry が詰まった場合は `sub_001105C0` skip 版置換を単独実験として検討する。

## 2026-11-28 追加: `sub_0029A1C0` 現行 `scePad2Init` 誤分類の追加静的証拠

- `scratch\ps2recomp_out_skip\ps2_recompiled_functions.cpp` の `sub_0029A1C0_0x29a1c0` は `$v0 = 0x360000 + 0xA48 = 0x360A48` を起点に、40 件分の stride `0x334` table entry の先頭 12 bytes を zero 初期化し、`0x2E7108 = 1` を書く。
- 現行 scratch generated では `scePad2Init_0x29a1c0` として `ps2_stubs::scePad2Init` へ置換されている可能性がある。この code pattern は pad socket init より request table init に整合する。
- 置換実験では `sub_0029A3C8` / `sub_0029A4A0` / `sub_0029A570` だけでなく、同じ request table helper cluster (`sub_0029A070`, `sub_0029A198`, `sub_0029A1C0`, `sub_0029A790`, `sub_0029A808`, `sub_0029A990`) の classification を docs/static で確認する必要がある。
- 2026-11-28 cluster dry-run: 現行 generated の `sub_0029A1C0` から `sub_0029A6B0` 直前まで 58 行が `scePad2Init` / `scePad2End` / `scePad2CreateSocket` / `scePad2DeleteSocket` / `scePad2Read` / `scePad2GetButtonProfile` / `scePad2GetState` へ置換されている。skip 版の同一境界は 1644 行の request table cluster。置換には current の `scePad2End_0x29a200` を消すため register table `419966` を `sub_0029A1C0_0x29a1c0; // 0x29a200` へ変更する必要がある。記録: `scratch\r004_request_stub_cluster_replacement_plan.txt`。
- 2026-11-28 run74 実測: cluster 置換を単独適用した build/run で new missing target `thread=2 entry=0x2984a0 pc=0x29a5b0` が発生。これは `sub_0029A570` 内 return continuation label で、generated switch/case は既に存在するため dynamic entry 追加で解消可能。FPS 自体は run73 baseline と同等だが、stub bypass ではなく本来 request helper path が実行されて scheduler 停止地点が進んだ。次の run75 で `0x29a5b0` 登録実験を継続する。記録: `scratch\r004_gen_diag32_run74_request_cluster_summary.txt`。

## 次の検証

- `ps2recomp_out_skip` 側で `0x364A48` table へ書き込む producer を grep する。
- `0x364980` / `0x364A00` / `0x364928` / `0x3649D8` へ書き込む absolute / relative producer を grep する。
- `func_29CE70` record `+0x18` が `0x364A48` table handle 経由で asset loader へ渡るかを docs/static で判定する。

## 2026-12-05 追加: 現行 vendor 判定 — request-wrapper が正・scePad2 routing は生成パス誤分類（入力線 (ii) 調査）

- 現行 vendor generated（`ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_014.cpp:89992`）の `sub_0029A3C8` は **request table wrapper**（`lui $v1,0x36`＋`addiu $a2,$v1,0xA48`＝0x360A48 table・stride 0x334・`mult $a0,$s1,$v0`）であり、**scePad2Read stub ではない**。現行 vendor part file には scePad2Read/scePad2GetState/scePad2GetButtonProfile 呼び出しが存在しない。
- → `sub_0029A3C8`/`A4A0`/`A570`（＋`A1C0` cluster）の正体は **request/table completion helper**; `scePad2*` への routing は **analyzer_jump_tables 生成パスの誤分類**（本 KI の当初症状・run57 trace/run74 実測）であり、**現行 vendor には存在しない**（現行 vendor は正常な request-wrapper）。
- **libpad/padman 未呼び出しの理由**（入力線 (ii)）: 誤分類で乗っ取られているのではなく、**到達範囲（fps 側壁 ~46850 まで）ではゲストがまだ入力読み取りを開始していない**ため（frame 16000 星空 intro・20000/30000 切り絵 = boot/intro/切り絵自動再生; タイトル/メニュー入力待机上位ではない）。入力読み取り（libpad）はタイトル/メニュー以降、あるいは壁の先で開始する可能性。
- 記録: `docs/ai/tasks/2026-12-04-input-line-controller-114.md` 2026-12-05 21:5x JST エントリ（(ii) 調査）。再分類作業は現行 vendor で不要（既に request-wrapper）; 入力経路の接続は「fps 側での進行（壁越え・タイトル入力待ち到達）」が前提手当てとして判断待ち。
