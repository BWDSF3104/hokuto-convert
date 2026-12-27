# 20日ソースの隔離ビルドに必要な生成物が不足（解決済み・2026-12-28）

- 解決: live 生成物（`vendor/new-ggpo`・part_000 `677606D4…`）で d09ce14 を再ビルドした exe（`BB7D0FDD…`・57,348,608 bytes・RELEASE_OK）で両レバー OFF 検証を行い、両 seat session f5501・inBattle=1・17 capture 表示正常を確認した。黒化要因は陳腐化した `scratch/vendor_unified` 生成物（part_000 `CA416D12…`）であり、20日手書きコード・両レバーは原因でない（`decisions/2026-12-28-both-off-judgment-basis.md`）。prelaunch_check に live 出自検証（check 7）を追加済み。

- 対象commit: `d09ce14586feb7961c9bb6892fa23443ac5690d7`（2026-12-20T07:57:26+09:00）
- 分離worktree: `S:\Documents\Kilo_Commons\HokutoConvert_20261220`
- 確認: `tools/build/prelaunch_check.ps1` はfail-fastで停止。`ggpo_nat.h/cpp`、`third_party`、生成ヘッダ、`ps2_recompiled_functions.cpp`、17 part（0/17）が不足し、linked worktreeの`GeneratedSourceDir`も未宣言。
- 既存記録§6.217〜§6.227では、現行生成物や現行`ggpo_nat`を混ぜたd09ce14ビルドは判定に使えないとされている。現行generatorでは12/20 judge exeの生成物を再現できない。
- 推奨: 現行生成物・現行`ggpo_nat`・混ぜexeで補完せず、20日当時の生成物/registerを復元するか、対応するgeneratorで再生成してから隔離ビルドする。復元元または再生成手順の承認が得られるまで20日エビデンスは未取得とする。
- 現行exeと18日isolated worktreeは別系統のままで継続する。20日の不足を現行scratchで埋めない。
