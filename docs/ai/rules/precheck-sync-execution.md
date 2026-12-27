# precheck 廃止・judge 直行ルール（恒常・2026-12-24 指示・最新）

## 決定（2026-12-24・ユーザー判断済み・最終指示）

precheck を廃止し、検証は judge へ直行する。dev ビルド自体が
2 分を超えることがあり安くない。コンパイルエラーは judge ビルドの
コンパイル段階で検出できる。precheck と judge で同じ TU を二重
コンパイルしており、エラーが無い回は precheck 時間がまるごと
上乗せになる。

- 今後の検証は precheck を挟まず judge へ直行する。
- 実行中の precheck がある場合は完了を待たず judge 投入へ進んでよい
  （競合する場合はその旨を記録すること）。
- judge 直行でコンパイルエラーが出た場合は、エラー箇所を修正して
  再投入する。再投入のたびに precheck へ戻らないこと。
- precheck 脚本自体は削除せず、必要なときに手動で使える形で残す
  （`ninja_main_dev_noltcg.ps1 -Mode build` 等）。
- ビルドは従来どおり `background_build.ps1 start`／
  `background_build_remote.ps1` 経由・完了は通知で受ける
  （同期実行の既定化はしない）。本ルールは 2026-12-24 の同期実行
  指示と連鎖方式の指示を supersede する。
