#!/usr/bin/env python3
"""Original-replay executor (epic item #3, the etalon/oracle side).

Runs a scenario YAML against the REAL ORIGINAL MM8 under Whisky: applies the `save:`
precondition, replays the scenario's `blind-replayable` steps as real key/mouse events (the
same primitives `oe-original.sh` already proved - this script drives them, it does not
reinvent capture/input), and at each checkpoint extracts facts via CV/OCR off fixed 640x480
coords into `canon/<scenario-id>/facts.json`, in the same flat key->value shape
`GameTests_ScenarioReplay.cpp`'s `computeFacts` emits on the fork side - so the
future parity gate (epic item #4) can diff them field-for-field.

Hard refuses (no launch at all) if ANY requested scenario is `backend: fork-only` or uses a
step verb tagged `fork-only` in tools/comparison-harness/scripts/validate_scenario.py's VERB_REPLAY_CLASS - there is no
original-side equivalent for those by construction (tools/comparison-harness/docs/game-explorer-scenario-format.md).

Batch mode: pass multiple scenario ids, Whisky launches ONCE and is cleaned up ONCE at the end
(epic anti-sprawl rule - armed windows are scarce, batch multiple etalons into one window).

Usage:
  tools/comparison-harness/scripts/game-explorer/oe-replay-scenario.py <scenario_id> [<scenario_id> ...]

Coordinates/timings below were measured empirically against a live Whisky session this ticket
 - see project notes for the calibration
evidence and known limitations (turn-based icon CV is best-effort only, click-world/walk-to
with routes needing more than a forward burst are not yet supported).
"""
import argparse
import json
import re
import subprocess
import sys
import time
from pathlib import Path

import yaml

import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _private_ci import ENGINE_ROOT, PRIVATE_ROOT, private_root, resolve  # noqa: E402
REPO_ROOT = Path(ENGINE_ROOT)
SCENARIOS_DIR = Path(resolve("scenarios"))
CANON_DIR = Path(resolve("canon"))
SAVES_CORPUS = Path(private_root(str(REPO_ROOT))) / "saves"
OE_ORIGINAL = Path(__file__).resolve().parent / "oe-original.sh"
VALIDATE_SCENARIO = Path(PRIVATE_ROOT) / "scripts" / "validate_scenario.py"
HITBOXES = json.loads(Path(resolve("tools/comparison-harness/docs/game-explorer-hitboxes.json")).read_text())

sys.path.insert(0, str((Path(PRIVATE_ROOT) / "scripts").resolve()))
from validate_scenario import VERB_REPLAY_CLASS  # noqa: E402

# --- calibrated screen geometry (live measurement) --------------------------------
# win-shot.sh captures raw retina pixels (2x); render (640x480) <-> raw conversion matches
# oe-original.sh's own cmd_click chrome math: raw = (render_x*2, (render_y+28)*2).
CHROME_RENDER_PX = 28

MAIN_MENU_LOAD_GAME = HITBOXES["main-menu"]["load-game"]  # {cx, cy}
MAIN_MENU_NEW_GAME = HITBOXES["main-menu"]["new-game"]  # {cx, cy}
PARTY_CREATION_OK = HITBOXES["party-creation"]["ok"]  # {cx, cy}, accepts the default party
MAIN_MENU_READY_SECS = 20           # the main menu is interactive this long after the window appears
NEW_GAME_LOAD_SECS = 15             # OK on party creation -> the first outdoor frame
INGAME_ESC_LOAD_GAME = (177, 372)   # in-game Escape menu's own "Load Game" button
LOAD_LIST_ROW0_Y = 214.5            # render y of the list's row 1 ("Autosave", always pinned)
LOAD_LIST_ROW_DY = 23.7             # render px between rows
LOAD_LIST_ROW_X = 175
LOAD_LIST_MAX_VISIBLE_ROWS = 10     # beyond this the list needs scrolling we don't drive yet
LOAD_BUTTON = (400, 403)
RESERVED_SAVE_SLOT = 9              # own reserved automation slot (save009.dod) -
                                     # documented convention, do not reuse for manual episode saves.

CHARACTER_1_HITBOX = (HITBOXES["in-game-bottom-bar"]["character-1"]["cx"],
                       HITBOXES["in-game-bottom-bar"]["character-1"]["cy"])

CHARACTER_RECORD_EXIT_BUTTON = (405, 352)     # ESCAPE does not reliably close this
                                               # screen (observed staying open across an escape
                                               # press); click Exit deterministically instead.
HP_TEXT_BOX_RENDER = (150, 213, 270, 229)     # character-record "Hit Points   NN/MM" value
COMBAT_LOG_BOX_RENDER = (55, 368, 400, 388)   # in-game combat-log message strip
HP_BAR_COLUMN_RAW = (169, 900, 177, 1016)     # portrait mini HP bar, RAW retina pixels (narrow
                                               # column - see project notes)
HP_BAR_FULL_TOP_RAW = 905
HP_BAR_BOTTOM_RAW = 1013
TURN_BASED_ICON_BOX_RAW = (28, 968, 62, 1012)  # best-effort only, see module docstring
GOLD_TEXT_BOX_RENDER = (232, 2, 272, 19)      # top-bar gold digits (UIGame.cpp's
                                               # kMm8GoldTextLeftMargin -> text left edge x=235,
                                               # kMm8ScoreTextY=6), always on-screen (world/
                                               # house-interior/character-record share this HUD) -
                                               # calibrated against a live capture, see
                                               # project notes


def err(msg):
    print(f"ERROR: {msg}", file=sys.stderr)
    sys.exit(1)


def oe(*args, timeout=30):
    # `launch` backgrounds mm8.exe (nohup ... &) - a grandchild wine/wineserver process can end
    # up holding our own stdout/stderr pipe open even after oe-original.sh itself exits, which
    # deadlocks subprocess.run(capture_output=True) waiting for pipe EOF (finding).
    # Redirect to real temp files instead of a PIPE so a backgrounded grandchild has nothing of
    # ours left to hold open.
    import tempfile
    with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as errf:
        proc = subprocess.run(["bash", str(OE_ORIGINAL), *[str(a) for a in args]],
                               stdout=out, stderr=errf, timeout=timeout)
        out.seek(0)
        errf.seek(0)
        stdout = out.read().decode()
        stderr = errf.read().decode()
    if proc.returncode != 0:
        err(f"oe-original.sh {' '.join(str(a) for a in args)} failed: {stderr.strip()}")
    return stdout.strip()


def shot(out_path):
    oe("shot", out_path)
    from PIL import Image
    return Image.open(out_path).convert("RGB")


def render_to_raw_box(x0, y0, x1, y1):
    return (x0 * 2, (y0 + CHROME_RENDER_PX) * 2, x1 * 2, (y1 + CHROME_RENDER_PX) * 2)


# --- pre-flight: load + validate every requested scenario, refuse fork-only verbs ----------

def find_scenario_file(scenario_id):
    for path in sorted(SCENARIOS_DIR.rglob("*.yaml")):
        if path.parent.name == "example":
            continue
        if path.stem == scenario_id:
            return path
    err(f"no scenario file found for id '{scenario_id}' under {SCENARIOS_DIR}")


def load_and_check_scenario(scenario_id):
    path = find_scenario_file(scenario_id)
    subprocess.run([sys.executable, str(VALIDATE_SCENARIO), str(path)], check=True,
                    capture_output=True)  # raises CalledProcessError -> non-zero exit, by design
    scenario = yaml.safe_load(path.read_text())

    if scenario.get("backend") == "fork-only":
        err(f"scenario '{scenario_id}' is backend: fork-only - it has no original-side "
            f"recording by construction (tools/comparison-harness/docs/game-explorer-scenario-format.md); this "
            f"executor refuses to run it.")
    for step in scenario["steps"]:
        verb = step["do"]
        if VERB_REPLAY_CLASS.get(verb) != "blind-replayable":
            err(f"scenario '{scenario_id}' step '{verb}' is not blind-replayable "
                f"(VERB_REPLAY_CLASS={VERB_REPLAY_CLASS.get(verb)!r}) - this executor may only "
                f"replay the blind-replayable verb subset.")
    return scenario


# --- precondition ----------------------------------------------------------------------------

def count_numbered_slots_upto(slot):
    """How many save%03d.dod files (<= `slot`) currently exist in the live Saves dir - the Load
    Game list is empirically sorted by ascending slot number with Autosave always pinned first
    (live measurement), so this count fixes our target row deterministically without
    ever hardcoding a row position."""
    listing = oe("save-list")
    n = 0
    for m in re.finditer(r"save(\d{3})\.dod", listing):
        if int(m.group(1)) <= slot:
            n += 1
    return n


def apply_save_precondition(save_rel_path, from_escape_menu):
    fixture_name = Path(save_rel_path).stem
    src = SAVES_CORPUS / f"{fixture_name}.dod"
    if not src.is_file():
        err(f"precondition save '{save_rel_path}' not found at {src}")
    oe("save-restore-slot", fixture_name, RESERVED_SAVE_SLOT)

    if from_escape_menu:
        # Batch mode, 2nd+ scenario: we're still mid-game from the previous scenario, not
        # sitting at the main menu - open the in-game Escape pause menu first (an
        # earlier version skipped this and only "worked" by accident because both scenarios in
        # its own test batch happened to share the same fixture, so the reload was a no-op).
        oe("key", "escape")
        time.sleep(0.5)
        oe("click", *INGAME_ESC_LOAD_GAME)
    else:
        oe("click", MAIN_MENU_LOAD_GAME["cx"], MAIN_MENU_LOAD_GAME["cy"])
    time.sleep(1.0)

    row = 1 + count_numbered_slots_upto(RESERVED_SAVE_SLOT)
    if row > LOAD_LIST_MAX_VISIBLE_ROWS:
        err(f"reserved slot {RESERVED_SAVE_SLOT} would be list row {row}, beyond the "
            f"{LOAD_LIST_MAX_VISIBLE_ROWS} visible rows this executor can click without "
            f"scrolling - free up some low-numbered project data slots in the live Saves dir.")
    row_y = LOAD_LIST_ROW0_Y + (row - 1) * LOAD_LIST_ROW_DY
    oe("click", LOAD_LIST_ROW_X, round(row_y))
    time.sleep(0.3)
    oe("click", *LOAD_BUTTON)
    time.sleep(0.5)
    # NOTE (live finding): turn-based mode blocks key-hold movement
    # (project notes episodes 3-5) - toggling turn-based
    # here, before a scenario's own `move-to-actor`/`walk-to` step gets to run in real-time,
    # would silently defeat it. Leave turn-based OFF; the scenario's own `press-key RETURN` step
    # (see exec_press_key) does the actual toggle, using the same rapid-fire safety recipe, at
    # the point the scenario's own step order says it should.
    return False  # turn_based is NOT on yet


def apply_new_game_precondition(needs_relaunch):
    """Start a new game with the default party: main menu -> New Game -> party creation -> OK.
    The game must be at the main menu, so a scenario that is not the first of a batch restarts it."""
    if needs_relaunch:
        oe("cleanup", timeout=20)
        oe("launch", timeout=60)
        time.sleep(MAIN_MENU_READY_SECS)
    oe("click", MAIN_MENU_NEW_GAME["cx"], MAIN_MENU_NEW_GAME["cy"])
    time.sleep(2.0)
    oe("click", PARTY_CREATION_OK["cx"], PARTY_CREATION_OK["cy"])
    time.sleep(NEW_GAME_LOAD_SECS)


# --- do-verb execution -----------------------------------------------------------------------

def exec_press_key(step, ctx):
    key = step["key"]
    if key == "RETURN":
        if ctx["turn_based_on"]:
            print("  press-key RETURN: turn-based already on, toggling off")
            oe("key", "return")
            time.sleep(0.5)
            ctx["turn_based_on"] = False
            return
        # episode 6's own hard-won safety recipe: rapid-fire RETURN beats the real-time
        # death race a hostile-adjacent target can trigger right at the toggle
        # (project notes).
        for _ in range(8):
            oe("key", "return")
            time.sleep(0.3)
        time.sleep(0.5)
        ctx["turn_based_on"] = True
        return
    if key == "A":
        # A real player's own attack key may need a few presses to actually connect (turn-based
        # movement sub-stage, episode 6: "several more A presses ... closed the gap").
        # finding: MM8's "cheated death" resurrection can fully heal the party within
        # ~1s of a lethal hit, so a checkpoint captured only AFTER this whole retry loop finishes
        # can land on an already-healed frame and miss the transient wounded state entirely -
        # track the BEST evidence seen across every attempt (lowest HP fraction observed, first
        # real hit-message frame) in ctx["combat_evidence"] so the checkpoint can use it even if
        # the party has since recovered.
        evidence = ctx.setdefault("combat_evidence", {"min_hp_bar_fraction": None,
                                                        "combat_log": None, "image": None})
        for attempt in range(30):
            oe("key", "a")
            for wait in (0.3, 0.3, 0.4):
                time.sleep(wait)
                img = shot("/tmp/oe-replay-attack-check.png")
                frac = hp_bar_fraction(img)
                if evidence["min_hp_bar_fraction"] is None or frac < evidence["min_hp_bar_fraction"]:
                    evidence["min_hp_bar_fraction"] = frac
                    evidence["image"] = img.copy()
                log = ocr_combat_log(img)
                if is_hit_message(log) and evidence["combat_log"] is None:
                    evidence["combat_log"] = log
                    evidence["image"] = img.copy()
                if evidence["combat_log"] is not None:
                    return
        return
    if len(key) == 1 and key.isalpha():
        oe("key", key.lower())
        time.sleep(0.3)
        return
    err(f"press-key key '{key}' not supported by this executor yet")


def exec_click_ui(step, ctx):
    target = step["target"]
    for section in HITBOXES.values():
        if target in section:
            box = section[target]
            oe("click", box["cx"], box["cy"])
            time.sleep(0.5)
            return
    err(f"click-ui target '{target}' has no known hitbox in game-explorer-hitboxes.json")


def exec_move_to_actor(step, ctx):
    # This executor is blind (screen-only) - it has no world-position ground truth the way the
    # fork's own execMoveToActor does (GameTests_ScenarioReplay.cpp), so it cannot aim a forward
    # hold at the tracked actor or re-align per-frame. measured this live: an undirected
    # `key-hold UP` burst is as likely to turn the party AWAY from the target as toward it (the
    # party's facing at load isn't guaranteed to already point at the hostile), which is worse
    # than doing nothing for this fixture. Real players don't blind-hold either - episode 6's own
    # account closed the gap via repeated attack-key presses, which also step the character
    # toward a not-yet-adjacent target as part of the attack animation (project notes
    # episodes/project notes) - so this verb is a deliberate
    # no-op here, and the actual approach happens inside `press-key A`'s own retry loop below.
    pass


def exec_walk_to(step, ctx):
    route_path = Path(resolve(step["route"]))
    if not route_path.is_file():
        err(f"walk-to route '{step['route']}' not found - this executor needs the recorded "
            f"route file (project notes, format) to replay it blind.")
    route = json.loads(route_path.read_text())
    for action in route["steps"]:
        kind = action["action"]
        if kind == "key-hold":
            oe("key-hold", action["key"], action["seconds"])
            time.sleep(0.3)
        elif kind == "incidental-dialog":
            dismiss = action.get("dismiss", {})
            if dismiss.get("action") == "click-ui":
                exec_click_ui({"target": dismiss["target"]}, ctx)
            else:
                oe("key", "escape")
                time.sleep(0.3)
        else:
            err(f"walk-to route action '{kind}' not supported by this executor yet")


def exec_step(step, ctx):
    verb = step["do"]
    print(f"  step: {step}")
    if verb == "press-key":
        exec_press_key(step, ctx)
    elif verb == "click-ui":
        exec_click_ui(step, ctx)
    elif verb == "move-to-actor":
        exec_move_to_actor(step, ctx)
    elif verb == "walk-to":
        exec_walk_to(step, ctx)
    else:
        err(f"do-verb '{verb}' not supported by this executor yet (click-world needs a "
            f"set-of-marks/VLM-captured coordinate this non-interactive executor doesn't have - "
            f"project notes)")


# --- CV/OCR fact extraction -------------------------------------------------------------------

def ocr_digits_slash(image, render_box):
    import numpy as np
    import pytesseract
    from PIL import Image as PILImage
    raw_box = render_to_raw_box(*render_box)
    crop = image.crop(raw_box).resize(
        ((raw_box[2] - raw_box[0]) * 2, (raw_box[3] - raw_box[1]) * 2), PILImage.LANCZOS)
    gray = crop.convert("L")
    arr = np.asarray(gray).astype(np.int32)
    bw = PILImage.fromarray(np.where(arr > 120, 255, 0).astype(np.uint8))
    txt = pytesseract.image_to_string(
        bw, config="--psm 7 -c tessedit_char_whitelist=0123456789/")
    m = re.search(r"(\d+)\s*/\s*(\d+)", txt)
    return f"{m.group(1)}/{m.group(2)}" if m else None


def ocr_digits(image, render_box):
    """Same recipe as `ocr_digits_slash` minus the '/' - a plain integer readout (
    top-bar gold digits)."""
    import numpy as np
    import pytesseract
    from PIL import Image as PILImage
    raw_box = render_to_raw_box(*render_box)
    crop = image.crop(raw_box).resize(
        ((raw_box[2] - raw_box[0]) * 2, (raw_box[3] - raw_box[1]) * 2), PILImage.LANCZOS)
    gray = crop.convert("L")
    arr = np.asarray(gray).astype(np.int32)
    # threshold 150, not `ocr_digits_slash`'s 120 - the gold digits sit on a lighter,
    # noisier HUD backdrop (icon-strip texture, not the character-record dialog's flat panel), so
    # 120 let background texture through as false digit strokes (empirically: it corrupted a real
    # "200" into a misread "0" - see project notes's calibration).
    bw = PILImage.fromarray(np.where(arr > 150, 255, 0).astype(np.uint8))
    txt = pytesseract.image_to_string(bw, config="--psm 7 -c tessedit_char_whitelist=0123456789")
    m = re.search(r"(\d+)", txt)
    return int(m.group(1)) if m else None


def ocr_combat_log(image):
    import pytesseract
    from PIL import Image as PILImage
    raw_box = render_to_raw_box(*COMBAT_LOG_BOX_RENDER)
    crop = image.crop(raw_box).resize(
        ((raw_box[2] - raw_box[0]) * 2, (raw_box[3] - raw_box[1]) * 2), PILImage.LANCZOS)
    txt = pytesseract.image_to_string(crop).strip()
    return txt or None


def is_hit_message(text):
    """MM8 reuses the same bottom message strip for BOTH a target-identify name label (e.g.
    'Buccaneer') and a real attack-resolution line ('X hits Y for N damage') - found
    the identify label alone is not evidence of a landed hit, so callers waiting for a real
    combat event must check this, not just "OCR found some text"."""
    if not text:
        return False
    t = text.lower()
    return "hit" in t or "damage" in t or "misse" in t


def hp_bar_fraction(image):
    """Portrait mini HP bar fill fraction - reads from the SAME frame a combat-log capture uses
    (no extra navigation/latency, unlike character-record OCR), so it can catch a transient
    mid-combat HP dip that a slower character-record round-trip would miss (finding:
    MM8's "cheated death" resurrection can fully heal the party within ~1s of a lethal hit)."""
    import numpy as np
    x0, y0, x1, y1 = HP_BAR_COLUMN_RAW
    arr = np.asarray(image.crop((x0, y0, x1, y1)))
    r, g, b = arr[:, :, 0].astype(int), arr[:, :, 1].astype(int), arr[:, :, 2].astype(int)
    filled = ((g > 100) | (r > 100)) & (b < 120) & ((g > b) | (r > b))
    ys, _ = np.where(filled)
    if len(ys) == 0:
        return 0.0
    fill_top = ys.min() + y0
    frac = (HP_BAR_BOTTOM_RAW - fill_top) / (HP_BAR_BOTTOM_RAW - HP_BAR_FULL_TOP_RAW)
    return round(max(0.0, min(1.0, frac)), 3)


def turn_based_icon_present(image):
    """Best-effort CV check only - see module docstring and
    project notes MM8's turn-based overlay has several
    icon graphics (wait/movement/attack sub-states) that are not all this same color, and the
    same screen slot shows an unrelated decorative gem icon outside combat too. Do not treat this
    as an authoritative turn-based boolean - `turn_based` in facts.json below is the executor's
    OWN tracked state (it drove the toggle), this is only a transparency cross-check."""
    import numpy as np
    x0, y0, x1, y1 = TURN_BASED_ICON_BOX_RAW
    arr = np.asarray(image.crop((x0, y0, x1, y1)))
    r, g, b = arr[:, :, 0].astype(int), arr[:, :, 1].astype(int), arr[:, :, 2].astype(int)
    gold = (r > 140) & (g > 100) & (b < 120)
    return bool(gold.sum() > 20)


def extract_checkpoint_facts(image, ctx):
    evidence = ctx.get("combat_evidence")
    # Prefer the BEST evidence seen during this checkpoint's own attack retries (a
    # fresh capture taken only now can land after MM8's "cheated death" resurrection has already
    # healed the party back up, silently erasing the real wounded moment).
    hp_fraction_now = hp_bar_fraction(image)
    if evidence is not None and evidence["min_hp_bar_fraction"] is not None:
        hp_fraction = min(hp_fraction_now, evidence["min_hp_bar_fraction"])
    else:
        hp_fraction = hp_fraction_now
    combat_log = (evidence["combat_log"] if evidence else None) or ocr_combat_log(image)

    facts = {
        "turn_based": ctx["turn_based_on"],
        "turn_based_icon_cv": turn_based_icon_present(image),
        "hp_bar_fraction": hp_fraction,
        "combat_log": combat_log,
    }
    hp_text = ocr_digits_slash(image, HP_TEXT_BOX_RENDER)
    if hp_text is not None:
        facts["hp_text"] = hp_text
    # (save-load rung): the top-bar gold digits are on-screen in every non-combat
    # checkpoint too (world/house-interior/character-record share this HUD, UIGame.cpp), unlike
    # the combat-only facts above - best-effort like the other OCR reads here, so a miss is
    # `None` (fact omitted), not a hard error.
    gold_text = ocr_digits(image, GOLD_TEXT_BOX_RENDER)
    if gold_text is not None:
        facts["gold"] = gold_text
    if ctx.get("hp_bar_fraction_baseline") is not None:
        facts["party_hp_decreased"] = facts["hp_bar_fraction"] < ctx["hp_bar_fraction_baseline"]
    # numpy bool_/float64 aren't JSON-serializable - normalize to native Python types.
    return {k: (v.item() if hasattr(v, "item") else v) for k, v in facts.items()}


# --- one scenario --------------------------------------------------------------------------

def capture_baseline(ctx):
    """Best-effort baseline HP reading right after the precondition loads, before any combat
    input - cheap (character-record has no time pressure here) and gives party_hp_decreased a
    real comparison point."""
    oe("click", *CHARACTER_1_HITBOX)
    time.sleep(0.4)
    from PIL import Image as PILImage
    img = shot("/tmp/oe-replay-baseline.png")
    ctx["hp_text_baseline"] = ocr_digits_slash(img, HP_TEXT_BOX_RENDER)
    oe("click", *CHARACTER_RECORD_EXIT_BUTTON)
    time.sleep(0.3)
    img2 = shot("/tmp/oe-replay-baseline2.png")
    ctx["hp_bar_fraction_baseline"] = hp_bar_fraction(img2)


def run_scenario(scenario_id, out_dir, from_escape_menu):
    scenario = load_and_check_scenario(scenario_id)
    print(f"=== {scenario_id} ===")

    precondition = scenario["precondition"]
    ctx = {"turn_based_on": False}
    if "save" in precondition:
        ctx["turn_based_on"] = apply_save_precondition(precondition["save"], from_escape_menu)
    elif "new-game-default-char" in precondition:
        apply_new_game_precondition(from_escape_menu)
    else:
        err(f"scenario '{scenario_id}' precondition {precondition!r} is not supported "
            f"(want 'save:' or 'new-game-default-char:').")
    capture_baseline(ctx)

    scenario_dir = out_dir / scenario_id
    scenario_dir.mkdir(parents=True, exist_ok=True)
    facts_by_checkpoint = {}

    checkpoints_by_step = {}
    for cp in scenario["checkpoints"]:
        m = re.fullmatch(r"step-(\d+)", cp["at"])
        checkpoints_by_step.setdefault(int(m.group(1)), []).append(cp)

    for i, step in enumerate(scenario["steps"], start=1):
        ctx.pop("combat_evidence", None)
        exec_step(step, ctx)
        for cp in checkpoints_by_step.get(i, []):
            checkpoint_id = f"step{i}"
            png_path = scenario_dir / f"{checkpoint_id}.png"
            evidence = ctx.get("combat_evidence")
            if evidence and evidence["image"] is not None:
                # The best-evidence frame captured during this step's own attack retries beats a
                # fresh capture taken only now (see extract_checkpoint_facts's own comment).
                evidence["image"].save(png_path)
                img = evidence["image"]
            else:
                img = shot(str(png_path))
            facts = extract_checkpoint_facts(img, ctx)
            facts_by_checkpoint[checkpoint_id] = facts
            print(f"  checkpoint {checkpoint_id}: {facts}")

    (scenario_dir / "facts.json").write_text(json.dumps(facts_by_checkpoint, indent=2) + "\n")
    print(f"wrote {scenario_dir / 'facts.json'}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenario_ids", nargs="+")
    parser.add_argument("--out-dir", default=str(CANON_DIR))
    args = parser.parse_args()

    # Pre-flight: validate + refuse fork-only verbs for EVERY requested scenario before
    # launching anything at all (a batch shouldn't partially run if one entry is invalid).
    scenarios = [load_and_check_scenario(sid) for sid in args.scenario_ids]
    # fail fast if this session cannot capture pixels at all (e.g. a bare-launchd
    # lineage with no Screen Recording TCC grant) instead of launching Whisky and only
    # discovering it at the first baseline shot, minutes in. oe() raises on non-zero exit.
    oe("capture-probe", timeout=15)
    print(f"pre-flight OK for {len(scenarios)} scenario(s): {args.scenario_ids}")

    oe("launch", timeout=60)
    time.sleep(MAIN_MENU_READY_SECS)  # NoIntro-patched mm8.ini: the menu is interactive ~20s after the window appears
    try:
        for i, scenario_id in enumerate(args.scenario_ids):
            # Only the FIRST scenario in a batch starts at the main menu (right after launch);
            # every scenario after it is still mid-game from the previous one.
            run_scenario(scenario_id, Path(args.out_dir), from_escape_menu=(i > 0))
    finally:
        oe("cleanup", timeout=20)


if __name__ == "__main__":
    main()
