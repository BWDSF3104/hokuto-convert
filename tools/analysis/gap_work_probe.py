from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
TASKS = ROOT / "docs" / "ai" / "tasks"
KNOWN = ROOT / "docs" / "ai" / "known-issues"
SCRATCH = ROOT / "scratch"
CURRENT = ROOT / "docs" / "ai" / "current-task.tsv"

def read_text(path):
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except Exception:
        return ""

def current_tasks():
    rows = []
    for line in read_text(CURRENT).splitlines():
        parts = line.split("\t")
        if len(parts) >= 3 and "進行中" in parts[1]:
            rows.append((parts[0], parts[1], parts[2]))
    return rows

def running_builds():
    out = []
    if not SCRATCH.exists():
        return out
    for status in sorted(SCRATCH.glob("*.status")):
        state = read_text(status).strip()
        if state in {"started", "running", "timeout-running"}:
            out.append((status.name, state))
    return out

def known_issues():
    out = []
    if not KNOWN.exists():
        return out
    for path in sorted(KNOWN.glob("*.md")):
        title = path.name
        for line in read_text(path).splitlines()[:3]:
            if line.startswith("# "):
                title = line[2:].strip()
                break
        out.append((path.name, title))
    return out

def task_candidates():
    candidates = []
    pattern = re.compile(r"次の実験予定|次は|未解決|未特定|未確認|必要に応じて|候補")
    for task in sorted(TASKS.glob("*.md")):
        text = read_text(task)
        for line in text.splitlines():
            if pattern.search(line):
                candidates.append((task.name, line.strip()))
    return candidates

print("## 進行中 current-task")
for task, status, action in current_tasks():
    print(f"- {task}: {status} / {action}")

print("\n## 実行中 build/run")
for name, state in running_builds():
    print(f"- {name}: {state}")

print("\n## open known-issues")
for name, title in known_issues():
    print(f"- {name}: {title}")

print("\n## task file gap candidates")
for task, line in task_candidates()[:40]:
    print(f"- {task}: {line}")

print("\n## suggested gap work")
print("- 実行中 runner/build の完了通知を待つ間は、scratch 生成物・build directory を変更しない。")
print("- 静的解析: generated code, register_functions.cpp, ELF data table, Ghidra 対応表。")
print("- 記録: docs/ai/tasks, decisions, known-issues, current-task.tsv を task_manager 経由で更新。")
print("- 次実験準備: 登録 slot 計算、generated label/case 挿入点特定、watch.json 作成、集計 script 更新。")
print("- 検証補助: agents_pointer_check.py、summary script、table dump script を scratch で実行。")
