#!/usr/bin/env python3
"""Tolerant perceptual pixel-diff for comparing an OpenEnroth screen against a reference.

"Not too strict": per-pixel Euclidean RGB distance with a threshold, so anti-aliasing and
minor colour/gamma shifts (e.g. our GL vs the original's Software-3D output) don't light up.
Emits:
  <out>_heat.png   base image dimmed, changed pixels flagged magenta
  <out>_side.png   base | ref | heat, side by side
and prints %changed plus a coarse 8x6 grid showing WHERE the differences concentrate.

Usage:  tools/comparison-harness/scripts/pdiff.py OUR.png REF.png OUT_PREFIX [--threshold 50] [--ignore-teal] [--mask masks/x.json]

  --threshold N   Euclidean RGB distance above which a pixel counts as changed (default 50).
                  Higher = more tolerant. 40-60 is a good "structural diff, ignore AA" band.
  --ignore-teal   Don't count MM8's #00FCF8 colorkey bands as differences (useful when our
                  render leaves teal the reference doesn't, and you want to see everything else).
  --mask PATH     JSON file of named rectangles (project notes §3 S1)
                  excluded from both the numerator AND denominator of %changed - a declared
                  known-difference list (e.g. state-mismatch regions), not a mute button. See
                  tools/comparison-harness/masks/create-character.json for the schema.

See project notes for the full harness (how to capture both sides at
a matching native 640x480).

a handful of canon/**/*.png are raw, never-normalized 2x-retina window captures
(1280x1016, including the 56px-at-2x macOS title bar - see the 3 `check: "e"` entries in
project tooling) instead of the native 640x480 every engine
screenshot and every other canon file uses. Before this fix, `load()` handed such a file back
at its raw size, and main()'s own `if a.shape != b.shape: crop to min dims` fallback silently
compared our 640x480 frame against only the reference's TOP-LEFT QUARTER (still inside the
title bar for the first 56 rows) - garbage, not a real comparison, root-caused by
audit (see canon-provenance-exceptions.json's entries for save-load-roundtrip-step{1,2}.png and
village/herbal-elixirs-exterior.png). Fixed by normalizing on READ instead of re-exporting the
PNGs (deliberately kept the on-disk bytes untouched, "Не менять байты ни одного PNG" -
this keeps that same discipline while fixing the actual comparison-correctness bug): any loaded
image at exactly the raw-2x-retina size is cropped past its title bar and downscaled 2x before
ever reaching a diff, transparently, for both pdiff.py and pdiff_regions.py (which imports this
same `load()`). No PNG on disk changes size; canon-provenance-exceptions.json's 3 entries stay -
they track the FILE's own un-normalized dimensions for provenance purposes, a separate concern
from this loader now producing a geometrically-correct comparison regardless.
"""
import json
import sys
import numpy as np
from PIL import Image

# exact raw capture size for every known 2x-retina, title-bar-included canon PNG
# (all 3 confirmed via their own sidecar .json's "png_dimensions"/"normalization" fields - see
# canon-provenance-exceptions.json). 1280x1016 = 640x480 native content at 2x, plus a 56px-at-2x
# (28px native) macOS title bar on top - both numbers divide evenly, no fractional-pixel rounding.
RAW_2X_RETINA_SIZE = (1280, 1016)  # (width, height), PIL .size order
RETINA_TITLE_BAR_2X_PX = 56


def load(path):
    img = Image.open(path).convert("RGB")
    if img.size == RAW_2X_RETINA_SIZE:
        w, h = img.size
        img = img.crop((0, RETINA_TITLE_BAR_2X_PX, w, h)).resize(
            (w // 2, (h - RETINA_TITLE_BAR_2X_PX) // 2), Image.LANCZOS)
        print(f"pdiff: normalized raw 2x-retina capture {path} "
              f"({RAW_2X_RETINA_SIZE[0]}x{RAW_2X_RETINA_SIZE[1]} -> {img.size[0]}x{img.size[1]})",
              file=sys.stderr)
    return np.asarray(img, dtype=np.int16)


def load_mask(path):
    """Load a masks/<screen>.json file - a list of named rectangles, each with a
    `reason` + `ticket` provenance, to exclude from pixel metrics. Returns the raw region list;
    use mask_array() to rasterize it against a specific image shape."""
    return json.load(open(path))["regions"]


def mask_array(regions, h, w):
    m = np.zeros((h, w), dtype=bool)
    for r in regions:
        x0, y0 = r["x"], r["y"]
        m[y0:y0 + r["h"], x0:x0 + r["w"]] = True
    return m


def main():
    our_p, ref_p, out = sys.argv[1], sys.argv[2], sys.argv[3]
    thr = 50.0
    ignore_teal = False
    mask_p = None
    if "--threshold" in sys.argv:
        thr = float(sys.argv[sys.argv.index("--threshold") + 1])
    if "--ignore-teal" in sys.argv:
        ignore_teal = True
    if "--mask" in sys.argv:
        mask_p = sys.argv[sys.argv.index("--mask") + 1]

    a, b = load(our_p), load(ref_p)
    if a.shape != b.shape:
        h = min(a.shape[0], b.shape[0])
        w = min(a.shape[1], b.shape[1])
        a, b = a[:h, :w], b[:h, :w]
    H, W = a.shape[:2]

    # float before squaring: int16 (a-b)**2 overflows for large per-channel deltas.
    dist = np.sqrt(((a.astype(np.float32) - b) ** 2).sum(axis=2))
    changed = dist > thr

    if ignore_teal:
        teal = (np.abs(a[:, :, 0]) < 40) & (a[:, :, 1] > 200) & (a[:, :, 2] > 200)
        teal |= (np.abs(b[:, :, 0]) < 40) & (b[:, :, 1] > 200) & (b[:, :, 2] > 200)
        changed &= ~teal

    masked = mask_array(load_mask(mask_p), H, W) if mask_p else np.zeros((H, W), dtype=bool)
    changed &= ~masked
    total_px = H * W - int(masked.sum())
    pct = 100.0 * changed.sum() / total_px

    heat = (a * 0.35).astype(np.uint8)
    heat[changed] = [255, 0, 255]
    Image.fromarray(heat).save(out + "_heat.png")
    side = np.concatenate([a.astype(np.uint8), b.astype(np.uint8), heat], axis=1)
    Image.fromarray(side).save(out + "_side.png")

    mask_note = f"  (mask excluded {int(masked.sum())}/{H * W} px)" if mask_p else ""
    print(f"threshold={thr:.0f}  changed={pct:.2f}%  ({int(changed.sum())}/{total_px} px){mask_note}")
    gy, gx = 6, 8
    print("grid %changed (rows top->bottom, masked px counted as unchanged):")
    for j in range(gy):
        row = [f"{100.0 * changed[j*H//gy:(j+1)*H//gy, i*W//gx:(i+1)*W//gx].mean():5.1f}" for i in range(gx)]
        print("  " + " ".join(row))


if __name__ == "__main__":
    main()
