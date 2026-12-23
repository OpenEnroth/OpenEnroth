# Game Explorer — scenario file format

Status: FORMAT SPEC (2026-07-16), phase 1 of `game-explorer-design.md` (read that first — this
doc only formalizes its §2 "pivot artifact" into a checkable schema). No driver or executor
exists yet (children 3-5 of ); this doc + the example + the validator are the whole
deliverable of .

## What a scenario is

A **scenario** is one YAML file describing a reproducible game episode: a starting state
(`precondition`), an ordered list of in-game actions (`steps`), and a set of points along the
way where behavior is recorded/compared (`checkpoints`). Two backends consume the same file
(design doc §2): the **original backend** plays it under Whisky and *records* checkpoint
screenshots/facts into `canon/`; the **fork backend** replays it via `EngineController`
(`src/Engine/Components/Control/EngineController.h`) and *verifies* against that recorded
canon through the Visual Oracle pipeline (`visual-oracle-design.md`).

## File location

`scenarios/<area>/<name>.yaml`. `id` must equal `<name>` (the file's basename without
extension) — the fork backend and any future scenario-runner index scenarios by `id`, so a
mismatch is a bug, not a style nit.

## Top-level schema

```yaml
id: <string>                    # required, kebab-case, == file basename
backend: fork-only              # optional — see "backend: parity vs fork-only" below
precondition: { ... }           # required, exactly one of the two shapes below
setup: [ ... ]                  # optional, only valid when backend is fork-only
steps: [ ... ]                  # required, list, >= 1 entries
checkpoints: [ ... ]            # required, list, >= 1 entries
```

## `backend`: parity vs fork-only

Every scenario file falls into exactly one of two classes (surfaced by stuck live
combat episode — see that ticket's stuck-report for the motivating incident):

- **`parity`** (the default — `backend` unset). This scenario has, or will have, a real
  recording from the live original under Whisky (`canon/` screenshots + inline `facts`). It
  proves the fork *matches the original*. `verify_scenarios.py` diffs it against that canon:
  facts verbatim + Visual Oracle S2/S3. Every scenario in this doc before is `parity`.
- **`backend: fork-only`**. There is **no original recording and never will be** — the scenario
  drives the fork into a state the black-box original cannot be put into on demand (a spawned
  monster, a seeded RNG roll). It proves the fork's *own* engine/combat/AI code, not agreement
  with the original. Its checkpoints declare `facts` only (no `screenshot` — there is no canon
  PNG to point at), and `verify_scenarios.py` never attempts a visual diff for it (S2/S3 are
  skipped entirely, not reported N/A) — see that script's `backend` handling and its report's
  own "Backend column" note for the anti-false-green rationale: a `fork-only` PASS must never be
  misread as a parity pass.

**When to use which**: if the state you need (a specific NPC, a rare/scripted event, a timed
encounter, damage-roll RNG) *can* be reached by playing the real original — even if doing so is
tedious — record it as a `save:` precondition fixture and keep the scenario `parity` (
job). Reach for `fork-only` + `setup:` only when the state genuinely cannot exist in the
original at all (spawning an extra monster nobody encounters on that route, forcing a specific
RNG seed) — using it as a shortcut around a *reachable-but-tedious* live capture defeats the
point of the corpus (nothing would ever verify the fork actually matches the real game).

### `setup` (only valid on a `backend: fork-only` scenario)

Ordered list of deterministic-setup ops, applied once, after `precondition` and before the
first `steps` entry. Each entry is a single-key mapping naming the op:

| op | fields | meaning |
|---|---|---|
| `seed_rng` | the op's own value is the seed (int) | `grng->seed(N)` — reseeds the gameplay RNG (`Engine/Random/Random.h`) so every subsequent damage/hit roll in this scenario is exactly reproducible across runs. |
| `spawn` | `monster` (string, required — internal monster name, e.g. `"Lizardmen Warrior A"`, resolved via `pMonsterList->GetMonsterIDByName`), `offset` (optional `[dx, dy, dz]`, default `[200, 0, 0]`), `count` (optional int, default 1), `level` (optional int, overrides `monsterInfo.level` — note this does NOT rescale HP/attack dice, only `specialAttackLevel`-chance/steal-check math reads it, Character.cpp) | `EngineController::spawnMonster`, same recipe as the `encounter-enemy` step verb (`ac = 0`, faces `_viewYaw = 0`, offset relative to the party) — the offset defaults along the party's own view axis so a subsequent `press-key A` melee attack's closest-actor-in-view auto-target reliably finds it. Only the first spawned monster is tracked for combat facts; `count > 1` adds world presence only. |
| `use_door` | `to` (string, required — destination map's display name, same lookup as the `use-door` step verb below) | `teleportThroughDoor` (shared with the `use-door` step verb) — moves the party into a real indoor `.blv`/outdoor map via the current map's own real `EVENT_MoveToMap` data BEFORE `setup: spawn` runs, so a fork-only combat scenario can spawn its hostile inside a dungeon instead of on the `new-game-default-char` outdoor start (`setup:` always applies before the first `steps:` entry, so a `use-door` step can't do this). |
| `grant_xp` | the op's own value is the XP amount (int) | (level-up/train rung, previously undocumented here): `Character::experience += N` — reaches a pending-level-up vantage the live original can't be driven into without real-time combat grinding, then the scenario drives the REAL `GUIWindow_Training::trainDialogue()` production code from there. |
| `grant_gold` | the op's own value is the gold amount (int) | (economy rung 1): `Party::AddGold(N)` — same "reach a vantage the original can't be driven into, then drive the REAL production code from there" idiom as `grant_xp` above, funding the party above a seeded shop's item price BEFORE the shop opens so a `buy-item` step's own `PriceCalculator`/gold-check/inventory code runs for real instead of GAPing on insufficient funds. |
| `set_class` | the op's own value is the class name (string, minimal by-name map, currently `necromancer` and `dragon`) | `dragon` sets `CLASS_MM8_DRAGON`, so a dragon training scenario reaches the race-gated training path. (magic rung 1): directly overwrites `Character::classType` post-char-creation (no `SetInitialStats()` re-run, so already-granted starting skills are untouched) — `new-game-default-char`'s Knight caps every magic school at `MASTERY_NONE`, so a magic-eligibility scenario needs a class swap to reach a vantage where the real prerequisite gate can ever pass. |

Note `spawnMonster` zeroes `monsterInfo.exp` on every spawned actor (no XP/treasure side effects
from a test spawn) — a `fork-only` combat scenario that kills a spawned monster should assert
`xp_delta_positive: false`, not `true`; asserting `true` there is a scenario-authoring bug, not
a real invariant.

`spawn` always relocates pre-existing actors on the current map out of AI range first
(`neutralizeAmbientHostiles`, ) before spawning its own combat target — on an indoor
`.blv` map, unconditionally, every actor, not just the nominally non-friendly ones: an
indoor dungeon's own organically-placed actors can be `HOSTILITY_FRIENDLY` by their placement data
yet still damage the party once a real turn-based round runs there, and `Actor::MakeActorAIList_BLV`
separately re-includes any actor whose `sectorId` still equals the party's own sector regardless
of raw distance (a plain Z-offset relocation, this function's original ODM-only trick, doesn't
actually take an indoor actor out of AI range without also recomputing `sectorId`) — a `fork-only`
combat scenario's whole point is testing the spawned monster in isolation, so nothing pre-existing
should be able to interfere. Outdoor `.odm` maps keep the original non-friendly-only condition
unchanged (widening it the same way regressed an unrelated existing scenario's own checkpoint).

`spawn`'s relationship to the `encounter-enemy` **step** verb (`do` table below, ): both
call the same underlying spawn recipe, but they serve different scenario shapes. `encounter-enemy`
is a mid-route step in an otherwise-`parity` scenario, where the original's own recording already
has that monster in front of the party (the step is a no-op on the original side — see its own
table entry). `spawn` is a `setup` op for a scenario that has no original counterpart at all.
Don't reach for `spawn` in a `parity` scenario, and don't reach for `encounter-enemy` in a
`fork-only` one that has no walked route to spawn along.

### `precondition`

Exactly one key:

- `save: <path under project data>` — load this in-game save file before playback starts. MM8's real
  save extension is `.dod` — despite this doc's own illustrative example historically
  using a `.mm8` placeholder, every real fixture is a `.dod`. The path is resolved relative to the
  repo root (same convention `checkpoints[].screenshot` uses for `canon/`), not relative to
  `scenarios/`. `GameTests_ScenarioReplay.cpp`'s `applyPrecondition` mechanizes this by
  `EngineController::loadGame`-ing the file's `Blob` directly — see project notes
  and each fixture's own `<name>.dod.json` sidecar for provenance/known gaps (not every `.dod`
  under project data is fork-loadable yet; check the sidecar's `known_gap` field before using one).
- `new-game-default-char: true` — start a fresh game with the deterministic default character
  (see `charcreate-variant-registry.md` — the default is fixed, not random, so this precondition
  is reproducible across both backends without extra bookkeeping).

### `steps`

Ordered list. Each entry is an object with a `do` key naming the verb, plus that verb's
required fields. See "`do` verbs" below for the full table — do not invent new verbs for a
scenario that an existing verb already covers.

### `checkpoints`

Ordered list. Each entry:

- `at: step-N` (required) — 1-based index into `steps`; the checkpoint is captured after that
  step executes.
- `screenshot: canon/<area>/<name>-<checkpoint-id>.png` (required on a `parity` scenario;
  **not set** on a `backend: fork-only` one — there is no original recording to point at) —
  path under `canon/`. The original backend writes this file when *recording*; the fork backend
  captures its own frame at the same point and diffs it against this path via the Visual Oracle
  pipeline (S2 pdiff/SSIM + S3 invariants + S4 VLM checklist, per `visual-oracle-design.md`).
  Actually recording the file is out of scope for this ticket (children 3/4).
- `facts: { key: value, ... }` (optional) — flat semantic assertions (e.g. `screen:
  house-interior`, `gold: 200`), checked verbatim by the fork backend, no visual pipeline
  involved. Cheaper and more precise than a screenshot for anything the engine can just report.
- `masks: [region-name, ...]` (optional) — names of regions declared in the checkpoint's own
  `masks/<screen>.json` (`<screen>` = this checkpoint's `facts.screen`) to exclude from the
  pixel-diff/S3 checks — the exact convention `tools/comparison-harness/scripts/pdiff.py`/`pdiff_regions.py` already use
  via `--mask` (see `tools/comparison-harness/masks/create-character.json` for a worked example, ). A mask
  entry here is a *reference* to a region declared in that screen's mask file, not a new
  declaration — the mask file itself gets written when a checkpoint for that screen is actually
  recorded (also out of scope here).

### `checkpoint_gaps` — declaring a step with no checkpoint

Optional top-level field, a list. Not every `steps[]` entry needs a `checkpoints[]` entry at it —
checkpoints are a deliberately sparse "set of points along the way" (see `checkpoints` above), not
one-per-step. But a step that COULD have had a checkpoint and doesn't must say why, so a future
scenario can't silently drop a checkpoint to dodge a known glitch the way
`scenarios/starting/character-tab-switch.yaml`'s own Awards-tab step once did (pure prose in a
comment, nothing machine-checked it — see that file and its `tracked-gaps.json` entry for the
worked example this closed). project tooling enforces this: every
`steps[i]` with no `checkpoints[].at: step-<i>` entry must be covered either by this field or by
project tooling's own `checkpoint_gaps` array (same shape, keyed by
`scenario` + `steps` instead of living inside the file — use the registry when the gap is shared
by more than one scenario, or when you want it visible without opening every scenario file).

```yaml
checkpoint_gaps:
  - steps: [4]                  # required, non-empty list[int] — 1-based step indices this entry covers
    reason: "..."                # required, non-empty after trim — an empty/whitespace-only reason
                                  # does not count as a declaration (same discipline as
                                  # require-scenario-with-render-changes.sh's
                                  # `[no-scenario-waiver:   ]` non-waiver)
    ticket: "XXXX"           # required, non-empty after trim — the ticket that owns this decision
    fixed_by: "YYYY"         # required ONLY if `reason` names a placeholder-glyph defect (the
                                  # word "placeholder", case-insensitive, appears in it) — the
                                  # ticket that will actually fix the glyph, so the gap can't
                                  # silently outlive its own cause
```

A `reason` should say WHY the step has no checkpoint, not just that it doesn't — "intermediate
step, nothing to observe" for a benign design gap, or a real defect description (with `fixed_by`)
for one that's dodging a known bug. See project tooling's
`checkpoint_gaps` array for worked examples of both shapes.

### `metamorphic` — cross-checkpoint self-consistency relations

Optional top-level field, a list. `check_invariants.py` judges ONE checkpoint at a
time — is this state internally sane? A `metamorphic:` relation instead judges a RELATION BETWEEN
TWO checkpoints of the same replay, still with no original-game canon: gold that should be
unchanged across a buy+sell pair, a save/load round-trip that should leave position untouched, a
bank deposit/withdrawal that should conserve `gold + bank_gold`. Evaluated by
project tooling, never by the C++ replay driver itself — an unknown
top-level key (confirmed against `ScenarioYaml.cpp`'s key dispatch, bearing #1) is
silently ignored by the parser, so this block adds zero parse/replay cost to every existing
`GAME_TEST(MM8, ScenarioReplay_*)`.

Exactly two relation kinds exist — resist adding a third until a real scenario needs one:

```yaml
metamorphic:
  - id: gold-unchanged              # required, unique within the file
    kind: fields_equal              # required: fields_equal | arith
    preserved_by: [seed_rng]        # required, non-empty — mutate-scenarios.py operator names
                                     # (seed_rng/monster/item/spell/map/numeric) this relation
                                     # STAYS VALID under; a mutant whose applied operators aren't
                                     # ALL in this list is SKIPPED for this relation, not evaluated
                                     # (a `permute` mutant, for instance, can reorder steps and
                                     # make a step-order-anchored relation meaningless)
    checkpoints: [step2, step4]     # required for fields_equal: exactly 2 checkpoint ids, each
                                     # `step<N>` where N is the referenced checkpoint's own `at:`
                                     # step number (`at: step-4` -> `step4` — same `step{N}`
                                     # format GameTests_ScenarioReplay.cpp's dumpCheckpoint/emitGap
                                     # already write every checkpoint file under)
    fields: [gold]                  # required for fields_equal: non-empty list of field names,
                                     # resolved from that checkpoint's own facts.json first, then
                                     # invariants.json overrides on a key collision
    tolerance: 0                    # optional, numeric, default 0 (exact match); non-default is
                                     # surfaced in check_metamorphic.py's own report, never silent
  - id: bank-conservation
    kind: arith
    preserved_by: [seed_rng]
    expr: "step2.gold + step2.bank_gold == step6.gold + step6.bank_gold"  # required for arith: a
                                     # single top-level '==' comparison of +-*/ over
                                     # '<checkpoint-id>.<field>' refs and numeric literals only -
                                     # parsed/evaluated by project tooling
                                     # metamorphic_common.py's own restricted ast.parse() walk, NOT
                                     # Python's eval() (no expression can escape this grammar)
```

- `fields_equal` — a named field list compared between exactly two checkpoints. A field present at
  one checkpoint but not the other (e.g. no `MM8_SCENARIO_DUMP_INVARIANTS=1` for this replay and
  the field isn't in `facts.json` either) SKIPS the relation, reason `field-missing` — never a
  silent pass.
- `arith` — a restricted arithmetic expression (`+ - * /`, checkpoint-field/scenario-fact refs,
  numeric literals, one top-level `==`) asserted to balance within `tolerance`.
- A relation that names a checkpoint the replay never reached, or that's a declared
  `<checkpoint>.gap.json`, is SKIPPED (reason `checkpoint-gap`/`checkpoint-missing`) — same
  "benign, counted, never silently passed" discipline `checkpoint_gaps` above and
  `check_invariants.py`'s own GAP rule already establish.
- Cross-run mode (`check_metamorphic.py --compare-runs DIR_A DIR_B`) needs no `metamorphic:`
  declaration at all — it diffs every `<scenario>/<checkpoint>.invariants.json` pair between two
  replay-output trees byte-for-byte-equivalent (parsed-JSON equality), the "same seed => identical
  trace" relation.
- `tools/comparison-harness/scripts/validate_scenario.py` rejects a malformed block: an unknown `kind`, a `checkpoints`/
  `expr` checkpoint id not present in this file's own `checkpoints:`, or a missing `preserved_by`.

### `mechanical_relation_sentinels` — marking a stamped field as NOT a real expectation

Optional top-level field, a list of `{checkpoint, field}` maps. `compose-scenarios.py`'s
`attach_mechanical_relation()` (also called from `compile-walkthrough.py`) stamps a sentinel value
(currently `party_size: 0`) into a checkpoint's declared `facts` purely so the C++ driver computes
and dumps that key at that checkpoint — `GameTests_ScenarioReplay.cpp` never dumps a fact key a
checkpoint's own `facts:` block doesn't name, and `check_metamorphic.py`'s `fields_equal` relation
needs the key present in the replay dir's own computed output, never reading the declared value
itself. The declared `0` is therefore never real ground truth. Without this list,
`check_expectations.py` (which treats every declared `facts` key as ground truth) would report a
false `EXPECTATION-MISS` on every composed/compiled scenario a mechanical relation touches — the
real MM8 party always has `party_size >= 1`.

```yaml
mechanical_relation_sentinels:
  - checkpoint: step1   # same step<N> id used everywhere else in this doc
    field: party_size
  - checkpoint: step4
    field: party_size
```

Same "unknown top-level key silently ignored by `ScenarioYaml.cpp`" convention as `metamorphic`/
`expectations` above — read only by `check_expectations.py`, which excludes exactly the named
(checkpoint, field) pairs from its diff (audited, never a finding — same discipline as its
UNSUPPORTED-KEY exclusion). `attach_mechanical_relation()` only records a pair here when it
actually ADDS the sentinel (the field was absent before) — a checkpoint that already genuinely
declares `party_size` (a real model-authored expectation) is left untouched and never listed here.

### `expectations` — declaring a quest completable, for the PROGRESSION-BLOCK oracle

Optional top-level field, a map. An unknown top-level key is silently ignored by
`ScenarioYaml.cpp`'s own parser (same precedent `metamorphic:` above already
established), so this adds zero parse/replay cost to every existing `GAME_TEST(MM8,
ScenarioReplay_*)` — it is read only by project tooling (
epic ground-truth/expectations oracle), never by the C++ driver.

```yaml
expectations:
  completable: true              # the walkthrough states this quest CAN be completed
  completion_checkpoint: step4   # this file's own checkpoint id ("step<N>", same id
                                  # <checkpoint>.facts.json/.gap.json files are written under)
                                  # that represents "the quest is done"
```

`check_expectations.py` reports a `PROGRESSION-BLOCK` finding when a scenario declares
`completable: true` and its named `completion_checkpoint` comes back a declared GAP (the chain
survived to be evaluated but a step's own precondition rejected it before quest-complete) — see
that script's own module docstring for the full operational definition and precedence rules
(a crash suppresses this; a completion checkpoint that was reached but computed WRONG is an
`EXPECTATION-MISS` instead, not relabeled). No producer writes this block yet — (the
walkthrough compiler) is expected to populate it once it lands; today it is exercised only by
`check_expectations.py`'s own committed fixtures.

### Combat facts — deterministic-by-construction, not masked

Raw combat numbers (exact damage, exact post-hit HP) differ between the original and the fork
because each runs its own independent RNG stream — asserting them verbatim would need a
`volatile-facts.json` entry per key, which the design doc's §3 volatility rule reserves for
values that are *genuinely* unknowable in advance, not ones a scenario author chose not to
compute properly. Combat checkpoints instead assert **booleans/identifiers derived the same way
by both backends**, so they stay exact-match without masking anything:

- `turn_based` (bool) — `bTurnBasedModeOn`.
- `enemy_type` (string) — the encountered monster's display name.
- `enemy_present` / `combat_over` (bool) — whether the encountered actor is still alive.
- `xp_delta_positive` / `gold_delta_positive` (bool) — party XP/gold higher than at scenario
  start, not the raw amounts.
- `party_hp_decreased` (bool) — active character's HP lower than at scenario start.

### Quest facts — real `pParty->_questBits` reads, item-fetch coverage

- `quest_active_<n>` / `quest_done_<n>` (bool) — both are the identical raw
  `pParty->_questBits[QuestBit(n)]` read; a real MM8 quest bit isn't always a monotonic
  active-then-done pair (some quests reuse one bit, set on accept and cleared on turn-in), so a
  checkpoint just picks whichever alias name fits the semantic at that point. Underscore, not a
  colon — `ScenarioYaml.cpp`'s flow-map parser splits a key/value pair on the FIRST colon, so a
  colon embedded in the key itself would be misparsed.
- `journal_count` (int) — popcount of `pParty->_autonoteBits` (the in-game "journal"/autonote
  log); reads 0 for any quest that doesn't happen to set one.
- `inventory_has_item_<id>` (bool, ) — whether the active character's own `inventory`
  holds at least one of the named `ItemId`. Mirrors the real `HasItemInHand`/
  `VAR_PlayerItemInHands` check a turn-in dialogue's item gate uses
  (`Character::CompareVariable`), NOT the separate mouse-cursor "held" item
  (`Party::setHoldingItem`/`Add(ItemInHand, ...)`'s reward path) — those are different mechanisms.

### Interactable facts — outcome of the most recent `open-chest`/`trigger-door`

Same derived-boolean convention as the combat facts above — these describe the OUTCOME of the
most recently executed `open-chest`/`trigger-door` step, not a running total, so a scenario with
more than one such step needs a checkpoint after each one it wants to assert on:

- `chest_opened` (bool) — the last `open-chest` step's `Chest::open` call returned true (the
  chest UI actually opened, as opposed to a trap firing/not being disarmed).
- `chest_looted` (bool) — the active character's inventory count or the party's gold increased as
  a direct result of the last `open-chest` step.
- `door_triggered` (bool) — the last `trigger-door` step's tracked door transitioned to
  `DOOR_OPENING`/`DOOR_CLOSING` (the same check `IndoorDeltaRestore` uses to prove a door
  triggerable).
- A trapped chest reuses `party_hp_decreased` (not a dedicated fact) — a trap firing IS a HP
  decrease, no new concept needed.

### Economy facts — exact `PriceCalculator` amounts, not booleans

Unlike combat's derived-delta booleans, a shop transaction's exact price IS asserted verbatim —
it's fully deterministic under `setup: seed_rng` (the item generated + `PriceCalculator`'s formula
have no independent-RNG-stream problem the way raw combat damage does, since only the fork ever
runs this particular seeded transaction at all — see `backend: parity vs fork-only` above):

- `shop_buy_price` (int) — `PriceCalculator::itemBuyingPriceForPlayer` for the currently active
  buy dialogue's slot-0 item; only meaningful right after a `dialog-choice` into
  `DIALOGUE_SHOP_BUY_STANDARD`/`_SPECIAL`, before the matching `buy-item` step runs.
  also covers a combined magic guild's own `DIALOGUE_GUILD_BUY_BOOKS` dialogue (slot-0 of
  `pParty->spellBooksInGuilds` instead of the shop item arrays) — same key, same contract.
- `shop_sell_price` (int) — `PriceCalculator::itemSellingPriceForPlayer` for the item a
  `buy-item` step most recently bought (tracked in `ReplayContext::lastBoughtItemId`); only
  meaningful right after a `dialog-choice` into `DIALOGUE_SHOP_SELL`, before the matching
  `sell-item` step runs.
- `gold` (int, pre-existing) is the actual proof a checkpoint right after `buy-item`/`sell-item`
  uses — its exact before/after values must differ by precisely `shop_buy_price`/
  `shop_sell_price`, and `inventory_has_item_<id>` (pre-existing, ) confirms the item
  itself moved.
- `train_cost_gold` (int, ) — `PriceCalculator::trainingCostForPlayer` for the active
  character's next level at the currently open training house; only meaningful with a house window
  open. Reads 0 once the character's XP gate isn't met (mirrors `trainDialogue()`'s own gate) but
  NOT the separate level-cap gate (`trainingHallMaxLevels`), which `trainingCostForPlayer` never
  checks. As with the shop facts above, `gold` (exact, unchanged across a refusal) is the real
  proof no fee was taken — a refusal checkpoint that follows an earlier success in the SAME
  scenario can't use `gold_delta_negative`/`level_increased` (both compare to the
  scenario-start baseline, not the previous checkpoint, so they'd stay `true` regardless of what
  the refusal itself did); raw `level` is asserted for readability only, since it's globally
  masked in `volatile-facts.json` and not independently gated.
- `bank_gold` (int, ) — `pParty->GetBankGold()`, the same read `GUIWindow_Bank::
  mainDialogue()`'s own balance line uses (Bank.cpp). Asserted verbatim, same shape as `gold` —
  a `deposit-bank-gold`/`withdraw-bank-gold` step's exact `sum` field must move `gold` and
  `bank_gold` by precisely that amount in opposite directions, and both must come back
  byte-identical across an intervening `save-game`/`load-game` step pair (see the `do` verbs
  table below) — that round-trip is this fact's whole reason to exist: `bank_gold` is a plain
  `Party` field with no on-screen readout to OCR from a live original, so it can only ever be a
  fork-only self-consistency proof, never a parity datapoint.

### Magic facts

- `has_spell_<id>` (bool) — reads `Character::bHaveSpell[SpellId(id)]` directly, the same array
  `Character::useItem`'s isBook() branch sets on a successful `learn-spell` step. Underscore
  suffix, same convention as `inventory_has_item_<id>`/`quest_active_<n>` (`ScenarioYaml.cpp`'s
  flow-map parser splits on the FIRST colon only).
- Unlike `shop_buy_price`/`shop_sell_price` above, this rung's `buy-spellbook`/`train-skill`
  prices aren't surfaced as their own facts — they're fully deterministic (fixed spellbook, fixed
  house, fixed character, no RNG-seeded stock to make the price unknowable ahead of authoring
  time), so plain `gold` values suffice, same idiom `truemettle-learn-skills.yaml`'s own
  `skill_cost_gold: 500` already established.
- `buff_active_<id>` (bool, ) — reads `SpellBuff::Active()` directly on the named
  `PartyBuff` (numeric id, same raw-enum-id convention as `has_spell_<id>` above). Proves the
  Active → still-Active → Expired lifecycle across a forced `advance-time` jump.
- `dialogue_option_count` (int, ) — `pDialogueWindow->pNumPresenceButton`, the exact
  draw-time button count a real house dialogue screen currently shows (as opposed to
  `listDialogueOptions()`'s static candidate list, which ignores gates like guild membership).
  Proves a real gate (e.g. `GUIWindow_MagicGuild::mainDialogue()`'s non-member "you must be a
  member" branch, MagicGuild.cpp) as an asserted OUTCOME — zero options offered — rather than a
  step GAP, same "refusal is a fact, not a failure" idiom `has_spell_<id>` already established.
- `spellbook_page_spells`/`spellbook_school_tabs` (int array, magic rung 2) — the sorted
  set of spell/school indices parsed out of the CURRENTLY open `GUIWindow_Spellbook`'s own live
  button registry (`SpellBook_Spell{i}`/`SpellBook_School{n}` button ids, `openSpellbook()`,
  UISpellbook.cpp), not `bHaveSpell`/`pActiveSkills` restated — a regression that breaks the
  button-creation wiring while leaving those flags untouched still turns this fact red. `null` (not
  `[]`) if no spellbook window is open at all — that's a checkpoint/step-ordering bug, not "zero
  spells known" (an empty array).
- `spellbook_page` (string, ) — `localization->spellSchoolName(Character::
  lastOpenedSpellbookPage)`, the character field that actually decides which page's spells
  `openSpellbook()` populates. `spellbook_selected_spell` (int or `null`, ) — the live
  `spellbookSelectedSpell` extern (UISpellbook.h), the window's own mouse-hover/quick-spell
  highlight tracking — independent of `bHaveSpell`, `null` when nothing is highlighted (the normal
  case outside a quick-spell match or active mouse hover). Both `null` (not a screen-dependent
  fallback value) when no spellbook window is open.
- `item_broken_<id>` (bool, magic rung 3 - utility casting) — `Item::IsBroken()` on the
  active character's inventory item with the given numeric id, same underscore-suffix raw-id
  convention as `has_spell_<id>`/`inventory_has_item_<id>` above. Proves
  `SPELL_WATER_ENCHANT_ITEM`'s deterministic low-value-item guaranteed-break path. This is the
  ticket's documented FALLBACK spell — its originally-proposed `SPELL_LIGHT_SUMMON_ELEMENTAL` and
  the ticket's other suggested fallback `SPELL_WATER_TOWN_PORTAL` are both non-viable under real
  MM8 data (see utility casting), and `cast-spell` gained a new
  optional `item` field (numeric ItemId) to resolve an `ON_CAST_TargetedEnchantment` spell's target
  — see `EngineController::castSpell`'s own comment for the resolution mechanism.

## Per-rung visual-sampling policy

The founder's agreement, made concrete: «договорились, что будут отдельные скриншоты в редких
важных случаях — иначе мы реально не знаем, как это выглядит». made archiving a
rendered fork screenshot cheap enough that it happens on every visible-surface checkpoint, not
just hand-picked ones — "редкие важные случаи" (rare, important cases) is reserved for when the
**founder himself** gets pulled in (the S5 law below), not for whether a screenshot exists at
all.

### Which checkpoints qualify

Any checkpoint that sets `checkpoints[].screenshot` — i.e. every `parity`-scenario checkpoint
touching a visible surface — qualifies. `backend: fork-only` scenarios never set `screenshot`
(no original recording exists to point at, see "backend: parity vs fork-only" above) — they
touch no visible surface by construction and are **exempt** from this policy entirely: a
fork-only combat/quest/interactable rung proves engine mechanics, not visual parity, so there is
nothing to render-and-archive.

### What "archive a rendered fork screenshot" means

Run the rendered lane against the qualifying scenario(s):

```
MM8_AGENTS_DIR=~/repos/mm8-agents project tooling <scenario-id> [<scenario-id> ...]
```

- Preconditions: an **unlocked** Mac screen (no offscreen/EGL GL context exists anywhere in
  this engine — only a real SDL-windowed context or `RENDERER_NULL`,
  project notes) and `--workers=1` (a real GL window needs
  exclusive display access).
- The script replays **without** `--headless`, then runs `verify_scenarios.py` **without**
  `--no-visual`, so S2 (region pdiff/SSIM) and S3 (invariants) evaluate for real instead of
  SKIPPED.
- `verify_scenarios.py` itself archives the frame at every real-render checkpoint to
  project data<canon-relative-path> (mirroring `canon/`'s own directory shape 1:1) —
  automatic, no extra step. One rung needs at least one archived frame to satisfy this policy;
  running the lane against the full corpus archives every qualifying checkpoint's frame at once.

### S5 founder-pull law

Generalizes `visual-oracle-design.md` §3's S5 stage — previously exercised only for
create-character — to every rung in the Scenario-as-Playwright cycle:

- The **routine** case needs NO founder involvement: a rendered-lane run whose S2 (region pdiff)
  and S3 (invariants) are both clean, or whose only FAILs have a root cause already tracked in
  project tooling (`mm8-definition-of-done.md` rule #9). The archived
  project data frame is the audit trail; the objective gates are the verdict — nobody needs to
  eyeball it for a routine PASS.
- The founder (`needs-visual-signoff`) is pulled in **only** when the rendered lane surfaces a
  **new class** of visual defect — one no existing S2 region or S3 invariant can settle, and no
  tracked-gap entry already covers. This is what «редкие важные случаи» concretely means: rare,
  because a routine rung is expected to stay green on objective gates alone; important, because
  it's a defect class the machine genuinely can't express yet.
- Every founder rejection still owes `mm8-definition-of-done.md` rule #8's rejection→check
  law — it must land a new S2/S3/S4 check before the ticket closes, not just a fix, so the same
  defect class never forces a second founder round-trip. Same mechanism, wider scope than
  create-character alone.

### Retired convention — restated here, not reopened

`visual:s2:*`/`visual:s3:*` is no longer "expected headless noise" anywhere in this corpus:
headless runs (`run-scenario-regression.sh`) SKIP S2/S3, they never FAIL them; the rendered lane
(`run-scenario-rendered.sh`, this policy's own mechanism) is the only place S2/S3 evaluate for
real, and a FAIL there is always a real defect, never noise to wave off. Full retirement text
lives in `mm8-definition-of-done.md` rule #9 — this policy's S5 law builds on that rule, it does
not change or re-litigate it.

## `do` verbs (`steps[].do`)

Minimal set needed for this doc's own illustrative scenario and child 4's first
recording — extend only when a concrete scenario needs a verb none of these cover (design doc
§8 non-goals; repo convention against speculative abstraction).

Every verb also carries a **replay class** (epic ): `blind-replayable` (lowers
to the same real key/mouse events the original-replay executor — #3 — can also send) or
`fork-only` (uses an `EngineController` shortcut with no original-side equivalent). The parity
executor must only ever drive the blind-replayable subset — see `tools/comparison-harness/scripts/validate_scenario.py`'s
`VERB_REPLAY_CLASS` dict for the machine-readable copy of this column (kept in sync with
`STEP_REQUIRED_FIELDS` by an assertion in that file).

| `do` | fields | meaning | replay class | backend mapping |
|---|---|---|---|---|
| `walk-to` | `target` (string), `route` (path under project data) | move the party to a named 3D-world target along a pre-recorded route | blind-replayable | original: replay recorded mouse/key movement; fork: in play mode `go-to` by another name (same target/x-y-z/reach grammar, one walker - 2026-09-11); in fork-only replay four guarded `walkForward` bursts, not a teleport |
| `walk-toward` | `target` (string - a place name, an actor name matching `nearby`'s own `name` field, or an explicit `x`/`y`/optional `z` waypoint), optional `reach` (float, default 150), `max_ticks` (int, default 400, honoured in units of `walkTowards`' own fixed 8-tick burst), `event_radius` (float, overrides `g_situationHostileRangeR` for this leg only) | (epic C3): the agent-loop step-until-event primitive - walk toward the target for AT MOST `max_ticks`, returning at the FIRST engine event (the `events` channel, ) instead of replanning/fighting/giving-up internally like `walk-to` does | fork-only | original: none - the whole point is handing control back to an agent loop mid-journey, which has no real-player analogue; fork: one `runWalkViaLeg` leg (2026-09-11 - the same leg `walk-via`/`walk-route`/`go-to` walk), bounded by `max_ticks` in 8-tick bursts - never replans, never fights. Never GAPs once movement starts (an unresolved target is the only failure) - `stopped_because` (`event`/`tick_limit`/`arrived`/`blocked`) plus `distance_closed`/`distance_remaining` land in both the step's own `*gapReason` summary and `situation.json`'s new `walk_toward` key, for the agent to act on |
| `click-world` | `mark` (string) | click an object/NPC in the 3D world, identified by a set-of-marks label (design doc §4 "Clicking") | blind-replayable | original: click at the mark's captured screen coords via `CGEventPost`; fork: `EngineController::pressAndReleaseButton` at the equivalent coords |
| `click-ui` | `target` (string) | click a known UI element (button, panel) | blind-replayable | original: click at its screen coords; fork: `EngineController::pressGuiButton(target)` — the source-derived-hitbox advantage from design doc §2 |
| `dialog-choice` | `index` (int, 0-based) | pick option N from an open dialog/menu | blind-replayable | both backends: click the option, or arrow-key + enter |
| `press-key` | `key` (string, `RETURN` or a single letter e.g. `A`) | send a single keypress | blind-replayable | original: `oe-original.sh key <string>` (osascript keystroke, or the special `return`/`escape`/`tab` names); fork: `EngineController::pressAndReleaseKey`. Combat's non-negotiable turn-based toggle (design doc §4, `RETURN`) still reuses this verb — no dedicated `toggle-turn-based` verb, it's just `press-key` with `key: RETURN`. Melee attack (`A`, closest-actor-in-view auto-target) also still works via `press-key` for pre-recorded/blind-replay combat scenarios (`ctx.combatEnemy` must already be tracked, e.g. via `encounter-enemy`/`setup: spawn`) — `attack` verb below is the agent-facing alternative, naming a target explicitly instead of relying on that tracked-enemy/auto-target convention |
| `turn-based` | `mode` (string, `on` or `off`) | presses the Enter toggle (`INPUT_ACTION_TOGGLE_TURN_BASED`) once when the mode differs. A refused toggle is a gap naming the queue head and turn stage. | blind-replayable | original: `oe-original.sh key return`; fork: `EngineController::pressAndReleaseKey(KEY_RETURN)`. Retail leaves turn-based only while a party member heads the queue. The situation dump's `turn_state` lists stage, action points, current actor and the queue with ready/recovery per member. |
| `jump` | `facing` (number, required - compass bearing in degrees, `yawToward`'s convention: 0 = +X axis, 90 = +Y axis), `ticks` (optional int 1..60, default 12 - bound on how long the keys stay held) | the retail X-key jump - turns to `facing`, then holds KEY_UP + KEY_X together (real input, no teleport/z-set) until the party has landed or `ticks` elapse (a stock jump is ~6 ticks airborne), releases both, ticks 2 more. Logs `[ScenarioReplay] jump: from -> to peakZ ticks floorFace`; GAPs only if the party never left the ground. Proven by `GAME_TEST(MM8, ScenarioReplay_JumpLandsOnFace6)`: d46 face 7 (1000,320) facing -41 lands on face 6, doors 51/52 unchanged (plates fire on landing only). | blind-replayable | original: hold UP+X; fork: `execJump` |
| `attack` | `target` (string - an actor name matching `nearby`'s own `name` field, or the numeric `index` it reports), `max_ticks` (int, required - no default) | (epic C4): the agent's own combat primitive - swing at the NAMED actor (real `press-key A` input) until the engine reports it dead, unreachable, or `max_ticks` elapses. A primitive executes, it does not choose: no target selection, no flee/retreat logic, no party-HP management (unlike auto-fight ladder, still used unchanged by `walk-to`) | fork-only | original: none yet - no world-to-screen "which actor is under this pixel" pick exists on the fork (same tooling-gap-not-taxonomy-gap distinction `buy-item`/`click-doll` already document), and the numeric-index fallback has no real-player analogue at all; fork: resolves the actor, faces it, then real `press-key A`/tick bursts with per-tick accounting (so `max_ticks` is honoured exactly, unlike `walk-toward`'s own 8-tick-burst quantizing). Never GAPs once the target resolves - `outcome` (`killed`/`out_of_reach`/`tick_limit`/`target_gone`) plus `damage_dealt`/`party_hp_before`/`party_hp_after`/`ticks` land in both the step's own `*gapReason` summary and `situation.json`'s new `attack` key |
| `move-to-actor` | none — approaches whatever the scenario already tracks as "the enemy" (`encounter-enemy`/`setup: spawn`/a `save:` precondition's own `trackNearestHostileIfAny` pick) | close the distance to the tracked actor to within melee/interact range | blind-replayable | original: a player would just walk there; fork: the whole approach run dry through the engine first, then `walkTowards` at the actor's live position one burst at a time (2026-09-11) — GAPs honestly (`no reachable hostile`) if no actor is tracked, if the line to it ends short or in a drop, if the actor is above/below melee range, or if twelve bursts close no distance |
| `encounter-enemy` | `monster` (string, internal monster name e.g. `"Goblin A"`) | the party comes upon a hostile | fork-only | original: no-op — the live original's own encounter is already in front of the party at this point in the route, nothing to drive; fork: `EngineController::spawnMonster` in front of the party (`_viewYaw`-aligned, melee range, `ac=0` to remove to-hit RNG) as documented by `GAME_TEST(MM8, Combat)` — the fork's shortcut for "a monster is here" since it has no headless equivalent of walking into a real spawn |
| `use-door` | `to` (string, destination map's display name, matching `pMapStats->pInfos[].name` / the `location` fact) | pass through a door/transition to another map (outdoor↔indoor or indoor↔indoor) | blind-replayable | original: a player would just walk through the real door; fork: resolves the CURRENT map's own real `EVENT_MoveToMap` door-transition data (`engine->_localEventMap`, the same production event program a real door's trigger fires) matching `to`'s destination filename, then applies its real per-door `x`/`y`/`z`/`yaw` via `EngineController::teleportTo` — same "fork substitutes a direct call for the literal 3D action" idiom `click-world`'s house-door mapping already uses (no world-to-screen/BModel-trigger simulation exists on the fork yet). See project notes for a parser quirk this verb works around (a real leading byte on every `EVENT_MoveToMap` destination string that isn't a "this door doesn't exist" case) |
| `teleport-map` | `to` (string, destination map's display name) | jump straight to a named map's origin, with no real door/travel required | fork-only | original: none — dungeon entry/travel is own rung, out of scope here; fork: `EngineController::teleportTo(mapId, Vec3f(0,0,0), 0)`, the same probe `IndoorDeltaRestore`/`MapLoadSmoke` already use to walk every map |
| `raid-clear` | `species` (string, monster name prefix, e.g. `"Dire Wolf"` — matches the real MM8 `"<Species> A/B/C"` tiered-variant convention) | kill every LIVE actor of the named species on the current map, through the engine's own real death path | fork-only | original: none — a real player fights each raid actor individually, there's no single action to mirror; fork: calls `Actor::Die` (the exact function a real melee killing blow's own damage-resolution path calls, `Actor::DamageMonsterFromParty`) on every `pActors` entry whose real `pMonsterStats->infos[monsterId].internalName` starts with `species` — never erases an actor or writes a QBit. Unlocks a kill-quest's real turn-in dialogue branch: MM8's own data Sets that QBit only via a per-map recurring `OnTimer` chain re-checking `IsActorKilled(MONSTERID, id, 0)` against the map's own pre-placed raid roster (see project notes for the grounded event-script citations) — pair with `advance-time` (twice, ~30+ real game-seconds' worth each) to drive that chain's own re-checks forward deterministically, same idiom `RecurringTimerSpawnFiresOnSchedule` already proved. GAPs honestly if `species` matches no actor on the CURRENT map at all (not present — distinct from "already cleared", which still counts as a real success) |
| `open-chest` | `chest_id` (int, `vChests[]` index on the current map) | open a chest and grab its contents | fork-only | original: none implemented yet (a real click-world chest interaction); fork: repositions the party to the chest's own resolved on-level position (`Chest::position`, needed because `Chest::open`'s trap-explosion radius check is real distance from `pParty->pos`), then calls `Chest::open(chest_id, Pid())` — the exact function a real chest's own `EVENT_OpenChest` event program calls (EvtInterpreter.cpp) — and, if it opened (not trapped-and-undisarmed), `Chest::GrabItem(true)`, the same "take all" the real spacebar hotkey drives (`Game.cpp`) |
| `trigger-door` | `door_id` (int, `BLVDoor::doorId` on the current map) | operate a lever/switch that toggles a specific door | fork-only | original: none implemented yet; fork: `switchDoorAnimation(door_id, DOOR_ACTION_TRIGGER)` — the exact function a real lever/switch decoration's own `EVENT_ChangeDoorState` event program calls (EvtInterpreter.cpp), and the same primitive `IndoorDeltaRestore` already uses to prove "a door is triggerable" |
| `speak-npc` | one of `npc` (string, NPC's display name, resolved via `pNPCStats->pNPCData`) or `species` (a bare numeric `MonsterId`, NOT a display name — the enum labels are stale MM7-authored names, see `execSpeakNpc`'s own comment — resolves the first already-promoted `pActors` member of that species, for a crowd peasant whose own npcId lives outside `pNPCData` under a random generated name) | open a free-roaming NPC's own proximity dialogue directly | fork-only | original: none — the real trigger (proximity/timer) isn't proven for every quest-giver NPC yet; fork: `initializeNPCDialogue(npc_id, false)` (or `initializeNPCDialogue(npc_id, false, &actor)` for the `species` path, so the actor-driven catch-phrase fallback resolves) — the exact function `EVENT_SpeakNPC`'s own interpreter case calls |
| `set-qbit` | `value` (int, a `QuestBit` number) | set a single `pParty->_questBits` entry directly, mid-scenario | fork-only | original: none — a scripted shortcut around a real, separately filed engine bug blocking one specific quest event; see `scenarios/quest/rohtnax-find-isthric.yaml`'s own header comment |
| `pass-item` | `from` and `to` (party slot number or roster name), `item` (item's display name or a numeric `ItemId`) | a player moves one item from a member's backpack to another member's backpack | fork-only | `execPassItem` takes the item out of `from`'s backpack grid with `Inventory::take` and adds it to `to`'s with `Inventory::add`, after `canAdd` says `to` has room. A refusal (no room, same member, no such item) changes nothing and names why |
| `drop-item` | `member` (party slot number or roster name), `item` (display name or numeric `ItemId`) | a player drops one item from a member's backpack into the world | fork-only | `execDropItem` takes the item out of the backpack grid and hands it to `Party::setHoldingItem`, which empties the hand first, then calls `Party::dropHeldItem` (the retail drop, a `SpriteObject` carrying the item) |
| `give-item` | `item` (string, item's display name, OR a bare numeric string like `"373"` for its `ItemId`) | the party acquires a quest item (a real player would pick it up in the world) | fork-only | original: none — no world-to-screen/pickup simulation exists on the fork yet; fork: a numeric `item` resolves directly to that `ItemId`, otherwise resolves the name via `pItemTable->items` (warns if more than one item shares that display name, e.g. "Cure Disease" = ids 225/373/473, ) and adds one directly to the active character's `CharacterInventory` (`Inventory::tryAdd`) — the SAME real inventory a turn-in dialogue's `HasItemInHand` check reads |
| `equip-item` | `slot` (string, minimal by-name map, currently only `armour`) | equip an item into a real equipment slot (a real player would drag it onto the doll/an equipment icon) | fork-only | (doll equipment-anchor fix, DoD rule 11 fixture): original — none, no world-to-screen doll/inventory drag-and-drop simulation exists on the fork yet; fork: picks the cheapest `RARITY_COMMON` item of the slot's matching `ItemType` via `buildPaperdollIndexByType` (`GUI/UI/UICharacter.h`) — the same "derive it from real data, don't hardcode a fragile id" idiom `GAME_TEST(MM8, DrawMm8DollRendersEquippedArmor)` already uses, so this verb never needs an `item` field — then calls the REAL `Character::inventory.equip(slot, item)`, the same function the in-game click-to-wear handler calls (`UICharacter.cpp`); asserted via the new `armour_equipped` fact (`entry(slot)` truthiness, not `inventory_has_item_<id>`, since the equipped item's id is picked at replay time and a checkpoint can't name it in advance) **(H2): swap** — `slot` also maps `weapon`/`main-hand` and `bow`; an occupied slot plus an explicit `item:` equips THAT item out of the active member's own pack (no item conjured) and puts the previous occupant back into the same pack (`Inventory::size()` conserved; refused with a GAP naming the member if the pack lacks the item, the skill/race/alignment gate fails, a two-handed weapon meets an off-hand item, or the pack has no room — nothing changes on refusal). An EMPTY slot keeps the legacy path above (conjures), so existing `give-item`+`equip-item` cards are unchanged; the actor is the active member (`select-character`) |
| `use-item` | `item` (string, display name or numeric `ItemId`), optional `target-character` (0-based party index it is used ON, default the user — same convention as `cast-spell`) | drink a potion / read a spell scroll out of the active member's pack (a real player drags it onto a portrait) | fork-only | (H2): takes the item out of the active member's pack onto the cursor and calls the REAL `Character::useItem` — potion effect as the engine computes it, scroll queued as `UIMSG_SpellScrollUse` exactly like the retail Feather Fall scroll (D4f/) and consumed; one `game.tick(1)` lets it land. Actor rules match `cast-spell`: the ACTIVE member; unable/recovering ⇒ GAP with the reason (solo party: recovery zeroed). A missing item ⇒ GAP naming it; anything `useItem` declines (not a potion/scroll, item-targeting scroll) leaves the item in the pack and is a GAP. Covered by `GAME_TEST(MM8, EquipSwapAndUseItem)` |
| `select-character` | `character` (string, a 1-based party slot, OR a roster member's display name) | select who is the party's active member — the same portrait click / keys 1-5 a real player uses | blind-replayable | (D4j fix, epic ): every item verb above reads `pParty->activeCharacter()`, and `Party::switchToNextActiveCharacter()` (retail behaviour, not touched here) rotates the active slot away from whoever the harness just used to loot a chest the instant that character enters recovery — so whichever member the rotation happens to leave active is the one every later item verb silently acts on. Resolves `character` against `activeCharacterCount()` (the real, possibly-partial MM8 roster, never the fixed 5-slot `pCharacters` array), then calls the REAL `GameUI_OnPlayerPortraitLeftClick` (Game.cpp's own `UIMSG_SelectCharacter` handler) — not a bare `setActiveCharacterIndex` — so a target still recovering, or otherwise unable to act, is refused for the SAME reason a real portrait click refuses (a GAP, not a silent no-op); selecting the already-active member is a no-op success (a real click there would open the character sheet instead, a side effect this verb deliberately avoids); **(H1'): the caster is the active member** — in a recruited MM8 party (2+ members) `cast-spell` casts as the active member (what this verb or the engine rotation left selected), not a fixed member 1; a member who cannot act or is still recovering is a GAP with that reason (no recovery-zeroing); `attack` already swings as the active member; a solo party keeps member 1 with recovery zeroed; after a cast the caster is recovering and the slot rotates, so re-select before the next cast |
| `click-doll` | `slot` (string, minimal by-name map, currently only `armour`, same as `equip-item`) | click the doll to un-equip a worn item (a real player would left-click the worn item's own sprite on the character-record doll) | blind-replayable | (equipmentHitMap fill fix, DoD rule 11 fixture): original — none, no doll-pixel OCR exists on the original-side executor yet (same "tooling gap, not a taxonomy gap" as `buy-item`/`sell-item`); fork: resolves the slot's own `Mm8DollEquipmentLayer` via `ComputeMm8DollBodyLayout`/`ComputeMm8DollEquipmentLayers` (`GUI/UI/UIPartyCreation.h` — the SAME pure functions `DrawMm8Doll` and the production `equipmentHitMap` fill both call), picks an opaque pixel of that layer's own texture that also falls inside `pCharacterScreen_DollBtn`'s real hitbox, then `EngineController::pressAndReleaseButton` there — the REAL `UIMSG_ClickPaperdoll`→`OnPaperdollLeftClick` z-pick handler runs, not a shortcut; asserted via the same `armour_equipped` fact `equip-item` uses (now `false`) |
| `buy-item` | `index` (int, 0-based slot in the currently active `DIALOGUE_SHOP_BUY_STANDARD`/`_SPECIAL` item array, OR — — a combined magic guild's `DIALOGUE_GUILD_BUY_BOOKS` 12-slot spellbook shelf; select the matching dialogue via `dialog-choice` first) | buy the shop's/guild's slot-`index` item | blind-replayable | original: a player would click that item's on-screen icon; fork: computes the exact pixel `GUIWindow_Shop::houseScreenClick`'s own `HOUSE_TYPE_WEAPON_SHOP` hit-test math would place it at (`shop_ui_items_in_store`/`weaponYPos`, Shops.cpp — only this building type's layout is implemented so far), then `EngineController::pressAndReleaseButton` there — the REAL buy handler runs (`PriceCalculator::itemBuyingPriceForPlayer`, the gold check, the inventory add), not a shortcut. added the combined-magic-guild branch: identical column math against `GUIWindow_MagicGuild::houseScreenClick`'s own 12-slot layout (`pParty->spellBooksInGuilds`, two rows of 6 instead of one row of 6) |
| `sell-item` | `item` (string, item's display name, OR a bare numeric string; resolved against what the ACTIVE member carries in the pack - table name first, then the name the pack shows, e.g. an unidentified item's art name - shared by `use-item` and the `equip-item` swap; a miss is a GAP, not a new outcome) | sell a named inventory item back to the shop | blind-replayable | original: a player would click that item's inventory-grid icon; fork: finds the item's own grid cell (`Inventory::find(itemId).geometry()`) and clicks the pixel `mapFromInventoryGrid` (the exact inverse of the real click handler's own `mapToInventoryGrid`) places it at — the REAL sell handler runs (`Character::SalesProcess` → `PriceCalculator::itemSellingPriceForPlayer`), requires `DIALOGUE_SHOP_SELL` already selected via `dialog-choice` |
| `deposit-bank-gold` | `sum` (int) | move gold from party gold into the bank | fork-only | original: a player would open a Bank house and type an amount into its deposit dialogue; fork: calls `Party::TakeGold`/`AddBankGold` directly — the exact pair `GUIWindow_Bank::putGoldDialogue` itself calls on a confirmed deposit (Bank.cpp), skipping only the GUI navigation and the numeric keyboard-text-input entry (`Io::KeyboardInputHandler::StartTextInput`/`ProcessTextInput`) no do-verb can drive yet — unlike `buy-item`/`sell-item`'s computed-pixel clicks, there is no click target for a typed number |
| `withdraw-bank-gold` | `sum` (int) | move gold from the bank back into party gold | fork-only | mirrors `deposit-bank-gold` for `GUIWindow_Bank::getGoldDialogue`'s own `TakeBankGold`/`AddGold` pair |
| `save-game` | none | saves the current game state, stashed in `ReplayContext::savedGame` for a later `load-game` step | fork-only | fork: calls `EngineController::saveGame()` directly (the real `createSaveData` production write path) without navigating any menu — same "no in-game UI to click" shape `autoSave()` itself has |
| `load-game` | none | loads the blob a prior `save-game` step produced | fork-only | fork: calls `EngineController::loadGame()`, which DOES drive the real Load Game menu UI internally (`goToMainMenu`/`pressGuiButton`) — stays fork-only as a pair with `save-game` since a real player never types a `Blob`, they'd pick a save slot, which this verb doesn't model. First do-verb pair to round-trip a save/load from inside a single continuous replay (every prior save/load coverage — snapshot/resume, `save-load-roundtrip.yaml`'s own rung — re-runs the same `GAME_TEST` filter across a process boundary instead) |
| `buy-spellbook` | `item` (string, item's display name, OR a bare numeric string, same `resolveItemIdByName` as `give-item`) | buy a spellbook from a magic guild | fork-only | no working magic guild screen exists to click through yet (a real, filed divergence — ); calls `PriceCalculator::itemBuyingPriceForPlayer` + `Inventory::findSpace`/`add` directly, mirroring `GUIWindow_MagicGuild::houseScreenClick`'s buy-books branch exactly (real house-139 `fPriceMultiplier`, unaffected by the bug) |
| `learn-spell` | `item` (string, item's display name, OR a bare numeric string) | read a held/inventory spellbook, attempting to learn its spell | fork-only | picks the book up (from inventory, or resumes an already-`pPickedItem`-held book a prior refused attempt left there) and calls the REAL `Character::useItem(targetCharacter, false)` — the exact function whose `isBook()` branch gates on skill mastery/level and sets `bHaveSpell`; a refusal is an asserted OUTCOME (checked via `has_spell_<id>`), not a step GAP |
| `train-skill` | `skill` (string, minimal by-name map, currently only `fire`) | train a magic school skill at a guild | fork-only | mirrors `GUIWindow_House::learnSelectedSkill` (UIHouses.cpp) line-for-line against a CORRECTED copy of house 139's data (`uType` overridden to `HOUSE_TYPE_FIRE_GUILD` — unlike `itemBuyingPriceForPlayer`, `PriceCalculator::skillLearningCostForPlayer` DOES branch on `uType`, so using the row's own currently-broken value would bake the bug into the asserted price) |
| `wait-ticks` | `n` (int, 1-1000, the engine ticks to wait; default unit is frames); optional `clock: game` (`n` counts party-clock game ticks, 128/s, not frames); optional `until: ready` (requires `clock: game`; stops early on the first frame a member can act with 0 recovery, else a GAP at `n`); optional `member:` (0-based index or roster name; only with `until: ready`) | let the world run: `tick` + threat tracking per frame, nothing zeroed, no lava skipped | fork-only | `until: ready` is the wait a player does when a portrait lights up - readiness is what `use-item`/`select-character` check (`CanAct()` and, in a recruited party, `timeToRecovery == 0`). `any` (default) stops on the first ready member and, if that is not the active member, rotates it into the active slot via `Party::switchToNextActiveCharacter()`; a named `member:` stops on that member and leaves the slot to a `select-character` step. The stop is logged as `[ScenarioReplay] wait-ticks until=ready: waited N game tick(s) in F frame(s); ready: ...; active slot S`. Covered by `GAME_TEST(MM8, WaitUntilReady*)` and `GAME_TEST(MM8, WaitWithoutUntilIgnoresReadiness)` |
| `advance-time` | `hours`/`minutes`/`days` (int, at least one) | force the game clock forward without resting/waiting in real time | fork-only | no blind-replayable equivalent exists — a real player can't skip time except by actually resting/waiting, forbidden by this rung's own "construct the observation window, never idle-wait" rule; directly bumps `pParty->playing_time` then ticks one frame, so the engine's own normal per-frame update (`_494035_timed_effects__water_walking_damage__etc`, called every frame from `Game.cpp`) runs its real `SpellBuff::IsBuffExpiredToTime` check against the jumped clock |
| `rent-room` | `inn` (string, tavern name — same free-text mark `click-world`'s `mark` resolves), `until` (weekday name, Monday..Sunday) | (recruitment epic H1 harness): rent a room at a named tavern, night after night, until the given weekday — what a retail player does waiting for a sailing day INDOORS, where `rest`'s own `until:` loop (steward 2026-09-11, just above) is refused by a nearby hostile at an outdoor rest spot (`rest: there are hostile enemies near`, the exact wall the C2 dragon-egg cards hit at Mist's dock, stop rule) | blind-replayable | original: a player would click the tavern door, then the "Rent room for N gold" line, and repeat; fork: repeats the SAME real `click-world`+`dialog-choice` pair those two verbs already drive — selects the rent option by its real `DIALOGUE_TAVERN_REST` id (not a hardcoded index 0), so a house whose main dialogue doesn't offer it at all (not a tavern, e.g. The Adventurer's Inn — R4, its own `listDialogueOptions()` is always empty) GAPs honestly instead of misfiring against whatever that house's slot 0 actually is; bounded at 7 nights, same "give up and name it" shape `rest`'s own `until:` loop already uses |
| `grant-guild-membership` | `guild` (string, minimal by-name map, currently only `elements`) | grant the active character a magic guild's membership award directly | fork-only | the NPC guild-join dialogue (`DIALOGUE_MAGIC_GUILD_JOIN`, NPCTopics.cpp) that normally leads to this is out of this rung's scope — calls the exact same real award-grant API that dialogue's own successful-purchase branch calls (`Character::SetVariable(VAR_Award, ...)`), skipping only the gold payment and dialogue navigation leading up to it |
| `open-spellbook` | `page` (string, optional, minimal by-name map of all 9 school names) | open the real spellbook, optionally switching to a named school's page | blind-replayable | presses only real production buttons — `Game_CastSpell` (the same one `EngineController::castSpell` itself presses on its way in) and, if `page` is given, that school's own `SpellBook_School{n}` tab button (`GUIWindow_Spellbook::openSpellbookPage`, UISpellbook.cpp) — never presses a `SpellBook_Spell{index}` button or opens a targeting UI, so unlike `cast-spell` it has no 3D-viewport-raycast step to shortcut around |
| `ui-msg` | `msg` (numeric `UIMSG_*` value, e.g. `"200"`, OR an enum name like `"UIMSG_OpenQuestBook"`/`"OpenQuestBook"` — `uiMessageTypeByName`'s own minimal by-name map, extend only as a scenario needs another name), `param1`/`param2` (optional int, default 0) | open any screen with a message handler directly, by posting its `UIMSG_*` id | fork-only | posts straight through `engine->_messageQueue->addMessageCurrentFrame` — the same queue a real UI button click's own handler posts through (`GUIButton::Click`), then settles a few frames so `processQueuedMessages()` (Application/Game.cpp) actually drains it before the next step/checkpoint. No do-verb on the original-side executor can post a raw engine message (only real key/mouse events), so this stays fork-only even though the ids themselves are proven byte-identical to the retail original's own scheme via MMExtension injection (solution retired, see git history) — a legitimate direct-open shortcut for any screen with a message handler, not a fork-only invention. One verb replaces what would otherwise be a whole walk-to/click-ui route for any such screen |

## Example

`scenarios/example/ravenshore-inn-first-visit.yaml` — the design doc's own §2 example,
transcribed verbatim as a real, schema-valid file. **Illustrative only**: it is not wired to any
executor, the referenced project data and canon/ravenshore-inn-interior.png do
not need to exist yet, and the `masks: [npc-name-text]` entry names a region that would live in
a future `tools/comparison-harness/masks/house-interior.json` this ticket does not create. Its only job is to prove the
schema is real and parseable — run the validator on it (see below).

`scenarios/combat/spawn-melee-basic.yaml` — the first real, wired-up `backend:
fork-only` scenario: `seed_rng` + `spawn` a real MM8 monster (`"Lizardmen Warrior A"`), toggle
turn-based, attack to resolution, assert the combat facts above. Replayed by
`GAME_TEST(MM8, ScenarioReplay_SpawnMeleeBasic)`; deterministic across runs (same seed → same
`enemy_type`/`enemy_present`/`combat_over`/`xp_delta_positive` every time) - see
project notes for the two actual
replay runs that proved it.

`scenarios/combat/indoor-melee-basic.yaml` — same `backend: fork-only` shape as
`spawn-melee-basic.yaml`, but `setup: use_door` first moves the party into a real indoor `.blv`
dungeon (Uplifted Library, reusing own door pair) before `setup: spawn` runs, so the
fight itself exercises indoor BLV actor AI/pathing instead of outdoor ODM. Replayed by
`GAME_TEST(MM8, ScenarioReplay_IndoorMeleeBasic)`; deterministic (same seed → same
`enemy_type`/`enemy_present`/`combat_over`/`party_hp_decreased` every time) — see
project notes for why it doesn't spawn one of the
dungeon's own native monsters.

`scenarios/dungeons/indoor-interactables.yaml` — same `backend: fork-only` shape,
`teleport-map`s into two different `.blv` dungeons (picked by data fact, same "walk every map"
approach `IndoorDeltaRestore` uses) to exercise `open-chest` (a real untrapped content chest, then
a real trapped one) and `trigger-door`. Replayed by
`GAME_TEST(MM8, ScenarioReplay_IndoorInteractables)`; deterministic (same chest/door outcomes
every time, no `seed_rng` needed — the default character has 0 Trap Disarm skill, so the trapped
chest's disarm check is not RNG-dependent) — see
project notes for the per-dungeon interactable survey.

`scenarios/quest/rohtnax-find-isthric.yaml` + `scenarios/quest/languid-anointed-potion.yaml`
 — same `backend: fork-only` shape, quest-chain coverage (epic off-ladder in
`curriculum-status.py`, a different epic from own 7-rung ladder): `speak-npc` opens a
real quest-giver's dialogue directly, `dialog-choice` drives accept/turn-in, `quest_active_<n>`/
`quest_done_<n>` assert the real `pParty->_questBits` flip. The second one adds `give-item` +
`inventory_has_item_<id>` to prove a turn-in dialogue genuinely gated on party inventory (not just
a quest-bit check) — see project notes for why it picked Languid's quest over
the sibling "bring ingredients" family (a real, still-unimplemented `CheckItemsCount`/`RemoveItems`
opcode pair).

`scenarios/quest/aislen-cure-disease.yaml` — same `backend: fork-only` shape, quest rung
3: a real intermediate QBit (108) gating a later dialogue stage, set by six DIFFERENT hut NPCs'
dialogue rather than by the same NPC's own accept — the six real hut-delivery events all sit in
the already-filed [[]] eventId-dispatch collision range, so they're replaced by a single
`set-qbit: 108` (same precedent as `rohtnax-find-isthric.yaml`'s own workaround for the same bug);
Aislen's own accept/turn-in dialogue is real and unaffected. See project notes.

`scenarios/quest/thistle-potion-of-pure-speed.yaml` — closes the "bring ingredients"
gap found+filed: `CheckItemsCount`/`RemoveItems` were both `assert(false)` stubs, now
implemented (party-wide item-id-range tally/removal, mirroring `EVENT_Subtract`'s own party-wide
`VAR_PlayerItemInHands` scan). No new do-verb/fact — reuses `give-item`/`inventory_has_item_<id>`
 across three independent ingredient ranges. See project notes.

`scenarios/economy/bank-roundtrip-across-save.yaml` (epic rung 3) — bank
deposit/withdraw round-trip across a save: new `deposit-bank-gold`/`withdraw-bank-gold`/
`save-game`/`load-game` do-verbs + the `bank_gold` fact (see both sections above). No RNG
involved (unlike `shop-buy-sell.yaml`), so no `setup: seed_rng` needed. See
(its solution doc was retired by the garden pass; git history has it).

`scenarios/ui/open-screens-by-uimsg.yaml` — the `ui-msg` do-verb's own demo: opens
`UIMSG_OpenQuestBook` by numeric id, then `UIMSG_OpenAutonotes` by name, asserting each screen's
own `screen` fact (`quest-book`/`autonotes` — new `SCREEN_BOOKS` sub-cases keyed on
`pGUIWindow_CurrentMenu->eWindowType`, that fact's other cases documented above). See
(the `ui-msg` do-verb; its doc was retired by the garden pass, git history has it).

## Related directories

- `scenarios/` — scenario YAML files, this doc's subject.
- `canon/` — checkpoint screenshots recorded from the original. Sibling in spirit to
  `reference-screenshots/` but is the *executable* corpus the verifier diffs against, not a
  docs-browsing cache.
- project data — in-game save files used as scenario `precondition: { save: ... }` values.
- project data — pre-recorded waypoint files for `walk-to` (exact format is child 3's, the
  original-side driver ticket).
- `masks/` — Visual Oracle mask JSON, reused verbatim; see `tools/comparison-harness/masks/create-character.json`.

## Validator

`tools/comparison-harness/scripts/validate_scenario.py <path.yaml>` loads the file as YAML and checks that the required
top-level keys and each step's/checkpoint's required fields are present. It is deliberately
dumb — no verb-specific field validation beyond presence, no schema library dependency — its
only job is to make children 4/5's self-verify mechanical instead of eyeballed. Exit 0 and
prints `OK` on success; exit 1 with the missing-key path on failure. Also validates `backend`
(only `fork-only` or unset), `setup` (only on a `fork-only` scenario, each op's own required
fields), relaxes/tightens `checkpoints[].screenshot`/`facts` per backend, and validates
`metamorphic[]` (— unknown `kind`, an out-of-range checkpoint reference, missing
`preserved_by`; see that section above).

```
$ python3 tools/comparison-harness/scripts/validate_scenario.py scenarios/example/ravenshore-inn-first-visit.yaml
OK: scenarios/example/ravenshore-inn-first-visit.yaml
```
