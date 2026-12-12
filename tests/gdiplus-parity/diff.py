#!/usr/bin/env python3
"""Compare two 480x320 BGRA dumps from scene.exe and report per-region deltas.

Exit status is 1 when a scene exceeds its regression threshold, so the harness
can be used as a test.  The thresholds sit just above the best values measured
against Microsoft's gdiplus.dll; they are wide enough for float/AA noise and
tight enough to catch an unimplemented feature (a solid compound line, a bevel
where a round join belongs, flat dash caps).
"""
import sys
import numpy as np
from PIL import Image

W, H = 480, 320

# max_delta, mean_delta per scene
LIMITS = {
    "capsule": (40, 0.10),
    "ghcapsule": (40, 0.15),
    "wire": (50, 0.25),
    "grad": (50, 0.15),
    "list": (50, 0.20),
    "tree": (180, 1.30),
    "joins": (20, 0.10),
    "lines": (95, 0.15),
    "zoom": (55, 0.25),
    "text": (220, 2.0),
}

REGIONS = {
    "all": {
        "capsule-int": (0, 0, 210, 90),
        "capsule-half": (210, 0, 480, 90),
        "wire-3px-int": (0, 90, 480, 200),
        "wire-5px-grad": (0, 140, 480, 250),
        "wire-3px-half": (0, 200, 480, 310),
        "list-wire": (0, 110, 480, 260),
        "text": (0, 250, 480, 320),
    },
    "capsule": {
        "capsule-1": (0, 0, 210, 90),
        "capsule-2": (210, 0, 480, 90),
        "grad-capsule-1": (0, 110, 210, 190),
        "grad-capsule-2": (210, 110, 480, 190),
    },
    "wire": {
        "wire-down": (0, 0, 480, 130),
        "wire-half": (0, 130, 480, 230),
        "wire-flat": (0, 230, 480, 310),
        "wire-up": (0, 240, 480, 320),
    },
    "lines": {
        "thin-int": (0, 0, 220, 60),
        "thin-half": (0, 60, 220, 120),
        "wide-int": (0, 120, 220, 180),
        "wide-half": (0, 180, 220, 240),
        "vertical": (220, 0, 480, 220),
        "circles": (220, 220, 480, 320),
    },
}


def load(path):
    a = np.fromfile(path, dtype=np.uint8)
    if a.size != W * H * 4:
        raise SystemExit(f"{path}: expected {W*H*4} bytes, got {a.size}")
    return a.reshape(H, W, 4)


def main():
    if len(sys.argv) not in (3, 4):
        raise SystemExit("usage: diff.py native.raw builtin.raw [scene]")
    a = load(sys.argv[1]).astype(np.int16)
    b = load(sys.argv[2]).astype(np.int16)
    scene = sys.argv[3] if len(sys.argv) == 4 else "all"
    d = np.abs(a - b)
    max_delta, mean_delta = d.max(), d.mean()
    print(f"{scene}: overall max={max_delta} mean={mean_delta:.4f} "
          f"pixels>2={np.any(d > 2, axis=2).sum()} pixels>8={np.any(d > 8, axis=2).sum()}")
    for name, (x0, y0, x1, y1) in dict(REGIONS.get(scene, {}), overall=(0, 0, W, H)).items():
        r = d[y0:y1, x0:x1]
        print(f"  {name:16s} max={r.max():3d} mean={r.mean():7.4f} "
              f"pixels>2={np.any(r > 2, axis=2).sum()}")

    stem = sys.argv[1][:-4].replace("-native", "")
    Image.fromarray(a[:, :, [2, 1, 0]].astype(np.uint8)).save(stem + "-native.png")
    Image.fromarray(b[:, :, [2, 1, 0]].astype(np.uint8)).save(stem + "-builtin.png")
    Image.fromarray(np.clip(np.abs(a - b).max(axis=2) * 8, 0, 255).astype(np.uint8)).save(stem + "-diff.png")

    limit = LIMITS.get(scene)
    if limit and (max_delta > limit[0] or mean_delta > limit[1]):
        print(f"FAIL {scene}: max {max_delta} mean {mean_delta:.4f} exceeds "
              f"max {limit[0]} mean {limit[1]}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
