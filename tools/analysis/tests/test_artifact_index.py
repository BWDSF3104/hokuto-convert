"""Tests for tools/analysis/artifact_index.py.

Run from the repo root: python -m pytest tools/analysis/tests/test_artifact_index.py -v
"""
import json
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SCRIPT = REPO / "tools" / "analysis" / "artifact_index.py"
WRAPPER = REPO / "tools" / "run" / "run_with_artifact_index.ps1"
REFRESH = REPO / "tools" / "run" / "refresh_artifact_index.ps1"


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def run(root, *args):
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--root", str(root), *args],
        capture_output=True,
        text=True,
    )


def fixture(root):
    write(
        root / "evidence" / "current_single" / "summary.txt",
        "mode=single\njudgment=normal\nsource_commit=abc\n",
    )
    write(
        root / "evidence" / "current_single" / "manifest.json",
        json.dumps({"slug": "current_single", "mode": "single", "judgment": "normal"}),
    )
    write(
        root / "evidence" / "current_single" / "seat1" / "summary.txt",
        "mode=wrong\n",
    )
    write(
        root / "evidence" / "manifest_only" / "manifest.json",
        json.dumps({
            "slug": "manifest_only",
            "mode": "ggpo_2seat",
            "judgment": "FAIL",
            "source_state": {"commit": "def"},
        }),
    )
    (root / "evidence" / "empty").mkdir(parents=True)
    (root / "scratch" / "r013_capture" / "nested").mkdir(parents=True)
    write(root / "scratch" / "root_file.txt", "not indexed")
    write(root / "scratch" / "r013_capture" / "nested" / "file.txt", "not indexed")


def test_generate_is_bounded_and_complements_manifest(tmp_path):
    fixture(tmp_path)
    result = run(tmp_path)
    assert result.returncode == 0, result.stderr
    stats = json.loads(result.stdout)
    assert stats["evidence_directories"] == 3
    assert stats["evidence_with_summary"] == 1
    assert stats["evidence_with_manifest"] == 2
    assert stats["evidence_summary_from_manifest"] == 1
    assert stats["scratch_directories"] == 1
    assert stats["records"] == 4
    index = tmp_path / "docs" / "ai" / "artifact-index.jsonl"
    records = [json.loads(line) for line in index.read_text(encoding="utf-8").splitlines()]
    assert len(records) == 4
    by_slug = {record.get("slug"): record for record in records if record["kind"] == "evidence"}
    assert by_slug["manifest_only"]["summary_source"] == "manifest.json"
    assert by_slug["manifest_only"]["summary"]["mode"] == "ggpo_2seat"
    assert not (tmp_path / "evidence" / "manifest_only" / "summary.txt").exists()
    assert "wrong" not in index.read_text(encoding="utf-8")
    assert "root_file.txt" not in index.read_text(encoding="utf-8")
    assert "nested" not in index.read_text(encoding="utf-8")


def test_query_is_case_insensitive_and_ands_all_terms(tmp_path):
    fixture(tmp_path)
    assert run(tmp_path).returncode == 0
    result = run(tmp_path, "--query", "CURRENT", "single", "--format", "paths")
    assert result.returncode == 0, result.stderr
    assert result.stdout.splitlines() == ["evidence/current_single"]
    result = run(tmp_path, "--query", "current", "missing", "--format", "count")
    assert result.stdout.strip() == "count=0"
    result = run(tmp_path, "--query", "r013", "--format", "paths")
    assert result.stdout.splitlines() == ["scratch/r013_capture"]


def test_query_requires_an_existing_index(tmp_path):
    result = run(tmp_path, "--query", "anything")
    assert result.returncode == 2
    assert "index not found" in result.stderr


def test_json_query_output_is_machine_readable(tmp_path):
    fixture(tmp_path)
    assert run(tmp_path).returncode == 0
    result = run(tmp_path, "--query", "manifest_only", "--format", "json")
    assert result.returncode == 0, result.stderr
    record = json.loads(result.stdout)
    assert record["slug"] == "manifest_only"
    assert record["manifest"]["source_state"]["commit"] == "def"


def test_completion_wrapper_refreshes_index_and_preserves_inner_exit(tmp_path):
    inner = tmp_path / "tools" / "inner.ps1"
    for exit_code in (0, 7):
        write(inner, "exit {}\n".format(exit_code))
        result = subprocess.run(
            [
                "pwsh", "-NoProfile", "-File", str(WRAPPER),
                "-Root", str(tmp_path), "-Script", str(inner),
                "-IndexScript", str(SCRIPT),
            ],
            capture_output=True,
            text=True,
        )
        assert result.returncode == exit_code, result.stdout + result.stderr
        assert (tmp_path / "docs" / "ai" / "artifact-index.jsonl").is_file()


def run_refresh(root, *args):
    return subprocess.run(
        [
            "pwsh", "-NoProfile", "-File", str(REFRESH),
            "-Root", str(root), "-IndexScript", str(SCRIPT), *args,
        ],
        capture_output=True,
        text=True,
        errors="replace",
    )


def test_refresh_copies_external_evidence_and_refuses_overwrite(tmp_path):
    root = tmp_path / "root"
    source = tmp_path / "remote" / "slug"
    root.mkdir()
    write(source / "manifest.json", json.dumps({"slug": "slug", "mode": "single", "judgment": "normal"}))
    write(source / "summary.txt", "mode=single\njudgment=normal\n")
    write(source / "seat1" / "capture_f4500.png", "png")
    result = run_refresh(root, "-EvidenceDir", str(source), "-EvidenceSlug", "slug")
    assert result.returncode == 0, result.stdout + result.stderr
    destination = root / "evidence" / "slug"
    assert (destination / "manifest.json").is_file()
    assert (destination / "seat1" / "capture_f4500.png").is_file()
    records = [json.loads(line) for line in (root / "docs" / "ai" / "artifact-index.jsonl").read_text(encoding="utf-8").splitlines()]
    assert any(record.get("slug") == "slug" for record in records)
    before = (destination / "manifest.json").read_bytes()
    second = run_refresh(root, "-EvidenceDir", str(source), "-EvidenceSlug", "slug")
    assert second.returncode != 0
    assert (destination / "manifest.json").read_bytes() == before
