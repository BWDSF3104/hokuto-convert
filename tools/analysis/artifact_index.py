#!/usr/bin/env python3
"""Build and query a bounded artifact/evidence index.

Generation reads only:
- evidence/*/summary.txt
- evidence/*/manifest.json
- immediate child directories of scratch/ (name and mtime, no recursion)

The output is JSONL at docs/ai/artifact-index.jsonl by default. Query mode
uses case-insensitive substring matching and requires every query term to
match the same record. No evidence files are modified.
"""
import argparse
import json
import os
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path

DEFAULT_OUTPUT = "docs/ai/artifact-index.jsonl"
SCHEMA = "artifact-index/v1"


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def parse_summary(text):
    values = {}
    for line in text.splitlines():
        if "=" in line:
            key, value = line.split("=", 1)
            values[key] = value
    return values


def summary_from_manifest(manifest, evidence_path):
    source = manifest.get("source_state") or {}
    exe = manifest.get("exe") or {}
    capture = manifest.get("capture_conditions") or {}
    return {
        "mode": manifest.get("mode"),
        "judgment": manifest.get("judgment"),
        "source_commit": source.get("commit"),
        "source_date": source.get("date"),
        "source_tree": source.get("tree"),
        "exe": exe.get("path"),
        "exe_sha256": exe.get("sha256"),
        "capture_frames": capture.get("frames"),
        "capture_count": capture.get("count"),
        "target_frames": capture.get("target_frames"),
        "evidence_dir": str(evidence_path),
    }


def relative_path(root, path):
    return path.relative_to(root).as_posix()


def evidence_records(root):
    evidence_root = root / "evidence"
    if not evidence_root.is_dir():
        return []
    records = []
    for directory in sorted(evidence_root.iterdir(), key=lambda p: p.name):
        if not directory.is_dir() or directory.is_symlink():
            continue
        slug = directory.name
        summary_path = directory / "summary.txt"
        manifest_path = directory / "manifest.json"
        summary_text = None
        manifest = None
        manifest_error = None
        if summary_path.is_file():
            summary_text = summary_path.read_text(encoding="utf-8-sig", errors="replace")
        if manifest_path.is_file():
            try:
                manifest = read_json(manifest_path)
            except (OSError, ValueError) as exc:
                manifest_error = str(exc)
        if summary_text is not None:
            summary = parse_summary(summary_text)
            summary_source = "summary.txt"
        elif manifest is not None:
            summary = summary_from_manifest(manifest, directory)
            summary_source = "manifest.json"
        else:
            summary = {}
            summary_source = "none"
        records.append({
            "schema": SCHEMA,
            "kind": "evidence",
            "slug": slug,
            "path": relative_path(root, directory),
            "summary_path": relative_path(root, summary_path) if summary_text is not None else None,
            "manifest_path": relative_path(root, manifest_path) if manifest_path.is_file() else None,
            "summary_source": summary_source,
            "summary": summary,
            "summary_text": summary_text or "",
            "manifest": manifest,
            "manifest_error": manifest_error,
        })
    return records


def scratch_records(root):
    scratch_root = root / "scratch"
    if not scratch_root.is_dir():
        return []
    records = []
    for directory in sorted(scratch_root.iterdir(), key=lambda p: p.name):
        if not directory.is_dir() or directory.is_symlink():
            continue
        stat = directory.stat()
        records.append({
            "schema": SCHEMA,
            "kind": "scratch_directory",
            "name": directory.name,
            "path": relative_path(root, directory),
            "mtime": datetime.fromtimestamp(stat.st_mtime, tz=timezone.utc).isoformat(),
        })
    return records


def generate(root, output):
    records = evidence_records(root) + scratch_records(root)
    records.sort(key=lambda record: (record["kind"], record["path"]))
    output.parent.mkdir(parents=True, exist_ok=True)
    temp_name = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w", encoding="utf-8", newline="\n",
            dir=output.parent, prefix=output.name + ".", suffix=".tmp", delete=False,
        ) as handle:
            temp_name = handle.name
            for record in records:
                handle.write(json.dumps(record, ensure_ascii=False, sort_keys=True, separators=(",", ":")) + "\n")
            handle.flush()
            os.fsync(handle.fileno())
        os.replace(temp_name, output)
    finally:
        if temp_name and os.path.exists(temp_name):
            os.unlink(temp_name)
    evidence = [record for record in records if record["kind"] == "evidence"]
    stats = {
        "records": len(records),
        "evidence_directories": len(evidence),
        "evidence_with_summary": sum(record["summary_source"] == "summary.txt" for record in evidence),
        "evidence_with_manifest": sum(record["manifest"] is not None for record in evidence),
        "evidence_summary_from_manifest": sum(record["summary_source"] == "manifest.json" for record in evidence),
        "scratch_directories": sum(record["kind"] == "scratch_directory" for record in records),
        "output": str(output),
    }
    return stats


def record_text(record):
    return json.dumps(record, ensure_ascii=False, sort_keys=True)


def query(index_path, terms, output_format):
    if not index_path.is_file():
        raise FileNotFoundError("index not found: {}; generate it first".format(index_path))
    needles = [term.casefold() for term in terms if term]
    matches = []
    with index_path.open("r", encoding="utf-8") as handle:
        for line in handle:
            if not line.strip():
                continue
            record = json.loads(line)
            text = record_text(record).casefold()
            if all(needle in text for needle in needles):
                matches.append(record)
    if output_format == "count":
        print("count={}".format(len(matches)))
    elif output_format == "paths":
        for record in matches:
            print(record["path"])
    else:
        for record in matches:
            print(json.dumps(record, ensure_ascii=False, sort_keys=True, separators=(",", ":")))
    return len(matches)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", default=str(Path(__file__).resolve().parents[2]))
    parser.add_argument("--output", default=DEFAULT_OUTPUT)
    parser.add_argument("--query", nargs="+", help="terms to AND; substring matching is case-insensitive")
    parser.add_argument("--format", choices=("json", "paths", "count"), default="json")
    args = parser.parse_args()
    root = Path(args.root).resolve()
    output = Path(args.output)
    if not output.is_absolute():
        output = root / output
    if args.query is None:
        stats = generate(root, output)
        print(json.dumps(stats, ensure_ascii=False, sort_keys=True))
        return 0
    terms = [part for value in args.query for part in value.split() if part]
    if not terms:
        parser.error("--query requires at least one non-empty term")
    try:
        query(output, terms, args.format)
    except (OSError, ValueError) as exc:
        print("artifact-index: {}".format(exc), file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
