# ベース仕組み徹底 設計書（レビュー待ち・実装は未確定）

状態: **設計成果物としてコミットするが、入口・ゲート・台帳の形は
レビュー承認まで確定としない。** 作業ツリーには同形の実装ドラフトが
未コミットで存在する（`tools/run/*`・`tools/build/prelaunch_check.ps1`
の tmp 拒否追加など）。レビューで形が変わる場合は実装ドラフトを
差し替える。既存の動作（.104 控え中・新規ジョブ投入なし）は維持する。

原則: **減らすのは判別力のない重複だけ。判別力のある確認は
減らさない。** 負担は確認を減らすのでなく、確認を機械化して
速くすることで解く。条件が実装できない項目は軽減せず
フルゲートのままにする。

## 1. 投入入口（単一化）

- 入口: `tools/run/launch_job.ps1`（ローカル build/run のみ）。
  .114 remote は `background_build_remote.ps1` のまま。
  直接 `background_build.ps1 start` の呼び出しは廃止。
- 判定条件（preflight・全て fail-fast・C++ 事前コンパイルなし）:
  1. 内側脚本が実在し、`tools/` 配下・パース可・
     `docs/ai/tmp/` でないこと。
  2. Workdir・コマンド行の長さが 260 未満。
  3. `-RequiredFiles` が実在。
  4. `-EvidenceSlug` が `evidence/`・`scratch/evidence/` の
     双方に未使用。
  5. `-Kind build` なら cmake・vcvars64.bat（`-NeedNinja` なら
     ninja）存在。
  6. `-SourceDir`/`-BuildDir` 指定時は
     `tools/build/prelaunch_check.ps1` を実行し、パス長・
     必要ファイル・ビルド環境・ソース一覧・脚本パース・
     生成物と手書きコードの同一コミット由来を確認。
- 失敗時の止まり方: 終了コード 2・理由を表示・投入しない・
  拒否を `docs/ai/launch-attempts.jsonl` に 1 行追記
  （迂回・preflight 失敗の記録）。
- テスト（`tools/run/tests/test_launch_job.ps1`・DryRun のみ）:
  正常 PASS／存在しない脚本・tmp 脚本・tools 外脚本・
  必要ファイル欠落・使用済み slug・パース不良は FAIL／
  拒否が `launch-attempts.jsonl` に記録されること。
- 負担: DryRun 実測 0.94 秒・`prelaunch_check` 実測 2.19 秒
  （2026-12-24・canonical ツリー）。

## 2. 画面確認の機械ゲート

- 入口: `tools/run/visual_gate_check.ps1 -EvidenceDir <dir>`。
  evidence 内の `gate_result.json` だけを書き、キャプチャ・
  manifest・ログは改変しない。
- 判定条件（全て必須・1 つでも欠ければ終了コード 1）:
  1. `manifest.json`・`run_summary.json` が実在し読める。
  2. キャプチャ点（manifest の capture_frames）:
     メニュー（<=6000）・バトル中（>6501）・最終フレーム
     （末尾 >= target-100）・ロールバック前後ブラケット
     （[6501,6701] に 4 件以上）。
  3. 全キャプチャが実在し、manifest/run_summary の
     ハッシュ・サイズと一致し、黒画面でない
     （輝度平均 >= 8、かつ色数 <= 8 かつ平均 < 20 の場合は黒）。
     全フレームに輝度平均・分散・色数の統計を計算し、
     `gate_result.json` の `png_stats` に全件記録する。
  4. 両 seat の err ログに `[ggpo:rollback]` が 1 行以上。
  5. `run_summary` の結果が PASS。
- 失敗時の止まり方: 終了コード 1・失敗項目を列挙・
  `gate_result.json`（verdict=FAIL）を残す。
- テスト（`tools/run/tests/test_visual_gate_check.ps1`・
  合成フィクスチャ）: 正常 PASS／最終フレーム黒 FAIL／
  rollback ログ欠落 FAIL／ハッシュ改ざん FAIL／
  メニュー欠落 FAIL／`png_stats` が全 18 キャプチャを
  カバーすること。
- 実証: `ggpo_battle_visual_20261224_2`（対戦ルート）で
  最終フレーム純黒のみ 2 件 FAIL（他 58 チェック PASS）。
- 負担: 30 PNG（2 seat x 15 点）で実測 2.54 秒。
  画像の目視判別は代表フレーム（メニュー・バトル中・
  最終・rollback 前後）でよいが、全フレームの機械統計が
  前提条件。統計が掛かっていないフレームの代表判別は禁止。

## 3. 段階分けと昇格境界

- 診断 run は黒画面判定の軽い版でよい。フルゲート
  （既定化・性能主張・復旧判定）のみ §2 の全条件を要求する。
- 昇格境界は機械で止める: `tools/run/promotion_check.ps1`
  が `gate_result.json` の PASS と台帳エントリの
  manifest ハッシュ一致を確認しない限り終了コード 1 で
  止まり、`promotion_receipt.json` を発行しない。
  昇格手順はこの脚本を通すこと。境界を機械で止められない
  間は段階分けをしない。
- テスト（`tools/run/tests/test_promotion_check.ps1`）:
  gate 欠落／gate FAIL／台帳未登録は FAIL・receipt 未発行／
  gate PASS＋台帳一致は PASS・receipt 発行。

## 4. チェックポイント台帳とルート種別

- 入口: `tools/run/checkpoint_register.ps1 -EvidenceDir <dir>
  [-RouteKind battle|demo]`。台帳は
  `docs/ai/checkpoints/ledger.json`（追記のみ・slug／
  evidence dir 重複は拒否）。
- ルート種別は自己申告でなくメタデータで機械照合する:
  session established（両 seat）・`[ggpo:rollback]` 行・
  loop end `inBattle=1`・バトルキャプチャ（>6501）が
  揃えば `battle`、manifest `route=demo` かつ GGPO 証拠が
  無ければ `demo`。導出結果と申告が食い違えば拒否。
- 判定条件: battle は §2 ゲート PASS が必須。demo は
  ゲート不要だが復旧タグは出さない。登録内容は
  manifest／exe／gate ハッシュ・git コミット・
  キャプチャハッシュ・判定結果。
- 照合: `tools/run/checkpoint_verify.ps1` が manifest・
  gate・キャプチャ・生成物アーカイブのハッシュを再計算し、
  欠落・不一致で終了コード 1。
- テスト（`tools/run/tests/test_checkpoint_scripts.ps1`）:
  battle 登録 PASS／重複拒否／verify PASS／キャプチャ
  改ざんで verify FAIL／復元後に PASS／demo を battle
  登録拒否／battle を demo 登録拒否／demo タグ名が
  `demo-visual`／生成物アーカイブの改ざんで verify FAIL。
- 復旧タグ: `tools/run/checkpoint_tag.ps1`。
  battle は `checkpoint/recovery-battle-visual-YYYYMMDD`、
  demo は `checkpoint/demo-visual-YYYYMMDD`（注釈付き・
  メッセージに manifest ハッシュ・exe sha256・ルート種別・
  判定結果を明記・既存タグは上書き拒否・push は
  `-DryRun` 以外で実施）。タグの実作成・push は
  gate PASS の evidence が取れた後の判断事項。

## 5. 正常時点の生成物アーカイブ

- 置き場: `evidence/<slug>/archive/generated/`（gitignore
  対象）。タグとハッシュだけでは復元できないため、
  登録時に生成 parts（＋register_functions.cpp）実体を
  コピーして固定する。アーカイブ済みへの上書きは拒否。
  ライブツリーのハッシュが manifest と異なる場合は
  登録を止め、run 時ソースからのアーカイブを求める。
- 照合: `checkpoint_verify.ps1` がアーカイブ実体の
  ハッシュを manifest の `generated_parts` と突き合わせる。

## 6. 入口迂回の記録

- `launch_job.ps1` の preflight 拒否は全て
  `docs/ai/launch-attempts.jsonl` に追記される。
  記録されない投入（直接 `background_build.ps1 start` 等）は
  認めない。テストで記録されることを実証済み。
  既存の直接呼び出し箇所は runbook 等の正典を
  `launch_job` へ差し替え済み。

## 7. 使い捨て脚本のテスト免除条件

- 免除は次のセットの場合のみ: (a) 2 回目に使われた時点で
  `tools/` 配下＋テストへ昇格する、(b) 投入入口が
  tmp 脚本を拒否する（§1・`prelaunch_check.ps1`）。
  判別力のある確認（ゲート・検証）は免除しない。

## 8. 負担見積もり

- 事前検証: `launch_job` DryRun 0.94 秒・`prelaunch_check`
  2.19 秒（実測）。重い項目（コンパイル）は最初から入れない。
- ゲート: 30 PNG で 2.54 秒（実測）。
- 画像判別: 機械統計は全 30 点、目視は代表 4〜6 点
  （メニュー・バトル中・最終・rollback 前後）。
  目視を全点にすると 30 点／run の負担になるため、
  代表判別は §2 の全フレーム統計を前提条件とする。

## 9. レビュー後に確定させる事項

- ゲートの黒画面閾値（輝度平均 8・色数 8）の妥当性。
- 昇格境界の置き場（`promotion_check.ps1` の receipt を
  既定化記録の必須添付とする運用）。
- 生成物アーカイブの保持期間と容量上限
  （17 parts ≒ 100 MB／回）。
- 旧入口の残存箇所の最終棚卸し（docs の履歴記述は
  変更しない）。
