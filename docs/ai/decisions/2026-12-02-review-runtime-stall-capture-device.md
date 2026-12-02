# review 系統 ps2xRuntime への run 採取装置実装（ユーザー決定 2026-12-02）

作成日: 2026-12-02
状態: 実施中（手法実証と 0x27e7f8 待機の正体特定までが目的。review 系統の壁を続けて追う作業ではない）

## 決定の要旨（ユーザー指示）

review 系統が使う ps2xRuntime へ「run を採取装置化する」仕組みを実装し、現在の止点 `0x27e7f8` の正体特定まで行う。前提として loopfix により `0x2900c0` 自己ループは解消し呼び出しは正常に返る。現状は 0x27e7f8 で待機、スレッド4本生存・定期的に 0x2900c0 を経由、dma/gif=1 のまま描画開始なし。

実施項目:
1. 現状計測: `PS2X_PERF_LOG` でブートから 0x27e7f8 待機までの壁時計時間と guest vblanks/s を記録（高速フォワード見積りの材料）。
2. 停滞検出とダンプ: tick 観測に停滞検出を追加。主信号は pc 固定ではなく進捗カウンタ（vblank・DMA・GIF・GS 書き込み数）の停止。停滞判定で RDRAM 全体・EE CPU コンテキスト・スケジューラ snapshot・GS レジスタとカウンタ・IOP 側状態（既存構造から届く範囲）・直近 tick 履歴（リングバッファ）をファイルへダンプし、requestStop で正常終了。有効化と閾値は環境変数（main.cpp の既存パターンに倣う）。IOP 側で届かなかった範囲は報告に明記。
3. 採取 2 回 + ダンプ間 state diff で再現性（レース性）確認。採取実測時間と実行環境だけの変更による増分ビルド実測時間を記録。
4. ダンプと生成ソース静的解析で 0x27e7f8 待機の正体を特定（読んでいるアドレス・期待値・書き手候補・IOP 応答状況）。必要なら追加採取を報告に含める。
5. 高速フォワード: 環境変数で目標 vblank 指定、観測出力と描画・提示を最小化して実行。到達時点の状態が通常 run と一致することと実測時間短縮を記録（効果は実測値のみで述べる）。

制約:
- 変更は review 系統が使う実行環境のコピー側（`scratch/vendor_review/PS2Recomp/ps2xRuntime`）。変更箇所を報告に明記し、main 系統移植時の差分が分かる形にする。
- 正体特定先にある修正は最小変更単位に閉じ込めて別途報告。
- ビルドは review の Ninja 系統。

## 実装方針（この決定に基づく実施設計）

- 変更ファイル: `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`（ホストループ + `UploadFrame`）。ヘッダ変更なし。
- 環境変数: `PS2X_R013_STALL_DUMP=1`（有効化）、`PS2X_R013_STALL_SAMPLES`（無進捗サンプル数・既定 20）、`PS2X_R013_STALL_SAMPLE_TICKS`（サンプル間隔ループ反復・既定 120）、`PS2X_R013_TARGET_VBLANK=<n>`（高速フォワード・設定時観測ログ最小化）、`PS2X_R013_MINIMAL_PRESENT=1`（提示コピー/転送スキップ）、`PS2X_R013_DUMP_DIR`（既定 `scratch/r013_stall_dump`）。
- 停滞の定義: DMA 開始数・GIF 転送数・GS 書き込み数・VIF 書き込み数が連続 N サンプル変化しない。vblank は各サンプルで ring に記録（固定/進行の判定材料。停止の主信号にはしない — guest が vsync を回し続ける待機ループを拾うため）。
- ダンプ: meta.txt / ee_context.txt / scheduler.txt（threads・semaphores・eventFlags・cycle）/ gs_registers.txt（20 フィールド+csr+vsync_tick）/ rdram.bin（32 MB）/ gp_watch.txt（恒久住所表: allocator 0x3088D0..・record pool 0x2FC4C0・dlmalloc top [0x2C81E0]・sbrk [0x2C4B0C]・request gp スロット・0x39249C・0x398E70 群）/ iop_state.txt（`IopSubsystem::debugSnapshot()` の cycles・modules・threads・rpc_servers・services+metrics・diagnostics）/ iop_ram.bin（readMemory 64 KB chunk で 2 MB 走査・到達範囲明記）/ tick_ring.txt（直近 64 サンプル）。ダンプ後 requestStop()。
- 高速フォワード: TARGET_VBLANK 到達で同形式の state ダンプ + requestStop。`[run:tick]` 出力と提示（copy/upload）をスキップ。state 一致検証は `PS2X_STATE_HASH` の run 間比較で行う。

## 実測（追記）

- 手順1 計測: `review_combined_grouped_ninja_run4_perf`（PS2X_PERF_LOG=1）→ 完了後転記。
- 増分ビルド: `review_combined_grouped_ninja_build_6`（実行環境のみ変更）→ 完了後転記。
