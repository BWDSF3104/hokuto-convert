# ベース仕組み徹底 設計書 v6（確定版・4 合格条件）

本書は v4（`7e35bbb4`）・v5（`201b8bd8`）・v6 初版
（`cb1c1eb7`）を supersede し、合格条件を 4 つに
絞り直した確定版である。**再レビューはこの 4 条件の
閉鎖だけを判定対象とする。** 未解決項目は should に
落とし、実装開始・承認の条件にしない。

対戦画面復旧の直接調査は最優先のまま止めない。
既定化・性能主張の更新は対戦ルート表示正常確認
（デモ画面は不可）まで禁止のまま。`.104`/`.114` の
ジョブ・調査・記録は通常どおり継続する。

## 合格条件（4 つだけ）

### 条件 1: 純黒・暗転の機械判定が全体 FAIL に直結する

- 全キャプチャ点（メニュー・バトル中・最終フレーム
  を含む定常点すべて）に硬拒否を適用する:
  輝度平均 < 10・黒画素率 >= 0.85・色数 <= 16 の
  いずれかで FAIL（`visual_gate_check.ps1`）。
  暗転許容は設けない（定常点は無条件 FAIL）。
- ゲート FAIL はジョブ全体 FAIL に直結する:
  `ggpo_battle_visual_run.ps1` は run 後にゲートを
  実行し、FAIL なら `run_summary.result=FAIL`・
  `gate_verdict=FAIL` を記録して exit 1 を返す
  （`.status` は exit コードで FAIL になる）。
  seat 判定 PASS 単独では全体 PASS にならない。
- promotion は `gate_result.json` の verdict=PASS
  を必須とする（`promotion_check.ps1`）。
- 実証済み: `_3` 証拠の ReGate で exit 非ゼロ・
  `result=FAIL`・`gate_verdict=FAIL`。正常ダーク
  （フェード中盤相当・平均 ~14）フィクスチャは
  誤 FAIL しない。

### 条件 2: 対戦ルートの定常点キャプチャが両 seat・同一 run で揃う

- 定常点は seat 別に menu・battle_entry・
  rollback_before・rollback_after・final の 5 点。
- 両 seat とも、session established フレーム E
  （seat 別）より後・loop end フレーム L（seat 別）
  より前のキャプチャが 1 点以上存在し、run ID が
  同一であること。片 seat のみ・同一 run でない・
  E／L の外側だけでは route=battle を認めない
  （`visual_gate_check.ps1` の capture-points 判定
  ＋ `run_summary` の seat 別 captures 照合）。
- battle の肯定証拠: session established（両 seat・
  同一 run ID）・`[ggpo:rollback]` 1 行以上（両 seat）
  ・loop end `inBattle=1`（両 seat）・
  GGPO イベント `code=1003`（RUNNING・両 seat）。
  順序は seat ごとに `E < L`。demo 証拠との併存は
  拒否する。`inBattle` は画面正常の代替にしない。

### 条件 3: 目視確認が昇格条件になる

- 目視対象は seat 別に menu・battle_entry・
  rollback_before・rollback_after・final の 5 点
  （計 10 点）に加え、**各 seat の黒画素率最大の
  画像（危険画像）を必ず含める**。上限は設けない
  （危険画像が固定 5 点外なら対象は増える）。
  負担軽減で削らない。
- 選定規則は決定的に固定する: rollback は depth
  最大のイベント（同 depth は最も早い F）。
  黒画素率最大点の同率（小数第 4 位まで同一）は
  最も早いフレーム番号。選定結果は
  `visual_record.json` に記録し、ゲートが再計算
  した選定と一致しなければ FAIL。
- 目視記録は `visual_record.json` に固定する。
  必須フィールド: point_id・画像 SHA256・run ID・
  確認者・判定（PASS／FAIL）・確認日時（UTC）。
- `promotion_check` は全対象点について PASS で、
  画像ハッシュが実体と一致し、run ID が binding
  と一致することを必須とする。未確認・FAIL・
  ハッシュ不一致のいずれかがある場合は receipt
  を発行しない。

### 条件 4: 証拠が同一 run に紐づき、古い証拠を流用できない

- run ID は `<slug>-<24 桁 hex>`（96 bit・CSPRNG
  生成）で、manifest・両 seat ログ・`run_summary`・
  `gate_result`・台帳エントリに同一値を埋め込む。
  台帳エントリには `run_id` と `binding_hash` の
  **両方**を記録する。昇格時は remote に固定された
  台帳エントリの `run_id`・`binding_hash` と、
  昇格対象の `run_binding.json` の `run_id`・
  `binding_hash` を照合し、両方が一致することを
  必須とする（再導出のみでは古い証拠の流用を
  止められない）。
- `promotion_check` は今回の投入で確定した期待
  run ID を取得し、昇格対象の run ID・
  `run_binding.json` の `binding_hash`・台帳エントリ
  の `run_id`／`binding_hash` が **すべて一致**
  することを必須とする。いずれか不一致の場合は
  receipt を発行しない。
- `run_binding.json` は manifest・両 seat ログ・
  全キャプチャ・exe・`run_summary`・`gate_result`・
  アーカイブ実体の SHA256 と run ID を列挙し、
  検査時はファイル実体から再導出して比較する
  （`binding_hash` は自身を除く正規化 JSON の
  SHA256）。証拠と binding の同時置換は再導出
  では検知できないため、未 push の台帳エントリは
  暫定扱いとし、昇格条件を満たさない。信頼起点は
  GitHub remote に push 済みの
  `docs/ai/checkpoints/ledger-head.json`（台帳
  チェーンの先頭ハッシュ）とし、`checkpoint_verify`
  が remote との一致を必須とする。
- 入力一意性は clean worktree
  （`git status --porcelain` が空）を必須とする。
  ビルドが gitignore 対象のファイルを入力として
  読む場合は投入を拒否する（例外は receipt に
  パス単位で列挙し SHA256 を結合する）。

## 未解決項目（should・実装開始・承認の条件にしない）

設計書に未解決として残してよい。実装中対応に回す。

- GitHub remote の保護設定・`.114` の ACL 不変性
  （同一ユーザー構成では設計で閉じられない。
  保証範囲を正直に書くことで足りる）。
- JSON 正規化のバイト列一意化・サンプリング
  座標の厳密定義（v5 §4.3・v6 初版 §4.3 の記述
  は参考情報として残す）。
- archive の拒否テスト（中断・ハッシュ不一致・
  rename 失敗・manifest 書き込み失敗・staging
  残骸・既存衝突）・TOCTOU の configure 後検証
  （build 直前再ハッシュ）・rollback ±40 の
  実測合格条件定義（未達時は段階 2 先行）。
- キャプチャ欠落の期待スケジュール照合・
  120 フレーム期限境界の厳密検査（定常点の
  純黒 FAIL で足りる範囲は条件 1 で担保）。

## 継承する仕組み（4 条件の実装に必要な既存設計）

v4 の §1（全投入経路の制御とスタンプ）・§2 の
同期対象 manifest 完全列挙と双方向照合・§8
（投入記録の監査: attempt_id・ハッシュチェーン）・
§11（アーカイブの原子性・生成 parts＋register のみ）・
§12（使い捨て脚本のハッシュ識別）・§14（負担の
end-to-end 実測範囲）・§15（機械判定の限界:
画像統計は必要条件であり十分条件ではない・
意味的欠落は目視で担保）は変更なしで継承する。
暗転許容（v4 §10・v5 §5）は本確定版では
**設けない**（条件 1 の硬拒否のみ）。

## 拒否テスト（4 条件の受け入れ条件）

- 純黒・暗転の定常点キャプチャ（条件 1）。
- 対戦キャプチャが片 seat のみ／同一 run でない／
  E・L の外側のみ（条件 2）。
- 目視未確認・FAIL・画像ハッシュ差し替え・
  危険画像の欠落（条件 3）。
- run ID 不一致・古い証拠の再利用・binding
  再導出不一致・台帳エントリの `run_id`／
  `binding_hash` 不一致・期待 run ID との不一致
  （条件 4）。
- 直接投入（スタンプなし）・build kind の
  prelaunch 省略試行・diagnostic PASS の昇格試行・
  demo 証拠の battle 登録（継承仕組み）。
