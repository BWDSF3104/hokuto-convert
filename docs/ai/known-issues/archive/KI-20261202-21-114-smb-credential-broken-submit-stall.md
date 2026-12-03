# remote 共有 (.114) への SMB 資格情報が破損し送信が停止

作成日: 2026-12-02
状態: Resolved（2026-12-03 に SMB 共有到達と relay 送信継続成功を実測済み）

## 2026-12-03 復旧実測

- `Test-Path \\192.168.2.114\Build` = True
- `\\192.168.2.114\Build\relay\profiles.json` へ到達
- `fps_v3_minimal_test_1` の job dir / `run.log` へ SMB 経由で到達し、更新を確認

## 現象

- 送信 `fps_ninja_gate_1`（`background_build_remote.ps1 -SyncVendorFps`）が `Invoke-Sync` の robocopy で `error: ユーザー名またはパスワードが正しくありません。 : '\\192.168.2.114\Build'.` で ssh start 前に終了（submitter status=failed）
- `Test-Path \\192.168.2.114\Build` = False。`net use` の W:/X:/Y:（.114 の g$/c$/d$）は Disconnected
- `cmdkey /list` には `Domain:target=192.168.2.114` / `User: DESKTOP-4KSUC1J\fujim` の Domain Password エントリが存在するが、認証に使用されない（wincredman 破損と整合。git push でも同種の破損を確認済み）

## remote 側確認（SSH・read-only）

- .114 PC 名 = `DESKTOP-4KSUC1J`（保存資格情報のユーザー名と一致）
- `net user fujim`: Account active Yes / **Password last set 2023-02-09**（変更なし）/ Local Administrators
- 共有 `Build`（C:\Build）は存在

## 修復手順（要ユーザー）

- 現パスワードで再登録: `cmdkey /add:192.168.2.114 /user:DESKTOP-4KSUC1J\fujim /pass:<パスワード>`
- または `net use \\192.168.2.114\Build /user:DESKTOP-4KSUC1J\fujim <パスワード> /persistent:yes`
- 完了後 `Test-Path \\192.168.2.114\Build` = True を確認してから再送

## 教訓（送信到達の確認手順）

- 再送後は remote の `C:\Build\relay\dispatch.log` の start 記録・`C:\Build\jobs\<slug>\` フォルダ・`.status` の出現で到達を確認してから「送信済み」と記録する（job 未到達のままローカル submitter 起動だけを送信済みと記録しない）