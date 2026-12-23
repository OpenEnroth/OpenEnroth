#!/usr/bin/env python3
"""Verifier comparison harness (Game Explorer epic phase 4).

Consumes the fork scenario-replay driver's output (`GameTests_ScenarioReplay.cpp`) and
each scenario's own recorded canon (`scenarios/<area>/<name>.yaml`'s `checkpoints[]`), and produces
a machine parity verdict per checkpoint: PASS / FAIL / GAP.

Design economics constraint (game-explorer-design.md epic "verifier - headless, Ð±ÐµÐ· VLM Ð²
Ñ†Ð¸ÐºÐ»Ðµ"): this harness is headless, programmatic, parallelizable, and calls **no VLM anywhere**.
project tooling (S4) is authoring/escalation-only tooling a human/dev agent runs by hand
when parking a `needs-visual-signoff` ticket - it is never imported, shelled out to, or referenced
as a runnable step below. Grep this file for "vlm" and the only hits are this comment block.

Per checkpoint this does:
  (a) facts   - diffs the fork's `<checkpoint>.facts.json` against the scenario's own inline
                `checkpoints[].facts` (the canon, per tools/comparison-harness/docs/game-explorer-scenario-format.md -
                there is no separate canon facts file to consult), skipping any key declared
                volatile in `volatile-facts.json` (see module docstring "Volatility rule" below).
  (b) visual  - S2: `tools/comparison-harness/scripts/pdiff.py` whole-frame perceptual diff against the canon screenshot,
                gated at `--s2-threshold` (no established per-screen baseline exists yet for this
                corpus - see DEFAULT_S2_MAX_CHANGED_PCT below).
                S3: `tools/comparison-harness/scripts/visual_invariants.py <screen>` if-and-only-if `invariants/<screen>/`
                has been authored (none exist yet for world/house-interior/character-record -
                backfilling them is a future ticket, same shape as did for
                create-character); otherwise S3 is reported N/A, not gated either way.
                Both honor the checkpoint's declared `masks: [name, ...]`, filtered out of the
                screen's `masks/<screen>.json` down to just the named regions this checkpoint
                references.

GAP passthrough: if the driver emitted `<checkpoint>.gap.json` (an unsupported step, not a crash),
that status is passed through as GAP - never counted as PASS, and does not by itself fail the
overall exit code. A checkpoint with NO output at all (no gap/facts/png - e.g. the replay process
crashed, see ) is a hard FAIL, not a GAP: silently treating missing output as "nothing to
check" would be exactly the silent-truncation failure mode project notes warns
about.

Root-cause keys: every FAIL sub-check contributes a `root_causes` entry (`fact:<key>`,
`visual:s2:<screen>`, `visual:s3:<screen>:<invariant>`, or `crash:missing-output`) so the report's
grouping section collapses "one engine defect breaking N checkpoints" into one group instead of N
separate rows.

Usage:  tools/comparison-harness/scripts/game-explorer/verify_scenarios.py [scenario_id ...]
                                                    [--replay-dir DIR] [--out DIR]
                                                    [--s2-threshold PCT] [--no-visual]

  scenario_id       Verify only these scenario ids (default: every scenarios/**/*.yaml except
                     scenarios/example/, which is illustrative-only per the format doc).
  --replay-dir DIR  Fork replay output root (default: $MM8_SCENARIO_REPLAY_OUT_DIR or
                     <tmp>/mm8-scenario-replay - the exact same default GameTests_ScenarioReplay.cpp
                     itself uses, so a bare re-run of both needs no flags).
  --out DIR         Where to write parity_report.md/.json + per-checkpoint S2/S3 evidence
                     (default: <replay-dir>/verify-report).
  --s2-threshold N  Max whole-frame pdiff.py %changed before a checkpoint's S2 sub-check FAILs
                     (default 10.0 - see DEFAULT_S2_MAX_CHANGED_PCT).
  --no-visual, --headless
                     A headless replay (`--headless` on the driver, `NullRenderer`) writes a
                     blank placeholder PNG per checkpoint (`dumpCheckpoint`'s
                     `render->MakeFullScreenshot()` has no real framebuffer to read) - S2/S3 would
                     FAIL every parity checkpoint against that blank frame, which is dishonest
                     noise, not a defect (DoD rule #6: headless can't confirm visuals). This flag
                     makes S2/S3 report SKIPPED instead of running at all; the facts diff is
                     unaffected and still gates. Pass this whenever verifying a `--headless`
                     replay (run-scenario-regression.sh always does); omit it when verifying a
                     real-GL replay (the rendered-fork lane, child 2) so S2/S3 evaluate
                     for real.

Exit code: 0 if every checkpoint is PASS or GAP, 1 if any checkpoint is FAIL - gate-able by a
future CI/DoD-wiring ticket (explicitly out of this ticket's scope).
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import yaml

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _private_ci import ENGINE_ROOT, PRIVATE_ROOT, resolve  # noqa: E402
REPO_ROOT = Path(ENGINE_ROOT)
SCENARIOS_DIR = Path(resolve("scenarios"))
MASKS_DIR = Path(resolve("masks"))
REGIONS_DIR = Path(resolve("regions"))
INVARIANTS_DIR = Path(resolve("invariants"))
CANON_DIR = Path(resolve("canon"))
FORK_RENDERS_DIR = Path(resolve("fork-renders"))
VOLATILE_FACTS_CONFIG = Path(__file__).resolve().parent / "volatile-facts.json"
PDIFF_PY = Path(PRIVATE_ROOT) / "scripts" / "pdiff.py"
PDIFF_REGIONS_PY = Path(PRIVATE_ROOT) / "scripts" / "pdiff_regions.py"
VISUAL_INVARIANTS_PY = Path(PRIVATE_ROOT) / "scripts" / "visual_invariants.py"

# No per-screen S2 baseline has ever been measured for this corpus (world/house-interior/
# character-record) - pdiff.py has only ever been calibrated against create-character
# (residual ~4.69-6.14% there after masking). Until a follow-up backfill
# ticket does the same measured-baseline exercise for these screens (the pattern), use
# one conservative global default and let a real defect - not AA/gamma noise - be what trips it;
# override per-run via --s2-threshold.
DEFAULT_S2_MAX_CHANGED_PCT = 10.0


def load_volatile_facts():
    cfg = json.loads(VOLATILE_FACTS_CONFIG.read_text())
    return {entry["key"] for entry in cfg["keys"]}


def diff_facts(canon_facts, fork_facts, volatile_keys):
    """Union-of-keys facts diff, shared with project tooling so
    the fork-vs-original-canon parity gate compares facts the exact same way this harness's own
    fork-vs-inline-scenario-canon check already does — a key present on only one side counts as
    a mismatch (`<missing>` on the other) unless it's masked via volatile_keys."""
    mismatches, volatile_skipped, root_causes = [], [], []
    for key in sorted(set(canon_facts) | set(fork_facts)):
        canon_val = canon_facts.get(key, "<missing>")
        fork_val = fork_facts.get(key, "<missing>")
        if key in volatile_keys:
            volatile_skipped.append({"key": key, "canon": canon_val, "fork": fork_val})
            continue
        if canon_val != fork_val:
            mismatches.append({"key": key, "canon": canon_val, "fork": fork_val})
            root_causes.append(f"fact:{key}")
    return mismatches, volatile_skipped, root_causes


def checkpoint_step_id(at):
    """Scenario YAML writes `at: step-1`; the C++ driver's own checkpoint ids drop the dash
    (`fmt::format("step{}", checkpoint.atStep)` in GameTests_ScenarioReplay.cpp) - convert here
    so replay-dir lookups match what the driver actually wrote to disk."""
    m = re.fullmatch(r"step-(\d+)", at)
    if not m:
        raise ValueError(f"checkpoint 'at' field {at!r} doesn't match the required 'step-<N>' shape")
    return f"step{m.group(1)}"


def load_scenarios(scenario_ids):
    scenarios = []
    for path in sorted(SCENARIOS_DIR.rglob("*.yaml")):
        if path.parent.name == "example":
            continue  # illustrative-only, tools/comparison-harness/docs/game-explorer-scenario-format.md
        data = yaml.safe_load(path.read_text())
        if scenario_ids and data["id"] not in scenario_ids:
            continue
        scenarios.append(data)
    return scenarios


def load_mask_regions(screen, names):
    """Filter masks/<screen>.json down to just the region names this checkpoint declared -
    `masks: [name, ...]` is a reference to regions declared elsewhere, not a new declaration
    (tools/comparison-harness/docs/game-explorer-scenario-format.md). Returns (mask_doc_or_None, warnings)."""
    if not names:
        return None, []
    mask_path = MASKS_DIR / f"{screen}.json"
    if not mask_path.is_file():
        return None, [f"checkpoint declares masks {names} but masks/{screen}.json doesn't exist"]
    by_name = {r["name"]: r for r in json.loads(mask_path.read_text())["regions"]}
    warnings, selected = [], []
    for name in names:
        if name not in by_name:
            warnings.append(f"mask region '{name}' not declared in masks/{screen}.json")
            continue
        selected.append(by_name[name])
    return ({"screen": screen, "regions": selected} if selected else None), warnings


def _write_temp_mask(mask_doc):
    if mask_doc is None:
        return None
    f = tempfile.NamedTemporaryFile("w", suffix=".json", delete=False)
    json.dump(mask_doc, f)
    f.close()
    return f.name


def run_s2_pdiff(our_png, ref_png, mask_doc, threshold, out_prefix):
    mask_file = _write_temp_mask(mask_doc)
    try:
        args = [sys.executable, str(PDIFF_PY), str(our_png), str(ref_png), str(out_prefix),
                "--threshold", "50"]
        if mask_file:
            args += ["--mask", mask_file]
        proc = subprocess.run(args, capture_output=True, text=True)
    finally:
        if mask_file:
            os.unlink(mask_file)
    m = re.search(r"changed=([\d.]+)%", proc.stdout)
    if not m:
        return {"ran": False, "error": (proc.stderr or proc.stdout).strip()}
    pct = float(m.group(1))
    return {"ran": True, "mode": "whole-frame", "changed_pct": pct, "max_pct": threshold, "passed": pct <= threshold}


REGION_ROW_RE = re.compile(
    r"^(\S+)\s+([\d.]+)%\s*([\d.]+)%\s*\([^)]*\)\s*\+/-\d+\s*(n/a|[\d.]+)\s*(PASS|FAIL)$")


def run_s2_regions(regions_path, our_png, ref_png, mask_doc, out_prefix):
    """Region-scoped S2: tools/comparison-harness/scripts/pdiff_regions.py against project data<screen>.json,
    used INSTEAD of the whole-frame pdiff.py check whenever that config exists - see
    project notes rule #9 and project data's own comment for why a
    single whole-frame percentage can't be an honest gate for a screen whose 3D-scene content
    isn't expected to pixel-match canon (camera framing / video-off capture), while its actual
    HUD chrome still needs a real regression gate."""
    mask_file = _write_temp_mask(mask_doc)
    try:
        args = [sys.executable, str(PDIFF_REGIONS_PY), str(our_png), str(ref_png), str(regions_path),
                "--out", str(out_prefix)]
        if mask_file:
            args += ["--mask", mask_file]
        proc = subprocess.run(args, capture_output=True, text=True)
    finally:
        if mask_file:
            os.unlink(mask_file)
    regions = []
    for line in proc.stdout.splitlines():
        m = REGION_ROW_RE.match(line.strip())
        if m:
            # pdiff_regions.py has always computed SSIM per region and printed
            # it, but this JSON report discarded it (regex-matched then thrown away) - propagate it
            # through so a low SSIM on an otherwise-PASSing region (e.g. the viewport blur
            # found, ~0.3-0.46 vs canon on scenes that pass the raw %changed gate) is visible to
            # anyone reading parity_report.json, not just someone who reruns pdiff_regions.py by
            # hand. Still reported only, not gated - see for why a principled min_ssim
            # threshold couldn't be safely derived from this corpus alone.
            ssim_raw = m.group(4)
            regions.append({"name": m.group(1), "changed_pct": float(m.group(2)),
                             "max_pct": float(m.group(3)),
                             "ssim": None if ssim_raw == "n/a" else float(ssim_raw),
                             "passed": m.group(5) == "PASS"})
    if not regions:
        return {"ran": False, "error": (proc.stderr or proc.stdout).strip()}
    return {"ran": True, "mode": "region", "regions": regions, "passed": all(r["passed"] for r in regions)}


def run_s3_invariants(screen, our_png, ref_png, mask_doc, out_dir):
    checks_dir = INVARIANTS_DIR / screen
    if not checks_dir.is_dir() or not any(checks_dir.glob("*.py")):
        return {"applicable": False,
                "note": f"no invariants/{screen}/*.py authored yet - S3 is N/A for this screen "
                        f"(not counted as PASS or FAIL), backfilling them is a future ticket"}
    mask_file = _write_temp_mask(mask_doc)
    try:
        args = [sys.executable, str(VISUAL_INVARIANTS_PY), screen, str(our_png), str(ref_png),
                "--out", str(out_dir)]
        if mask_file:
            args += ["--mask", mask_file]
        proc = subprocess.run(args, capture_output=True, text=True)
    finally:
        if mask_file:
            os.unlink(mask_file)
    # Only the per-invariant rows sit between the header line and the blank line that precedes
    # visual_invariants.py's own "GATE: PASS/FAIL (...)" summary - that summary line also matches
    # "<token> (PASS|FAIL) <rest>" (its first token is "GATE:"), so parsing past the blank line
    # would misfile the whole-run verdict as a bogus failing invariant named "GATE:".
    failing = []
    for line in proc.stdout.splitlines()[1:]:
        if not line.strip():
            break
        m = re.match(r"^(\S+)\s+(PASS|FAIL)\s+(.*)$", line)
        if m and m.group(2) == "FAIL":
            failing.append(m.group(1))
    return {"applicable": True, "passed": proc.returncode == 0, "failing_invariants": failing}


def verify_checkpoint(scenario, checkpoint, replay_dir, volatile_keys, s2_threshold, out_dir, no_visual=False):
    checkpoint_id = checkpoint_step_id(checkpoint["at"])
    scenario_dir = replay_dir / scenario["id"]
    backend = scenario.get("backend") or "parity"
    result = {"scenario": scenario["id"], "checkpoint": checkpoint_id, "backend": backend,
              "status": None, "root_causes": [], "notes": []}

    gap_path = scenario_dir / f"{checkpoint_id}.gap.json"
    if gap_path.is_file():
        gap = json.loads(gap_path.read_text())
        result["status"] = "GAP"
        result["notes"].append(f"driver GAP: {gap.get('reason', '(no reason given)')}")
        return result

    facts_path = scenario_dir / f"{checkpoint_id}.facts.json"
    png_path = scenario_dir / f"{checkpoint_id}.png"
    if not facts_path.is_file() or not png_path.is_file():
        result["status"] = "FAIL"
        result["root_causes"].append("crash:missing-output")
        result["notes"].append(
            f"no facts.json/png found for {checkpoint_id} under {scenario_dir} - the replay "
            f"process likely crashed or never reached this checkpoint (e.g. map-timer "
            f"spell-cast decode abort)")
        return result

    canon_facts = checkpoint.get("facts") or {}
    fork_facts = json.loads(facts_path.read_text())
    mismatches, volatile_skipped, fact_root_causes = diff_facts(canon_facts, fork_facts, volatile_keys)
    result["root_causes"].extend(fact_root_causes)
    result["facts"] = {"mismatches": mismatches, "volatile_skipped": volatile_skipped}

    if backend == "fork-only":
        # no original recording exists for this scenario at all - there is no canon
        # screenshot to diff against, so S2/S3 never run (not "N/A", not attempted). Anti-false-
        # green: the note below makes it impossible to mistake this row for a parity PASS when
        # skimming the report.
        result["status"] = "FAIL" if mismatches else "PASS"
        result["notes"].append("fork-only: invariant-only check (facts diff against the "
                                "scenario's own asserted values), no parity/visual diff attempted "
                                "- there is no original recording for this scenario")
        return result

    screen = canon_facts.get("screen") or fork_facts.get("screen")
    mask_doc, mask_warnings = load_mask_regions(screen, checkpoint.get("masks") or []) if screen else (None, [])
    result["notes"].extend(mask_warnings)

    if no_visual:
        # a --headless replay's checkpoint PNG is a blank NullRenderer placeholder -
        # S2/S3 have nothing real to diff, so skip both outright rather than diffing a blank frame
        # (which would FAIL every parity checkpoint - dishonest noise, not a defect; DoD rule #6).
        # The facts diff above is unaffected and still gates this checkpoint's status.
        skip_reason = "SKIPPED (headless — no real framebuffer, --no-visual)"
        result["s2"] = {"ran": False, "skipped": True, "reason": skip_reason}
        result["s3"] = {"applicable": False, "skipped": True, "reason": skip_reason}
        result["status"] = "FAIL" if mismatches else "PASS"
        return result

    canon_png = Path(resolve(checkpoint["screenshot"]))
    ckpt_out = out_dir / scenario["id"] / checkpoint_id
    ckpt_out.mkdir(parents=True, exist_ok=True)
    if not canon_png.is_file():
        result["status"] = "FAIL"
        result["root_causes"].append("crash:missing-canon")
        result["notes"].append(f"canon screenshot {checkpoint['screenshot']} doesn't exist")
        return result

    # Rendered-fork lane archival (goal #2): reaching here means a real-GL replay (the
    # `no_visual` early-return above already handled the headless/blank case), so png_path is a
    # genuine captured frame worth keeping next to canon for eyes-on comparison. Mirrors canon's
    # own path shape 1:1 (canon/<area>/<file>.png -> project data<area>/<file>.png) so a human
    # can diff same-named files across the two roots instead of hunting by scenario/checkpoint id.
    try:
        canon_rel = Path(checkpoint["screenshot"]).relative_to("canon")
        fork_render_path = FORK_RENDERS_DIR / canon_rel
        fork_render_path.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(png_path, fork_render_path)
        result["fork_render"] = str(Path("fork-renders") / canon_rel)
    except ValueError:
        result["notes"].append(f"canon screenshot {checkpoint['screenshot']} is outside canon/ "
                                f"- skipped fork-render archival")

    regions_path = REGIONS_DIR / f"{screen}.json" if screen else None
    if regions_path and regions_path.is_file():
        s2 = run_s2_regions(regions_path, png_path, canon_png, mask_doc, ckpt_out / "s2")
    else:
        s2 = run_s2_pdiff(png_path, canon_png, mask_doc, s2_threshold, ckpt_out / "s2")
    result["s2"] = s2
    if not s2["ran"]:
        result["notes"].append(f"S2 failed to run: {s2['error']}")
    elif not s2["passed"]:
        if s2["mode"] == "region":
            for r in s2["regions"]:
                if not r["passed"]:
                    result["root_causes"].append(f"visual:s2:{screen}:{r['name']}")
        else:
            result["root_causes"].append(f"visual:s2:{screen or 'unknown-screen'}")

    if screen:
        s3 = run_s3_invariants(screen, png_path, canon_png, mask_doc, ckpt_out / "s3")
    else:
        s3 = {"applicable": False, "note": "checkpoint has no 'screen' fact - can't resolve invariants/<screen>/"}
    result["s3"] = s3
    if s3["applicable"] and not s3["passed"]:
        for inv in s3["failing_invariants"]:
            result["root_causes"].append(f"visual:s3:{screen}:{inv}")

    fail = bool(mismatches) or not s2["ran"] or (s2["ran"] and not s2["passed"]) or \
        (s3["applicable"] and not s3["passed"])
    result["status"] = "FAIL" if fail else "PASS"
    return result


def build_report(results, s2_threshold, volatile_keys, no_visual=False):
    counts = {"PASS": 0, "FAIL": 0, "GAP": 0}
    for r in results:
        counts[r["status"]] += 1
    skipped_visual = sum(1 for r in results if r.get("s2", {}).get("skipped"))

    lines = [
        "# Verifier parity report",
        "",
        "Facts diff (verbatim) + Visual Oracle S2 (`pdiff.py`) + S3 (`visual_invariants.py`) "
        "against recorded canon. **No S4/VLM anywhere in this harness** - project tooling "
        "is authoring/escalation-only tooling, never part of this steady-state regression loop "
        "(design doc's headless-verifier economics constraint).",
        "",
    ]
    if no_visual:
        lines += [
            f"**Headless mode (`--no-visual`, )**: S2/S3 pixel sub-checks are "
            f"SKIPPED (headless — no real framebuffer) for all {skipped_visual} applicable "
            f"checkpoint(s) - a `--headless` replay's checkpoint PNG is a blank NullRenderer "
            f"placeholder, so diffing it would FAIL every parity checkpoint as dishonest noise, "
            f"not a defect (DoD rule #6). The facts diff below is unaffected and still gates. "
            f"Real S2/S3 evaluation happens only in the rendered-fork lane (this ticket's child "
            f"2) or by re-running this script without `--no-visual` against a real-GL replay.",
            "",
        ]
    lines += [
        f"**Volatility rule**: fact keys in `tools/comparison-harness/scripts/game-explorer/volatile-facts.json` "
        f"(currently: {', '.join(sorted(volatile_keys)) or '(none)'}) are never asserted "
        f"verbatim - shown informationally only. A checkpoint that flakes on one of these is a "
        f"scenario/mask bug to fix, not an engine regression to file.",
        "",
        "**GAP semantics**: a GAP is the replay driver's own unsupported-step marker "
        "(`<checkpoint>.gap.json`), passed through as-is - never counted as PASS, and does not "
        "by itself fail this run's exit code. A checkpoint with no output at all (crash, no "
        "gap/facts/png) is a hard FAIL, not a GAP.",
        "",
        f"**S2 threshold**: {s2_threshold}% whole-frame changed (`--s2-threshold` to override; "
        f"no established per-screen baseline exists yet for this corpus).",
        "",
        f"**Summary**: {counts['PASS']} PASS / {counts['FAIL']} FAIL / {counts['GAP']} GAP "
        f"({len(results)} checkpoints total)",
        "",
        "**Backend column**: `fork-only` rows have no original recording at all - "
        "their PASS is an invariant-only check (facts diff against the scenario's own asserted "
        "values), never a parity pass. `parity` (the default) is the normal canon-diffed row "
        "this report has always produced. Never read a `fork-only` PASS as visual/parity "
        "agreement with the original.",
        "",
        "| scenario | checkpoint | backend | status | facts | S2 | S3 | root causes |",
        "|---|---|---|---|---|---|---|---|",
    ]

    for r in results:
        facts_col = "-"
        if "facts" in r:
            facts_col = f"FAIL ({len(r['facts']['mismatches'])} mismatch)" if r["facts"]["mismatches"] else "PASS"
            if r["facts"]["volatile_skipped"]:
                facts_col += f" ({len(r['facts']['volatile_skipped'])} volatile skipped)"
        s2_col = "-"
        if "s2" in r:
            s2 = r["s2"]
            if s2.get("skipped"):
                s2_col = "SKIPPED (headless)"
            elif not s2["ran"]:
                s2_col = "ERROR"
            elif s2["mode"] == "region":
                per_region = ", ".join(f"{reg['name']}={reg['changed_pct']}%{'' if reg['passed'] else ' FAIL'}"
                                        for reg in s2["regions"])
                s2_col = f"{'PASS' if s2['passed'] else 'FAIL'} [{per_region}]"
            else:
                s2_col = f"{'PASS' if s2['passed'] else 'FAIL'} {s2['changed_pct']}%"
        s3_col = "-"
        if "s3" in r:
            s3 = r["s3"]
            if s3.get("skipped"):
                s3_col = "SKIPPED (headless)"
            elif not s3["applicable"]:
                s3_col = "N/A"
            else:
                s3_col = "PASS" if s3["passed"] else f"FAIL ({','.join(s3['failing_invariants'])})"
        roots = ", ".join(r["root_causes"]) or "-"
        lines.append(f"| {r['scenario']} | {r['checkpoint']} | {r.get('backend', 'parity')} | {r['status']} | {facts_col} | {s2_col} | {s3_col} | {roots} |")

    lines.append("")
    lines.append("## Root-cause groups (FAIL only)")
    lines.append("")
    groups = {}
    for r in results:
        if r["status"] != "FAIL":
            continue
        for root in r["root_causes"]:
            groups.setdefault(root, []).append(f"{r['scenario']}/{r['checkpoint']}")
    if not groups:
        lines.append("(none - no FAILs)")
    else:
        for root, members in sorted(groups.items(), key=lambda kv: -len(kv[1])):
            lines.append(f"- `{root}` ({len(members)} checkpoint(s)): {', '.join(members)}")
    lines.append("")

    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("scenario_ids", nargs="*", help="verify only these scenario ids (default: all)")
    ap.add_argument("--replay-dir", default=None,
                     help="fork replay output dir (default: $MM8_SCENARIO_REPLAY_OUT_DIR or "
                          "<tmp>/mm8-scenario-replay, matching GameTests_ScenarioReplay.cpp)")
    ap.add_argument("--out", default=None, help="report + evidence dir (default: <replay-dir>/verify-report)")
    ap.add_argument("--s2-threshold", type=float, default=DEFAULT_S2_MAX_CHANGED_PCT)
    ap.add_argument("--no-visual", "--headless", dest="no_visual", action="store_true",
                     help="skip S2/S3 pixel sub-checks (report SKIPPED) - use for a --headless "
                          "replay, whose checkpoint PNGs are blank NullRenderer placeholders; "
                          "facts diff is unaffected and still gates")
    args = ap.parse_args()

    replay_dir = Path(args.replay_dir) if args.replay_dir else Path(
        os.environ.get("MM8_SCENARIO_REPLAY_OUT_DIR") or (Path(tempfile.gettempdir()) / "mm8-scenario-replay"))
    out_dir = Path(args.out) if args.out else replay_dir / "verify-report"
    out_dir.mkdir(parents=True, exist_ok=True)

    volatile_keys = load_volatile_facts()
    scenarios = load_scenarios(set(args.scenario_ids))
    if not scenarios:
        print("No scenarios found (check --replay-dir / scenario_ids filter).", file=sys.stderr)
        sys.exit(2)

    results = []
    for scenario in scenarios:
        for checkpoint in scenario["checkpoints"]:
            try:
                results.append(verify_checkpoint(scenario, checkpoint, replay_dir, volatile_keys,
                                                  args.s2_threshold, out_dir, no_visual=args.no_visual))
            except Exception as e:
                # One malformed scenario/checkpoint (bad 'at' field, missing required key, a
                # facts.json that isn't valid JSON) must not silently drop the rest of the
                # corpus's results - report it as its own FAIL row instead of crashing the run.
                at = checkpoint.get("at", "?")
                results.append({"scenario": scenario.get("id", "?"), "checkpoint": at,
                                 "status": "FAIL", "root_causes": ["harness:exception"],
                                 "notes": [f"{type(e).__name__}: {e}"]})

    report_md = build_report(results, args.s2_threshold, volatile_keys, no_visual=args.no_visual)
    (out_dir / "parity_report.md").write_text(report_md)
    (out_dir / "parity_report.json").write_text(json.dumps(results, indent=2))

    print(report_md)
    print(f"JSON sidecar: {out_dir / 'parity_report.json'}")

    sys.exit(1 if any(r["status"] == "FAIL" for r in results) else 0)


if __name__ == "__main__":
    main()
