# ビルド実行経路の使い分け（heavy / normal）

作成: 2026-12-03（ユーザー指示）。種別: 実行経路の恒久基準。

## 指示（決定）

ビルドの実行経路は次の基準で使い分ける。この使い分けは重要な決定として `AGENTS.md` §「重要事項」に簡潔に直接記載する（reference への記録だけでは不可）。

### ヘビービルド（`background_build_heavy.ps1`・Strata を止めて回す）
- フルビルド／クリーンビルド
- ビルド時間そのものを計測するビルド（競合があると計測値が汚れるため）
- 巨大 TU を含む大量ステップのビルド
- 見込み時間が 10〜15 分を超えるビルドは原則こちら。Strata 稼働中に並列コンパイルを回すと空き RAM が大きく落ちてコミット圧が上がる実績があるため、重いビルドは機械を独占させる。

### 通常ビルド（`background_build.ps1`・Strata を生かしたまま）
- 増分ビルド（数ファイル〜runtime のみの変更、数分級のもの）
- ランナーの実行はすべてこちら（採取・ベースライン等の run）
- jump-in の単点サイクル（1 件追加 → 増分ビルド → 採取 run の繰り返し）はこちらで回す。ヘビーの停止・復帰を毎回挟まない。

### 判断に迷う場合
「計測目的か」「ビルド中に並行して進める解析・記録があるか」で判断する。前者ならヘビー、後者があるなら通常を優先する。

## 影響範囲
- 既存の長時間ビルド運用（`AGENTS.md` §実行コマンド・`docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`・`docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`）に対して、経路選択の基準を追加する。既存の「background で起動し待機しない」運用は維持。
- メイン側 Ninja 系統の full build（実測 30 分 55 秒）はヘビー経路。jump-in 単点サイクルの増分ビルドと全 run は通常経路。
- remote（`.114`）送信ビルドの送信手順はこの決定の対象外（`docs/ai/decisions/2026-12-01-heavy-remote-build-artifact-policy.md` が有効）。

## 関連
- 記載先: `AGENTS.md` §「重要事項」→ §「ビルド実行経路の使い分け（heavy / normal）」
- 既存の近隣決定: `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`・`docs/ai/decisions/2026-12-01-local-review-build-stop-threshold-relaxed.md`
