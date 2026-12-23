// SPDX-License-Identifier: MIT
// Part of the MM8 player program (project notes): the engine in serve mode, player-level commands only.
#include <fmt/format.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <queue>
#include <ranges>
#include <regex>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <thread>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>
#include <cctype>
#include <magic_enum.hpp>

#include "Engine/Evt/EvtVariables.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Tables/QuestTable.h"
#include "Engine/Tables/RosterTable.h"
#include "GUI/UI/Houses/Training.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Benchmark/JsonQuote.h"
#include "Engine/Benchmark/MapView.h"
#include "Library/Json/Json.h"
#include "ScenarioReplay.h"

#include "GUI/GUIProgressBar.h"
#include "GUI/UI/UIPopup.h"

namespace mm8replay {

std::string jsonQuote(std::string_view s) {
    return bench::jsonQuote(s);
}

// `facts`' values are pre-formatted JSON fragments (already quoted for strings, bare for numbers
// and arrays) - the caller decides the JSON type, this just concatenates.
void writeFactsJson(const std::filesystem::path &path, const std::vector<std::pair<std::string, std::string>> &facts) {
    std::ofstream factsFile(path, std::ios::binary);
    factsFile << "{\n";
    for (size_t i = 0; i < facts.size(); i++)
        factsFile << "  \"" << facts[i].first << "\": " << facts[i].second << (i + 1 < facts.size() ? "," : "") << "\n";
    factsFile << "}\n";
}

int countDifferingPixels(const RgbaImage &l, const RgbaImage &r) {
    if (l.width() != r.width() || l.height() != r.height())
        return 0;

    int result = 0;
    std::span<const Color> lhs = l.pixels();
    std::span<const Color> rhs = r.pixels();
    for (size_t i = 0; i < lhs.size(); i++)
        if (!(lhs[i] == rhs[i]))
            result++;
    return result;
}

// Pixels a surface contributes to THE STORED FRAME: the re-draw must both lose the pixel when the
// surface is suppressed AND have reproduced the stored frame exactly at that pixel. The second
// condition is what keeps the attribution about the frame that was actually kept on disk: where a
// re-draw doesn't reproduce it (a fullscreen UI screen the forced world draw shows through, an
// actor whose animation phase moved on), those pixels say nothing about the stored frame and are
// not counted for either surface.
int countAttributedPixels(const RgbaImage &stored, const RgbaImage &baseline, const RgbaImage &suppressed) {
    if (stored.width() != baseline.width() || stored.height() != baseline.height())
        return 0;
    if (baseline.width() != suppressed.width() || baseline.height() != suppressed.height())
        return 0;

    int result = 0;
    std::span<const Color> storedPixels = stored.pixels();
    std::span<const Color> basePixels = baseline.pixels();
    std::span<const Color> suppressedPixels = suppressed.pixels();
    for (size_t i = 0; i < basePixels.size(); i++)
        if (!(basePixels[i] == suppressedPixels[i]) && storedPixels[i] == basePixels[i])
            result++;
    return result;
}

// Must run inside `runGameRoutine` - both the GL readback and the re-draw need the game thread.
//
// `MakeFullScreenshot()` only reads the framebuffer back, so a "what would this frame look like
// without surface X" capture needs a real re-draw of the CURRENT game state, without advancing any
// game logic (this must measure this checkpoint's own frame, not the next one's).
//
// That re-draw is `Engine::Draw()` minus its last two steps: `drawOverlay()` + `swapBuffers()` are
// deliberately NOT called. `EngineControlComponent::swapBuffers` is where a game routine is run in
// the first place, so calling it from inside one re-enters it and yields control back to the test
// thread mid-routine - the test then reads its result variable before the routine has assigned it
// (measured: assertions fired on a default-constructed struct while the captures kept running).
// `BeginScene3D` (from `drawWorld`) clears colour+depth, so the frame is fully re-composed rather
// than drawn over the previous one, and `flushAndScale` flushes the pending 2D/text batches the
// HUD leaves queued.
//
// The re-draw forces the world layer on (`Engine::setWorldDrawForced`) for the duration: on a
// house / spellbook / character screen the engine stops re-drawing the level and just leaves the
// last drawn world sitting in the framebuffer around the UI panel - plainly visible in the stored
// frame (e.g. `training-fee-and-gate/step1` shows the island through the viewport next to the
// trainer's panel). Without forcing it, the re-draw would clear that viewport and report 0 %
// terrain on a frame that visibly carries it - measured: 9 of 79 frames, exactly the ones §4d
// attributes 21-30 % terrain to.
//
// `noisePx` is this run's own control: two consecutively taken unsuppressed captures of this same
// checkpoint, i.e. what varies between two renders of one state with no surface suppressed at all
// (the wall-clock-derived animation phase §2 measured as this corpus's run-to-run jitter). The
// separate question of whether the re-draw reproduces the stored frame is not folded in here - it
// is handled per pixel, by `countAttributedPixels`, which is strictly sharper than any whole-frame
// ratio: on `spellbook-page-state/step2` the forced world draw shows through a fullscreen
// spellbook, and every pixel it "attributes" to terrain is a pixel where the stored frame shows
// the book instead - so the attribution goes to ~0 rather than reporting a witness that isn't
// there, while a stale-world house frame (whose ground the re-draw does reproduce pixel for pixel)
// keeps its real share.
SurfaceAttribution attributeSurfaces(const RgbaImage &storedFrame) {
    auto capture = [](RenderSurfaces suppressed) {
        render->setSurfaceSuppression(suppressed);
        engine->setWorldDrawForced(true);
        engine->drawWorld();
        engine->drawHUD();
        render->flushAndScale();
        RgbaImage result = render->MakeFullScreenshot();
        engine->setWorldDrawForced(false);
        render->setSurfaceSuppression({});
        return result;
    };

    // Order matters: the LAST capture is an unsuppressed one, and deliberately so. A capture leaves
    // its frame in the framebuffer, and a screen that pauses world drawing (house, quick reference)
    // keeps showing whatever is in there - so ending on a suppressed capture hands the next such
    // checkpoint a stored frame with that surface missing. Measured before this was fixed:
    // `learn-spell-at-guild/step2`'s stored frame lost every palm tree and NPC its own step1 shows
    // from the same vantage.
    RgbaImage baseline = capture({});
    RgbaImage noTerrain = capture(RENDER_SURFACE_OUTDOOR_TERRAIN);
    RgbaImage noSprites = capture(RENDER_SURFACE_SPRITE_LAYER);
    RgbaImage control = capture({});

    SurfaceAttribution result;
    result.totalPx = baseline.width() * baseline.height();
    result.noisePx = countDifferingPixels(baseline, control);
    result.terrainPx = countAttributedPixels(storedFrame, baseline, noTerrain);
    result.spritePx = countAttributedPixels(storedFrame, baseline, noSprites);
    return result;
}

void writeSurfacesJson(const std::filesystem::path &path, const SurfaceAttribution &attribution) {
    auto pct = [&](int px) {
        return attribution.totalPx > 0 ? 100.0 * px / attribution.totalPx : 0.0;
    };

    writeFactsJson(path, {
        {"total_px", std::to_string(attribution.totalPx)},
        {"terrain_px", std::to_string(attribution.terrainPx)},
        {"terrain_pct", fmt::format("{:.2f}", pct(attribution.terrainPx))},
        {"sprite_px", std::to_string(attribution.spritePx)},
        {"sprite_pct", fmt::format("{:.2f}", pct(attribution.spritePx))},
        {"noise_px", std::to_string(attribution.noisePx)},
        {"noise_pct", fmt::format("{:.2f}", pct(attribution.noisePx))},
    });
}

InvariantState captureInvariantState() {
    InvariantState state;
    state.gold = pParty->GetGold();
    state.position = pParty->pos;
    state.location = pMapTable->pInfos[engine->_currentLoadedMapId].name;
    state.turnBased = pParty->bTurnBasedModeOn;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        state.characters.push_back({c.name, c.GetHealth(), c.GetMaxHealth(), c.GetMana(), c.GetMaxMana()});
    }
    return state;
}

void writeInvariantsJson(const std::filesystem::path &path, const InvariantState &state) {
    std::string characters = "[";
    for (size_t i = 0; i < state.characters.size(); i++) {
        const InvariantCharacterState &c = state.characters[i];
        if (i > 0)
            characters += ", ";
        characters += fmt::format("{{\"name\": {}, \"hp\": {}, \"max_hp\": {}, \"sp\": {}, \"max_sp\": {}}}",
                                   jsonQuote(c.name), c.hp, c.maxHp, c.sp, c.maxSp);
    }
    characters += "]";

    writeFactsJson(path, {
        {"gold", std::to_string(state.gold)},
        {"position", fmt::format("[{}, {}, {}]", state.position.x, state.position.y, state.position.z)},
        {"location", jsonQuote(state.location)},
        {"turn_based", state.turnBased ? "true" : "false"},
        {"characters", characters},
    });
}

bool envDumpSituation() {
    const char *value = std::getenv("MM8_SCENARIO_DUMP_SITUATION");
    return value && std::string_view(value) == "1";
}

std::string situationScreenName() {
    switch (current_screen_type) {
      case SCREEN_GAME:            return pParty->bTurnBasedModeOn ? "combat" : "world";
      case SCREEN_HOUSE:           return "house-interior";
      case SCREEN_CHARACTERS:      return "character-record";
      case SCREEN_NPC_DIALOGUE:    return "npc-dialogue";
      case SCREEN_BRANCHLESS_NPC_DIALOG: return "npc-dialogue-branchless";
      case SCREEN_REST:            return "rest";
      case SCREEN_SPELL_BOOK:      return "spellbook";
      case SCREEN_BOOKS:           return "book";
      case SCREEN_CHEST:           return "chest";
      case SCREEN_CHEST_INVENTORY: return "chest-inventory";
      case SCREEN_SHOP_INVENTORY:  return "shop-inventory";
      case SCREEN_MENU:            return "menu";
      case SCREEN_PARTY_CREATION:  return "party-creation";
      default:
        return fmt::format("screen{}", static_cast<int>(current_screen_type));
    }
}

std::string polygonTypeName(PolygonType type) {
    switch (type) {
        case POLYGON_Floor:                  return "floor";
        case POLYGON_Ceiling:                return "ceiling";
        case POLYGON_VerticalWall:           return "wall";
        case POLYGON_InBetweenFloorAndWall:  return "in-between-floor-wall";
        case POLYGON_InBetweenCeilingAndWall: return "in-between-ceiling-wall";
        default:                             return "unknown";
    }
}

// The brief's own contact key - words/numbers only, no `vertices` array (that stays in
// movement-log.ndjson, where a paste-into-the-ticket line rather than the model itself reads it).
std::string compactContactJson(const ContactGeometry &g, const FreeDirection &freeDir) {
    if (g.kind == "none")
        return "null";
    std::string json = fmt::format("{{\"kind\": {}, \"description\": {}", jsonQuote(g.kind), jsonQuote(g.oneLine));
    if (g.kind == "face") {
        json += fmt::format(", \"polygon_type\": {}, \"extent_xy\": {:.0f}, \"extent_z\": {:.0f}",
                            jsonQuote(g.polygonType), g.extentXY, g.extentZ);
        if (g.sectorId >= 0)  // indoors only (`buildContactGeometry`'s OBJECT_Face/`pIndoor` branch)
            json += fmt::format(", \"sector_id\": {}", g.sectorId);
        if (g.doorId >= 0)
            json += fmt::format(", \"door_id\": {}", g.doorId);
    } else if (g.kind == "decoration") {
        json += fmt::format(", \"radius\": {:.0f}, \"height\": {:.0f}", g.decorationRadius, g.decorationHeight);
    } else if (g.kind == "actor") {
        json += fmt::format(", \"hostility\": {}, \"hp\": {}, \"max_hp\": {}",
                            jsonQuote(g.hostility), g.actorHp, g.actorMaxHp);
    }
    if (freeDir.found)
        // (epic C8): `x`/`y` alongside the existing bearing/distance - the
        // engine's own probed endpoint, ready to hand straight to `walk-toward`'s `x`/`y` waypoint
        // form. bearing_deg/distance stay for readability; x/y are what a `walk-toward` step reads.
        json += fmt::format(", \"nearest_free_direction\": {{\"bearing_deg\": {:.0f}, \"distance\": {:.0f}, "
                            "\"x\": {:.0f}, \"y\": {:.0f}}}",
                            freeDir.bearingDeg, freeDir.distance, freeDir.x, freeDir.y);
    json += "}";
    return json;
}

// `to_x`/`to_y` are the corridor's own destination (`g_corridorGoal`) - the same absolute frame
// every `x`/`y` below is in, so a `walk-via` waypoint can be built directly from these numbers
// (e.g. offset from a corridor actor's own `x`/`y` toward `to_x`/`to_y`) without the model needing
// its own live position (deliberately not on this card - see `state_card.py`'s own module note).
std::string corridorJson(const std::vector<CorridorActor> &corridor, const Vec3f &to) {
    std::string json = fmt::format("{{\"to_x\": {:.0f}, \"to_y\": {:.0f}, \"actors\": [", to.x, to.y);
    for (size_t i = 0; i < corridor.size(); i++) {
        if (i > 0)
            json += ", ";
        const CorridorActor &c = corridor[i];
        json += fmt::format(
            "{{\"index\": {}, \"name\": {}, \"hostile\": {}, \"dist_along\": {:.0f}, \"side\": {}, "
            "\"offset\": {:.0f}, \"moving\": {}, \"heading_rel_path\": {}, \"x\": {:.0f}, \"y\": {:.0f}}}",
            c.index, jsonQuote(c.name), c.hostile ? "true" : "false", c.distAlong, jsonQuote(c.side),
            c.offset, c.moving ? "true" : "false", jsonQuote(c.headingRelPath), c.x, c.y);
    }
    json += "]}";
    return json;
}

std::string routeJson(const EngineRoute &r, const Vec3f &to) {
    if (!r.found)
        return "null";
    size_t cap = std::min<size_t>(4, r.waypoints.size());  // C5's own 4096B card budget - the engine
                                                           // keeps the full route for execution
    std::string json = fmt::format(
        "{{\"to_x\": {:.0f}, \"to_y\": {:.0f}, \"length_units\": {:.0f}, \"waypoints_n\": {}, "
        "\"truncated\": {}, \"plan_ms\": {:.2f}, \"probes\": {}, \"waypoints\": [",
        to.x, to.y, r.lengthUnits, r.waypoints.size(), r.truncated ? "true" : "false", r.planMs, r.probes);
    for (size_t i = 0; i < cap; i++) {
        if (i > 0)
            json += ", ";
        json += fmt::format("[{:.0f}, {:.0f}]", r.waypoints[i].x, r.waypoints[i].y);
    }
    json += "], \"planned_around\": [";
    for (size_t i = 0; i < r.plannedAround.size(); i++) {
        if (i > 0)
            json += ", ";
        json += fmt::format("{}", r.plannedAround[i]);
    }
    json += "]}";
    return json;
}

// Which live, hostile actors are within `g_situationHostileRangeR` right now - no diff, no emit.
// Shared by `observeEvents` (the real diff) and by the resume path (reseed fresh - see the
// `inRangeHostiles` comment above).
std::set<int> currentInRangeHostiles() {
    std::set<int> result;
    for (Actor &actor : pActors) {
        if (actor.IsNotAlive())
            continue;
        if (actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY)
            continue;
        if ((actor.pos - pParty->pos).length() <= g_situationHostileRangeR)
            result.insert(actor.id);
    }
    return result;
}

// same shape as `currentInRangeHostiles`, at the narrower interference distance -
// capped at `g_situationHostileRangeR` itself, never wider than it: interference is a closer
// SUBSET of "known about", so a scenario that shrinks R to isolate itself from the hostile-range
// events channel entirely (e.g. `WalkViaStopsOnCorridorChanged`'s own `hostile_range: 20`, to test
// the corridor mechanism alone) must shrink interference right along with it, not leave a
// fixed-250 back door into the very event class R=20 was set to suppress.
std::set<int> currentInterferingHostiles() {
    std::set<int> result;
    float threshold = std::min(kHostileInterferenceDist, g_situationHostileRangeR);
    for (Actor &actor : pActors) {
        if (actor.IsNotAlive())
            continue;
        if (actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY)
            continue;
        if ((actor.pos - pParty->pos).length() <= threshold)
            result.insert(actor.id);
    }
    return result;
}

std::vector<int> currentMemberHp() {
    std::vector<int> hp;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        hp.push_back(pParty->pCharacters[i].GetHealth());
    return hp;
}

std::set<int> currentSetQBits() {
    std::set<int> bits;
    for (int b = static_cast<int>(QBIT_FIRST); b <= static_cast<int>(QBIT_LAST); b++)
        if (pParty->_questBits[static_cast<QuestBit>(b)])
            bits.insert(b);
    return bits;
}

// (Re)seeds the baseline from CURRENT engine state with no events emitted - the only correct
// behavior the first time a replay ever observes state (there is nothing to diff against yet) and
// across a snapshot/resume boundary (AC2: events after resume are relative to step N, not to
// process start - see `readEventBaselineCtx` below, this file's resume-side counterpart).
// the conditions a party member can be stopped by, as (party member, Condition) pairs.
std::set<std::pair<int, int>> currentHeldConditions() {
    static constexpr Condition kStoppingConditions[] = {CONDITION_PARALYZED, CONDITION_SLEEP, CONDITION_PETRIFIED,
                                                        CONDITION_UNCONSCIOUS};
    std::set<std::pair<int, int>> held;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        for (Condition condition : kStoppingConditions)
            if (pParty->pCharacters[i].conditions.has(condition))
                held.insert({i, static_cast<int>(condition)});
    return held;
}

void seedEventBaseline() {
    g_eventBaseline.mapName = pMapTable->pInfos[engine->_currentLoadedMapId].name;
    g_eventBaseline.screenName = situationScreenName();
    g_eventBaseline.memberHp = currentMemberHp();
    g_eventBaseline.heldConditions = currentHeldConditions();
    g_eventBaseline.setQBits = currentSetQBits();
    g_eventBaseline.inRangeHostiles = currentInRangeHostiles();
    g_eventBaseline.interferingHostiles = currentInterferingHostiles();
    g_eventBaseline.seeded = true;
    g_pendingEvents.clear();
}

// Diffs live engine state against the last-observed baseline, appends any new event to
// `g_pendingEvents`, then updates the baseline to the current reading. Called from every real
// movement tick (`logMovementTick`, existing per-tick hook - the natural place to catch
// a change as it happens) AND right before every dump (`writeSituationJson` itself), so a change
// with no intervening walk tick (a dialogue click, a teleport, a `set-qbit` step) is still caught
// before its own checkpoint's dump. Idempotent by construction: calling this twice with no engine
// state change in between appends nothing the second time (invariant: reading the dump twice must
// not duplicate or clear events ambiguously).
// what is hurting the party right now, in engine terms - the water/lava flags the engine
// itself sets for drowning/burning, else the nearest hostile actor's internal name.
static std::string damageCauseNow() {
    if (pParty->uFlags & PARTY_FLAG_WATER_DAMAGE)
        return "drowning";
    if (pParty->uFlags & PARTY_FLAG_BURNING)
        return "burning";
    std::string best = "damage";
    float bestDist = 1e30f;
    for (int actorId : currentInRangeHostiles()) {
        for (Actor &actor : pActors) {
            if (actor.id != actorId || actor.monsterId == MONSTER_INVALID)
                continue;
            float dist = (actor.pos - pParty->pos).length();
            if (dist < bestDist) {
                bestDist = dist;
                best = pMonsterStats->infos[actor.monsterId].internalName;
            }
        }
    }
    return best;
}

// A verb that ticks without moving (`wait-ticks`) never reaches `observeEvents`' hp-drop edge, and the
// engine revives a wiped party inside the tick, so the threat is sampled before the tick instead.
void noteThreatCause() {
    std::string cause = damageCauseNow();
    if (cause != "damage")
        g_lastDamageCause = std::move(cause);
}

void observeEvents() {
    if (!g_eventBaseline.seeded) {
        seedEventBaseline();
        return;
    }

    std::string mapName = pMapTable->pInfos[engine->_currentLoadedMapId].name;
    if (mapName != g_eventBaseline.mapName) {
        g_pendingEvents.push_back(fmt::format(
            "{{\"type\": \"map-changed\", \"from\": {}, \"to\": {}}}",
            jsonQuote(g_eventBaseline.mapName), jsonQuote(mapName)));
        g_eventBaseline.mapName = mapName;
    }

    std::string screenName = situationScreenName();
    if (screenName != g_eventBaseline.screenName) {
        g_pendingEvents.push_back(fmt::format(
            "{{\"type\": \"screen-changed\", \"from\": {}, \"to\": {}}}",
            jsonQuote(g_eventBaseline.screenName), jsonQuote(screenName)));
        g_eventBaseline.screenName = screenName;
    }

    std::vector<int> hp = currentMemberHp();
    for (size_t i = 0; i < hp.size() && i < g_eventBaseline.memberHp.size(); i++) {
        if (hp[i] < g_eventBaseline.memberHp[i]) {
            g_lastDamageCause = damageCauseNow();
            g_pendingEvents.push_back(fmt::format(
                "{{\"type\": \"damage-taken\", \"member\": {}, \"amount\": {}}}",
                jsonQuote(pParty->pCharacters[i].name), g_eventBaseline.memberHp[i] - hp[i]));
        }
    }
    g_eventBaseline.memberHp = std::move(hp);

    // under the executor, party hp crossing below half pauses a walk once per crossing (the walk's own stop).
    const bool partyLow = partyBelowHalfHp();
    if (partyLow && !g_eventBaseline.partyLow && g_executorMode)
        g_pendingEvents.push_back(fmt::format("{{\"type\": \"hp-low\", \"hp\": {}, \"max_hp\": {}}}", partyHpNow(), partyMaxHp()));
    g_eventBaseline.partyLow = partyLow;

    // Reported only under the executor, the one mode that pauses on it.
    std::set<std::pair<int, int>> held = currentHeldConditions();
    for (const auto &[member, condition] : held) {
        if (!g_eventBaseline.heldConditions.count({member, condition}) && g_executorMode)
            g_pendingEvents.push_back(fmt::format(
                "{{\"type\": \"condition-gained\", \"member\": {}, \"condition\": {}}}",
                jsonQuote(pParty->pCharacters[member].name),
                jsonQuote(std::string(magic_enum::enum_name(static_cast<Condition>(condition))))));
    }
    g_eventBaseline.heldConditions = std::move(held);

    std::set<int> setQBits = currentSetQBits();
    for (int bit : setQBits) {
        if (!g_eventBaseline.setQBits.count(bit))
            g_pendingEvents.push_back(fmt::format("{{\"type\": \"milestone-qbit-set\", \"bit\": {}}}", bit));
    }
    g_eventBaseline.setQBits = std::move(setQBits);

    std::set<int> inRange = currentInRangeHostiles();
    for (int actorId : inRange) {
        if (g_eventBaseline.inRangeHostiles.count(actorId))
            continue;
        for (Actor &actor : pActors) {
            if (actor.id != actorId)
                continue;
            std::string name = actorTypeName(actor);
            float dist = (actor.pos - pParty->pos).length();
            g_pendingEvents.push_back(fmt::format(
                "{{\"type\": \"actor-hostile-in-range\", \"name\": {}, \"dist\": {:.1f}, \"index\": {}}}",
                jsonQuote(name), dist, actorId));
            break;
        }
    }
    g_eventBaseline.inRangeHostiles = std::move(inRange);

    // a SEPARATE edge, one tier closer - an actor already known (above) can still cross
    // `kHostileInterferenceDist` later, and that later crossing is the one `firstInterferingEvent`
    // actually needs a fresh, accurate `dist` for.
    std::set<int> interfering = currentInterferingHostiles();
    for (int actorId : interfering) {
        if (g_eventBaseline.interferingHostiles.count(actorId))
            continue;
        for (Actor &actor : pActors) {
            if (actor.id != actorId)
                continue;
            std::string name = actorTypeName(actor);
            float dist = (actor.pos - pParty->pos).length();
            g_pendingEvents.push_back(fmt::format(
                "{{\"type\": \"actor-hostile-in-range\", \"name\": {}, \"dist\": {:.1f}, \"index\": {}}}",
                jsonQuote(name), dist, actorId));
            break;
        }
    }
    // (MM8.WalkTowardFreeDirectionWaypoint fix): UNION, not replace. Measured live: an
    // actor can briefly exceed `kHostileInterferenceDist` mid-BURST (98 -> >250 -> 229.7 units,
    // three sub-ticks inside a single `execWalkToward` burst - ordinary path-turning noise as the
    // party re-orients toward a new goal, not a real retreat-then-return), which a REPLACING
    // baseline evicts and then re-admits as spuriously "new" the moment it dips back under. A
    // genuine re-approach after the party has actually moved on to a later leg/checkpoint still
    // fires correctly, because `seedEventBaseline()` (leg/checkpoint boundaries) always reseeds
    // this set from scratch, independent of this union.
    g_eventBaseline.interferingHostiles.insert(interfering.begin(), interfering.end());
}

std::string walkTowardJson(const WalkTowardOutcome &o) {
    if (!o.ran)
        return "null";
    std::string json = fmt::format(
        "{{\"target\": {}, \"stopped_because\": {}, \"distance_closed\": {:.1f}, "
        "\"distance_remaining\": {:.1f}, \"ticks\": {}, \"max_ticks\": {}, \"fights_fought\": {}",
        jsonQuote(o.target), jsonQuote(o.stoppedBecause), o.distanceClosed, o.distanceRemaining,
        o.ticksElapsed, o.maxTicks, o.fightsFought);
    if (o.stoppedBecause == "event")
        json += fmt::format(", \"event\": {}", jsonQuote(o.eventType));
    if (o.stoppedBecause == "blocked")
        json += fmt::format(", \"blocked_by\": {}", jsonQuote(o.blockedBy));
    json += ", \"detours\": [";
    for (size_t i = 0; i < o.detours.size(); i++) {
        if (i > 0)
            json += ", ";
        json += fmt::format("{{\"around\": {}, \"side\": {}}}", jsonQuote(o.detours[i].around),
                            jsonQuote(o.detours[i].side));
    }
    json += "]}";
    return json;
}

std::string walkViaJson(const WalkViaOutcome &o) {
    if (!o.ran)
        return "null";
    std::string json = fmt::format(
        "{{\"legs_done\": {}, \"legs_total\": {}, \"stopped_because\": {}, \"distance_closed\": {:.1f}, "
        "\"distance_remaining\": {:.1f}, \"detours\": {}",
        o.legsDone, o.legsTotal, jsonQuote(o.stoppedBecause), o.distanceClosed, o.distanceRemaining,
        o.detours.size());
    if (o.stoppedBecause == "event")
        json += fmt::format(", \"event\": {}", jsonQuote(o.eventType));
    if (o.stoppedBecause == "blocked")
        json += fmt::format(", \"blocked_by\": {}", jsonQuote(o.blockedBy));
    json += ", \"remaining_waypoints\": [";
    for (size_t i = 0; i < o.remainingWaypoints.size(); i++) {
        if (i > 0)
            json += ", ";
        json += fmt::format("[{:.0f}, {:.0f}]", o.remainingWaypoints[i].x, o.remainingWaypoints[i].y);
    }
    json += "]}";
    return json;
}

std::string walkRouteJson(const WalkRouteOutcome &o) {
    if (!o.ran)
        return "null";
    std::string json = fmt::format(
        "{{\"legs_done\": {}, \"legs_total\": {}, \"stopped_because\": {}, \"distance_closed\": {:.1f}, "
        "\"distance_remaining\": {:.1f}, \"detours\": {}, \"replanned\": {}, \"replans\": {}, "
        "\"plan_ms\": {:.2f}, \"probes\": {}, \"game_minutes\": {:.1f}",
        o.legsDone, o.legsTotal, jsonQuote(o.stoppedBecause), o.distanceClosed, o.distanceRemaining,
        o.detours.size(), o.replanned ? "true" : "false", o.replans, o.planMs, o.probes, o.gameMinutes);
    if (o.stoppedBecause == "event")
        json += fmt::format(", \"event\": {}", jsonQuote(o.eventType));
    if (o.stoppedBecause == "blocked" || o.stoppedBecause == "replan_failed")
        json += fmt::format(", \"blocked_by\": {}", jsonQuote(o.blockedBy));
    json += ", \"remaining_waypoints\": [";
    for (size_t i = 0; i < o.remainingWaypoints.size(); i++) {
        if (i > 0)
            json += ", ";
        json += fmt::format("[{:.0f}, {:.0f}]", o.remainingWaypoints[i].x, o.remainingWaypoints[i].y);
    }
    json += "]}";
    return json;
}

std::string goToJson(const GoToOutcome &o) {
    if (!o.ran)
        return "null";
    return fmt::format(
        "{{\"target\": {}, \"resolved\": {}, \"kind\": {}, \"stopped_because\": {}, \"reason\": {}, "
        "\"distance_remaining\": {:.0f}, \"distance_closed\": {:.0f}, \"iterations\": {}, \"legs\": {}, "
        "\"replans\": {}, \"fights\": {}, \"pads_ridden\": {}, \"doors_taken\": {}, \"map_changed\": {}, "
        "\"start_map\": {}, \"end_map\": {}, \"game_minutes\": {:.1f}, \"wall_ms\": {:.0f}, \"hp_lost\": {}}}",
        jsonQuote(o.target), jsonQuote(o.resolved), jsonQuote(o.kind), jsonQuote(o.stoppedBecause),
        jsonQuote(o.reason), o.distanceRemaining, o.distanceClosed, o.iterations, o.legs, o.replans, o.fights,
        o.padsRidden, o.doorsTaken, o.mapChanged ? "true" : "false", jsonQuote(o.startMap), jsonQuote(o.endMap),
        o.gameMinutes, o.wallMs, jsonQuote(o.hpLost));
}

std::string attackJson(const AttackOutcome &o) {
    if (!o.ran)
        return "null";
    return fmt::format(
        "{{\"target\": {}, \"outcome\": {}, \"damage_dealt\": {}, \"party_hp_before\": {}, "
        "\"party_hp_after\": {}, \"ticks\": {}, \"max_ticks\": {}}}",
        jsonQuote(o.target), jsonQuote(o.outcome), o.damageDealt, o.partyHpBefore, o.partyHpAfter,
        o.ticksElapsed, o.maxTicks);
}

// Turn queue as the engine holds it: the head is whoever acts next, `ready` is CanAct(), recovery is the
// member's time to recovery (characters) or the monster's recovery time. Empty queue = real-time mode.
std::string turnStateJson() {
    auto actorName = [](const Pid &pid) {
        return fmt::format("{}:{}", pid.type() == OBJECT_Character ? "character" : "monster", pid.id());
    };
    std::string json = fmt::format("{{\"stage\": {}, \"action_points_left\": {}, \"actor\": ",
                                   jsonQuote(std::string(magic_enum::enum_name(pTurnEngine->turn_stage))),
                                   pTurnEngine->uActionPointsLeft);
    if (pTurnEngine->pQueue.empty()) {
        json += "null, \"queue\": []}";
        return json;
    }
    json += jsonQuote(actorName(pTurnEngine->pQueue[0].uPackedID)) + ", \"queue\": [";
    for (size_t i = 0; i < pTurnEngine->pQueue.size(); i++) {
        const TurnBased_QueueElem &elem = pTurnEngine->pQueue[i];
        bool isCharacter = elem.uPackedID.type() == OBJECT_Character;
        bool ready = isCharacter ? pParty->pCharacters[elem.uPackedID.id()].CanAct() : pActors[elem.uPackedID.id()].CanAct();
        Duration recovery = isCharacter ? pParty->pCharacters[elem.uPackedID.id()].timeToRecovery
                                        : pActors[elem.uPackedID.id()].monsterInfo.recoveryTime;
        json += fmt::format("{}{{\"actor\": {}, \"initiative\": {}, \"ready\": {}, \"recovery_ticks\": {}}}",
                            i ? ", " : "", jsonQuote(actorName(elem.uPackedID)), elem.actor_initiative,
                            ready ? "true" : "false", recovery.ticks());
    }
    json += "]}";
    return json;
}

// per-member training state. The trainer is the hall the party is standing in, so `train_level_now` is
// what that hall would do for the member right now: one level up when the XP gate is met and below its cap.
// from the street the trainer is the training hall of the map the party is on, the nearest one when the
// map has two. A map with no hall has no trainer, and the member rows name none.
HouseId trainingHallOnThisMap() {
    if (window_SpeakInHouse && dynamic_cast<GUIWindow_Training *>(window_SpeakInHouse.get()))
        return window_SpeakInHouse->houseId();
    HouseId nearest = HOUSE_INVALID;
    float nearestGap = 0;
    for (const EntranceInfo &entrance : entranceTableForCurrentMap(nullptr)) {
        for (HouseId id : houseTable.indices()) {
            if (houseTable[id].uType != HOUSE_TYPE_TRAINING_GROUND || houseTable[id].name != entrance.houseName)
                continue;
            const float gap = (entrance.centroid - pParty->pos).length();
            if (nearest == HOUSE_INVALID || gap < nearestGap) {
                nearest = id;
                nearestGap = gap;
            }
        }
    }
    return nearest;
}

// the backpack-grid cells the items in `bag` cover, the fill a player reads off the bag.
int bagCellsUsed(const CharacterInventory &bag) {
    int cells = 0;
    for (auto entry : bag.entries())
        if (entry.zone() == INVENTORY_ZONE_GRID)
            cells += entry->inventorySize().w * entry->inventorySize().h;
    return cells;
}

// the item in hand as `{"id", "name"}`, or null when the hand is empty.
std::string cursorItemJson() {
    if (pParty->pPickedItem.itemId == ITEM_NULL)
        return "null";
    return fmt::format("{{\"id\": {}, \"name\": {}}}", static_cast<int>(pParty->pPickedItem.itemId),
                       jsonQuote(pItemTable->items[pParty->pPickedItem.itemId].name));
}

/**
 * @param who                           The member a script line is about, as its last ForPartyMember named it.
 * @return                              The party seats a condition of that line is tested on. A seat nobody sits in gives
 *                                      none. A random member can be anyone, so every seat is returned for it.
 */
static std::vector<int> seatsNamedBy(EvtTargetCharacter who) {
    const int count = pParty->activeCharacterCount();
    std::vector<int> seats;
    if (who == CHOOSE_ACTIVE && pParty->hasActiveCharacter()) {
        seats.push_back(pParty->activeCharacterIndex());
    } else if (who == CHOOSE_PLAYER5) {
        if (count > 4)
            seats.push_back(4);
    } else if (who >= CHOOSE_PLAYER1 && who <= CHOOSE_PLAYER4) {
        if (std::to_underlying(who) < count)
            seats.push_back(std::to_underlying(who));
    } else {
        for (int seat = 0; seat < count; seat++)
            seats.push_back(seat);
    }
    return seats;
}

// how far a player judges a thing on screen: arm's length, near, a walk away, far. The buckets are
// `RANGE_STEPS` of project data
static const char *coarseRange(float dist) {
    if (dist <= 407.0f)
        return "melee";
    if (dist <= 1024.0f)
        return "near";
    return dist <= 3072.0f ? "medium" : "far";
}

// The monster's health bar, in percent: the popup draws it for every monster, identified or not.
static int healthPct(const Actor &actor) {
    return actor.monsterInfo.hp > 0 ? std::clamp<int>(static_cast<int>(actor.hp) * 100 / static_cast<int>(actor.monsterInfo.hp), 0, 100) : 0;
}

// a secret face is outlined only while the party's Perception reaches twice the map's difficulty (the renderer's
// `is_saturate_faces`), so a public secret door and its house are unlisted until then.
static bool secretFaceHidden(const BLVFace &face) {
    return g_publicView && (face.attributes & FACE_IsSecret) && !pParty->checkPartyPerceptionAgainstCurrentMap();
}

// beyond the camera's far clip nothing is drawn, so the public view lists nothing past it.
static bool beyondRenderDistance(Vec3f at) {
    return g_publicView && viewDepth(at) > pCamera3D->GetFarClip();
}

// A clickable indoor face with another clickable event's face right beside it is part of a console (buttons and crystals), which a
// player sees as such. A lone clickable wall panel stays unlisted: it looks like the wall until the map outlines it.
static bool consoleFace(const BLVFace &face) {
    if (!(face.attributes & FACE_CLICKABLE) || uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor)
        return false;
    const Vec3f c = face.boundingBox.center();
    int sameEventFaces = 0;
    for (const BLVFace &other : pIndoor->faces) {
        if (other.eventId == face.eventId && (other.attributes & FACE_CLICKABLE) && distance3D(other.boundingBox.center(), c) <= 200.0f)
            sameEventFaces++;
        else if (other.eventId && other.eventId != face.eventId && (other.attributes & FACE_CLICKABLE) && distance3D(other.boundingBox.center(), c) <= 200.0f)
            return true;
    }
    return sameEventFaces >= 4;  // a clickable object of several faces, such as a sarcophagus, stands out from the wall
}

// A `MoveToMap` into another map, which the exit rows list. One back into this map is a teleport.
static bool moveLeavesMap(const EvtInstruction &ins) {
    return !ins.str.empty() && !isSameMapMoveToMapDest(ins.str, ascii::toLower(pMapTable->pInfos[engine->_currentLoadedMapId].fileName));
}

/**
 * @param face                          A face of the loaded map.
 * @return                              Whether a player sees `face` as something to click: a console face, or a clickable teleport
 *                                      within the map, as the arch in the Earth Lord's prison (d39) and the pads of Dagger Wound
 *                                      Island are.
 */
static bool clickableFace(const BLVFace &face) {
    if (consoleFace(face))
        return true;
    if (!(face.attributes & FACE_CLICKABLE) || !face.eventId || !engine->_localEventMap.hasEvent(face.eventId))
        return false;
    for (const EvtInstruction &ins : engine->_localEventMap.function(face.eventId))
        if (ins.opcode == EVENT_MoveToMap && !moveLeavesMap(ins))
            return true;
    return false;
}

static std::string interactableLabel(int eventId, bool outlined = false, bool clickable = false);

// The faces the `interactables` list shows: a hint text (or an outline), in range and inside the far clip.
bool faceInPublicView(const BLVFace &face) {
    if (!g_publicView)
        return true;
    const Vec3f c = face.boundingBox.center();
    return !secretFaceHidden(face) && !interactableLabel(face.eventId, bool(face.attributes & FACE_IsSecret), clickableFace(face)).empty() &&
           distance3D(c, pParty->pos) <= 3000.0f && !beyondRenderDistance(c);
}

bool eventInPublicView(int eventId) {
    if (!g_publicView)
        return true;
    if (!eventId)
        return false;
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        if (pIndoor)
            for (const BLVFace &f : pIndoor->faces)
                if (f.eventId == eventId && faceInPublicView(f))
                    return true;
    } else if (pOutdoor) {
        for (const BSPModel &m : pOutdoor->pBModels)
            for (const BLVFace &f : bmodelFaces(m))
                if (f.eventId == eventId && faceInPublicView(f))
                    return true;
    }
    for (const LevelDecoration &d : pLevelDecorations)
        if (d.uEventID == eventId && distance3D(d.vPosition, pParty->pos) <= 3000.0f && !beyondRenderDistance(d.vPosition))
            return true;
    return false;
}

std::string decorationLabel(const LevelDecoration &decoration) {
    std::string label = getEventHintString(decoration.uEventID);  // what the status bar shows when the cursor is on it
    if (label.empty())
        label = pDecorationTable->decoration(decoration.uDecorationDescID)->hint;
    return label.empty() ? std::string("decoration") : label;
}

std::vector<int> listedDecorations() {
    std::vector<std::pair<float, int>> near;
    for (size_t i = 0; i < pLevelDecorations.size(); i++) {
        const LevelDecoration &d = pLevelDecorations[i];
        if (!d.uEventID || (d.uFlags & LEVEL_DECORATION_INVISIBLE) || pDecorationTable->decoration(d.uDecorationDescID)->dontDraw())
            continue;
        const float dist = distance3D(d.vPosition, pParty->pos);
        if (dist <= 3000.0f && !beyondRenderDistance(d.vPosition))
            near.emplace_back(dist, static_cast<int>(i));
    }
    std::ranges::sort(near);
    std::vector<int> out;
    for (const auto &[dist, index] : near)
        out.push_back(index);
    return out;
}

// A door is in view while one of its faces is within the interaction listing range and inside the far clip.
bool doorInPublicView(const BLVDoor &door) {
    if (!g_publicView)
        return true;
    for (int i = 0; i < door.numFaces; i++) {
        if (door.pFaceIDs[i] < 0 || static_cast<size_t>(door.pFaceIDs[i]) >= pIndoor->faces.size())
            continue;
        const Vec3f c = pIndoor->faces[door.pFaceIDs[i]].boundingBox.center();
        if (distance3D(c, pParty->pos) <= 3000.0f && !beyondRenderDistance(c))
            return true;
    }
    return false;
}

// A house is in view while the outdoor `houses` list names it, which takes a door event of an unhidden face inside the far clip.
// The list names houses, not ids, so any house sharing the name counts.
bool houseInPublicView(HouseId house) {
    if (!g_publicView)
        return true;
    if (house == HOUSE_INVALID)
        return false;
    const std::string &name = houseTable[house].name;
    auto namedInEvent = [&](HouseId id) { return id != HOUSE_INVALID && houseTable[id].name == name; };
    auto eventNamesHouse = [&](int eventId) {
        for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
            if (ins.opcode == EVENT_SpeakInHouse && namedInEvent(ins.data.house_id))
                return true;
            if (ins.opcode == EVENT_MoveToMap && namedInEvent(ins.data.move_map_descr.house_id))
                return true;
        }
        return false;
    };
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {  // a dungeon's NPC room (Smuggler's Cove) is a door face on the level itself
        if (!pIndoor)
            return false;
        for (const BLVFace &face : pIndoor->faces) {
            const Vec3f c = face.boundingBox.center();
            if (face.eventId && !secretFaceHidden(face) && engine->_localEventMap.hasEvent(face.eventId) &&
                distance3D(c, pParty->pos) <= 3000.0f && !beyondRenderDistance(c) && eventNamesHouse(face.eventId))
                return true;
        }
        return false;
    }
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR || !pOutdoor)
        return false;
    for (const BSPModel &model : pOutdoor->pBModels) {
        if (beyondRenderDistance(model.boundingCenter))
            continue;
        for (const BLVFace &face : bmodelFaces(model)) {
            if (!face.eventId || secretFaceHidden(face) || !engine->_localEventMap.hasEvent(face.eventId))
                continue;
            if (eventNamesHouse(face.eventId))
                return true;
        }
    }
    return false;
}

// Whether the door's event program moves the party to another map. An indoor row can also be an NPC room (SpeakInHouse), which is no exit.
static bool entranceLeavesMap(const EntranceInfo &e) {
    if (!engine->_localEventMap.hasEvent(e.eventId))
        return false;
    for (const EvtInstruction &ins : engine->_localEventMap.function(e.eventId))
        if (ins.opcode == EVENT_MoveToMap)
            return true;
    return false;
}

// the MouseOver text that names a pressable face's event in the `interactables` list. Empty when the event is no
// such face: no text, or it opens a chest, another map or a house, which have their own rows or doors. A teleport within the
// map is listed when its face takes a click, as the arch in the Earth Lord's prison (d39) does.
static std::string interactableLabel(int eventId, bool outlined, bool clickable) {
    if (!eventId || !engine->_localEventMap.hasEvent(eventId))
        return {};
    std::string label = engine->_localEventMap.hint(eventId);
    bool acts = false, skip = false;
    for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
        if (ins.opcode == EVENT_Exit) continue;
        if (ins.opcode == EVENT_OpenChest || ins.opcode == EVENT_SpeakInHouse) skip = true;
        if (ins.opcode == EVENT_MoveToMap && (moveLeavesMap(ins) || (!outlined && !clickable))) skip = true;
        acts = true;
    }
    if (label.empty() && outlined)
        label = "Outlined face";
    else if (label.empty() && clickable)
        label = "Clickable face";  // a console whose MouseOver text is empty still takes a click
    return label.empty() || skip || !acts ? std::string() : label;
}

// the events of the faces the public `interactables` list shows under `label` (matched without case), nearest first.
std::vector<int> listedEventsNamed(const std::string &label) {
    struct NearEvent { int eventId; float dist; std::string label; };
    std::vector<NearEvent> near;
    auto consider = [&](const BLVFace &f) {
        if (!f.eventId || secretFaceHidden(f))
            return;
        const int eventId = static_cast<int>(f.eventId);
        const std::string faceLabel = interactableLabel(eventId, bool(f.attributes & FACE_IsSecret), clickableFace(f));
        if (faceLabel.empty())
            return;
        const Vec3f c = f.boundingBox.center();
        const float d = distance3D(c, pParty->pos);
        if (d > 3000.0f || beyondRenderDistance(c))
            return;
        for (NearEvent &n : near)
            if (n.eventId == eventId) {
                n.dist = std::min(n.dist, d);
                return;
            }
        near.push_back({eventId, d, faceLabel});
    };
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        if (pIndoor)
            for (const BLVFace &f : pIndoor->faces)
                consider(f);
    } else if (pOutdoor) {
        for (const BSPModel &m : pOutdoor->pBModels)
            for (const BLVFace &f : bmodelFaces(m))
                consider(f);
    }
    for (int decoId : listedDecorations()) {
        const LevelDecoration &d = pLevelDecorations[decoId];
        if (std::ranges::none_of(near, [&](const NearEvent &n) { return n.eventId == d.uEventID; }))
            near.push_back({d.uEventID, distance3D(d.vPosition, pParty->pos), decorationLabel(d)});
    }
    // The 12 nearest events are the ones the `interactables` list keeps, whatever their label.
    std::sort(near.begin(), near.end(), [](const NearEvent &a, const NearEvent &b) { return a.dist < b.dist; });
    if (near.size() > 12)
        near.resize(12);
    std::vector<int> events;
    for (const NearEvent &n : near)
        if (ascii::noCaseEquals(n.label, label))
            events.push_back(n.eventId);
    return events;
}

// the `passages` rows name an opening only by the sector behind it, so "passage to sector N" is how a go-to or a
// walk names one. The goal is the floor of the nearest opening into sector N, whichever sector the party is in, so the name still
// resolves after the party has crossed some other opening on the way.
bool passageSpotNamed(const std::string &target, Vec3f *out) {
    constexpr std::string_view kPrefix = "passage to sector ";
    if (target.size() <= kPrefix.size() || !ascii::noCaseEquals(target.substr(0, kPrefix.size()), std::string(kPrefix)) ||
        uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor)
        return false;
    const int toSector = scenarioInt(std::string_view(target).substr(kPrefix.size()));
    IndoorGraph g = buildIndoorGraph();
    noteVisitedSector();
    float best = 1e30f;
    for (const IndoorSectorInfo &si : g.sectors) {
        if (!g_visitedSectors.count(si.sectorId))
            continue;  // Only an opening out of a room the party has stood in is listed, or leads on from one.
        for (const IndoorPortalEdge &e : si.portals) {
            if (e.toSectorId != toSector || e.faceId < 0 || static_cast<size_t>(e.faceId) >= pIndoor->faces.size())
                continue;
            const BLVFace &face = pIndoor->faces[e.faceId];
            const Vec3f c = face.boundingBox.center();
            const float d = planarDistance(c, pParty->pos);
            if (d < best) {
                best = d;
                *out = Vec3f(c.x, c.y, face.boundingBox.z1);
                // A little way past the opening, so that arriving carries the party into the sector.
                for (const float side : {1.0f, -1.0f}) {
                    const Vec3f past = *out + face.facePlane.normal * (side * 160.0f) + Vec3f(0, 0, 40);
                    if (pIndoor->GetSector(past) == toSector) {
                        *out = Vec3f(past.x, past.y, out->z);
                        break;
                    }
                }
            }
        }
    }
    return best < 1e29f;
}

// a loose item the party sees, by the name the `ground_items` rows show, is a place to walk to.
bool groundItemSpotNamed(const std::string &target, Vec3f *out) {
    float best = 1e30f;
    for (SpriteObject &object : pSpriteObjects) {
        if (!groundItemSeen(object) || !ascii::noCaseEquals(pItemTable->items[object.containing_item.itemId].name, target))
            continue;
        const float d = distance3D(object.vPosition, pParty->pos);
        if (d < best) {
            best = d;
            *out = object.vPosition;
        }
    }
    return best < 1e29f;
}

/**
 * a monster the party sees, with what the monster info popup shows at the party's best Identify Monster skill and
 * nothing else. Any member can be the one the player right-clicks with, so a detail level holds when one member reaches it.
 */
static std::string publicMonsterRowJson(Actor &actor) {
    const MonsterInfo &info = actor.monsterInfo;
    MonsterIdDetail detail;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        MonsterIdDetail one = monsterIdDetail(info.level, pParty->pCharacters[i].getActualSkillValue(SKILL_MONSTER_ID));
        detail.normal |= one.normal;
        detail.expert |= one.expert;
        detail.master |= one.master;
        detail.grandmaster |= one.grandmaster;
        detail.effects |= one.effects;
    }
    const int bearing = angleDelta(yawToGame(yawToward(pParty->pos, actor.pos)), pParty->_viewYaw);
    std::string row = fmt::format(
        "{{\"name\": {}, \"shown_as\": {}, \"range\": \"{}\", \"bearing_deg\": {:.0f}, \"health_pct\": {}, \"in_view\": true, "
        "\"aimable\": {}, \"hostile\": true",
        jsonQuote(actorTypeName(actor)), jsonQuote(info.id != MONSTER_INVALID ? actor.GetDisplayName() : actorTypeName(actor)),
        coarseRange(distance3D(actor.pos, pParty->pos) - actor.radius), bearing * 360.0f / 2048.0f, healthPct(actor),
        aimableAfterALook(actor) ? "true" : "false");
    if (detail.normal)
        row += fmt::format(", \"max_hp\": {}, \"ac\": {}", info.hp, info.ac);
    if (pParty->pPartyBuffs[PARTY_BUFF_DETECT_LIFE].Active())
        row += fmt::format(", \"hp\": {}", actor.hp);
    if (detail.expert)
        row += fmt::format(", \"attack\": {}, \"damage\": [{}, {}]", jsonQuote(std::string(magic_enum::enum_name(info.attack1Type))),
                           info.attack1DamageDiceRolls + info.attack1DamageBonus,
                           info.attack1DamageDiceRolls * info.attack1DamageDiceSides + info.attack1DamageBonus);
    if (detail.master) {
        std::string spells = "[";
        for (SpellId spell : {info.spell1Id, info.spell2Id})
            if (spell != SPELL_NONE)
                spells += fmt::format("{}{}", spells.size() > 1 ? ", " : "", jsonQuote(pSpellStats->pInfos[spell].pShortName));
        row += fmt::format(", \"spells\": {}]", spells);
        if (info.specialAttackType != SPECIAL_ATTACK_NONE)
            row += fmt::format(", \"special_attack\": {}", jsonQuote(localization->specialAttackName(info.specialAttackType)));
        if (info.specialAbilityType != MONSTER_SPECIAL_ABILITY_NONE)
            row += fmt::format(", \"special_ability\": {}", jsonQuote(localization->monsterSpecialAbilityName(info.specialAbilityType)));
    }
    if (detail.effects) {
        std::string effects = "[";
        for (ActorBuff buff : actor.buffs.indices())
            if (actor.buffs[buff].Active() && !localization->actorBuffName(buff).empty())
                effects += fmt::format("{}{}", effects.size() > 1 ? ", " : "", jsonQuote(localization->actorBuffName(buff)));
        row += fmt::format(", \"effects\": {}]", effects);
    }
    if (detail.grandmaster) {
        const std::pair<const char *, uint8_t> resistances[] = {
            {"fire", info.resFire}, {"air", info.resAir}, {"water", info.resWater}, {"earth", info.resEarth},
            {"mind", info.resMind}, {"spirit", info.resSpirit}, {"body", info.resBody}, {"light", info.resLight},
            {"dark", info.resDark}, {"physical", info.resPhysical}};
        std::string resist;
        for (const auto &[resName, resValue] : resistances)
            if (resValue > 0)
                resist += fmt::format("{}\"{}\": {}", resist.empty() ? "" : ", ", resName, resValue);
        row += fmt::format(", \"resist\": {{{}}}", resist);
    }
    return row + "}";
}

std::string partyMembersJson() {
    const HouseId hall = trainingHallOnThisMap();
    std::string json = "[";
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        uint64_t expForNextLevel = 1000ull * c.uLevel * (c.uLevel + 1) / 2;
        uint64_t xpToNext = c.experience >= expForNextLevel ? 0 : expForNextLevel - c.experience;
        bool canTrain = hall != HOUSE_INVALID && c.uLevel < trainingHallMaxLevel(hall) && xpToNext == 0;
        int trainPrice = canTrain ? PriceCalculator::trainingCostForPlayer(&c, houseTable[hall]) : 0;
        if (i > 0)
            json += ", ";
        // the Fire Guild's price for this member and whether his class can learn fire at all.
        json += fmt::format("{{\"slot\": {}, \"name\": {}, \"bag_used_cells\": {}, \"bag_total_cells\": {}, \"level\": {}, "
                            "\"xp\": {}, \"xp_to_next_level\": {}, "
                            "\"train_hall\": {}, \"train_level_now\": {}, \"train_price_gold\": {}, \"skill_points\": {}, "
                            "\"train_hall_open\": {}, \"hp\": {}, \"melee\": [{}, {}], "
                            "\"fire_guild\": {}, \"fire_guild_price_gold\": {}, \"class_can_learn_fire\": {}, \"knows_fire\": {}}}",
                            i + 1, jsonQuote(c.name), bagCellsUsed(c.inventory),
                            c.inventory.gridSize().w * c.inventory.gridSize().h, c.uLevel, c.experience, xpToNext,
                            jsonQuote(hall != HOUSE_INVALID ? houseTable[hall].name : std::string()),
                            canTrain ? c.uLevel + 1 : c.uLevel, trainPrice, c.uSkillPoints,
                            hall != HOUSE_INVALID && houseIsOpenNow(hall) ? "true" : "false", c.GetHealth(), c.GetMeleeDamageMinimal(),
                            c.GetMeleeDamageMaximal(), jsonQuote(houseTable[HOUSE_FIRE_GUILD_EMERALD_ISLAND].name),
                            fireGuildPriceFor(c), skillMaxMasteryForClass(c.classType, SKILL_FIRE) != MASTERY_NONE ? "true" : "false",
                            c.pActiveSkills[SKILL_FIRE] ? "true" : "false");
    }
    return json + "]";
}

/**
 * @return                              A JSON array of what a player sees on the screen at a glance and no step's answer
 *                                      says: worn gear the game draws red, and food for one rest or none.
 */
static std::string partyWarningsJson() {
    std::string json = "[";
    auto add = [&](const std::string &warning) { json += fmt::format("{}{}", json.size() > 1 ? ", " : "", jsonQuote(warning)); };
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        Character &c = pParty->pCharacters[i];
        std::string worn;
        int count = 0;
        for (InventoryEntry entry : c.inventory.entries())
            if (entry.zone() == INVENTORY_ZONE_EQUIPMENT && entry->IsBroken())
                worn += fmt::format("{}{}", count++ ? ", " : "", pItemTable->items[entry->itemId].name);
        if (count > 0)
            add(fmt::format("{} of {}'s worn things {} broken ({}): a broken weapon does not strike and a broken armour does not protect, "
                            "macro-repair has a shop mend them", count, c.name, count == 1 ? "is" : "are", worn));
    }
    // ponytail: the map's own food cost of a rest, without the dragon's extra portion. Upgrade = export UIRest's calculateRequiredFood.
    const int perRest = uCurrentlyLoadedLevelType == LEVEL_OUTDOOR ? std::max(1, pOutdoor->getNumFoodRequiredToRestInCurrentPos(pParty->pos)) : 2;
    if (const int food = pParty->GetFood(); food < 2 * perRest)
        add(fmt::format("food {}: a rest here eats {}, so the party can rest {}. A tavern sells food", food, perRest, food >= perRest ? "once more" : "no more"));
    return json + "]";
}

// The texts that name where a thing lies, as the _GAP_UNITS_AWAY and _GAP_COORDS of project data
static const std::regex unitsAwayInText(R"(\b\d+(?:\.\d+)?\s+units\s+(away|from|of|to)\b)");
static const std::regex coordinatesInText(R"(\(\s*-?\d+(?:\.\d+)?\s*,\s*-?\d+(?:\.\d+)?\s*,\s*-?\d+(?:\.\d+)?\s*\))");

// the keys of a row that carry a position or a path distance, as the COORDINATE_KEYS of
// project data A row keeps the bucket of its `dist` in place of the distance.
static void scrubPublicRows(Json &node) {
    static const std::set<std::string> coordinateKeys = {"x", "y", "z", "radius", "stand_at", "far_side_floor_z",
                                                         "door_z", "ground_z", "elevation_diff", "distance_to_reachable_set",
                                                         "reachable_on_foot", "pos", "lands_at"};
    if (node.is_string()) {
        node = std::regex_replace(std::regex_replace(node.get<std::string>(), unitsAwayInText, "some distance $1"),
                                  coordinatesInText, "(position hidden)");
        return;
    }
    if (!node.is_structured())
        return;
    if (node.is_object()) {
        for (const char *distanceKey : {"dist", "distance"}) {
            if (!node.contains(distanceKey) || !node[distanceKey].is_number())
                continue;
            if (!node.contains("range"))
                node["range"] = coarseRange(node[distanceKey].get<float>());
            node.erase(distanceKey);
        }
        for (const std::string &key : coordinateKeys)
            node.erase(key);
    }
    for (Json &child : node)
        scrubPublicRows(child);
}

// the map a player reads on the minimap and in the map book, as text rows. The engine draws it, so no coordinate leaves it.
static std::string mapViewJson() {
    std::vector<std::string> rows;
    std::string kind;
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && pIndoor) {
        kind = "indoor";
        bench::IndoorMapInput in;
        in.partyX = pParty->pos.x;
        in.partyY = pParty->pos.y;
        in.partyYaw = pParty->_viewYaw;
        in.wizardEyeActive = pParty->wizardEyeActive();
        in.wizardEyeMastery = pParty->wizardEyeSkillLevel();
        if (CheckHiredNPCSpeciality(NPC_PROFESSION_CARTOGRAPHER)) {
            in.wizardEyeActive = true;
            in.wizardEyeMastery = std::max(in.wizardEyeMastery, MASTERY_EXPERT);
        }
        for (const BLVMapOutline &o : pIndoor->mapOutlines) {
            const BLVFace &f1 = pIndoor->faces[o.uFace1ID];
            const BLVFace &f2 = pIndoor->faces[o.uFace2ID];
            if (!f1.Visible() || !f2.Visible())
                continue;
            bench::MapSegment seg;
            seg.seenByParty = (o.uFlags & 1) || (f1.attributes & FACE_SeenByParty) || (f2.attributes & FACE_SeenByParty);
            seg.x1 = pIndoor->vertices[o.uVertex1ID].x;
            seg.y1 = pIndoor->vertices[o.uVertex1ID].y;
            seg.x2 = pIndoor->vertices[o.uVertex2ID].x;
            seg.y2 = pIndoor->vertices[o.uVertex2ID].y;
            seg.pointOfInterest = (f1.Clickable() || f2.Clickable()) && (f1.eventId || f2.eventId);
            in.segments.push_back(seg);
        }
        if (in.wizardEyeActive) {
            for (const Actor &actor : pActors) {
                if (actor.aiState == Removed || actor.aiState == Disabled || !(actor.aiState == Dead || actor.ActorNearby()))
                    continue;
                bench::MapMarkKind markKind = actor.aiState == Dead ? bench::MapMarkKind::Corpse
                                              : (actor.attributes & ACTOR_HOSTILE) ? bench::MapMarkKind::Hostile : bench::MapMarkKind::Friendly;
                in.marks.push_back({markKind, actor.pos.x, actor.pos.y});
            }
            for (const SpriteObject &object : pSpriteObjects) {
                if (object.spriteId == SPRITE_NULL || !object.uObjectDescID ||
                    (pObjectTable->pObjects[object.uObjectDescID].uFlags & OBJECT_DESC_UNPICKABLE))
                    continue;
                in.marks.push_back({bench::MapMarkKind::Item, object.vPosition.x, object.vPosition.y});
            }
        }
        rows = bench::renderIndoorMap(in);
    } else if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && pOutdoor) {
        kind = "outdoor";
        std::vector<std::vector<int>> cells(88, std::vector<int>(88, 0));
        for (int y = 0; y < 88; y++)
            for (int x = 0; x < 88; x++)
                cells[y][x] = pOutdoor->IsMapCellFullyRevealed(x, y) ? 2 : pOutdoor->IsMapCellPartiallyRevealed(x, y) ? 1 : 0;
        rows = bench::renderOutdoorMap(cells, pParty->pos.x, pParty->pos.y, pParty->_viewYaw);
    } else {
        return "null";
    }
    std::string out;
    for (const std::string &row : rows)
        out += (out.empty() ? "" : ", ") + jsonQuote(row);
    return fmt::format("{{\"kind\": {}, \"rows\": [{}]}}", jsonQuote(kind), out);
}

// the public dump is what a player sees. Its top-level blocks that are engine bookkeeping or carry positions go,
// as the ENGINE_ONLY of project data
static std::string publicSituationJson(const std::string &json) {
    static const std::set<std::string> droppedTopLevel = {
        "npc_programs", "topic_enablers", "hunting_grounds", "quest_bits", "well_iv_uses_on_map", "last_macro", "greeted_by",
        "gates", "teleporters", "events", "walk_toward", "walk_via", "walk_route", "go_to", "attack", "contact", "corridor",
        "route", "route_costs", "status_bar_seq", "windows", "buttons", "door_count", "inventory_item_ids", "chests_opened",
        "position", "facing_yaw", "sector", "current_house", "turn_state"};
    Json situation = Json::parse(json);
    for (const std::string &key : droppedTopLevel)
        situation.erase(key);
    scrubPublicRows(situation);
    return situation.dump(2) + "\n";
}

void writeSituationJson(EngineController &game, const std::filesystem::path &path) {
    g_extraAffordances.clear();
    std::string json = "{\n";

    json += fmt::format("  \"screen\": {},\n", jsonQuote(situationScreenName()));
    json += fmt::format("  \"map\": {},\n", jsonQuote(pMapTable->pInfos[engine->_currentLoadedMapId].name));
    json += fmt::format("  \"current_house\": {},\n",
                        jsonQuote(window_SpeakInHouse ? houseTable[window_SpeakInHouse->houseId()].name : std::string()));
    json += fmt::format("  \"position\": [{}, {}, {}],\n",
                        static_cast<int>(pParty->pos.x), static_cast<int>(pParty->pos.y),
                        static_cast<int>(pParty->pos.z));
    json += fmt::format("  \"facing_yaw\": {},\n", pParty->_viewYaw);
    json += fmt::format("  \"gold\": {},\n", pParty->GetGold());
    json += fmt::format("  \"bank_gold\": {},\n", pParty->uNumGoldInBank);
    // The number and the word of the quick reference screen. A member without Merchant sells at this many percent of an
    // item's value under the shop's own price, so from about 30 up a shop pays 1 gold for anything.
    json += fmt::format("  \"reputation\": {{\"value\": {}, \"word\": {}, \"how\": \"this region's standing, lower is better: a killed "
                        "peasant adds 1, a temple donation takes 1 off, down to -5; a member without Merchant "
                        "loses this many percent of an item's value on every sale\"}},\n",
                        pParty->GetPartyReputation(), jsonQuote(GetReputationString(pParty->GetPartyReputation())));
    // MapVars[31] is the use count the Well IV event (evt out01 103) keeps per map, capped at two.
    json += fmt::format("  \"well_iv_uses_on_map\": {},\n", engine->_persistentVariables.mapVars[31]);
    json += fmt::format("  \"members\": {},\n", partyMembersJson());
    json += fmt::format("  \"warnings\": {},\n", partyWarningsJson());
    json += fmt::format("  \"cursor_item\": {},\n", cursorItemJson());
    // The last macro's outcome as `<macro>: <engine line>`, empty before any macro ran.
    json += fmt::format("  \"last_macro\": {},\n", jsonQuote(g_lastMacroName.empty() ? std::string()
                                                                       : g_lastMacroName + ": " + g_lastMacroConsequence));
    if (const NPCData *greeter = g_mapGreeterNpcId ? getNPCData(g_mapGreeterNpcId) : nullptr)
        json += fmt::format("  \"greeted_by\": {{\"npc\": {}, \"npc_id\": {}, \"how\": \"this map greets the party with this NPC when it loads, "
                            "speak-npc with this name opens the dialogue\"}},\n", jsonQuote(greeter->name), g_mapGreeterNpcId);
    json += fmt::format("  \"turn_based\": {},\n", pParty->bTurnBasedModeOn ? "true" : "false");
    json += fmt::format("  \"map_view\": {},\n", mapViewJson());
    json += fmt::format("  \"turn_state\": {},\n", turnStateJson());

    // --- what the SCREEN offers: every button the open windows actually carry -----------------
    json += fmt::format("  \"windows\": {},\n", lWindowList.size());
    json += "  \"buttons\": [";
    {
        std::set<std::string> seen;
        for (GUIWindow *window : lWindowList) {
            if (!window)
                continue;
            for (GUIButton *button : window->vButtons)
                if (button && !button->id.empty())
                    seen.insert(button->id);
        }
        bool first = true;
        for (const std::string &id : seen) {
            if (!first)
                json += ", ";
            first = false;
            json += jsonQuote(id);
        }
    }
    json += "],\n";

    // --- who is here / what can be said / bought / opened -------------------------------------
    // The NPC's real name, not the button's label ("Converse with Kervin"): `speak-npc` resolves
    // by name against pNPCStats->pNPCData, so the label is a vocabulary the verb cannot accept -
    // measured live, a planner reading labels asked for 'Herbalist' and was refused.
    json += "  \"npcs\": [";
    {
        bool first = true;
        for (const HouseNpcDesc &desc : houseNpcs) {
            std::string name = desc.npc && !desc.npc->name.empty() ? desc.npc->name : desc.label;
            if (!first)
                json += ", ";
            first = false;
            json += jsonQuote(name);
        }
    }
    json += "],\n";

    // Two different dialogue windows exist and `dialog-choice` already handles both: a house's
    // proprietor window and a free NPC's topic window (GUIWindow_Dialogue). The brief only read
    // the first, so standing in front of Hiss with his topic list open the planner was shown an
    // EMPTY option list - blind exactly where a quest is given.
    //
    // (D14): each entry now also carries the VERBATIM text a real player reads on that
    // button - `npcDialogueOptionString`, the exact function `UIDialogue.cpp`/`UIHouses.cpp` call
    // to draw the button label itself (GUIDialogues.h's enum names alone - "SCRIPTED_LINE_1" - are
    // an engine implementation detail, not something a player, or a model standing in for one
    // without a screen, can read or evaluate). `text` is appended after a SECOND colon so the
    // pre-existing "index is the number before the (first) colon" convention every caller of this
    // field already relies on (`quest_compiler.py`, `ALLOWED_ACTIONS`'s own schema line) still
    // holds unchanged. Empty for the many generic house options (buy/sell/learn...) this function
    // was never meant to cover - those already have their own dedicated `shop_items` card field.
    json += "  \"dialogue_options\": [";
    {
        std::vector<DestinationRow> rows = destinationWindowRows();
        for (size_t i = 0; i < rows.size(); i++)
            json += fmt::format("{}{}", i > 0 ? ", " : "", jsonQuote(fmt::format("{}:{}:{}", i, rows[i].name, rows[i].text)));
    }
    if (!window_SpeakInHouse && current_screen_type == SCREEN_NPC_DIALOGUE && pDialogueWindow) {
        NPCData *npcData = getNPCData(speakingNpcId);
        std::vector<DialogueId> options = listActiveNpcDialogueOptions();
        for (size_t i = 0; i < options.size(); i++) {
            if (i > 0)
                json += ", ";
            std::string name = std::string(magic_enum::enum_name(options[i]));
            if (name.starts_with("DIALOGUE_"))
                name = name.substr(9);
            if (name.empty())
                name = fmt::format("id{}", static_cast<int>(options[i]));
            std::string text = npcData ? npcDialogueOptionString(options[i], npcData) : "";
            json += jsonQuote(fmt::format("{}:{}:{}", i, name, text));
        }
    }
    if (window_SpeakInHouse) {
        NPCData *npcData = (currentHouseNpc >= 0 && static_cast<size_t>(currentHouseNpc) < houseNpcs.size())
                                ? houseNpcs[static_cast<size_t>(currentHouseNpc)].npc : nullptr;
        std::vector<DialogueId> options = houseWindowDialogueOptions();
        for (size_t i = 0; i < options.size(); i++) {
            if (i > 0)
                json += ", ";
            // `dialogueName` only knows the handful of ids the corpus happened to need, so most
            // options used to read as "id95" - unplannable. The enum itself carries the meaning
            // (DIALOGUE_SHOP_BUY_STANDARD, ...), so use it and strip the DIALOGUE_ prefix.
            std::string name = std::string(magic_enum::enum_name(options[i]));
            if (name.starts_with("DIALOGUE_"))
                name = name.substr(9);
            if (name.empty())
                name = fmt::format("id{}", static_cast<int>(options[i]));
            std::string text = npcDialogueOptionString(options[i], npcData);
            // steward 2026-09-11: a ship's or caravan's seats used to read "TRANSPORT_SCHEDULE_1:" -
            // four identical lines, no destination, no day - and a seat bought on the wrong day does
            // nothing at all (the game plays an error sound the card never carried). Name each seat
            // the way the transport window draws it: where it sails, how long, which days, and
            // whether that is today (measured: the anointed-potion card, The Dauntless, Friday).
            if (options[i] >= DIALOGUE_TRANSPORT_SCHEDULE_1 && options[i] <= DIALOGUE_TRANSPORT_SCHEDULE_4 &&
                transportTableMm8Loaded) {
                HouseId house = window_SpeakInHouse->houseId();
                int slot = std::to_underlying(options[i]) - std::to_underlying(DIALOGUE_TRANSPORT_SCHEDULE_1);
                if (house >= HOUSE_FIRST_TRANSPORT && house <= HOUSE_LAST_TRANSPORT && slot >= 0 && slot < 4) {
                    int idx = transportRoutesMm8[house][slot];
                    if (idx >= 0 && static_cast<size_t>(idx) < transportScheduleMm8.size()) {
                        const TransportScheduleData &route = transportScheduleMm8[idx];
                        static const char *kDays[7] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
                        int today = pParty->uCurrentDayOfMonth % 7;
                        std::string days;
                        for (int d = 0; d < 7; d++)
                            if (route.schedule[d])
                                days += fmt::format("{}{}", days.empty() ? "" : ", ", kDays[d]);
                        text = fmt::format("to {} ({} days) - departs {}; today is {}{}",
                                           pMapTable->pInfos[route.mapId].name, route.travelTimeDays,
                                           days.empty() ? "never" : days, kDays[today],
                                           route.schedule[today] ? " - sails today" : " - not today; rent a room at an inn (or rest) until a sailing day");
                        if (route.questBit != QBIT_INVALID && !pParty->_questBits[route.questBit])
                            text = fmt::format("(blank in the window) to {} - closed: this route opens later in the story (quest bit {} not set)",
                                               pMapTable->pInfos[route.mapId].name, std::to_underlying(route.questBit));
                    }
                }
            }
            json += jsonQuote(fmt::format("{}:{}:{}", i, name, text));
        }
    }
    json += "],\n";

    // the text the dialogue panel draws next to the options, a greeting or the NPC's reply to the last topic.
    std::string npcText;
    if (window_SpeakInHouse) {
        npcText = current_npc_text;
        if (npcText.empty() && currentHouseNpc != -1 && houseNpcs[currentHouseNpc].type == HOUSE_NPC)
            npcText = window_SpeakInHouse->houseNpcGreetingText(houseNpcs[currentHouseNpc].npc);
    } else if (current_screen_type == SCREEN_NPC_DIALOGUE && pDialogueWindow) {
        if (auto *dialogueWindow = dynamic_cast<GUIWindow_Dialogue *>(pDialogueWindow.get()))
            npcText = npcDialoguePanelText(dialogueWindow->displayedDialogueType());
    }
    json += fmt::format("  \"npc_text\": {},\n", npcText.empty() ? "null" : jsonQuote(npcText));

    json += "  \"shop_items\": [";
    if (window_SpeakInHouse) {
        HouseId house = window_SpeakInHouse->houseId();
        if (house >= HOUSE_FIRST_SHOP && house <= HOUSE_LAST_SHOP) {
            bool first = true;
            for (const Item &item : pParty->standartItemsInShops[house]) {
                if (item.itemId == ITEM_NULL)
                    continue;
                if (!first)
                    json += ", ";
                first = false;
                json += jsonQuote(item.GetDisplayName());
            }
        } else if (house >= HOUSE_FIRST_MAGIC_GUILD && house <= HOUSE_LAST_MAGIC_GUILD) {
            // a guild's shelf of spell books, the row its "Buy Spells" shows.
            bool first = true;
            for (const Item &book : pParty->spellBooksInGuilds[house]) {
                if (book.itemId == ITEM_NULL)
                    continue;
                if (!first)
                    json += ", ";
                first = false;
                json += jsonQuote(book.GetDisplayName());
            }
        }
    }
    json += "],\n";
    // The special shelf, the shop's second buy row. `kind` is the item type, since a potion and a recipe scroll can share a name.
    json += "  \"shop_special_items\": [";
    if (window_SpeakInHouse) {
        HouseId house = window_SpeakInHouse->houseId();
        if (house >= HOUSE_FIRST_SHOP && house <= HOUSE_LAST_SHOP) {
            bool first = true;
            for (const Item &item : pParty->specialItemsInShops[house]) {
                if (item.itemId == ITEM_NULL)
                    continue;
                json += fmt::format("{}{{\"name\": {}, \"kind\": {}}}", first ? "" : ", ", jsonQuote(item.GetDisplayName()),
                                    jsonQuote(std::string(magic_enum::enum_name(item.type()))));
                first = false;
            }
        }
    }
    json += "],\n";
    json += fmt::format("  \"door_count\": {},\n", pIndoor ? pIndoor->doors.size() : 0);
    // STEWARD 2026-09-09 (idol-run, front door; founder's word: memory first): every indoor door / moving
    // wall with its live state. Button 513's own script raises stair step 101 SILENTLY (no StatusMessage
    // op) - a player sees the step rise; the dump had no fact for it, so the model read "nothing
    // happened" and pressed the same button five more times. The loop diffs this list round to round
    // and journals what moved; nothing here is interpreted. Raw engine state names (DOOR_OPEN is the
    // INITIAL mesh position whatever the door looks like - see FaceEnums.h's own TODO).
    json += "  \"doors\": [";
    if (pIndoor) {
        bool firstDoor = true;
        for (const BLVDoor &door : pIndoor->doors) {
            if (!doorInPublicView(door))
                continue;
            float ddist = -1.0f;
            if (door.numFaces > 0 && door.pFaceIDs && door.pFaceIDs[0] >= 0 &&
                static_cast<size_t>(door.pFaceIDs[0]) < pIndoor->faces.size())
                ddist = planarDistance(pIndoor->faces[door.pFaceIDs[0]].boundingBox.center(), pParty->pos);
            std::string dstate = std::string(magic_enum::enum_name(door.state));
            if (dstate.starts_with("DOOR_"))
                dstate = dstate.substr(5);
            for (char &ch : dstate)
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            if (!firstDoor)
                json += ", ";
            firstDoor = false;
            json += fmt::format("{{\"id\": {}, \"state\": {}, \"dist\": {:.0f}}}", door.doorId, jsonQuote(dstate), ddist);
        }
    }
    json += "],\n";

    // --- the NPC's own dialogue logic, disassembled -------------------------------------------
    // Each NPC carries up to six scripted dialogue topics (`dialogue_N_evt_id` -> a program in
    // global.evt). Whether a topic is OFFERED at all is decided by those programs' own
    // conditions, so this is the only place an answer to "why can't I get this quest" exists.
    // Same honesty rule as the map gates: the verdict on each condition is the engine's own
    // (`Character::CompareVariable`), the text is the engine's own disassembler.
    // --- who turns a topic ON --------------------------------------------------------------
    // A quest topic is often not in the NPC's slots yet: another program installs it with
    // EVENT_SetNPCTopic. Without this, "why can't I ask him about the quest" has no answer
    // anywhere in the brief - the NPC's own programs simply do not mention it. Scans both event
    // maps for instructions that install a topic on an NPC standing here, and reports the
    // program that does it together with what that program hands out.
    json += "  \"topic_enablers\": [";
    {
        std::set<int> npcIds;
        for (const HouseNpcDesc &desc : houseNpcs) {
            if (desc.npc) {
                for (size_t i = 0; i < pNPCStats->pNPCData.size(); i++) {
                    if (&pNPCStats->pNPCData[i] == desc.npc)
                        npcIds.insert(static_cast<int>(i));
                }
            }
        }

        bool first = true;
        auto scan = [&](EvtProgram &program, const char *where) {
            for (int eventId = 1; eventId <= 2000; eventId++) {
                if (!program.hasEvent(eventId))
                    continue;
                for (const EvtInstruction &ins : program.function(eventId)) {
                    if (ins.opcode != EVENT_SetNPCTopic)
                        continue;
                    if (!npcIds.count(ins.data.npc_topic_descr.npc_id))
                        continue;
                    if (!first)
                        json += ", ";
                    first = false;
                    json += fmt::format("{{\"installed_by_event\": {}, \"in\": {}, \"npc_id\": {}, "
                                        "\"topic_slot\": {}, \"topic_event\": {}}}",
                                        eventId, jsonQuote(where), ins.data.npc_topic_descr.npc_id,
                                        ins.data.npc_topic_descr.index + 1,
                                        ins.data.npc_topic_descr.event_id);
                }
            }
        };
        scan(engine->_globalEventMap, "global");
        scan(engine->_localEventMap, "this map");
    }
    json += "],\n";

    json += "  \"npc_programs\": [";
    {
        std::vector<const NPCData *> talking;
        if (window_SpeakInHouse) {
            for (const HouseNpcDesc &desc : houseNpcs)
                if (desc.npc)
                    talking.push_back(desc.npc);
        }
        if (talking.empty() && pDialogueWindow && current_screen_type == SCREEN_NPC_DIALOGUE) {
            for (const HouseNpcDesc &desc : houseNpcs)
                if (desc.npc)
                    talking.push_back(desc.npc);
        }
        bool firstNpc = true;
        for (const NPCData *npc : talking) {
            const unsigned int topics[6] = {npc->dialogue_1_evt_id, npc->dialogue_2_evt_id,
                                            npc->dialogue_3_evt_id, npc->dialogue_4_evt_id,
                                            npc->dialogue_5_evt_id, npc->dialogue_6_evt_id};
            for (int slot = 0; slot < 6; slot++) {
                int eventId = static_cast<int>(topics[slot]);
                if (!eventId || !engine->_globalEventMap.hasEvent(eventId))
                    continue;
                if (!firstNpc)
                    json += ", ";
                firstNpc = false;
                json += fmt::format("{{\"npc\": {}, \"topic_slot\": {}, \"event\": {}, \"code\": [",
                                    jsonQuote(npc->name), slot + 1, eventId);
                const std::vector<EvtInstruction> &code = engine->_globalEventMap.function(eventId);
                // An event starts on the active member, and each ForPartyMember names who the lines after it are about.
                EvtTargetCharacter who = pParty->hasActiveCharacter() ? CHOOSE_ACTIVE : CHOOSE_RANDOM;
                for (size_t i = 0; i < code.size(); i++) {
                    if (i > 0)
                        json += ", ";
                    std::string line = code[i].toString(EVT_SOURCE_MAP);
                    if (code[i].opcode == EVENT_ForPartyMember)
                        who = code[i].who;
                    if (code[i].opcode == EVENT_Compare) {
                        bool satisfied = false;
                        for (int c : seatsNamedBy(who))
                            if (compareEvtVariable(pParty->pCharacters[c], code[i].data.variable_descr.type,
                                                                       code[i].data.variable_descr.value)) {
                                satisfied = true;
                                break;
                            }
                        line += satisfied ? "   [TRUE now]" : "   [FALSE now]";
                    }
                    json += jsonQuote(line);
                }
                json += "]}";
            }
        }
    }
    json += "],\n";


    // Which quest bits are set right now. This is the game's own record of what the party has
    // actually accomplished - a quest taken, an item handed in - and the same variables the map's
    // bytecode gates test, so it is the one progress signal that cannot be faked by walking around.
    json += "  \"quest_bits\": [";
    {
        bool first = true;
        for (QuestBit bit : pParty->_questBits.indices()) {
            if (!pParty->_questBits[bit])
                continue;
            if (!first)
                json += ", ";
            first = false;
            json += std::to_string(static_cast<int>(bit));
        }
    }
    json += "],\n";

    // The Current Quests page: the text of every quest the party holds, in the order the book lists it.
    json += "  \"quests\": [";
    {
        bool first = true;
        for (QuestBit bit : pQuestTable.indices()) {
            if (!pParty->_questBits[bit] || pQuestTable[bit].empty())
                continue;
            if (!first)
                json += ", ";
            first = false;
            json += jsonQuote(pQuestTable[bit]);
        }
    }
    json += "],\n";

    // --- where can I walk: houses on this map, nearest first ----------------------------------
    // Chain: BSPModel.faces -> BLVFace.eventId -> that event's EVENT_SpeakInHouse.house_id.
    // Reading the map's own bytecode again, not a hand-kept table.
    // --- what the engine says is available to fire HERE (epic D2) -------------
    // Generic, bounded: any interactable populates a row here as {action, target, why}. This
    // ticket populates it ONLY for "the party is inside execClickWorld's own entrance-proximity
    // gate for a house" - D3 (dungeon doors) and D5 (chests) add their own rows to this SAME field
    // rather than inventing one each. The card states facts, it never ranks/recommends/auto-fires:
    // every row is read off the IDENTICAL predicate the verb itself enforces
    // (`houseDistanceForClickWorld`, shared with `execClickWorld`), so it can never advertise an
    // action the engine would actually refuse. Row count capped (`kMaxAffordanceRows`) - the card
    // states facts, not a full site survey, and the byte-budget test (/C5) needs a bound.
    std::string affordancesJson;
    // Hoisted out of the `if (pOutdoor)` block below (epic D5): the chest
    // affordance rows further down need to share the SAME cap/counter regardless of indoor/outdoor
    // (a chest, unlike a house door, is routinely INDOORS - `pOutdoor` is null there), so this can
    // no longer live scoped to the outdoor-only branch the way first wrote it.
    constexpr size_t kMaxAffordanceRows = 3;
    std::string routeCostsJson;  // filled in the outdoor houses branch, emitted as `route_costs`
    size_t affordanceRows = 0;

    json += "  \"houses\": [";
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        struct NearHouse { std::string name; int type; int dist; std::string leadsTo; int x; int y; int z; };
        std::vector<NearHouse> houses;
        for (const BSPModel &model : pOutdoor->pBModels) {
            std::set<int> eventIds;
            for (const BLVFace &face : bmodelFaces(model))
                if (face.eventId != 0 && !secretFaceHidden(face))
                    eventIds.insert(face.eventId);
            for (int eventId : eventIds) {
                if (!engine->_localEventMap.hasEvent(eventId))
                    continue;
                for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
                    HouseId houseId = HOUSE_INVALID;
                    std::string leadsTo;
                    if (ins.opcode == EVENT_SpeakInHouse) {
                        houseId = ins.data.house_id;
                    } else if (ins.opcode == EVENT_MoveToMap) {
                        houseId = ins.data.move_map_descr.house_id;
                        leadsTo = ins.str;   // the destination map file, e.g. "D05.blv"
                    } else {
                        continue;
                    }
                    // `houseTable` is only indexed [1, 525] - a decoded `houseId` of
                    // HOUSE_INVALID (0, a real, valid decode for e.g. a house-less map transition)
                    // is an out-of-bounds read (measured live: libc++ hardening aborts on it, a
                    // pre-existing latent bug in every house-lookup site in this file, not
                    // something this ticket introduced).
                    // A door with no house of its own is named by the map it leads to ("Escaton's Crystal" on the Plane
                    // Between Planes), as the entrance table names it.
                    std::string houseName = houseId != HOUSE_INVALID ? houseTable[houseId].name
                                          : ins.opcode == EVENT_MoveToMap ? moveToMapDestNameForEventId(eventId) : std::string();
                    if (houseName.empty() || beyondRenderDistance(model.boundingCenter))
                        continue;
                    Vec3f d = model.boundingCenter - pParty->pos;
                    houses.push_back({houseName,
                                      houseId != HOUSE_INVALID ? static_cast<int>(houseTable[houseId].uType) : 0,
                                      static_cast<int>(std::sqrt(d.x * d.x + d.y * d.y)),
                                      leadsTo,
                                      static_cast<int>(model.boundingCenter.x),
                                      static_cast<int>(model.boundingCenter.y),
                                      static_cast<int>(model.boundingCenter.z)});
                }
            }
        }
        std::sort(houses.begin(), houses.end(),
                  [](const NearHouse &l, const NearHouse &r) { return l.dist < r.dist; });
        // One house can be reached through several models/faces (True Mettle shows up twice on
        // the start map) - keep the nearest entry per name, a planner wants places, not faces.
        std::set<std::string> seenHouse;
        std::vector<NearHouse> unique;
        for (const NearHouse &h : houses)
            if (seenHouse.insert(h.name).second)
                unique.push_back(h);
        houses = std::move(unique);
        // Keep the whole map. This was 30, and the start map has exactly 30 named places, so the
        // farthest one dropped out the moment the party moved and anything else got nearer -
        // a planner told to go there could not see it existed (measured: ten rounds of walking to
        // other buildings). The consumer trims for a prompt; the file keeps the map.
        if (houses.size() > 200)
            houses.resize(200);
        // (P3): the brief's reachability layer now comes straight from the per-map
        // entrance table (computed once, cached - see `entranceTableForCurrentMap` below), not a
        // second bespoke grid+z-match computed here. own version compared the flood's
        // height against the DOOR's own (possibly raised) z, which is why it could read
        // `reachable_on_foot: false` for the Abandoned Temple in the SAME run a walk got within
        // 185-189 units of that same door: the two numbers were never checked against the same
        // point. The entrance table checks against the entrance's GROUND-level foot point instead,
        // and always carries `distance_to_reachable_set` alongside the boolean so the two figures
        // can never again silently disagree - a lookup by house name, no recomputation per house.
        double entranceComputeMs = 0;
        const std::vector<EntranceInfo> &entranceTable = entranceTableForCurrentMap(&entranceComputeMs);
        // Per house name, the row a player would mean: a reachable door before an unreachable one,
        // and among equals the nearest. "First entry wins" read a ship as unreachable from 731 units
        // off its gangway - the first of its several door faces was the far one (steward 2026-09-11).
        std::map<std::string, const EntranceInfo *> entranceByHouseName;
        for (const EntranceInfo &e : entranceTable) {
            auto [it, inserted] = entranceByHouseName.emplace(e.houseName, &e);
            if (inserted)
                continue;
            const EntranceInfo *cur = it->second;
            bool better = (e.reachableOnFoot && !cur->reachableOnFoot) ||
                          (e.reachableOnFoot == cur->reachableOnFoot &&
                           doorFaceReach(e) < doorFaceReach(*cur));
            if (better)
                it->second = &e;
        }
        for (size_t i = 0; i < houses.size(); i++) {
            if (i > 0)
                json += ", ";
            int groundZ = static_cast<int>(pOutdoor->pTerrain.heightByPos(Vec3f{static_cast<float>(houses[i].x), static_cast<float>(houses[i].y), 0}));
            int doorZ = houses[i].z;
            int elevationDiff = doorZ - groundZ;
            std::string reachable = "false";
            float distanceToReachableSet = -1;  // -1: this house had no entrance-table row at all (a defect, not a gap to hide)
            float swimUnits = 0;
            float unprotectedSwimUnits = 0;
            auto it = entranceByHouseName.find(houses[i].name);
            if (it != entranceByHouseName.end()) {
                unprotectedSwimUnits = it->second->unprotectedSwimUnits;
                doorZ = static_cast<int>(it->second->z);
                elevationDiff = doorZ - groundZ;
                reachable = it->second->reachableOnFoot ? "true" : "false";
                distanceToReachableSet = it->second->distanceToReachableSet;
                swimUnits = it->second->swimUnits;
            }
            // Where the place IS, not just how far - a scenario that has to break a long
            // journey into legs needs a coordinate to aim at, the same way a player uses the map.
            // (D22): `via` only appears when the flood's own path here genuinely crossed
            // water - an honest "how", not a bare boolean, for the one route class `reachable_on_foot`
            // could not previously distinguish from a real, dry-land route.
            // (D23): `sampleTraversabilityField`/`planFieldRoute` (the long-range route
            // planner `execWalkTo` actually uses) were made swim-aware this ticket, mirroring the
            // flood above - but ground truth (`GAME_TEST(MM8, GroundTruthFreshSpawnSwimToAbandoned-
            // Temple)`/`GroundTruthHissHutToAbandonedTemple`) measured the real walker still
            // stalling 1435/1645 units short, against the destination building's own wall near the
            // water's edge, even after the fix - a real router obstacle, not a water refusal. This
            // "via: swim" fact is generic (every swim-reachable house on the card, not just the
            // temple), and no house's swim route has yet been ground-truth-confirmed as walker-
            // executable end to end - qualify every one of them, not just this one quest's target,
            // so the model is never told a route the walker is not yet proven able to complete.
            json += fmt::format("{{\"name\": {}, \"type\": {}, \"dist\": {}, \"x\": {}, \"y\": {}, "
                                "\"door_z\": {}, \"ground_z\": {}, \"elevation_diff\": {}, "
                                "\"reachable_on_foot\": {}, \"distance_to_reachable_set\": {:.1f}{}{}}}",
                                jsonQuote(houses[i].name), houses[i].type, houses[i].dist,
                                houses[i].x, houses[i].y,
                                doorZ, groundZ, elevationDiff, reachable, distanceToReachableSet,
                                swimUnits > 0 ? fmt::format(", \"via\": {}", jsonQuote(
                                    partyCanSurviveWater()
                                        ? fmt::format("swim {:.0f} units (planner not yet confirmed to complete this crossing)", swimUnits)
                                        : fmt::format("only by swimming {:.0f} units, which drowns this party (10% of max HP "
                                                      "every 128 ticks) - MM8 moves between these islands by teleporter pad", swimUnits)))
                                : unprotectedSwimUnits > 0 ? fmt::format(", \"via\": {}", jsonQuote(fmt::format(
                                    "a route exists, with {:.0f} units of it through water. Deep water takes 10% of max HP every 128 ticks. "
                                    "go-to walks the route and stops at the first loss", unprotectedSwimUnits))) : std::string(),
                                houses[i].leadsTo.empty() ? std::string()
                                    : fmt::format(", \"leads_to\": {}", jsonQuote(houses[i].leadsTo)));
        }
        (void)entranceComputeMs;  // reported via entrances.json's own "compute_ms", not duplicated per-checkpoint here

        // (D1): the priced walk for the nearest houses - a pure read, see `estimateGoToCost`.
        g_componentMapId = MAP_INVALID;  // label from here once, then every house below shares it
        for (size_t i = 0; i < houses.size() && i < kMaxClickWorldRows; i++) {
            GoToCost c = estimateGoToCost(houses[i].name, /*reuseComponents=*/true);
            if (!routeCostsJson.empty())
                routeCostsJson += ", ";
            routeCostsJson += fmt::format(
                "{{\"target\": {}, \"reachable\": {}, \"map_changes\": {}, \"est_game_minutes\": {}, "
                "\"hostiles_near_route\": {}, \"water_cells_on_route\": {}, \"pads\": {}, \"estimate\": true}}",
                jsonQuote(c.target), c.reachable ? "true" : "false", c.mapChanges,
                c.routeUnits > 0 ? fmt::format("{:.1f}", c.estGameMinutes) : std::string("null"),
                c.hostilesNearRoute, c.waterCellsOnRoute, c.pads);
        }

        // 3: `state_card.py`'s own `test_size_cap_every_fixture` measured the byte cost
        // of 3 real house-name rows against the card's byte budget - no realistic map has more
        // than a couple of entrances overlapping one 1200-unit radius at once, so 3 is generous.
        // (`kMaxAffordanceRows`/`affordanceRows` are now declared above this `if (pOutdoor)` block -
        // see that declaration's own comment.)
        // (A1): the nearest houses as `{verb, target, allowed, reason}` rows - refused ones too, with
        // the verb's own words - own cap (`kMaxClickWorldRows`), separate from the shared counter.
        for (size_t i = 0; i < houses.size() && i < kMaxClickWorldRows; i++)
            g_extraAffordances.push_back(clickWorldAffordance(houses[i].name).toJson());
        for (const NearHouse &h : houses) {
            if (affordanceRows >= kMaxAffordanceRows)
                break;
            // Re-resolves through the SAME call `execClickWorld` makes (not `h.dist`, which is a
            // separately-computed number even though the formula happens to match) - see this
            // ticket's own note on `houseDistanceForClickWorld` above.
            float dist = 0;
            if (!houseDistanceForClickWorld(h.name, &dist) || dist > clickWorldReach())
                continue;
            if (affordanceRows > 0)
                affordancesJson += ", ";
            affordancesJson += fmt::format(
                "{{\"action\": \"click-world\", \"target\": {}, \"why\": \"inside the entrance radius\"}}",
                jsonQuote(h.name));
            affordanceRows++;
        }

        // (epic D3): a door face (a real map-transition entrance, e.g. a dungeon)
        // within the engine's own interaction range - gated on the IDENTICAL predicate
        // `execEnterDoor` itself enforces (`doorEntranceDistance`), the same D2 idiom the
        // `click-world` rows above already use, so this can never advertise a touch the engine's
        // own real interact key would refuse. `leadsTo` (already resolved above per house) tells
        // the model which destination map this door goes to.
        for (const NearHouse &h : houses) {
            if (affordanceRows >= kMaxAffordanceRows)
                break;
            float dist = 0;
            if (!doorEntranceDistance(h.name, &dist))
                continue;
            if (dist > engine->config->gameplay.KeyboardInteractionDepth.value())
                continue;
            if (affordanceRows > 0)
                affordancesJson += ", ";
            affordancesJson += fmt::format(
                "{{\"action\": \"enter-door\", \"target\": {}, \"why\": \"within interaction range of this door\"}}",
                jsonQuote(h.name));
            affordanceRows++;
        }
    } else {
        // indoor exit rows for the situation brief (this map's own EVENT_MoveToMap faces - see
        // `indoorExitRows`). Same `houses` field the outdoor branch fills, so `state_card.py`'s
        // `reachable` list and the model's own `walk-route <name>`/`enter-door <name>` verbs work
        // in a dungeon exactly as they do outside. `door_z`/`ground_z`/`elevation_diff` and the
        // `reachable_on_foot` pair are deliberately ABSENT here rather than filled with zeros:
        // there is no outdoor terrain to measure them against, and a zero would read as a
        // measured verdict.
        const std::vector<EntranceInfo> &exitRows = entranceTableForCurrentMap(nullptr);
        // Nearest row per name, not first-by-face-index: a dungeon has two doors back to the same
        // outdoor map (the Abandoned Temple's own entrance and its far exit), and reporting the
        // far one would hand the model a `dist` for a door it is not standing at while
        // `resolveDoorEntranceEntry` (which already picks nearest) fires the near one.
        std::vector<const EntranceInfo *> exits;
        for (const EntranceInfo &e : exitRows)
            exits.push_back(&e);
        std::sort(exits.begin(), exits.end(), [](const EntranceInfo *l, const EntranceInfo *r) {
            return doorFaceReach(*l) < doorFaceReach(*r);
        });
        std::set<std::string> seenExit;
        bool firstExit = true;
        for (const EntranceInfo *ep : exits) {
            const EntranceInfo &e = *ep;
            if (!seenExit.insert(e.houseName).second)
                continue;
            if (!firstExit)
                json += ", ";
            firstExit = false;
            const bool leavesMap = entranceLeavesMap(e);
            json += fmt::format("{{\"name\": {}, \"dist\": {}, \"x\": {}, \"y\": {}, \"z\": {}, "
                                "\"leads_to\": {}, \"is_map_exit\": {}}}",
                                jsonQuote(e.houseName), static_cast<int>(doorFaceReach(e)),
                                static_cast<int>(e.centroid.x), static_cast<int>(e.centroid.y),
                                static_cast<int>(e.centroid.z), jsonQuote(leavesMap ? e.houseName : std::string()),
                                leavesMap ? "true" : "false");
        }
    }
    json += "],\n";

    // Same `enter-door` affordance the outdoor branch emits, for an indoor exit within the
    // engine's own interaction range - gated on the IDENTICAL `doorEntranceDistance` predicate
    // `execEnterDoor` enforces, so it can never advertise a touch the engine would refuse.
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR) {
        std::set<std::string> seenExitAfford;
        for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr)) {
            if (affordanceRows >= kMaxAffordanceRows)
                break;
            if (!entranceLeavesMap(e) || !seenExitAfford.insert(e.houseName).second)
                continue;
            float dist = 0;
            if (!doorEntranceDistance(e.houseName, &dist))
                continue;
            if (dist > engine->config->gameplay.KeyboardInteractionDepth.value())
                continue;
            if (affordanceRows > 0)
                affordancesJson += ", ";
            affordancesJson += fmt::format(
                "{{\"action\": \"enter-door\", \"target\": {}, \"why\": \"within interaction range of this exit\"}}",
                jsonQuote(e.houseName));
            affordanceRows++;
        }
    }

    // (A1): this map's doors (EVENT_MoveToMap entrances), nearest first, as `enter-door` verb rows -
    // refused ones too, with the verb's own words; own cap (`kMaxEnterDoorRows`).
    {
        std::vector<const EntranceInfo *> doors;
        for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr))
            doors.push_back(&e);
        std::sort(doors.begin(), doors.end(), [](const EntranceInfo *l, const EntranceInfo *r) {
            return doorFaceReach(*l) < doorFaceReach(*r);
        });
        std::set<std::string> seenDoor;
        size_t doorRows = 0;
        for (const EntranceInfo *e : doors) {
            if (doorRows >= kMaxEnterDoorRows)
                break;
            if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR && !entranceLeavesMap(*e))
                continue;
            if (!seenDoor.insert(e->houseName).second)
                continue;
            if (std::optional<VerbAffordance> row = enterDoorAffordance(e->houseName)) {
                g_extraAffordances.push_back(row->toJson());
                doorRows++;
            }
        }
    }

    // --- teleporters: outdoor same-map pressure-plate BModel faces (epic D21) -
    // generic, no per-quest text. [[]]/D20 found these are real outdoor `BSPModel` faces
    // carrying `FACE_PRESSURE_PLATE`, walked onto (never clicked), firing a same-map
    // `EVENT_MoveToMap` (`isSameMapMoveToMapDest`, D20's own fix for the destination-string sentinel
    // "0"). This block finds EVERY such face on the current map - not a hardcoded event-id list -
    // so it generalizes past this ticket's own 8 known pads. `gate`/`gate_open` are read via the
    // SAME `Character::CompareVariable` call the interpreter itself runs for `EVENT_Compare` (the
    // exact mechanism `HasItemInHand`/QBits checks resolve to, so a `needs_item`/`QBits[n]` gate is
    // never a harness-guessed string parse) - taking the FIRST `EVENT_Compare` in the event's own
    // linear instruction order, not the nearest-to-the-move one: measured live on pad 453, the
    // real script branches "If(already-unlocked QBits[1]) -> go; else check the one-time
    // ItemInHand(617)/QBits[8] unlock, then go" - the OUTER check is the generically useful "is
    // this pad usable right now" fact (once unlocked, always usable again; the one-time unlock
    // chain itself is what the ladder's own prerequisite legs, task 4, cover). Picking the
    // LAST compare instead grabbed the inner QBits[8] check, which reads permanently true from an
    // unrelated early game-start event and never reflects the party's own live item state - a
    // tighter proxy than D20's own named "does the function mention QBits ANYWHERE" caveat, but
    // still a heuristic: a pad whose outer branch tests something OTHER than "already unlocked"
    // could read wrong, same honesty D20's own caveat already flags.
    // `reachable_on_foot`/`dist` reuse a per-map-load cached flood from the party's own position
    // (same staleness-as-the-map's own entrance table already accepts) so a live per-round card
    // dump never re-pays D20's own measured ~6.6s-per-pose flood cost.
    json += "  \"teleporters\": [";
    if (pOutdoor) {
        static MapId teleporterGridMapId = MAP_INVALID;
        static ReachabilityGrid teleporterGrid;
        if (engine->_currentLoadedMapId != teleporterGridMapId) {
            teleporterGrid = computeReachabilityGrid(pParty->pos);
            teleporterGridMapId = engine->_currentLoadedMapId;
        }
        std::string ownFileName = ascii::toLower(pMapTable->pInfos[engine->_currentLoadedMapId].fileName);
        std::map<int, std::vector<Vec3f>> facesByEvent;
        for (const BSPModel &model : pOutdoor->pBModels) {
            for (const BLVFace &face : bmodelFaces(model)) {
                if (!face.Pressure_Plate() || face.eventId == 0)
                    continue;
                Vec3f sum{};
                for (int vid : face.vertexIds)
                    sum += pOutdoor->vertices[vid];
                Vec3f pos = face.vertexIds.empty() ? model.position : sum / static_cast<float>(face.vertexIds.size());
                facesByEvent[static_cast<int>(face.eventId)].push_back(pos);
            }
        }
        bool firstTeleporter = true;
        for (const auto &[eventId, positions] : facesByEvent) {
            if (!engine->_localEventMap.hasEvent(eventId))
                continue;
            const std::vector<EvtInstruction> &fn = engine->_localEventMap.function(eventId);
            bool sameMapMove = false;
            Vec3f landing{};
            const EvtInstruction *guardIns = nullptr;
            for (const EvtInstruction &ir : fn) {
                // FIRST `EVENT_Compare` only (not nearest-to-the-move): real pad scripts branch
                // "If(already-unlocked) -> go; else check the one-time unlock condition, then go"
                // (confirmed live on pad 453: QBits[1] first, a deeper QBits[8]/ItemInHand(617)
                // check only reached on the NOT-yet-unlocked path) - the outer check is the
                // generically useful "is this pad usable right now" fact (once unlocked, always
                // usable again), while the ladder's own prerequisite legs (task 4) cover
                // the one-time unlock chain itself. Measured live: picking the LAST compare instead
                // grabbed the inner QBits[8] check, which stayed permanently true from an unrelated
                // early game-start event and never reflected the party's own item state.
                if (ir.opcode == EVENT_Compare && guardIns == nullptr)
                    guardIns = &ir;
                if (ir.opcode == EVENT_MoveToMap && isSameMapMoveToMapDest(ir.str, ownFileName)) {
                    sameMapMove = true;
                    landing = Vec3f{static_cast<float>(ir.data.move_map_descr.x),
                                    static_cast<float>(ir.data.move_map_descr.y),
                                    static_cast<float>(ir.data.move_map_descr.z)};
                    break;
                }
            }
            if (!sameMapMove)
                continue;
            Vec3f pos{};
            for (const Vec3f &p : positions)
                pos += p;
            pos /= static_cast<float>(positions.size());
            std::string gate = "none";
            if (guardIns)
                gate = guardIns->toString(EVT_SOURCE_MAP);
            bool gateOpen = padScriptOpens(eventId, ownFileName);
            float dist = planarDistance(pos, pParty->pos);
            int idx = teleporterGrid.index(pos.x, pos.y);
            bool reachableOnFoot = teleporterGrid.seen[idx] && std::abs(teleporterGrid.height[idx] - pos.z) <= 250.0f;
            if (!firstTeleporter)
                json += ", ";
            firstTeleporter = false;
            json += fmt::format(
                "{{\"name\": {}, \"pos\": [{:.0f}, {:.0f}, {:.0f}], \"dist\": {:.0f}, "
                "\"reachable_on_foot\": {}, \"lands_at\": [{:.0f}, {:.0f}, {:.0f}], "
                "\"gate\": {}, \"gate_open\": {}}}",
                jsonQuote(fmt::format("teleporter pad {}", eventId)),
                pos.x, pos.y, pos.z, dist, reachableOnFoot ? "true" : "false",
                landing.x, landing.y, landing.z, jsonQuote(gate), gateOpen ? "true" : "false");
        }
    }
    json += "],\n";

    // --- chests: live engine state, not the static `map_chests` KB export (epic
    // D5) ---------------------------------------------------------------------------
    // `vChests` is a fixed-size (<=20) per-map array; an unplaced slot
    // no face on this map opens is skipped. A slot a face here opens is a real placed
    // chest on THIS map - an unplaced slot is skipped, never reported as a phantom chest at the
    // origin. `opened` reads `Chest::Initialized()` (the `CHEST_ITEMS_PLACED` flag) - the one
    // persistent bit the engine itself sets the first time `Chest::open` actually succeeds for
    // that chest (`PlaceItems`'s own guard), snapshotted the same as every other `Chest` field -
    // never a harness-invented "have we touched this" tracker. `chests_opened` (the flat list
    // project tooling's own `_chest_opened_done` already expects,
    // see project notes's "Pending facts named for D5" section) is computed over
    // the WHOLE map, never sector-filtered, so a milestone doesn't silently un-complete itself the
    // moment the party walks to a different room; `chests` (the richer per-chest row the CARD
    // renders) is capped to the party's own current sector indoors (no realistic dungeon needs a
    // chest three rooms away in its immediate state) or nearest-5 outdoors (no sector concept
    // there) so this can't blow the byte budget on a chest-heavy map.
    std::vector<int> chestsOpenedGlobal;
    struct NearChest { int chestId; float dist; bool opened; bool trapped; bool hasItems; Vec3f pos; };
    std::vector<NearChest> nearChests;
    int partySector = (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR && pIndoor) ? pIndoor->GetSector(pParty->pos) : -1;
    for (size_t i = 0; i < vChests.size(); i++) {
        const Chest &chest = vChests[i];
        // a slot's position survives from another map when this map's faces do not place it, and the list named
        // chests no face here opens (the Naga Vault's 19, 0, 9, 8; Ravenshore's 9 and 2 on Dagger Wound). The party flew to them
        // for nothing. A chest is listed when a face on this map opens it.
        const std::optional<ChestFaceEntry> openingFace = resolveChestFaceEntry(static_cast<int>(i));
        if (!openingFace)
            continue;
        bool opened = chest.Initialized();
        if (opened)
            chestsOpenedGlobal.push_back(static_cast<int>(i));
        // Nearest-5 everywhere, indoors as well as out (idol-run 2026-09-08). The sector filter this
        // replaces hid a chest the moment the party stepped out of its room - measured live, the
        // party walked back up the Abandoned Temple's stair and the card stopped carrying the very
        // safe the current plan step was telling it to open, coordinates and all, so the model had
        // nothing left to walk back to. A chest a room away is exactly what a player remembers.
        bool hasItems = false;
        for (auto &&entry : chest.inventory.entries()) {
            (void)entry;
            hasItems = true;
            break;
        }
        // A chest's own position can be far from the face that opens it (the Naga Vault's chest 2), so the row is that face's.
        Vec3f pos = openingFace->position;
        float dist = planarDistance(pos, pParty->pos);
        chestEntranceDistance(static_cast<int>(i), &dist);
        nearChests.push_back({static_cast<int>(i), dist, opened, static_cast<bool>(chest.Trapped()), hasItems, pos});
    }
    std::sort(nearChests.begin(), nearChests.end(),
              [](const NearChest &l, const NearChest &r) { return l.dist < r.dist; });
    if (nearChests.size() > 5)
        nearChests.resize(5);
    json += "  \"chests\": [";
    for (size_t i = 0; i < nearChests.size(); i++) {
        if (i > 0)
            json += ", ";
        // `x`/`y`/`z` (idol-run 2026-09-08): without a coordinate the model could only ever interact with a
        // chest it had already stumbled into range of - it had no way to WALK to one the card told
        // it about. `trapped` is the engine's own `CHEST_TRAPPED` flag: a trapped chest's first
        // interaction spends the trap instead of opening (see `execInteractChest`), and the model
        // needs to be able to tell that apart from a chest that simply refused.
        // `stand_at` (idol-run 2026-09-08): a spot the party can actually occupy within the engine's own
        // interaction range of this chest. The chest's own x/y/z is INSIDE the furniture - measured
        // live, the model dutifully walked at the Idol safe's own coordinates round after round and
        // stayed a thousand units out, because there is no standing room there. Probed with the same
        // stationary body-fit check the traversability field uses, so it can only ever name a spot
        // the party could really stand in.
        Vec3f standAt = standingSpotNear(nearChests[i].pos);
        // `bearing_deg`: party-relative, as the monster rows carry it.
        const int chestBearingGame = angleDelta(yawToGame(yawToward(pParty->pos, nearChests[i].pos)), pParty->_viewYaw);
        // a trap is found by Perception, so the public view leaves the trapped key out until then.
        const bool trapKnown = !g_publicView || pParty->checkPartyPerceptionAgainstCurrentMap();
        const std::string trappedField = trapKnown ? fmt::format(", \"trapped\": {}", nearChests[i].trapped ? "true" : "false") : "";
        json += fmt::format("{{\"chest_id\": {}, \"dist\": {:.1f}, \"bearing_deg\": {:.1f}, \"opened\": {}{}, "
                            "\"stand_at\": [{}, {}, {}], "
                            "\"x\": {}, \"y\": {}, \"z\": {}}}",
                            nearChests[i].chestId, nearChests[i].dist, chestBearingGame * 360.0f / 2048.0f,
                            nearChests[i].opened ? "true" : "false", trappedField,
                            static_cast<int>(standAt.x), static_cast<int>(standAt.y), static_cast<int>(standAt.z),
                            static_cast<int>(nearChests[i].pos.x), static_cast<int>(nearChests[i].pos.y),
                            static_cast<int>(nearChests[i].pos.z));
    }
    json += "],\n";
    // STEWARD 2026-09-08 (idol-run, front door): faces a player can click that DO something - wall
    // buttons, door handles, light tiles, levers. Chests and map doors have their own rows already.
    {
        struct NearFace { int eventId; int faceId; std::string label; Vec3f pos; float dist; bool decoration = false; };
        std::vector<NearFace> rows;
        auto considerFace = [&](int eventId, int faceId, const Vec3f &c, bool outlined, bool clickable) {
            const std::string label = interactableLabel(eventId, outlined, clickable);
            if (label.empty())
                return;
            float d = distance3D(c, pParty->pos);  // the measure interact-face refuses by
            if (d > 3000.0f || beyondRenderDistance(c))
                return;
            for (NearFace &r : rows)
                if (r.eventId == eventId) {
                    if (d < r.dist) {
                        r.dist = d;
                        r.pos = c;
                        r.faceId = faceId;
                    }
                    return;
                }
            rows.push_back({eventId, faceId, label, c, d});
        };
        if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            if (pIndoor) {
                for (size_t i = 0; i < pIndoor->faces.size(); i++) {
                    const BLVFace &f = pIndoor->faces[i];
                    if (f.eventId && !secretFaceHidden(f))
                        considerFace(f.eventId, static_cast<int>(i), f.boundingBox.center(), bool(f.attributes & FACE_IsSecret),
                                     clickableFace(f));
                }
            }
        } else if (pOutdoor) {
            // No stable per-face id exposed for outdoor faces anywhere in the replay code yet
            // (own `press-face`/`probePressFaceHonest` is indoor-only, out of scope to
            // extend here) - -1 just means "no press-face row for this one", `interact-face` below
            // is unaffected.
            for (const BSPModel &m : pOutdoor->pBModels)
                for (const BLVFace &f : bmodelFaces(m))
                    if (f.eventId && !secretFaceHidden(f)) considerFace(f.eventId, -1, f.boundingBox.center(), bool(f.attributes & FACE_IsSecret), clickableFace(f));
        }
        for (int decoId : listedDecorations()) {
            const LevelDecoration &d = pLevelDecorations[decoId];
            if (std::ranges::none_of(rows, [&](const NearFace &r) { return r.eventId == d.uEventID; }))
                rows.push_back({d.uEventID, -1, decorationLabel(d), d.vPosition, distance3D(d.vPosition, pParty->pos), true});
        }
        std::sort(rows.begin(), rows.end(), [](const NearFace &a, const NearFace &b) { return a.dist < b.dist; });
        if (rows.size() > 12)
            rows.resize(12);
        // idol-run 2026-09-09: a pressable face within the engine's own interaction range is an affordance,
        // the same way a chest or a door is - measured: the model stood 154 units from a button for
        // seven rounds and never pressed it while it sat only in the plain `interactables` list.
        for (const NearFace &r : rows) {
            if (r.dist > static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value()))
                continue;
            if (r.decoration)
                g_extraAffordances.push_back(fmt::format("{{\"action\": \"press-decoration\", \"event\": {}, \"why\": {}}}", r.eventId,
                                                         jsonQuote(r.label + " within reach - click it with press-decoration, or use-item with it as target")));
            else
                g_extraAffordances.push_back(fmt::format("{{\"action\": \"interact-face\", \"target\": {}, \"why\": {}}}",
                                                         r.eventId, jsonQuote(r.label + " within reach - press it with interact-face")));
        }
        // (epic field A0): "what can I honestly press from here" - the SAME
        // predicate `execPressFace` itself uses (`probePressFaceHonest`), run here with
        // activate=false so listing the card is never itself an action (A1's "one predicate, card
        // never lies" rule, ). Capped well below the `interactables` list's own 12 - each
        // row costs a real (zero-game-time) aim+redraw+pick, not just a distance lookup. Indoor
        // only (faceId >= 0) - see the outdoor comment above.
        constexpr size_t kMaxPressFaceRows = 3;
        size_t pressFaceRows = 0;
        for (const NearFace &r : rows) {
            if (pressFaceRows >= kMaxPressFaceRows)
                break;
            if (r.faceId < 0)
                continue;
            if (r.dist > 3000.0f) // same coarse gate `considerFace` already applies before this loop even runs
                continue;
            // One event can be carried by a whole cluster of faces (e.g. the d19 lift operator,
            // 3828-3841); the distance-nearest one is not always the one the honest pick can
            // resolve from here. Probe the few nearest cluster members, nearest first, and list
            // the first that is honestly pressable (the face the pick actually resolves to) - or,
            // if none is, the nearest one with ITS refusal. The verb runs the same predicate on
            // the listed face, so row and verb agree by construction.
            std::vector<std::pair<float, int>> cluster;
            for (size_t fi = 0; fi < pIndoor->faces.size(); fi++) {
                const BLVFace &cf = pIndoor->faces[fi];
                if (cf.eventId == r.eventId)
                    cluster.emplace_back(distance3D(cf.boundingBox.center(), pParty->pos), static_cast<int>(fi));
            }
            std::sort(cluster.begin(), cluster.end());
            constexpr size_t kMaxClusterProbes = 4;
            HonestPressCheck check;
            int listedFace = r.faceId;
            for (size_t ci = 0; ci < cluster.size() && ci < kMaxClusterProbes; ci++) {
                HonestPressCheck c = probePressFaceHonest(game, cluster[ci].second, /*activate=*/false);
                if (ci == 0) {
                    check = c;
                    listedFace = cluster[ci].second;
                }
                if (c.allowed) {
                    check = c;
                    listedFace = cluster[ci].second;  // the exact aim target that was verified
                    break;
                }
            }
            std::string turnField = check.turnNeeded
                ? fmt::format(", \"turnTo\": {}", check.turnYaw)
                : std::string();
            g_extraAffordances.push_back(fmt::format(
                "{{\"verb\": \"press-face\", \"face\": {}, \"event\": {}, \"allowed\": {}, \"reason\": {}{}}}",
                listedFace, r.eventId, check.allowed ? "true" : "false", jsonQuote(check.reason), turnField));
            pressFaceRows++;
        }
        json += "  \"interactables\": [";
        for (size_t i = 0; i < rows.size(); i++) {
            if (i > 0)
                json += ", ";
            json += fmt::format("{{\"event\": {}, \"label\": {}, {}\"dist\": {:.0f}, \"x\": {}, \"y\": {}, \"z\": {}}}",
                                rows[i].eventId, jsonQuote(rows[i].label), rows[i].decoration ? "\"kind\": \"decoration\", " : "", rows[i].dist,
                                static_cast<int>(rows[i].pos.x), static_cast<int>(rows[i].pos.y), static_cast<int>(rows[i].pos.z));
        }
        json += "],\n";
        // the loose items the party sees lying about, as a player sees them on screen.
        json += "  \"ground_items\": [";
        bool firstItem = true;
        for (SpriteObject &object : pSpriteObjects) {
            if (!groundItemSeen(object))
                continue;
            json += fmt::format("{}{{\"name\": {}, \"range\": \"{}\"}}", firstItem ? "" : ", ",
                                jsonQuote(pItemTable->items[object.containing_item.itemId].name),
                                coarseRange(distance3D(object.vPosition, pParty->pos)));
            firstItem = false;
        }
        json += "],\n";
    }
    // STEWARD 2026-09-08 (idol-run, front door): indoors, the openings out of the party's own sector -
    // the engine's sector portals, each with where it is and the far side's floor height. The card had
    // no "where can I go from here" indoors except map exits and far chests, and the model clicked the
    // exit 100 rounds running.
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && pIndoor) {
        IndoorGraph g = buildIndoorGraph();
        int here = pIndoor->GetSector(pParty->pos);
        // A player remembers the rooms already walked; the card is rebuilt from scratch every round, so
        // that memory has to be an engine-side fact. Lives for the process (a serve session), resets
        // with a new map.
        noteVisitedSector();
        const std::set<int> &sVisitedSectors = g_visitedSectors;
        struct PassageRow { int toSector; Vec3f pos; float dist; float farZ; };
        std::vector<PassageRow> rows;
        std::map<int, const IndoorSectorInfo *> byId;
        for (const IndoorSectorInfo &si : g.sectors)
            byId[si.sectorId] = &si;
        auto hereIt = byId.find(here);
        if (hereIt != byId.end()) {
            for (const IndoorPortalEdge &e : hereIt->second->portals) {
                if (e.faceId < 0 || static_cast<size_t>(e.faceId) >= pIndoor->faces.size())
                    continue;
                Vec3f c = pIndoor->faces[e.faceId].boundingBox.center();
                float farZ = c.z;
                auto farIt = byId.find(e.toSectorId);
                if (farIt != byId.end())
                    farZ = farIt->second->walkablePoint.z;
                rows.push_back({e.toSectorId, c, planarDistance(c, pParty->pos), farZ});
            }
        }
        std::sort(rows.begin(), rows.end(), [](const PassageRow &a, const PassageRow &b) { return a.dist < b.dist; });
        json += fmt::format("  \"sector\": {},\n", here);
        json += "  \"passages\": [";
        for (size_t i = 0; i < rows.size(); i++) {
            if (i > 0)
                json += ", ";
            json += fmt::format("{{\"name\": \"passage to sector {}\", \"to_sector\": {}, \"dist\": {:.0f}, \"x\": {}, \"y\": {}, \"z\": {}, \"far_side_floor_z\": {}, \"visited\": {}}}",
                                rows[i].toSector, rows[i].toSector, rows[i].dist, static_cast<int>(rows[i].pos.x), static_cast<int>(rows[i].pos.y),
                                static_cast<int>(rows[i].pos.z), static_cast<int>(rows[i].farZ),
                                sVisitedSectors.count(rows[i].toSector) ? "true" : "false");
        }
        json += "],\n";
    }
    json += "  \"chests_opened\": [";
    for (size_t i = 0; i < chestsOpenedGlobal.size(); i++) {
        if (i > 0)
            json += ", ";
        json += std::to_string(chestsOpenedGlobal[i]);
    }
    json += "],\n";

    // A chest within the engine's own interaction range is a row in the SAME `affordances` field
    // D2/D3 already established - never a chest-specific field of its own, per
    // this ticket's own binding rule. Gated on the IDENTICAL predicate `execInteractChest` itself
    // enforces (`chestEntranceDistance`), so this can never advertise a touch the engine's own real
    // interact key would refuse. An already-`opened` chest is not re-offered - a real player has no
    // reason to re-interact with a chest already emptied of its one-time contents.
    for (const NearChest &c : nearChests) {
        if (affordanceRows >= kMaxAffordanceRows)
            break;
        // `opened` is the engine's own CHEST_ITEMS_PLACED flag, which a TRAPPED chest sets on the
        // very interaction whose trap went off instead of opening it - gating the affordance on
        // that alone told the model "nothing to do here" while the idol was still sitting inside
        // (measured live, Abandoned Temple chest 19). What actually matters is whether anything is
        // still in there.
        if (c.opened && !c.hasItems)
            continue;
        float dist = 0;
        if (!chestEntranceDistance(c.chestId, &dist))
            continue;
        if (dist > engine->config->gameplay.KeyboardInteractionDepth.value())
            continue;
        if (affordanceRows > 0)
            affordancesJson += ", ";
        affordancesJson += fmt::format(
            "{{\"action\": \"interact-chest\", \"target\": {}, \"why\": \"within interaction range of this chest\"}}",
            c.chestId);
        affordanceRows++;
    }
    if (!g_extraAffordances.empty()) {  // idol-run 2026-09-09: pressable faces within reach (queued by the interactables block)
        for (const std::string &row : g_extraAffordances) {
            if (!affordancesJson.empty())
                affordancesJson += ", ";
            affordancesJson += row;
        }
        g_extraAffordances.clear();
    }
    // (A1): rest / cast-spell / use / sell / equip rows, allowed or not, each from the verb's own predicate.
    for (const VerbAffordance &row : collectVerbAffordances()) {
        if (!affordancesJson.empty())
            affordancesJson += ", ";
        affordancesJson += row.toJson();
    }
    json += "  \"route_costs\": [" + routeCostsJson + "],\n";
    json += "  \"affordances\": [" + affordancesJson + "],\n";

    // --- party inventory: live engine state, item ids + names (epic D5) --------
    // Union across ALL party members' own inventories, plus `pParty->pPickedItem` (the mouse-cursor
    // held item) - the EXACT set `Character::CompareVariable`'s own `VAR_PlayerItemInHands` case
    // checks (`inventory.find(N) || pParty->pPickedItem.itemId == N`), the real check a turn-in's
    // `HasItemInHand`/`ForPartyMember(5)` chain runs (project notes's own finding:
    // `give-item` only ever lands items on the ACTIVE character, but a turn-in checks ALL of them).
    // Deduplicated by item id (a card fact the model can act on is "do I have this item", not a
    // per-slot inventory grid) - `inventory_item_ids` is the flat list
    // `milestone_ladder._item_in_inventory_done` already expects (same KB doc's own "Pending facts
    // named for D5" section); `inventory` is the richer {id, name} row the CARD renders.
    std::set<int> inventoryIds;
    if (pParty->pPickedItem.itemId != ITEM_NULL)
        inventoryIds.insert(static_cast<int>(pParty->pPickedItem.itemId));
    // steward 2026-09-10: ALL party slots, not `[0, activeCharacterCount())`. MM8's party is five
    // slots and its active character is not necessarily slot 0 - measured on the Prophecies chest:
    // the loot landed in slot 3 (the engine's own active character) while this loop read only slot
    // 0, so the card said the party did not have item 652 while it plainly did, and a
    // `done: {"item": ...}` milestone could never fire.
    for (Character &member : pParty->pCharacters)
        for (InventoryEntry entry : member.inventory.entries())
            inventoryIds.insert(static_cast<int>(entry->itemId));
    json += "  \"inventory\": [";
    {
        bool first = true;
        for (int id : inventoryIds) {
            if (!first)
                json += ", ";
            first = false;
            json += fmt::format("{{\"id\": {}, \"name\": {}}}", id, jsonQuote(pItemTable->items[static_cast<ItemId>(id)].name));
        }
    }
    json += "],\n";
    json += "  \"inventory_item_ids\": [";
    {
        bool first = true;
        for (int id : inventoryIds) {
            if (!first)
                json += ", ";
            first = false;
            json += std::to_string(id);
        }
    }
    json += "],\n";

    // --- what the MAP gates, and whether the gate is open right now ---------------------------
    json += "  \"gates\": [";
    {
        int emitted = 0;
        std::set<std::string> seen;
        for (int eventId = 1; eventId <= 2000 && emitted < 40; eventId++) {
            if (!engine->_localEventMap.hasEvent(eventId))
                continue;
            for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
                if (ins.opcode != EVENT_Compare || emitted >= 40)
                    continue;
                std::string cond = ins.toString(EVT_SOURCE_MAP);
                if (!seen.insert(cond).second)
                    continue;
                // The engine's own predicate - the same call EvtInterpreter makes for this
                // opcode. "any active character satisfies it" is what the interpreter's
                // iterateCharacters loop amounts to for a party-wide gate; named as such in the
                // key so nobody reads more precision into it than is there.
                bool satisfied = false;
                for (int i = 0; i < pParty->activeCharacterCount(); i++) {
                    if (compareEvtVariable(pParty->pCharacters[i], ins.data.variable_descr.type,
                                                               ins.data.variable_descr.value)) {
                        satisfied = true;
                        break;
                    }
                }
                if (emitted > 0)
                    json += ", ";
                json += fmt::format("{{\"event\": {}, \"cond\": {}, \"satisfied_by_any\": {}}}",
                                    eventId, jsonQuote(cond), satisfied ? "true" : "false");
                emitted++;
            }
        }
    }
    json += "],\n";

    // --- party HP/mana/conditions, and who else is out there (epic C1) --------
    // The agent's brief used to have position but no state ("where am I", never "what state am I
    // in") and no sense of anything beyond the instant of collision. Every value below comes off
    // the engine's own accessors at this exact tick - no hand-authored knowledge, no filtering by
    // relevance (that is the state-card builder's job downstream, not this dump's).
    json += "  \"party\": {\"members\": [";
    {
        int aliveCount = 0;
        for (int i = 0; i < pParty->activeCharacterCount(); i++) {
            Character &c = pParty->pCharacters[i];
            if (i > 0)
                json += ", ";
            // idol-run 2026-09-09: what is in the hands decides what `attack` can do (melee reaches 407, a bow
            // shoots) - measured: 36 refused "equip the bow" rounds because the card could not say it was already on.
            auto slotName = [&](ItemSlot slot) -> std::string {
                InventoryEntry e = c.inventory.entry(slot);
                return e ? jsonQuote(pItemTable->items[e->itemId].unidentifiedName) : "null";
            };
            // (D4j): `active`/`item_count` so a GAP triage (or the state-card builder) can
            // see WHICH slot the engine's own round-robin (`Party::switchToNextActiveCharacter`)
            // left selected and who is actually holding what, instead of inferring it indirectly
            // from `pParty->activeCharacter()` at just one instant (the D4i dev's own gap).
            bool isActive = pParty->hasActiveCharacter() && pParty->activeCharacterIndex() == i;
            int itemCount = static_cast<int>(std::ranges::distance(c.inventory.entries()));
            // survivable-party counters (see project notes).
            std::string blocked = "{";
            for (int cond = 0; cond <= static_cast<int>(CONDITION_LAST); cond++)
                if (c._blockedConditionCounts[cond] > 0)
                    blocked += fmt::format("{}\"{}\": {}", blocked.size() > 1 ? ", " : "",
                                           magic_enum::enum_name(static_cast<Condition>(cond)), c._blockedConditionCounts[cond]);
            blocked += "}";
            // the potions in this member's bag, by the name `use-item` takes, with the count of each.
            std::map<std::string, int> potions;
            for (InventoryEntry entry : c.inventory.entries())
                if (entry->itemId >= ITEM_POTION_CURE_WOUNDS && entry->itemId <= ITEM_POTION_AWAKEN)
                    potions[entry->GetDisplayName()]++;
            std::string potionJson = "{";
            for (const auto &[kind, count] : potions)
                potionJson += fmt::format("{}{}: {}", potionJson.size() > 1 ? ", " : "", jsonQuote(kind), count);
            potionJson += "}";
            // Every paperdoll slot by the name `macro-equip` takes, null when it is empty, and the pack by item name.
            std::string worn = "{", pack = "[", spells = "[";
            for (ItemSlot slot : allItemSlots()) {
                InventoryEntry e = c.inventory.entry(slot);
                const std::string name = wornSlotName(slot);
                if (name.empty() || (!e && slot > ITEM_SLOT_RING1 && slot <= ITEM_SLOT_RING6))
                    continue;
                worn += fmt::format("{}{}: {}", worn.size() > 1 ? ", " : "", jsonQuote(name), e ? jsonQuote(pItemTable->items[e->itemId].name) : "null");
            }
            for (InventoryEntry entry : c.inventory.entries())
                if (entry.slot() == ITEM_SLOT_INVALID)
                    pack += fmt::format("{}{}", pack.size() > 1 ? ", " : "", jsonQuote(pItemTable->items[entry->itemId].name));
            // The spells the member knows by the name the spell book shows, with the SP one cast costs at the member's mastery.
            for (SpellId spell : allSpellbookSpells()) {
                Mastery mastery = c.getActualSkillValue(skillForSpell(spell)).mastery();
                if (!c.knowsSpell(spell) || mastery == MASTERY_NONE)
                    continue;
                spells += fmt::format("{}{{\"name\": {}, \"spell\": {}, \"cost\": {}}}", spells.size() > 1 ? ", " : "", jsonQuote(pSpellStats->pInfos[spell].name),
                                      jsonQuote(magic_enum::enum_name(spellEffect(spell))), pSpellDatas[spell].mana_per_skill[mastery]);
            }
            // the broken items the member wears or carries (the game draws them red). A broken weapon does not strike
            // and a broken armour does not protect; `macro-repair` has a shop mend them.
            std::string broken = "[";
            for (InventoryEntry entry : c.inventory.entries())
                if (entry->IsBroken())
                    broken += fmt::format("{}{}", broken.size() > 1 ? ", " : "", jsonQuote(pItemTable->items[entry->itemId].name));
            json += fmt::format("{{\"name\": {}, \"worn\": {}}}, \"pack\": {}], \"broken\": {}], \"spells\": {}], ", jsonQuote(c.name), worn, pack, broken, spells);
            // what the character sheet shows about growth - level, experience, what the next level asks, free skill
            // points. The trainer takes a level when experience reaches 1000 * L * (L + 1) / 2.
            // The character screen's class and race: a Vampire's Levitate and a Dark Elf's racial spells follow from them.
            json += fmt::format("\"class\": {}, \"race\": {}, \"promoted\": {}, ", jsonQuote(localization->className(c.classType)),
                                jsonQuote(c.GetRaceName()), classTierForClass(c.classType) > 1 ? "true" : "false");
            json += fmt::format("\"level\": {}, \"xp\": {}, \"xp_for_next_level\": {}, \"skill_points\": {}, ", c.uLevel, c.experience,
                                1000ull * c.uLevel * (c.uLevel + 1) / 2, c.uSkillPoints);
            json += fmt::format("\"active\": {}, \"item_count\": {}, \"potions\": {}, \"hp\": {}, \"max_hp\": {}, "
                                "\"mana\": {}, \"max_mana\": {}, \"weapon\": {}, \"bow\": {}, "
                                "\"survivable_conditions\": {}, \"blocked_conditions\": {}, \"would_have_ended\": {}, "
                                "\"would_have_ended_health\": {}, \"hp_lost\": {}, \"burn_ticks\": {}, \"lava_hp\": {}, "
                                "\"monster_damage\": {}, \"retail_hp\": {}, \"time_to_recovery\": {}, \"conditions\": [",
                                isActive ? "true" : "false", itemCount, potionJson,
                                c.GetHealth(), c.GetMaxHealth(), c.GetMana(), c.GetMaxMana(),
                                slotName(ITEM_SLOT_MAIN_HAND), slotName(ITEM_SLOT_BOW),
                                c._survivableConditions ? "true" : "false", blocked, c._wouldHaveEnded,
                                c._lastWouldHaveEndedHealth, c._hpLost, c._burnTicks, c._lavaHp,
                                c._hpLost - c._lavaDamage - c._drownDamage,
                                c.health - c._survivableHealthBonus,  // retail hp; would_have_ended is bonus-scale and cannot see a retail death
                                c.timeToRecovery.ticks());
            bool firstCondition = true;
            for (int condIdx = static_cast<int>(CONDITION_FIRST); condIdx <= static_cast<int>(CONDITION_LAST); condIdx++) {
                Condition condition = static_cast<Condition>(condIdx);
                if (condition == CONDITION_GOOD || !c.conditions.has(condition))
                    continue;
                if (!firstCondition)
                    json += ", ";
                firstCondition = false;
                std::string name = std::string(magic_enum::enum_name(condition));
                if (name.starts_with("CONDITION_"))
                    name = name.substr(10);
                json += jsonQuote(name);
            }
            json += "]}";
            // Same "gone" set `applyPrecondition`'s own combat-baseline reasoning already treats
            // as no-longer-fighting (Character.cpp:815) - not a harness-invented alive rule.
            if (c.conditions.hasNone({CONDITION_DEAD, CONDITION_ERADICATED, CONDITION_PETRIFIED}))
                aliveCount++;
        }
        // idol-run 2026-09-09: the engine's exhaustion rule (each game day without rest divides health and rolls
    // 5%*days for outright death, 10%*days for insanity, straight into the condition) killed two "passed"
    // runs unseen. A player sees the day count on the rest screen and the food in the HUD; so does the card.
    // `can_rest` is the game's own gate for the Rest button (Game.cpp UIMSG_RestWindow): no hostile within
    // CheckActors_proximity's radius (5120 outdoors / 2560 indoors), not airborne or on water, not turn-based.
    bool canRest = !CheckActors_proximity() && !pParty->bTurnBasedModeOn &&
                   !(pParty->uFlags & (PARTY_FLAG_AIRBORNE | PARTY_FLAG_STANDING_ON_WATER));
    // `game_hours`: the game clock, so a run's time cost per action is a number (idol-run 2026-09-09: 6 game
    // days went by in 80 rounds and the party died of exhaustion; nobody could say which verbs burned them).
    // `day_of_week`: ships and caravans sail on fixed weekdays (MM8's own Transport Locations.txt) - a
    // player reads the day off the calendar; the card had no such fact (steward 2026-09-11).
    static const char *kWeekdays[7] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
    // the party spells in force, as the icons at the screen's edge show them, with the game minutes each has left
    // (Fly, Invisibility, Feather Fall, Haste, ...). The player plans a sneak or a flight by them.
    std::string buffs = "[";
    for (PartyBuff buff : pParty->pPartyBuffs.indices()) {
        const SpellBuff &spellBuff = pParty->pPartyBuffs[buff];
        if (!spellBuff.Active())
            continue;
        buffs += fmt::format("{}{{\"name\": {}, \"minutes_left\": {}}}", buffs.size() > 1 ? ", " : "", jsonQuote(localization->partyBuffName(buff)),
                             (spellBuff.expireTime - pParty->GetPlayingTime()).ticks() / Duration::fromMinutes(1).ticks());
    }
    // MM8's Glamour, Levitation and Mist Form sit on the member that cast them, and the row says who holds each.
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        for (CharacterBuff buff : Segment(CHARACTER_BUFF_FIRST_MM8_RACIAL, CHARACTER_BUFF_LAST)) {
            const SpellBuff &spellBuff = pParty->pCharacters[i].pCharacterBuffs[buff];
            if (!spellBuff.Active())
                continue;
            buffs += fmt::format("{}{{\"name\": {}, \"minutes_left\": {}, \"on\": {}}}", buffs.size() > 1 ? ", " : "",
                                 jsonQuote(localization->characterBuffName(buff)),
                                 (spellBuff.expireTime - pParty->GetPlayingTime()).ticks() / Duration::fromMinutes(1).ticks(),
                                 jsonQuote(pParty->pCharacters[i].name));
        }
    }
    buffs += "]";
    json += fmt::format("], \"buffs\": {}, \"alive_count\": {}, \"days_without_rest\": {}, \"food\": {}, \"can_rest\": {}, \"game_hours\": {:.2f}, \"day_of_week\": {}}},\n", buffs, aliveCount,
                        static_cast<int>(pParty->days_played_without_rest), pParty->GetFood(), canRest ? "true" : "false",
                        pParty->GetPlayingTime().toMinutes() / 60.0, jsonQuote(kWeekdays[pParty->uCurrentDayOfMonth % 7]));
    // `status_bar`: the game's own one-line feedback ("The button will not move", "You don't have enough food
    // to rest", ...) - a player reads it; the card had no such fact. The bar shows a line for two seconds, so a line
    // older than the step that just ran is off the screen and reads as empty here.
    const bool lineOfThisStep = engine->_statusBar->lastEventSeq() != g_statusBarSeqAtStepStart;
    json += fmt::format("  \"status_bar\": {},\n", jsonQuote(lineOfThisStep ? engine->_statusBar->lastEvent() : std::string()));
    // STEWARD 2026-09-09: the same line was read as fresh feedback ten rounds after it was set ("Are you
    // sure? Click again to quit" sat on every card of a 120-round run). The loop compares this counter
    // round to round and blanks a stale line.
    json += fmt::format("  \"status_bar_seq\": {},\n", engine->_statusBar->lastEventSeq());
    }

    // The nearest N live actors (default 6, `setup: { nearby_n: N }` overrides per scenario), or every seen one in the
    // public view. Reported on EVERY dump - not gated on `g_lastNonEmptyCollision` like `contact` above, so a
    // hostile the party hasn't touched yet is still visible. `hostile` and `hp` read the same
    // engine calls `fightBlockingActorIfHostile` already uses; `IsNotAlive` is the
    // engine's own dead/dying/removed/stoned/disabled filter, not a distance-only guess.
    json += "  \"nearby\": [";
    {
        struct NearbyActor {
            std::string name;
            bool hostile = false;
            float dist3d = 0.0f;   // idol-run 2026-09-09: the engine's own melee test is 3D distance minus radius <= 407
            int radius = 0;
            float dist = 0.0f;
            float bearingDeg = 0.0f;
            int hp = 0;
            int index = -1;
            Actor *actor = nullptr;
        };
        std::vector<NearbyActor> nearby;
        for (Actor &actor : pActors) {
            if (actor.IsNotAlive() || (g_publicView && !actorSeen(actor)))
                continue;
            NearbyActor n;
            n.name = actorTypeName(actor);
            n.hostile = actor.GetActorsRelation(nullptr) != HOSTILITY_FRIENDLY;
            n.dist3d = (actor.pos - pParty->pos).length();
            n.radius = actor.radius;
            n.dist = (actor.pos - pParty->pos).length();
            // Relative to the party's own facing (`_viewYaw`), same signed-shortest-turn
            // convention `turnTowardsYaw` uses - positive means turn left to face it, so the
            // model can act on this without doing its own trigonometry.
            int bearingGame = angleDelta(yawToGame(yawToward(pParty->pos, actor.pos)), pParty->_viewYaw);
            n.bearingDeg = bearingGame * 360.0f / 2048.0f;
            n.hp = actor.hp;
            n.index = actor.id;
            n.actor = &actor;
            nearby.push_back(n);
        }
        std::sort(nearby.begin(), nearby.end(),
                  [](const NearbyActor &l, const NearbyActor &r) { return l.dist < r.dist; });
        // The public view lists every seen actor, as `threat.visible` does. The cap only applies to the private dump.
        size_t keep = std::max(0, g_situationNearbyCount);
        if (!g_publicView && nearby.size() > keep)
            nearby.resize(keep);
        for (size_t i = 0; i < nearby.size(); i++) {
            if (i > 0)
                json += ", ";
            if (g_publicView) {
                json += fmt::format("{{\"name\": {}, \"hostile\": {}, \"in_reach\": {}, \"range\": \"{}\", \"bearing_deg\": {:.0f}, "
                                    "\"health_pct\": {}, \"in_view\": true}}",
                                    jsonQuote(nearby[i].name), nearby[i].hostile ? "true" : "false",
                                    (nearby[i].dist3d - nearby[i].radius) <= 407.0f ? "true" : "false",
                                    coarseRange(nearby[i].dist3d - nearby[i].radius), nearby[i].bearingDeg,
                                    healthPct(*nearby[i].actor));
                continue;
            }
            json += fmt::format("{{\"name\": {}, \"hostile\": {}, \"in_reach\": {}, \"dist\": {:.1f}, \"bearing_deg\": {:.1f}, "
                                "\"hp\": {}, \"index\": {}, \"in_view\": {}}}",
                                jsonQuote(nearby[i].name), nearby[i].hostile ? "true" : "false",
                                (nearby[i].dist3d - nearby[i].radius) <= 407.0f ? "true" : "false",
                                nearby[i].dist, nearby[i].bearingDeg, nearby[i].hp, nearby[i].index,
                                actorInView(*nearby[i].actor) ? "true" : "false");
        }
    }
    json += "],\n";

    // threat (epic ): the nearest live hostiles with their table stats, and the party's
    // healing/cure potions by kind. `damage` is [min, max] of the first attack, `resist` lists nonzero
    // resistances only, `in_view` is the monster inside the party's forward half-plane with line of sight, `aimable` is
    // `aimableAfterALook`, and `shown_as` is the name the status bar gives the monster, which the monster verbs take too.
    // `unlisted` counts, per kind, the live hostiles past the 8 nearest rows, so a kind the rows cut off still shows.
    // `visible` holds a row for every in-view hostile, so a monster the 8 nearest rows cut off still shows.
    constexpr float kThreatBodiesRange = 5120.0f;  // CheckActors_proximity's outdoor range, inside it a hostile refuses a rest
    json += "  \"threat\": {\"monsters\": [";
    std::map<std::string, int> unlisted;
    std::string visibleRows;
    {
        constexpr size_t kThreatMonsterCap = 8;
        std::vector<std::pair<float, Actor *>> hostiles;
        for (Actor &actor : pActors) {
            if (!actor.IsNotAlive() && actor.GetActorsRelation(nullptr) != HOSTILITY_FRIENDLY)
                hostiles.emplace_back((actor.pos - pParty->pos).length(), &actor);
        }
        std::sort(hostiles.begin(), hostiles.end(), [](const auto &l, const auto &r) { return l.first < r.first; });
        auto threatRow = [](Actor &actor, float dist, bool comma) {
            if (g_publicView)
                return (comma ? std::string(", ") : std::string()) + publicMonsterRowJson(actor);
            const MonsterInfo &info = actor.monsterInfo;
            const std::pair<const char *, uint8_t> resistances[] = {
                {"fire", info.resFire}, {"air", info.resAir}, {"water", info.resWater}, {"earth", info.resEarth},
                {"mind", info.resMind}, {"spirit", info.resSpirit}, {"body", info.resBody}, {"light", info.resLight},
                {"dark", info.resDark}, {"physical", info.resPhysical}};
            std::string resist;
            for (const auto &[resName, resValue] : resistances)
                if (resValue > 0)
                    resist += fmt::format("{}\"{}\": {}", resist.empty() ? "" : ", ", resName, resValue);
            int damageMin = info.attack1DamageDiceRolls + info.attack1DamageBonus;
            int damageMax = info.attack1DamageDiceRolls * info.attack1DamageDiceSides + info.attack1DamageBonus;
            return fmt::format("{}{{\"name\": {}, \"shown_as\": {}, \"level\": {}, \"hp\": {}, \"max_hp\": {}, \"damage\": [{}, {}], "
                               "\"resist\": {{{}}}, \"dist\": {:.1f}, \"x\": {:.0f}, \"y\": {:.0f}, \"z\": {:.0f}, \"radius\": {}, \"in_view\": {}, "
                               "\"aimable\": {}, \"hostile\": true}}",
                               comma ? ", " : "", jsonQuote(actorTypeName(actor)),
                               jsonQuote(info.id != MONSTER_INVALID ? actor.GetDisplayName() : actorTypeName(actor)), info.level, actor.hp, info.hp,
                               damageMin, damageMax, resist, dist, actor.pos.x, actor.pos.y, actor.pos.z, actor.radius,
                               actorInView(actor) ? "true" : "false", aimableAfterALook(actor) ? "true" : "false");
        };
        for (const auto &[dist, actor] : hostiles)
            if (actorSeen(*actor) || (!g_publicView && actorInView(*actor)))
                visibleRows += threatRow(*actor, dist, !visibleRows.empty());
        if (g_publicView) {
            json += visibleRows;
        } else {
            for (size_t i = kThreatMonsterCap; i < hostiles.size(); i++)
                unlisted[actorTypeName(*hostiles[i].second)]++;
            if (hostiles.size() > kThreatMonsterCap)
                hostiles.resize(kThreatMonsterCap);
            for (size_t i = 0; i < hostiles.size(); i++)
                json += threatRow(*hostiles[i].second, hostiles[i].first, i > 0);
        }
    }
    // `bodies`: every living actor within kThreatBodiesRange, nearest first, as [index, name, x, y, z, radius, hostile]. A walk
    // under Invisibility is planned around all of them, the eight rows above are only the nearest hostiles.
    json += "], \"visible\": [" + visibleRows + "], \"bodies\": [";
    {
        std::vector<std::pair<float, Actor *>> bodies;
        for (Actor &actor : pActors)
            if (!g_publicView && !actor.IsNotAlive() && (actor.pos - pParty->pos).length() <= kThreatBodiesRange)
                bodies.emplace_back((actor.pos - pParty->pos).length(), &actor);
        std::sort(bodies.begin(), bodies.end(), [](const auto &l, const auto &r) { return l.first < r.first; });
        for (size_t i = 0; i < bodies.size(); i++) {
            Actor &actor = *bodies[i].second;
            json += fmt::format("{}[{}, {}, {:.0f}, {:.0f}, {:.0f}, {}, {}]", i > 0 ? ", " : "", actor.id, jsonQuote(actorTypeName(actor)), actor.pos.x,
                                actor.pos.y, actor.pos.z, actor.radius, actor.GetActorsRelation(nullptr) != HOSTILITY_FRIENDLY ? "true" : "false");
        }
    }
    json += fmt::format("], \"bodies_range\": {:.0f}, \"unlisted\": {{", kThreatBodiesRange);
    bool firstUnlisted = true;
    for (const auto &[kind, count] : unlisted) {
        json += fmt::format("{}{}: {}", firstUnlisted ? "" : ", ", jsonQuote(kind), count);
        firstUnlisted = false;
    }
    json += "}, \"potions\": {";
    {
        std::map<std::string, int> potions;
        for (int i = 0; i < pParty->activeCharacterCount(); i++)
            for (InventoryEntry entry : pParty->pCharacters[i].inventory.entries())
                if (entry->itemId >= ITEM_POTION_CURE_WOUNDS && entry->itemId <= ITEM_POTION_AWAKEN)
                    potions[std::string(magic_enum::enum_name(entry->itemId))]++;
        bool firstPotion = true;
        for (const auto &[kind, count] : potions) {
            json += fmt::format("{}{}: {}", firstPotion ? "" : ", ", jsonQuote(kind), count);
            firstPotion = false;
        }
    }
    // Known spells the member can pay for right now, cost at the member's current mastery in the spell's school
    // (CastSpellInfo's own `mana_per_skill[mastery]` lookup), in spell-id order, capped per member.
    json += "}, \"castable\": {";
    {
        constexpr int kCastableSpellCap = 8;
        for (int i = 0; i < pParty->activeCharacterCount(); i++) {
            Character &c = pParty->pCharacters[i];
            json += fmt::format("{}{}: {{", i > 0 ? ", " : "", jsonQuote(c.name));
            int emitted = 0;
            for (SpellId spell : allSpellbookSpells()) {
                // The cap limits the regular spells. Racial abilities come after them and one race knows few.
                if (emitted >= kCastableSpellCap && isRegularSpell(spell))
                    continue;
                Mastery mastery = c.getActualSkillValue(skillForSpell(spell)).mastery();
                if (!c.knowsSpell(spell) || mastery == MASTERY_NONE)
                    continue;
                int cost = pSpellDatas[spell].mana_per_skill[mastery];
                if (cost > c.GetMana())
                    continue;
                json += fmt::format("{}{}: {}", emitted > 0 ? ", " : "", jsonQuote(std::string(magic_enum::enum_name(spellEffect(spell)))), cost);
                emitted++;
            }
            json += "}";
        }
    }
    json += "}},\n";

    // hunting_grounds (epic ): the live hostile groups on this map, one row per monster type, nearest first.
    // `group` is the internal name `macro-hunt` matches; `gold` is the bestiary's dice as [rolls, rolls * sides]; `damage` is
    // the first attack's range. The H2 card decides which group the party can beat from these and `members`.
    // `aggro` is the group's aggro radius and `at` is every live member's position, so the card can test a walk against
    // the groups it cannot beat. Each `at` entry is one live member: its position, its distance from the party and
    // the name of the actor that would fight it first (`contestingRival`, null when none).
    json += "  \"hunting_grounds\": [";
    {
        struct Member {
            Vec3f pos;
            float dist = 0;
            std::string rival;
        };
        struct Ground {
            MonsterId row = MONSTER_INVALID;
            int count = 0;
            float dist = 1e30f;
            int aggro = 0;
            std::vector<Member> at;
        };
        std::map<MonsterId, Ground> grounds;
        for (Actor &actor : pActors) {
            MonsterId row = actor.monsterInfo.id != MONSTER_INVALID ? actor.monsterInfo.id : actor.monsterId;
            if (actor.IsNotAlive() || actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY || row == MONSTER_INVALID)
                continue;
            Ground &ground = grounds[row];
            ground.row = row;
            ground.count++;
            const float dist = (actor.pos - pParty->pos).length();
            ground.dist = std::min(ground.dist, dist);
            ground.aggro = Actor::hostilityAggroRange(actor.monsterInfo.hostilityType);
            Actor *rival = contestingRival(actor);
            ground.at.push_back({actor.pos, dist, rival ? actorTypeName(*rival) : ""});
        }
        std::vector<Ground> sorted;
        for (const auto &[row, ground] : grounds)
            sorted.push_back(ground);
        std::sort(sorted.begin(), sorted.end(), [](const Ground &l, const Ground &r) { return l.dist < r.dist; });
        for (size_t i = 0; i < sorted.size(); i++) {
            const MonsterInfo &info = pMonsterStats->infos[sorted[i].row];
            int damageMin = info.attack1DamageDiceRolls + info.attack1DamageBonus;
            int damageMax = info.attack1DamageDiceRolls * info.attack1DamageDiceSides + info.attack1DamageBonus;
            std::string at;
            for (const Member &member : sorted[i].at)
                at += fmt::format("{}{{\"pos\": [{:.1f}, {:.1f}], \"dist\": {:.1f}, \"rival\": {}}}", at.empty() ? "" : ", ",
                                  member.pos.x, member.pos.y, member.dist, member.rival.empty() ? "null" : jsonQuote(member.rival));
            json += fmt::format("{}{{\"group\": {}, \"level\": {}, \"hp\": {}, \"count\": {}, \"dist\": {:.1f}, \"xp\": {}, "
                                "\"gold\": [{}, {}], \"damage\": [{}, {}], \"aggro\": {}, \"at\": [{}]}}",
                                i > 0 ? ", " : "", jsonQuote(info.internalName), info.level, info.hp, sorted[i].count,
                                sorted[i].dist, info.exp, info.goldDiceRolls, info.goldDiceRolls * info.goldDiceSides,
                                damageMin, damageMax, sorted[i].aggro, at);
        }
    }
    json += "],\n";

    // options (epic ): the party's full menu as engine facts. Shop and guild rows cover every
    // house in the save, not only this map - `state_card.options_card` keeps the ones on the current map.
    json += "  \"options\": {\"members\": [";
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        Character &c = pParty->pCharacters[i];
        if (i > 0)
            json += ", ";
        json += fmt::format("{{\"name\": {}, \"class\": {}, \"level\": {}, \"luck\": {}, \"skills\": [", jsonQuote(c.name),
                            jsonQuote(localization->className(c.classType)), c.uLevel, c.GetBaseLuck());
        bool first = true;
        // The MM8 race skills are numbered after the visible range, see `spendSkillPointsRefusal`.
        for (int s = static_cast<int>(SKILL_FIRST_VISIBLE); s <= static_cast<int>(SKILL_LAST_MM8_ONLY); s++) {
            if (s > static_cast<int>(SKILL_LAST_VISIBLE) && s < static_cast<int>(SKILL_FIRST_MM8_ONLY))
                continue;
            Skill skill = static_cast<Skill>(s);
            CombinedSkillValue value = c.getActualSkillValue(skill);
            if (value.mastery() == MASTERY_NONE)
                continue;
            json += fmt::format("{}{{\"skill\": {}, \"mastery\": {}, \"level\": {}, \"max_level\": {}}}", first ? "" : ", ",
                                jsonQuote(localization->skillName(skill)),
                                jsonQuote(magic_enum::enum_name(value.mastery())), value.level(), skills_max_level[skill]);
            first = false;
        }
        json += "], \"known_spells\": [";
        first = true;
        for (SpellId spell : allSpellbookSpells()) {
            if (!c.knowsSpell(spell))
                continue;
            Mastery mastery = c.getActualSkillValue(skillForSpell(spell)).mastery();
            std::string cost = mastery == MASTERY_NONE ? "null" : std::to_string(pSpellDatas[spell].mana_per_skill[mastery]);
            json += fmt::format("{}{{\"spell\": {}, \"school\": {}, \"base_damage\": {}, \"cost\": {}, \"targets_monster\": {}}}",
                                first ? "" : ", ", jsonQuote(magic_enum::enum_name(spellEffect(spell))),
                                jsonQuote(localization->skillName(skillForSpell(spell))), static_cast<int>(pSpellDatas[spell].baseDamage),
                                cost, spellAimsAtMonster(spell) ? "true" : "false");
            first = false;
        }
        json += "], \"equipped\": {";
        first = true;
        for (int slot = static_cast<int>(ITEM_SLOT_FIRST_VALID); slot <= static_cast<int>(ITEM_SLOT_LAST_VALID); slot++) {
            ItemSlot itemSlot = static_cast<ItemSlot>(slot);
            InventoryEntry e = c.inventory.entry(itemSlot);
            if (!e)
                continue;
            json += fmt::format("{}{}: {}", first ? "" : ", ", jsonQuote(magic_enum::enum_name(itemSlot)),
                                jsonQuote(pItemTable->items[e->itemId].unidentifiedName));
            first = false;
        }
        json += "}, \"bag\": [";
        first = true;
        for (InventoryEntry entry : c.inventory.entries()) {
            if (entry.slot() != ITEM_SLOT_INVALID)
                continue;
            json += fmt::format("{}{}", first ? "" : ", ", jsonQuote(pItemTable->items[entry->itemId].name));
            first = false;
        }
        // One ItemType per `bag` entry, same order.
        json += "], \"bag_types\": [";
        first = true;
        for (InventoryEntry entry : c.inventory.entries()) {
            if (entry.slot() != ITEM_SLOT_INVALID)
                continue;
            json += fmt::format("{}{}", first ? "" : ", ", jsonQuote(magic_enum::enum_name(pItemTable->items[entry->itemId].type)));
            first = false;
        }
        json += "]}";
    }
    json += "], \"roster\": [";
    {
        bool first = true;
        for (size_t id = 1; id < rosterMm8.size(); id++) {
            const RosterRow &row = rosterMm8[id];
            if (row.name.empty())
                continue;
            bool inParty = false;
            for (int i = 0; i < pParty->activeCharacterCount(); i++)
                inParty |= pParty->pCharacters[i].rosterId == static_cast<int>(id);
            // The engine guard the `recruit` macro applies: where the companion stands, and whether that macro's own
            // reach rule accepts them from where the party is now.
            bool onBench = pParty->mm8Roster.isInInn(static_cast<int>(id));
            std::string location = "unknown";
            std::string reachWhy = "no NPC holds this roster's join topic";
            bool reachable = false;
            if (onBench) {
                location = "Dagger Wound inn bench";
                reachable = daggerWoundInnOpen() || daggerWoundInnOnThisMap();
                reachWhy = reachable ? "ok" : "the Dagger Wound inn is not on this map";
            } else {
                for (const auto &holder : joinTopicHolders(static_cast<int>(id))) {
                    HouseId home = pNPCStats->pNPCData[holder.first].house;
                    bool onMap = false;
                    for (const Actor &actor : pActors)
                        onMap |= actor.npcId == holder.first;
                    if (home != HOUSE_INVALID)
                        location = houseTable[home].name;
                    else if (onMap)
                        location = pMapTable->pInfos[engine->_currentLoadedMapId].name;
                    std::string why;
                    reachable = npcInReach(holder.first, &why);
                    reachWhy = reachable ? "ok" : why;
                    if (reachable)
                        break;
                }
            }
            json += fmt::format("{}{{\"roster_id\": {}, \"name\": {}, \"class\": {}, \"level\": {}, \"in_party\": {}, \"in_inn\": {}, "
                                "\"location\": {}, \"reachable\": {}, \"reach_why\": {}}}",
                                first ? "" : ", ", id, jsonQuote(row.name), jsonQuote(row.className), row.level,
                                inParty ? "true" : "false", onBench ? "true" : "false", jsonQuote(location),
                                reachable ? "true" : "false", jsonQuote(reachWhy));
            first = false;
        }
    }
    // Prices use the active member's merchant skill, or the first member when no one is active (between turns).
    const Character *priceReferee = pParty->hasActiveCharacter() ? &pParty->activeCharacter() : &pParty->pCharacters[0];
    json += "], \"guild_books\": [";
    {
        bool first = true;
        for (HouseId house : pParty->spellBooksInGuilds.indices()) {
            for (const Item &book : pParty->spellBooksInGuilds[house]) {
                SpellId spell = book.itemId == ITEM_NULL ? SPELL_NONE : spellForSpellbook(book.itemId);
                if (spell == SPELL_NONE)
                    continue;
                int price = PriceCalculator::itemBuyingPriceForPlayer(priceReferee, book.GetValue(),
                                                                      houseTable[house].fPriceMultiplier);
                // a guild's prices show only while the party stands in that guild's dialogue.
                const bool inThisGuild = window_SpeakInHouse && window_SpeakInHouse->houseId() == house;
                const std::string priceText = !g_publicView || inThisGuild ? std::to_string(price) : "null";
                json += fmt::format("{}{{\"house\": {}, \"spell\": {}, \"school\": {}, \"requires\": {}, \"price\": {}}}",
                                    first ? "" : ", ", jsonQuote(houseTable[house].name), jsonQuote(magic_enum::enum_name(spellEffect(spell))),
                                    jsonQuote(localization->skillName(skillForSpell(spell))),
                                    jsonQuote(magic_enum::enum_name(pSpellDatas[spell].skillMastery)), priceText);
                first = false;
            }
        }
    }
    json += "], \"shop_stock\": [";
    {
        bool first = true;
        for (HouseId house : pParty->standartItemsInShops.indices()) {
            // Stock is rolled when the party first opens a shop's buy dialogue, so an unseen shop has no items yet.
            bool seen = static_cast<bool>(pParty->PartyTimes.shopNextRefreshTime[house]);
            json += fmt::format("{}{{\"house\": {}, \"kind\": {}, \"seen\": {}, \"items\": [", first ? "" : ", ",
                                jsonQuote(houseTable[house].name), jsonQuote(magic_enum::enum_name(houseTable[house].uType)),
                                seen ? "true" : "false");
            bool firstItem = true;
            for (const Item &item : pParty->standartItemsInShops[house]) {
                if (item.itemId == ITEM_NULL)
                    continue;
                int price = PriceCalculator::itemBuyingPriceForPlayer(priceReferee, item.GetValue(),
                                                                      houseTable[house].fPriceMultiplier);
                // A shop's prices show only while the party stands in that shop's dialogue.
                const bool inThisShop = window_SpeakInHouse && window_SpeakInHouse->houseId() == house;
                const std::string priceText = !g_publicView || inThisShop ? std::to_string(price) : "null";
                json += fmt::format("{}{{\"name\": {}, \"price\": {}}}", firstItem ? "" : ", ", jsonQuote(item.GetDisplayName()), priceText);
                firstItem = false;
            }
            json += "]}";
            first = false;
        }
    }
    json += "], \"temples\": [";
    {
        bool first = true;
        for (HouseId house : houseTable.indices()) {
            if (houseTable[house].uType != HOUSE_TYPE_TEMPLE)
                continue;
            int price = PriceCalculator::templeHealingCostForPlayer(priceReferee, houseTable[house].fPriceMultiplier);
            json += fmt::format("{}{{\"house\": {}, \"price\": {}}}", first ? "" : ", ", jsonQuote(houseTable[house].name), price);
            first = false;
        }
    }
    json += "]},\n";

    // --- actors on the way to the model's current walk-toward/via destination (epic
    // C11) - null until the first `walk-toward`/`walk-via` this replay, same "present but
    // null beats absent" convention `contact`/`walk_toward` already use.
    json += fmt::format("  \"corridor\": {},\n",
                        g_corridorGoalValid
                            ? corridorJson(computeCorridor(g_corridorFromValid ? g_corridorFrom : pParty->pos, g_corridorGoal), g_corridorGoal)
                            : std::string("null"));

    // --- route: navmesh-planned waypoints toward the SAME destination `corridor` above already
    // projects onto (epic C12) - null until the first `walk-toward`/`walk-via`/
    // `walk-route` of the replay, same convention. Recomputed fresh every dump (one navmesh query)
    // rather than cached, so a round mid-route always sees a route from WHERE THE PARTY ACTUALLY
    // IS, not a stale plan from whenever the destination was first set.
    json += fmt::format("  \"route\": {},\n",
                        g_corridorGoalValid
                            ? routeJson(navEngineRoute(pParty->pos, g_corridorGoal), g_corridorGoal)
                            : std::string("null"));

    // --- what changed since the previous step boundary (epic C2) -------------
    // `observeEvents` catches anything not already caught by a movement tick (a dialogue click, a
    // teleport, a `set-qbit` step) before this exact dump, then this drains what it found. An
    // empty list here means genuinely nothing changed, not "we didn't check" - `events` is always
    // present, never absent.
    observeEvents();
    json += "  \"events\": [";
    for (size_t i = 0; i < g_pendingEvents.size(); i++) {
        if (i > 0)
            json += ", ";
        json += g_pendingEvents[i];
    }
    json += "],\n";
    g_pendingEvents.clear();

    // --- the last `walk-toward` step this replay ran (epic C3) --------------
    // null when no `walk-toward` has run yet this replay, never omitted - same "present but empty/
    // null beats absent" convention `events`/`contact` above already use.
    json += fmt::format("  \"walk_toward\": {},\n", walkTowardJson(g_lastWalkToward));

    // --- the last `walk-via` step this replay ran (epic C11) ----------------
    json += fmt::format("  \"walk_via\": {},\n", walkViaJson(g_lastWalkVia));

    // --- the last `walk-route` step this replay ran (epic C12) --------------
    json += fmt::format("  \"walk_route\": {},\n", walkRouteJson(g_lastWalkRoute));
    json += fmt::format("  \"go_to\": {},\n", goToJson(g_lastGoTo));

    // --- the last `attack` step this replay ran (epic C4) -------------------
    // null when no `attack` has run yet this replay, same "present but null beats absent"
    // convention `walk_toward` above already uses.
    json += fmt::format("  \"attack\": {},\n", attackJson(g_lastAttack));

    // --- what the party is stuck against, described not just named ------------------
    // Same signal `diagnoseStall`'s own stall report already reads - `g_lastNonEmptyCollision`,
    // the last real engine collision any tick actually reported (`collision_state.pid`
    // itself can read clear again by the next tick even mid-stall, e.g. a successful sidestep
    // burst just before a walk gives up, so gating on "was the very last tick blocked" produced a
    // null contact at the exact moment a GAP was reported - measured live on quest-idol.yaml).
    json += fmt::format("  \"contact\": {}\n",
                        g_lastNonEmptyCollision
                            ? compactContactJson(buildContactGeometry(g_lastNonEmptyCollision),
                                                 nearestFreeDirection(pParty->pos))
                            : std::string("null"));

    json += "}\n";
    std::ofstream out(path);
    out << (g_publicView ? publicSituationJson(json) : json);
}

void dumpCheckpoint(EngineController &game, const std::filesystem::path &dir, std::string_view checkpointId,
                     const std::vector<std::pair<std::string, std::string>> &facts) {
    // a verb that just crossed a map boundary (a door, a teleporter pad) can
    // leave `pGameLoadingUI_ProgressBar` (GUIProgressBar's "TYPE_Box" dungeon-transition overlay -
    // the small hourglass+red-bar panel EvtInterpreter.cpp's door handler starts) still mid-
    // animation when control returns here - the verb only waits for ITS OWN stop condition (e.g.
    // "arrived"), not for this cosmetic overlay to finish. Caught live (placeholder-
    // frame gate): quest-idol-temple-direct-approach/step1.png captured with the bar ~90% full,
    // 448px of solid red - a real, intentional UI element, not a broken/missing texture, but not
    // representative of steady-state "world" either, and the placeholder-frame gate's own red-
    // pixel heuristic can't tell the two apart. Bounded wait, same idiom as
    // EngineController::skipLoadingScreen() (which polls the same flag) and this file's own
    // "settle" waits elsewhere - never actually observed to iterate more than a couple of ticks.
    //
    // `IsActive()` going false is necessary but not sufficient - `Release()` (called at
    // the END of `DoPrepareWorld`, Engine.cpp) clears the flag but does not itself draw a fresh
    // frame, and the LAST frame actually presented before it can still be `GUIProgressBar::Draw()`'s
    // own box art. Reproduced live (deep in a full sequential `MM8.*` --offscreen run only, never
    // standalone - a timing-sensitive race, not this ticket's edge-crossing logic itself):
    // `mm8-foot-travel-edge-murmurwoods/step4.png` measured 528px (a 33x16 solid-red block at
    // EXACTLY `GUIProgressBar::Draw()`'s own `FillRect(174,164,...,16)` coordinates - confirmed by
    // pixel-census, not assumed) with `IsActive()` already false by the time this loop below
    // exited.
    //
    // fix-forward (corpus regression): the first fix here was an extra
    // unconditional `game.tick()` whenever the bar was observed active on entry, on the assumption
    // ("never near a load") that no other corpus checkpoint would ever trip that condition. False:
    // most cards checkpoint right after a map transition too, so the extra tick advanced real
    // world/quest time on many of them, and broke `anointed-potion` 3/3 (`click-world` landing on
    // the wrong spot - traced to an accumulated few-tick timing drift; reverting just this tick
    // made it 3/3 FINISHED again, confirming the cause). Fixed instead with a re-draw that costs
    // ZERO world time: the SAME `drawWorld`/`drawHUD`/`flushAndScale` sequence `attributeSurfaces`
    // below already uses to get an on-demand fresh frame. `GUIProgressBar::Draw()` is only ever
    // invoked from `Progress()` (a separate call site this sequence never touches), so this re-draw
    // always shows the real current screen, never the stale overlay frame - with no `game.tick()`,
    // and so no quest/world timing change, involved.
    bool wasLoadingOverlayActive = pGameLoadingUI_ProgressBar->IsActive();
    for (int attempt = 0; attempt < 50 && pGameLoadingUI_ProgressBar->IsActive(); attempt++)
        game.tick(2);

    Blob shot;
    SurfaceAttribution attribution;
    // MakeFullScreenshot -> glReadPixels must run on the game thread (GL context lives there);
    // calling it from the test-body thread SIGSEGVs (project notes §2).
    // The stored `<id>.png` stays exactly what it has always been - the frame the game loop itself
    // drew, read back before any of the attribution re-draws below touch the framebuffer.
    game.runGameRoutine([&] {
        if (wasLoadingOverlayActive) {
            engine->setWorldDrawForced(true);
            engine->drawWorld();
            engine->drawHUD();
            render->flushAndScale();
            engine->setWorldDrawForced(false);
        }
        RgbaImage frame = render->MakeFullScreenshot();
        shot = png::encode(frame);
        attribution = attributeSurfaces(frame);
    });

    std::filesystem::path pngPath = dir / fmt::format("{}.png", checkpointId);
    std::ofstream pngFile(pngPath, std::ios::binary);
    pngFile.write(reinterpret_cast<const char *>(shot.data()), static_cast<std::streamsize>(shot.size()));
    pngFile.close();

    std::filesystem::path factsPath = dir / fmt::format("{}.facts.json", checkpointId);
    writeFactsJson(factsPath, facts);

    std::filesystem::path surfacesPath = dir / fmt::format("{}.surfaces.json", checkpointId);
    writeSurfacesJson(surfacesPath, attribution);

    MM_INFO("[ScenarioReplay] checkpoint '{}': screenshot={} facts={}", checkpointId, pngPath.string(), factsPath.string());
    MM_INFO("[ScenarioReplay]   surfaces terrain={}px sprite={}px noise={}px of {}px -> {}",
                 attribution.terrainPx, attribution.spritePx, attribution.noisePx, attribution.totalPx, surfacesPath.string());
    for (const auto &[key, value] : facts)
        MM_INFO("[ScenarioReplay]   fact {} = {}", key, value);

    // Env-gated (default off) - see `envDumpInvariants` above. A SEPARATE sibling file so
    // the existing `<id>.facts.json` never gains keys the scenario itself didn't declare (that
    // would break `verify_scenarios.py`'s canon diff and red the regression gate).
    if (envDumpSituation()) {
        std::filesystem::path situationPath = dir / fmt::format("{}.situation.json", checkpointId);
        writeSituationJson(game, situationPath);
        MM_INFO("[ScenarioReplay]   situation={}", situationPath.string());

        // (P3): one entrances.json per MAP (not per checkpoint - `entranceTableForCurrentMap`
        // caches by `MapId`, so re-dumping this at every checkpoint just re-serializes the same cached
        // table for as long as the party stays on one map, `computeMs` reads 0 on every cache hit).
        double entranceComputeMs = 0;
        const std::vector<EntranceInfo> &entranceTable = entranceTableForCurrentMap(&entranceComputeMs);
        std::filesystem::path entrancesPath = dir / "entrances.json";
        writeEntrancesJson(entrancesPath, entranceTable, entranceComputeMs);
        MM_INFO("[ScenarioReplay]   entrances {} rows, compute_ms={:.2f} -> {}",
                     entranceTable.size(), entranceComputeMs, entrancesPath.string());
    }

    if (envDumpInvariants()) {
        std::filesystem::path invariantsPath = dir / fmt::format("{}.invariants.json", checkpointId);
        writeInvariantsJson(invariantsPath, captureInvariantState());
        MM_INFO("[ScenarioReplay]   invariants={}", invariantsPath.string());
    }
}

// A gap is DATA for the verifier, not a crash and not a test failure (this ticket's acceptance
// criteria) - so it gets its own structured marker file + log line, in the same
// `<scenario-id>/<checkpoint-id>` location a real checkpoint dump would use.
void emitGap(EngineController &game, const std::filesystem::path &dir, std::string_view scenarioId, std::string_view checkpointId, std::string_view reason, bool dumpSituation) {
    std::filesystem::path gapPath = dir / fmt::format("{}.gap.json", checkpointId);
    std::ofstream gapFile(gapPath, std::ios::binary);
    gapFile << "{\n"
            << "  \"scenario\": " << jsonQuote(scenarioId) << ",\n"
            << "  \"checkpoint\": " << jsonQuote(checkpointId) << ",\n"
            << "  \"reason\": " << jsonQuote(reason) << "\n"
            << "}\n";
    gapFile.close();

    MM_WARNING("[ScenarioReplay] GAP scenario='{}' checkpoint='{}' reason='{}'", scenarioId, checkpointId, reason);

    // a GAP is exactly the moment a planner needs the brief's own `contact` key (the
    // scenario just stopped making progress) - dump it here too, same env gate as `dumpCheckpoint`'s
    // own `.situation.json`, alongside this same checkpointId's `.gap.json`.
    if (dumpSituation && envDumpSituation())
        writeSituationJson(game, dir / fmt::format("{}.situation.json", checkpointId));
}

// (epic C2): resume-side counterpart to `writeSnapshot`'s event-baseline lines
// above - restores map/screen/hp/qbits from the sidecar so a resumed run's events are reported
// relative to the snapshot's own step, not to this fresh process's start (AC2). Deliberately a
// separate function from `readSnapshotCtx` rather than folding into `ReplayContext`: the event
// baseline is `writeSituationJson`'s own private state, not a fact-computation input the way
// `ReplayContext`'s baselines are. `inRangeHostiles` is NOT restored here - see
// `EventBaseline::inRangeHostiles`'s own comment; the caller reseeds it fresh from live state.
void readEventBaselineCtx(const std::filesystem::path &ctxPath, EventBaseline *baseline) {
    std::ifstream ctxFile(ctxPath);
    std::string line;
    while (std::getline(ctxFile, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        std::string key = line.substr(0, eq);
        std::string value = line.substr(eq + 1);
        if (key == "eventMap") {
            baseline->mapName = value;
        } else if (key == "eventScreen") {
            baseline->screenName = value;
        } else if (key == "eventHp") {
            baseline->memberHp.clear();
            std::stringstream ss{value};
            std::string tok;
            while (std::getline(ss, tok, ','))
                if (!tok.empty())
                    baseline->memberHp.push_back(scenarioInt(tok));
        } else if (key == "eventQBits") {
            baseline->setQBits.clear();
            std::stringstream ss{value};
            std::string tok;
            while (std::getline(ss, tok, ','))
                if (!tok.empty())
                    baseline->setQBits.insert(scenarioInt(tok));
        }
    }
}

void writeEntrancesJson(const std::filesystem::path &path, const std::vector<EntranceInfo> &table, double computeMs) {
    std::string json = "{\n";
    json += fmt::format("  \"map\": {},\n", jsonQuote(pOutdoor ? pMapTable->pInfos[engine->_currentLoadedMapId].name : std::string()));
    json += fmt::format("  \"compute_ms\": {:.3f},\n", computeMs);
    json += "  \"entrances\": [\n";
    for (size_t i = 0; i < table.size(); i++) {
        const EntranceInfo &e = table[i];
        json += fmt::format("    {{\"model_id\": {}, \"face_id\": {}, \"house_name\": {}, \"event_id\": {}, "
                             "\"centroid\": [{:.1f}, {:.1f}, {:.1f}], \"normal\": [{:.3f}, {:.3f}, {:.3f}], "
                             "\"z\": {:.1f}, ",
                             e.modelId, e.faceId, jsonQuote(e.houseName), e.eventId,
                             e.centroid.x, e.centroid.y, e.centroid.z, e.normal.x, e.normal.y, e.normal.z, e.z);
        json += fmt::format("\"stair_run_found\": {}, \"stair_run\": [",
                             e.stairRunFound ? "true" : "false");
        for (size_t j = 0; j < e.stairRun.size(); j++) {
            if (j > 0)
                json += ", ";
            json += fmt::format("[{:.1f}, {:.1f}, {:.1f}]", e.stairRun[j].x, e.stairRun[j].y, e.stairRun[j].z);
        }
        json += fmt::format("], \"foot_point\": [{:.1f}, {:.1f}, {:.1f}], \"foot_point_body_fits\": {}, "
                             "\"reachable_on_foot\": {}, \"distance_to_reachable_set\": {:.1f}, "
                             "\"swim_units\": {:.0f}}}",
                             e.footPoint.x, e.footPoint.y, e.footPoint.z,
                             e.footPointBodyFits ? "true" : "false",
                             e.reachableOnFoot ? "true" : "false", e.distanceToReachableSet, e.swimUnits);
        json += i + 1 < table.size() ? ",\n" : "\n";
    }
    json += "  ]\n}\n";
    std::ofstream out(path);
    out << json;
}

// Which of the events observed since `firstNew` should actually STOP a walk, and its type.
//
// Every event used to stop it, and `actor-hostile-in-range` fires whenever anything hostile
// crosses a 500-unit bubble (`g_situationHostileRangeR`) - so in a populated outdoor area with
// wandering monsters a walk stops on its own event two ticks in, over and over, and the party
// covers 1-50 units per call. Measured live on the Idol quest: fifty consecutive rounds of
// `moved: 1, stopped_because: event` inside a pirate camp, and a run that reached the same
// teleporter pad in ten rounds one time and never in seventy the next - the variance came from
// here, not from the model.
//
// A hostile that is FAR OFF the party's line is a fact for the card (`nearby`/`events` carry it
// either way, unfiltered), not a reason to stop walking. A hostile close enough to actually
// interfere still stops the walk, exactly as before, because that IS the agent's decision to
// make. Every other event type (a screen change, a map change, a quest bit) still stops it.
// `dist` here is accurate, not a stale snapshot from a wider, earlier crossing -
// `observeEvents` now edge-triggers this event off `kHostileInterferenceDist` itself (its own
// `interferingHostiles` tier), separately from the wider `g_situationHostileRangeR` "known about"
// bubble - see both comments there. Before that split, a hostile first seen at ~500 units (this
// event's own OTHER trigger) never re-reported a closer distance as the party kept closing in, so
// this check could never pass and the walk fell through to a real physical `blocked` collision
// instead of stopping at a safe distance (measured: MM8.WalkTowardStepUntilEvent).
std::optional<std::string> firstInterferingEvent(size_t firstNew, int *hostileIndex) {
    for (size_t i = firstNew; i < g_pendingEvents.size(); i++) {
        Json ev = Json::parse(g_pendingEvents[i]);
        std::string type = ev.at("type").get<std::string>();
        // a hit is a fact for the card (it stays in `g_pendingEvents`), not a reason to stop
        // walking while the party is above its hp floor - a retail player keeps walking while hit.
        // The `no_damage` lane never emits this event, which hid the stop from the default lane.
        if (type == "damage-taken" && !g_goToStopsOnHit && partyMaxHp() > 0 && !partyBelowHpFloor())
            continue;
        // lava burns once a second whether the party walks or stands, so the player's go-to walks on through a burn.
        if (type == "damage-taken" && playerGoToHandsBackAtContact() && g_lastDamageCause == "burning" && !partyBelowHpFloor())
            continue;
        if (type != "actor-hostile-in-range")
            return type;
        const int index = ev.at("index").get<int>();
        if (index < 0 || index >= std::ssize(pActors)) {
            MM_WARNING("[ScenarioReplay] walk: event {} names actor #{} but the map holds {} actors - the event is stale, skipped.",
                       g_pendingEvents[i], index, pActors.size());
            continue;
        }
        if (reflexCanStrikeActor(index))
            continue;
        if (ev.contains("dist") && ev.at("dist").get<float>() <= kHostileInterferenceDist) {
            *hostileIndex = index;
            return type;
        }
    }
    return std::nullopt;
}

std::string intArrayJson(const std::vector<int> &values) {
    std::string result = "[";
    for (size_t i = 0; i < values.size(); i++) {
        result += std::to_string(values[i]);
        if (i + 1 < values.size())
            result += ", ";
    }
    result += "]";
    return result;
}

std::string skillsTaughtJsonArray() {
    std::vector<DialogueId> options = window_SpeakInHouse->listDialogueOptions();
    std::string result = "[";
    for (size_t i = 0; i < options.size(); i++) {
        Skill skill = GetLearningDialogueSkill(options[i]);
        result += jsonQuote(localization->skillName(skill));
        if (i + 1 < options.size())
            result += ", ";
    }
    result += "]";
    return result;
}

std::string factValueJson(std::string_view key, const ReplayContext &ctx) {
    if (key == "screen") {
        // turn-based combat is an overlay drawn on top of the normal SCREEN_GAME HUD/
        // viewport (TurnBasedOverlay::draw(), Engine::DrawGUI()), not a distinct screen state -
        // give it its own fact/region-gate identity anyway so a combat checkpoint doesn't fall
        // back to the whole-frame default just because "world"'s calibrated regions don't expect
        // this content (see project data).
        if (current_screen_type == SCREEN_GAME)
            return jsonQuote(pParty->bTurnBasedModeOn ? "combat" : "world");
        if (current_screen_type == SCREEN_HOUSE)
            return jsonQuote("house-interior");
        if (current_screen_type == SCREEN_CHARACTERS)
            return jsonQuote("character-record");
        // (dialogue rung): an NPC-proximity dialogue (S'ton's keyword topics) is its own
        // screen state, distinct from house-interior's shop dialogue - same "give it its own
        // fact identity" reasoning as combat's overlay-on-SCREEN_GAME case above.
        if (current_screen_type == SCREEN_NPC_DIALOGUE)
            return jsonQuote("npc-dialogue");
        // (magic rung 2 - spellbook page state facts): its own screen state, same
        // reasoning as combat/npc-dialogue above.
        if (current_screen_type == SCREEN_SPELL_BOOK)
            return jsonQuote("spellbook");
        // (party stats): its own screen state, same reasoning as combat/npc-dialogue/
        // spellbook above.
        if (current_screen_type == SCREEN_QUICK_REFERENCE)
            return jsonQuote("quick-reference");
        // (in-game ESC menu + its non-destructive sub-screens): each is its own distinct
        // `current_screen_type` (GameMenu.cpp's UIMSG_Game_Open*Dialog handlers), same "give it
        // its own fact identity" reasoning as combat/npc-dialogue/spellbook/quick-reference above.
        if (current_screen_type == SCREEN_MENU)
            return jsonQuote("game-menu");
        if (current_screen_type == SCREEN_OPTIONS)
            return jsonQuote("game-options");
        if (current_screen_type == SCREEN_SAVEGAME)
            return jsonQuote("game-save");
        if (current_screen_type == SCREEN_LOADGAME)
            return jsonQuote("game-load");
        // (`ui-msg` do-verb): the book screens (Quest/Autonotes/Map/Calendar/Journal)
        // all share `SCREEN_BOOKS` (`GUIWindow_Book`'s own base constructor, UIBooks.cpp) -
        // distinguished by `pGUIWindow_CurrentMenu->eWindowType`, same "give it its own fact
        // identity" reasoning as combat/npc-dialogue/spellbook above.
        if (current_screen_type == SCREEN_BOOKS && pGUIWindow_CurrentMenu) {
            switch (pGUIWindow_CurrentMenu->eWindowType) {
                case WindowType::WINDOW_QUEST_BOOK:
                    return jsonQuote("quest-book");
                case WindowType::WINDOW_AUTONOTES_BOOK:
                    return jsonQuote("autonotes");
                case WindowType::WINDOW_MAPS_BOOK:
                    return jsonQuote("map-book");
                case WindowType::WINDOW_CALENDAR_BOOK:
                    return jsonQuote("calendar-book");
                case WindowType::WINDOW_JOURNAL_BOOK:
                    return jsonQuote("history-book");
                // reached via spell cast (UIMSG_OnCastLloydsBeacon/UIMSG_OnCastTownPortal),
                // not the map's own tab column, but shares GUIWindow_Book's base SCREEN_BOOKS -
                // same "give it its own fact identity" reasoning as the other book screens above.
                case WindowType::WINDOW_LLOYDS_BEACON:
                    return jsonQuote("lloyds-beacon");
                case WindowType::WINDOW_TOWN_PORTAL:
                    return jsonQuote("town-portal");
                default:
                    break;
            }
        }
        return jsonQuote("unknown");
    }
    // (character-record tab-button fix): which of the 5 tabs is currently active -
    // `current_character_screen_window` is the exact global `UICharacter.cpp`'s own tab-click
    // handlers (`UIMSG_ClickStatsBtn`/etc) and its active-highlight draw switch both read, so this
    // asserts the real post-click state rather than inferring it from a screenshot.
    if (key == "character_screen_tab") {
        if (current_screen_type != SCREEN_CHARACTERS) {
            MM_WARNING("[ScenarioReplay] fact 'character_screen_tab' requested outside the character-record screen - emitting null.");
            return "null";
        }
        switch (current_character_screen_window) {
            case WINDOW_CHARACTER_STATS:
                return jsonQuote("stats");
            case WINDOW_CHARACTER_SKILLS:
                return jsonQuote("skills");
            case WINDOW_CHARACTER_INVENTORY:
                return jsonQuote("inventory");
            case WINDOW_CHARACTER_AWARDS:
                return jsonQuote("awards");
            default:
                return jsonQuote("unknown");
        }
    }
    // (character-record magnifier/slots toggle): whether the magnifier's "slots" overlay
    // is currently showing - `ringscreenactive()` (UICharacter.cpp) reads the exact same
    // `bRingsShownInCharScreen` global the toggle handler (`ToggleRingsOverlay`,
    // `UIMSG_ChangeDetaliz`) and the draw dispatch both use, same "assert the real post-click
    // state, not a screenshot inference" reasoning as `character_screen_tab` above.
    if (key == "character_screen_slots_shown") {
        if (current_screen_type != SCREEN_CHARACTERS) {
            MM_WARNING("[ScenarioReplay] fact 'character_screen_slots_shown' requested outside the character-record screen - emitting null.");
            return "null";
        }
        return ringscreenactive() ? "true" : "false";
    }
    if (key == "location")
        return jsonQuote(pMapTable->pInfos[engine->_currentLoadedMapId].name);
    if (key == "building_in_view")
        return ctx.buildingInView.empty() ? "null" : jsonQuote(ctx.buildingInView);
    if (key == "gold")
        return std::to_string(pParty->GetGold());
    // (economy rung 3): `pParty->GetBankGold()` - the same read `GUIWindow_Bank::
    // mainDialogue()`'s own balance line uses (Bank.cpp).
    if (key == "bank_gold")
        return std::to_string(pParty->GetBankGold());
    if (key == "food")
        return std::to_string(pParty->GetFood());
    if (key == "party_size")
        return std::to_string(pParty->activeCharacterCount());
    // (save-load rung): world-state identity facts asserted verbatim across a
    // snapshot/resume round-trip (same convention `failTraceFacts`'s own `party_position` already
    // uses for the string format) - unlike the combat/train rungs' derived-delta booleans, these
    // ARE meant to compare as raw equal values, since the round-trip claim under test is "nothing
    // moved/vanished", not "something changed in the expected direction".
    if (key == "position")
        return jsonQuote(fmt::format("[{}, {}, {}]", pParty->pos.x, pParty->pos.y, pParty->pos.z));
    if (key == "actor_count")
        return std::to_string(pActors.size());
    // (dungeon entry/exit transitions rung): `_viewYaw`'s own raw 1/2048ths-of-a-circle
    // units (Utility/Math/TrigLut.h) - same domain `use-door`'s own door-data lookup reads, so a
    // checkpoint can assert facing without any degrees round-trip ambiguity.
    if (key == "facing")
        return std::to_string(pParty->_viewYaw);
    if (key == "npc") {
        // Generalized over both dialogue kinds: a house's shop proprietor
        // (`window_SpeakInHouse`) and a free-roaming NPC's own proximity dialogue
        // (`pDialogueWindow`/`speakingNpcId`, UIDialogue.cpp) are two different mechanisms with no
        // shared "current speaker" concept - check house first (the original "npc" fact's only
        // case, `truemettle-learn-skills`), then NPC dialogue, before giving up.
        if (window_SpeakInHouse)
            return jsonQuote(NameAndTitle(houseTable[window_SpeakInHouse->houseId()].pProprieterName,
                                          houseTable[window_SpeakInHouse->houseId()].pProprieterTitle));
        if (current_screen_type == SCREEN_NPC_DIALOGUE)
            return jsonQuote(getNPCData(speakingNpcId)->name);
        MM_WARNING("[ScenarioReplay] fact 'npc' requested with no active house or NPC dialogue window - emitting null.");
        return "null";
    }
    if (key == "dialog_topic") {
        // the keyword-topic text currently displayed in an open NPC-proximity dialogue
        // (right-side panel) - `npcDialogueOptionString` is the exact function `Update()` calls to
        // label each topic button (NPCTopics.cpp), so this reads the same text a player sees.
        if (current_screen_type != SCREEN_NPC_DIALOGUE || !pDialogueWindow) {
            MM_WARNING("[ScenarioReplay] fact 'dialog_topic' requested with no active NPC dialogue window - emitting null.");
            return "null";
        }
        auto *dialogueWindow = dynamic_cast<GUIWindow_Dialogue *>(pDialogueWindow.get());
        if (!dialogueWindow) {
            MM_WARNING("[ScenarioReplay] fact 'dialog_topic': active window is not a GUIWindow_Dialogue - emitting null.");
            return "null";
        }
        return jsonQuote(npcDialogueOptionString(dialogueWindow->displayedDialogueType(), getNPCData(speakingNpcId)));
    }
    // (magic rung 1 - real guild screen): `pDialogueWindow->pNumPresenceButton`, the count
    // `initializeProprietorDialogue()`'s button-creation loop populates on open. In MM6 and MM7 the
    // membership refusal in `GUIWindow_MagicGuild::mainDialogue()` (MagicGuild.cpp) zeroes it every
    // frame for a non-member. Reads the shared dialogue-window pointer directly rather than
    // `listDialogueOptions()` (which returns the house's static candidate list regardless of
    // membership) so this fact reflects what the screen actually offers right now.
    if (key == "dialogue_option_count") {
        if (!pDialogueWindow) {
            MM_WARNING("[ScenarioReplay] fact 'dialogue_option_count' requested with no active dialogue window - emitting null.");
            return "null";
        }
        return std::to_string(pDialogueWindow->pNumPresenceButton);
    }
    if (key == "house" || key == "dialog" || key == "skills_taught" || key == "skill_cost_gold" || key == "train_cost_gold") {
        // These are only meaningful while a house-interior dialogue is actually open; an honest
        // "unknown" beats a null-pointer crash if a checkpoint declares one of these keys outside
        // that state (e.g. a future scenario reusing this fact set on a different screen).
        if (!window_SpeakInHouse) {
            MM_WARNING("[ScenarioReplay] fact '{}' requested with no active house window - emitting null.", key);
            return "null";
        }
        if (key == "house")
            return jsonQuote(houseTable[window_SpeakInHouse->houseId()].name);
        if (key == "dialog")
            return jsonQuote(dialogueName(window_SpeakInHouse->currentDialogue()));
        if (key == "skills_taught")
            return skillsTaughtJsonArray();
        if (key == "skill_cost_gold")
            return std::to_string(PriceCalculator::skillLearningCostForPlayer(&pParty->activeCharacter(), houseTable[window_SpeakInHouse->houseId()]));
        // (economy rung 2): the exact fee `PriceCalculator::trainingCostForPlayer` computes
        // for the active character's NEXT level, the same call `GUIWindow_Training::trainDialogue()`
        // itself uses (Training.cpp). Note this only mirrors `trainDialogue()`'s XP gate
        // (`experience >= expForNextLevel`, returns 0 below it) - unlike the real dialogue,
        // `trainingCostForPlayer` itself never checks `trainingHallMaxLevels`, so it stays nonzero
        // even above the trainer's level cap; a level-cap refusal must be asserted via `level`/`gold`
        // staying unchanged instead.
        return std::to_string(PriceCalculator::trainingCostForPlayer(&pParty->activeCharacter(), houseTable[window_SpeakInHouse->houseId()]));
    }
    if (key == "shop_buy_price") {
        // (economy rung 1): the exact price a following `buy-item index: 0` step is
        // about to pay, computed via the same `PriceCalculator::itemBuyingPriceForPlayer` call
        // the real buy handler uses (`GUIWindow_Shop::houseScreenClick`, Shops.cpp) - lets a
        // checkpoint assert "gold will drop by exactly this" before the transaction runs.
        if (!window_SpeakInHouse) {
            MM_WARNING("[ScenarioReplay] fact 'shop_buy_price' requested with no active house window - emitting null.");
            return "null";
        }
        DialogueId dialogue = window_SpeakInHouse->currentDialogue();
        // (magic rung 1): a combined magic guild's own buy-spells dialogue reuses this
        // fact key rather than inventing a parallel one - same "the exact price the following
        // `buy-item index: 0` step is about to pay" contract, just against
        // `pParty->spellBooksInGuilds` instead of the shop item arrays.
        if (isMagicGuild(window_SpeakInHouse->houseId())) {
            if (dialogue != DIALOGUE_GUILD_BUY_BOOKS) {
                MM_WARNING("[ScenarioReplay] fact 'shop_buy_price' requested outside the guild's buy-spells dialogue - emitting null.");
                return "null";
            }
            const Item &item = pParty->spellBooksInGuilds[window_SpeakInHouse->houseId()][0];
            float priceMultiplier = houseTable[window_SpeakInHouse->houseId()].fPriceMultiplier;
            return std::to_string(PriceCalculator::itemBuyingPriceForPlayer(&pParty->activeCharacter(), item.GetValue(), priceMultiplier));
        }
        bool isSpecial = dialogue == DIALOGUE_SHOP_BUY_SPECIAL;
        if (dialogue != DIALOGUE_SHOP_BUY_STANDARD && !isSpecial) {
            MM_WARNING("[ScenarioReplay] fact 'shop_buy_price' requested outside a buy dialogue - emitting null.");
            return "null";
        }
        const Item &item = (isSpecial ? pParty->specialItemsInShops : pParty->standartItemsInShops)[window_SpeakInHouse->houseId()][0];
        float priceMultiplier = houseTable[window_SpeakInHouse->houseId()].fPriceMultiplier;
        return std::to_string(PriceCalculator::itemBuyingPriceForPlayer(&pParty->activeCharacter(), item.GetValue(), priceMultiplier));
    }
    if (key == "shop_sell_price") {
        // The item most recently bought (`ctx.lastBoughtItemId`, set by `execBuyItem`) is the one
        // a following `sell-item` step sells back - same `itemSellingPriceForPlayer` call
        // `Character::SalesProcess` uses for the real transaction.
        if (!window_SpeakInHouse || ctx.lastBoughtItemId == ITEM_NULL) {
            MM_WARNING("[ScenarioReplay] fact 'shop_sell_price' requested with no tracked bought item - emitting null.");
            return "null";
        }
        InventoryEntry entry = pParty->activeCharacter().inventory.find(ctx.lastBoughtItemId);
        if (!entry) {
            MM_WARNING("[ScenarioReplay] fact 'shop_sell_price': tracked item id {} not found in inventory - emitting null.", std::to_underlying(ctx.lastBoughtItemId));
            return "null";
        }
        float priceMultiplier = houseTable[window_SpeakInHouse->houseId()].fPriceMultiplier;
        return std::to_string(PriceCalculator::itemSellingPriceForPlayer(&pParty->activeCharacter(), *entry, priceMultiplier));
    }
    if (key == "class")
        return jsonQuote(localization->className(pParty->activeCharacter().classType));
    if (key == "level")
        return std::to_string(pParty->activeCharacter().GetActualLevel());
    if (key == "hp")
        return jsonQuote(fmt::format("{}/{}", pParty->activeCharacter().GetHealth(), pParty->activeCharacter().GetMaxHealth()));
    if (key == "sp")
        return jsonQuote(fmt::format("{}/{}", pParty->activeCharacter().GetMana(), pParty->activeCharacter().GetMaxMana()));
    if (key == "ac")
        return std::to_string(pParty->activeCharacter().GetActualAC());

    // (combat rung) - deterministic booleans/identifiers only, see scenario-format.md's
    // "Combat facts" section for why raw damage/HP numbers never belong here.
    if (key == "turn_based")
        return pParty->bTurnBasedModeOn ? "true" : "false";
    if (key == "enemy_type")
        // `monsterInfo` is a per-actor copy of the bestiary row (populated on spawn AND on normal
        // map/save load), so it works for both `encounter-enemy`'s synthetic spawn and a
        // `save:`-tracked organic actor - unlike `combatEnemy->monsterId`, which episode
        // 6 found is only populated by the spawn path and reads MONSTER_INVALID (an out-of-bounds
        // index into `pMonsterStats->infos`) for a real map-placed actor loaded from a save.
        return isLiveActor(ctx.combatEnemy) ? jsonQuote(ctx.combatEnemy->monsterInfo.name) : "null";
    if (key == "enemy_present")
        return (isLiveActor(ctx.combatEnemy) && ctx.combatEnemy->aiState != AIState::Dead) ? "true" : "false";
    if (key == "combat_over")
        return (!isLiveActor(ctx.combatEnemy) || ctx.combatEnemy->aiState == AIState::Dead) ? "true" : "false";
    if (key == "xp_delta_positive")
        return pParty->activeCharacter().experience > ctx.baselineExperience ? "true" : "false";
    if (key == "gold_delta_positive")
        return pParty->GetGold() > ctx.baselineGold ? "true" : "false";
    if (key == "party_hp_decreased")
        return pParty->activeCharacter().GetHealth() < ctx.baselineHp ? "true" : "false";

    // (level-up/train rung) - same derived-boolean convention as the combat facts above:
    // assert that training moved these stats, never the exact post-train numbers (level-up
    // formulas, e.g. skill-point award, aren't RNG but still aren't this rung's concern to pin).
    if (key == "level_increased")
        return pParty->activeCharacter().GetActualLevel() > ctx.baselineLevel ? "true" : "false";
    if (key == "hp_max_increased")
        return pParty->activeCharacter().GetMaxHealth() > ctx.baselineMaxHp ? "true" : "false";
    if (key == "sp_max_increased")
        return pParty->activeCharacter().GetMaxMana() > ctx.baselineMaxSp ? "true" : "false";
    if (key == "gold_delta_negative")
        return pParty->GetGold() < ctx.baselineGold ? "true" : "false";

    // (indoor interactables rung) - outcome of the most recent `open-chest`/`trigger-door`
    // step, same derived-boolean convention as the combat/train facts above.
    if (key == "chest_opened")
        return ctx.lastChestOpened ? "true" : "false";
    if (key == "chest_looted")
        return ctx.lastChestLooted ? "true" : "false";
    if (key == "door_triggered")
        return ctx.lastDoorTriggered ? "true" : "false";

    // (quest rung): reads `pParty->_questBits` directly by number. "quest_active_<n>"
    // and "quest_done_<n>" are aliases for the identical raw-bit read - a real MM8 quest bit isn't
    // always a monotonic "active then done" pair (this rung's own quest reuses one bit, set on
    // accept and cleared on turn-in, see the scenario's own header comment), so the scenario
    // checkpoint just picks whichever name fits the semantic at that point. Underscore, not the
    // ticket's suggested "quest_active:<n>" colon form: `ScenarioYaml.cpp`'s `parseFlatFlowMap`/
    // `flowMapKeys` split a flow-map entry on its FIRST colon, so a colon embedded in the key
    // itself would be misparsed as an extra value separator.
    if (key.starts_with("quest_active_") || key.starts_with("quest_done_")) {
        int bit = scenarioInt(key.substr(key.rfind('_') + 1));
        return pParty->_questBits[QuestBit(bit)] ? "true" : "false";
    }
    // (quest rung, item-fetch coverage): whether the active character's own inventory
    // holds at least one of the named item id - the same `inventory.find(itemId)` half of
    // `VAR_PlayerItemInHands`'s real check a turn-in dialogue's `HasItemInHand(...)` gate uses
    // (Character::CompareVariable, EvtInterpreter.cpp) - not the mouse-cursor "held" item, see
    // `execGiveItem`'s own comment for why those are different mechanisms.
    if (key.starts_with("inventory_has_item_")) {
        int itemId = scenarioInt(key.substr(key.rfind('_') + 1));
        return pParty->activeCharacter().inventory.find(static_cast<ItemId>(itemId)) ? "true" : "false";
    }
    // (doll equipment-anchor fix): whether the active character has an item equipped in
    // the ARMOUR slot - `execEquipItem`'s own counterpart, reading `entry(slot)` (equipment-array
    // truthiness) rather than `find(itemId)` since the equip-item verb picks the item id itself at
    // replay time and a checkpoint can't name it in advance.
    if (key == "armour_equipped")
        return pParty->activeCharacter().inventory.entry(ITEM_SLOT_ARMOUR) ? "true" : "false";
    // (magic rung 1): reads `Character::bHaveSpell` directly - the same array
    // `Character::useItem`'s isBook() branch sets on a successful `learn-spell` step.
    if (key.starts_with("has_spell_")) {
        int spellId = scenarioInt(key.substr(key.rfind('_') + 1));
        return pParty->activeCharacter().bHaveSpell[static_cast<SpellId>(spellId)] ? "true" : "false";
    }
    // (magic rung 2): the caster's current mana - the same `Character::GetMana()` read
    // `UIMSG_ShowStatus_ManaHP`'s own HUD tooltip uses - and the tracked spawned target's current
    // HP (`ctx.combatEnemy`, same tracking idiom `enemy_type`/`enemy_present` above already use).
    // Raw values, not derived-delta booleans like `xp_delta_positive`: `SpendMana(uRequiredMana)`
    // and `CalcSpellDamage`'s dice roll are both exactly reproducible once `seed_rng` pins the
    // RNG, so a checkpoint can assert the precise post-cast number the same way `gold`/`bank_gold`
    // already do. Reads `pCharacters[0]` directly, NOT `activeCharacter()`: a real
    // `Character::SetRecoveryTime` call (`spellTargetPicked`, on every targeted-actor cast) can
    // switch `pParty->activeCharacterIndex()` away from the caster to an unrecruited MM8
    // placeholder slot (`Party.h`'s own "1-3 exist only as unrecruited placeholders" - solo MM8
    // has no OTHER real character to switch to, ) once she starts recovering - a real
    // engine behavior, not a driver bug, but this driver's own MM8-is-solo convention (same as
    // `activeCharacterCount()==1` elsewhere) makes `pCharacters[0]` the caster unambiguously.
    if (key == "mana")
        return std::to_string(pParty->pCharacters[0].GetMana());
    if (key == "enemy_hp")
        return isLiveActor(ctx.combatEnemy) ? std::to_string(ctx.combatEnemy->hp) : "null";
    // (magic rung 3 - buff duration): reads `SpellBuff::Active()` directly on the named
    // party buff (`PartyBuff` numeric id, same "has_spell_<id>"-style raw-enum convention as
    // `has_spell_<id>` above - a buff spell's own id namespace is `PartyBuff`, not
    // `SpellId`). `Active()` covers both "still counting down" and "never cast" (both false only
    // after a real `IsBuffExpiredToTime` transition or before any `Apply`), so a checkpoint mid-
    // countdown and one past `GetExpireTime()` are distinguishable across a forced `advance-time`.
    if (key.starts_with("buff_active_")) {
        int buffId = scenarioInt(key.substr(key.rfind('_') + 1));
        return pParty->pPartyBuffs[static_cast<PartyBuff>(buffId)].Active() ? "true" : "false";
    }
    // (magic rung 3 - utility casting, item-state facts): whether the active character's
    // inventory holds an item with the given id that's currently broken (`Item::IsBroken()`, the
    // same `flags & ITEM_BROKEN` check `SPELL_WATER_ENCHANT_ITEM`'s own low-value-item guaranteed-
    // break branch sets, `CastSpellInfo.cpp`). Same underscore-suffix raw-id convention as
    // `has_spell_<id>`/`inventory_has_item_<id>` above. `null` (not `false`) if no such item is in
    // the inventory at all - a checkpoint/step-ordering bug, not "item exists and isn't broken".
    if (key.starts_with("item_broken_")) {
        int itemId = scenarioInt(key.substr(key.rfind('_') + 1));
        InventoryEntry entry = pParty->activeCharacter().inventory.find(static_cast<ItemId>(itemId));
        if (!entry) {
            MM_WARNING("[ScenarioReplay] fact '{}' requested with no such item in inventory - emitting null.", key);
            return "null";
        }
        return entry->IsBroken() ? "true" : "false";
    }
    // (magic rung 4 - heal/cure on a party member): the given party member's raw HP
    // (`Character::GetHealth()`, the same read `party_hp_decreased`'s derived-boolean above uses)
    // and their current condition, by 0-based character index - same underscore-suffix raw-index
    // convention as `quest_active_<n>`/`inventory_has_item_<id>` above. `condition_<n>` returns the
    // real localized name (`Localization::characterConditionName`, the same string the in-game
    // character screen/status-bar shows, `GetMajorConditionIdx`'s own worst-condition pick) rather
    // than a raw enum id, matching `spellbook_page`'s localized-string convention below - "Good" is
    // directly readable as the cured outcome without a numeric-id lookup table. `new-game-default-
    // char` is a solo one-character party - only index 0 is ever a real recruited
    // member, indices 1-3 are unrecruited placeholders (Party.h), stated honestly here rather than
    // fabricating a second member for this rung.
    if (key.starts_with("hp_")) {
        int charIndex = scenarioInt(key.substr(key.rfind('_') + 1));
        return std::to_string(pParty->pCharacters[charIndex].GetHealth());
    }
    if (key.starts_with("condition_")) {
        int charIndex = scenarioInt(key.substr(key.rfind('_') + 1));
        return jsonQuote(localization->characterConditionName(pParty->pCharacters[charIndex].GetMajorConditionIdx()));
    }
    // popcount of `pParty->_autonoteBits` (the "journal"/autonote log) - no quest this
    // rung drives happens to set one (Rohtnax's reward uses Add(Exp)/Add(ItemInHand)/Add(Awards),
    // not the separate Autonote script variable), so this always reads 0 for now; added because
    // the AC calls for it and a later quest-chain rung is expected to exercise it.
    if (key == "journal_count") {
        int count = 0;
        for (int i : pParty->_autonoteBits.indices())
            if (pParty->_autonoteBits.test(i))
                count++;
        return std::to_string(count);
    }

    // (magic rung 2 - spellbook page state facts): all four read the LIVE
    // `GUIWindow_Spellbook` window's own state (button registry / `spellbookSelectedSpell` /
    // `lastOpenedSpellbookPage`) rather than restating `Character::bHaveSpell`/`pActiveSkills` -
    // see `findWindow`/`buttonIndices`'s own comments above for why that's not a tautology.
    if (key == "spellbook_page_spells" || key == "spellbook_school_tabs" ||
        key == "spellbook_page" || key == "spellbook_selected_spell") {
        GUIWindow *spellbookWindow = findWindow(WINDOW_SPELL_BOOK);
        if (!spellbookWindow) {
            MM_WARNING("[ScenarioReplay] fact '{}' requested with no open spellbook window - emitting null.", key);
            return "null";
        }
        if (key == "spellbook_page_spells")
            return intArrayJson(buttonIndices(spellbookWindow, "SpellBook_Spell"));
        if (key == "spellbook_school_tabs")
            return intArrayJson(buttonIndices(spellbookWindow, "SpellBook_School"));
        if (key == "spellbook_page")
            return jsonQuote(localization->spellSchoolName(pParty->activeCharacter().lastOpenedSpellbookPage));
        // `spellbookSelectedSpell` (UISpellbook.h) is the window's own mouse-hover/quick-spell
        // highlight tracking, set by `loadSpellbook()`/`Update()` - independent of `bHaveSpell`.
        return spellbookSelectedSpell == SPELL_NONE ? "null" : std::to_string(std::to_underlying(spellbookSelectedSpell));
    }

    // An unrecognized fact key is a real gap in this runner's fact coverage (not the verb
    // dispatch's), logged so it's visible without failing the whole checkpoint over one key.
    MM_WARNING("[ScenarioReplay] no fact computation for key '{}' - emitting null.", key);
    return "null";
}

std::vector<std::pair<std::string, std::string>> computeFacts(const ScenarioCheckpoint &checkpoint, const ReplayContext &ctx) {
    std::vector<std::pair<std::string, std::string>> facts;
    for (const std::string &key : checkpoint.factKeys)
        facts.push_back({key, factValueJson(key, ctx)});
    return facts;
}

std::string hostilityName(MonsterHostility hostility) {
    switch (hostility) {
        case HOSTILITY_FRIENDLY: return "friendly";
        case HOSTILITY_CLOSE: return "close";
        case HOSTILITY_SHORT: return "short";
        case HOSTILITY_MEDIUM: return "medium";
        case HOSTILITY_LONG: return "long";
    }
    return "unknown";
}

// Everything a checkpoint's own `computeFacts` would assert for this scenario (unioned across all
// its checkpoints, so field names stay aligned with the parity gate per this ticket's out-of-scope
// note) plus raw state no checkpoint ever asserts but a GAP triage needs: party position, every
// active character's HP, and the tracked actor's id/name/distance/relation.
std::vector<std::pair<std::string, std::string>> failTraceFacts(const Scenario &scenario, const ReplayContext &ctx) {
    std::vector<std::pair<std::string, std::string>> facts;

    facts.push_back({"party_position", fmt::format("[{}, {}, {}]", pParty->pos.x, pParty->pos.y, pParty->pos.z)});
    facts.push_back({"turn_based", pParty->bTurnBasedModeOn ? "true" : "false"});

    std::string characters = "[";
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        if (i > 0)
            characters += ", ";
        // (D4j): same `active`/`item_count` addition as `writeSituationJson`'s own
        // `party.members` - a GAP triage over an item verb needs to see WHO the engine's own
        // round-robin left selected, not just each member's HP/SP.
        bool isActive = pParty->hasActiveCharacter() && pParty->activeCharacterIndex() == i;
        int itemCount = static_cast<int>(std::ranges::distance(c.inventory.entries()));
        characters += fmt::format("{{\"name\": {}, \"active\": {}, \"item_count\": {}, \"hp\": \"{}/{}\", \"sp\": \"{}/{}\"}}",
                                   jsonQuote(c.name), isActive ? "true" : "false", itemCount,
                                   c.GetHealth(), c.GetMaxHealth(), c.GetMana(), c.GetMaxMana());
    }
    characters += "]";
    facts.push_back({"party_characters", characters});

    // `isLiveActor` guards against a stale `ctx.combatEnemy` left over from before a map
    // transition (see its own comment, above `factValueJson`) - this fact is built UNCONDITIONALLY
    // on every fail-trace write, so a bare `if (ctx.combatEnemy)` truthiness check crashed the
    // harness's own error path instead of reporting the gap.
    if (isLiveActor(ctx.combatEnemy)) {
        float distance = (ctx.combatEnemy->pos - pParty->pos).length();
        facts.push_back({"tracked_actor", fmt::format(
            "{{\"id\": {}, \"name\": {}, \"distance\": {}, \"relation\": {}}}",
            ctx.combatEnemy->id, jsonQuote(ctx.combatEnemy->monsterInfo.name), distance,
            jsonQuote(hostilityName(ctx.combatEnemy->GetActorsRelation(nullptr))))});
    } else {
        facts.push_back({"tracked_actor", "null"});
    }

    // Several checkpoint fact keys (hp/sp/ac/level/class/party_hp_decreased/...) reuse
    // `factValueJson`, which asserts inside `pParty->activeCharacter()` - always safe for a real
    // checkpoint (a scenario only declares those keys on a screen where a character IS active),
    // but a step failure can itself land mid turn-based-round with no active character (
    // `execPressKey` normally waits this out AFTER a connecting attack, which is exactly what
    // didn't happen here) - skip the reuse rather than crash capturing the trace for the crash.
    if (pParty->hasActiveCharacter()) {
        std::vector<std::string> seenKeys;
        for (const ScenarioCheckpoint &checkpoint : scenario.checkpoints) {
            for (const std::string &key : checkpoint.factKeys) {
                if (std::find(seenKeys.begin(), seenKeys.end(), key) != seenKeys.end())
                    continue;
                seenKeys.push_back(key);
                facts.push_back({key, factValueJson(key, ctx)});
            }
        }
    } else {
        facts.push_back({"checkpoint_facts_unavailable_reason",
                          jsonQuote("no active character at the failing step (mid turn-based round) - checkpoint fact reuse skipped to avoid a crash.")});
    }

    return facts;
}

// Screenshot capture needs a real framebuffer (project notes §2) - under
// `--headless` `render` is a `NullRenderer` returning a blank placeholder image, which would be
// actively misleading in a fail-trace bundle (looks like "captured a black screen" instead of
// "nothing was captured"), so detect it and record an honest `unavailable` reason instead per this
// ticket's own acceptance criteria.
bool writeFailTraceScreenshot(EngineController &game, const std::filesystem::path &dir, std::string *unavailableReason) {
    if (dynamic_cast<NullRenderer *>(render) != nullptr) {
        *unavailableReason = "headless run (NullRenderer attached) - no real framebuffer to capture.";
        return false;
    }

    Blob shot;
    game.runGameRoutine([&] {
        shot = png::encode(render->MakeFullScreenshot());
    });

    std::filesystem::path pngPath = dir / "screenshot.png";
    std::ofstream pngFile(pngPath, std::ios::binary);
    pngFile.write(reinterpret_cast<const char *>(shot.data()), static_cast<std::streamsize>(shot.size()));
    return true;
}

void writeFailTraceManifest(const std::filesystem::path &dir, std::string_view scenarioId, int stepNum, std::string_view verb,
                             std::string_view gapReason, bool screenshotWritten, std::string_view screenshotUnavailableReason) {
    std::ofstream manifestFile(dir / "manifest.json", std::ios::binary);
    manifestFile << "{\n"
                 << "  \"scenario\": " << jsonQuote(scenarioId) << ",\n"
                 << "  \"step\": " << stepNum << ",\n"
                 << "  \"verb\": " << jsonQuote(verb) << ",\n"
                 << "  \"gapReason\": " << jsonQuote(gapReason) << ",\n"
                 << "  \"screenshot\": " << (screenshotWritten ? jsonQuote("screenshot.png") : jsonQuote("unavailable")) << ",\n";
    if (!screenshotWritten)
        manifestFile << "  \"screenshotUnavailableReason\": " << jsonQuote(screenshotUnavailableReason) << ",\n";
    manifestFile << "  \"facts\": " << jsonQuote("facts.json") << ",\n"
                 << "  \"save\": " << jsonQuote("save.dod") << "\n"
                 << "}\n";
}

void writeFailTrace(EngineController &game, const Scenario &scenario, int stepNum, std::string_view verb,
                     std::string_view gapReason, const ReplayContext &ctx) {
    std::filesystem::path dir = failTraceDir(repoRootDir(), scenario.id, stepNum);

    std::string screenshotUnavailableReason;
    bool screenshotWritten = writeFailTraceScreenshot(game, dir, &screenshotUnavailableReason);

    writeFactsJson(dir / "facts.json", failTraceFacts(scenario, ctx));

    Blob saved = game.saveGame();
    std::ofstream saveFile(dir / "save.dod", std::ios::binary);
    saveFile.write(reinterpret_cast<const char *>(saved.data()), static_cast<std::streamsize>(saved.size()));

    writeFailTraceManifest(dir, scenario.id, stepNum, verb, gapReason, screenshotWritten, screenshotUnavailableReason);

    MM_WARNING("[ScenarioReplay] fail-trace written to {}", dir.string());
}

// A face that is part of a moving door: the player sees the door itself, and clicking it opens it without any hint text.
static bool faceMovesWithDoor(const BLVFace &face) {
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor)
        return false;
    const int faceId = static_cast<int>(&face - pIndoor->faces.data());
    for (const BLVDoor &door : pIndoor->doors)
        for (int i = 0; i < door.numFaces; i++)
            if (door.pFaceIDs[i] == faceId)
                return true;
    return false;
}

// the clickable faces and decorations of the loaded map whose event no row of the entrant's view names. One JSON array of
// {event, faces, mouse_over, secret, acts} objects, one per event. The distance and far-clip limits are left out: they hide a face
// only for the moment, and a face that no standing place lists is the wall.
std::string sweepUnlistedEventsJson() {
    struct EventRow {
        std::vector<std::string> faces;
        bool listed = false, ownRow = false, acts = false, secret = false, mouseOver = false, doorFace = true;
        Vec3f where{};
    };
    std::map<int, EventRow> rows;
    auto consider = [&](const BLVFace &f, const std::string &faceName) {
        if (!f.eventId || !(f.attributes & FACE_CLICKABLE) || !engine->_localEventMap.hasEvent(f.eventId))
            return;
        const int eventId = static_cast<int>(f.eventId);
        EventRow &row = rows[eventId];
        if (row.faces.empty())
            row.where = f.boundingBox.center();
        row.faces.push_back(faceName);
        row.secret |= bool(f.attributes & FACE_IsSecret);
        row.doorFace &= faceMovesWithDoor(f);
        row.mouseOver = !engine->_localEventMap.hint(eventId).empty();
        for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
            if (ins.opcode != EVENT_Exit)
                row.acts = true;
            if (ins.opcode == EVENT_OpenChest || ins.opcode == EVENT_SpeakInHouse || (ins.opcode == EVENT_MoveToMap && moveLeavesMap(ins)))
                row.ownRow = true;
        }
        if (!interactableLabel(eventId, bool(f.attributes & FACE_IsSecret), clickableFace(f)).empty())
            row.listed = true;
    };
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        for (size_t i = 0; pIndoor && i < pIndoor->faces.size(); i++)
            consider(pIndoor->faces[i], std::to_string(i));
    } else if (pOutdoor) {
        for (size_t m = 0; m < pOutdoor->pBModels.size(); m++) {
            size_t i = 0;
            for (const BLVFace &f : bmodelFaces(pOutdoor->pBModels[m]))
                consider(f, fmt::format("{}:{}", m, i++));
        }
    }
    std::set<int> listedByDecoration;
    for (const LevelDecoration &d : pLevelDecorations)
        if (d.uEventID && !(d.uFlags & LEVEL_DECORATION_INVISIBLE) && !pDecorationTable->decoration(d.uDecorationDescID)->dontDraw())
            listedByDecoration.insert(d.uEventID);
    std::string json = "[";
    bool first = true;
    for (const auto &[eventId, row] : rows) {
        if (row.listed || row.ownRow || !row.acts || listedByDecoration.count(eventId))
            continue;
        std::string faces;
        for (size_t i = 0; i < row.faces.size() && i < 6; i++)
            faces += (i ? "," : "") + jsonQuote(row.faces[i]);
        json += fmt::format("{}{{\"event\": {}, \"faces\": [{}], \"face_count\": {}, \"mouse_over\": {}, \"secret\": {}, \"door_face\": {}, \"at\": [{:.0f}, {:.0f}, {:.0f}]}}",
                            first ? "" : ", ", eventId, faces, row.faces.size(), row.mouseOver, row.secret, row.doorFace, row.where.x, row.where.y, row.where.z);
        first = false;
    }
    return json + "]";
}

}  // namespace mm8replay
