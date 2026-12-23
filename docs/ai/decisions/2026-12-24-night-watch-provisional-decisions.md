# 深夜監視モード 暫定判断（2026-12-24・朝の報告へ回す）

ユーザー指示（2026-12-23 深夜）: 判断待ちで止めず、推奨に基づく暫定判断で進め、
判断事項は記録し朝の報告に回す。以下は暫定判断であり、最終決定ではない。

## 暫定判断 1: baseskip harness は .104 では実施せず .114 ゲート待ち

- 根拠: `rb-harness-baseskip-*-114` は runOnly で `run_rb_harness_114.ps1` が
  `C:\Build\HokutoConvert` と .114 judge exe をハードコードする。.104 の dev
  (ninja・LTCG OFF) exe では burst 数値が judge exe と比較不能。
- 暫定判断: .114 の precheck PASS まで待機（wakeup 再試行）。録画プロセスには触らない。
- 代替案（未採用）: .104 で Release LTCG exe を別途ビルドして harness を回す
  （heavy・時間がかかり、judge exe との素性管理が複雑化するため見送り）。

## 暫定判断 2: クラッシュ犯人は reporter 集計側（916a942／3c67a8f）

- 根拠: stage 3 点 `a1f9ceb` の空集合生成が exit:0・生成物 SHA256
  `F2C65921…` バイト同一で完了（2026-12-24 01:54 JST）。現行 HEAD `3c67a8f`
  は 4/4 回 exit:-1073741819。`330b308`／`80bc3f0` は ps2xRuntime のみで
  生成器バイナリに含まれないため、生成器のクラッシュ原因は reporter 集計変更に絞られる。
- 暫定判断: `docs/ai/tmp/reporter_valuecopy_defensive_fix.patch`（集計グループが
  `m_events` の `const Event*` を保持する lifetime バグの値コピー化）を適用し、
  4 回連続 exit:0＋バイト同一で検証してから nested コミットする。
- 検証が失敗した場合はパッチを revert し、916a942 と 3c67a8f を個別に切り分ける。

## 暫定判断 3: load 分解 probe は .114 judge でコンパイル確認

- 根拠: .104 禁止期間中に実装した nested `80bc3f0` は diff 精査のみでコンパイル未確認。
- 暫定判断: baseskip harness 完了後に `load_decomp_judge_114`（vendor `80bc3f0`）を
  投入し、manifest 照合を経て `load-decomp-verify-114`（ON）＋OFF 対照で検証する。

## 未決（朝の報告で判断待ち）

- `PS2X_LOAD_BASE_SKIP`／`PS2X_LOAD_DECOMP` の既定化（現状いずれも既定 OFF）。
- gsVram／iopRam dirty 部分復元は監査で BLOCKED（`gsvram-iopram-dirty-design.md`）:
  GS/IOP 書き込みフックの要否判断。
- reporter 防御修正のコミット可否（4 回連続検証の結果次第）。
