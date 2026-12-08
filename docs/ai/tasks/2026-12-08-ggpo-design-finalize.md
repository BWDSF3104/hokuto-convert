# GGPO 設計最終化（残項目・計測は run 空きに計画）

**Status**: 進行中
**Date**: 2026-12-08
**Next Action**: Phase 3 GGPO 設計最終化（2026-12-08）: §12.6 原作入力挙動決定記録済み（PCSX2 実測不要・忠実再コンパイルコードで決定・§11 更新）。save-scope 要確定3件 §12.1 最終化済み・コード grounding 確認（GS=gs_frontend GSTransferCommand+FIFO・VU0=rdram boot 読込・dlmalloc=RAM 制御 block）。残存検証（GS in-flight packet・VU0 マイクロ書き換え）は desync 検出＝rollback 実装依存（実装ゲート・未検証・推測せず）。FPU/VU 完了（0c807a2）・frame-delay 実装ゲート。GGPO 設計最終化は実装ゲート項目除き完了。

## 意図 / 背景

ユーザー指示（2026-12-08）: 優先順位変更 — GGPO 設計の最終化を優先し、jump-in 調査のランナー待ち時間に進行する。jump-in 調査は継続・run は直列化（local runner 同時 1 本）。計測を要しない部分（文書化・方針決定）は待ち時間に進め、計測を要する部分は run の空きに合わせて計画。設計正典: `docs/ai/reference/ggpo-rollback-design.md`。実装は禁止（G3 決定論通過＋ユーザーの明示指示待ち）。v1.1 per-vblank フックは不実施。

## 調査結果 / 変更内容

**設計書最終化（2026-12-08・9 箇所編集）**:
- **§12.1 要確定 3 最終化**: ① GS コマンド進行 = guest 可視コマンドインターフェース状態（FIFO position/status）＋DMA queue/VIF 保存・GS worker thread 内部進行 = presentation 非保存（GS thread RDRAM 非参照・§6.4・復元時は worker をインターフェース状態から再開）② guest dlmalloc host stub = host 側状態保存／復元しない・guest 可視 heap 状態（RAM 制御 block＋RAM 内容）保存／復元・save 後 host 割当はリーク（bounded・許容）③ VU0 マイクロプログラムメモリ = boot 読込定数・save point 一回保存・VU0 マクロ／レジスタ = per-frame cop2 コンテキスト。検証手段 = desync 検出＋実測（§10）。
- **§12.4 frame delay**: 初期値 1 確定（既存根拠維持）＋調整実測プロトコル追加（rollback 実装後に 0/1/2 ごとに rollback 幅・断裂可視性・反応性を計測して選択・実装前計測不可）。
- **§12.6 原作入力 gameplay 挙動**: 実測プロトコル最終化（計測項目 4 件・PCSX2 manual セッション要る旨・静的予備特定 = Sio2Man syscall handler のバッファ構造）・gameplay 値は実測待ちのまま（枠組み §7.1/§7.2 確定）。
- **§6.3 ＋ status 浮動小数丸め**: 実測プロトコル最終化（単独テスト harness・runner 競合なし・IEEE754 単精度参照命令セット比較＋コンパイラ FP フラグ確認・不一致時固定小数点化／FPU 再現）→ 計測待ち。
- **浮動小数丸め 静的チェック（2026-12-08・run 不要）**: runner build の CMakeLists に /fp・fast-math・/fp:contract・FMA 関連フラグなし（PS2Recomp 全 CMakeLists grep の hit は third_party pcsx2gs_ref の /fp:contract のみ）→ MSVC 既定 /fp:precise（fast-math なし・contraction なし）→ **compiler 由来の IEEE754 乖離は静的に除外**。残る論点: PS2 FPU/VU の丸め semantics vs IEEE754 単精度（参照計測要: PCSX2/実機または仕様）＋動的管理 harness（単独・runner 競合なし）。

**GGPO 実測（2026-12-08・ユーザー指示: FPU/VU 丸め + frame-delay 実測）— FPU/VU 完了（実測基盤既存・初期評価訂正）/ frame-delay は実装ゲート**:
- **訂正（2026-12-08）**: 初期評価「FPU/VU harness 未存在」は誤り。実測基盤は**既存** — `ps2xTest/src/ps2_float_semantics_tests.cpp` + 実 PS2 ハードウェア参照ベクトル `ps2_float_hw_vectors.inc`（ps2autotests・github.com/unknownbrackets/ps2autotests tests/cpu/ee_fpu・実機結果）。`PS2X_BUILD_TEST` 既定 ON で `ps2x_tests` が構築される。
- **FPU/VU 丸め一致 実測完了（2026-12-08）**: 単独 harness（runner 競合なし・MSVC 単一 TU・/arch:AVX2・fixed seed 0x28A1B4）で runtime PS2 float semantics（`FPU_*` → `ps2_fadd` 等・ps2_runtime_macros.h）を (1) 実機 hardware vectors、(2) IEEE754 単精度参照（random・N=100000）、(3) セマンティクス spot check against 実測。**結果**:
  - [1] hardware vectors: checked=173・exact=163・lastbit=10・skip=1・**FAIL=0** → runtime PS2 float semantics は**実 PS2 ハードウェアに一致**。lastbit 10 件は既知の ADD.S/MUL.S/DIV 最終マンティッサビット丸め差（hardware は round-to-nearest せず・除算 unit 固有規則・未再現）のみ。
  - [2] IEEE754 match（random seed）: add=99.58%・sub=99.42%・mul=82.65%・div=82.38%・sqrt=99.25%・rsqrt=88.79% → **通常値は IEEE754 一致・特殊値のみ乖離**（mul/div/rsqrt は饱和・div-zero・最終ビット差で乖離増）。
  - [3] spot: exponent 255 通常（2^128+0=2^128・Inf/NaN でない）・饱和（max+max=0x7FFFFFFF）・div-zero（1/+0=+max・Inf でない）・sqrt(2^128)=2^64・VU0 ベクトル add lane 正（saturate/flush/通常）。
  - **結論**: PS2 FPU/VU 丸めは host IEEE754 と**特殊値で乖離**（by design: PS2 format は Inf/NaN/denormal 無し・exponent 255 通常・2^129+ 饱和 ±0x7FFFFFFF・2^-126 未満 flush・div-zero → ±max）。だが runtime は **PS2 正セマンティクス（`ps2_fadd` 等）を実機検証済み（fail 0）で実装済み**・recompiled code は这些 helper を使用（`FPU_ADD_S` → `ps2_fadd`・`INFINITY` ではない・既存テストが翻訳確認）。→ **固定小数点化・FPU 再現（方式 C）不要**。既存実装が PS2 挙動を正しく再現。compiler フラグ（/fp:precise・fast-math 無・contraction 無）は静的確認済み（compiler 由来乖離除外）。**方式 C 検討不要・FPU 再現は既存実装で充足**。
  - harness: `docs/ai/tmp/ps2_float_rounding_harness.cpp`（gitignore・disposable probe・light・MSVC 単一 TU）。権威的実測は既存 `ps2xTest`（`ps2_float_semantics_tests.cpp`・heavy build 要）。local run（light・別 exe・数秒・.104 runner 非競合）。決定論的（fixed seed + fixed vectors）→ local/.114 同結果。
- **frame-delay**: 調整実測は rollback 実装必須（GGPO 実装禁止・G3 未達）。設計書 §12.4「実装前の計測は不可」。初期値 1 確定済み（維持）。→ **実装ゲート blocker**（ツール欠如ではなく実装依存・hard gate）。
- **処理**: FPU/VU 完了・記録・commit/push。frame-delay は実装ゲート blocker として報告。.104 の stall 窓検証 run（stallwin800_verify_1）には干渉しない（local light run・別 exe）。

**Phase 3 GGPO 設計最終化（2026-12-08・ユーザー継続指示・run 待ち時間進行）**:
- **§12.6 原作入力挙動 決定記録**: ユーザー決定（2026-12-08）= **PCSX2 実測不要**。原作入力挙動は忠実に再コンパイルされたコードから決まり、コントローラ実機テストで違和感なし。→ 論理入力枠組み（§7.1/§7.2・ControllerMap・固定長決定論的ビット列）で充足。design doc §12.6 + §11 更新済み（旧「PCSX2 実測要」枠組み・計測項目 4 件は不採用）。静的予備特定（Sio2Man syscall handler バッファ構造）は参考のみ。
- **save-scope 要確定3件 確認（§12.1 最終化済み・コード grounding 確認済み）**:
  - ① GS コマンド進行の simulation 帰属 = guest 可視コマンドインターフェース状態（FIFO position/status）保存・GS worker thread 内部進行 = presentation 非保存。grounding: `gs_frontend.cpp` の `GSTransferCommand`（trxpos/trxreg/direction/bitbltbuf）+ `gs_pcsx2_backend.cpp` の `read_fifo` = guest 可視コマンド状態。§6.4 GS thread RDRAM 非参照。**残存: save instant の in-flight partial packet（frame 境界 save で窓小）→ desync 検出で検証要（§10・rollback 実装依存・実装禁止のため未検証）**。
  - ② guest dlmalloc host stub 状態 = host 側状態保存／復元しない・guest 可視 heap 状態（RAM 制御 block 0x2C7ED8 等＋RAM 内容）保存／復元・save 後 host 割当はリーク（bounded・許容）。grounding: AGENTS.md guest allocator 制御 block（0x2C7ED8 等・RAM 内）+ malloc/sys_alloc スタブ化。**決定済み・残存ナシ**（リーク bounded 許容）。
  - ③ VU0 マイクロプログラムメモリ分離 = boot 読込定数・save point 一回保存・VU0 マクロ／レジスタ = per-frame cop2 コンテキスト。grounding: `PS2Runtime::executeVU0Microprogram(rdram, ...)` = マイクロプログラムは rdram（guest RAM）内・boot 読込。ps2_runtime.h の `vu0_vf[32]`/`vu0_q`/`vu0_p`/`vu0_i`/`vu0_cf[4]` = per-frame cop2 コンテキスト。**残存: game がマイクロメモリを書き換えるか実測／desync 検出で確認要（§10・rollback 実装依存）→ 判明した場合のみ per-frame 保存へ移す。現行決定（定数・一回保存）維持**。
- **実測で確定すべきもの（記録・報告・推測せず）**: ① GS in-flight partial packet（desync 検出要）＋ ③ VU0 マイクロメモリ書き換え（実測／desync 要）。いずれも **desync 検出＝rollback 実装依存（G3＋明示指示待ち・実装禁止のため未検証）**。実装後に §10 desync 検出で検証する。
- **GGPO 設計最終化 状態**: FPU/VU 完了（0c807a2）・frame-delay 実装ゲート（初期値1維持）・§12.6 入力決定記録済み・save-scope 3件 最終化＋grounding 確認済み。**実装ゲート残項目（frame-delay 調整実測・save-scope 残存検証・desync 検出）を除き設計最終化完了**。これらは G3＋明示指示（rollback 実装）後。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
