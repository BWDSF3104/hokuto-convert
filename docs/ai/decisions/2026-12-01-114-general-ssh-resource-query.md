# .114 リソース確認は汎用 SSH 鍵エイリアスを使う

**Superseded by**: `docs/ai/decisions/2026-12-01-114-same-ssh-dispatch-resource-query.md`

**Date**: 2026-12-01
**Status**: 採用

## 指示
- `.114` へのリソース確認・任意コマンドは、ビルド中継鍵 `kilo_build_relay` を使わない。
- `.104` 側の `~/.ssh/config` に登録済みの汎用鍵エイリアスを使う。
- 使用例:
  - `ssh server114 "wmic OS get FreePhysicalMemory,TotalVisibleMemorySize /value"`
- `tasklist` の `/FI` 引用符は SSH 経由で崩れやすい。メモリ確認は `wmic OS get FreePhysicalMemory,TotalVisibleMemorySize /value` を使う。

## 鍵の役割
| 鍵 | 用途 | 制限 |
|---|---|---|
| `kilo_build_relay` | 従来どおり remote build relay 専用 | `start <slug> <profile>` / `status <slug>` / `stop <slug>` のみ |
| `server114` 汎用鍵 | リソース確認・監視・読み取り中心の任意確認 | `.114` の ssh 設定に従い直接実行可能。build 投入は relay 鍵経由を既定にする |

## 2026-12-01 実測
- `ssh server114 "wmic OS get FreePhysicalMemory,TotalVisibleMemorySize /value"`
  - `FreePhysicalMemory=24,641,428 KB`
  - `TotalVisibleMemorySize=33,468,832 KB`
- `ssh server114 "wmic cpu get loadpercentage"`
  - `LoadPercentage=18`
- `ssh server114 "wmic pagefile list /format:list"`
  - `AllocatedBaseSize=16384 MB`
  - `CurrentUsage=1118 MB`
  - `PeakUsage=1552 MB`
- `ssh server114 "wmic logicaldisk get DeviceID,Size,FreeSpace"`
  - `C:` free `1,712,222,564,352 bytes` / size `2,047,341,490,176 bytes`

## 運用
- remote job の投入・status・stop は引き続き relay 鍵 `kilo_build_relay` を使う。
- `.114` の resource monitoring は汎用鍵エイリアスで行う。
- general key でビルドを直接走らせるのではなく、remote job 投入は relay profiles / receiver の gate を尊重する。
