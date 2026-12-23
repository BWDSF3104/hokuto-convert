# gsVram／iopRam dirty 部分復元 設計具体化（2026-12-24・BLOCKED 維持・実装条件まで）

前提: `gsvram-iopram-dirty-design.md`（監査で BLOCKED）・`load-dirty-completeness-contract.md`。
GS dirty probe（`PS2X_GS_DIRTY_PROBE`・nested `a137e83`）の実測が出るまでは
寄与を主張しない。実測は `load-decomp-verify-114`（ON）で `[gs-dirty]` 行として取得する。

## 契約範囲（dirty 完全性契約への当てはめ）

- 差分基準: **anchor（直前の full save）からの変更ページ集合**。live との差分ではない。
  したがって load 時に live と memcmp で差分を取る方式は契約外（§6.179 の memcmp ≥ memcpy
  でも不採用）。書き込み時点の dirty bitmap が唯一の根拠になる。
- 書き込み経路網羅性監査: gsVram は GS フロントエンド（pcsx2gs 外部 DLL・ネイティブ GS）
  が生ポインタで直接書き込み、iopRam は IOP エミュレータが直接参照する。
  `PS2Memory` 層に集中点が無いため、**現行コードでは監査が成立しない**。
- anchor 寿命／所有権: full save の `gsVram`／`iopRam` ベクターは GameState に所有される。
  delta チェーン（`loadStateDelta`）の remainder は full save 由来のため、anchor が
  破棄されたら dirty bitmap は無効化し全量コピーへフォールバックする（契約どおり）。
  ただし bitmap の起点（anchor 取得時点のリセット）が GS/IOP 書き込み経路に紐づかないと
  寿命管理もできない。

## 実装条件（全て満たすまで実装しない）

1. **書き込み観測フック**: GS フロントエンドの VRAM 書き込みをページ単位で記録する
   フック（pcsx2gs 外部 DLL の変更は範囲外のため、現実解はネイティブ GS パスのみ。
   GPU backend が既定のため現行構成では条件を満たさない）。iopRam 側は IOP バス
   書き込みの集中フック（IOP エミュレータ内部の全書き込み経路の網羅監査）。
2. **bitmap のリセット規約**: full save 直後に bitmap をクリアし、load 時に
   dirty ページだけをコピーした後、bitmap を再リセットする（rdram 版
   `resetRdramDirtyTracking` と同型）。
3. **env ゲート**: `PS2X_GS_DIRTY_PAGES`（既定 OFF・cached bool）。ON のみ部分復元、
   OFF は現行全量 memcpy と bit 一致。
4. **dirty 率の実測閾値**: `[gs-dirty]` の differ 率が gsVram 20% 未満・iopRam 20% 未満
   （部分復元が memcpy の 80% 以上を削減する水準）でない限り実装しない。
   20% 以上なら全量 memcpy のままで十分速く、部分復元の複雑さを正当化できない。
   閾値は事前固定（実測後に動かさない）。

## 検証手順（実装した場合の固定順）

1. dev precheck（compile-only・対象 TU のみ）→ judge（manifest 照合）→ harness delta/full
   （必須ゲート: `pass=true`・`first_mismatch_frame=-1`・`load_failed=false`）。
2. `load-decomp-verify-114`（ON）で `[load-decomp]` の gsVram／iopRam avg と
   `[gs-dirty]` の differ 率を記録し、部分復元 ON/OFF の決定論（checksum mismatch=0／
   3,002 frames）を比較する。
3. 決定論不一致は即時 OFF 復帰。既定化は別途ユーザー判断。

## 現行結論

条件 1（フック）が現行構成では満たされないため **BLOCKED のまま**。
GS dirty probe の実測は寄与の有無を判定するための診断であり、復元高速化の
実装条件を満たすものではない。

## 条件 1（書き込み観測フック）満たせない理由の実物根拠

- `PS2Runtime::syncCoreSubsystems`（`ps2_runtime.cpp:1072`）が `m_gs.init(gsVram, ...)`
  で GS VRAM の生ポインタを GS フロントエンドへ渡す。描画書き込みはこの生ポインタ
  経由で GS フロントエンド側から行われ、`PS2Memory` の書き込み関数を通らない。
- GS backend は既定 `gpu`（`PS2X_GS_BACKEND`・`ps2_runtime.cpp:332`）で、
  `pcsx2gs::active()` 時に外部 DLL（`PS2X_PCSX2GS_DLL`）が VRAM を直接操作する。
  DLL は本リポジトリ外の成果物であり、書き込み観測フックを入れる変更は
  本プロジェクトの範囲外（CPU backend への切替は GPU 既定・CPU フォールバック禁止
  決定 `2026-12-11-gs-backend-gpu-default-no-cpu-fallback` に反する）。
- ネイティブ GS パス（`PS2Memory::tryProcessNativeGifImageUploadChain` 等・
  `ps2_memory.cpp:2649`）は `pcsx2gs::active()` 時に即 `return false` で
  GPU backend では実行されない。フックをネイティブパスに置いても GPU 既定では
  観測対象の書き込みは通らない。
- iopRam は `PS2Memory::iop_ram` を IOP エミュレータが直接参照する
  （`ps2_memory.h:366` `getIOPRAM()`・直接代入は初期化のみ）。
  IOP バス書き込みの集中点が無い。

## 満たすための最小変更案（設計のみ・実装しない）

対象経路の列挙（gsVram）:

1. pcsx2gs DLL 側の VRAM 書き込み出口に dirty bitmap への記録を挟む
   （外部成果物への変更・範囲外。満たすには DLL 側の協力を要する）。
2. ネイティブ GS パスのみ対象にする場合: `PS2Memory` の GIF 処理出口で
   VRAM 書き込み範囲を記録する（GPU backend では無効＝条件未達のまま）。
3. iopRam: IOP エミュレータのメモリ書き込みヘルパ（バス書き込みの唯一の入口）に
   ページ単位 dirty 記録を挟む（IOP 内部の全書き込みがそのヘルパを通ることを
   監査で確認してから）。

性能影響の見積もり方法: dirty bitmap への記録は書き込みごとに
「ページ index への 1 バイト書き込み」のみで、rdram 版 `ps2MarkRdramDirty` と
同型。見積もりは (a) 記録コストを `PS2X_GS_DIRTY_PROBE` の ON/OFF 比較で
実測し、(b) 部分復元時のページコピー時間を `[load-decomp]` の gsVram／iopRam
avg から dirty 率で按分して推定する（実測値が出るまで寄与を主張しない）。

検証方法: 上記「検証手順」の固定順（dev precheck → judge → harness 両モード →
ON/OFF verify・決定論 mismatch=0）。フック未挟みの経路が 1 本でも残れば
dirty リストは完全でないため、監査漏れがあれば実装自体を不採用とする。
