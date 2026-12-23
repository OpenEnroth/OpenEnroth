#!/usr/bin/env python3
"""S3 invariant runner - binary semantic/relational checks for a screen's captured frame vs a
reference, per project notes Sec 3. Unlike pdiff.py/pdiff_regions.py (pixel-sum
metrics, S2), invariants assert RELATIONS (containment, size/position parity, text integrity,
alignment, silhouette continuity) that a pixel average can't see - a mis-attached hand relocating
barely moved the whole-panel pdiff number (34.6%->34.1%, ), and every one of the 5 defects
the founder flagged on passed both pdiff.py and the region gate.

Each invariant is a small standalone file discovered by convention: drop a .py file exposing
check(our, ref, mask, out_dir) -> (passed: bool, message: str) into invariants/<screen>/ and it
runs automatically - no runner edit needed. `our`/`ref` are RGB uint8 numpy arrays (H, W, 3);
`mask` is the parsed masks/<screen>.json dict, or None if no --mask was passed or the file doesn't
exist yet (phase-1 masks are a separate, not-yet-landed ticket - this must not hard-fail on their
absence); `out_dir` is a Path each check MUST save at least one evidence PNG into (an annotated
crop/overlay proving the verdict - the point of S3 is a human can see WHY, not just pass/fail).

Usage:  tools/comparison-harness/scripts/visual_invariants.py <screen> OUR.png REF.png [--mask masks/<screen>.json] [--out DIR]

Exit code: 0 iff every discovered invariant passes, 1 otherwise - including when the screen has
no invariants/<screen>/ directory at all, since a silently-empty gate is worse than a loud failure.
"""
import argparse
import importlib.util
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image

import os
import subprocess
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ci"))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "game-explorer"))
from _private_ci import ENGINE_ROOT, resolve  # noqa: E402
REPO_ROOT = Path(ENGINE_ROOT)


def load_rgb(path):
    return np.asarray(Image.open(path).convert("RGB"))


def discover(screen):
    d = Path(resolve("invariants/" + screen))
    return sorted(d.glob("*.py")) if d.is_dir() else []


def load_check(path):
    spec = importlib.util.spec_from_file_location(f"invariant_{path.stem}", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod.check


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("screen", help="e.g. create-character - looks up invariants/<screen>/*.py")
    ap.add_argument("our", help="OUR captured frame PNG")
    ap.add_argument("ref", help="REFERENCE frame PNG")
    ap.add_argument("--mask", default=None, help="masks/<screen>.json - degrades gracefully if absent")
    ap.add_argument("--out", default=None, help="evidence output dir (default: <screen>_invariants_out next to OUR)")
    args = ap.parse_args()

    our_path, ref_path = Path(args.our), Path(args.ref)
    our, ref = load_rgb(our_path), load_rgb(ref_path)

    mask = None
    if args.mask:
        mask_path = Path(args.mask)
        if mask_path.is_file():
            mask = json.loads(mask_path.read_text())
        else:
            print(f"note: --mask {mask_path} not found, continuing without a mask", file=sys.stderr)

    out_dir = Path(args.out) if args.out else our_path.parent / f"{args.screen}_invariants_out"
    out_dir.mkdir(parents=True, exist_ok=True)

    checks = discover(args.screen)
    if not checks:
        print(f"no invariants found under invariants/{args.screen}/*.py")
        sys.exit(1)

    rows = []
    for path in checks:
        try:
            passed, message = load_check(path)(our, ref, mask, out_dir)
        except Exception as e:
            passed, message = False, f"invariant raised {type(e).__name__}: {e}"
        rows.append((path.stem, bool(passed), str(message)))

    name_w = max(len(name) for name, _, _ in rows) + 2
    print(f"{'invariant':<{name_w}}result  message")
    for name, passed, message in rows:
        print(f"{name:<{name_w}}{'PASS' if passed else 'FAIL'}    {message}")

    gate_pass = all(passed for _, passed, _ in rows)
    print()
    print(f"GATE: {'PASS' if gate_pass else 'FAIL'}  "
          f"({sum(passed for _, passed, _ in rows)}/{len(rows)} invariants passed)  evidence: {out_dir}")
    sys.exit(0 if gate_pass else 1)


if __name__ == "__main__":
    main()
