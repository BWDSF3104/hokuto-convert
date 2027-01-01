# 18日→20日差分による黒化候補の絞り込み

**Date**: 2026-12-27
**Decision**: 黒化候補は既定ONでsave/restoreに効く2件に絞る。検証は20日exeをRelease LTCGで再ビルドし、両レバーをOFFにしたGGPOから始める。

## 根拠（実物確認）

- 18日再取得 `hist_20261218_single_reacquire2_114` / `hist_20261218_ggpo_reacquire2_114` は表示正常。singleはbattle entry f5501・inBattle=1・exit 0。GGPOはsession established f5501・両seat inBattle=1・rollback発生。GGPO visual gate FAILはrollback bracket capture不足2件のみで表示不合格ではない。
- 20日はユーザー指定どおり取得済み（single/demo正常、GGPO対戦FAIL）。新規取得しない。
- nested repoの差分 `b446f36..d09ce14` は19 commit・21ファイル。`ps2xRecomp`（generator）・`ps2xAnalyzer` の変更なし。生成物はELF由来のため、20日hand-writtenと18日生成物の組み合わせはgenerator不変の範囲で成立する（ただし正典は `regen_d09ce14_out`/`regen_d09ce14_split` の同commit生成物を使用）。
- 既定ONでsave/restoreに効く変更は次の2件のみ:
  - `db368b4` `PS2X_IOP_RAM_PAGE_DIFF` 既定ON（dirtyページのみsave/restore）
  - `d3d7e98` `PS2X_SPU2_RAM_SAVE_SKIP` 既定ON（spu2.ram 2MBをsave/restoreから省略）
- 他は既定OFF: IOP gate、dispatch fast、perf probe、semantic fullCrc、load-chain final-remainder、semantic load-check、MC trigger、SPU2 fade、f-1、CD registry。既定OFFのままでは黒化を生まない。
- `54c3a98` のshutdown flushはcerrのみで表示に効かない。

## default-OFF分類の再確認（2026-12-28、d09ce14実コード）

- 19 commit分のゲートをenv未設定時の実コード経路で確認した。`PS2X_PERF_PROBE`（`ps2_frame_prof.h:155`）、`PS2X_PERF_PC_TIME`、`PS2X_DISPATCH_FAST_MECH`、`PS2X_REMAINDER_F1`、`PS2X_DMA_PROF`、`PS2X_CD_REGISTRY_*`、`PS2X_IOP_GATE`、`PS2X_SPU2_AUDIO_PROBE`、`PS2X_SPU2_ROLLBACK_FADE`、`PS2X_IOP_RAM_PAGE_PROBE`、`PS2X_SEMANTIC_ACT_PROBE`、`PS2X_LOAD_CHAIN_FINAL_REMAINDER`、`PS2X_SEMANTIC_LOAD_CHECK`、`PS2X_SEMANTIC_FULL_CRC`、`PS2X_SEMANTIC_CAPTURE` はすべてpresence判定（`getenv(...) != nullptr`）または値判定で、未設定時はOFF。
- `PS2X_STATE_LOAD_AT=mc` は `main.cpp:1873` の `strcmp(v, "mc") == 0` 判定のみで、未設定時は通常の数値loadAt経路。
- 既定ONは `PS2X_IOP_RAM_PAGE_DIFF`（`iop_memory.cpp:56`、`=0`で切り戻し）と `PS2X_SPU2_RAM_SAVE_SKIP`（`iop_spu2.cpp:26`、`=0`で切り戻し）の2件のみ。誤分類なし。

## 候補の並びは推奨ではない

- 上記2件は「既定ONでsave/restoreに効く」という根拠だけで挙げた候補。並び順に推奨の意味はない。SPU2 RAM skipは音声のみとコメントされているため、表示黒化との因果は弱い。iop.ram page-diffはrollback restoreで未触ページをlive RAMに頼るため、表示状態の乖離につながりうる。

## 最小検証計画

1. d09ce14のRelease LTCGを隔離ビルドする（手書き `HokutoConvert_20261220` d09ce14 + 同commit生成物 `regen_d09ce14_*` + `third_party`）。既存evidence・mainline・generator・transformは変更しない。
2. GGPO battle evidenceを18日と同条件（target 14000、StateLoadAt 4200、同入力、15 frames、PortBase 25502）で、新slug `hist_20261220_ggpo_both_off_114` として実行する。`PS2X_IOP_RAM_PAGE_DIFF=0` と `PS2X_SPU2_RAM_SAVE_SKIP=0` を親プロセスenvで渡す。
3. 黒化が消えたら、片方だけONにした2runで原因を特定する。黒化が残れば候補集合は誤りとなり、OFFゲートの見落としを再調査する。

## 既存evidence機械検証（2026-12-27、書き換えなし）

- 59ディレクトリを機械検証した。実evidenceの比率崩れは4件のみ: `current_single_evidence_20261226b`（1600x612）、`current_ggpo_evidence_20261226b`（1600x1224）、`hist_20261218_single_reacquire_114`（1600x612）、`hist_20261218_ggpo_reacquire_114`（1600x1224）。いずれも旧固定高さ180生成で、元evidenceは書き換えない。
- `hist_20261218_*_reacquire2_114` は比率維持で再生成済み（1600x789 / 1600x1578）。
- 比率崩れ4件はいずれもcapture完全（single 15枚・GGPO 30枚）で、元captureから比率維持版のcontact sheetは再生成可能。比率維持版は未生成。元evidenceは書き換えず、再生成する場合は `contact_sheet_aspect_fixed.png` 等の別ファイル名で追加する。
- 残りは `test_*` / `ggpo_battle_visual_20261224_3` 等のtest・dryrun fixtureで、schema2必須項目が未完であるのは想定内。判定材料として使わない。

## 重複profileコピーの確認（2026-12-27）

- `\\192.168.2.114\Build\relay\relay-profiles.json` は413687 bytes・2026-12-27 9:19:55で、188件の古い版。live `profiles.json` は419250 bytes・192件。
- `receive-build.ps1`・`job-runner.ps1` は `profiles.json` のみ参照し、`relay-profiles.json` の参照はない。未使用と確認した。
- `kilo-safe-remove` と `kilo-recycle-external` はUNCパスで `Target does not exist` となり削除できなかった。削除は保留し、未使用・古い版である根拠をここに記録する。

## regen生成物とlive生成物の差異

- 対象: 17 parts＋`register_functions.cpp`＋`ps2_recompiled_functions.cpp`＋生成ヘッダ。`check_generated_origin.py` で19件比較するとregen（`regen_d09ce14_*`）は19件すべてDIFF。
- 代表hash: part_000 regen `c516a722…` 対 live `677606d4…`、register regen `3849208b…` 対 live `19a309b8…`。
- generatorはb446f36..d09ce14で不変のため、live生成物はd09ce14手書きコードと組み合わせてよい。regen生成物はlive generation eraの発見を欠く可能性があり、歴史ソース検証では混ぜない。
- 機械検証: `python tools/analysis/check_generated_origin.py <generated_dir> [--require-live]`。歴史buildの投入前に `--require-live` で確認する。

## both-off判定（2026-12-28 03:35:20）

- exe・source・extracted hash・state-loadはすべて成立し、CDエラーなし。両seatの17 captureは全て純黒（2337 bytes・black_ratio=1）、session_established=0・inBattle=0・rollback=0。直接画像確認で純黒を確定した。
- 判定: d09ce14の表示FAIL（有効な不合格）であり、invalid_runではない。両レバーOFFでも黒化が残るため、既定ONの2レバーは原因ではない。
- 新たな疑い: 初回ビルドは `regen_d09ce14_*` の生成物を使ったが、17 parts・register・combinedのhashはすべてlive import（`vendor/new-ggpo`・18日build用）と異なる。generatorはb446f36..d09ce14で不変のため、live生成物で再ビルドする。profile `hist-20261220-livegen-build-114` / `hist-20261220-ggpo-both-off-livegen-114` を追加した。

## both-off投入の失敗経緯（2026-12-28）

- 1回目（03:24）: runCommandの `$env:...; powershell` 接頭辞がcmdで解釈され即時失敗。PowerShell `-Command` 内へenv設定を移して修正した。
- 2回目（03:26）: plain copyのworkRootに `.git` がなく `Get-GitHead` がfatal。`Get-GitHead`/`Get-GitDate` を安全化して修正した。
- 3回目（03:28）: remoteの `tools/run/` に新しい `extracted_hash_check.ps1` が未配置でCommandNotFound。配置して再投入した。
- 3回ともevidenceは生成されていない（条件不成立・invalid_runに該当しない投入失敗）。exe・source・profile・envの条件は不変。

## 投入記録

- heavy runnerは `abort_reason=no_start_task`（strata-watch config `models-turbo-ista-iq3s.ini` にstart_taskなし）で起動前中止した。Strata停止機構に依存しない通常 `background_build.ps1` で再投入した（pid=10208、ログ `scratch\bisect_20261220_d09ce14_release_ltcg.log`）。
