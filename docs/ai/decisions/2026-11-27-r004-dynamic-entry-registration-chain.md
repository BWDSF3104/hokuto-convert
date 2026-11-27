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
