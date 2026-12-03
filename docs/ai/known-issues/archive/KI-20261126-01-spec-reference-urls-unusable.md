# 開発仕様書 v0.1 に記載された参照 URL が不完全で到達不能

**Date**: 2026-11-26
**Status**: Resolved (mitigated) — 参照は `docs/ai/reference/hokuto-data-sources.md` を正典とし、R007 調査は到達可能な一次情報へ置き換えて完了した。assemblergames 元スレッド再取得は backlog 側の残課題として保持し、KI としては解決扱い。
**症状**: 仕様書 §2C の Dreamcast 移植開発者スレッド URL が `assemblergames.org/viewtopic.php?t%3D.&source=gmail...` となっており `t=` の値が空で到達できない。§2A/§2B の GitHub URL も `google.com/url?q=` リダイレクト形式で、そのままでは参照が不安定。
**原因**: Gmail 経由のコピーでクエリパラメータが破損したためと推定（確定ではない）。
**影響**: R007 の指定資料が使えない。Atomiswave 版調査は到達可能な一次情報（kakuge.info・hokutosite・MAME ROM セット情報・Demul 関連）へ置き換えて実施した。本タイトルの Dreamcast 版は存在を確認できていない。
**修正方針**: 正典リンクは `docs/ai/reference/hokuto-data-sources.md` に正規 URL で集約する。仕様書本文の URL は修正せず、参照は reference 側を正典とする。assemblergames の元スレッドは再検索で再取得を試みる（backlog）。
