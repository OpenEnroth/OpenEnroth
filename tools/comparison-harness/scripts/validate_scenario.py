#!/usr/bin/env python3
"""Validate a Game Explorer scenario YAML file against the schema documented in
tools/comparison-harness/docs/game-explorer-scenario-format.md. Presence-of-required-keys only — no verb-specific
field checks, no schema library. Makes children 4/5's self-verify mechanical.

Usage: python3 tools/comparison-harness/scripts/validate_scenario.py <scenario.yaml>
"""

import os
import sys

import yaml

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "game-explorer"))
import metamorphic_common  # noqa: E402  (shared checkpoint-id/arith-expr helpers)

STEP_REQUIRED_FIELDS = {
    "walk-to": ("target", "route"),
    "walk-toward": ("target",),  # place/actor name or explicit x/y - optional reach/
                                 # max_ticks/event_radius aren't required (documented defaults).
    "walk-via": ("x1", "y1", "x2", "y2"),  # the first 2 of 2-4 flat xN/yN waypoint pairs
                                            # (x3/y3/x4/y4 optional); optional reach/max_ticks share
                                            # walk-toward's own documented defaults, applied per leg.
    "go-to": ("target",),  # steward 2026-09-09: `execGoTo` - the whole-journey verb the quest-loop's
                           # own ALLOWED_ACTIONS now offers in place of walk-route/walk-toward/
                           # walk-via (state_card.py); optional x/y/z (with target "xy"), reach,
                           # max_game_minutes aren't required (documented defaults). NOTE: `walk-route`
                           # itself (`execWalkRoute`, also a real do-verb) was found MISSING from this
                           # table entirely while adding this row - a pre-existing drift, same class
                           # this file's own `encounter-enemy`/heal-and-cure comments already document
                           # elsewhere, out of this ticket's scope to fix.
    "attack": ("target", "max_ticks"),  # actor name or nearby[].index; max_ticks is
                                        # required (no default - see execAttack's own comment).
    "hunt-set": ("ids",),  # comma list of monster ids; kills every live actor of them on this map.
    "click-world": ("mark",),
    "click-ui": ("target",),
    "dialog-choice": ("index",),
    "press-key": ("key",),
    "turn-based": ("mode",),  # on|off. The Enter toggle, pressed only when the mode isn't already `mode`.
    "jump": ("facing",),  # bearing degrees (0 = +X, 90 = +Y); optional ticks (1..60, default 12).
    "encounter-enemy": ("monster",),  # added this do-verb; this table was never updated for it.
    "move-to-actor": (),  # no fields - approaches whatever `trackNearestHostileIfAny`/
                          # `encounter-enemy`/`setup: spawn` already tracked as ctx.combatEnemy.
    "use-door": ("to",),  # destination map's display name (matches the `location` fact).
    "teleport-map": ("to",),  # destination map's display name, no real door required.
    "raid-clear": ("species",),  # monster species name prefix (e.g. "Dire Wolf") - kills
                                  # every live actor of that species on the current map.
    "open-chest": ("chest_id",),  # vChests[] index on the current map.
    "trigger-door": ("door_id",),  # BLVDoor::doorId on the current map.
    "speak-npc": (),  # at least one of 'npc' (NPC's display name, resolved via
                      # pNPCStats->pNPCData) or 'species' (a promoted crowd peasant's
                      # monster species name, resolved via pActors instead - see execSpeakNpc).
    "set-qbit": ("value",),  # the quest-bit number to set.
    "give-item": ("item",),  # item's display name (resolved via pItemTable->items).
    "arrange-inventory": (),  # optional `character` and `fit` (item id/name or `held`); repacks one backpack so a w x h rectangle is free.
    "pass-item": ("from", "item", "to"),  # `from`/`to` are party slots or roster names, `item` an item id or name. Moves one backpack item.
    "drop-item": ("member", "item"),  # `member` a party slot or roster name, `item` an item id or name. Drops one backpack item in the world.
    "equip-item": ("slot",),  # equipment slot name (execEquipItem's own minimal by-name map, currently just "armour"); picks the item itself (cheapest RARITY_COMMON of the matching type) at replay time, so there's no item field.
    "click-doll": ("slot",),  # equipment slot name (execClickDoll's own minimal by-name map, currently just "armour", same as equip-item); clicks a computed opaque pixel of that slot's own DrawMm8Doll layer, no item field needed for the same reason as equip-item.
    "buy-item": ("index",),  # shop slot index (0-based) in the currently active buy dialogue's item array. extended this to a combined magic guild's 12-slot spellbook shelf too.
    "sell-item": ("item",),  # item's display name (or numeric id, resolveItemIdByName) to sell back.
    "grant-guild-membership": ("guild",),  # guild name (execGrantGuildMembership's own minimal by-name map, currently just "elements").
    "deposit-bank-gold": ("sum",),  # gold amount to move from party gold into the bank.
    "withdraw-bank-gold": ("sum",),  # gold amount to move from the bank back into party gold.
    "save-game": (),  # no fields - saves current state, stashed for a later load-game step.
    "load-game": (),  # no fields - loads the blob a prior save-game step produced.
    "buy-spellbook": ("item",),  # spellbook item's display name (or numeric id) to buy.
    "learn-spell": ("item",),  # spellbook item's display name (or numeric id) to read/attempt-learn.
    "use-item": ("item",),  # potion/scroll display name (or numeric id) to drink/read from the active member's pack.
    "train-skill": ("skill",),  # magic school skill's name (execTrainSkill's own minimal by-name map).
    "train-level": ("member",),  # 1-based party slot of the active member the hall trains.
    "spend-skill-points": ("member", "skill", "ranks"),  # 1-based party slot, skill's localized name, rank count.
    "cast-spell": ("spell",),  # numeric SpellId to cast at the tracked target (ctx.combatEnemy).
    "advance-time": (),  # at least one of 'hours'/'minutes'/'days' (not a single fixed field name).
    "open-spellbook": (),  # optional 'page' (school name); no required field.
    "ui-msg": ("msg",),  # numeric UIMSG_* id or enum name; optional 'param1'/'param2'.
    "arcomage-play": (),  # no fields - wins one Arcomage game in the open tavern house window (needs the deck, item 651).
}

# (epic #2): every verb is either "blind-replayable" (lowers to the same real
# key/mouse events the original-replay executor - #3 - can also send) or "fork-only" (uses
# an EngineController shortcut with no original-side equivalent, e.g. a direct monster spawn). The
# parity executor must only ever drive the blind-replayable subset - see
# tools/comparison-harness/docs/game-explorer-scenario-format.md's "do verbs" table for the per-verb rationale.
VERB_REPLAY_CLASS = {
    "walk-to": "blind-replayable",
    # the whole point is handing control back to an agent loop mid-journey at the first
    # engine event - no real player analogue exists for that, so unlike `walk-to` this is fork-only.
    "walk-toward": "fork-only",
    # same reasoning as `walk-toward` above (the corridor-changed early-return has no
    # real-player analogue either), plus the multi-waypoint field grammar itself is fork-only vocabulary.
    "walk-via": "fork-only",
    # steward 2026-09-09: a real player CAN always walk/ride/climb/open a door to anywhere `go-to`
    # goes - the same "a real player could always walk there" reasoning `walk-to` above is tagged
    # on, which `go-to` is the direct successor of (one call, the whole journey, no mid-journey
    # hand-back to the caller - unlike `walk-toward`/`walk-via`/`walk-route`, none of which this
    # table classifies as blind-replayable). NOTE: the task that added this row was told to match
    # `walk-route`'s own class, but `walk-route` has NO entry in this table at all (the very drift
    # this row's own `STEP_REQUIRED_FIELDS` comment names) - `walk-to` is used instead as the
    # closest real entry with the same "whole journey, one call" shape.
    "go-to": "blind-replayable",
    # real `press-key A` input at a resolved live actor - a real player could do exactly
    # this, but the harness has no world-to-screen "which actor is under this pixel" pick yet (same
    # tooling-gap-not-taxonomy-gap distinction `buy-item`/`click-doll` already document), and the
    # `nearby[].index` fallback (a raw pActors slot id) has no real-player analogue at all.
    "attack": "fork-only",
    "hunt-set": "fork-only",
    "click-world": "blind-replayable",
    "click-ui": "blind-replayable",
    "dialog-choice": "blind-replayable",
    "press-key": "blind-replayable",
    "turn-based": "blind-replayable",
    "jump": "blind-replayable",  # KEY_UP + KEY_X held together, real input only
    "move-to-actor": "blind-replayable",
    "encounter-enemy": "fork-only",
    # a real player CAN always walk through a real door in the original (same "the
    # action itself is ordinary, only the fork's own shortcut is not" reasoning as click-world's
    # house-entry mapping) - the fork just substitutes a direct `teleportTo` for the literal 3D
    # walk (no world-to-screen/BModel-trigger simulation exists yet, see the do-verb table below).
    "use-door": "blind-replayable",
    # unlike `use-door`, these substitute a direct `Chest::open`/`switchDoorAnimation`
    # engine call for the 3D action (no world-to-screen chest/lever click exists on the fork, and
    # `teleport-map` skips real dungeon travel entirely, own out-of-scope rung) - the
    # parity executor has no equivalent for any of the three, so all three are fork-only.
    "teleport-map": "fork-only",
    "open-chest": "fork-only",
    "trigger-door": "fork-only",
    # kills every live actor of a named species on the current map directly via
    # `Actor::Die` - a real player has no way to force-kill a whole raid roster in one action (they
    # fight each actor individually), so there's no blind-replayable equivalent; the KILL itself
    # still runs through the engine's own real death path, just skipping the fight.
    "raid-clear": "fork-only",
    # both bypass a real trigger/state mechanism with no original-side equivalent - see
    # scenarios/quest/rohtnax-find-isthric.yaml's own header comment for why (no proven NPC-
    # dialogue proximity/timer trigger for these NPCs, and a separately filed engine bug blocking
    # the real "find Isthric" event) - the parity executor must never attempt either.
    "speak-npc": "fork-only",
    "set-qbit": "fork-only",
    # adds directly to the active character's `CharacterInventory` (`EngineController`
    # shortcut) - a real player would pick the item up in the world, which the fork has no
    # world-to-screen/pickup simulation for yet (same reasoning as `open-chest`/`teleport-map`).
    "give-item": "fork-only",
    # `Character::inventory.equip` is an `EngineController` shortcut around a real
    # player's in-game click-to-wear action (no world-to-screen doll/inventory drag-and-drop
    # simulation exists on the fork yet, same reasoning as `give-item` above).
    "equip-item": "fork-only",
    # moves items between backpack cells (a player's drag); no inventory-grid drag simulation on the original side.
    "arrange-inventory": "fork-only",
    # moves backpack items between members and drops one in the world. No drag-and-drop inventory simulation exists on the original side.
    "pass-item": "fork-only",
    "drop-item": "fork-only",
    # sends a REAL simulated mouse click at a computed pixel the production
    # `equipmentHitMap`/`pCharacterScreen_DollBtn` hit-test would also agree with - a real player
    # could click there too, same "blind-replayable via a computed coordinate" idiom `buy-item`/
    # `sell-item` above already use (the original-side executor has no doll-pixel OCR built yet,
    # same "tooling gap, not a taxonomy gap" distinction as those two).
    "click-doll": "blind-replayable",
    # both send a REAL simulated mouse click at the exact pixel the production buy/sell
    # handler's own hit-test math (Shops.cpp) expects - a real player could click there too, same
    # "blind-replayable via a computed coordinate" idiom `click-ui`'s `pBtn_ExitCancel` case
    # already uses - so these are blind-replayable, not a shortcut, even though the original-side
    # executor has no shop pixel-layout OCR built yet (same "tooling gap, not a taxonomy gap"
    # distinction `click-world`/`dialog-choice` already established for `travel`).
    "buy-item": "blind-replayable",
    "sell-item": "blind-replayable",
    # same Class 1 fork-only shortcut idiom as `set-qbit`/`give-item` above - the real
    # award-grant call it makes (`Character::SetVariable(VAR_Award, ...)`) is production code, but
    # the NPC guild-join dialogue/gold-payment leading up to it (out of this rung's scope) has no
    # do-verb, so there's no real click sequence for the parity executor to mirror.
    "grant-guild-membership": "fork-only",
    # substitute a direct `Party::TakeGold`/`AddBankGold`/`TakeBankGold`/`AddGold` call
    # for the real Bank dialogue's numeric keyboard-text-input entry - no do-verb can drive
    # `Io::KeyboardInputHandler::StartTextInput`/`ProcessTextInput` yet (unlike `buy-item`/
    # `sell-item`, which click a computed pixel), so these stay fork-only.
    "deposit-bank-gold": "fork-only",
    "withdraw-bank-gold": "fork-only",
    # `save-game` calls `EngineController::saveGame()` directly, bypassing any menu (no
    # click sequence for the parity executor to mirror); `load-game` DOES drive the real Load Game
    # menu UI internally, but both stay fork-only as a pair - a real player never types a Blob,
    # they'd pick a save slot, which this verb doesn't model.
    "save-game": "fork-only",
    "load-game": "fork-only",
    # unlike `buy-item`/`sell-item`, these are `EngineController` shortcuts with no real
    # click at all - the magic guild they'd click through doesn't work yet (a real, filed
    # divergence, see scenarios/magic/learn-spell-at-guild.yaml's own header comment), so there's
    # no production screen to send a real click to.
    "buy-spellbook": "fork-only",
    "learn-spell": "fork-only",
    "use-item": "fork-only",  # drives Character::useItem directly, like learn-spell.
    "train-skill": "fork-only",
    "train-level": "fork-only",  # drives the hall's own dialogue, like train-skill drives its shop's.
    "spend-skill-points": "fork-only",  # applies UIMSG_SkillUp's cost and cap directly, like train-skill.
    # the spellbook button clicks (`Game_CastSpell`/`SpellBook_School*`/`SpellBook_Spell*`)
    # are real production buttons a player could click too, but resolving a targeted damage spell's
    # actor target needs a real mouse raycast into the 3D viewport (`Engine::PickMouseTarget`) -
    # no do-verb/parity executor has a world-to-screen click for that yet (same class of gap as
    # `click-world`'s own 3D-picking limitation), so this stays fork-only like every other verb in
    # this scenario's own `backend: fork-only`.
    "cast-spell": "fork-only",
    # directly bumps `pParty->playing_time` (`EngineController`/driver shortcut) -
    # a real player can't force game-clock time forward except by resting/waiting it out for real,
    # which this rung's own "construct the observation window, never idle-wait" rule
    # forbids, so there's no blind-replayable equivalent.
    "advance-time": "fork-only",
    # presses only real production buttons (`Game_CastSpell`/`SpellBook_School*`), the
    # same ones `cast-spell` itself presses on its way in - unlike `cast-spell`, this never needs
    # a 3D-viewport raycast target, so there's no reason to shortcut it.
    "open-spellbook": "blind-replayable",
    # posts a UIMSG_* message directly through the engine's own message queue - no
    # do-verb on the original-side executor can post a raw engine message (only real key/mouse
    # events), so this stays fork-only even though the ids themselves are proven byte-identical to
    # the retail original's own scheme.
    "ui-msg": "fork-only",
    # plays through real key events only (RIGHT/SPACE/CTRL), but the policy reads engine game state no original-side
    # executor can see, so it stays fork-only.
    "arcomage-play": "fork-only",
}

assert VERB_REPLAY_CLASS.keys() == STEP_REQUIRED_FIELDS.keys(), (
    "VERB_REPLAY_CLASS and STEP_REQUIRED_FIELDS have drifted out of sync - every do-verb needs both "
    "a required-fields entry and a blind-replayable/fork-only tag."
)

# (Class 1 fork-only deterministic setup, tools/comparison-harness/docs/game-explorer-scenario-format.md's
# "fork-only vs parity" section). `setup:` ops have no `do` key (they aren't in-game actions),
# so they get their own required-fields table instead of reusing STEP_REQUIRED_FIELDS.
SETUP_REQUIRED_FIELDS = {
    "seed_rng": (),  # scalar op: the whole value is the seed, no sub-fields to check.
    "spawn": ("monster",),
    "grant_xp": (),  # scalar op: the whole value is the XP amount, no sub-fields to check.
    "grant_gold": (),  # scalar op, same shape as grant_xp - the whole value is the gold amount.
    "use_door": ("to",),  # same destination-map lookup as the `use-door` step verb.
    "set_class": (),  # scalar op, same shape as grant_xp/grant_gold - the whole value is the class name.
    "learn_spell": (),  # scalar op, same shape as grant_xp/grant_gold - the whole value is the numeric SpellId.
    "grant_sp": (),  # scalar op, same shape as grant_xp - the whole value is the mana amount.
    # found this table had drifted: scenarios/magic/heal-and-cure-party-member.yaml uses
    # both ops below (real corpus, not a new addition) but neither was ever added here, so the
    # scenario has been failing this validator all along - same "do-verb added, table not updated"
    # drift STEP_REQUIRED_FIELDS' own encounter-enemy comment already documents, this time on the
    # setup side.
    "damage_to_hp": (),  # scalar op, same shape as grant_xp - the whole value is the target HP.
    "apply_condition": (),  # scalar op, same shape as set_class - the whole value is the condition name.
    "disable_auto_fight": (),  # scalar op, same shape as set_class - the whole value is "true"/"1".
    "survivable_hp": (),  # scalar op, the whole value is the per-member MAX hp (1..100000000).
    "set_qbit": (),  # scalar op, same shape as grant_xp - the whole value is the quest bit number.
}


def fail(msg):
    print(f"FAIL: {msg}", file=sys.stderr)
    sys.exit(1)


# (epic rung 2): the `metamorphic:` block declares cross-checkpoint self-check
# relations, evaluated by project tooling - see
# tools/comparison-harness/docs/game-explorer-scenario-format.md's own `metamorphic` section for the full schema.
METAMORPHIC_RELATION_KINDS = {"fields_equal", "arith"}


def validate_metamorphic(path, scenario, checkpoint_ids):
    relations = scenario.get("metamorphic")
    if relations is None:
        return
    if not isinstance(relations, list) or not relations:
        fail(f"{path}: 'metamorphic' must be a non-empty list")

    seen_ids = set()
    for i, rel in enumerate(relations, start=1):
        if not isinstance(rel, dict):
            fail(f"{path}: metamorphic[{i}] must be a mapping")

        rel_id = rel.get("id")
        if not rel_id or not isinstance(rel_id, str):
            fail(f"{path}: metamorphic[{i}] missing required non-empty 'id'")
        if rel_id in seen_ids:
            fail(f"{path}: metamorphic[{i}] duplicate relation id '{rel_id}'")
        seen_ids.add(rel_id)

        kind = rel.get("kind")
        if kind not in METAMORPHIC_RELATION_KINDS:
            fail(f"{path}: metamorphic[{i}] (id: {rel_id}) unknown relation kind '{kind}' "
                 f"(expected one of {sorted(METAMORPHIC_RELATION_KINDS)})")

        preserved_by = rel.get("preserved_by")
        if not isinstance(preserved_by, list) or not preserved_by:
            fail(f"{path}: metamorphic[{i}] (id: {rel_id}) missing required non-empty 'preserved_by'")

        tolerance = rel.get("tolerance", 0)
        if not isinstance(tolerance, (int, float)) or isinstance(tolerance, bool):
            fail(f"{path}: metamorphic[{i}] (id: {rel_id}) 'tolerance' must be numeric")

        if kind == "fields_equal":
            cps = rel.get("checkpoints")
            if not isinstance(cps, list) or len(cps) != 2:
                fail(f"{path}: metamorphic[{i}] (id: {rel_id}, kind: fields_equal) 'checkpoints' "
                     f"must be a list of exactly 2 checkpoint ids")
            for cp in cps:
                if cp not in checkpoint_ids:
                    fail(f"{path}: metamorphic[{i}] (id: {rel_id}) checkpoint id '{cp}' not "
                         f"present in checkpoints: (known: {sorted(checkpoint_ids)})")
            fields = rel.get("fields")
            if not isinstance(fields, list) or not fields:
                fail(f"{path}: metamorphic[{i}] (id: {rel_id}, kind: fields_equal) 'fields' must "
                     f"be a non-empty list")
        elif kind == "arith":
            expr = rel.get("expr")
            if not isinstance(expr, str) or not expr.strip():
                fail(f"{path}: metamorphic[{i}] (id: {rel_id}, kind: arith) missing required "
                     f"non-empty 'expr'")
            try:
                used_checkpoints = metamorphic_common.extract_checkpoint_ids(expr)
            except metamorphic_common.ArithError as e:
                fail(f"{path}: metamorphic[{i}] (id: {rel_id}) malformed 'expr': {e}")
            for cp in used_checkpoints:
                if cp not in checkpoint_ids:
                    fail(f"{path}: metamorphic[{i}] (id: {rel_id}) checkpoint id '{cp}' "
                         f"referenced in 'expr' not present in checkpoints: (known: "
                         f"{sorted(checkpoint_ids)})")


def validate(path):
    with open(path) as f:
        scenario = yaml.safe_load(f)

    if not isinstance(scenario, dict):
        fail(f"{path}: top level must be a mapping")

    for key in ("id", "precondition", "steps", "checkpoints"):
        if key not in scenario:
            fail(f"{path}: missing required top-level key '{key}'")

    # "backend" is optional; unset means the default "parity" (has a real original
    # recording). The only other recognized value is "fork-only" (no original recording exists -
    # see game-explorer-scenario-format.md). Anything else is a typo, not a new backend to add
    # silently.
    backend = scenario.get("backend")
    if backend is not None and backend != "fork-only":
        fail(f"{path}: unrecognized 'backend' value '{backend}' (only 'fork-only' or unset)")
    is_fork_only = backend == "fork-only"

    setup = scenario.get("setup")
    if setup is not None:
        if not is_fork_only:
            fail(f"{path}: 'setup' is only valid on a 'backend: fork-only' scenario")
        if not isinstance(setup, list) or not setup:
            fail(f"{path}: 'setup' must be a non-empty list")
        for i, op in enumerate(setup, start=1):
            if not isinstance(op, dict) or len(op) != 1:
                fail(f"{path}: setup[{i}] must be a single-key mapping, e.g. '{{ seed_rng: 123 }}'")
            (kind, value), = op.items()
            if kind not in SETUP_REQUIRED_FIELDS:
                fail(f"{path}: setup[{i}] unknown op '{kind}' (see game-explorer-scenario-format.md)")
            for field in SETUP_REQUIRED_FIELDS[kind]:
                if not isinstance(value, dict) or field not in value:
                    fail(f"{path}: setup[{i}] (op: {kind}) missing required field '{field}'")

    precondition = scenario["precondition"]
    if not isinstance(precondition, dict) or not precondition:
        fail(f"{path}: 'precondition' must be a non-empty mapping")
    if not ({"save"} & precondition.keys() or {"new-game-default-char"} & precondition.keys()):
        fail(f"{path}: 'precondition' must set 'save' or 'new-game-default-char'")

    steps = scenario["steps"]
    if not isinstance(steps, list) or not steps:
        fail(f"{path}: 'steps' must be a non-empty list")
    for i, step in enumerate(steps, start=1):
        if "do" not in step:
            fail(f"{path}: steps[{i}] missing required key 'do'")
        verb = step["do"]
        if verb not in STEP_REQUIRED_FIELDS:
            fail(f"{path}: steps[{i}] unknown do-verb '{verb}' (see game-explorer-scenario-format.md)")
        for field in STEP_REQUIRED_FIELDS[verb]:
            if field not in step:
                fail(f"{path}: steps[{i}] (do: {verb}) missing required field '{field}'")

    checkpoints = scenario["checkpoints"]
    if not isinstance(checkpoints, list) or not checkpoints:
        fail(f"{path}: 'checkpoints' must be a non-empty list")
    # a fork-only scenario has no original recording, so its checkpoints have nothing
    # to set 'screenshot' to - 'facts' is what the verifier actually checks for these (see
    # verify_scenarios.py's backend handling). Parity scenarios keep 'screenshot' required.
    checkpoint_required_fields = ("at",) if is_fork_only else ("at", "screenshot")
    for i, checkpoint in enumerate(checkpoints, start=1):
        for field in checkpoint_required_fields:
            if field not in checkpoint:
                fail(f"{path}: checkpoints[{i}] missing required field '{field}'")
        if is_fork_only and "facts" not in checkpoint:
            fail(f"{path}: checkpoints[{i}] (fork-only) must declare 'facts' - it's the only thing verified")
        # re-open: a fork-only checkpoint that set 'screenshot: true' (meant as an
        # archive-a-frame flag) crashed project tooling, which scans every
        # checkpoint's 'screenshot' key expecting a canon/ path string. dumpCheckpoint() already
        # captures every checkpoint's PNG unconditionally regardless of this field, so
        # a fork-only scenario never needs to set it at all - enforce the convention this file's
        # own required-fields table already assumes.
        if is_fork_only and "screenshot" in checkpoint:
            fail(f"{path}: checkpoints[{i}] (fork-only) must not declare 'screenshot' - there is "
                 f"no canon recording to compare against, and every checkpoint's PNG is captured "
                 f"unconditionally regardless of this field")

    checkpoint_ids = {metamorphic_common.checkpoint_id_from_at(cp["at"]) for cp in checkpoints}
    validate_metamorphic(path, scenario, checkpoint_ids)

    print(f"OK: {path}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        fail("usage: validate_scenario.py <scenario.yaml>")
    validate(sys.argv[1])
