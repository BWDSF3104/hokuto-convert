# R004 dynamic entry 登録チェーンの進め方（2026-11-27）

**Status**: 実験方針として採用（scratch 内隔離実験のみ。mainline 統合は未判断）

## 目的

`sub_002A45D0` object dispatch から始まる dynamic entry 経路を、runtime 機能変更ではなく generated function table 登録と diagnostic 追加だけで段階的に進める。

## 現在の実験状態

- `0x2a46b0`: `sub_002A45D0_0x2a45d0` として登録済み。object dispatch state `0 -> 1 -> 3 -> 4` を確認。
- `0x145750`: `sub_001456A0_0x1456a0` として登録済み。`sub_00144710` の handler table JALR 先として実行を確認。
- `0x145550`: `sub_001454E0_0x1454e0` として登録済み。run55 で last tick pc が `0x144f50` まで進んだ。
- `0x144f50`: `sub_00144F00_0x144f00` として run56 用に登録済み。

## 登録手順

各 target について次を同時に行う:

1. `register_functions.cpp` に target slot を追加する。
   - slot は `(target - 0x100008) / 4`。
   - 例: `g_ps2RecompiledFunctionTable[70610] = sub_00144F00_0x144f00; // 0x144f50`
2. generated `ps2_recompiled_functions.cpp` の該当 function switch に case を追加する。
   - 例: `case 0x144f50u: goto label_144f50;`
3. 該当 address の generated comment 直前に label を追加する。
   - 例: `label_144f50:`
4. `ps2_runtime.cpp` の dispatch diagnostic に target を追加する。
5. runner watch pattern に dispatch-entry pattern を追加する。

## 監視方針

- `progress-target-reached` だけでは成功としない。
- `[EeScheduler:missing-target]` と last tick pc を必ず見る。
- `Return target=0x0` は sentinel 候補だが、watch pattern で分離監視する。
- dispatch entry の `+8` state 変化を見て object dispatch が進んだか確認する。

## 次に見るべき候補

`0x2C8DB0` handler table の残 target:

- `0x1451B0` -> `sub_00145170_0x145170`, slot `70762`
- `0x1450B0` -> `sub_00145060_0x145060`, slot `70698`
- `0x144E40` -> `sub_00144DF0_0x144df0`, slot `70542`
- `0x144D30` -> `sub_00144CE0_0x144ce0`, slot `70474`
- `0x144C20` -> `sub_00144BD0_0x144bd0`, slot `70406`
- `0x144B10` -> `sub_00144AC0_0x144ac0`, slot `70338`
- `0x144A00` -> `sub_001449C0_0x1449c0`, slot `70270`
- `0x144930` -> `sub_001448E0_0x1448e0`, slot `70218`
- `0x144840` -> `sub_001447F0_0x1447f0`, slot `70158`

## 残 target の性格

- `0x1451b0`, `0x1450b0`, `0x144e40`, `0x144d30`, `0x144c20`, `0x144b10`, `0x144a00`, `0x144930`, `0x144840` は、静的に request handler 候補として似ている。
- 多くが `func_147660`, `func_1B2550`, `func_144780`, `func_147D00`, `func_1467B0`, `func_145E10` を呼び、request object の `+6`, `+C`, `+20`, `+1C`, `+3C` / `+4C` を使う。
- したがって dynamic entry 登録が一段進んだ後は、単なる table 登録だけでなく request object の初期化元と DMA submit 完了経路を追う必要がある。

## 判断

- dynamic entry 未登録は generated function table と switch/label の両方が揃わないと runtime 上で実行されない。
- 登録は scratch 実験に限定し、mainline 統合は別途判断する。
- 次の blocker が request/DMA 経路なのか、record manager / heap 確保失敗なのかを、dispatch entry と missing target の変化で切り分ける。

## 2026-11-27 追記: run57 / run58 / run59 の状態

- run57: `0x1451b0` 登録により request handler 実行、pump produce/consume、DMA send、textured GS prim、asset RPC wrapper trace を確認。missing target は `0x2a4670`。
- run58: `0x2a4670` 登録により `sub_002A45D0` 内別 block が 50 回実行。memory card 検索、DMA/GIF 増加、GS textured draw loop を確認。missing target は `0x29fe20`。
- run59: `0x29fe20` を `sub_0029F7C0_0x29f7c0` の alias 入口として登録済み。次は scene handler table `0x2F9140` の未登録入口と asset wrapper 誤分類実験を評価する。

## 2026-11-27 追記: scene handler table 実験方針

- `sub_0029EAF0` の `0x29eb38` で `0x2F9140 + index*4` から handler を load して `jalr` する。
- `scratch\r004_scene_handler_table_2f9140.txt` と `scratch\r004_scene_handler_table_registration.txt` で table 値と登録状況を保存。
- `scratch\r004_scene_handler_snippets.txt` に未登録候補の register/case/label snippet を生成済み。run59 以降は missing target が出た入口を 1 件ずつ登録し、scene state 遷移と描画/asset 完了への寄与を確認する。

## 2026-11-27 追記: asset wrapper 誤分類実験方針

- run57/58 の trace で `0x2988D0`, `0x29A570`, `0x29A3C8`, `0x29A4A0`, `0x29A6B0` が実行経路上に出る。
- 現行 scratch generated では `0x29A3C8`, `0x29A4A0`, `0x29A570` が `scePad2Read`, `scePad2GetButtonProfile`, `scePad2GetState` stub へ誤分類されている。
- `scratch\ps2recomp_out_skip` には同じ address の request table wrapper 版がある。`docs\ai\tmp\r004_replace_asset_wrapper_stubs.py` で 3 関数を skip 版へ置換する dry-run まで確認済み。
- 実験は dynamic entry 登録実験と分離する。まず run59 で `0x29fe20` 登録後の missing target と asset/GS 進行を確認し、その後 wrapper 置換実験を単独 diff として適用する。置換後は baseline backup `scratch\r004_generated_before_asset_wrapper.cpp` と vendor/generated diff を保持し、heap guard / alloc fail / DMA / GS draw / missing target を比較する。
