# precheck の同期実行ルール（恒常・2026-12-24 指示）

## 背景

precheck（dev 構成の高速コンパイル確認等）を長時間ジョブと同じ
`background_build.ps1 start` ＋完了通知で回していたため、結果を見て
修正・再実行まで済ませた後に通知が届き、「処理済み」と答えるだけの
無駄なターンが発生した（2026-12-24 実例: STUN クライアントの
precheck 2 回連続）。

## 判定基準（同期実行かバックグラウンドか）

| 確認の種類 | 実行方式 |
|---|---|
| precheck 級の短い確認（dev 増分コンパイル・syntax check・`py_compile`・PowerShell パース等）で、**見込み 2 分以内** | **同期実行**（bash ツールで直接・`timeout` 120000ms）。バックグラウンド投入せず、完了通知も発生させない |
| 見込み 2 分超の確認（初回／クリーンの dev ビルド・full link・heavy ビルド等） | 従来どおり `background_build.ps1 start` ＋完了通知 |

見込みの判定は、直近の同種ジョブの実測 elapsed（`.status`／ログ末尾）
と、再コンパイル対象 TU 数（1–3 TU 程度なら数十秒）で行う。
見込みが不明な場合は同期実行で試し、タイムアウトしたら ninja の
インクリメンタル状態を残したまま `background_build.ps1 start` へ
切り替える（ninja は再実行で続きから再開できる）。

## 適用範囲と注意

- `ninja_main_dev_noltcg.ps1 -Mode build` はスクリプト自体が同期実行
  （`cmake --build` を直接呼ぶ）である。切り離しは呼び出し側の
  `background_build.ps1 start` 包みのみが原因。precheck では包まず
  直接呼ぶ。
- 長時間ジョブ側の自動切り離し・通知の仕組み（`background_build.ps1`
  start／`background_build_remote.ps1`／bg-build-notify）は本ルールでは
  変更しない。precheck 専用の同期実行経路は追加スクリプト不要
  （bash ツール直接実行）。
- 同期実行の precheck が失敗した場合は、通知を待たずその場で修正し
  再実行して PASS を確認してから本ビルドへ進む。
- 報告には実施有無・結果・本ビルドとの所要時間の対比を含める
  （global AGENTS.md「ビルド監視と並行作業」の高速事前チェック条と併用）。
