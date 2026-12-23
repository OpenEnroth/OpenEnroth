#!/usr/bin/env python3
"""Per-region pixel-diff gate: pass/fail table for a set of named sub-regions instead of one
whole-panel percentage. Built for the char-create Doll-preview panel so a mis-attached
/ swapped hand fails the gate on its own region even when it barely moves the whole-panel number
(a same-toned skin blob relocating doesn't swing a whole-box Euclidean-RGB average much).

Reuses `pdiff.py`'s loader and per-pixel Euclidean-RGB-distance metric (same "ignore AA/gamma"
tolerance) - this is not a new metric, just the same one applied to tight, named crops instead of
one big box, plus a small local-alignment search per crop (see below).

Why the alignment search: the doll composite is placed via a single measured floor-anchor
(`kMm8DollFloor*` in UIPartyCreation.cpp) that is "a measured approximation, not ground truth"
 - the whole panel can be off from the reference by a few consistent pixels even when
every sprite is internally composited correctly. A fixed-position diff conflates that panel-wide
registration slop with real per-region defects (measured on this screen: it ranked a hand with a
visible attachment gap as LOWER-diff than a cleanly-joined-but-globally-offset hand - the wrong
order). Searching a small +/-N px window per region and keeping the best-aligned score cancels the
shared registration offset while staying sensitive to a genuine LOCAL defect: a hole/gap between
a hand sprite and the body sprite can't be fixed by translating the crop as a rigid block, so it
keeps failing at every offset. See project notes for the
measured numbers this was calibrated against.

QA rework #5: a single global search radius is itself a trap - at `align_search: 6`, this
gate's own "best offset" search silently absorbed a genuine 5px rhand mis-placement and reported it
as a low-diff PASS (the gate even printed the exact `offset (5,0)` that proves it, in QA rework
#4's run). Each region in REGIONS.json may now set its own `"align_search"` (falls back to the
config's global default) - give regions that need floor-anchor forgiveness (torso, feet_shadow) a
wide window, and regions where any offset AT ALL is itself the defect (hands, seams) a tight one.

(pdiff v2, perceptual half): raw Euclidean-RGB drowns real signal in anti-aliasing noise
(font glyph edges, GL-vs-Software3D gamma) - see project notes S2. Each region
now also gets an **SSIM** score (scikit-image `structural_similarity`, zero heavy deps) computed on
the SAME best-aligned crop pair the raw metric already found, printed alongside (not replacing)
`changed%` - SSIM=1.0 is identical, lower is more different, ~0.9+ is "same modulo AA" in practice
on this screen. If SSIM proves too forgiving on a real edge/structural defect (it wasn't built to
detect a same-toned blob translating - that's still the alignment-search raw metric's job), the
seam to add NVIDIA FLIP (`pip install flip-evaluator`) as an alternative per-region score is a new
`--metric flip` branch next to `ssim_score()` below - not implemented, do not add it speculatively.

SSIM went from reported-only to an optional GATE member. A region may now set
`"min_ssim"` in REGIONS.json - when present, the region also fails if its SSIM score drops below
that floor, even while `changed%` alone stays under `max_pct` (this is exactly the
blindness: a whole-viewport %changed threshold tuned loose enough to tolerate camera-position/GL
noise cannot also catch a structural defect - like the minimap bleeding through a dialogue
panel, or the out-of-focus 3D-viewport blur - that moves few enough pixels past the raw
distance threshold to stay under `max_pct` while still reading as a completely different image).
A region with no `min_ssim` key is unaffected (same reported-only default as before) - this is
backward compatible with every pre-existing REGIONS.json. `min_ssim` is per-region, not global: it
must be calibrated per screen/region the same way `max_pct` already is (measured against real
canon/fork pairs, not guessed) - see project data, project data and
project data's own comments for the specific measurements each region's threshold is
calibrated against.

`min_ssim` on a 3D-viewport region turned out to be a camera-POSE predicate, not a
fidelity predicate - canon compared against ITSELF on `viewport-core` (own region)
scores 0.4934 (already under a 0.5 gate) at a mere 2px shift, 0.3303 at 5% zoom; the fork's
measured 0.23-0.25 equals canon-vs-self at ~8px displacement, well within the corpus's
uncontrolled camera-pose variance (canon hand-walked, fork replayed via programmatic walk-to -
see project notes). Two new, pose-robust predicate
kinds replace `min_ssim` on 3D-viewport regions (still opt-in, still per-region, same backward-
compatible shape as `min_ssim`):

  `"tone_class": {"min_confidence": 0.X}` - coarse warm/cool tone-orientation agreement (the same
      measurement family as own RED-control: a simple channel-dominance fraction told
      a crimson sky apart from a blue one at 83.9% vs 12.9%). FAILs only when canon confidently
      favors warm or cool (the gap between the two fractions clears `min_confidence`) and the
      fork crop confidently favors the OTHER side - i.e. a genuine tone-CLASS flip (
      defect shape), not an ordinary pose/blur difference. Aggregate color composition survives a
      camera-pose shift far better than per-pixel SSIM: the same warm sky pixels are still warm
      sky pixels after an 8px pan, just moved - see tone_class_fractions()/tone_orientation()
      below and own measured real canon/fork pair (0.60 magnitude divergence from pure
      pose+blur, but the warm-vs-cool ORIENTATION still agreed on both sides).

  `"placeholder_max_pct": X` - named-surface ABSENCE: the % of the region matching either of the
      two engine-derived placeholder signatures project tooling already
      measures/certifies frame-wide (reused verbatim here, just scoped to one named
      region) - the "pending" glyph decode band and the TealMask colorkey band. A surface that
      fails to resolve falls back to one of these two regardless of camera pose (see
      placeholder_signature_pct() below) - this is the class that would have caught a missing/
      unresolved 3D surface the way caught it for 2D chrome (a button row that never
      draws, an overlay that bleeds through) generalized to viewport content.

SSIM STAYS available for 2D chrome regions where it is measured to hold (e.g. `top-bar` against
its own blur/noise) - `min_ssim` is not removed, just no longer the only or default predicate kind
for a 3D-viewport region. Any region carrying `min_ssim` needs a resolving-power record, certified
by project tooling - see that script's docstring.

Usage:  tools/comparison-harness/scripts/pdiff_regions.py OUR.png REF.png REGIONS.json [--out out_prefix] [--align-search N]
                                  [--mask masks/x.json]

  --out PREFIX     Write <prefix>_<region>_heat.png for every region (best-aligned heatmap).
  --align-search N Force this search radius for EVERY region, overriding both the config's global
                    default and any per-region override (search +/-N px in x and y; 0 = off, exact
                    fixed-position diff only) - for one-off debugging, not normal gate runs.
  --mask PATH      Same masks/<screen>.json format as pdiff.py - masked pixels are
                    excluded from every region's %changed AND from the SSIM window (SSIM is
                    computed over the unmasked pixels of the best-aligned crop; a region that is
                    ENTIRELY masked reports SSIM as "n/a" rather than a meaningless full-window
                    score). Masked in OUR image's fixed nominal coordinates (a region's `a` crop
                    never moves; only `b`'s search offset does).

Exit code: 0 if every region is within its configured `max_pct` AND (when configured) its
`min_ssim`/`tone_class`/`placeholder_max_pct` predicates all pass, 1 otherwise.
"""
import json
import os
import sys

import numpy as np
from PIL import Image
from skimage.metrics import structural_similarity

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pdiff import load, load_mask, mask_array  # noqa: E402  (reuse the whole-panel gate's helpers)


def ssim_score(a, b, mask_crop=None):
    """Color SSIM (channel_axis=-1) between two same-shaped crops, restricted to the unmasked
    pixels when a mask_crop is given: `structural_similarity(..., full=True)` returns a per-pixel
    similarity map (same H,W,C as the input), so masking-then-averaging is just indexing that map
    with the inverse mask instead of re-deriving a windowed SSIM - "excluded from the SSIM window
    where feasible" per acceptance criteria. Returns None (caller prints "n/a") if the
    crop is entirely masked, or too small for even a 3x3 window."""
    h, w = a.shape[:2]
    win = min(7, h, w)
    if win % 2 == 0:
        win -= 1
    if win < 3 or (mask_crop is not None and mask_crop.all()):
        return None
    _, smap = structural_similarity(a, b, channel_axis=-1, data_range=255, win_size=win, full=True)
    if mask_crop is not None:
        smap = smap[~mask_crop]
    return float(smap.mean())


def changed_pct(a, b, thr, mask_crop=None):
    dist = np.sqrt(((a.astype(np.float32) - b.astype(np.float32)) ** 2).sum(axis=2))
    changed = dist > thr
    if mask_crop is not None:
        changed &= ~mask_crop
        total = changed.size - int(mask_crop.sum())
    else:
        total = changed.size
    return (100.0 * changed.sum() / total if total > 0 else 0.0), changed


# --- pose-robust predicates for 3D-viewport regions (replaces min_ssim there) ---

# A pixel counts as "warm"/"cool"/"green" when its dominant channel clears the others by this
# margin - same order of magnitude as pdiff.py's own 40-60 "structural, ignore AA/gamma" band,
# not a fresh number pulled from thin air.
TONE_CHANNEL_MARGIN = 20


def tone_class_fractions(crop, margin=TONE_CHANNEL_MARGIN):
    """Classify every pixel of `crop` into a coarse warm/cool/green/neutral tone bucket by RGB
    channel dominance and return each bucket's fraction of the crop (they sum to 1.0). Same
    measurement family as own RED-control (a plain channel-dominance fraction, e.g.
    "r>g", told a real crimson sky apart from a blue one at 83.9% vs 12.9% - see
    project notes), generalized into a reusable
    region-gate predicate instead of full HSV hue math. Aggregate color composition is far less
    sensitive to a small camera-pose shift than per-pixel SSIM - the same warm sky pixels are
    still warm sky pixels after an 8px pan, just relocated within the crop."""
    a = crop.astype(np.int16)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    warm = (r >= g) & (r >= b) & ((r - b) > margin)
    cool = (b >= r) & (b >= g) & ((b - r) > margin)
    green = (g > r) & (g > b) & ((g - r) > margin) & ((g - b) > margin)
    neutral = ~(warm | cool | green)
    n = float(r.size)
    return {"warm": float(warm.sum()) / n, "cool": float(cool.sum()) / n,
            "green": float(green.sum()) / n, "neutral": float(neutral.sum()) / n}


def tone_orientation(fractions, min_confidence):
    """Which of warm/cool dominates `fractions`, or None if neither clears `min_confidence` over
    the other (an ambiguous/balanced scene can't anchor a directional check either way)."""
    warm, cool = fractions["warm"], fractions["cool"]
    if warm - cool >= min_confidence:
        return "warm"
    if cool - warm >= min_confidence:
        return "cool"
    return None


def tone_class_check(a, b, cfg):
    """Pose-robust tone/palette-class predicate (item 1). `a` is our crop, `b` is the
    reference (canon) crop, `cfg` is the region's `"tone_class"` object (`{"min_confidence": X}`).

    PASSes whenever canon's own warm/cool orientation is ambiguous (nothing confident to check
    against) or the fork crop's orientation agrees with canon's; FAILs only when canon confidently
    favors one side and the fork confidently favors the OTHER - a genuine tone-CLASS flip (the
    sky-color defect shape), not an ordinary pose/blur difference. measured a
    real canon/fork pair with a 0.60-magnitude tone-fraction divergence from pure camera-facing +
    blur alone, yet the warm-vs-cool ORIENTATION still agreed on both sides - this predicate is
    built to stay quiet on exactly that kind of noise while still catching a real flip.

    Returns (passed: bool, detail: str)."""
    min_conf = cfg.get("min_confidence", 0.15)
    fa, fb = tone_class_fractions(a), tone_class_fractions(b)
    ref_orient = tone_orientation(fb, min_conf)
    our_orient = tone_orientation(fa, min_conf)
    detail = (f"ours(warm={fa['warm']:.2f} cool={fa['cool']:.2f}) "
              f"ref(warm={fb['warm']:.2f} cool={fb['cool']:.2f})")
    if ref_orient is None:
        return True, f"ref ambiguous, not gated - {detail}"
    if our_orient == ref_orient:
        return True, f"{ref_orient} agrees - {detail}"
    return False, f"ref={ref_orient} ours={our_orient or 'ambiguous'} - {detail}"


# Same two engine-derived placeholder signatures as project tooling
#, reused verbatim - see that script's module docstring for the full derivation
# and certification history. Duplicated here (not imported) because that script lives under
# project tooling as a standalone CI entrypoint and this module is imported from scripts/ - the
# constants are simple, stable, already-certified relational formulas, not something expected to
# drift independently.
PENDING_R_MIN, PENDING_G_MAX, PENDING_B_MAX = 200, 20, 12
TEAL_MIN_GREEN_OVER_RED = 50
TEAL_MIN_BLUE_OVER_RED = 50
TEAL_MAX_GREEN_BLUE_SPREAD = 15


def placeholder_signature_pct(crop):
    """Named-surface ABSENCE predicate (item 1): the % of `crop`'s pixels matching either
    placeholder signature. A surface that fails to resolve falls back to one of these two
    regardless of camera pose, so this is pose-robust the same way tone_class is - aggregate pixel
    classification, not per-pixel spatial alignment."""
    a = crop.astype(np.int16)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    pending = (r >= PENDING_R_MIN) & (g <= PENDING_G_MAX) & (b <= PENDING_B_MAX)
    teal = ((g - r) > TEAL_MIN_GREEN_OVER_RED) & ((b - r) > TEAL_MIN_BLUE_OVER_RED) & \
           (np.abs(g - b) < TEAL_MAX_GREEN_BLUE_SPREAD)
    n = float(r.size)
    return 100.0 * float((pending | teal).sum()) / n


# --- item 2: SSIM resolving-power perturbation battery, shared by pdiff_regions.py's
# own callers and project tooling so the two never drift apart. ---

# Content-class -> which perturbations are even physically possible for that region's content:
#   "3d"  - real 3D-scene content, where camera position/facing genuinely varies frame to frame -
#           gets the full battery (translation, zoom, blur).
#   "2d"  - a screen-locked HUD/chrome overlay drawn at the SAME pixel position every frame
#           regardless of camera pose (UIGame.cpp-style fixed coordinates) - a whole-frame
#           translation or zoom can never actually happen to this content, so testing against one
#           would be measuring a perturbation this region can't experience, not a real noise floor
#           (measured this: a synthetic 4px shift/2% zoom devastates a genuinely-matching
#           chrome crop's SSIM the same way it would 3D content, even though this engine never
#           produces that motion for fixed-position chrome - see top-bar's own region-file comment
#           for the real numbers). Only blur (GL-vs-original AA/gamma softness, a real per-frame
#           noise source for ANY content) applies.
RESOLVING_POWER_PERTURBATIONS = {
    "3d": ("shift1", "shift2", "shift4", "zoom+2%", "zoom-2%", "blur"),
    "2d": ("blur",),
}
# A gentle Gaussian blur, not pdiff.py's harsher BoxBlur(1) - calibrated to read as realistic
# GL-vs-original AA/gamma softness rather than an artificial worst case (measured
# world.json's top-bar crop at ssim=0.976 against this exact perturbation - "holds ~0.98 against
# its own blur", the region file's own claim).
RESOLVING_POWER_BLUR_RADIUS = 0.5


def _shift_crop(crop, dx, dy):
    h, w = crop.shape[:2]
    out = np.zeros_like(crop)
    sx0, sx1 = max(0, -dx), min(w, w - dx)
    dxs, dxe = max(0, dx), min(w, w + dx)
    sy0, sy1 = max(0, -dy), min(h, h - dy)
    dys, dye = max(0, dy), min(h, h + dy)
    out[dys:dye, dxs:dxe] = crop[sy0:sy1, sx0:sx1]
    return out


def _zoom_crop(crop, factor):
    from PIL import Image as _Image
    h, w = crop.shape[:2]
    pil = _Image.fromarray(crop.astype(np.uint8))
    nw, nh = max(1, round(w * factor)), max(1, round(h * factor))
    z = pil.resize((nw, nh), _Image.LANCZOS)
    canvas = _Image.new("RGB", (w, h))
    canvas.paste(z, ((w - nw) // 2, (h - nh) // 2))
    return np.array(canvas)


def _blur_crop(crop, radius=RESOLVING_POWER_BLUR_RADIUS):
    from PIL import Image as _Image, ImageFilter as _ImageFilter
    pil = _Image.fromarray(crop.astype(np.uint8))
    return np.array(pil.filter(_ImageFilter.GaussianBlur(radius=radius)))


def perturbed_crop(crop, kind):
    """Apply one named perturbation (a key of RESOLVING_POWER_PERTURBATIONS' values) to `crop`
    (already uint8/int16, any numeric dtype accepted) and return the perturbed crop as uint8."""
    crop = crop.astype(np.uint8)
    if kind == "shift1":
        return _shift_crop(crop, 1, 0)
    if kind == "shift2":
        return _shift_crop(crop, 2, 0)
    if kind == "shift4":
        return _shift_crop(crop, 4, 0)
    if kind == "zoom+2%":
        return _zoom_crop(crop, 1.02)
    if kind == "zoom-2%":
        return _zoom_crop(crop, 0.98)
    if kind == "blur":
        return _blur_crop(crop)
    raise ValueError(f"unknown perturbation kind {kind!r}")


def resolving_power_noise_floor(crop, content_class):
    """Measure this crop's own SSIM resolving power (item 2): for every perturbation
    applicable to `content_class` (RESOLVING_POWER_PERTURBATIONS), perturb a copy of `crop` and
    score its SSIM against the unperturbed original. Returns (noise_floor, {kind: ssim}) - the
    noise floor is the MINIMUM score across all applicable perturbations, i.e. the worst-case SSIM
    a perfectly-matching capture could still read purely from pose/blur noise this region can
    actually experience. A region's configured `min_ssim` must not exceed this floor, or ordinary
    noise alone will eventually fail the gate - a ratchet living in the allowlist forever."""
    kinds = RESOLVING_POWER_PERTURBATIONS[content_class]
    ref = crop.astype(np.int16)
    scores = {}
    for kind in kinds:
        perturbed = perturbed_crop(crop, kind).astype(np.int16)
        scores[kind] = ssim_score(perturbed, ref)
    return min(scores.values()), scores


def region_search(r, cfg, override):
    """Per-region `align_search` (falls back to the config's global default) lets a region that
    genuinely needs to forgive shared registration slop (e.g. torso) use a wide window while a
    region where any offset IS the defect (e.g. a hand) uses a tight one - see QA rework
    #5, where a global `align_search: 6` silently absorbed a real 5px hand mis-placement. An
    explicit --align-search still wins over both, for one-off debugging."""
    if override is not None:
        return override
    return r.get("align_search", cfg.get("align_search", 0))


def best_aligned(our_full, ref_full, x0, y0, w, h, thr, search, mask_full=None):
    H, W = ref_full.shape[:2]
    a = our_full[y0:y0 + h, x0:x0 + w]
    mask_crop = mask_full[y0:y0 + h, x0:x0 + w] if mask_full is not None else None
    best_pct, best_changed, best_off, best_b = 100.0, None, (0, 0), None
    for dy in range(-search, search + 1):
        for dx in range(-search, search + 1):
            rx0, ry0 = x0 + dx, y0 + dy
            if rx0 < 0 or ry0 < 0 or rx0 + w > W or ry0 + h > H:
                continue
            b = ref_full[ry0:ry0 + h, rx0:rx0 + w]
            pct, changed = changed_pct(a, b, thr, mask_crop)
            if pct < best_pct:
                best_pct, best_changed, best_off, best_b = pct, changed, (dx, dy), b
    return best_pct, best_changed, best_off, a, best_b, mask_crop


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        sys.exit(2)
    our_p, ref_p, cfg_p = sys.argv[1], sys.argv[2], sys.argv[3]
    out = sys.argv[sys.argv.index("--out") + 1] if "--out" in sys.argv else None
    align_override = int(sys.argv[sys.argv.index("--align-search") + 1]) if "--align-search" in sys.argv else None
    mask_p = sys.argv[sys.argv.index("--mask") + 1] if "--mask" in sys.argv else None

    cfg = json.load(open(cfg_p))
    ob = cfg["origin_box"]
    thr = cfg.get("pdiff_threshold", 50)

    our_full, ref_full = load(our_p), load(ref_p)
    mask_full = mask_array(load_mask(mask_p), *ref_full.shape[:2]) if mask_p else None

    rows = []
    gate_pass = True
    for r in cfg["regions"]:
        x0, y0 = ob["x"] + r["x"], ob["y"] + r["y"]
        search = region_search(r, cfg, align_override)
        pct, changed, off, a, b, mask_crop = best_aligned(our_full, ref_full, x0, y0, r["w"], r["h"], thr, search, mask_full)
        ssim = ssim_score(a, b, mask_crop)
        min_ssim = r.get("min_ssim")
        # A region with no min_ssim configured is unaffected (addition is opt-in); a
        # region whose crop is entirely masked (ssim is None) can't be judged on structure either -
        # same "reported only" fallback pdiff_regions.py has always used for the n/a case.
        ssim_passed = min_ssim is None or ssim is None or ssim >= min_ssim

        # pose-robust predicates for 3D-viewport regions, opt-in per region, same
        # backward-compatible shape as min_ssim. Neither predicate has mask support wired yet
        # (both configured regions today - viewport-core - carry an empty mask, ) - a
        # region needing masked tone_class/placeholder_max_pct is a follow-up, not silently wrong
        # today.
        tone_cfg = r.get("tone_class")
        tone_passed, tone_detail = (True, None) if tone_cfg is None else tone_class_check(a, b, tone_cfg)

        placeholder_cfg = r.get("placeholder_max_pct")
        placeholder_pct_val = None if placeholder_cfg is None else placeholder_signature_pct(a)
        placeholder_passed = placeholder_cfg is None or placeholder_pct_val <= placeholder_cfg

        passed = (pct <= r["max_pct"]) and ssim_passed and tone_passed and placeholder_passed
        gate_pass &= passed
        rows.append((r["name"], pct, r["max_pct"], off, search, ssim, min_ssim, passed,
                     tone_cfg, tone_passed, tone_detail, placeholder_cfg, placeholder_pct_val, placeholder_passed))

        if out and changed is not None:
            heat = (a * 0.35).astype(np.uint8)
            heat[changed] = [255, 0, 255]
            Image.fromarray(heat).save(f"{out}_{r['name']}_heat.png")

    # NOTE: this row's column shape (name, changed%, max%, (offset), +/-search, ssim, PASS|FAIL) is
    # parsed verbatim by verify_scenarios.py's REGION_ROW_RE - do not insert a new column here (a
    # min_ssim value included inline would break that `$`-anchored regex). A region's configured
    # min_ssim (if any) is instead reported on its own follow-up line, which the regex simply
    # doesn't match and verify_scenarios.py already ignores.
    name_w = max(len(r[0]) for r in rows) + 2
    print(f"{'region':<{name_w}}{'changed%':>10}{'max%':>8}{'offset':>10}{'search':>8}{'ssim':>8}  result")
    for (name, pct, max_pct, off, search, ssim, min_ssim, passed,
         tone_cfg, tone_passed, tone_detail, placeholder_cfg, placeholder_pct_val, placeholder_passed) in rows:
        ssim_str = f"{ssim:.3f}" if ssim is not None else "n/a"
        print(f"{name:<{name_w}}{pct:>9.2f}%{max_pct:>7.0f}%{str(off):>10}{'+/-' + str(search):>8}{ssim_str:>8}  {'PASS' if passed else 'FAIL'}")
        if min_ssim is not None:
            below = ssim is not None and ssim < min_ssim
            print(f"{'':<{name_w}}  min_ssim={min_ssim:.3f}{' <- FAILED (structural)' if below else ' (met)'}")
        if tone_cfg is not None:
            print(f"{'':<{name_w}}  tone_class(min_confidence={tone_cfg.get('min_confidence', 0.15):.2f}): "
                  f"{tone_detail}{' <- FAILED (tone-class flip)' if not tone_passed else ' (met)'}")
        if placeholder_cfg is not None:
            print(f"{'':<{name_w}}  placeholder_max_pct={placeholder_cfg:.2f}%: measured={placeholder_pct_val:.2f}%"
                  f"{' <- FAILED (surface absent/placeholder)' if not placeholder_passed else ' (met)'}")
    print()
    print(f"GATE: {'PASS' if gate_pass else 'FAIL'}  (threshold={thr:.0f}, align_search is per-region - see 'search' column; "
          f"ssim/tone_class/placeholder_max_pct are gated only where a region sets them - )")
    sys.exit(0 if gate_pass else 1)


if __name__ == "__main__":
    main()
