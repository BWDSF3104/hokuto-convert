import hashlib
import pathlib
import sys

A = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "scratch/r013_stall_dump_a")
B = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "scratch/r013_stall_dump_b")
names = sorted(set(p.name for p in A.iterdir()) | set(p.name for p in B.iterdir()))
for name in names:
    fa, fb = A / name, B / name
    if not fa.exists() or not fb.exists():
        print(f"{name}: presence a={fa.exists()} b={fb.exists()}")
        continue
    ba, bb = fa.read_bytes(), fb.read_bytes()
    ha = hashlib.sha256(ba).hexdigest()
    hb = hashlib.sha256(bb).hexdigest()
    print(f"{name}: size a={len(ba)} b={len(bb)} sha256_equal={ha == hb}")
    if name.endswith(".txt") and ha != hb:
        la = fa.read_text(encoding="utf-8", errors="replace").splitlines()
        lb = fb.read_text(encoding="utf-8", errors="replace").splitlines()
        for i in range(max(len(la), len(lb))):
            x = la[i] if i < len(la) else "<none>"
            y = lb[i] if i < len(lb) else "<none>"
            if x != y:
                print(f"  line{i+1}: a= {x}")
                print(f"  line{i+1}: b= {y}")
