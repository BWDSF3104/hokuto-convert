# AGENTS.md 構造再設計（その17）

**Date**: 2026-12-03

**Decision**: `AGENTS.md` を常時読み込みの実働文書として再設計し、現行の目録・終わった調査の案内・Project Structure・段落級の運用詳細を恒久参照側へ寄せる。その16のポインタ重複整理は本再設計に吸収する。

**Reason**: 現行 `AGENTS.md` は約336行で、毎セッション読む価値がある核（入口ポインタ、恒久運用、G1 定数、必須住所、禁止事項、正典コマンド、Phase/gate）より、memory bank 索引・R010 調査案内・ファイルツリー・歴史的 ledger が多い。継続時の認知負荷と更新衝突を減らすため、実働部分だけに痩せる。

**残す核**:
- 続行手順の入口ポインタ。
- R004 dispatch candidate loop / jump-in 欠落系統 / FPS remote 分離 / ビルド実行経路の要点。
- G1 恒久定数、必須住所、禁止事項、正典コマンド。
- Phase 00〜05 と実装ゲートの要点。
- 置き場の原則。AGENTS.md へは恒久事項だけを書く。

**移す内容と行き先**:
- `AGENTS.md` §記録の規約の reference / rules / tools / config / patch 索引 → `docs/ai/memory-bank-guide.md` の恒久索引へ。
- patch 再生成手順と実測値 → `docs/ai/reference/ps2recomp-scratch-environment.md` §0.1。
- R010 導線表の技術詳細 → `docs/ai/reference/guest-heap-allocator-layout.md` と `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md`、`docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` 側。
- Project Structure → 独立の常時読み込み対象から外す。`docs/ai/` の置き場は `docs/ai/memory-bank-guide.md`、scratch / tools / research の置き場は `docs/ai/reference/ps2recomp-scratch-environment.md` と git/ファイルシステムから確認可能。
- ユーザー指示 ledger → `docs/ai/memory-bank-guide.md` の恒久索引に追記。判断自体は `docs/ai/decisions/` 1指示1ファイル。
- ntfy の topic 解決順序などの長い仕様詳細 → `docs/ai/reference/r004-dispatch-candidate-loop.md` 運用側へ。AGENTS には `kilo-ntfy-send` を明示的に Priority 3 で使う核だけ残す。

**検証**:
- `python tools/analysis/agents_pointer_check.py` で AGENTS.md の参照実在を確認する。
- 再設計後の `AGENTS.md` が §続行手順から現行作業の正典（R004 candidate loop、jump-in 候補表、FPS remote 分離、ビルド経路、memory-bank guide）へ辿れることを確認する。
- 目標は 150 行前後。行数より「残す核」だけで構成されていることを優先する。
