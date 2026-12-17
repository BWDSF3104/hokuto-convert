# 2026-12-18: 測定 route = state restore 経路（local play）＋集約 y-watch 明示 print 修正＋正式シングル経路後回し

## 決定（ユーザー判断 2026-12-18・深夜監視中）

1. **測定 route**: 集約 y-watch 測定などの測定系は**実証済みのステート復元経路（共通 snapshot・state-load 4400）**を使って進める。START 連打タイミングの問題で測定を止めない。local play（単一プロセス・GGPO session/peer sync なし）とステート復元の組み合わせは**修正により動作確認済**（v5 run: enum=1@4623→enum=2@5501・対戦到達独立証拠）。
2. **local play の位置づけ**: 検証用として使いやすいこと＋**気まぐれに1人遊びできる程度**が目的。**完成度を上げる作業に時間を使わない**。snapshot なしの START 短間隔連打による正式シングル対戦経路（v4 dense tap）は**後回し**（測定の前提条件にしない）。
3. **優先順位（維持）**: ① state restore 経路での集約 y-watch 測定 → ② semantic state 不足分 → ③ online 回帰確認 → ④ 余力で性能側。
4. **深夜監視中の判断ルール**: 測定 route 選択・取得条件調整・再 run 要否などは**自律的に決めて進める**。判定不能項目は不足証拠を具体化し、次の取得方法を自分で選んで試す。判断待ちでよいのは**方針・既定化・優先順位の変更など本当に重要な判断だけ**で、その場合も自己決定せず並行検証・解析・記録へ回して主線を止めない。
5. **対戦到達判定**: inBattle フラグ単独では判定しない。**HUD capture＋health/camera/x 変動などの独立証拠**を必須とする（対戦デモ（attract）と実対戦到達を区別）。

## 付随する技術決定（実装を伴う）

- **集約 y-watch の出力方式**: runner 全 exit 経路が `std::_Exit` で静的デストラクタが実行されず `~TraceGprAgg` が発火しない欠陥があった（14r 実装時の「exit destructor 一括出力」設計は runner 経路では到達不能だった）。local play cleanup に `PS2X_TRACE_GPR_AGG` ゲート付き明示 `g_ps2TraceGprAgg.print()` を追加（OFF 時追加行なし・決定論影響なし＝観測のみ）。
- **build 落とし穴（恒久）**: header 追加シンボルを unity TU 側（main.cpp 等）で参照する場合、`cmake_pch.cxx` の touch（または pch 削除）が必須（PCH stale で unity TU に旧 header が提供される。unity_0_cxx.cxx の touch とは別に必要）。
- **local play 入力パーサ修正（恒久）**: `lpParse` の `ev.mask` 未初期化（意図外 mask で guest が入力を一切受けない）と `lpRdram` の loadState 前キャッシュ（restore 後 stale pointer）を修正。single/online 分離は維持。

## 根拠・参照

- task `2026-12-17-semantic-state-extraction-probe.md` 14s 節（根本原因・v5 独立証拠・欠陥実証）
- reference `semantic-state-mapping.md` 補足 14s（dip hump 再現・docs 整合チェック記録）
- vendor commit `7138549`（保全・修正前）→ 修正コミットは verification 完了後