# IOP owned 2MB の正体と省略可否監査（2026-12-24・コード実査）

## owned の正体

- `m_owned`（`iop_memory.cpp:82`・`RamSize` = 2MB・`uint8_t` ベクタ）は
  RAM の内容のコピーではなく、**「そのバイトが一度でも書き込まれたか」の
  ビットマップ**（`markOwned` が範囲を 1 で埋める・`iop_memory.cpp:592`）。
- `m_ownedDirty` はキャプチャ後・復元後に書き込みがあった場合に立つ
  遷移フラグ（`f1TransitionFlagEnabled()` 既定 ON・`iop_memory.cpp:596`）。
- `m_ram` との重複: **データの重複ではない**。`m_ram` は実 RAM 内容、
  `m_owned` は書き込み履歴メタデータ。`ownsRamRange`（`iop_memory.cpp:582`）
  がこのビットマップを参照して範囲の所有判定を行う。

## 省略可否

- save 側 `captureState`（`iop_memory.cpp:136`）: `skipOwned && !m_ownedDirty`
  のとき `out.owned` を空にしてコピー自体を省略する（`PS2X_REMAINDER_DELTA`
  機構）。load 側 `restoreState`（`iop_memory.cpp:235`）は `skipOwned` のとき
  `m_owned` のコピーをスキップし、live のビットマップを継承する。
- したがって owned 2MB のコピーは既に「変更が無いときは省略」されており、
  削減余地は `m_ownedDirty` が立つ頻度（書き込みの遷移頻度）に限る。
- 完全削除は不可: `ownsRamRange` が所有判定に使うため、ビットマップ自体は
  必要。省略できるのは「コピーのタイミング」のみ。
- 寄与見積もり: owned コピーは 2MB ≒ 178µs（11.3 GB/s 外挿）。スキップ率が
  50% なら ~89µs の削減。実測は `iop-page-diff-probe-spec.md` の owned
  スキップ率計数で取得するまで主張しない。

## 検証方法（実装した場合）

- harness delta/full（必須ゲート）＋ 2-seat verify（checksum mismatch=0／
  3,002 frames）。`skipOwned` の誤判定は `ownsRamRange` の判定ずれとして
  決定論崩壊につながるため、決定論不一致は即時 OFF 復帰。
