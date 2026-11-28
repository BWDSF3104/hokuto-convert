import sys

# RETIRED (2026-11-29 audit remediation).
# このスクリプトは `if True` / `or True` の恒真条件で「ツールが挿入した行」と「生成時からの既存行」を
# 区別しないまま削除していたため、過剰削除事故の直接原因になった。通常運用では使わないこと。
# 撤回が必要な場合は baseline 照合方式の安全版を使う:
#   python tools/r004/r004_revert_dispatch_entries.py --candidate <candidates.txt>        # dry-run
#   python tools/r004/r004_revert_dispatch_entries.py --candidate <candidates.txt> --apply # 事後 audit 付き
print("RETIRED: r004_unapply_dispatch_entries.py は恒真条件による誤削除リスクのため使用不可。")
print("代わりに tools/r004/r004_revert_dispatch_entries.py（baseline 照合・dry-run 既定・事後 audit）を使う。")
sys.exit(2)
