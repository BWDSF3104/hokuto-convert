import argparse
import shutil
from pathlib import Path

DEFAULT_GROUPED = Path(r"scratch\recomp_ghidra_map_out_review_split_grouped")
DEFAULT_VENDOR_REVIEW = Path(r"scratch\vendor_review\PS2Recomp")
DEFAULT_BACKUP = Path(r"scratch\old_vendor\vendor_review_pre_grouped")
DEFAULT_REPORT = Path(r"scratch\r004_review_split_apply_dry_run.txt")
GENERATED_REL = Path("ps2xRuntime/src/runner/generated")


def move_unique(src, backup_dir):
    dest = backup_dir / src.name
    if not dest.exists():
        shutil.move(str(src), str(dest))
        return dest

    idx = 1
    while True:
        candidate = backup_dir / f"{src.stem}_{idx:03d}{src.suffix}"
        if not candidate.exists():
            shutil.move(str(src), str(candidate))
            return candidate
        idx += 1


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--grouped-dir", default=str(DEFAULT_GROUPED))
    parser.add_argument("--vendor-review", default=str(DEFAULT_VENDOR_REVIEW))
    parser.add_argument("--backup-dir", default=str(DEFAULT_BACKUP))
    parser.add_argument("--report", default=str(DEFAULT_REPORT))
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()

    grouped_dir = Path(args.grouped_dir)
    vendor_review = Path(args.vendor_review)
    backup_dir = Path(args.backup_dir)
    report_path = Path(args.report)
    generated_dir = vendor_review / GENERATED_REL

    grouped_files = sorted(grouped_dir.glob("ps2_recompiled_functions_part_*.cpp"))
    old_fun_files = sorted(generated_dir.glob("FUN_*.cpp"))
    old_part_files = sorted(generated_dir.glob("ps2_recompiled_functions_part_*.cpp"))
    old_register = generated_dir / "register_functions.cpp"
    old_cpp_files = sorted(
        path for path in generated_dir.glob("*.cpp")
        if path.name != "register_functions.cpp" and not path.name.startswith("ps2_recompiled_functions_part_")
    )

    report = []
    report.append(f"grouped_dir={grouped_dir}")
    report.append(f"vendor_review={vendor_review}")
    report.append(f"backup_dir={backup_dir}")
    report.append(f"grouped_parts={len(grouped_files)}")
    report.append(f"old_fun_files={len(old_fun_files)}")
    report.append(f"old_cpp_files={len(old_cpp_files)}")
    report.append(f"old_part_files={len(old_part_files)}")
    report.append(f"old_generated_register_exists={old_register.exists()}")

    if not grouped_files:
        report.append("error=no grouped parts")
        report_path.write_text("\n".join(report) + "\n", encoding="utf-8")
        print(report_path)
        return

    if args.apply:
        backup_dir.mkdir(parents=True, exist_ok=True)
        for src in old_cpp_files + old_part_files:
            move_unique(src, backup_dir)
        if old_register.exists():
            move_unique(old_register, backup_dir)
        for src in grouped_files:
            shutil.copy2(str(src), str(generated_dir / src.name))
        report.append(f"applied_generated_dir={generated_dir}")

    report_path.parent.mkdir(parents=True, exist_ok=True)
    report_path.write_text("\n".join(report) + "\n", encoding="utf-8")
    print(report_path)


if __name__ == "__main__":
    main()
