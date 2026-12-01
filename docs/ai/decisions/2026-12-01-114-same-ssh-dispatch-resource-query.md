# .114 リソース確認は同一 SSH 鍵の振り分け接続で直接実行する

**Date**: 2026-12-01
**Status**: 採用
**Supersedes**: `docs/ai/decisions/2026-12-01-114-general-ssh-resource-query.md`

## ユーザー指示
- `.114` への SSH は鍵・接続方法とも変更しない。
- 従来の中継用接続、すなわち `kilo_build_relay` 鍵と `fujim@192.168.2.114` を使う。
- サーバ側の受け口が振り分け方式に変わり、`start <slug> <profile>` / `status <slug>` / `stop <slug>` 以外のコマンドも同じ接続で直接実行できる。
- リソース確認はそのまま実行してよい。
- `tasklist` の `/FI` 引用符は SSH 経由で崩れる。メモリ確認は:

```text
ssh -i C:\Users\fujim\.ssh\kilo_build_relay -o BatchMode=yes fujim@192.168.2.114 "wmic OS get FreePhysicalMemory,TotalVisibleMemorySize /value"
```

## 実測確認 2026-12-01 19:53 JST
- `wmic OS get FreePhysicalMemory,TotalVisibleMemorySize /value`
  - `FreePhysicalMemory=25,035,684 KB`
  - `TotalVisibleMemorySize=33,468,832 KB`
- `wmic cpu get loadpercentage`
  - `LoadPercentage=27`
- `wmic pagefile get AllocatedBaseSize,CurrentUsage,PeakUsage`
  - `AllocatedBaseSize=16384`
  - `CurrentUsage=1420`
  - `PeakUsage=1552`
- `tasklist /FO CSV` は plain で成功。`/FI` による filter は引用符が壊れやすいので使わない。
  - remote process list から `cmake.exe`, `MSBuild.exe`, `link.exe` active を確認。

## 運用
- build relay 操作は従来どおり:
  - `start <slug> <profile>`
  - `status <slug>`
  - `stop <slug>`
- resource monitoring は同じ SSH 接続で直接:
  - `wmic OS get FreePhysicalMemory,TotalVisibleMemorySize /value`
  - `wmic cpu get loadpercentage`
  - `wmic pagefile get AllocatedBaseSize,CurrentUsage,PeakUsage`
  - 必要なら `tasklist /FO CSV > scratch/remote_tasklist.csv` してから local grep
- `wmic process where "Name='cl.exe' ..."` のような引用符を含む WQL は SSH 経由で壊れやすい。当面は plain `tasklist` + local grep を使う。
