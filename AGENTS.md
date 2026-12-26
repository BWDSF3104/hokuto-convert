# HokutoConvert

PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』（SLPM-66660 / 廉価版 SLPM-66941）の対戦部分を Windows ネイティブアプリとして再現し、ロールバックオンライン対戦まで実現するための調査・開発プロジェクト。

共通規約（言語・説明・実装開始ゲート・ターミナル安全・コマンド実行・正典ツール・Memory Bank・Git）は global 正典 `C:\Users\fujim\.config\kilo\AGENTS.md` を参照。このファイルにはプロジェクト固有の入口と恒久事項だけを書く。詳細は `docs/ai/rules/agents-detail.md`。

## 作業の入口

1. `docs/ai/current-task.tsv` を読む（アクティブタスクと `next_action`。更新は canonical `task_manager`、tsv を直接編集しない）。未解決一覧は `docs/ai/backlog.md`。状況依存の変化情報・run 単位の実測値はこのファイルへ書かない。
2. 対象別の入口:
   - semantic state 実装（native-first 主線）: `docs/ai/reference/semantic-implementation-design.md`＋`docs/ai/decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`
   - R004 dispatch candidate loop: `docs/ai/reference/r004-dispatch-candidate-loop.md`
   - jump-in 欠落系統: `docs/ai/reference/r004-jump-in-gap-loop.md`
   - FPS / perf 調査: `docs/ai/reference/ps2-performance-baseline.md`
   - PS2Recomp 環境の再構成: `docs/ai/reference/ps2recomp-scratch-environment.md`
   - Ghidra 解析: `docs/ai/reference/ghidra-ee-environment.md`
   - 素材・アセット形式の実測値: `docs/ai/reference/hokuto-data-sources.md`
   - 検証手順とゲート: `docs/TEST_STRATEGY.md`、`docs/RESEARCH_RESULTS.md`
   - ISO・BIOS 入力パス: `docs/ai/reference/external-input-paths.md`
   - Memory Bank 構成・索引: `docs/ai/memory-bank-guide.md`
   - 実行場所と並行作業: `docs/ai/rules/dot114-first-parallel-work.md`
3. 導線の検査: `python tools/analysis/agents_pointer_check.py`

## 現行ソースツリー

- 新GGPO版（現行作業ソース）: `vendor/new-ggpo/PS2Recomp`。third_party 非同梱、復元手順と運用規則は `docs/ai/reference/vendor-new-ggpo.md`。
- repo 正典スナップショット: `vendor/unified/PS2Recomp`（凍結・同期見送り、2026-12-18 ユーザー決定）。
- build/edit 作業ツリー: `scratch/vendor_unified/PS2Recomp`（生成物＋third_party 含む・nested repo・push 禁止）。同期方向は scratch → vendor/new-ggpo（マイルストーン時）。scratch を主ツリーへ昇格しない。
- 旧ツリー（`vendor/crash`・`vendor/fps`・`scratch/vendor`・`scratch/vendor_fps`）は削除済み。履歴文書中の言及は当時の記録。

## 置き場の原則

- 状態の記録: tasks / backlog / known-issues。完了したバックログ項目はその時点で `docs/ai/backlog.md` から削除し、未完了だけを残す。
- 正典: `docs/ai/reference` / `docs/ai/rules` / `docs/ai/decisions` / `docs/*.md` / `tools`。恒久事実・判断・手順はそこへ書く。
- ドキュメント整合更新（stale 訂正・入口間整合）は発見時点で最新へ更新する。判断そのものの変更（方針・既定化・優先順位）はユーザー判断。詳細: `docs/ai/rules/canonical-pointer-rule.md`。
- 脚本管理: 使い捨ては `docs/ai/tmp/`、長期利用は `tools/` 配下の正規置き場＋自動テスト。ジョブ投入前機械検証で fail-fast。画面確認はメニュー・バトル中・最終フレーム＋ロールバック前後を既定とし、checksum 一致だけで正常としない。

## 実行環境

- .104（192.168.2.104・DESKTOP-2FQON5Q）＝本端末。workspace と実コントローラは本端末上。SSH／リモートアクセスは発生しない。
- .114（192.168.2.114）＝ヘッドレス relay／build 検証用、同時に録画機。**録画プロセス（EpgDataCap_Bon・Amatsukaze・x264*・x265*）には絶対に触らない**。使用は投入前ホストゲート PASS 時のみ（詳細: `docs/ai/reference/dot114-relay-build-usage.md`）。
- .114 でよいもの（非性能の検証・決定論ゲート・再現性 run・判定ビルド）は .114 へ回して並行実施する。性能 A/B・perf 判定は .104 のみ。詳細: `docs/ai/decisions/2026-12-16-dot114-parallel-usage-policy.md`。
- live オンライン .104↔.114 は .104＝ローカル側（GUI・実コントローラ）／.114＝リモート側（headless・relay）の P2P 構成。

## 禁止事項と変更の条件

- 症状回避だけの修正、初期化順序の変更、heap 容量の根拠なき増量、allocator・runtime の大規模改修、**ELF・IRX 自体の変更**は禁止。
- ゲストコード／runtime ソースの変更は native-first 承認範囲内では許容（2026-12-17 承認）。各実装は env ゲート・決定論ゲート・ソース管理条件を通す。**既定化は都度ユーザー判断**。条件の正典: `docs/ai/decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`。
- CPU GS フォールバック禁止。GS はデフォルト GPU（pcsx2gs）、CPU GS は明示指定時のみ。GPU 初期化失敗時はエラー終了。詳細: `docs/ai/decisions/2026-12-11-gs-backend-gpu-default-no-cpu-fallback.md`。
- 候補リストの並び順は推奨を意味しない。「推奨」は記録に明示されたものだけ。判断待ちの候補は自己判断で実装しない。
- 必須住所表と G1 定数: `docs/ai/reference/mandatory-addresses.md` と `docs/ai/rules/agents-detail.md`。

## 自律運用

- 指示待ちで止まらない。ジョブ完了後は記録・判定・次の投入まで自分で進める。投入順序表は自律消化する。
- 待ち時間の並行作業は待ち時間に見合う量を投入と同時に割り振る。計測 run 中は CPU 競合を避け、計測に触れない作業に限る。
- 診断 run・調査・実測は確認なしに自律的に進める。止まるのは真の判断点のみ（mainline 統合・設計確定・アーキテクチャ／範囲／性能予算変更・モジュール規模の新規実装・稼働中ツール再起動・ツール新規インストール）。判断点はその項目だけ止め、他項目は並行して進める。
- 長時間コマンドは同期待ちせず切り離し起動＋完了通知。ビルドの完了を同期で待たない（blocking wait と `.status` ポーリング禁止）。
- 報告は結果・根拠・次手・並行作業・commit hash まで含めて 1 回で完結させる。

## ビルド実行経路

- ビルドはすべて `background_build.ps1 start` 経由（増分・短時間を問わず）。ビルドコマンドを bash フォアグラウンドで直呼びしない。
- precheck 廃止・judge 直行（2026-12-24 ユーザー指示）。スクリプト変更時は構文確認を通してから実行する。詳細: `docs/ai/rules/precheck-sync-execution.md`。
- ヘビービルドは `background_build_heavy.ps1 start` 経由でのみ回す。**agent が自分で Strata を止めることは禁止**（自分のモデルサーバーを止めると生成も復帰もできない）。対象はフル／クリーンビルド、ビルド時間計測、巨大 TU を含む大量ステップ、見込み 10〜15 分超。ランナーのパフォーマンス診断目的で Strata を止めない。
- 通常ビルド（Strata を生かしたまま）: 増分ビルド、ランナー実行、jump-in 単点サイクル。増分ビルドは ninja ツリー（`tools/analysis/r004/ninja_main_dev_noltcg.ps1`）。
- 正典コマンド集: `docs/ai/rules/agents-detail.md`。

## フェーズと実装ゲート

- Phase 00〜05 は調査フェーズ。Phase 06 以降の本実装はユーザーの明示的な実装開始指示があるまで開始しない。
- semantic state は既定で新形式（`PS2X_SEMANTIC_STATE=0` で旧形式）。旧形式保持点タグ `checkpoint/old-format-ggpo-20261218`（指し先変更禁止）。
- ゲート定義の正典: `docs/PROJECT_SPEC.md` §11・§14・§16、`docs/TEST_STRATEGY.md`、`docs/RESEARCH_RESULTS.md` §9・§10・§11。ビルド成功だけで完了扱いしない。

## 入力データと著作権境界

- 原作 ISO・PS2 BIOS・抽出素材はリポジトリに含めない。除外するのはゲームデータとビルド生成物だけ。
- `runner_sources/` の再コンパイル済み C++17 と手編集ソースは必須ソースであり、commit・push 対象に絶対に含む（2026-12-14 ユーザー確定）。
- 新規ソースファイル追加時は `.gitignore` で黙って未追跡になっていないか `git status --short` / `git check-ignore -v <path>` で確認する。
- 公開・配布前に著作権・商標・素材の利用許諾を確認する（`docs/PROJECT_SPEC.md` §17）。

## 画像確認

- キャプチャ画像の確認にサブエージェントを使わない（2026-12-26 ユーザー決定。添付サイズ上限で画像判定が失敗したため）。メインセッションで直接読むこと。
- 余計な棚卸し作業をしない。意味のない指示に従って全域ファイル捜索や過去証拠探しをしない。証拠は分けて管理されていない限り存在しない前提で進める（2026-12-26 ユーザー決定）。

## 間違えがちなこと（直接書く）

- dev exe（ninja dev ツリー）で性能比較をしない。速度判定・GGPO 確認・本番形式 run の既定 exe は Release LTCG 版。詳細と exe パス: `docs/ai/rules/agents-detail.md`。
- FPS 調査を local runner で回さない。必ず .114 remote job（例外は新規性能調査のみ .104 local、ユーザー決定済み）。
- local `ps2EntryRunner.exe` は同時に 1 本だけ。実行中 runner / build を理由なく停止しない。
- 完了判定は status だけでしない。log 末尾と成果物の更新日時・サイズを併せて見る。
- DETERMINISTIC は candidate が実際に呼ばれた保証ではない。registration / execution / stability を分けて評価する。
- dispatch 改善は candidate evidence overlay 限定。静的 / Ghidra 候補の一括 apply は禁止。jump-in テーブル追加は 1 件ずつ（例外は return stub 型のみ）。
- GS raster 律速を、GS 実処理・DMA/GIF/VIF・frame buffer 診断の無効化で稼がない。
- snapshot 出力先だけへ恒久物を置かない。編集元は `scratch/vendor_unified`、正典は main snapshot。
- ntfy の強い通知は既定で送らない。明示的に有効化した場合だけ送る。監視用 job 通知（job started / finished）は常時送り、止めない。
- wakeup は想定最大＋余裕の保険を 1 本だけ持つ。同期待ち・スリープ待ちをしない。
- 候補の並び順を推奨と読まない。判断待ちの候補を自己判断で実装しない。
- Ghidra の出力は推定。syscall 名・関数境界・decompiler の変数名を単独で正解としない。
