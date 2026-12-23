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
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <queue>
#include <ranges>
#include <set>
#include <span>
#include <sstream>
#include <optional>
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
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Interaction.h"
#include "GUI/UI/UIStatusBar.h"
#include "Engine/Timer.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Tables/RosterTable.h"
#include "Utility/Exception.h"

#include "GUI/UI/Houses/Shops.h"
#include "GUI/UI/Houses/Tavern.h"
#include "GUI/UI/Houses/Temple.h"
#include "GUI/UI/Houses/Training.h"
#include "GUI/UI/UISpell.h"
#include "GUI/UI/Books/LloydsBook.h"
#include "GUI/UI/Books/TownPortalBook.h"
#include "ScenarioReplay.h"

namespace mm8replay {

// Scans `text` for any known house's name as a substring - the same "resolve by name in
// houseTable" idiom `click-world`'s door-resolution already uses (see the file-level scope note).
// Reused here so `walk-to`'s free-text `target` can also identify which building the party
// approached, for the `building_in_view` fact.
HouseId resolveHouseByNameInText(std::string_view text) {
    // steward 2026-09-09: the LONGEST name contained in the text, not the first table row that
    // matches - MM8's houseTable has an entry literally named "House", and the first-match scan
    // resolved `click-world "Aislen's House"` to it (measured: "that building is not on Dagger
    // Wound Island" from Aislen's own doorstep; before the presence gate the same scan would have
    // walked the party into the wrong building without a word).
    HouseId best = HOUSE_INVALID;
    size_t bestLen = 0;
    for (HouseId id : Segment<HouseId>{HOUSE_FIRST, HOUSE_LAST}) {
        const std::string &name = houseTable[id].name;
        if (name.empty() || name.size() <= bestLen || text.find(name) == std::string_view::npos)
            continue;
        best = id;
        bestLen = name.size();
    }
    return best;
}

// (quest rung): resolves an NPC id by exact name match against `pNPCStats->pNPCData`,
// the same "look it up by the name a human would recognize" idiom `spawn`'s `GetMonsterIDByName`
// and `click-world`'s `resolveHouseByNameInText` already use, for `speak-npc`'s free-text `npc`
// field.
int resolveNpcIdByName(std::string_view name) {
    for (size_t i = 0; i < pNPCStats->pNPCData.size(); i++)
        if (pNPCStats->pNPCData[i].name == name)
            return static_cast<int>(i);
    // One word of the name is enough when one name alone carries it, "Tisk" for Pascella Tisk.
    int byWord = 0;
    for (size_t i = 0; i < pNPCStats->pNPCData.size() && !name.empty(); i++) {
        const std::string &full = pNPCStats->pNPCData[i].name;
        bool carries = false;
        for (std::string_view word : split(full).by(' '))
            carries = carries || ascii::noCaseEquals(word, name);
        if (!carries)
            continue;
        if (byWord && pNPCStats->pNPCData[byWord].name != full)
            return 0;
        if (!byWord)
            byWord = static_cast<int>(i);
    }
    return byWord;
}

// (quest rung, item-fetch coverage): same "look it up by the name a human would
// recognize" idiom as resolveNpcIdByName above, for `give-item`'s free-text `item` field.
// several genuinely distinct items can share one display-name string (e.g. "Cure
// Disease" is ids 225/373/473) - a bare numeric string (e.g. "373") bypasses name resolution
// entirely so a scenario author can pick the exact id they mean, and a still-ambiguous name match
// now warns instead of silently picking a first match nobody can see happened.
ItemId resolveItemIdByName(std::string_view name) {
    if (!name.empty() && std::ranges::all_of(name, [](char c) {
            return c >= '0' && c <= '9';
        })) {
        ItemId id = static_cast<ItemId>(scenarioInt(std::string(name)));
        return (id >= ITEM_FIRST_VALID && id <= ITEM_LAST_VALID) ? id : ITEM_NULL;
    }

    ItemId firstMatch = ITEM_NULL;
    int matchCount = 0;
    for (ItemId id : pItemTable->items.indices()) {
        if (pItemTable->items[id].name == name) {
            if (matchCount == 0)
                firstMatch = id;
            matchCount++;
        }
    }
    if (matchCount > 1)
        MM_WARNING("[ScenarioReplay] item name '{}' is ambiguous ({} items share this display name) - "
                         "resolving to id {}, pass a numeric 'item' value to pick a different one.",
                         name, matchCount, std::to_underlying(firstMatch));
    return firstMatch;
}

// (H3): the ONE "resolve against what the active member actually carries" lookup that
// `sell-item`, `use-item` and `equip-item`'s swap path share. `resolveItemIdByName` maps a name to a
// single ItemId, but MM8 has several ItemIds sharing a display name and a carried item can show an
// unidentified / enchanted name, so a one-id lookup misses items the pack visibly holds. Only pack
// records count (never the equipped ones - they have no grid cell to click and aren't swappable
// candidates). A bare number is an exact ItemId; a name matches the table name, the display name
// (unidentified art name) or the identified name, first carried match wins.
static InventoryEntry findPackEntry(Character &character, ItemId itemId) {
    for (InventoryEntry entry : character.inventory.entries(itemId))
        if (entry.zone() != INVENTORY_ZONE_EQUIPMENT)
            return entry;
    return {};
}

static InventoryEntry findCarriedByName(Character &character, std::string_view name) {
    if (!name.empty() && std::ranges::all_of(name, [](char c) {
            return c >= '0' && c <= '9';
        }))
        return findPackEntry(character, resolveItemIdByName(name));
    // Two passes: the table name is exact, while displayed (unidentified) names are shared across ids, so
    // they only get a say when no carried item has the table name.
    for (int pass = 0; pass < 2; pass++) {
        for (InventoryEntry entry : character.inventory.entries()) {
            if (entry.zone() == INVENTORY_ZONE_EQUIPMENT)
                continue;
            const Item &item = *entry.get();
            if (pass == 0 ? pItemTable->items[item.itemId].name == name : (item.GetDisplayName() == name || item.GetIdentifiedName() == name))
                return entry;
        }
    }
    return {};
}

// (epic D2): the one place `houseName`'s "how far to enter" number is computed -
// `execClickWorld`'s own proximity gate below and `writeSituationJson`'s `affordances` row both
// call THIS, never their own copy of `resolveHouseCenterByName` + distance math, so the two can
// never silently disagree about what's inside the entrance radius.
bool houseDistanceForClickWorld(const std::string &houseName, float *outDist) {
    // a player clicks the door, so for the player's party the door's faces are the measure, feet to head. A ship's
    // model centre sits far out over the water (The Windling: 257 units from the gangway door, 1703 from the centre), and a
    // dungeon's turn-in room has no outdoor model at all (house 178, "Dragon Leader's Cavern ", is a door inside Dragon Cave).
    // Every other party keeps the measure the cards were proven with: the nearer of the model's centre and a door face, on the map.
    const bool playerReach = playersParty();
    Vec3f center;
    std::string resolved;
    const bool haveCenter = resolveHouseCenterByName(houseName, &center, &resolved);
    bool haveDoor = false;
    for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr)) {
        if (e.houseName != houseName)
            continue;
        const float dist = playerReach ? reachToEntranceFace(e) : planarDistance(nearestPointOnEntranceFace(e, pParty->pos), pParty->pos);
        if (!haveDoor || dist < *outDist)
            *outDist = dist;
        haveDoor = true;
    }
    if (haveCenter && (!haveDoor || (!playerReach && planarDistance(center, pParty->pos) < *outDist)))
        *outDist = planarDistance(center, pParty->pos);
    return haveCenter || haveDoor;
}

// steward 2026-09-11: which house is the door the party is actually STANDING at? `houseTable`'s
// names are not unique - MM8 calls all five of its caravan yards "Guild Caravans" (houses 54-58)
// and every ship berth carries its ship's name - so `resolveHouseByNameInText`'s name scan always
// returned the lowest-numbered one. Measured on project data: the party walked to
// Shadowspire's own yard (its door's event program is `SpeakInHouse(58, "Guild Caravans")`), and
// `click-world "Guild Caravans"` opened RAVENSHORE's house 54 instead and offered its timetable -
// "to Shadowspire, departs Thursday" read off a counter standing in Shadowspire. The presence gate
// could not catch it either, since it measures to a same-named door that really is right here.
// The door's own `EVENT_SpeakInHouse` argument is the engine's own answer, so use it: the nearest
// entrance row on THIS map whose house name matches, and the house id its event program names.
HouseId houseIdAtNearestDoorNamed(const std::string &resolvedName) {
    const EntranceInfo *best = nullptr;
    float bestDist = 0;
    for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr)) {
        if (e.houseName != resolvedName)
            continue;
        float dist = planarDistance(nearestPointOnEntranceFace(e, pParty->pos), pParty->pos);
        if (!best || dist < bestDist) {
            best = &e;
            bestDist = dist;
        }
    }
    if (!best || !engine->_localEventMap.hasEvent(best->eventId))
        return HOUSE_INVALID;
    for (const EvtInstruction &ins : engine->_localEventMap.function(best->eventId))
        if (ins.opcode == EVENT_SpeakInHouse)
            return static_cast<HouseId>(ins.data.house_id);
        else if (ins.opcode == EVENT_MoveToMap && ins.data.move_map_descr.house_id != HOUSE_INVALID)
            return static_cast<HouseId>(ins.data.move_map_descr.house_id);
    return HOUSE_INVALID;
}

// the event a real click on this house's door runs. The entrance table's own event id is
// not it for most doors: a face flagged FACE_EVENT_IS_HINT (or whose program is just `MouseOver; Exit`
// ahead of the SpeakInHouse) is hover-text only and a retail click on it does nothing (Indoor.cpp/
// Viewport.cpp skip it) - the click lands on a sibling face carrying the real event. So scan the
// current map's faces the way retail picks them: clickable, not hint-only, program reaches
// `SpeakInHouse(house)`; nearest to the party wins. 0 = none found.
int clickableDoorEventForHouse(HouseId house) {
    int bestEvent = 0;
    float best = 1e30f;
    auto consider = [&](const BLVFace &f) {
        if (f.eventId == 0 || (f.attributes & FACE_EVENT_IS_HINT) || !engine->_localEventMap.hasEvent(f.eventId) ||
            engine->_localEventMap.isHintOnly(f.eventId))
            return;
        float d = distance3D(f.boundingBox.center(), pParty->pos);
        if (d >= best)
            return;
        bool gated = false;  // a bare MoveToMap is a side door, only a gated one is the front door a click lands on
        for (const EvtInstruction &ins : engine->_localEventMap.function(f.eventId))
            gated = gated || ins.opcode == EVENT_Compare;
        for (const EvtInstruction &ins : engine->_localEventMap.function(f.eventId)) {
            const bool entersHouse = ins.opcode == EVENT_SpeakInHouse && static_cast<HouseId>(ins.data.house_id) == house;
            const bool leadsInside = gated && ins.opcode == EVENT_MoveToMap && ins.data.move_map_descr.house_id == house;
            if (entersHouse || leadsInside) {
                best = d;
                bestEvent = f.eventId;
                return;
            }
        }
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
    return bestEvent;
}

int actorIndexOf(const Actor *actor) {
    for (size_t i = 0; i < pActors.size(); i++)
        if (&pActors[i] == actor)
            return static_cast<int>(i);
    return -1;
}

/**
 * @param houseName                     A house's name.
 * @param[out] above                    Whether that door is above the party.
 * @return                              The height between the party's body and the nearest of the house's door faces on this map,
 *                                      0 when the body overlaps one or the house has no door face here.
 */
static float houseDoorHeightGap(const std::string &houseName, bool *above) {
    float best = -1;
    for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr)) {
        if (e.houseName != houseName || e.faceVertices.empty())
            continue;
        auto [low, high] = std::ranges::minmax(e.faceVertices | std::views::transform(&Vec3f::z));
        const float gap = partyHeightGap(low, high);
        if (best < 0 || gap < best) {
            best = gap;
            *above = low > pParty->pos.z;
        }
    }
    return std::max(best, 0.0f);
}

bool houseIsOpenNow(HouseId house);

// Houses whose door event ran and opened nothing while their hours were open. `advance-time until_open` refuses these.
static std::set<HouseId> &doorRefusedHouses() {
    static std::set<HouseId> houses;
    return houses;
}

// (A1): the refusals `click-world` gives before it opens the door, shared with the situation card's
// per-house rows. `*house` receives the resolved house. (The "closed right now" refusal is only known once the
// door is tried, so it is not predictable here - the card row says nothing about opening hours.)
std::string clickWorldRefusal(const std::string &mark, HouseId *house) {
    if (envPlayMode() && current_screen_type != SCREEN_GAME)
        return "click-world: you are not out in the world right now - leave the current "
               "screen first (click-ui leave-building, or press-key ESCAPE).";

    *house = resolveHouseByNameInText(mark);
    if (g_publicView && (*house == HOUSE_INVALID || !houseInPublicView(*house)))
        return fmt::format("click-world: {}.", kUnseenTargetRefusal);
    if (*house == HOUSE_INVALID)
        return fmt::format("click-world mark '{}' doesn't resolve to a known house (no world->screen projection on the fork yet).", mark);

    // Play mode (2026-09-04): `enterHouse(house)` takes an ID, so without this check a
    // scenario can "enter" a building from the other end of the map without ever walking to it -
    // the same class of substitution as `teleport-map`, just quieter. A real player has to be
    // standing at the door, so require it: the house's own model centre (the BSPModel ->
    // EVENT_SpeakInHouse chain the brief lists houses with) must be within reach.
    if (envPlayMode()) {
        float dist = 0;
        if (!houseDistanceForClickWorld(houseTable[*house].name, &dist)) {
            // steward 2026-09-09: a house that is not on THIS map cannot be clicked from here. Measured:
            // `click-world "Hiss' Hut"` from inside the Abandoned Temple opened the hut's own screen,
            // the quest was turned in from a thousand units underground, and the ladder counted it.
            return fmt::format("click-world '{}': that building is not on {} - go to the map it stands on first.",
                               houseTable[*house].name, pMapTable->pInfos[engine->_currentLoadedMapId].name);
        }
        bool above = false;
        const float rise = houseDoorHeightGap(houseTable[*house].name, &above);
        if (rise > static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value()))
            return fmt::format("click-world '{}': its door is {:.0f} units {} you - get down or up to it first, "
                               "you cannot enter a building from here.",
                               houseTable[*house].name, rise, above ? "above" : "below");
        if (dist > clickWorldReach())
            return fmt::format("click-world '{}': you are standing {:.0f} units away and a click reaches {:.0f} - "
                               "walk to it first, you cannot enter a building from here.",
                               houseTable[*house].name, dist, clickWorldReach());
    }
    return {};
}

/**
 * Closes the open window with Escape in play mode, the way go-to and click-world leave another screen before they act.
 */
static void leaveOpenScreenInPlayMode(EngineController &game) {
    if (!envPlayMode() || current_screen_type == SCREEN_GAME)
        return;
    MM_INFO("[ScenarioReplay] leaving the {} screen first", magic_enum::enum_name(current_screen_type));
    for (int i = 0; i < 5 && current_screen_type != SCREEN_GAME; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }
}

bool enterHouseWithUI(EngineController &game, HouseId house) {
    bool entered = false;
    game.runGameRoutine([&] {
        entered = enterHouse(house);
        if (entered) createHouseUI(house);
    });
    return entered;
}

bool execClickWorld(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    // (epic D12): `writeSituationJson`'s own `affordances` rows key their value
    // as `target` regardless of which verb they name (the SAME key `enter-door`/`walk-toward`
    // already use) - falling back to it here means a model that copies a `{"action": "click-world",
    // "target": <name>}` affordance row verbatim still reaches the engine, instead of drawing a
    // key-name refusal for using the majority convention. `mark` stays the primary/documented key
    // (still the one every scenario fixture/the compiler's own validator use).
    auto it = step.fields.find("mark");
    if (it == step.fields.end())
        it = step.fields.find("target");
    std::string mark = it != step.fields.end() ? it->second : "";

    // A go-to that walks into a house leaves that house's screen open, so the party already stands in it.
    HouseId target = resolveHouseByNameInText(mark);
    if (target != HOUSE_INVALID && current_screen_type == SCREEN_HOUSE && window_SpeakInHouse &&
        houseTable[window_SpeakInHouse->houseId()].name == houseTable[target].name)
        return true;

    leaveOpenScreenInPlayMode(game);

    HouseId house = HOUSE_INVALID;
    if (std::string refusal = clickWorldRefusal(mark, &house); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }

    // `enterHouse()` only validates open-hours/state; the real `EVENT_SpeakInHouse` handler
    // (EvtInterpreter.cpp) always follows a successful `enterHouse()` with `createHouseUI()` to
    // actually build & switch to the house screen - mirror that here. createHouseUI()
    // now forces a couple of drawWorld()/drawHUD() redraw passes of its own, which touch GL - that
    // must run on the game thread (see project notes).
    bool entered = false;
    // The name scan above only ever picks the lowest-numbered house sharing this name; now that the
    // party is provably at a door, let that door say which house it is.
    const HouseId houseByName = house;
    if (HouseId atDoor = houseIdAtNearestDoorNamed(houseTable[house].name); atDoor != HOUSE_INVALID)
        house = atDoor;
    int doorEventId = clickableDoorEventForHouse(house);

    // a retail click on the door runs the door's WHOLE bound event program;
    // `EVENT_SpeakInHouse` is only one opcode of it (Alvar's Merchant Guildhouse door, event 197,
    // does more first - ). Calling `enterHouse` directly skipped the rest, so fire the
    // event itself (it does its own enterHouse + createHouseUI) and take the house screen as proof
    // of entry. No door event found (doorEventId == 0) keeps the old direct call.
    if (doorEventId != 0) {
        const MapId mapBeforeDoor = engine->_currentLoadedMapId;
        game.runGameRoutine([&] { runEvent(EvtContext(EVT_SOURCE_MAP, doorEventId)); });
        game.tick(5);
        if (current_screen_type == SCREEN_INPUT_BLV && pBtn_YES) {  // a door into another map asks "Enter ...?" first
            game.pressAndReleaseButton(BUTTON_LEFT, pBtn_YES->rect.center().x, pBtn_YES->rect.center().y);
            game.tick(10);
        }
        landPendingMapChange(game);
        if (engine->_currentLoadedMapId != mapBeforeDoor) {  // the door leads into another map, not a house screen
            MM_INFO("[ScenarioReplay] click-world: door event {} of '{}' took the party to {}", doorEventId, houseTable[house].name,
                    pMapTable->pInfos[engine->_currentLoadedMapId].name);
            doorRefusedHouses().erase(house);
            return true;
        }
        bool hasSpeakInHouse = false;
        for (const EvtInstruction &ins : engine->_localEventMap.function(doorEventId))
            hasSpeakInHouse = hasSpeakInHouse || ins.opcode == EVENT_SpeakInHouse;
        const bool shutDungeonDoor = !hasSpeakInHouse && current_screen_type != SCREEN_HOUSE;  // its gate stayed shut and opened a dialogue
        if (shutDungeonDoor) {
            leaveOpenScreenInPlayMode(game);
            MM_INFO("[ScenarioReplay] click-world: door event {} did not leave the map - direct enterHouse", doorEventId);
            house = houseByName;
            game.runGameRoutine([&] { entered = enterHouse(house); });
        } else {
            std::string ops;  // the program's opcodes, so a corpus run doubles as the door->event->effect recon
            for (const EvtInstruction &ins : engine->_localEventMap.function(doorEventId))
                ops += fmt::format(" {}", magic_enum::enum_name(ins.opcode));
            if (current_screen_type != SCREEN_HOUSE) {  // a door event that refuses (weekday/bit gate) - name the gate
                for (const EvtInstruction &ins : engine->_localEventMap.function(doorEventId))
                    MM_INFO("[ScenarioReplay] click-world: door event {} did not open a house: {}", doorEventId, ins.toString(EVT_SOURCE_MAP));
            }
            MM_INFO("[ScenarioReplay] click-world: fired door event {} -> house {} '{}' on {} screen {} ops:{}", doorEventId,
                         static_cast<int>(house), houseTable[house].name, pMapTable->pInfos[engine->_currentLoadedMapId].name,
                         magic_enum::enum_name(current_screen_type), ops);
            if (current_screen_type == SCREEN_HOUSE) {
                doorRefusedHouses().erase(house);
                return true;
            }
        }
    } else {
        MM_INFO("[ScenarioReplay] click-world: no clickable door event for house {} '{}' on {} - direct enterHouse",
                     static_cast<int>(house), houseTable[house].name, pMapTable->pInfos[engine->_currentLoadedMapId].name);
        game.runGameRoutine([&] { entered = enterHouse(house); });
    }
    if (!entered && doorEventId != 0 && houseIsOpenNow(house)) {
        // The hours are open and the door's own script ran and opened nothing: a quest gate in that script shuts the
        // door (00:00-00:00 reads as open all day, and the clock is not the reason).
        std::string gates;
        for (const EvtInstruction &ins : engine->_localEventMap.function(doorEventId)) {
            if (ins.opcode == EVENT_Compare || ins.opcode == EVENT_IsNPCInParty || ins.opcode == EVENT_CheckSeason)
                gates += fmt::format(" [{}]", ins.toString(EVT_SOURCE_MAP));
        }
        if (gates.empty() || current_screen_type != SCREEN_GAME) {
            *gapReason = fmt::format("house '{}': its door event {} ran and the screen is now {}, not a house.", houseTable[house].name,
                                     doorEventId, magic_enum::enum_name(current_screen_type));
            return false;
        }
        doorRefusedHouses().insert(house);
        *gapReason = fmt::format("house '{}' stays shut and the clock is not the reason - its hours are open now. Its door event {} ran and "
                                 "opened nothing, so a story condition in that script holds it closed (conditions it tests:{}). "
                                 "Waiting will not open it - change the story state it names, or this house is closed for this game.",
                                 houseTable[house].name, doorEventId, gates.empty() ? " none listed" : gates);
        return false;
    }
    if (entered)
        doorRefusedHouses().erase(house);
    if (!entered) {
        // steward 2026-09-11: name the hours and the clock - a model refused with "closed?" at a ship
        // on a Friday evening tried the door nine times; the wait is the action it needs to take.
        static const char *kWeekdays[7] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
        *gapReason = fmt::format("house '{}' is closed right now - it is {} {:02d}:00 and it opens {:02d}:00-{:02d}:00. "
                                 "Wait for it: rent a room at an inn (click-world the inn, dialog-choice 0 - sleeps to dawn), "
                                 "rest, or advance-time; then come back.",
                                 houseTable[house].name, kWeekdays[pParty->uCurrentDayOfMonth % 7], pParty->uCurrentHour,
                                 houseTable[house].uOpenTime, houseTable[house].uCloseTime);
        return false;
    }
    game.runGameRoutine([&] { createHouseUI(house); });
    game.tick(5);
    return true;
}

bool execClickUi(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("target");
    std::string target = it != step.fields.end() ? it->second : "";

    // Targets with a real GUI button id (tools/comparison-harness/docs/game-explorer-hitboxes.json's "in-game-bottom-bar").
    static const std::pair<std::string_view, std::string_view> kIdByTarget[] = {
        {"character-1", "Game_Character1"},
        {"character-2", "Game_Character2"},
        {"character-3", "Game_Character3"},
        {"character-4", "Game_Character4"},
        {"character-5", "Game_Character5"},
    };
    for (const auto &[hitboxName, buttonId] : kIdByTarget) {
        if (target == hitboxName) {
            game.pressGuiButton(buttonId);
            game.tick(3);
            return true;
        }
    }

    // "leave-building" (house-interior's exit button) and "exit-dialogue" (an open
    // NPC-dialogue window's own "Exit Dialogue" button, UIDialogue.cpp) both use the SAME id-less
    // `pBtn_ExitCancel` global - house and NPC-dialogue windows are two different GUIWindow
    // subclasses behind one shared pointer (GUIWindow.h), each setting it to their own screen's
    // exit button on open - so one code path covers both target names.
    // The YES of a confirmation dialogue (entering a dungeon asks first). Like pBtn_ExitCancel it
    // is an id-less global, so it is clicked by its rect the same way.
    if (target == "confirm-yes") {
        if (!pBtn_YES) {
            *gapReason = "click-ui target 'confirm-yes': no confirmation button on screen.";
            return false;
        }
        Pointi center = pBtn_YES->rect.center();
        game.pressAndReleaseButton(BUTTON_LEFT, center.x, center.y);
        game.tick(5);
        return true;
    }

    if (target == "leave-building" || target == "exit-dialogue") {
        if (!pBtn_ExitCancel) {
            *gapReason = fmt::format("click-ui target '{}': no pBtn_ExitCancel in the current window.", target);
            return false;
        }
        Pointi center = pBtn_ExitCancel->rect.center();
        game.pressAndReleaseButton(BUTTON_LEFT, center.x, center.y);
        game.tick(5);
        return true;
    }

    *gapReason = fmt::format("click-ui target '{}' has no known hitbox mapping on the fork.", target);
    return false;
}

// (dialogue rung): enumerates whatever topic buttons an open NPC-dialogue window
// (`pDialogueWindow`, `GUIWindow_Dialogue`) currently shows, the same `pStartingPosActiveItem`/
// `pNumPresenceButton`/`GetControl` idiom `UIDialogue.cpp`'s own `Update()` uses to draw them -
// the NPC-dialogue analogue of `GUIWindow_House::listDialogueOptions()`, which only ever applies
// to a house's `window_SpeakInHouse`, a different window/pointer entirely (GUIWindow.h).
std::vector<DialogueId> listActiveNpcDialogueOptions() {
    std::vector<DialogueId> options;
    int limit = pDialogueWindow->pStartingPosActiveItem + pDialogueWindow->pNumPresenceButton;
    for (int i = pDialogueWindow->pStartingPosActiveItem; i < limit; i++) {
        GUIButton *button = pDialogueWindow->GetControl(i);
        if (!button)
            break;
        options.push_back(static_cast<DialogueId>(button->msg_param));
    }
    return options;
}

// the read-only counterpart of `execDialogChoice`'s HOUSE_NPC branch - a house NPC (e.g.
// Masul, a captive/quest NPC in a generic non-shop room) builds its topics directly on
// `pDialogueWindow` (`initializeNPCDialogue`), never through `GUIWindow_House::listDialogueOptions()`
// (a base-class stub, always `{}` for any house that isn't a shop/guild/etc. subclass). Every
// READER of "what does this house currently offer" - `dialogueFingerprint()`, the situation
// brief's `dialogue_options` field - needs the same source `execDialogChoice` already picks
// between, so centralize it here instead of re-deriving the branch at each call site.
// Precondition: window_SpeakInHouse != nullptr.
std::vector<DialogueId> houseWindowDialogueOptions() {
    if (currentHouseNpc != -1 && static_cast<size_t>(currentHouseNpc) < houseNpcs.size() &&
        houseNpcs[static_cast<size_t>(currentHouseNpc)].type == HOUSE_NPC && pDialogueWindow)
        return listActiveNpcDialogueOptions();
    return window_SpeakInHouse->listDialogueOptions();
}

bool destinationWindowOpen() {
    return pGUIWindow_CurrentMenu && (pGUIWindow_CurrentMenu->eWindowType == WINDOW_TOWN_PORTAL || pGUIWindow_CurrentMenu->eWindowType == WINDOW_LLOYDS_BEACON);
}

void noteDestinationWindow(ReplayContext &ctx) {
    ctx.destinationWindowToReopen = 0;
    if (auto *portal = dynamic_cast<GUIWindow_TownPortalBook *>(pGUIWindow_CurrentMenu.get())) {
        ctx.destinationWindowToReopen = 1;
        ctx.destinationCasterToReopen = static_cast<int>(portal->casterPid().packed());
        ctx.destinationFlagsToReopen = std::to_underlying(portal->castFlags() & ON_CAST_CastViaScroll);
    } else if (auto *beacon = dynamic_cast<GUIWindow_LloydsBook *>(pGUIWindow_CurrentMenu.get())) {
        ctx.destinationWindowToReopen = 2;
        ctx.destinationCasterToReopen = static_cast<int>(beacon->casterPid().packed());
        ctx.destinationFlagsToReopen = std::to_underlying(beacon->castFlags() & ON_CAST_CastViaScroll);
    }
}

std::vector<DestinationRow> destinationWindowRows() {
    std::vector<DestinationRow> rows;
    if (!destinationWindowOpen())
        return rows;
    if (auto *portal = dynamic_cast<GUIWindow_TownPortalBook *>(pGUIWindow_CurrentMenu.get())) {
        for (auto &[town, map] : portal->listTowns())
            rows.push_back({"TOWN_PORTAL", fmt::format("Town Portal to {}", map), [portal, town] { portal->clickTown(town); }});
    } else if (auto *beacon = dynamic_cast<GUIWindow_LloydsBook *>(pGUIWindow_CurrentMenu.get())) {
        for (bool recalling : {false, true}) {
            for (auto &[slot, map] : beacon->listSlots(recalling)) {
                std::string text = recalling ? fmt::format("Recall Beacon to {} (slot {})", map, slot + 1)
                                             : fmt::format("Set Beacon in slot {}, {}", slot + 1, map.empty() ? "free" : fmt::format("it holds {}", map));
                rows.push_back({recalling ? "RECALL_BEACON" : "SET_BEACON", text, [beacon, slot, recalling] {
                                    beacon->flipButtonClicked(recalling);
                                    beacon->installOrRecallBeacon(slot);
                                }});
            }
        }
    }
    return rows;
}

// The generic, honest counterpart to `click-ui`'s six hand-mapped hitbox names (
// 2026-09-04): presses a button BY THE ENGINE'S OWN ID - the same ids `GUIButton::id` carries
// "so that buttons can be referenced from tests", and the same ids the situation brief
// enumerates from `lWindowList`. A missing button is a real GAP, never a silent success.
bool execPressButton(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("id");
    if (it == step.fields.end() || it->second.empty()) {
        *gapReason = "press-button step is missing an 'id' field.";
        return false;
    }
    // `EngineController::existingButton` is private, so check the same way the situation brief
    // enumerates buttons - walk the open windows. Same source of truth either way.
    bool present = false;
    for (GUIWindow *window : lWindowList) {
        if (!window)
            continue;
        for (GUIButton *button : window->vButtons)
            if (button && button->id == it->second)
                present = true;
    }
    if (!present) {
        *gapReason = fmt::format("press-button '{}': no button with that id in any window open right now.",
                                 it->second);
        return false;
    }
    game.pressGuiButton(it->second);
    game.tick(3);
    return true;
}

// a topic button's `DialogueId` is just which SLOT it sits in
// (DIALOGUE_SCRIPTED_LINE_1..6) - MM8's two-step quest handshake keeps the same slot and instead
// swaps the *event* the slot is wired to (`global.evt`'s `SetNPCTopic(npc, slot, newEvent)`), so
// the DialogueId list alone is identical before and after a topic hands out a quest. Resolve each
// scripted slot to its backing `dialogue_N_evt_id` (the same lookup `handleScriptedNPCTopicSelection`
// does) so the fingerprint actually distinguishes "same slot, same offer" from "same slot, quest
// now behind it". Non-scripted options (DIALOGUE_HIRE_FIRE etc.) carry no evt id - the DialogueId
// itself is already what identifies them, so fall back to that.
int dialogueOptionFingerprintId(DialogueId option, NPCData *npcData) {
    if (!npcData || option < DIALOGUE_SCRIPTED_LINE_1 || option > DIALOGUE_SCRIPTED_LINE_6)
        return static_cast<int>(option);
    switch (option) {
        case DIALOGUE_SCRIPTED_LINE_1: return static_cast<int>(npcData->dialogue_1_evt_id);
        case DIALOGUE_SCRIPTED_LINE_2: return static_cast<int>(npcData->dialogue_2_evt_id);
        case DIALOGUE_SCRIPTED_LINE_3: return static_cast<int>(npcData->dialogue_3_evt_id);
        case DIALOGUE_SCRIPTED_LINE_4: return static_cast<int>(npcData->dialogue_4_evt_id);
        case DIALOGUE_SCRIPTED_LINE_5: return static_cast<int>(npcData->dialogue_5_evt_id);
        default: return static_cast<int>(npcData->dialogue_6_evt_id);
    }
}

// A fingerprint of "what the dialogue looks like from the player's side" - the option list (by
// backing event, not just slot - see `dialogueOptionFingerprintId` above), the screen, the
// party's gold, inventory and the quest bits. Play mode uses it to tell a choice that DID
// something from one that silently did nothing (2026-09-04: a planner picked LEARN_ALCHEMY
// thirteen rounds running, each reported success, gold and options identical every time;
// a topic whose only effect is granting an item, or advancing MM8's two-step quest handshake,
// used to read as "changed nothing" too - see the two comments above for why).
std::string dialogueFingerprint() {
    std::string fp = fmt::format("{}|{}|", static_cast<int>(current_screen_type), pParty->GetGold());
    if (window_SpeakInHouse) {
        NPCData *npc = (currentHouseNpc >= 0 && static_cast<size_t>(currentHouseNpc) < houseNpcs.size())
                           ? houseNpcs[currentHouseNpc].npc : nullptr;
        for (DialogueId option : houseWindowDialogueOptions())
            fp += fmt::format("{},", dialogueOptionFingerprintId(option, npc));
    } else if (current_screen_type == SCREEN_NPC_DIALOGUE && pDialogueWindow) {
        NPCData *npc = getNPCData(speakingNpcId);
        for (DialogueId option : listActiveNpcDialogueOptions())
            fp += fmt::format("{},", dialogueOptionFingerprintId(option, npc));
    }
    fp += "|";
    for (QuestBit bit : pParty->_questBits.indices())
        if (pParty->_questBits[bit])
            fp += fmt::format("{},", static_cast<int>(bit));
    fp += "|";
    for (const Character &character : pParty->pCharacters)
        for (auto entry : character.inventory.entries())
            fp += fmt::format("{},", static_cast<int>(entry->itemId));
    // `Add(ItemInHand, N)` (the opcode MM8's quest rewards actually use, per `Character::
    // AddVariable`'s `VAR_PlayerItemInHands` case) lands the item on the party's HELD-item cursor
    // (`pParty->pPickedItem`), not straight into a character's grid inventory - `Party::hasItem`
    // itself doesn't see it either (NPCTopics.cpp checks `pPickedItem` separately for exactly this
    // reason). Without this, a topic whose only effect is `Add(ItemInHand, ...)` would still read
    // as "changed nothing".
    fp += fmt::format("|{}", static_cast<int>(pParty->pPickedItem.itemId));
    return fp;
}

// Clicking one of the portraits a building offers - the proprietor, a resident NPC, or the
// "Enter <dungeon>" transition. `updateHouseNPCTopics` is exactly what UIMSG_SelectHouseNPC
// dispatches to when a player clicks that portrait. Needed because a dungeon entrance is a house
// transition, and a transition is the ONLY honest way onto another map with `teleport-map`
// refused (2026-09-04).
bool execHouseNpc(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("index");
    if (it == step.fields.end()) {
        *gapReason = "house-npc step is missing an 'index' field.";
        return false;
    }
    if (!window_SpeakInHouse) {
        *gapReason = "house-npc needs an open building; none is open.";
        return false;
    }
    int index = scenarioInt(it->second);
    if (index < 0 || static_cast<size_t>(index) >= houseNpcs.size()) {
        *gapReason = fmt::format("house-npc index {} is out of range (this building offers {}).",
                                 index, houseNpcs.size());
        return false;
    }
    game.runGameRoutine([&] { updateHouseNPCTopics(index); });
    game.tick(3);
    return true;
}

bool execDialogInput(EngineController &game, const ScenarioStep &step, std::string *gapReason);

// a pick whose only effect is the NPC's reply (`current_npc_text`) changed the dialogue. The reply is
// cleared before each pick, so a reply still there after it is the pick's own.
bool dialogueChoiceChangedNothing(const std::string &before) {
    return dialogueFingerprint() == before && current_npc_text.empty();
}

// A topic that asks a question (EVENT_InputString - Escaton's riddles) opens the text prompt, and in serve mode the prompt does
// not live to the next step, so `dialog-input` finds "no question is open". `answer` types the reply in the step that opened it,
// the way a player answers the question he has just been asked. A topic that opens no question ignores `answer`: the click is
// already applied, so it is never reported refused. A house NPC's topic opens the same prompt (Escaton stands in a house).
// Returns nothing when no answer was due, else whether the typing worked.
static std::optional<bool> answerOpenQuestion(EngineController &game, const ScenarioStep &step, int index, std::string *gapReason) {
    auto answer = step.fields.find("answer");
    if (answer == step.fields.end() || current_screen_type != SCREEN_BRANCHLESS_NPC_DIALOG)
        return std::nullopt;
    // Typing a wrong answer would run the question's fall-through step, so it is refused before typing.
    if (!branchlessQuestionAccepts(answer->second)) {
        *gapReason = fmt::format("dialog-choice {}: the answer '{}' is not accepted by the question, nothing was typed.", index, answer->second);
        return false;
    }
    ScenarioStep typed = step;
    typed.fields["text"] = answer->second;
    return execDialogInput(game, typed, gapReason);
}

bool execDialogChoice(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("index");
    if (it == step.fields.end()) {
        *gapReason = "dialog-choice step is missing an 'index' field.";
        return false;
    }
    int index = scenarioInt(it->second);
    std::string before = envPlayMode() ? dialogueFingerprint() : std::string();
    std::string priorReply;
    if (envPlayMode())
        priorReply = std::exchange(current_npc_text, {});

    // The Town Portal and Lloyd's Beacon windows list their choices as rows, and a row is picked as its window's own clicks pick it.
    if (destinationWindowOpen()) {
        std::vector<DestinationRow> rows = destinationWindowRows();
        if (index < 0 || static_cast<size_t>(index) >= rows.size()) {
            *gapReason = fmt::format("dialog-choice index {} is out of range (the window currently offers {} row(s)).", index, rows.size());
            return false;
        }
        // A pick saves the game or shoots the beacon's picture, and the real renderer does that on the game thread only.
        game.runGameRoutine([&] { rows[static_cast<size_t>(index)].choose(); });
        game.tick(5);
        return true;
    }

    // a "house NPC" (e.g. Masul, a captive/quest NPC housed in a generic, non-shop
    // room) does NOT use the proprietor mechanism below - `GUIWindow_House::listDialogueOptions()`
    // is a base-class stub (`{}`) for any house that isn't a shop/guild/etc. subclass. Its real
    // topics are built directly on `pDialogueWindow` by `initializeNPCDialogue`, the same way
    // NPC-proximity dialogue is - so it must be enumerated/selected the same way too.
    if (window_SpeakInHouse && currentHouseNpc != -1 && houseNpcs[currentHouseNpc].type == HOUSE_NPC && pDialogueWindow) {
        std::vector<DialogueId> options = listActiveNpcDialogueOptions();
        if (index < 0 || static_cast<size_t>(index) >= options.size()) {
            *gapReason = fmt::format("dialog-choice index {} is out of range (house NPC dialogue currently offers {} option(s)).", index, options.size());
            return false;
        }
        // The exact function `UIMSG_SelectHouseNPCDialogueOption` dispatches to when a real
        // dialogue-option button is clicked (UIHouses.cpp) - the house-NPC analogue of
        // `selectProprietorDialogueOption` below.
        g_lastChosenTopic = options[static_cast<size_t>(index)];
        selectHouseNPCDialogueOption(g_lastChosenTopic);
        game.tick(5);
        if (std::optional<bool> answered = answerOpenQuestion(game, step, index, gapReason))
            return *answered;
        if (envPlayMode() && dialogueChoiceChangedNothing(before)) {
            current_npc_text = priorReply;
            *gapReason = fmt::format("dialog-choice {}: that option changed nothing - same options, "
                                     "same gold, same quest bits. You cannot afford it, already "
                                     "have it, or it is not available to you. Pick another.", index);
            return false;
        }
        return true;
    }

    if (window_SpeakInHouse) {
        std::vector<DialogueId> options = window_SpeakInHouse->listDialogueOptions();
        if (index < 0 || static_cast<size_t>(index) >= options.size()) {
            HouseId houseId = window_SpeakInHouse->houseId();
            *gapReason = fmt::format("dialog-choice index {} is out of range (house currently offers {} option(s): house {} '{}').",
                                     index, options.size(), std::to_underlying(houseId), houseTable[houseId].name);
            return false;
        }
        // The exact function `UIMSG_SelectProprietorDialogueOption` dispatches to when a real
        // dialogue-option button is clicked - see file-level scope note.
        selectProprietorDialogueOption(options[static_cast<size_t>(index)]);
        game.tick(5);
        // steward 2026-09-11: an option that puts the party to bed (an inn's room, UIMSG_RentRoom) opens
        // the rest screen and sleeps until dawn over the frames that follow - wait it out here, the way
        // `rest` does, so the next step finds the party awake in the world, not mid-sleep.
        for (int spun = 0; currentRestType != REST_NONE && spun < 4000; spun++)
            game.tick(1);
        if (current_screen_type == SCREEN_REST) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(5);
        }
        if (envPlayMode() && dialogueChoiceChangedNothing(before)) {
            current_npc_text = priorReply;
            *gapReason = fmt::format("dialog-choice {}: that option changed nothing - same options, "
                                     "same gold, same quest bits. You cannot afford it, already "
                                     "have it, or it is not available to you. Pick another.", index);
            return false;
        }
        return true;
    }

    // an NPC-proximity dialogue (e.g. S'ton's keyword topics) has no house window at
    // all - `pDialogueWindow` (GUIWindow_Dialogue) is the active window instead.
    if (current_screen_type == SCREEN_NPC_DIALOGUE && pDialogueWindow) {
        std::vector<DialogueId> options = listActiveNpcDialogueOptions();
        if (index < 0 || static_cast<size_t>(index) >= options.size()) {
            *gapReason = fmt::format("dialog-choice index {} is out of range (NPC dialogue currently offers {} option(s)).", index, options.size());
            return false;
        }
        // The exact function `UIMSG_SelectNPCDialogueOption` dispatches to when a real topic
        // button is clicked (UIDialogue.cpp) - the NPC-dialogue analogue of
        // `selectProprietorDialogueOption` above.
        g_lastChosenTopic = options[static_cast<size_t>(index)];
        selectNPCDialogueOption(g_lastChosenTopic);
        game.tick(5);
        if (std::optional<bool> answered = answerOpenQuestion(game, step, index, gapReason))
            return *answered;
        // steward 2026-09-11: an option that puts the party to bed (an inn's room, UIMSG_RentRoom) opens
        // the rest screen and sleeps until dawn over the frames that follow - wait it out here, the way
        // `rest` does, so the next step finds the party awake in the world, not mid-sleep.
        for (int spun = 0; currentRestType != REST_NONE && spun < 4000; spun++)
            game.tick(1);
        if (current_screen_type == SCREEN_REST) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(5);
        }
        if (envPlayMode() && dialogueChoiceChangedNothing(before)) {
            current_npc_text = priorReply;
            *gapReason = fmt::format("dialog-choice {}: that option changed nothing - same options, "
                                     "same gold, same quest bits. You cannot afford it, already "
                                     "have it, or it is not available to you. Pick another.", index);
            return false;
        }
        return true;
    }

    *gapReason = "dialog-choice: no active house or NPC dialogue window to select an option in.";
    return false;
}

// answers an `EVENT_InputString` question (MM8 "Question", e.g. Escaton's riddles) the way a
// player does - one key press per character through the engine's real text-entry path
// (`GameWindowHandler::OnChar` -> `KeyboardInputHandler::ProcessTextInput`), then RETURN to confirm. The
// engine compares the typed text itself; nothing here knows the accepted answers.
bool execDialogInput(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("text");
    if (it == step.fields.end() || it->second.empty()) {
        *gapReason = "dialog-input step is missing a non-empty 'text' field.";
        return false;
    }
    if (current_screen_type != SCREEN_BRANCHLESS_NPC_DIALOG) {
        *gapReason = "dialog-input: no question is open (only an EVENT_InputString prompt takes typed text).";
        return false;
    }
    for (char c : it->second) {
        if (c >= 'A' && c <= 'Z')
            c = c - 'A' + 'a';
        PlatformKey key;
        if (c >= 'a' && c <= 'z') {
            key = static_cast<PlatformKey>(std::to_underlying(PlatformKey::KEY_A) + (c - 'a'));
        } else if (c == ' ') {
            key = PlatformKey::KEY_SPACE;
        } else {
            *gapReason = fmt::format("dialog-input: character '{}' has no key mapping (letters and spaces only).", c);
            return false;
        }
        game.pressAndReleaseKey(key);
        game.tick(1);
    }
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(5);
    return true;
}

// single-letter or RETURN key names only - the two hotkeys combat scenarios need
// (design doc §4's turn-based toggle + melee attack). Extend as new scenarios need more keys.
bool resolvePlatformKey(std::string_view keyName, PlatformKey *outKey) {
    if (keyName == "RETURN") {
        *outKey = PlatformKey::KEY_RETURN;
        return true;
    }
    // (economy rung 1): a real player backs out of a shop's sub-dialogue (e.g.
    // DIALOGUE_SHOP_BUY_STANDARD -> DIALOGUE_MAIN) with Escape - `EngineController::goToMainMenu`
    // already relies on a raw KEY_ESCAPE press generically closing whatever window/dialogue is
    // open (`houseDialogPressEscape`/`updateDialogueOnEscape`, UIHouses.cpp), so this is real
    // production navigation, not a shortcut.
    if (keyName == "ESCAPE") {
        *outKey = PlatformKey::KEY_ESCAPE;
        return true;
    }
    // The arrow keys - the most basic input there is, and the walker already presses them
    // internally, but a scenario could not name them: `press-key UP` was refused outright.
    if (keyName == "UP") {
        *outKey = PlatformKey::KEY_UP;
        return true;
    }
    if (keyName == "DOWN") {
        *outKey = PlatformKey::KEY_DOWN;
        return true;
    }
    if (keyName == "LEFT") {
        *outKey = PlatformKey::KEY_LEFT;
        return true;
    }
    if (keyName == "RIGHT") {
        *outKey = PlatformKey::KEY_RIGHT;
        return true;
    }
    if (keyName.size() == 1 && keyName[0] >= 'A' && keyName[0] <= 'Z') {
        *outKey = static_cast<PlatformKey>(std::to_underlying(PlatformKey::KEY_A) + (keyName[0] - 'A'));
        return true;
    }
    return false;
}

// the retail X-key jump - KEY_UP and KEY_X held together at a set facing, the way a player
// jumps a ledge/plate (GameConfig.h: default Jump key X). `facing` = compass bearing in degrees in
// `yawToward`'s convention (0 = +X, 90 = +Y). The keys stay held until the party has landed or
// `ticks` (default 12, 1..60) elapse; a stock jump is ~6 ticks airborne. No teleport, no z-set.
// `fly-toward`: the party flies to a point, as a player with the Fly spell does - Page Up to rise, the forward key
// through the air over any ground, Insert to come down. It casts nothing: the Fly buff must be on (cast-spell Fly first), and
// the game lets nobody fly indoors. `climb` is how many ticks the fly-up key is held first (default 60), `reach` how near the
// point counts as there (default 200), `max_ticks` the bound on the flight (default 1500), `land: false` stays in the air.
// A hit on the way does not stop the flight (flying on is how a player gets away); losing over 40% of the party's hp does.
bool execFlyToward(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto number = [&](const char *key, float fallback, bool *given = nullptr) {
        auto it = step.fields.find(key);
        if (given)
            *given = it != step.fields.end();
        if (it == step.fields.end())
            return fallback;
        try {
            return std::stof(it->second);
        } catch (const std::exception &) {
            return fallback;
        }
    };
    bool hasX = false, hasY = false;
    const float x = number("x", 0, &hasX), y = number("y", 0, &hasY);
    if (!hasX || !hasY) {
        *gapReason = "fly-toward needs `x` and `y` (map units). Optional: climb (ticks of fly-up, default 60), reach (default 200), "
                     "max_ticks (default 1500), land (default true).";
        return false;
    }
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR) {
        *gapReason = "fly-toward: the party is indoors and the game lets nobody fly indoors.";
        return false;
    }
    if (!pParty->FlyActive()) {
        *gapReason = "fly-toward: the Fly spell is not on the party - cast it first (cast-spell Fly, an Air Magic master spell), then fly.";
        return false;
    }
    const int climb = std::clamp(static_cast<int>(number("climb", 60)), 0, 400);
    const float reach = std::max(50.0f, number("reach", 200));
    const int maxTicks = std::clamp(static_cast<int>(number("max_ticks", 1500)), 1, 6000);
    auto landIt = step.fields.find("land");
    const bool land = landIt == step.fields.end() || (landIt->second != "false" && landIt->second != "0");

    const Vec3f from = pParty->pos;
    const Vec3f goal(x, y, from.z);
    auto partyHp = [] {
        int hp = 0;
        for (int i = 0; i < pParty->activeCharacterCount(); i++)
            hp += pParty->pCharacters[i].GetHealth();
        return hp;
    };
    const int hpBefore = partyHp();
    auto face = [&] {
        const int wantYaw = yawToGame(yawToward(pParty->pos, goal));
        pParty->_viewYaw = ((wantYaw % 2048) + 2048) % 2048;
    };
    face();
    game.tick(1);
    game.pressKey(PlatformKey::KEY_PAGEUP);
    bool flew = pParty->bFlying;  // already in the air from an earlier flight
    bool hitOnTheClimb = false;
    for (int i = 0; i < climb && !hitOnTheClimb; i++) {
        game.tick(1);
        flew = flew || pParty->bFlying;
        // the climb is up to 400 ticks in one place. Gorgons at the Balthazar Lair's back door petrified the whole
        // party during it, and the verb came back only after the game had revived the party on another map.
        hitOnTheClimb = partyHp() * 10 < hpBefore * 9 || current_screen_type != SCREEN_GAME;
    }
    // the fly-up key lifts nobody off ground that lies above the game's flight ceiling (the mountains of the Plane of
    // Fire). A jump leaves that ground, and in the air the key holds the party level.
    if (!flew && !hitOnTheClimb && pParty->pos.z >= engine->config->gameplay.MaxFlightHeight.value()) {
        game.pressKey(PlatformKey::KEY_X);
        for (int i = 0; i < 8 && !pParty->bFlying; i++)
            game.tick(1);
        game.releaseKey(PlatformKey::KEY_X);
        flew = pParty->bFlying;
    }
    game.releaseKey(PlatformKey::KEY_PAGEUP);
    float peakZ = pParty->pos.z;
    std::string stopped = "max_ticks";
    int ticks = 0;
    if (!flew) {
        stopped = "never left the ground";
    } else if (hitOnTheClimb) {
        stopped = "hit on the climb";
    } else {
        game.pressKey(PlatformKey::KEY_UP);
        Vec3f lastPos = pParty->pos;
        int still = 0;
        for (; ticks < maxTicks; ticks++) {
            if (ticks % 4 == 0)
                face();
            game.tick(1);
            peakZ = std::max(peakZ, pParty->pos.z);
            if (planarDistance(pParty->pos, goal) <= reach) {
                stopped = "arrived";
                break;
            }
            if (partyHp() * 10 < hpBefore * 6) {
                stopped = "badly hit";
                break;
            }
            if (current_screen_type != SCREEN_GAME || !pParty->FlyActive()) {
                stopped = pParty->FlyActive() ? "a screen opened" : "the Fly spell ended";
                break;
            }
            still = planarDistance(pParty->pos, lastPos) < 1.0f ? still + 1 : 0;
            lastPos = pParty->pos;
            if (still >= 40) {
                stopped = "blocked";
                // the game lets nobody fly above its ceiling, and some mountains stand higher than it.
                const Vec3f ahead = pParty->pos + Vec3f(goal.x - pParty->pos.x, goal.y - pParty->pos.y, 0.0f) * (300.0f / std::max(1.0f, planarDistance(pParty->pos, goal)));
                if (const float ground = floorUnderPoint(Vec3f(ahead.x, ahead.y, 30000.0f)); ground >= pParty->pos.z)
                    stopped = fmt::format("blocked: the ground ahead at ({:.0f},{:.0f}) rises to z {:.0f} and the party flies at z {:.0f}, under the game's "
                                          "flight ceiling - fly round it", ahead.x, ahead.y, ground, pParty->pos.z);
                break;
            }
        }
        game.releaseKey(PlatformKey::KEY_UP);
    }
    int landTicks = 0;
    // a player looks down before coming down, and deep water drowns a party without Water Walk from the first tick.
    bool overWater = false;
    if (land && flew && !hitOnTheClimb && !partyCanSurviveWater()) {
        int floorFace = 0;
        ODM_GetFloorLevel(pParty->pos, &overWater, &floorFace);
        if (overWater)
            stopped += ", not landed: deep water under the party";
    }
    if (land && flew && !hitOnTheClimb && !overWater) {
        // with the fly-down key held the flying flag stays set on the ground, so the loop ran to its cap of 600 ticks
        // at every landing while monsters walked up and shot. The key is let go when the party has stopped coming down, or
        // when the party is hit on the way down (the player looks at the party while landing).
        const int hpAtLanding = partyHp();
        game.pressKey(PlatformKey::KEY_INSERT);
        float lastZ = pParty->pos.z;
        for (int settled = 0; landTicks < 600 && (pParty->bFlying || pParty->isAirborne()) && settled < 8; landTicks++) {
            game.tick(1);
            settled = std::abs(pParty->pos.z - lastZ) < 0.5f ? settled + 1 : 0;
            lastZ = pParty->pos.z;
            if (partyHp() * 10 < hpAtLanding * 9 || current_screen_type != SCREEN_GAME) {
                stopped += ", hit on the way down";
                break;
            }
        }
        game.releaseKey(PlatformKey::KEY_INSERT);
        game.tick(2);
    }
    const float left = planarDistance(pParty->pos, goal);
    MM_INFO("[ScenarioReplay] fly-toward: ({:.0f},{:.0f},{:.0f}) -> ({:.0f},{:.0f},{:.0f}) peakZ={:.0f} ticks={} land_ticks={} stopped={} left={:.0f} hp {} -> {}",
            from.x, from.y, from.z, pParty->pos.x, pParty->pos.y, pParty->pos.z, peakZ, ticks, landTicks, stopped, left, hpBefore, partyHp());
    g_lastMacroName = "fly-toward";
    g_lastMacroConsequence = fmt::format("fly-toward: flew from ({:.0f},{:.0f},{:.0f}) to ({:.0f},{:.0f},{:.0f}), highest z {:.0f}, stopped because: {}, "
                                         "{:.0f} units left to ({:.0f},{:.0f}), {}, party hp {} -> {}",
                                         from.x, from.y, from.z, pParty->pos.x, pParty->pos.y, pParty->pos.z, peakZ, stopped, left, x, y,
                                         (pParty->bFlying || pParty->isAirborne()) ? "still in the air" : "on the ground", hpBefore, partyHp());
    if (!flew) {
        *gapReason = "fly-toward: the fly-up key did not lift the party (the caster of Fly may be out of spell points).";
        return false;
    }
    if (hitOnTheClimb) {
        *gapReason = fmt::format("fly-toward: the party was hit while it climbed and the flight was called off at ({:.0f},{:.0f},{:.0f}), party hp {} -> {} - "
                                 "the party is still in the air. Fight, heal or fly off with a short climb.",
                                 pParty->pos.x, pParty->pos.y, pParty->pos.z, hpBefore, partyHp());
        return false;
    }
    if (overWater) {
        *gapReason = fmt::format("fly-toward: deep water lies under ({:.0f},{:.0f}) and the party would drown there, so it stays in the air - fly on "
                                 "to dry ground and land there.", pParty->pos.x, pParty->pos.y);
        return false;
    }
    return true;
}

bool execJump(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto facingIt = step.fields.find("facing");
    if (facingIt == step.fields.end()) {
        *gapReason = "jump needs `facing` (bearing in degrees, 0 = +X axis, 90 = +Y axis).";
        return false;
    }
    float facingDeg = 0;
    int maxTicks = 12;
    // optional `release_x` / `release_up` = the 0-based tick index AFTER which that key is let go
    // mid-air (releasing KEY_UP stops the horizontal drift - how a player stops on a small plate, R-S28C).
    int releaseX = -1, releaseUp = -1;
    try {
        auto relXIt = step.fields.find("release_x");
        if (relXIt != step.fields.end())
            releaseX = std::stoi(relXIt->second);
        auto relUpIt = step.fields.find("release_up");
        if (relUpIt != step.fields.end())
            releaseUp = std::stoi(relUpIt->second);
        facingDeg = std::stof(facingIt->second);
        auto ticksIt = step.fields.find("ticks");
        if (ticksIt != step.fields.end())
            maxTicks = std::stoi(ticksIt->second);
    } catch (const std::exception &) {
        *gapReason = "jump `facing`/`ticks` must be numbers.";
        return false;
    }
    if (maxTicks < 1 || maxTicks > 60) {
        *gapReason = fmt::format("jump ticks {} outside 1..60.", maxTicks);
        return false;
    }

    Vec3f from = pParty->pos;
    // turnTowardsYaw leaves a heading within 40 yaw units (~7 deg) alone, far too coarse for a plate-sized landing: mouse-look
    // the exact facing (the same direct `_viewYaw` write R-S28C used).
    const int wantYaw = yawToGame(facingDeg * static_cast<float>(M_PI) / 180.0f);
    pParty->_viewYaw = ((wantYaw % 2048) + 2048) % 2048;
    game.tick(1);
    // `walk` = the same exact facing and tick count with the jump key left alone - a player's careful steps along a
    // walkway one body wide (the Castle of Fire's are 110 units over lava). walk-toward moves in bursts of 8 ticks, which is wider.
    const bool walkOnly = step.fields.contains("walk");
    game.pressKey(PlatformKey::KEY_UP);
    if (!walkOnly)
        game.pressKey(PlatformKey::KEY_X);
    int ticksHeld = 0;
    bool wasAirborne = false;
    float peakZ = pParty->pos.z;
    for (; ticksHeld < maxTicks; ticksHeld++) {
        game.tick(1);
        peakZ = std::max(peakZ, pParty->pos.z);
        wasAirborne = wasAirborne || pParty->isAirborne();
        if (wasAirborne && !pParty->isAirborne()) {
            ticksHeld++;
            break;
        }
        if (ticksHeld == releaseX)
            game.releaseKey(PlatformKey::KEY_X);
        if (ticksHeld == releaseUp)
            game.releaseKey(PlatformKey::KEY_UP);
    }
    game.releaseKey(PlatformKey::KEY_X);
    game.releaseKey(PlatformKey::KEY_UP);
    game.tick(2);  // let a landing settle onto its floor face
    MM_INFO("[ScenarioReplay] jump: ({:.0f},{:.0f},{:.0f}) -> ({:.0f},{:.0f},{:.0f}) peakZ={:.0f} ticks={} airborne={} floorFace={}",
                 from.x, from.y, from.z, pParty->pos.x, pParty->pos.y, pParty->pos.z, peakZ, ticksHeld, wasAirborne, pParty->floor_face_id);
    if (!wasAirborne && !walkOnly) {
        *gapReason = "jump: the party never left the ground (blocked, or a screen is open).";
        return false;
    }
    return true;
}

// a run along a path the player has drawn, as a player runs it - the forward key held from the first point to the last,
// the facing turned toward the next point every frame. The `jump` walk step lets the key go and waits three frames round every
// step: on a lava floor those frames burn (two-tick steps cover 465 units a burn, the held key 770). `points` = "x,y x,y ...".
// It stops at the last point, when the party stops moving (a wall, a body), when `need_invisible` is set and Invisibility is gone,
// when the next frame's step would end within `clear` units of a living actor's body, or when a member who can act is under
// `min_hp_pct` percent. Nothing here the player cannot do with the arrow keys and the mouse.
bool execWalkPath(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto pointsIt = step.fields.find("points");
    if (pointsIt == step.fields.end()) {
        *gapReason = "walk-path needs `points` (\"x,y x,y ...\", map units).";
        return false;
    }
    std::vector<Vec3f> points;
    int maxTicks = 600;
    float clear = 0.0f, minHpPct = 0.0f, reach = 60.0f;
    try {
        std::istringstream in(pointsIt->second);
        std::string token;
        while (in >> token) {
            size_t comma = token.find(',');
            if (comma == std::string::npos)
                throw std::invalid_argument(token);
            points.push_back(Vec3f(std::stof(token.substr(0, comma)), std::stof(token.substr(comma + 1)), 0.0f));
        }
        if (auto it = step.fields.find("max_ticks"); it != step.fields.end())
            maxTicks = std::stoi(it->second);
        if (auto it = step.fields.find("clear"); it != step.fields.end())
            clear = std::stof(it->second);
        if (auto it = step.fields.find("min_hp_pct"); it != step.fields.end())
            minHpPct = std::stof(it->second);
        if (auto it = step.fields.find("reach"); it != step.fields.end())
            reach = std::stof(it->second);
    } catch (const std::exception &) {
        *gapReason = "walk-path: `points` is \"x,y x,y ...\"; `max_ticks`, `clear`, `min_hp_pct` and `reach` are numbers.";
        return false;
    }
    if (points.empty() || maxTicks < 1 || maxTicks > 3000) {
        *gapReason = "walk-path: no points, or max_ticks outside 1..3000.";
        return false;
    }
    const bool needInvisible = step.fields.contains("need_invisible");
    auto partyHp = [] {
        std::string hp;
        for (int i = 0; i < pParty->activeCharacterCount(); i++)
            hp += fmt::format("{}{}", i ? "," : "", pParty->pCharacters[i].health);
        return hp;
    };
    auto burns = [] {
        int most = 0;
        for (int i = 0; i < pParty->activeCharacterCount(); i++)
            most = std::max(most, pParty->pCharacters[i]._burnTicks);
        return most;
    };

    const Vec3f from = pParty->pos;
    const std::string hpBefore = partyHp();
    const int burnsBefore = burns();
    std::string stopped = "the tick limit";
    size_t next = 0;
    int ticks = 0, still = 0;
    game.pressKey(PlatformKey::KEY_UP);
    for (; ticks < maxTicks; ticks++) {
        while (next < points.size() && planarDistance(pParty->pos, points[next]) < reach)
            next++;
        if (next >= points.size()) {
            stopped = "arrived";
            break;
        }
        if (needInvisible && !pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY].Active()) {
            stopped = "Invisibility is gone";
            break;
        }
        if (current_screen_type != SCREEN_GAME) {
            stopped = "a screen opened";
            break;
        }
        bool low = false, anyone = false;
        for (int i = 0; i < pParty->activeCharacterCount(); i++) {
            const Character &member = pParty->pCharacters[i];
            if (!member.CanAct())
                continue;
            anyone = true;
            low = low || member.health * 100.0f < minHpPct * member.GetMaxHealth();
        }
        if (!anyone) {
            stopped = "nobody in the party can act";
            break;
        }
        if (low) {
            stopped = fmt::format("a member is under {:.0f}% hp", minHpPct);
            break;
        }
        const Vec3f before = pParty->pos;
        const float bearing = std::atan2(points[next].y - before.y, points[next].x - before.x);
        const int wantYaw = yawToGame(bearing);
        pParty->_viewYaw = ((wantYaw % 2048) + 2048) % 2048;
        if (clear > 0.0f) {
            // where the next frame's step ends: the party's body (37) must stay `clear` from every living body
            const Vec3f ahead = before + Vec3f(std::cos(bearing), std::sin(bearing), 0.0f) * std::min(77.0f, planarDistance(before, points[next]));
            std::string near;
            for (const Actor &actor : pActors) {
                if (actor.aiState == AIState::Dead || actor.aiState == AIState::Dying || actor.aiState == AIState::Removed ||
                    actor.aiState == AIState::Disabled || actor.aiState == AIState::Materializing)
                    continue;
                if (planarDistance(ahead, actor.pos) < clear + actor.radius + 37.0f && std::abs(actor.pos.z - pParty->pos.z) < 400.0f) {
                    near = actorSeen(actor) ? fmt::format("{} at ({:.0f},{:.0f})", actorTypeName(actor), actor.pos.x, actor.pos.y)
                                            : "an actor out of view";
                    break;
                }
            }
            if (!near.empty()) {
                stopped = "an actor is near: " + near;
                break;
            }
        }
        game.tick(1);
        still = planarDistance(pParty->pos, before) < 4.0f ? still + 1 : 0;
        if (still >= 6) {
            stopped = "the party does not move (a wall or a body in the way)";
            break;
        }
    }
    game.releaseKey(PlatformKey::KEY_UP);
    game.tick(1);
    const float left = planarDistance(pParty->pos, points.back());
    g_lastMacroName = "walk-path";
    g_lastMacroConsequence = fmt::format("walk-path: ran from ({:.0f},{:.0f},{:.0f}) to ({:.0f},{:.0f},{:.0f}) in {} ticks, {} of {} points passed, "
                                         "stopped because: {}, {:.0f} units left to the last point, burns {}, party hp {} -> {}",
                                         from.x, from.y, from.z, pParty->pos.x, pParty->pos.y, pParty->pos.z, ticks, next, points.size(),
                                         stopped, left, burns() - burnsBefore, hpBefore, partyHp());
    MM_INFO("[ScenarioReplay] {}", g_lastMacroConsequence);
    return true;
}

// Goes through the same Enter toggle a player presses (INPUT_ACTION_TOGGLE_TURN_BASED), once, and only when the mode
// isn't already `mode`. Retail drops the press while a monster heads the queue outside the movement stage, so `off` first
// lets that monster's turn play out, as a player waits before pressing Enter, and is refused only when it does not end.
bool execTurnBased(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("mode");
    std::string mode = it != step.fields.end() ? it->second : "";
    if (mode != "on" && mode != "off") {
        *gapReason = fmt::format("turn-based mode '{}' isn't 'on' or 'off'.", mode);
        return false;
    }

    bool wanted = mode == "on";
    if (pParty->bTurnBasedModeOn == wanted)
        return true;

    leaveOpenScreenInPlayMode(game);  // the Enter toggle only acts on the game screen
    // The condition KeyboardInputHandler's INPUT_ACTION_TOGGLE_TURN_BASED leaves turn-based on.
    auto leaveTakes = [] {
        return pTurnEngine->turn_stage == TE_MOVEMENT ||
               (!pTurnEngine->pQueue.empty() && pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character);
    };
    constexpr int kMonsterTurnWaitTicks = 300;
    int waited = 0;
    for (; !wanted && waited < kMonsterTurnWaitTicks && pParty->bTurnBasedModeOn && current_screen_type == SCREEN_GAME && !leaveTakes(); waited++)
        game.tick(1);
    if (waited > 0)
        MM_INFO("[ScenarioReplay] turn-based off: waited {} ticks for a monster's turn to end", waited);
    game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
    game.tick(1);
    if (pParty->bTurnBasedModeOn == wanted)
        return true;

    std::string head = pTurnEngine->pQueue.empty() ? "none"
        : pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character ? "a party member" : "a monster";
    *gapReason = fmt::format("turn-based {} refused by the engine: the Enter toggle didn't take after waiting {} ticks for a monster's turn "
                             "(queue head: {}, stage {}, screen {}). Repeat it after the monster's turn.",
                             mode, waited, head, std::string(magic_enum::enum_name(pTurnEngine->turn_stage)),
                             magic_enum::enum_name(current_screen_type));
    return false;
}

// the executor's fight macro. Each party turn is one swing, with the same key presses the turn-based fight test
// plays. The monsters take their turns while the party waits, so a target that closes in is swung at. It stops on a new
// hostile or a hit that leaves a member under the heal threshold, checked inside the wait as well as between swings.
// The consequence line is the macro's whole record, logged for the threat card's last-action section.
constexpr int kMacroWaitTicks = 500;  // the same wait the turn-based fight test allows for the party's turn to come up
constexpr int kMacroMaxIterations = 200;
constexpr float kChaseGiveUpDistance = 2560.0f;
constexpr int kChaseStalledPhases = 3;
constexpr int kChaseNoGainPhases = 5;      // phases in a row that end no nearer than the best phase before them
constexpr float kChaseGainUnits = 30.0f;   // what counts as nearer

// The party's turn is up: the turn-based queue head is a party member with no initiative left to wait out.
static bool partyTurnUp() {
    return !pTurnEngine->pQueue.empty() && pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character &&
           pTurnEngine->pQueue[0].actor_initiative == 0;
}

// in turn-based mode a heal or drink acts on the party's turn, as the fight macro does, because the engine refuses
// `use-item` and a caster's activation outside it. "" once the turn is up or turn-based is off, else the refusal.
static std::string waitForPartyTurn(EngineController &game) {
    int waited = 0;
    for (; pParty->bTurnBasedModeOn && waited < kMacroWaitTicks && !partyTurnUp(); waited++) {
        if (pTurnEngine->turn_stage == TE_MOVEMENT)
            game.pressAndReleaseKey(PlatformKey::KEY_A);  // the movement phase lasts until the party ends it, here it stands through it
        game.tick(10);
    }
    if (!pParty->bTurnBasedModeOn)
        return "";
    if (!partyTurnUp())
        return fmt::format("no party turn came up after {} ticks", waited * 10);
    // The turn can be up while its movement phase runs, and the spellbook drops its click until that phase ends.
    int moved = 0;
    for (; pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_MOVEMENT && moved < kMacroWaitTicks; moved++) {
        game.pressAndReleaseKey(PlatformKey::KEY_A);
        game.tick(10);
    }
    if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_MOVEMENT)
        return fmt::format("the party's movement phase did not end after {} ticks", moved * 10);
    return "";
}

// The H0 heal threshold (`potion_below_hp_pct`), or the walk's own party floor when a card sets none.
static bool memberBelowHeal(const Character &c) {
    int pct = g_reflexes.potionBelowHpPct > 0 ? g_reflexes.potionBelowHpPct : static_cast<int>(kPartyHpFloorFraction * 100);
    return c.GetHealth() * 100 < c.GetMaxHealth() * pct;
}

// What a fight or retreat stops on besides a new hostile. A retreat flees the harm, so harm never stops it.
enum class MacroStops { kHostileOnly, kHostileAndHarm };

// A variant's type name ends in its letter, as in `Couatl (winged snake) B`, and one swarm mixes the letters.
static std::string monsterFamily(const std::string &typeName) {
    if (typeName.size() > 2 && typeName[typeName.size() - 2] == ' ' && std::isupper(static_cast<unsigned char>(typeName.back())))
        return typeName.substr(0, typeName.size() - 2);
    return typeName;
}

/**
 * a hostile of the fight's own type that arrives after the macro started joins the fight and is swung at.
 * @param eventsBefore                  Index into `g_pendingEvents` where the macro started.
 * @param typeName                      The target's type name, as `actorTypeName` gives it.
 * @param knownHostiles                 Actor ids the fight counts as its own, extended by the joining hostiles.
 */
static void joinSameTypeArrivals(size_t eventsBefore, const std::string &typeName, std::set<int> &knownHostiles) {
    observeEvents();
    for (size_t i = eventsBefore; i < g_pendingEvents.size(); i++) {
        const std::string &event = g_pendingEvents[i];
        if (event.find("actor-hostile-in-range") == std::string::npos)
            continue;
        Json ev = Json::parse(event);
        int index = ev.at("index").get<int>();
        if (monsterFamily(ev.at("name").get<std::string>()) != monsterFamily(typeName) || knownHostiles.count(index))
            continue;
        knownHostiles.insert(index);
        MM_INFO("[ScenarioReplay] MACRO fight: {} joins the fight", index);
    }
}

// why a fight or retreat that began at `eventsBefore` must stop, or "" while it goes on. It stops on a new hostile
// (an actor id outside `knownHostiles`). A fight also stops on a condition gained, or on a hit that left a member under the
// heal threshold.
// the hostiles in view when the macro started are `knownHostiles`, so only an actor that arrives later stops it.
// every event in the scan happened after the macro started, and a hit counts only against the members it named.
static std::string macroInterruption(size_t eventsBefore, const std::set<int> &knownHostiles, int turns, MacroStops stops) {
    observeEvents();
    std::string newHostile;
    bool condition = false;
    std::set<std::string> hurt;
    for (size_t i = eventsBefore; i < g_pendingEvents.size(); i++) {
        const std::string &event = g_pendingEvents[i];
        if (newHostile.empty() && event.find("actor-hostile-in-range") != std::string::npos) {
            Json ev = Json::parse(event);
            int index = ev.at("index").get<int>();
            if (!knownHostiles.count(index))
                newHostile = fmt::format("{} ({})", index, ev.at("name").get<std::string>());
        }
        condition |= event.find("condition-gained") != std::string::npos;
        if (event.find("damage-taken") != std::string::npos)
            hurt.insert(Json::parse(event).at("member").get<std::string>());
    }
    if (!newHostile.empty())
        return fmt::format("interrupted by new hostile {} after {} turns", newHostile, turns);
    if (stops == MacroStops::kHostileOnly)
        return "";
    if (condition)
        return fmt::format("interrupted by a condition after {} turns", turns);
    std::string members;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        if (hurt.count(c.name) && memberBelowHeal(c))
            members += fmt::format("{}{} {}/{}", members.empty() ? "" : ", ", c.name, c.GetHealth(), c.GetMaxHealth());
    }
    return members.empty() ? "" : fmt::format("interrupted by damage_spike after {} turns ({})", turns, members);
}

/**
 * What one fight left behind, as the FIGHT record reads it: the outcome text, the party turns, and the threat and party hp at both ends.
 */
struct MacroFightResult {
    std::string outcome;
    int swings = 0;
    int rounds = 0;
    bool targetDead = false;
    Json threat;
    Json hpBefore;
    Json hpAfter;
    int damageDealt = 0;
    std::string casting;  // What the members asked to cast did, "" when none was asked.
};

static int sumHp(const Json &hp) {
    int total = 0;
    for (const auto &[name, value] : hp.items())
        total += value.get<int>();
    return total;
}

static Json partyHealthByName() {
    Json hp = Json::object();
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        hp[pParty->pCharacters[i].name] = pParty->pCharacters[i].GetHealth();
    return hp;
}

static Json threatOf(const std::set<int> &ids) {
    Json threat = Json::array();
    for (int id : ids)
        threat.push_back({{"name", actorTypeName(pActors[id])}, {"level", static_cast<int>(pActors[id].monsterInfo.level)}});
    return threat;
}

/**
 * Prints the FIGHT line the attempt ledger reads, one per fight.
 * @param source                    h1, hunt or reflex: what started the fight.
 * @param target                    The monster name the fight was asked for.
 * @param fight                     The fight as macroFight or reflexSwing left it.
 */
static void reportFight(const char *source, const std::string &target, const MacroFightResult &fight) {
    Json record{{"source", source}, {"target", target}, {"threat", fight.threat}, {"rounds", fight.rounds},
                {"hp_before", fight.hpBefore}, {"hp_after", fight.hpAfter}, {"target_dead", fight.targetDead},
                {"outcome", fight.outcome}};
    MM_INFO("[ScenarioReplay] FIGHT {}", record.dump());
}

// the `last_macro` line of a fight or a shot, with its turns, the damage it dealt and the party hp it lost.
static std::string macroConsequence(const MacroFightResult &fight) {
    return fmt::format("{} ({} turns, {} damage dealt, party hp lost {}, target dead {}){}", fight.outcome, fight.swings, fight.damageDealt,
                       sumHp(fight.hpBefore) - sumHp(fight.hpAfter), fight.targetDead, fight.casting);
}

/**
 * Prints the FIGHT-ITEM line for one heal or drink, which the attempt ledger folds into the open fight's tactic.
 * @param source                    heal or drink: what the member was given.
 * @param member                    The party member who was treated.
 * @param item                      The spell or potion name the step asked for.
 * @param inFight                   Whether a turn-based fight was on when the item was used.
 * @param hpBefore                  The member's hp before the item.
 * @param hpAfter                   The member's hp after the item.
 */
static void reportFightItem(const char *source, const std::string &member, const std::string &item, bool inFight, int hpBefore,
                            int hpAfter) {
    Json record{{"source", source}, {"member", member}, {"item", item}, {"in_fight", inFight}, {"hp_before", hpBefore},
                {"hp_after", hpAfter}};
    MM_INFO("[ScenarioReplay] FIGHT-ITEM {}", record.dump());
}

static std::string friendlyInLineOfFire(const Actor &target);
static int macroSpellCost(Character &caster, SpellId spell);
static bool selectMemberOnPortrait(const std::string &name, std::string *refusal);

/**
 * a Fireball bursts where it first lands, and the burst burns everything within 512 units, the party too. A player sees
 * the monster at his feet or the hillside in front of him and does not throw it.
 * @param spell                     The spell about to be cast.
 * @param target                    The monster it is aimed at.
 * @return                          "" when the burst stays clear of the party, else why it would not.
 */
static std::string blastOnTheParty(SpellId spell, const Actor &target) {
    if (spell != spellWithEffect(SPELL_FIRE_FIREBALL))
        return {};
    constexpr float kBlastRadius = 512.0f;
    // The spell leaves the party a third of its height above the ground, well under the eyes, so a rise the eyes see over stops it.
    Vec3f eye = pParty->pos;
    eye.z += pParty->height / 3.0f;
    const Vec3f aim = target.pos + Vec3f(0, 0, target.height / 2.0f);
    const float gap = (aim - eye).length();
    if (gap - target.radius <= kBlastRadius)
        return fmt::format("the target is {:.0f} units away and a Fireball burns everything within {:.0f} units of where it lands, the party too",
                           gap, kBlastRadius);
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR || !pOutdoor)
        return {};
    const Vec3f step = (aim - eye) / gap;
    for (int i = 0; 64.0f + i * 32.0f <= kBlastRadius; i++) {
        const float along = 64.0f + i * 32.0f;
        const Vec3f at = eye + step * along;
        if (pOutdoor->pTerrain.heightByPos(at) > at.z - 32.0f)
            return fmt::format("the ground rises into the line of fire {:.0f} units ahead, a Fireball would burst there and burn the party", along);
    }
    return {};
}

/**
 * the member on turn casts at the fight's target, as a player presses the quick-cast key on a caster's turn.
 * @param game                      The engine controller.
 * @param memberIndex               0-based party member who holds the turn.
 * @param spell                     The spell the caller chose for that member.
 * @param targetId                  Index of the fight's target in `pActors`.
 * @param atArmsLength              Whether the target stands in melee reach, where the cast needs no pointer.
 * @return                          "" after the cast, else why the member swings instead.
 */
static std::string fightCast(EngineController &game, int memberIndex, SpellId spell, int targetId, bool atArmsLength) {
    Character &caster = pParty->pCharacters[memberIndex];
    if (!caster.knowsSpell(spell))
        return "the spell is not in the book";
    const int cost = macroSpellCost(caster, spell);
    if (cost < 0 || caster.GetMana() < cost)
        return fmt::format("{} SP left and the spell costs {}", caster.GetMana(), cost);
    const Actor &target = pActors[targetId];
    if (const std::string friendly = friendlyInLineOfFire(target); !friendly.empty())
        return fmt::format("friendly {} stands in the line of fire", friendly);
    if (const std::string blast = blastOnTheParty(spell, target); !blast.empty())
        return blast;
    Vec3f eye = pParty->pos;
    eye.z += pParty->eyeLevel;
    const float planar = std::hypot(target.pos.x - eye.x, target.pos.y - eye.y);
    const float aimZ = target.pos.z + target.height / 2.0f - eye.z;
    const int pitchBefore = pParty->_viewPitch;
    turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, target.pos)));
    pParty->_viewPitch = std::clamp(static_cast<int>(std::lround(std::atan2(aimZ, planar) / (2.0f * 3.14159265f) * 2048.0f)), -300, 300);
    const int manaBefore = caster.GetMana();
    std::string failed;
    try {
        game.pointMouseAtActor(targetId);
        game.castQuickSpell(memberIndex, spell);
    } catch (const Exception &) {
        failed = "the pointer does not reach the target";
    }
    if (!failed.empty() && atArmsLength) {
        // A monster at the party's feet stands below the view. The quick-cast key alone casts at the nearest monster in view.
        failed.clear();
        try {
            game.castQuickSpell(memberIndex, spell);
        } catch (const Exception &e) {
            failed = e.what();
        }
    }
    pParty->_viewPitch = pitchBefore;
    if (failed.empty() && caster.GetMana() >= manaBefore)
        failed = "the cast did not go off";
    return failed;
}

/**
 * @param caster                    The member about to cast in a fight.
 * @param asked                     The spell the caller chose for the member.
 * @return                          `asked` when the member has the SP for it or knows nothing cheaper, else the costliest spell
 *                                  that casts at a monster among those the member knows and can pay for.
 */
static SpellId affordableSpellFor(Character &caster, SpellId asked) {
    const int askedCost = macroSpellCost(caster, asked);
    if (!caster.knowsSpell(asked) || (askedCost >= 0 && caster.GetMana() >= askedCost))
        return asked;
    SpellId best = asked;
    int bestCost = -1;
    for (SpellId spell : allRegularSpells()) {
        const int cost = macroSpellCost(caster, spell);
        if (caster.knowsSpell(spell) && spellTargetsMonster(spell) && cost > bestCost && cost <= caster.GetMana()) {
            best = spell;
            bestCost = cost;
        }
    }
    return best;
}

// The `max_turns` of a fight or shoot step, 0 when the step names none.
static int turnsAsked(const ScenarioStep &step) {
    auto it = step.fields.find("max_turns");
    return it == step.fields.end() ? 0 : std::max(0, scenarioInt(it->second));
}

// `firstTargetId` is the actor to swing at first, or -1 for the nearest actor named `name`.
// `maxTurns` above 0 ends the fight after that many party turns.
// a positive `maxTargets` ends the fight once that many targets are down and lets it go on only to hostiles already in
// melee reach, and a non-empty `stopWhen()` ends it with that text as the outcome.
// `casts` names the spell a member casts on their turn instead of swinging, keyed by the member's stored name.
constexpr float kChaseLookAhead = 200.0f;  // a turn's steps toward the target cover less than this before the party is looked at again

/**
 * a monster wades where the party cannot. Water drowns a party without Water Walk from its first step in.
 *
 * @param to                            Where a fight wants the player's party to stand.
 * @return                              The units of water on the straight way there that would drown the party, 0 for
 *                                      a party that survives water, stands in it already, or is not the player's.
 */
static float waterThatDrownsOnTheWayTo(const Vec3f &to) {
    if (!playersParty() || uCurrentlyLoadedLevelType != LEVEL_OUTDOOR || partyCanSurviveWater() || partyIsDrowning())
        return 0.0f;
    return wetUnitsAlong(pParty->pos, {to});
}

// `hold` keeps the party where it stands: no chase in the movement phase, the members strike and cast at what comes to them.
constexpr int kHoldIdleRounds = 2;  // rounds a holding party waits with nobody able to strike or cast before the fight is handed back

/**
 * The member on turn drinks a Magic Potion, his own or one a member who can act hands him.
 * @param game                      The engine controller.
 * @param memberIndex               0-based party member who holds the turn.
 * @return                          "" when no potion was drunk, else "<name> drank a Magic Potion (sp a -> b)".
 */
static std::string drinkMagicPotionOnTurn(EngineController &game, int memberIndex) {
    Character &drinker = pParty->pCharacters[memberIndex];
    const int manaBefore = drinker.GetMana();
    const std::string potion = std::to_string(std::to_underlying(ITEM_POTION_MAGIC));
    if (findPackEntry(drinker, ITEM_POTION_MAGIC)) {
        std::string refusal;
        ScenarioStep use{"use-item", {{"do", "use-item"}, {"item", potion}, {"target-character", std::to_string(memberIndex)}}};
        if (selectMemberOnPortrait(drinker.name, &refusal))
            execUseItem(game, use, &refusal);
    } else if (std::ranges::any_of(std::views::iota(0, pParty->activeCharacterCount()),
                                   [](int i) { return static_cast<bool>(findPackEntry(pParty->pCharacters[i], ITEM_POTION_MAGIC)); })) {
        const std::string macroName = g_lastMacroName, macroLine = g_lastMacroConsequence;
        ScenarioStep drink{"macro-drink", {{"do", "macro-drink"}, {"member", drinker.name}, {"potion", potion}}};
        execMacroDrink(game, drink);
        g_lastMacroName = macroName;
        g_lastMacroConsequence = macroLine;
    }
    return drinker.GetMana() > manaBefore ? fmt::format("{} drank a Magic Potion (sp {} -> {})", drinker.name, manaBefore, drinker.GetMana()) : std::string();
}

static MacroFightResult macroFight(EngineController &game, const std::string &name, int firstTargetId, int maxTargets = 0,
                                   const std::function<std::string()> &stopWhen = {}, const std::map<std::string, SpellId> &casts = {},
                                   int maxTurns = 0, bool hold = false) {
    // The nearest live actor that `accept` takes, or null.
    auto nearest = [](auto accept) -> Actor * {
        Actor *best = nullptr;
        for (Actor &actor : pActors) {
            if (actor.IsNotAlive() || !accept(actor))
                continue;
            if (!best || distance3D(actor.pos, pParty->pos) < distance3D(best->pos, pParty->pos))
                best = &actor;
        }
        return best;
    };

    observeEvents();
    size_t eventsBefore = g_pendingEvents.size();
    std::set<int> knownHostiles = currentInRangeHostiles();
    const Json threat = threatOf(knownHostiles);
    const Json hpBefore = partyHealthByName();
    int rounds = 0;
    const MapId startMap = engine->_currentLoadedMapId;
    // The actor list is rebuilt on a map change, which leaves a held pointer on freed or reused memory.
    Actor *target = nullptr;
    auto gone = [&] { return engine->_currentLoadedMapId != startMap || !isLiveActor(target); };
    auto goneOutcome = [&](int turns) { return fmt::format("target gone after {} turns (the map changed or the monster was removed)", turns); };
    std::string inView;
    for (int id : knownHostiles)
        inView += fmt::format(" {}", id);
    MM_INFO("[ScenarioReplay] MACRO fight: target {} hostiles in view at start:{}", name, inView);
    auto interruption = [&](int swings) {
        joinSameTypeArrivals(eventsBefore, name, knownHostiles);
        return macroInterruption(eventsBefore, knownHostiles, swings, MacroStops::kHostileAndHarm);
    };

    auto inReach = [](const Actor &a) { return distance3D(a.pos, pParty->pos) - a.radius <= kReflexMeleeReach; };
    int swings = 0;
    int damage = 0;
    int targetId = firstTargetId;
    int loggedTargetId = -1;
    int stalledPhases = 0;
    // a monster that backs off as fast as the party comes closes every phase's gap and opens it again - the phase-by-phase
    // stall count never fires and the fight ran to the iteration limit with no swing, twenty game minutes a call.
    float bestChaseGap = std::numeric_limits<float>::max();
    int phasesWithoutGain = 0;
    int targetsDown = 0;
    int castCount = 0;
    int spellDamage = 0;
    std::map<std::string, std::string> swingsBecause;
    std::map<std::string, std::string> castsInstead;  // A member short of SP for the spell asked for, with the cheaper spell cast.
    std::string switches;  // Each change of target, with the monster it left and why.
    int switchCount = 0;
    std::string drinks;  // Each Magic Potion a caster drank on his turn.
    int idlePasses = 0;  // Member turns passed in a row with the target out of reach.
    // A spell cast with no pointer lands on the monster the game picks, so its damage is read off every hostile of the fight.
    auto hostileHp = [&] {
        int total = 0;
        for (int id : knownHostiles)
            if (id < std::ssize(pActors))
                total += std::max<int>(0, pActors[id].hp);
        return total;
    };
    std::string outcome;
    auto outran = [&](float gap) {
        return fmt::format("target outran the party after {} turns (actor {} at {:.0f})", swings, targetId, gap);
    };
    for (int iteration = 0; iteration < kMacroMaxIterations && outcome.empty(); iteration++) {
        if (maxTurns > 0 && swings >= maxTurns) {
            outcome = fmt::format("stopped after the {} turns asked for", swings);
            break;
        }
        if (g_fightTurnHook)
            g_fightTurnHook(swings);
        // the named target until it dies, then the nearest hostile that was in view when the macro started.
        target = nearest([&](Actor &a) { return a.id == targetId; });
        if (!target && maxTargets > 0 && targetId >= 0) {
            targetsDown++;
            if (targetsDown < maxTargets)
                target = nearest([&](Actor &a) { return knownHostiles.count(a.id) > 0 && inReach(a); });
            if (!target) {
                outcome = fmt::format("dead in {} turns", swings);
                break;
            }
        }
        if (stopWhen) {
            outcome = stopWhen();
            if (!outcome.empty())
                break;
        }
        if (!target && targetId < 0) {
            // Of the named monsters in melee reach the most wounded is struck first, as a player finishes one off.
            for (Actor &a : pActors)
                if (!a.IsNotAlive() && actorTypeName(a) == name && inReach(a) && (!target || a.hp < target->hp))
                    target = &a;
        }
        if (!target) {
            target = targetId < 0 ? nearest([&](Actor &a) { return actorTypeName(a) == name; })
                                  : nearest([&](Actor &a) { return knownHostiles.count(a.id) > 0; });
        }
        if (!target) {
            outcome = fmt::format("dead in {} turns", swings);
            break;
        }
        if (!inReach(*target)) {
            auto sameTypeInReach = [&](Actor &a) { return actorTypeName(a) == name && knownHostiles.count(a.id) > 0 && inReach(a); };
            Actor *member = nearest(sameTypeInReach);
            if (member)
                target = member;
        }
        targetId = target->id;
        if (targetId != loggedTargetId) {
            if (loggedTargetId >= 0 && loggedTargetId < std::ssize(pActors) && switchCount++ < 4) {
                Actor &left = pActors[loggedTargetId];
                const std::string why = left.IsNotAlive() || left.hp <= 0 ? "died"
                                        : actorSeen(left) ? fmt::format("is {:.0f} units away, out of reach", distance3D(left.pos, pParty->pos))
                                                          : "is out of reach";
                switches += fmt::format("; switched to {}{}: {} {}", hostileRef(*target, targetId),
                                        actorSeen(*target) ? fmt::format(" ({} hp)", target->hp) : std::string(),
                                        hostileRef(left, loggedTargetId), why);
            }
            loggedTargetId = targetId;
            MM_INFO("[ScenarioReplay] MACRO fight: target {} ai {} movement {} hostility {}", targetId,
                    std::to_underlying(target->monsterInfo.aiType), std::to_underlying(target->monsterInfo.movementType),
                    std::to_underlying(target->monsterInfo.hostilityType));
        }
        const float gap = distance3D(target->pos, pParty->pos);
        if (!hold && !inReach(*target) && gap > kChaseGiveUpDistance) {
            outcome = outran(gap);
            break;
        }
        if (hold && idlePasses >= kHoldIdleRounds * pParty->activeCharacterCount()) {
            outcome = fmt::format("the party held its ground and nothing came into reach in {} rounds (actor {} at {:.0f}) after {} turns", kHoldIdleRounds,
                                  targetId, gap, swings);
            break;
        }
        outcome = interruption(swings);
        if (!outcome.empty())
            break;

        int waited = 0;
        for (; waited < kMacroWaitTicks && !partyTurnUp() && pTurnEngine->turn_stage != TE_MOVEMENT && !target->IsNotAlive(); waited++) {
            game.tick(10);
            if (gone()) {
                outcome = goneOutcome(swings);
                break;
            }
            outcome = interruption(swings);
            if (!outcome.empty())
                break;
        }
        if (!outcome.empty())
            break;
        if (g_macroMidTurnHook)
            g_macroMidTurnHook();
        if (gone()) {
            outcome = goneOutcome(swings);
            break;
        }
        if (target->IsNotAlive())
            continue;
        if (!partyTurnUp() && pTurnEngine->turn_stage != TE_MOVEMENT) {
            outcome = fmt::format("no party turn came up after {} turns", swings);
            break;
        }
        rounds++;
        if (pTurnEngine->turn_stage == TE_MOVEMENT) {
            if (!inReach(*target) && !hold) {
                const float gapBefore = distance3D(target->pos, pParty->pos);
                turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, target->pos)), false);
                if (gone()) {
                    outcome = goneOutcome(swings);
                    break;
                }
                while (pTurnEngine->turn_stage == TE_MOVEMENT && pTurnEngine->uActionPointsLeft > 0 && !inReach(*target)) {
                    const Vec3f ahead = pParty->pos + (target->pos - pParty->pos) * std::min(1.0f, kChaseLookAhead / gapBefore);
                    if (const float wet = waterThatDrownsOnTheWayTo(ahead); wet > 0.0f) {
                        outcome = fmt::format("the target went into water the party would drown in (actor {} at {:.0f}), the party does not follow it in",
                                              targetId, distance3D(target->pos, pParty->pos));
                        break;
                    }
                    game.pressAndReleaseKey(PlatformKey::KEY_UP);
                    game.tick(10);
                    if (gone()) {
                        outcome = goneOutcome(swings);
                        break;
                    }
                    outcome = interruption(swings);
                    if (!outcome.empty())
                        break;
                }
                if (!outcome.empty())
                    break;
                const float gapAfter = distance3D(target->pos, pParty->pos);
                MM_INFO("[ScenarioReplay] MACRO fight: chase actor {}: distance {:.0f} -> {:.0f}", targetId, gapBefore, gapAfter);
                stalledPhases = gapAfter > gapBefore - 1.0f ? stalledPhases + 1 : 0;
                if (stalledPhases >= kChaseStalledPhases) {
                    outcome = outran(gapAfter);
                    break;
                }
                if (gapAfter < bestChaseGap - kChaseGainUnits) {
                    bestChaseGap = gapAfter;
                    phasesWithoutGain = 0;
                } else if (++phasesWithoutGain >= kChaseNoGainPhases) {
                    outcome = fmt::format("target keeps its distance after {} turns (actor {} at {:.0f}, no nearer than {:.0f} in {} phases) - shoot it or leave it",
                                          swings, targetId, gapAfter, bestChaseGap, kChaseNoGainPhases);
                    break;
                }
            }
            if (pTurnEngine->turn_stage == TE_MOVEMENT) {
                game.pressAndReleaseKey(PlatformKey::KEY_A);
                game.tick(10);
            }
            continue;
        }
        const int onTurn = pTurnEngine->pQueue[0].uPackedID.id();
        if (auto chosen = casts.find(pParty->pCharacters[onTurn].name); partyTurnUp() && chosen != casts.end()) {
            const std::string casterName = chosen->first;
            const int hpBeforeCast = target->hp;
            knownHostiles.insert(targetId);
            const int hostileHpBeforeCast = hostileHp();
            const SpellId spell = affordableSpellFor(pParty->pCharacters[onTurn], chosen->second);
            if (spell != chosen->second)
                castsInstead[casterName] = fmt::format("{} for want of SP for {}", magic_enum::enum_name(spellEffect(spell)),
                                                       magic_enum::enum_name(spellEffect(chosen->second)));
            // A caster with spell points for nothing he was asked to cast drinks a Magic Potion on his turn, as a player has him do.
            if (macroSpellCost(pParty->pCharacters[onTurn], spell) > pParty->pCharacters[onTurn].GetMana()) {
                if (const std::string drank = drinkMagicPotionOnTurn(game, onTurn); !drank.empty()) {
                    drinks += "; " + drank;
                    swings++;
                    idlePasses = 0;
                    MM_INFO("[ScenarioReplay] MACRO fight: turn {} {}", swings, drank);
                    continue;
                }
            }
            const std::string why = fightCast(game, onTurn, spell, targetId, inReach(*target));
            if (why.empty()) {
                // The bolt flies before it lands, and the turn engine holds the turn for as long as it is in the air.
                for (int flight = 0; flight < 20 && hostileHp() == hostileHpBeforeCast && (flight < 3 || (pTurnEngine->flags & TE_HAVE_PENDING_ACTIONS)); flight++)
                    game.tick(10);
                if (engine->_currentLoadedMapId != startMap || targetId >= std::ssize(pActors)) {
                    outcome = goneOutcome(swings);
                    break;
                }
                target = &pActors[targetId];
                const int dealt = std::max(0, hostileHpBeforeCast - hostileHp());
                castCount++;
                swings++;
                idlePasses = 0;
                spellDamage += dealt;
                damage += dealt;
                MM_INFO("[ScenarioReplay] MACRO fight: turn {} {} casts {} on actor {}: hp {} -> {}, {} damage over the fight's hostiles, status bar '{}'",
                        swings, casterName, magic_enum::enum_name(spellEffect(spell)), targetId, hpBeforeCast, target->hp, dealt,
                        engine->_statusBar->lastEvent());
                continue;
            }
            if (swingsBecause[casterName] != why)
                MM_INFO("[ScenarioReplay] MACRO fight: {} swings instead of casting: {}", casterName, why);
            swingsBecause[casterName] = why;
        }
        if (!inReach(*target)) {
            game.pressAndReleaseKey(PlatformKey::KEY_B);
            game.tick(10);
            idlePasses++;
            continue;
        }
        turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, target->pos)));
        const int hpBeforeSwing = target->hp;
        const bool swung = swingAtActor(game, targetId);
        if (!swung)
            Character::attackTargetOverride = Pid(OBJECT_Actor, targetId);  // the key press waits for its stage and strikes the same monster
        game.tick(10);
        Character::attackTargetOverride = Pid();
        if (gone()) {
            outcome = goneOutcome(swings);
            break;
        }
        idlePasses = 0;
        if (swung)
            swings++;
        damage += std::max(0, hpBeforeSwing - target->hp);
        MM_INFO("[ScenarioReplay] MACRO fight: swing {} on actor {} swung={}: hp {} -> {}", swings, targetId, swung, hpBeforeSwing, target->hp);
    }
    if (outcome.empty())
        outcome = fmt::format("stopped at the turn limit after {} turns", swings);
    // The killing swing sets hp to zero a frame before the actor's state says it is dying.
    const bool targetDead = targetId >= 0 && engine->_currentLoadedMapId == startMap && targetId < std::ssize(pActors) && (pActors[targetId].IsNotAlive() || pActors[targetId].hp <= 0);
    std::string casting;
    if (!casts.empty()) {
        casting = fmt::format("; {} casts for {} damage", castCount, spellDamage);
        for (const auto &[member, why] : swingsBecause)
            casting += fmt::format("; {} swung instead of casting: {}", member, why);
        for (const auto &[member, what] : castsInstead)
            casting += fmt::format("; {} cast {}", member, what);
    }
    return {outcome, swings, rounds, targetDead, threat, hpBefore, partyHealthByName(), damage, casting + drinks + switches};
}

// The most walks `approachToReach` makes, because a walk stops whenever a hostile or damage interrupts it.
constexpr int kApproachWalks = 4;
constexpr int kApproachHops = 24;
constexpr float kApproachFrom = 1000.0f;
constexpr float kCastApproachFrom = 2000.0f;
constexpr float kCastWaitClearance = 1000.0f;  // a monster this near reaches the party while a caster recovers, go-to stops for it at the same distance
constexpr int kFightApproachHopTicks = 32;
constexpr float kFightApproachHopShare = 0.4f;  // a monster walking toward the party at the party's own speed still ends the hop outside kApproachFrom
constexpr float kWalkUnitsPerTick = 5.0f;  // what the party walks in one game tick, measured 530 units in 110 ticks
constexpr int kApproachStalledHops = 3;  // hops in a row without ground gained before a hop walk gives up

/**
 * Whether the pointer can be put on an actor from where the party stands, by the same pick `pointMouseAtActor` makes. It reads
 * the camera of the last frame and ticks nothing.
 * @param actor                     The actor to point at.
 * @return                          True when a pick near the actor's middle, inside the game viewport, returns the actor.
 */
bool pointerReaches(const Actor &actor) {
    Vec3f center = actor.pos + Vec3f(0, 0, actor.height / 2.0f);
    Vec3f view = pCamera3D->ViewTransform(&center);
    if (view.x <= 0)
        return false;
    auto viewport = std::ranges::find(pPrimaryWindow->vButtons, "Game_Viewport", &GUIButton::id);
    if (viewport == pPrimaryWindow->vButtons.end())
        return false;
    const Pointi middle = pCamera3D->Project(view).toInt();
    const int depth = engine->config->gameplay.RangedAttackDepth.value();
    std::vector<Pointi> points = {middle};
    for (int distance = 5; distance <= 50; distance += 5)
        points.insert(points.end(), {middle - Pointi(0, distance), middle + Pointi(0, distance), middle - Pointi(distance, 0), middle + Pointi(distance, 0)});
    return std::ranges::any_of(points, [&](Pointi point) {
        return (*viewport)->Contains(point) &&
               engine->PickMouse(depth, point.x, point.y, &vis_anything_filter, &vis_face_filter).pid == Pid::actor(actor.id);
    });
}

// Turns and tilts the view to an actor, as mouse look does, and lets one frame draw it.
static void lookAt(EngineController &game, const Actor &actor) {
    Vec3f eye = pParty->pos;
    eye.z += pParty->eyeLevel;
    const float planar = std::hypot(actor.pos.x - eye.x, actor.pos.y - eye.y);
    const float aimZ = actor.pos.z + actor.height / 2.0f - eye.z;
    turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, actor.pos)));
    pParty->_viewPitch = std::clamp(static_cast<int>(std::lround(std::atan2(aimZ, planar) / (2.0f * 3.14159265f) * 2048.0f)), -300, 300);
    game.tick(1);
}

// How `approachToReach` walks for a verb. A fight walks into melee of whichever monster of the name is nearest. A cast walks no
// farther than the pointer's own depth, stops at casting distance, and keeps to the monster it set out for.
struct Approach {
    float reach;         // The distance the verb works from.
    float standOff;      // How far from the monster's edge the walk aims to stop.
    float farthest = 0;  // Past this the verb refuses instead of walking, 0 for no limit.
    bool sameTarget = false;
    int hopTicks = 0;    // The game ticks one walk may take before the party is looked at again, 0 for a whole walk.
    float clearance = 0; // The walk stops when another hostile is this near the party or a member is hit, 0 to walk on.
    bool untilAimable = false;  // A walk that has started ends only where the pointer reaches the monster.
    float hopShare = 0;  // The share of the gap beyond `reach` one hop may cover when it is more than hopTicks' worth, 0 for hops of hopTicks alone.
};

// The live hostile nearest the party other than `except`, or null.
static Actor *nearestOtherHostile(const Actor &except) {
    Actor *nearest = nullptr;
    for (Actor &actor : pActors) {
        if (actor.id == except.id || actor.IsNotAlive() || !(actor.attributes & ACTOR_HOSTILE) || !actor.ActorNearby())
            continue;
        if (!nearest || distance3D(actor.pos, pParty->pos) < distance3D(nearest->pos, pParty->pos))
            nearest = &actor;
    }
    return nearest;
}

static std::string distanceOrOutOfView(const Actor &actor, float gap) {
    return actorSeen(actor) ? fmt::format("{:.0f} units away", gap) : std::string("out of view");
}

/**
 * Walks the party up to the nearest live monster named `name` until it is within `how.reach`.
 * @param game                      The engine controller.
 * @param name                      The monster name the verb was asked for.
 * @param how                       The verb's walk-up rules.
 * @param verb                      The verb's name, for the log.
 * @return                          Empty when the monster is close enough or none is named `name`, else why the party cannot get there.
 */
static std::string approachToReach(EngineController &game, const std::string &name, const Approach &how, const char *verb) {
    int walkedToId = -1;
    int stalledHops = 0;
    std::vector<int> hpAtStart;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        hpAtStart.push_back(pParty->pCharacters[i].GetHealth());
    const int walks = how.hopTicks ? kApproachHops : kApproachWalks;
    for (int walk = 0; walk < walks; walk++) {
        Actor *target = nearestLiveActorNamed(name);
        if (!target || (distance3D(target->pos, pParty->pos) <= how.reach && walkedToId < 0))
            return {};
        const float gapBefore = distance3D(target->pos, pParty->pos);
        if (how.sameTarget && walkedToId >= 0 && target->id != walkedToId)
            return fmt::format("the {} the party walked up to is gone, and the next one is {}", name, distanceOrOutOfView(*target, gapBefore));
        if (how.farthest > 0 && gapBefore > how.farthest)
            return fmt::format("the nearest {} is {}, and the party walks up to one within {:.0f}", name, distanceOrOutOfView(*target, gapBefore),
                               how.farthest);
        if (how.clearance > 0 || (how.hopShare > 0 && walkedToId >= 0)) {
            for (int i = 0; i < pParty->activeCharacterCount(); i++) {
                const Character &c = pParty->pCharacters[i];
                if (c.GetHealth() < hpAtStart[i] && how.hopShare > 0 && gapBefore <= kChaseGiveUpDistance)
                    return {};  // the fight starts where the party was hit, its own movement phase closes a gap this size
                if (c.GetHealth() < hpAtStart[i])
                    return fmt::format("the walk-up stopped on a hit, {} lost {} hp, and {} is still {}", c.name,
                                       hpAtStart[i] - c.GetHealth(), name, distanceOrOutOfView(*target, gapBefore));
            }
            const Actor *other = how.clearance > 0 ? nearestOtherHostile(*target) : nullptr;
            if (other && distance3D(other->pos, pParty->pos) - other->radius <= how.clearance)
                return fmt::format("{} is {} and {} stands {} the party, the party does not walk past it", name,
                                   distanceOrOutOfView(*target, gapBefore), hostileRef(*other, actorIndexOf(other)),
                                   actorSeen(*other) ? fmt::format("{:.0f} units from", distance3D(other->pos, pParty->pos))
                                                     : std::string("close to"));
        }
        walkedToId = target->id;
        const Vec3f toTarget = (target->pos - pParty->pos) / gapBefore;
        const Vec3f goal = target->pos - toTarget * (target->radius + how.standOff);
        if (const float wet = waterThatDrownsOnTheWayTo(goal); wet > 0.0f)
            return fmt::format("{} is {} over {:.0f} units of water the party would drown in, the party does not walk in. "
                               "Shoot it or cast at it from here, or wait for it on dry ground", name, distanceOrOutOfView(*target, gapBefore), wet);
        MM_INFO("[ScenarioReplay] MACRO {}: {} is {:.0f} away, walking to ({:.0f},{:.0f},{:.0f})", verb, name, gapBefore, goal.x, goal.y, goal.z);
        ReplayContext ctx;
        std::string goGap;
        ScenarioStep go = goToPointStep(goal, 120.0f);
        if (how.hopTicks)
            go.fields["max_game_ticks"] = std::to_string(std::max(how.hopTicks, static_cast<int>((gapBefore - how.reach) * how.hopShare / kWalkUnitsPerTick)));
        const bool arrived = execGoTo(game, go, ctx, &goGap);
        target = nearestLiveActorNamed(name);
        if (!target)
            return {};
        const float gapAfter = distance3D(target->pos, pParty->pos);
        if (gapAfter <= how.reach) {
            if (!how.untilAimable)
                return {};
            lookAt(game, *target);
            target = nearestLiveActorNamed(name);
            if (!target || pointerReaches(*target))
                return {};
        }
        const bool noGround = (!arrived || how.hopTicks) && gapAfter > gapBefore - 1.0f;
        stalledHops = noGround ? stalledHops + 1 : 0;
        if (noGround && (how.hopShare == 0 || stalledHops >= kApproachStalledHops))
            return fmt::format("cannot walk to {}, {}: {}", name, distanceOrOutOfView(*target, gapAfter),
                               goGap.empty() ? "the walk made no ground" : goGap);
    }
    Actor *target = nearestLiveActorNamed(name);
    return target ? fmt::format("cannot get within reach of {}, {} after {} walks", name,
                                distanceOrOutOfView(*target, distance3D(target->pos, pParty->pos)), walks)
                  : std::string();
}

// A monster this far above or below the party's feet is on another level when no walk leads under it.
constexpr float kOtherLevelGap = 256.0f;

static Character *memberNamed(std::string_view name);
static std::optional<SpellId> spellNamed(const std::string &value);
static std::string notASpellName(const std::string &value);

/**
 * a fight cannot reach a monster on another floor of the map, and the chase toward it only burns game time.
 * @param name                      The monster name the fight was asked for.
 * @return                          The refusal, or "" when the nearest monster of that name can be fought.
 */
static std::string otherLevelRefusal(const std::string &name) {
    const Actor *target = nearestLiveActorNamed(name);
    if (!target)
        return {};
    const float dz = target->pos.z - pParty->pos.z;
    if (distance3D(target->pos, pParty->pos) - target->radius <= kReflexMeleeReach || std::abs(dz) <= kOtherLevelGap)
        return {};
    const Vec3f under(target->pos.x, target->pos.y, floorUnderPoint(target->pos + Vec3f(0, 0, 32.0f)));
    const navmesh::Path path = navmesh::findPathSwimming(pParty->pos, under);
    MM_INFO("[ScenarioReplay] MACRO fight: {} is {:.0f} units {}, floor under it at {:.0f}, walk found {} length {:.0f}", name, std::abs(dz),
            dz < 0 ? "below" : "above", under.z, path.found, path.length);
    if (path.found && path.length <= kChaseGiveUpDistance)
        return {};  // a flyer over ground the fight's chase can walk to comes down to it
    return fmt::format("{} is on another level, {:.0f} units {}, not reachable from here", name, std::abs(dz), dz < 0 ? "below" : "above");
}

std::pair<int, std::string> lowestMemberPercent() {
    int lowest = 100;
    std::string who;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        int pct = c.GetMaxHealth() > 0 ? c.GetHealth() * 100 / c.GetMaxHealth() : 0;
        if (pct < lowest) {
            lowest = pct;
            who = c.name;
        }
    }
    return {lowest, who};
}

/**
 * Reads `casts`, an object of member to spell as in {"Devlin Arcanus": "SPELL_FIRE_FIRE_BOLT"}.
 * @param step                      A fight or shoot step.
 * @param[out] casts                The spell each named member casts on their turn, keyed by the member's stored name.
 * @return                          "" when the field is absent or read, else why it is refused.
 */
static std::string castsOfStep(const ScenarioStep &step, std::map<std::string, SpellId> *casts) {
    auto castsIt = step.fields.find("casts");
    if (castsIt == step.fields.end() || castsIt->second.empty())
        return {};
    Json asked = Json::parse(castsIt->second, nullptr, false);
    if (!asked.is_object())
        return "'casts' is not an object of member to spell, as in {\"Devlin Arcanus\": \"SPELL_FIRE_FIRE_BOLT\"}";
    for (const auto &[memberName, spellName] : asked.items()) {
        const Character *member = memberNamed(memberName);
        auto spell = spellNamed(spellName.is_string() ? spellName.get<std::string>() : std::string());
        if (!member)
            return fmt::format("no party member named '{}' in 'casts'", memberName);
        if (!spell)
            return fmt::format("{} in 'casts': {}", spellName.dump(), notASpellName(spellName.is_string() ? spellName.get<std::string>() : std::string()));
        if (!spellAimsAtMonster(*spell))
            return fmt::format("{} in 'casts' is {}, not a spell that casts at a monster", spellName.dump(), magic_enum::enum_name(spellEffect(*spell)));
        if (!member->knowsSpell(*spell))
            return fmt::format("{} in 'casts': {} has not learned it. The situation lists each member's spells.", spellName.dump(), member->name);
        (*casts)[member->name] = *spell;
    }
    return {};
}

// `hold: true` on a fight or shoot step: the party does not walk up to the target and does not chase it.
static bool holdsItsGround(const ScenarioStep &step) {
    auto it = step.fields.find("hold");
    return it != step.fields.end() && (it->second == "true" || it->second == "1");
}

bool execMacroFight(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto nameIt = step.fields.find("target");
    std::string name = nameIt != step.fields.end() ? nameIt->second : "";
    if (name.empty()) {
        *gapReason = "macro-fight has no target.";
        return false;
    }
    auto refuse = [&](const std::string &why) {
        g_lastMacroName = "macro-fight";
        g_lastMacroConsequence = "refused: " + why;
        *gapReason = "macro-fight refused: " + why;
        return false;
    };
    std::map<std::string, SpellId> casts;
    if (const std::string why = castsOfStep(step, &casts); !why.empty())
        return refuse(why);
    const bool hold = holdsItsGround(step);
    if (const std::string level = otherLevelRefusal(name); !level.empty() && !hold)
        return refuse(level);
    // Within kApproachFrom the chase in the fight's own movement phase closes the gap. The walk can end turn-based mode,
    // and the turn-based step below turns it on again.
    const Json hpBeforeTheWalk = partyHealthByName();
    const std::string blocked = hold ? std::string()
                                     : approachToReach(game, name, {kApproachFrom, 250.0f, 0, false, kFightApproachHopTicks, 0, false, kFightApproachHopShare}, "fight");
    if (!blocked.empty()) {
        *gapReason = fmt::format("macro-fight refused: {}; party hp lost on the walk {}; members: {}", blocked,
                                 sumHp(hpBeforeTheWalk) - sumHp(partyHealthByName()), membersHpLine());
        return false;
    }
    ScenarioStep on{"turn-based", {{"do", "turn-based"}, {"mode", "on"}}};
    if (!execTurnBased(game, on, gapReason))
        return false;
    std::function<std::string()> stopWhen;
    if (auto floorIt = step.fields.find("hp_floor"); floorIt != step.fields.end() && !floorIt->second.empty()) {
        const int hpFloor = scenarioInt(floorIt->second);
        stopWhen = [hpFloor]() -> std::string {
            auto [pct, who] = lowestMemberPercent();
            return pct < hpFloor ? fmt::format("hp floor {}% ({} at {}%)", hpFloor, who, pct) : "";
        };
    }
    MacroFightResult fight = macroFight(game, name, -1, 0, stopWhen, casts, turnsAsked(step), hold);
    fight.hpBefore = hpBeforeTheWalk;  // the hits taken on the walk up are part of what the verb cost
    MM_INFO("[ScenarioReplay] MACRO consequence=fight: target {} {}{}", name, fight.outcome, fight.casting);
    reportFight("h1", name, fight);
    g_lastFightOutcome = fight.outcome;
    g_lastMacroName = "macro-fight";
    g_lastMacroConsequence = macroConsequence(fight);
    return true;
}

static bool memberCanShoot(Character &c) {
    return static_cast<bool>(c.inventory.entry(ITEM_SLOT_BOW));
}

static bool anyMemberCanShoot() {
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        if (memberCanShoot(pParty->pCharacters[i]))
            return true;
    return false;
}

static std::string membersWithoutBow() {
    std::string names;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        if (!memberCanShoot(pParty->pCharacters[i]))
            names += fmt::format("{}{}", names.empty() ? "" : ", ", pParty->pCharacters[i].name);
    return names;
}

// The engine's own pick radius (`FindClosestActor(5120, ...)`), how far the bow macros look for their named target.
constexpr int kMacroTargetRange = 5120;

// The hostiles a bow macro starts with: the ones in event range, plus every live actor named `name` within kMacroTargetRange,
// because a bow target sits past the range that raises an event.
static std::set<int> hostilesForBowMacro(const std::string &name) {
    std::set<int> ids = currentInRangeHostiles();
    for (Actor &actor : pActors)
        if (!actor.IsNotAlive() && actorTypeName(actor) == name && distance3D(actor.pos, pParty->pos) <= kMacroTargetRange)
            ids.insert(actor.id);
    return ids;
}

// How far an arrow flies. Measured with a bow against a stationary dummy: hits at 2900 units, none at 3000.
constexpr float kBowRange = 2900.0f;

// The refusal when the nearest live actor named `name` stands past an arrow's flight, else empty.
static std::string outOfBowRange(const std::string &name) {
    const Actor *nearest = nearestLiveActorNamed(name);
    if (!nearest)
        return {};
    const float gap = distance3D(nearest->pos, pParty->pos) - nearest->radius;
    if (gap <= kBowRange)
        return {};
    return fmt::format("macro-shoot: {} is out of range, {} and an arrow flies {:.0f}.", name,
                       actorSeen(*nearest) ? fmt::format("{:.0f} units away", gap) : std::string("out of view"), kBowRange);
}

// The nearest live hostile of `name` among `knownHostiles`, or null.
static Actor *nearestHostileNamed(const std::string &name, const std::set<int> &knownHostiles) {
    Actor *best = nullptr;
    for (int id : knownHostiles) {
        Actor &actor = pActors[id];
        if (actor.IsNotAlive() || actorTypeName(actor) != name)
            continue;
        if (!best || distance3D(actor.pos, pParty->pos) < distance3D(best->pos, pParty->pos))
            best = &actor;
    }
    return best;
}

// An arrow or a bolt hits the first actor it meets, and a hit on a friendly turns it and every peasant of its faction hostile.
constexpr float kShotWidth = 60.0f;

/**
 * @param target                    The actor a shot from the party is aimed at.
 * @return                          The name of the nearest actor friendly to the party that stands in the path of the shot,
 *                                  or "" when the path is free.
 */
static std::string friendlyInLineOfFire(const Actor &target) {
    const Vec3f from = pParty->pos + Vec3f(0, 0, pParty->eyeLevel);
    const Vec3f to = target.pos + Vec3f(0, 0, target.height / 2.0f);
    const Vec3f path = to - from;
    const float pathLength2 = dot(path, path);
    std::string name;
    float nearestAlong = 1.0f;
    for (Actor &actor : pActors) {
        if (actor.IsNotAlive() || actor.id == target.id || actor.GetActorsRelation(nullptr) != HOSTILITY_FRIENDLY)
            continue;
        const Vec3f center = actor.pos + Vec3f(0, 0, actor.height / 2.0f);
        const float along = pathLength2 > 0.0f ? dot(center - from, path) / pathLength2 : 2.0f;
        if (along < 0.0f || along >= nearestAlong)
            continue;
        const Vec3f off = center - (from + path * along);
        if (std::sqrt(dot(off, off)) < actor.radius + kShotWidth) {
            nearestAlong = along;
            name = actorTypeName(actor);
        }
    }
    return name;
}

// the executor's shoot macro. Each party turn the queue head shoots the target when it carries a bow and passes
// when it does not. A target that comes into melee reach is finished by macroFight, the loop macro-fight runs.
static MacroFightResult macroShoot(EngineController &game, const std::string &name, int maxTurns, const std::map<std::string, SpellId> &casts, bool hold) {
    observeEvents();
    size_t eventsBefore = g_pendingEvents.size();
    std::set<int> knownHostiles = hostilesForBowMacro(name);
    const Json threat = threatOf(knownHostiles);
    const Json hpBefore = partyHealthByName();
    auto interruption = [&](int shots) {
        joinSameTypeArrivals(eventsBefore, name, knownHostiles);
        return macroInterruption(eventsBefore, knownHostiles, shots, MacroStops::kHostileAndHarm);
    };

    int shots = 0;
    int casting = 0;
    int damage = 0;
    int rounds = 0;
    int targetId = -1;
    const MapId startMap = engine->_currentLoadedMapId;  // A map change rebuilds the actor list under a held pointer.
    std::string outcome;
    for (int iteration = 0; iteration < kMacroMaxIterations && outcome.empty(); iteration++) {
        if (maxTurns > 0 && shots >= maxTurns) {
            outcome = fmt::format("stopped after the {} turns asked for", shots);
            break;
        }
        if (!anyMemberCanShoot()) {
            outcome = fmt::format("no bow equipped: {}", membersWithoutBow());
            break;
        }
        Actor *target = nearestHostileNamed(name, knownHostiles);
        if (!target) {
            outcome = fmt::format("dead in {} turns", shots);
            break;
        }
        targetId = target->id;
        if (std::string far = outOfBowRange(name); !far.empty()) {
            outcome = fmt::format("out of range after {} turns: {}", shots, far);
            break;
        }
        if (distance3D(target->pos, pParty->pos) - target->radius <= kReflexMeleeReach) {
            MacroFightResult fight = macroFight(game, name, targetId, 0, {}, casts, maxTurns > 0 ? std::max(1, maxTurns - shots) : 0, hold);
            fight.outcome = fmt::format("target in melee reach, switched to swing: {}", fight.outcome);
            return fight;
        }
        outcome = interruption(shots);
        if (!outcome.empty())
            break;

        int waited = 0;
        for (; waited < kMacroWaitTicks && !partyTurnUp() && pTurnEngine->turn_stage != TE_MOVEMENT; waited++) {
            game.tick(10);
            outcome = interruption(shots);
            if (!outcome.empty())
                break;
        }
        if (g_macroMidTurnHook)
            g_macroMidTurnHook();
        if (!outcome.empty())
            break;
        if (engine->_currentLoadedMapId != startMap || !isLiveActor(target)) {
            outcome = fmt::format("target gone after {} turns (the map changed or the monster was removed)", shots);
            break;
        }
        if (!partyTurnUp() && pTurnEngine->turn_stage != TE_MOVEMENT) {
            outcome = fmt::format("no party turn came up after {} turns", shots);
            break;
        }
        if (pTurnEngine->turn_stage == TE_MOVEMENT) {
            game.pressAndReleaseKey(PlatformKey::KEY_A);
            game.tick(10);
            continue;
        }
        rounds++;
        // A member with a spell in `casts` casts it on his turn, as in a fight, and the others shoot.
        if (const int onTurn = pTurnEngine->pQueue[0].uPackedID.id(); partyTurnUp() && casts.contains(pParty->pCharacters[onTurn].name)) {
            const int hpBeforeCast = target->hp;
            const SpellId spell = affordableSpellFor(pParty->pCharacters[onTurn], casts.at(pParty->pCharacters[onTurn].name));
            if (fightCast(game, onTurn, spell, targetId, false).empty()) {
                // The bolt flies before it lands, and the turn engine holds the turn for as long as it is in the air.
                for (int flight = 0; flight < 20 && targetId < std::ssize(pActors) && pActors[targetId].hp == hpBeforeCast && (flight < 3 || (pTurnEngine->flags & TE_HAVE_PENDING_ACTIONS)); flight++)
                    game.tick(10);
                if (engine->_currentLoadedMapId != startMap) {
                    outcome = fmt::format("target gone after {} turns (the map changed)", shots);
                    break;
                }
                shots++;
                casting++;
                damage += std::max(0, hpBeforeCast - pActors[targetId].hp);
                continue;
            }
        }
        if (!pParty->hasActiveCharacter() || !memberCanShoot(pParty->activeCharacter())) {
            game.pressAndReleaseKey(PlatformKey::KEY_B);
            game.tick(10);
            continue;
        }
        if (std::string friendly = friendlyInLineOfFire(*target); !friendly.empty()) {
            outcome = fmt::format("refused: friendly {} in the line of fire", friendly);
            break;
        }
        turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, target->pos)));
        aimBowPitchAt(*target);
        const int hpBeforeShot = target->hp;
        const bool shot = swingAtActor(game, targetId);
        game.tick(10);
        if (engine->_currentLoadedMapId != startMap || !isLiveActor(target)) {
            outcome = fmt::format("target gone after {} turns (the map changed or the monster was removed)", shots);
            break;
        }
        if (shot)
            shots++;
        damage += std::max(0, hpBeforeShot - target->hp);
        MM_INFO("[ScenarioReplay] MACRO shoot: shot {} on actor {} shot={}: hp {} -> {}", shots, targetId, shot, hpBeforeShot, target->hp);
    }
    if (outcome.empty())
        outcome = fmt::format("stopped at the turn limit after {} turns", shots);
    const bool targetDead = targetId >= 0 && engine->_currentLoadedMapId == startMap && targetId < std::ssize(pActors) && pActors[targetId].IsNotAlive();
    return {outcome, shots, rounds, targetDead, threat, hpBefore, partyHealthByName(), damage, casting ? fmt::format("; {} of the turns were casts", casting) : std::string()};
}

// An arrow flies straight and dies on the first terrain it meets, so a party standing behind a ridge from its target shoots
// the hillside. Outdoors, walks to the nearest dry point within kShootRepositionRadius of the party where the line to the
// named target is clear. Does nothing when the line is clear already or no such point exists.
constexpr float kShootRepositionRadius = 1800.0f;
static void repositionForClearShot(EngineController &game, const std::string &name) {
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR || !pOutdoor)
        return;
    Actor *target = nearestHostileNamed(name, hostilesForBowMacro(name));
    if (!target || !pParty->hasActiveCharacter())
        return;
    const Vec3f aim = target->pos + Vec3f(0, 0, target->height / 2.0f);
    auto lineClear = [&](const Vec3f &from) { return arrowLineClear(from, aim); };
    if (distance3D(target->pos, pParty->pos) - target->radius <= kReflexMeleeReach || lineClear(pParty->pos))
        return;
    const int partyComp = componentAt(pParty->pos);
    float bestD = 1e30f;
    Vec3f goal = pParty->pos;
    constexpr float kStep = 150.0f;
    for (int i = 0; -kShootRepositionRadius + i * kStep <= kShootRepositionRadius; i++) {
        const float dx = -kShootRepositionRadius + i * kStep;
        for (int j = 0; -kShootRepositionRadius + j * kStep <= kShootRepositionRadius; j++) {
            const float dy = -kShootRepositionRadius + j * kStep;
            if (std::hypot(dx, dy) > kShootRepositionRadius)
                continue;
            navmesh::SnapResult s = navmesh::snapToMesh(Vec3f(pParty->pos.x + dx, pParty->pos.y + dy, pParty->pos.z));
            if (!s.onMesh || pOutdoor->pTerrain.isWaterByPos(s.point) || componentAt(s.point) != partyComp)
                continue;
            if (distance3D(target->pos, s.point) - target->radius > kMacroTargetRange - 200.0f || !lineClear(s.point))
                continue;
            const float d = distance3D(s.point, pParty->pos);
            if (d < bestD) {
                bestD = d;
                goal = s.point;
            }
        }
    }
    MM_INFO("[ScenarioReplay] MACRO shoot: line to '{}' is blocked by terrain, clear-shot point {}", name,
            bestD < 1e29f ? fmt::format("({:.0f},{:.0f},{:.0f}) {:.0f} away", goal.x, goal.y, goal.z, bestD) : std::string("NONE"));
    if (bestD < 1e29f) {
        ReplayContext ctx;
        std::string goGap;
        execGoTo(game, goToPointStep(goal, 120.0f), ctx, &goGap);
    }
}

bool execMacroShoot(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto nameIt = step.fields.find("target");
    std::string name = nameIt != step.fields.end() ? nameIt->second : "";
    if (name.empty()) {
        *gapReason = "macro-shoot has no target.";
        return false;
    }
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        // An arrow aimed through a floor or wall hits it, so a target with no line of sight takes no shot and costs no turn.
        Actor *target = nearestHostileNamed(name, hostilesForBowMacro(name));
        if (target && distance3D(target->pos, pParty->pos) - target->radius > kReflexMeleeReach &&
            !Check_LineOfSight(target->pos + Vec3f(0, 0, target->height / 2.0f), pParty->pos + Vec3f(0, 0, pParty->height / 3.0f))) {
            *gapReason = fmt::format("macro-shoot: no line of sight to {}, an arrow would hit the level geometry.", name);
            return false;
        }
    }
    if (std::string far = outOfBowRange(name); !far.empty()) {
        *gapReason = far;
        return false;
    }
    std::map<std::string, SpellId> casts;
    if (const std::string why = castsOfStep(step, &casts); !why.empty()) {
        *gapReason = "macro-shoot refused: " + why;
        return false;
    }
    const bool hold = holdsItsGround(step);
    if (!hold)
        repositionForClearShot(game, name);
    if (Actor *aimed = nearestHostileNamed(name, hostilesForBowMacro(name))) {
        if (std::string friendly = friendlyInLineOfFire(*aimed); !friendly.empty()) {
            *gapReason = fmt::format("macro-shoot: friendly {} in the line of fire, nothing was shot.", friendly);
            return false;
        }
    }
    ScenarioStep on{"turn-based", {{"do", "turn-based"}, {"mode", "on"}}};
    if (!execTurnBased(game, on, gapReason))
        return false;
    MacroFightResult fight = macroShoot(game, name, turnsAsked(step), casts, hold);
    MM_INFO("[ScenarioReplay] MACRO consequence=shoot: target {} {}", name, fight.outcome);
    reportFight("h1", name, fight);
    g_lastFightOutcome = fight.outcome;
    g_lastMacroName = "macro-shoot";
    g_lastMacroConsequence = macroConsequence(fight);
    return true;
}

// a keep-distance party turn walks at most this many forward presses, each 26 action points, so the walk stays
// within one movement phase.
constexpr int kKeepDistancePresses = 2;

// the executor's keep-distance macro, one party turn. The party turns away from the target, walks back with forward
// presses, then ends the movement phase. The consequence line states the planar distance before and after the turn.
bool execMacroKeepDistance(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto nameIt = step.fields.find("target");
    std::string name = nameIt != step.fields.end() ? nameIt->second : "";
    if (name.empty()) {
        *gapReason = "macro-keep-distance has no target.";
        return false;
    }
    ScenarioStep on{"turn-based", {{"do", "turn-based"}, {"mode", "on"}}};
    if (!execTurnBased(game, on, gapReason))
        return false;

    observeEvents();
    size_t eventsBefore = g_pendingEvents.size();
    std::set<int> knownHostiles = hostilesForBowMacro(name);
    Actor *target = nearestHostileNamed(name, knownHostiles);
    if (!target) {
        MM_INFO("[ScenarioReplay] MACRO consequence=keep_distance: no hostile named {} in view", name);
        g_lastMacroName = "keep_distance";
        g_lastMacroConsequence = fmt::format("no hostile named {} in view", name);
        return true;
    }
    const float startDist = planarDistance(pParty->pos, target->pos);
    // The movement phase comes after every monster has had its turn, and one in melee reach uses it to strike.
    if (playersParty() && distance3D(target->pos, pParty->pos) - target->radius <= kReflexMeleeReach) {
        g_lastMacroName = "keep_distance";
        g_lastMacroConsequence = fmt::format("refused before any time passed: {} is in melee reach, {}. It strikes before the party's movement "
                                             "phase comes, so the party cannot step away from it unhurt. Fight it, or macro-retreat", name,
                                             actorSeen(*target) ? fmt::format("{:.0f} units away", startDist) : std::string("close by"));
        MM_INFO("[ScenarioReplay] MACRO consequence=keep_distance: {}", g_lastMacroConsequence);
        return true;
    }
    std::string outcome;
    for (int waited = 0; waited < kMacroWaitTicks && pTurnEngine->turn_stage != TE_MOVEMENT; waited++) {
        if (pTurnEngine->turn_stage == TE_ATTACK)
            game.pressAndReleaseKey(PlatformKey::KEY_B);
        game.tick(10);
        outcome = macroInterruption(eventsBefore, knownHostiles, 0, MacroStops::kHostileAndHarm);
        if (!outcome.empty())
            break;
    }
    if (outcome.empty() && pTurnEngine->turn_stage != TE_MOVEMENT)
        outcome = "no movement phase came up";
    if (outcome.empty()) {
        const Vec3f turnStart = pParty->pos;
        turnTowardsYaw(game, yawToGame(yawToward(target->pos, pParty->pos)), false);
        for (int press = 0; press < kKeepDistancePresses && pTurnEngine->turn_stage == TE_MOVEMENT && pTurnEngine->uActionPointsLeft > 0;
             press++) {
            game.pressAndReleaseKey(PlatformKey::KEY_UP);
            game.tick(10);
            outcome = macroInterruption(eventsBefore, knownHostiles, 0, MacroStops::kHostileAndHarm);
            if (!outcome.empty())
                break;
        }
        if (outcome.empty() && pTurnEngine->turn_stage == TE_MOVEMENT) {
            game.pressAndReleaseKey(PlatformKey::KEY_A);
            game.tick(10);
        }
        if (outcome.empty() && planarDistance(pParty->pos, turnStart) < 1.0f)
            outcome = "backed into wall";
    }
    const std::string note = outcome.empty() ? "" : "; " + outcome;
    // the consequence also reaches the situation, as every other macro's does.
    g_lastMacroName = "keep_distance";
    g_lastMacroConsequence = fmt::format("target {} distance {:.0f} -> {:.0f}{}", name, startDist, planarDistance(pParty->pos, target->pos), note);
    MM_INFO("[ScenarioReplay] MACRO consequence=keep_distance: {}", g_lastMacroConsequence);
    return true;
}

// the executor's retreat macro. An indoor map's escape route is its nearest entrance, the rows the threat card
// reads. Otherwise the step carries the plan's last reached waypoint as `x`, `y` and `waypoint` (its plan step).
constexpr float kRetreatArriveDist = 200.0f;  // planar distance from the destination that counts as reached
constexpr int kRetreatStalledTurns = 2;  // party turns without movement before the way counts as blocked

// The destination, and the phrase the consequence line starts with once the party gets there.
static bool retreatDestination(const ScenarioStep &step, Vec3f *where, std::string *arrived, std::optional<EntranceInfo> *door) {
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR) {
        const EntranceInfo *best = nullptr;
        for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr))
            if (!best || planarDistance(e.centroid, pParty->pos) < planarDistance(best->centroid, pParty->pos))
                best = &e;
        if (best) {
            *where = best->centroid;
            *door = *best;
            *arrived = fmt::format("reached exit {}", best->houseName);
            return true;
        }
    }
    auto waypoint = step.fields.find("waypoint");
    if (waypoint == step.fields.end())
        return false;
    *where = Vec3f(std::stof(step.fields.at("x")), std::stof(step.fields.at("y")), 0.0f);
    *arrived = fmt::format("no exit on card, back to waypoint {}", waypoint->second);
    return true;
}

/**
 * Whether the party has reached a retreat's exit: enter-door's reach for an indoor exit, planar distance for an outdoor waypoint.
 * @param exit                          The retreat's exit, or the waypoint outdoors.
 * @param door                          The indoor exit's entrance, empty outdoors.
 * @return                              Whether the party is close enough to the exit to end the retreat.
 */
static bool retreatReached(const Vec3f &exit, const std::optional<EntranceInfo> &door) {
    if (door)
        return reachToEntranceFace(*door) <= engine->config->gameplay.KeyboardInteractionDepth.value();
    return planarDistance(pParty->pos, exit) <= kRetreatArriveDist;
}

constexpr float kRetreatClearOfPack = 1500.0f;  // a run ends once the nearest hostile is this far behind
constexpr int kRetreatRunTicks = 64;  // the game ticks the party runs before the retreat looks at it again
constexpr int kRetreatRuns = 80;
constexpr int kRetreatStalledRuns = 3;

// The party as a retreat found it, which its result line is read against.
struct RetreatStart {
    Json hp = partyHealthByName();
    int gold = pParty->GetGold();
    MapId map = engine->_currentLoadedMapId;
    int deaths = partyDeathCount();
};

// Each member's hit points since the retreat started and who is down, then the party's death, the map and the gold when they changed.
static std::string retreatCost(const RetreatStart &start) {
    std::string hp, down;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        hp += fmt::format("{}{} {} -> {}", i ? ", " : "", c.name, start.hp.value(c.name, 0), c.GetHealth());
        if (!c.CanAct())
            down += (down.empty() ? "" : ", ") + c.name;
    }
    std::string line = fmt::format("hp {}; down: {}", hp, down.empty() ? "nobody" : down);
    if (partyDeathCount() != start.deaths)
        line += "; the whole party fell and the game brought it back to life";
    if (engine->_currentLoadedMapId != start.map)
        line += fmt::format("; map {} -> {}", pMapTable->pInfos[start.map].name, pMapTable->pInfos[engine->_currentLoadedMapId].name);
    if (pParty->GetGold() != start.gold)
        line += fmt::format("; gold {} -> {}", start.gold, pParty->GetGold());
    return line;
}

// The distance from the party to an actor's edge, negative while the party stands inside its radius.
static float edgeGap(const Actor &actor) {
    return distance3D(actor.pos, pParty->pos) - actor.radius;
}

// The nearest live hostile, or nullptr when the map holds none.
static const Actor *nearestLiveHostile() {
    const Actor *nearest = nullptr;
    for (Actor &actor : pActors) {
        if (actor.IsNotAlive() || !(actor.attributes & ACTOR_HOSTILE))
            continue;
        if (!nearest || edgeGap(actor) < edgeGap(*nearest))
            nearest = &actor;
    }
    return nearest;
}

// The distance from the party to the nearest live hostile's edge, -1 when the map holds none.
static float nearestHostileGap() {
    const Actor *nearest = nearestLiveHostile();
    return nearest ? edgeGap(*nearest) : -1.0f;
}

// The nearest live hostile's distance for a log line, out of view while the party cannot see that hostile.
static std::string nearestHostileDistance() {
    const Actor *nearest = nearestLiveHostile();
    return nearest && !actorSeen(*nearest) ? std::string("out of view") : fmt::format("{:.0f} units away", nearestHostileGap());
}

static bool retreatDone(const std::string &outcome, const RetreatStart &start) {
    g_lastRetreatOutcome = outcome;
    MM_INFO("[ScenarioReplay] MACRO consequence=retreat: {}", outcome);
    g_lastMacroName = "macro-retreat";
    g_lastMacroConsequence = fmt::format("{}; {}; members: {}", outcome, retreatCost(start), membersHpLine());
    return true;
}

// In turn-based mode the party moves a few steps a round while every monster in reach strikes, so with a monster in
// melee reach the party leaves turn-based mode and runs, the monsters of a pack being slower than a running party.
static std::string runFromThePack(EngineController &game, const Vec3f &exit, const std::optional<EntranceInfo> &door,
                                  const std::string &arrived, const RetreatStart &start) {
    std::string gap;
    ScenarioStep off{"turn-based", {{"do", "turn-based"}, {"mode", "off"}}};
    // The engine leaves turn-based mode on the party's turn only.
    if (!execTurnBased(game, off, &gap) && (!waitForPartyTurn(game).empty() || !execTurnBased(game, off, &gap)))
        return "the party cannot leave turn-based mode to run, " + gap;
    const bool autoFightBefore = std::exchange(g_disableAutoFight, true);
    ReplayContext ctx;
    ScenarioStep run = goToPointStep(exit, kRetreatArriveDist);
    run.fields["max_game_ticks"] = std::to_string(kRetreatRunTicks);
    const std::string startDistance = nearestHostileDistance();
    float bestLeft = planarDistance(pParty->pos, exit);
    int stalled = 0;
    std::string outcome;
    for (int runs = 0; runs < kRetreatRuns && outcome.empty(); runs++) {
        execGoTo(game, run, ctx, &gap);
        landPendingMapChange(game);
        const float left = planarDistance(pParty->pos, exit);
        const float hostileGap = nearestHostileGap();
        const std::string hostileDistance = nearestHostileDistance();
        stalled = left > bestLeft - 1.0f ? stalled + 1 : 0;
        bestLeft = std::min(bestLeft, left);
        if (g_retreatTurnHook)
            g_retreatTurnHook(runs + 1);
        if (partyDeathCount() != start.deaths)
            outcome = "party dead on the run";
        else if (engine->_currentLoadedMapId != start.map)
            outcome = "ran off the map";
        else if (retreatReached(exit, door))
            outcome = fmt::format("{} at a run, out of turn-based mode", arrived);
        else if (!nearestLiveHostile() || hostileGap > kRetreatClearOfPack)
            outcome = fmt::format("ran clear of the pack, out of turn-based mode: the nearest hostile was {} and is {} now", startDistance,
                                  hostileDistance);
        else if (stalled >= kRetreatStalledRuns)
            outcome = fmt::format("the run made no ground {:.0f} units from the exit, the nearest hostile is {}: {}", left, hostileDistance, gap);
    }
    g_disableAutoFight = autoFightBefore;
    return outcome.empty() ? fmt::format("still running after {} game ticks, the nearest hostile is {}", kRetreatRuns * kRetreatRunTicks,
                                         nearestHostileDistance())
                           : outcome;
}

// With a monster in melee reach the party runs in real time. Otherwise each party turn turns the party toward the exit with
// keyboard turns (they cost no action points), walks with forward presses (26 action points each), then ends the movement
// phase the way the fight macro does.
bool execMacroRetreat(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    const RetreatStart start;
    Vec3f exit;
    std::string arrived;
    std::optional<EntranceInfo> door;
    if (!retreatDestination(step, &exit, &arrived, &door))
        return retreatDone("refused before any turn: no exit on card and no waypoint behind this leg, give 'waypoint' with 'x' and 'y'", start);
    if (const Actor *hostile = nearestLiveHostile(); hostile && edgeGap(*hostile) <= kReflexMeleeReach)
        return retreatDone(runFromThePack(game, exit, door, arrived, start), start);

    ScenarioStep on{"turn-based", {{"do", "turn-based"}, {"mode", "on"}}};
    if (!execTurnBased(game, on, gapReason))
        return false;

    observeEvents();
    size_t eventsBefore = g_pendingEvents.size();  // only events that arrive after the macro starts stop it
    std::set<int> knownHostiles = currentInRangeHostiles();
    const int deathsAtStart = partyDeathCount();
    int turns = 0;
    int stalled = 0;
    std::string outcome;
    for (int iteration = 0; iteration < kMacroMaxIterations && outcome.empty(); iteration++) {
        if (partyDeathCount() != deathsAtStart) {
            outcome = fmt::format("party dead after {} turns", turns);
            break;
        }
        outcome = macroInterruption(eventsBefore, knownHostiles, turns, MacroStops::kHostileOnly);
        if (!outcome.empty())
            break;
        if (retreatReached(exit, door)) {
            outcome = fmt::format("{} in {} turns", arrived, turns);
            break;
        }
        // The range of the actor-hostile-in-range event, which is what raises a new_hostile pause.
        if (currentInRangeHostiles().empty()) {
            outcome = fmt::format("no hostile in reach after {} turns", turns);
            break;
        }

        int waited = 0;
        for (; waited < kMacroWaitTicks && pTurnEngine->turn_stage != TE_MOVEMENT; waited++) {
            // The round waits on the party's attack turn, and a retreat passes it (the pass key, KEY_B by default).
            if (pTurnEngine->turn_stage == TE_ATTACK)
                game.pressAndReleaseKey(PlatformKey::KEY_B);
            game.tick(10);
            outcome = macroInterruption(eventsBefore, knownHostiles, turns, MacroStops::kHostileOnly);
            if (!outcome.empty())
                break;
        }
        if (!outcome.empty())
            break;
        if (pTurnEngine->turn_stage != TE_MOVEMENT) {
            outcome = fmt::format("no movement phase came up after {} turns", turns);
            break;
        }

        turns++;
        Vec3f turnStart = pParty->pos;
        turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, exit)), false);
        while (pTurnEngine->turn_stage == TE_MOVEMENT && pTurnEngine->uActionPointsLeft > 0) {
            game.pressAndReleaseKey(PlatformKey::KEY_UP);
            game.tick(10);
            outcome = macroInterruption(eventsBefore, knownHostiles, turns, MacroStops::kHostileOnly);
            if (!outcome.empty() || retreatReached(exit, door))
                break;
        }
        if (!outcome.empty())
            break;
        if (pTurnEngine->turn_stage == TE_MOVEMENT) {
            game.pressAndReleaseKey(PlatformKey::KEY_A);
            game.tick(10);
        }
        if (g_retreatTurnHook)
            g_retreatTurnHook(turns);

        if (planarDistance(pParty->pos, turnStart) < 1.0f) {
            if (++stalled >= kRetreatStalledTurns) {
                Pid blocker = g_lastNonEmptyCollision;
                outcome = blocker.type() == OBJECT_Actor
                    ? fmt::format("blocked by actor {} after {} turns", blocker.id(), turns)
                    : fmt::format("blocked after {} turns", turns);
            }
        } else {
            stalled = 0;
        }
    }
    if (outcome.empty())
        outcome = fmt::format("stopped at the turn limit after {} turns", turns);
    landPendingMapChange(game);
    return retreatDone(outcome, start);
}

bool execPressKey(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto it = step.fields.find("key");
    std::string keyName = it != step.fields.end() ? it->second : "";

    PlatformKey key;
    if (!resolvePlatformKey(ascii::toUpper(keyName), &key)) {
        *gapReason = fmt::format("press-key key '{}' doesn't resolve to a known PlatformKey: ESCAPE leaves a house or a window, RETURN toggles "
                                 "turn-based mode, UP DOWN LEFT RIGHT move, a letter or a digit is the key itself.", keyName);
        return false;
    }

    // Escape with nothing open brings up the game menu, as in the original. A player's party has no use for that menu.
    if (key == PlatformKey::KEY_ESCAPE && isRecruitedParty() && playersParty() && current_screen_type == SCREEN_GAME && !window_SpeakInHouse &&
        !pDialogueWindow && !pGUIWindow_CastTargetedSpell) {
        *gapReason = "press-key ESCAPE: nothing is open to leave, the party stands in the world. Escape was not pressed, here it would open the "
                     "game menu.";
        return false;
    }
    if (key != PlatformKey::KEY_A) {
        // One-shot for everything except attack (RETURN's turn-based toggle, etc.) - a real
        // player presses it once per intent, and INPUT_ACTION_TOGGLE_TURN_BASED is TRIGGER_ONCE
        // (InputEnumFunctions.cpp) so retrying it would just toggle back off.
        game.pressAndReleaseKey(key);
        game.tick(10);
        // RETURN's turn-based toggle can land with a queue lengthened by a genuinely
        // nearby actor - same root cause as the attack-verb wait-loop below, now also
        // reachable here because the MM8 party-death respawn uses the real starting-map spawn
        // point (which does have actors nearby), not an isolated placeholder coordinate. Tick
        // further (no re-press - the toggle is TRIGGER_ONCE, re-pressing would just toggle back
        // off) until the round clears rather than let a later checkpoint crash on a mid-round
        // snapshot with no active character.
        for (int attempt = 0; attempt < 100 && pParty->bTurnBasedModeOn && !pParty->hasActiveCharacter(); attempt++) {
            game.tick(10);
        }
        return true;
    }

    // Attack (KEY_A, closest-actor-in-view auto-target): a turn-based "turn" may take several
    // presses to actually connect (INPUT_ACTION_ATTACK ends the movement sub-stage before it can
    // swing - KeyboardInputHandler.cpp), so retry like GAME_TEST(MM8, Combat) already does,
    // against the enemy `encounter-enemy` tracked in ctx, until it visibly took damage or died.
    if (!ctx.combatEnemy) {
        *gapReason = "press-key key 'A' (attack) with no tracked enemy - run an encounter-enemy step first.";
        return false;
    }
    int startingHp = ctx.combatEnemy->hp;
    bool connected = false;
    // steward 2026-09-09: aimed at the tracked enemy (see `swingAtActor`), not at whatever the
    // screen-centre pick happens to choose - measured: 40 swings, 155 game minutes, zero hits on
    // a pirate 42 units away, three times in one walk.
    int enemyIndex = actorIndexOf(ctx.combatEnemy);
    int swingsDelivered = 0;
    const Time pressStart = pParty->GetPlayingTime();
    g_lastPressTargetUndamageable = false;
    // an aimed swing waits one frame at a time (a frame is 3 game-s), not 10: the next swing is delivered the frame the
    // character leaves recovery, so a swing costs the retail recovery rounded to a frame, not a 0.5 game-min block (measured
    // 1.5 game-min/swing with tick(10)). Same wall-clock attempts budget in game time: 1000 frames = 100 x 10.
    const bool fineWait = enemyIndex >= 0 && fineSwingWait();
    const int attemptTicks = fineWait ? 1 : 10;
    const int maxAttempts = fineWait ? 1000 : 100;
    for (int attempt = 0; attempt < maxAttempts && !connected && !walkDeadlinePassed(); attempt++) {  // budget binds per attempt too
        if (enemyIndex >= 0) {
            // game-min, not swings, is the give-up unit (a fresh-save party misses most swings, so a swing count
            // false-positives): a press that has spent `kUndamagedWindowMinutes` with the target's hp untouched has met a
            // target the party cannot damage (immune / unhittable).
            if (fineWait && static_cast<float>((pParty->GetPlayingTime() - pressStart).ticks()) / static_cast<float>(Duration::fromMinutes(1).ticks()) >=
                kUndamagedWindowMinutes) {
                g_lastPressTargetUndamageable = true;
                break;
            }
            if (swingAtActor(game, enemyIndex))
                swingsDelivered++;
        } else {
            game.pressAndReleaseKey(key);
        }
        game.tick(attemptTicks);
        if (ctx.combatEnemy->hp < startingHp || ctx.combatEnemy->aiState == AIState::Dying || ctx.combatEnemy->aiState == AIState::Dead)
            connected = true;
    }
    if (!connected) {
        if (g_lastPressTargetUndamageable) {
            *gapReason = fmt::format("press-key key 'A': {} swings delivered in {} game-min, the tracked enemy lost no hp - it cannot be damaged.",
                                    swingsDelivered, kUndamagedWindowMinutes);
            return false;
        }
        *gapReason = "press-key key 'A': attack never connected against the tracked enemy after 100 attempts.";
        return false;
    }

    // A turn-based round has other queue members (any actor within `MakeActorAIList_ODM`'s
    // 5632-unit AI-active radius, hostile or not - TurnEngine.cpp's `Start()` doesn't filter by
    // hostility) act between this attack and the player's next turn, so `pParty->activeCharacter()`
    // can legitimately be unset (mid-enemy-turn) right after the swing lands. A checkpoint reading
    // combat facts (`xp_delta_positive`, `party_hp_decreased`) needs `activeCharacter()`, so wait
    // out the rest of the round here rather than let a later checkpoint crash on a mid-round
    // snapshot (this was previously masked by there being no genuinely hostile actor
    // near the default Dagger Wound Island spawn to lengthen the queue at all).
    //
    // pure ticking (no input) can stall indefinitely once the tracked enemy is dead -
    // some ambient queue member's own AI processing only advances on an input event, not on tick
    // alone. Re-pressing the same key (a no-op once the tracked enemy is dead - there's nothing
    // left to attack) nudges the queue the same way a real player mashing the attack key while
    // waiting for their turn would, and reliably clears the round within the existing budget.
    for (int attempt = 0; attempt < 100 && pParty->bTurnBasedModeOn && !pParty->hasActiveCharacter(); attempt++) {
        game.pressAndReleaseKey(key);
        game.tick(10);
    }
    return true;
}

// fork-only `encounter-enemy`/`spawn` combat setups are meant to test the
// engine's own combat/AI code in isolation ("no live GUI/original needed", no canon to match) -
// they were never meant to also fight whatever real map monster happens to be nearby. This held
// by accident on Dagger Wound Island (the default `new-game-default-char` spawn) until this
// ticket gave nearby pirate encounters their real, correct hostility (previously every unmapped
// MM8 species silently read as friendly, see MonsterEnumFunctions.cpp) - a real hostile actor can
// now be within melee-approach range of the party's spawn point. Relocate any such actor (out of
// `Actor::MakeActorAIList_ODM`'s 5632-unit AI-active radius entirely) before spawning the real
// test target, so an ambient encounter can never physically interfere with the isolated fight.
// This is a defensive hardening, not a fix for turn-queue composition - see `execPressKey`'s own
// comment for the actual desync this ticket found and fixed (any actor within AI range, hostile
// or not, can lengthen the turn queue; that was already possible before this ticket).
//
// (indoor combat rung) found this relocation doesn't actually work indoors, and fixed
// both bugs it takes to notice that:
//
// 1. `Actor::MakeActorAIList_BLV` (unlike outdoor's pure-distance `MakeActorAIList_ODM`) also
//    unconditionally re-adds any actor whose `sectorId` still equals the party's current BSP
//    sector, regardless of raw distance - a Z-only relocation alone doesn't actually take an
//    indoor actor out of AI range, since a plain position write never recomputes `sectorId`.
//    Recompute it for the new (absurd) position, same as `EngineController::spawnMonster` does
//    when placing a fresh actor.
// 2. Uplifted Library's own organically-placed actors (real dungeon population, genuinely
//    `HOSTILITY_FRIENDLY` by their own placement data - not a hostility-mapping gap like
//    pirates) still hurt the party once real turn-based combat rounds ran there, even
//    after fixing (1) - confirmed live by bisection (removing only the map's "Boulder"-named
//    actors, leaving the rest, was sufficient) but no single static field (aiType,
//    specialAttackType, hostilityType) reliably identifies that species without also catching
//    unrelated actors elsewhere, so this widens indoor relocation to every pre-existing actor
//    unconditionally rather than refine a fragile per-field heuristic. Outdoor keeps the original
//    non-friendly-only condition - widening it the same way regressed `spawn-melee-basic.yaml`'s
//    `xp_delta_positive` checkpoint (a different, unrelated pre-existing friendly actor near
//    Dagger Wound Island's own default spawn), and the sector-staleness bug (1) is BLV-specific
//    to begin with, so there's no equivalent reason to widen ODM.
void neutralizeAmbientHostiles() {
    for (Actor &actor : pActors) {
        if (actor.GetActorsRelation(nullptr) != HOSTILITY_FRIENDLY || uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            actor.pos.z -= 1000000;
            if (uCurrentlyLoadedLevelType == LEVEL_INDOOR)
                actor.sectorId = pIndoor->GetSector(actor.pos);
        }
    }
}


// (epic "dungeons & indoor maps" - dungeon entry/exit transitions rung). Same
// "fork substitutes a direct call for the literal 3D action" idiom `click-world`'s house-door
// mapping already uses (no world-to-screen/BModel-trigger simulation exists on the fork yet) -
// but instead of a hand-picked destination, this resolves the CURRENT map's own real
// `EVENT_MoveToMap` door-transition data (`engine->_localEventMap`, the exact production event
// program a real door's trigger face/decoration fires - EvtInterpreter.cpp's `EVENT_MoveToMap`
// case) and applies it via `game.teleportTo`. Landing position/facing therefore come from real
// per-door event data, not a value this scenario invents - proving a real door's paired
// position/facing on each side, not just "teleportTo goes wherever it's told". Only a plain door
// (`house_id == HOUSE_INVALID`) counts as "this door" - a house-entry-popup transition
// (`GUIWindow_IndoorEntryExit`) is a different mechanism this verb doesn't model.
//
// factored the lookup+teleport itself out of the `use-door` step verb below so a
// `fork-only` scenario's `setup:` list can also use it (`execSetupUseDoor`) - a combat scenario
// that needs the party inside a real indoor `.blv` dungeon BEFORE `setup: spawn` runs (which
// spawns relative to `pParty->pos` at setup time, see `execSetupSpawn`) has no other way to get
// there: `use-door` as a `steps:` entry only runs after `setup:` has already applied.
bool teleportThroughDoor(EngineController &game, const std::string &destName, std::string *gapReason) {
    MapId destMap = MAP_INVALID;
    for (MapId id : pMapTable->pInfos.indices()) {
        if (pMapTable->pInfos[id].name == destName) {
            destMap = id;
            break;
        }
    }
    if (destMap == MAP_INVALID) {
        *gapReason = fmt::format("use-door target '{}' doesn't resolve to a known map.", destName);
        return false;
    }
    std::string destFileName = pMapTable->pInfos[destMap].fileName;

    for (const EventTrigger &trigger : engine->_localEventMap.enumerateTriggers(EvtOpcode::EVENT_MoveToMap)) {
        const EvtInstruction &ir = engine->_localEventMap.instruction(trigger.eventId, trigger.eventStep);
        // finding (see project notes): EVERY real EVENT_MoveToMap
        // instruction's own `str` carries one unexplained leading byte (0x01 in most instances,
        // 0x03 in a few) before the actual destination filename text - `EvtInstruction::parse`'s
        // EVENT_MoveToMap case doesn't account for it (a pre-existing engine defect, filed as
        // - not something this scenario's own verb should mask by silently ignoring
        // ALL of `ir.str`). `ends_with` tolerates that leading byte without needing to know its
        // true meaning, while still requiring an exact filename match on the rest.
        if (ir.data.move_map_descr.house_id != HOUSE_INVALID || !ascii::toLower(ir.str).ends_with(destFileName))
            continue;

        // `move_map_descr.yaw` is in 1/2048ths-of-a-circle units (Utility/Math/TrigLut.h), same
        // domain as `pParty->_viewYaw`; `teleportTo` takes degrees and re-converts internally
        // (`viewYaw * 512 / 90`), so round-trip through degrees here rather than duplicating
        // `teleportTo`'s own cross-map transition logic for the sake of passing raw units through.
        int yawDegrees = static_cast<int>(std::lround(ir.data.move_map_descr.yaw * 360.0 / TrigTableLookup::uIntegerDoublePi));
        game.teleportTo(destMap, Vec3f(static_cast<float>(ir.data.move_map_descr.x), static_cast<float>(ir.data.move_map_descr.y),
                                        static_cast<float>(ir.data.move_map_descr.z)), yawDegrees);
        game.tick(5);
        return true;
    }

    *gapReason = fmt::format("use-door: no EVENT_MoveToMap in the current map's local events transitions to '{}' ({}), house_id==HOUSE_INVALID.", destName, destFileName);
    return false;
}


// (indoor interactables rung, epic scope bullet 4): same "walk every map to
// find one populated example" idiom `IndoorDeltaRestore` uses to pick which dungeon carries real
// chest/door content - a scenario picks a concrete dungeon by that data fact instead of
// simulating dungeon entry (out of scope, own rung), so this teleports straight to a
// named map's origin, mirroring `IndoorDeltaRestore`/`MapLoadSmoke`'s own `Vec3f(0, 0, 0)` probe.
bool teleportToMapByNameAt(EngineController &game, const std::string &destName, Vec3f pos, std::string *gapReason) {
    MapId destMap = MAP_INVALID;
    for (MapId id : pMapTable->pInfos.indices()) {
        if (pMapTable->pInfos[id].name == destName) {
            destMap = id;
            break;
        }
    }
    if (destMap == MAP_INVALID) {
        *gapReason = fmt::format("teleport-map target '{}' doesn't resolve to a known map.", destName);
        return false;
    }
    game.teleportTo(destMap, pos, 0);
    game.tick(5);
    return true;
}

bool teleportToMapByName(EngineController &game, const std::string &destName, std::string *gapReason) {
    return teleportToMapByNameAt(game, destName, Vec3f(0, 0, 0), gapReason);
}




// (epic D5): the honest replacement for `open-chest` (which stays banned in play
// mode - it teleports the party onto the chest before opening it, substituting a coordinate jump
// for the walk). This verb requires the party to ALREADY be standing within the engine's own
// interaction range (the identical `KeyboardInteractionDepth` gate `execEnterDoor` uses - the same
// real distance a player's own interact keypress is bound by, not a fork-invented radius), then
// fires the chest's own real `EVENT_OpenChest` face event via `eventProcessor` - the exact call
// `DoInteractionWithTopmostZObject`'s `OBJECT_Face` branch makes for a real interaction keypress,
// substituting only the screen-space raycast this text harness cannot aim at (same idiom
// `execEnterDoor`/`execClickWorld` already use). If the engine's own event chain opens the chest
// (`Chest::open`, called from inside `EVENT_OpenChest`'s own interpreter case), this also takes
// the loot the same way the real "take all" hotkey does (`Chest::GrabItem(true)`, Game.cpp's own
// `SCREEN_CHEST` keyboard handler) and leaves the screen the way a real Escape keypress does -
// never a hand-crafted inventory write. Reports the engine's own outcome (`ctx.lastChestOpened`/
// `lastChestLooted`, the same checkpoint facts `open-chest` already populates) without ever
// asserting success itself - a refusal (too far, not a real chest, the event chain declined to
// open it) is a GAP, not a silent no-op.
bool execInteractChest(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    // (epic D12): same `target`-fallback idiom as `execClickWorld` above - the
    // chest row in `affordances` also keys its value as `target`, not `chest_id`.
    auto it = step.fields.find("chest_id");
    if (it == step.fields.end())
        it = step.fields.find("target");
    if (it == step.fields.end()) {
        *gapReason = "interact-chest step has no chest_id.";
        return false;
    }
    int chestId = scenarioInt(it->second);
    if (g_publicView) {
        float seenDist = 0;
        if (chestId < 0 || static_cast<size_t>(chestId) >= vChests.size() || !resolveChestFaceEntry(chestId) ||
            !chestEntranceDistance(chestId, &seenDist) || seenDist > 3000.0f) {
            *gapReason = fmt::format("interact-chest: {}.", kUnseenTargetRefusal);
            return false;
        }
    }
    if (chestId < 0 || static_cast<size_t>(chestId) >= vChests.size()) {
        *gapReason = fmt::format("interact-chest chest_id {} is out of range (vChests has {} slots).", chestId, vChests.size());
        return false;
    }
    if (current_screen_type != SCREEN_GAME) {
        *gapReason = "interact-chest: you are not out in the world right now - leave the current "
                     "screen first (click-ui leave-building, or press-key ESCAPE).";
        return false;
    }

    std::optional<ChestFaceEntry> entry = resolveChestFaceEntry(chestId);
    if (!entry) {
        *gapReason = fmt::format("interact-chest {}: no real chest-opening face for this chest_id on "
                                 "the current map.", chestId);
        return false;
    }
    // Re-resolves through the SAME call `writeSituationJson`'s `chests`/`affordances` rows make
    // (not a locally re-derived distance) - see `chestEntranceDistance`'s own comment above.
    float dist = 0;
    chestEntranceDistance(chestId, &dist);
    float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
    if (dist > maxDist) {
        const float rise = partyHeightGap(entry->box.z1, entry->box.z2);
        const std::string floor = rise > 0 ? fmt::format(", {:.0f} of them {} - on another floor, find the way up or down to it",
                                                         rise, entry->box.z1 > pParty->pos.z ? "above you" : "below you")
                                           : std::string();
        *gapReason = fmt::format("interact-chest {}: you are standing {:.0f} units from the chest{} - "
                                 "walk to it first (the engine's own interaction range here is {:.0f} units).",
                                 chestId, dist, floor, maxDist);
        return false;
    }
    // Remember WHO is opening this chest. Springing its trap leaves the party with no active
    // character, and the loot has to come back to the same hands - `setActiveToFirstCanAct` picks a
    // slot, and in MM8's 5-slot party that is not necessarily the character the party actually has
    // (measured: it selected an empty slot, the chest emptied 10 -> 0 into it, and the real
    // character's inventory never changed).
    int openerIndex = pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1;
    if (openerIndex < 0) {
        pParty->setActiveToFirstCanAct();
        openerIndex = pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1;
    }
    if (openerIndex < 0) {
        *gapReason = fmt::format("interact-chest {}: nobody in the party is in a condition to open it.", chestId);
        return false;
    }
    int invCountBefore = static_cast<int>(std::ranges::distance(pParty->activeCharacter().inventory.entries()));
    int goldBefore = pParty->GetGold();
    auto bagCounts = [] {
        std::vector<int> counts;
        for (int i = 0; i < pParty->activeCharacterCount(); i++)
            counts.push_back(static_cast<int>(std::ranges::distance(pParty->pCharacters[i].inventory.entries())));
        return counts;
    };
    std::vector<int> bagsBefore = bagCounts();

    bool wasTrapped = vChests[chestId].Trapped();
    runEvent(EvtContext(EVT_SOURCE_MAP, entry->eventId));
    game.tick(2);

    ctx.lastChestOpened = current_screen_type == SCREEN_CHEST;
    if (ctx.lastChestOpened && pGUIWindow_CurrentChest->chestId() != chestId) {
        *gapReason = fmt::format("interact-chest {}: the event on that face opened chest {} instead, so nothing was taken from chest {}.",
                                 chestId, pGUIWindow_CurrentChest->chestId(), chestId);
        return false;
    }
    if (ctx.lastChestOpened) {
        // `Chest::GrabItem` returns without taking ANYTHING when the party already has an item on
        // the cursor, so say what the chest held and what was in hand - a silent "opened but empty"
        // is otherwise indistinguishable from a chest that really was empty.
        int chestItems = static_cast<int>(std::ranges::distance(vChests[chestId].inventory.entries()));
        // steward 2026-09-10: `Chest::GrabItem` returns without taking ANYTHING if the party has no
        // ACTIVE character, and springing a chest's trap leaves it without one (the explosion queues
        // a delayed reaction on the opener). The next touch then opened the chest and grabbed
        // nothing, silently - measured on the Prophecies chest: "opened, 10 item(s) inside" and an
        // unchanged inventory, three runs running, which reads exactly like an empty chest. Give the
        // party back an opener the way the game itself does before reaching for the loot.
        if (!pParty->hasActiveCharacter() || pParty->activeCharacterIndex() != openerIndex)
            pParty->setActiveCharacterIndex(openerIndex);
        // optional `take` = one item id; a player clicks the item they came for instead of the
        // take-all hotkey, which stuffs a single-character party's pack with random chest junk until the
        // quest item (Grand Temple chest 1, item 658) no longer fits.
        auto takeIt = step.fields.find("take");
        if (takeIt != step.fields.end()) {
            ItemId wantId = ItemId(scenarioInt(takeIt->second));
            for (InventoryEntry entry : vChests[chestId].inventory.entries()) {
                if (entry->itemId != wantId) continue;
                if (entry->isGold()) {  // Chest::OnChestLeftClick gives a gold pile to the purse, never to a bag.
                    pParty->partyFindsGold(entry->goldAmount, GOLD_RECEIVE_SHARE);
                    vChests[chestId].inventory.take(entry);
                } else if (auto pos = pParty->activeCharacter().inventory.findSpace(*entry)) {
                    pParty->activeCharacter().inventory.add(*pos, *entry);
                    vChests[chestId].inventory.take(entry);
                }
                break;
            }
        } else {
            Chest::GrabItem(true);  // same "take all" the real spacebar hotkey drives (Chest::GrabItem, Game.cpp).
        }
        MM_INFO("[ScenarioReplay] interact-chest {}: opened with {} item(s) inside; {} left after the grab, "
                     "opener's inventory {} -> {}", chestId, chestItems,
                     static_cast<int>(std::ranges::distance(vChests[chestId].inventory.entries())), invCountBefore,
                     static_cast<int>(std::ranges::distance(pParty->activeCharacter().inventory.entries())));
        pGUIWindow_CurrentChest = nullptr;
        current_screen_type = SCREEN_GAME;
        gameTimer->setPaused(false);
    }

    int invCountAfter = static_cast<int>(std::ranges::distance(pParty->activeCharacter().inventory.entries()));
    int goldAfter = pParty->GetGold();
    std::vector<int> bagsAfter = bagCounts();
    std::string received;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        if (bagsAfter[i] > bagsBefore[i])
            received += fmt::format(" {} +{}", pParty->pCharacters[i].name, bagsAfter[i] - bagsBefore[i]);
    ctx.lastChestLooted = !received.empty() || goldAfter > goldBefore;
    if (ctx.lastChestOpened)
        MM_INFO("[ScenarioReplay] interact-chest {}: party received{}", chestId, received.empty() ? " nothing" : received);

    // `take` names the item this step exists for; the route fails loudly when it does not reach the party.
    std::optional<ItemId> wanted;
    if (auto wantIt = step.fields.find("take"); wantIt != step.fields.end())
        wanted = static_cast<ItemId>(scenarioInt(wantIt->second));
    bool wantedInParty = false;
    if (wanted) {
        wantedInParty = pParty->pPickedItem.itemId == *wanted;
        for (Character &member : pParty->pCharacters)
            wantedInParty = wantedInParty || member.inventory.find(*wanted);
    }
    bool trapSprung = wasTrapped && !vChests[chestId].Trapped();
    std::string outcome = ctx.lastChestOpened ? (ctx.lastChestLooted ? "opened and looted" : "opened, nothing taken")
                        : trapSprung ? "trap sprung, chest not opened yet"
                        : "chest not opened";
    MM_INFO("[ScenarioReplay] MACRO consequence=interact-chest: chest {} {}, opener's items {} -> {}{}", chestId, outcome,
            invCountBefore, invCountAfter,
            wanted ? fmt::format(", item {} in party: {}", static_cast<int>(*wanted), wantedInParty ? "yes" : "no") : "");
    if (wanted && !wantedInParty) {
        *gapReason = fmt::format("interact-chest {}: item {} did not enter the party ({}).", chestId,
                                 static_cast<int>(*wanted), outcome);
        return false;
    }

    if (!ctx.lastChestOpened) {
        // MM8's own `Chest::open`: a trapped chest whose opener fails the map's Disarm Trap check
        // sets the trap off and returns WITHOUT opening, clearing CHEST_TRAPPED on the way out -
        // so the very next interaction opens it normally. That is the real game's behaviour, not a
        // refusal, and the previous flat "did not open it" gave the model no reason to try again
        // (measured live: the Idol of the Snake sat in an already-disarmed chest while the run
        // reported the same dead-end three rounds running).
        if (trapSprung) {
            // Springing the trap IS what this interaction did - a real, one-way change to the
            // world (the chest is disarmed now), not a refusal. Reporting it as a failure was
            // measured to be worse than useless: the quest loop resumes a refused round from the
            // PREVIOUS snapshot, so the disarm was rolled back every single time and the model sat
            // in front of the same trapped chest for 65 rounds, doing exactly the right thing.
            MM_INFO("[ScenarioReplay] interact-chest {}: trap sprung, chest now disarmed", chestId);
            return true;
        }
        *gapReason = fmt::format("interact-chest {}: the chest's own event chain did not open it.", chestId);
        return false;
    }
    return true;
}

// same idiom as `IndoorDeltaRestore`'s own door-triggerability proof
// (`switchDoorAnimation(door.doorId, DOOR_ACTION_TRIGGER)`), applied to a specific named door
// instead of "the first one found" - this IS the production function a lever/switch decoration's
// own `EVENT_ChangeDoorState` event program calls (EvtInterpreter.cpp), substituted directly per
// the same "fork substitutes a direct call" idiom `teleportThroughDoor`/`open-chest` use.
// STEWARD 2026-09-08 (idol-run, front door): press a face that carries an event - a wall button, a
// door handle, a light tile - by the event's own id, the way a player's space bar / click fires it.
// Same honesty gate as `interact-chest`: the nearest face carrying that event must be within the
// engine's own `KeyboardInteractionDepth`, and the event runs through the real `eventProcessor`.
// steward 2026-09-10: pick a reagent (or anything else) up off the ground. MM8 leaves
// loose items in the world as `SpriteObject`s and a player takes one by clicking it; the click ends
// in `DoInteractionWithTopmostZObject(Pid(OBJECT_Sprite, id))`, so that is exactly what this calls -
// the engine's own dispatcher, with the engine's own pickability and range rules, not a
// hand-rolled "add the item to the inventory". `item` may be an item id or a display name; without
// it the nearest pickable object wins. The Pure Speed quest is the first objective in this corpus
// that is ITEMS rather than dialogue, and Dagger Wound Island carries all seven reagents it needs
// on the ground (8 of item 200, 17 of 206, 10 of 210 - `map_floor_items`).
bool execPickUpItem(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    if (current_screen_type != SCREEN_GAME) {
        *gapReason = "pick-up-item: you are not out in the world right now - leave the current screen first.";
        return false;
    }
    std::string want;
    for (const char *key : {"item", "target"}) {  // `target` is what the other world verbs call the thing they act on
        if (auto it = step.fields.find(key); want.empty() && it != step.fields.end())
            want = it->second;
    }
    int wantId = 0;
    if (!want.empty() && want.find_first_not_of("0123456789") == std::string::npos)
        wantId = scenarioInt(want);

    float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
    int best = -1;
    float bestDist = 1e30f;
    int nearestOfAnyKind = -1;
    float nearestOfAnyKindDist = 1e30f;
    for (size_t i = 0; i < pSpriteObjects.size(); i++) {
        SpriteObject &o = pSpriteObjects[i];
        if (!o.uObjectDescID || o.IsUnpickable())
            continue;
        ItemId itemId = o.containing_item.itemId;
        if (itemId == ITEM_NULL || (g_publicView && !groundItemSeen(o)))
            continue;
        float d = distance3D(o.vPosition, pParty->pos);
        if (d < nearestOfAnyKindDist) {
            nearestOfAnyKindDist = d;
            nearestOfAnyKind = static_cast<int>(i);
        }
        if (wantId && std::to_underlying(itemId) != wantId)
            continue;
        if (!want.empty() && !wantId && pItemTable->items[itemId].name != want)
            continue;
        if (d < bestDist) {
            bestDist = d;
            best = static_cast<int>(i);
        }
    }
    if (best < 0) {
        if (nearestOfAnyKind >= 0 && want.empty()) {
            best = nearestOfAnyKind;
            bestDist = nearestOfAnyKindDist;
        } else {
            *gapReason = g_publicView ? fmt::format("pick-up-item: {}.", kUnseenTargetRefusal)
                                      : fmt::format("pick-up-item: nothing{} is lying on the ground on this map.",
                                                    want.empty() ? "" : " called '" + want + "'");
            return false;
        }
    }
    if (bestDist > maxDist) {
        const Vec3f &at = pSpriteObjects[best].vPosition;
        *gapReason = fmt::format("pick-up-item{}: the nearest one is {:.0f} units away at ({:.0f},{:.0f},{:.0f}) - "
                                 "walk to it first (the engine's own interaction range is {:.0f}).",
                                 want.empty() ? "" : " '" + want + "'", bestDist, at.x, at.y, at.z, maxDist);
        return false;
    }
    std::string name = pItemTable->items[pSpriteObjects[best].containing_item.itemId].name;
    game.runGameRoutine([&] { DoInteractionWithTopmostZObject(Pid(OBJECT_Sprite, best)); });
    game.tick(2);
    MM_INFO("[ScenarioReplay] pick-up-item: took '{}' from ({:.0f},{:.0f},{:.0f}), {:.0f} units away", name,
                 pSpriteObjects[best].vPosition.x, pSpriteObjects[best].vPosition.y,
                 pSpriteObjects[best].vPosition.z, bestDist);
    return true;
}

// several MM8 quest items (the Ogre Fortress prison keys, item 620/621, are the case that
// found this) come off a monster's dead body, not a chest or the ground - the wiki's own words for
// Rescue Arion Hunter's daughter are "kill the head ogre and click on his body". `pick-up-item`
// above only reaches `OBJECT_Sprite` (a loose world item); a corpse is `OBJECT_Actor`, and the real
// game's own click handler (`Engine::onGameViewportClick`, Viewport.cpp) and space-bar handler
// (`DoInteractionWithTopmostZObject`'s `OBJECT_Actor` branch, Indoor.cpp) both special-case
// `aiState == Dead` into `Actor::LootActor()` before the branch that opens a live actor's dialogue.
// This verb resolves a DEAD actor by the same name/`#index` idiom `resolveAttackTarget` already
// uses for a live one, gates on the identical `KeyboardInteractionDepth` range `interact-chest`
// gates on, then fires the engine's own dispatcher directly - not `LootActor()` on its own - so a
// target that is not actually dead yet gets the real "you'd have to attack it" outcome instead of a
// hand-rolled loot.
bool resolveLootTarget(const ScenarioStep &step, Actor **out, std::string *resolvedName, std::string *gapReason) {
    auto it = step.fields.find("target");
    if (it == step.fields.end())
        it = step.fields.find("actor");
    std::string target = it != step.fields.end() ? it->second : "";

    auto nameOf = [](const Actor &a) {
        return a.monsterId != MONSTER_INVALID || a.monsterInfo.id != MONSTER_INVALID
                   ? actorTypeName(a) : fmt::format("actor#{}", actorIndexOf(&a));
    };

    if (target.empty()) {
        // No target named: the nearest dead body, the way a player walks up to whatever it just
        // killed and clicks it.
        float bestDist = 1e30f;
        Actor *best = nullptr;
        for (Actor &actor : pActors) {
            if (actor.aiState != Dead || (g_publicView && !actorSeen(actor)))
                continue;
            float dist = distance3D(actor.pos, pParty->pos);
            if (dist < bestDist) {
                bestDist = dist;
                best = &actor;
            }
        }
        if (!best) {
            *gapReason = g_publicView ? fmt::format("loot-actor: {}.", kUnseenTargetRefusal)
                                      : "loot-actor: no dead body on this map to loot.";
            return false;
        }
        *out = best;
        *resolvedName = nameOf(*best);
        return true;
    }

    // Same trailing " #<n>" idiom `resolveAttackTarget` uses (idol-run 2026-09-09): the card/model
    // may hand back the full "Name #N" the situation brief prints.
    if (size_t hash = target.rfind(" #"); hash != std::string::npos &&
        std::ranges::all_of(target.substr(hash + 2), [](unsigned char c) { return std::isdigit(c); }) && hash + 2 < target.size()) {
        int id = scenarioInt(std::string_view(target).substr(hash + 2));
        if (id >= 0 && static_cast<size_t>(id) < pActors.size() && pActors[id].aiState == Dead && (!g_publicView || actorSeen(pActors[id]))) {
            *out = &pActors[id];
            *resolvedName = nameOf(pActors[id]);
            return true;
        }
        target = target.substr(0, hash);
    }
    bool isNumeric = !target.empty() && std::ranges::all_of(target, [](unsigned char c) { return std::isdigit(c); });
    if (isNumeric) {
        int id = scenarioInt(target);
        const bool exists = id >= 0 && static_cast<size_t>(id) < pActors.size();
        if (g_publicView && (!exists || !actorSeen(pActors[id]))) {
            *gapReason = fmt::format("loot-actor: {}.", kUnseenTargetRefusal);
            return false;
        }
        if (!exists || pActors[id].aiState != Dead) {
            *gapReason = fmt::format("loot-actor target index {}: not a dead body - it must be killed first.", id);
            return false;
        }
        *out = &pActors[id];
        *resolvedName = nameOf(pActors[id]);
        return true;
    }

    float bestDist = 1e30f;
    Actor *best = nullptr;
    bool foundAliveOfThatName = false;
    for (Actor &actor : pActors) {
        // same `actorTypeName` the attack resolver and the press-face refusal use (a corpse can carry only monsterInfo.id)
        if (!actorNameMatches(actor, target) || (g_publicView && !actorSeen(actor)))
            continue;
        if (actor.aiState != Dead) {
            foundAliveOfThatName = true;
            continue;
        }
        float dist = distance3D(actor.pos, pParty->pos);
        if (dist < bestDist) {
            bestDist = dist;
            best = &actor;
        }
    }
    if (!best) {
        if (g_publicView) {
            *gapReason = fmt::format("loot-actor: {}.", kUnseenTargetRefusal);
            return false;
        }
        *gapReason = foundAliveOfThatName
            ? fmt::format("loot-actor target '{}': that actor is still alive - kill it first.", target)
            : fmt::format("loot-actor target '{}': no dead actor with that name found.", target);
        return false;
    }
    *out = best;
    *resolvedName = nameOf(*best);
    return true;
}

bool execLootActor(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    ctx.lastActorLooted = false;
    if (current_screen_type != SCREEN_GAME) {
        *gapReason = "loot-actor: you are not out in the world right now - leave the current screen first.";
        return false;
    }

    Actor *actor = nullptr;
    std::string resolved;
    // `if_any` - loot whatever body is within reach; nothing in reach is a no-op, not a gap.
    const bool ifAny = step.fields.contains("if_any");
    if (!resolveLootTarget(step, &actor, &resolved, gapReason)) {
        if (!ifAny)
            return false;
        MM_INFO("[ScenarioReplay] loot-actor: if_any and no body - skipped ({})", *gapReason);
        gapReason->clear();
        return true;
    }

    float dist = distance3D(actor->pos, pParty->pos);
    float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
    if (ifAny && dist > maxDist) {
        MM_INFO("[ScenarioReplay] loot-actor '{}': if_any and the nearest body is {:.0f} units away - skipped", resolved, dist);
        return true;
    }
    if (dist > maxDist) {
        *gapReason = fmt::format("loot-actor '{}': you are standing {:.0f} units from the body at ({:.0f},{:.0f},{:.0f}) - "
                                 "walk to it first (the engine's own interaction range here is {:.0f} units).",
                                 resolved, dist, actor->pos.x, actor->pos.y, actor->pos.z, maxDist);
        return false;
    }

    int actorIndex = actorIndexOf(actor);
    int invCountBefore = pParty->hasActiveCharacter()
        ? static_cast<int>(std::ranges::distance(pParty->activeCharacter().inventory.entries())) : 0;
    int goldBefore = pParty->GetGold();
    bool hadPickedItemBefore = pParty->pPickedItem.itemId != ITEM_NULL;

    // The exact call `DoInteractionWithTopmostZObject`'s `OBJECT_Actor` branch makes for a real
    // interaction keypress on a corpse - substituting only the screen-space raycast this text
    // harness cannot aim at, same idiom `execPickUpItem`'s own `OBJECT_Sprite` call above uses.
    game.runGameRoutine([&] { DoInteractionWithTopmostZObject(Pid(OBJECT_Actor, actorIndex)); });
    game.tick(2);

    int invCountAfter = pParty->hasActiveCharacter()
        ? static_cast<int>(std::ranges::distance(pParty->activeCharacter().inventory.entries())) : 0;
    int goldAfter = pParty->GetGold();
    bool hasPickedItemAfter = pParty->pPickedItem.itemId != ITEM_NULL;
    ctx.lastActorLooted = invCountAfter > invCountBefore || goldAfter > goldBefore ||
                          (hasPickedItemAfter && !hadPickedItemBefore);

    MM_INFO("[ScenarioReplay] loot-actor '{}': body at ({:.0f},{:.0f},{:.0f}), {:.0f} units away; "
                 "opener's inventory {} -> {}, gold {} -> {}, looted={}", resolved,
                 actor->pos.x, actor->pos.y, actor->pos.z, dist, invCountBefore, invCountAfter,
                 goldBefore, goldAfter, ctx.lastActorLooted);
    return true;
}

bool execInteractFace(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto it = step.fields.find("event");
    if (it == step.fields.end())
        it = step.fields.find("target");
    if (it == step.fields.end() || it->second.empty()) {
        *gapReason = "interact-face step has no 'event' field (the event id from the card's interactables).";
        return false;
    }
    int eventId = scenarioInt(it->second);
    if (current_screen_type != SCREEN_GAME) {
        *gapReason = "interact-face: you are not out in the world right now - leave the current screen first.";
        return false;
    }
    if (!eventInPublicView(eventId)) {
        *gapReason = fmt::format("interact-face: {}.", kUnseenTargetRefusal);
        return false;
    }
    if (!engine->_localEventMap.hasEvent(eventId)) {
        *gapReason = fmt::format("interact-face {}: no such event on the current map.", eventId);
        return false;
    }
    float best = 1e30f;
    Vec3f bestPos{};
    bool found = false;
    auto consider = [&](const BLVFace &f) {
        if (f.eventId != eventId)
            return;
        // the game measures to the point of the face the player clicks, not to its centre. A tall face
        // (a lift column) the party stands in front of has its centre hundreds of units above, so the nearest
        // point of the box of the face is measured.
        const auto &b = f.boundingBox;
        Vec3f c(std::clamp(pParty->pos.x, static_cast<float>(b.x1), static_cast<float>(b.x2)),
                std::clamp(pParty->pos.y, static_cast<float>(b.y1), static_cast<float>(b.y2)),
                std::clamp(pParty->pos.z, static_cast<float>(b.z1), static_cast<float>(b.z2)));
        float d = distance3D(c, pParty->pos);
        if (d < best) {
            best = d;
            bestPos = c;
            found = true;
        }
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
    if (!found) {
        *gapReason = fmt::format("interact-face {}: no face on the current map carries that event.", eventId);
        return false;
    }
    float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
    if (best > maxDist) {
        *gapReason = fmt::format("interact-face {}: the nearest face carrying it is {:.0f} units away at ({:.0f},{:.0f},{:.0f}) - "
                                 "walk to it first (the engine's own interaction range is {:.0f}).",
                                 eventId, best, bestPos.x, bestPos.y, bestPos.z, maxDist);
        return false;
    }
    game.runGameRoutine([&] { runEvent(EvtContext(EVT_SOURCE_MAP, eventId)); });
    game.tick(2);
    // a face that presses a `ChangeDoorState` (a lever, a wall button raising a stair
    // step - the same class `openIndoorDoorIfClosed` already waits out for a mid-route door open)
    // can still be mid-animation after the flat 2-tick wait above; a scripted step that walks onto
    // it moments later is only nominally correct while the mesh itself is still moving (measured
    // live: `find-the-prophecies-of-the-snake`'s own raised-stair puzzle, own navmesh
    // rewrite shifted the walk's own tick timing enough to sometimes still catch a step rising).
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && pIndoor && engine->_localEventMap.hasEvent(eventId)) {
        for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
            if (ins.opcode != EVENT_ChangeDoorState)
                continue;
            auto pos = std::ranges::find(pIndoor->doors, static_cast<uint32_t>(ins.data.door_descr.door_id), &BLVDoor::doorId);
            if (pos == pIndoor->doors.end())
                continue;
            BLVDoor &door = *pos;
            constexpr int kMaxSettleTicks = 128;
            int waited = 0;
            for (; waited < kMaxSettleTicks && (door.state == DOOR_OPENING || door.state == DOOR_CLOSING); waited++)
                game.tick(1);
            if (waited > 0)
                MM_INFO("[ScenarioReplay] interact-face {}: waited {} tick(s) for door {} to settle ({})",
                             eventId, waited, door.doorId, magic_enum::enum_name(door.state));
        }
    }
    MM_INFO("[ScenarioReplay] interact-face {}: fired at ({:.0f},{:.0f},{:.0f}), {:.0f} units away", eventId, bestPos.x, bestPos.y, bestPos.z, best);
    return true;
}

// (epic field A0): honest press predicate, lifted from the D5 recons' own idiom
// (`engine->PickKeyboard` + `DoInteractionWithTopmostZObject`, never a
// direct `eventProcessor` call like `execInteractFace` above). Currently indoor-only - the ticket's
// own test (the d19 lift) is indoor, and outdoor faces have no stable per-face id exposed anywhere
// else in the replay code yet (`considerFace` below only ever tracks an event id + a position, out
// of scope to extend here).
//
// Aims at the target face's own centroid first (a real player looks at what they press) using the
// SAME zero-game-time re-draw `dumpCheckpoint`'s own screenshot sequence already relies on
// (`setWorldDrawForced(true)` + `drawWorld()` + `setWorldDrawForced(false)`, inside
// `game.runGameRoutine` - `PickKeyboard` reads the BSP render list that draw populates, which is
// only ever current for whatever direction the party last actually rendered) - never a bare
// `game.tick()`, which would also spend real game/quest time just to answer "what's here."
// `activate=false` (the situation card's own use, `writeSituationJson` below) restores the
// party's original view afterward, so listing the card is never itself an action; `activate=true`
// (`execPressFace`'s own use) leaves the party aimed at what it just pressed, same as a real
// interaction would.
//
// Match rule: the honest pick must resolve to a face carrying the SAME EVENT as the requested
// face, not necessarily that exact face id - the D5 recons' own documented invariant
// (a cluster of faces sharing one lift-operator event, e.g. 3828-3841, can trade places
// across runs depending on unrelated BSP-render-list state; asserting the event fired is the real
// contract, not which member of the cluster the pick happened to land on).
// Names the non-face object that won an honest pick: type, id, distance from the eye plus
// per-type detail, so a refused press-face says WHAT is in the way instead of "something".
static std::string describeNonFacePick(Pid pid, const Vec3f &eye, const Vec3f &faceCentroid) {
    Vec3f at = eye;
    std::string detail;
    if (pid.type() == OBJECT_Actor && static_cast<size_t>(pid.id()) < pActors.size()) {
        const Actor &a = pActors[pid.id()];
        at = a.pos;
        std::string name = actorTypeName(a);
        detail = fmt::format("actor '{}' aiState={} hp={}", name, static_cast<int>(a.aiState), a.hp);
    } else if (pid.type() == OBJECT_Sprite && static_cast<size_t>(pid.id()) < pSpriteObjects.size()) {
        const SpriteObject &o = pSpriteObjects[pid.id()];
        at = o.vPosition;
        detail = fmt::format("sprite objectDescId={} itemId={}", static_cast<int>(o.uObjectDescID),
                             static_cast<int>(o.containing_item.itemId));
    } else if (pid.type() == OBJECT_Decoration && static_cast<size_t>(pid.id()) < pLevelDecorations.size()) {
        const LevelDecoration &d = pLevelDecorations[pid.id()];
        at = d.vPosition;
        detail = fmt::format("decoration descId={} event={}", static_cast<int>(d.uDecorationDescID), d.uEventID);
    }
    return fmt::format("winner type {} id {} [{}] at ({:.0f},{:.0f},{:.0f}), {:.0f} planar / {:.0f} 3D from the eye, {:.0f} from the face centroid",
                       static_cast<int>(pid.type()), pid.id(), detail, at.x, at.y, at.z, planarDistance(eye, at),
                       distance3D(eye, at), distance3D(at, faceCentroid));
}

HonestPressCheck probePressFaceHonest(EngineController &game, int faceId, bool activate) {
    HonestPressCheck result;
    if (current_screen_type != SCREEN_GAME) {
        result.reason = "you are not out in the world right now - leave the current screen first.";
        return result;
    }
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor || faceId < 0 ||
        static_cast<size_t>(faceId) >= pIndoor->faces.size()) {
        result.reason = fmt::format("face {} doesn't exist on the current map (press-face is indoor-only so far).", faceId);
        return result;
    }
    const BLVFace &target = pIndoor->faces[faceId];
    if (!target.eventId || !engine->_localEventMap.hasEvent(target.eventId)) {
        result.reason = fmt::format("face {} carries no event to press.", faceId);
        return result;
    }

    // Aim at where the face IS now: a moving door's stored boundingBox spans its whole travel (D31's lift car post 1904-1906:
    // z[-724,293] while the post stands at z 128..293, so the box centre aims into the deck floor). Identical for a static face.
    Vec3f centroid = target.boundingBox.center();
    if (!target.vertexIds.empty()) {
        std::vector<Vec3f> now;
        for (int16_t id : target.vertexIds) now.push_back(pIndoor->vertices[id]);
        centroid = BBoxf::forPoints(now).center();
    }
    float dist = distance3D(centroid, pParty->pos);
    float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
    int origYaw = pParty->_viewYaw;
    int origPitch = pParty->_viewPitch;
    int wantYaw = yawToGame(yawToward(pParty->pos, centroid));
    result.turnYaw = wantYaw;
    result.turnNeeded = std::abs(angleDelta(wantYaw, origYaw)) > 40;

    Pid pickedPid;
    std::string winnerDesc;
    game.runGameRoutine([&] {
        turnTowardsYaw(game, wantYaw, true);
        Vec3f eye = pParty->pos;
        eye.z += pParty->eyeLevel;
        float planar = planarDistance(eye, centroid);
        int wantPitch = 0;
        if (planar > 1.0f) {
            float pitchRadians = std::atan2(centroid.z - eye.z, planar);
            wantPitch = std::clamp(static_cast<int>(std::lround((pitchRadians / (2.0f * 3.14159265f)) * 2048.0f)), -320, 320);
        }
        pParty->_viewPitch = wantPitch;
        engine->setWorldDrawForced(true);
        engine->drawWorld();
        engine->setWorldDrawForced(false);
        pickedPid = engine->PickKeyboard(maxDist, &vis_decoration_noevent_filter, &vis_door_filter).pid;
        if (pickedPid && pickedPid.type() != OBJECT_Face)
            winnerDesc = describeNonFacePick(pickedPid, eye, centroid);
        // Only fire the real interaction when the honest pick actually resolves to THIS face's own
        // event - a refused press (nothing picked, or a different, unrelated face won the pick) must
        // have ZERO effect on the world, exactly like a real player never pressing anything. Without
        // this check a "refused" card probe could still fire whatever random event the reticle
        // happened to be resting on (measured live, a probe at the map's spawn point fired
        // an unrelated event 26 before this check existed, corrupting later honest-walk state).
        bool matchesTarget = pickedPid && pickedPid.type() == OBJECT_Face &&
                              static_cast<size_t>(pickedPid.id()) < pIndoor->faces.size() &&
                              pIndoor->faces[pickedPid.id()].eventId == target.eventId;
        if (activate && matchesTarget)
            DoInteractionWithTopmostZObject(pickedPid);
        if (!activate) {
            // A card probe never leaves a side effect on the party's own facing.
            pParty->_viewYaw = origYaw;
            pParty->_viewPitch = origPitch;
            engine->setWorldDrawForced(true);
            engine->drawWorld();
            engine->setWorldDrawForced(false);
        }
    });

    if (pickedPid && pickedPid.type() == OBJECT_Face && static_cast<size_t>(pickedPid.id()) < pIndoor->faces.size()) {
        result.resolvedFaceId = pickedPid.id();
        result.resolvedEventId = pIndoor->faces[pickedPid.id()].eventId;
    }
    if (!pickedPid) {
        result.reason = fmt::format("nothing within reach to press - the honest pick found nothing ({:.0f} units away, {:.0f} max).",
                                     dist, maxDist);
        return result;
    }
    if (result.resolvedFaceId < 0) {
        result.reason = fmt::format("something other than a pressable face would win this press, not the requested one (face {}, event {}): {}.",
                                     faceId, target.eventId, winnerDesc);
        return result;
    }
    if (result.resolvedEventId != target.eventId) {
        result.reason = fmt::format("a different face ({}, event {}) would win this press, not the requested one (face {}, event {}).",
                                     result.resolvedFaceId, result.resolvedEventId, faceId, target.eventId);
        return result;
    }
    result.allowed = true;
    result.reason = fmt::format("in reach ({:.0f} units) - the honest pick resolves to this face's own event.", dist);
    return result;
}

bool execPressFace(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("face");
    if (it == step.fields.end() || it->second.empty()) {
        *gapReason = "press-face step has no 'face' field (the face id from the card's affordance rows).";
        return false;
    }
    int faceId = scenarioInt(it->second);
    if (g_publicView && (current_screen_type != SCREEN_GAME || uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor || faceId < 0 ||
                         static_cast<size_t>(faceId) >= pIndoor->faces.size() || !faceInPublicView(pIndoor->faces[faceId]))) {
        *gapReason = fmt::format("press-face: {}.", kUnseenTargetRefusal);
        return false;
    }
    HonestPressCheck check = probePressFaceHonest(game, faceId, /*activate=*/true);
    if (!check.allowed) {
        *gapReason = fmt::format("press-face {}: {}", faceId, check.reason);
        return false;
    }
    MM_INFO("[ScenarioReplay] press-face {}: fired event {} honestly (engine pick + DoInteractionWithTopmostZObject).",
                 faceId, check.resolvedEventId);
    game.tick(2);
    return true;
}

// `press-decoration` - the press-face idiom for a level decoration (a statue, a pedestal: not a facet, not an
// actor). Addressed by `decoration` (index into pLevelDecorations) or `event` (the nearest decoration carrying that
// uEventID). Turns to face it, runs the engine's own `PickKeyboard`, and only fires `DoInteractionWithTopmostZObject`
// when the pick resolved a decoration with THAT event; otherwise a gap naming the winner. pLevelDecorations is global,
// so this works on either level type.
bool execPressDecoration(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    if (current_screen_type != SCREEN_GAME) {
        *gapReason = "press-decoration: you are not out in the world right now - leave the current screen first.";
        return false;
    }
    int decoId = -1;
    auto itDeco = step.fields.find("decoration");
    auto itEvent = step.fields.find("event");
    if (itDeco != step.fields.end() && !itDeco->second.empty()) {
        decoId = scenarioInt(itDeco->second);
    } else if (itEvent != step.fields.end() && !itEvent->second.empty()) {
        int wantEvent = scenarioInt(itEvent->second);
        float best = std::numeric_limits<float>::max();
        for (size_t i = 0; i < pLevelDecorations.size(); i++) {
            if (pLevelDecorations[i].uEventID != wantEvent)
                continue;
            float d = distance3D(pLevelDecorations[i].vPosition, pParty->pos);
            if (d < best) {
                best = d;
                decoId = static_cast<int>(i);
            }
        }
        if (decoId < 0 && g_publicView) {
            *gapReason = fmt::format("press-decoration: {}.", kUnseenTargetRefusal);
            return false;
        }
        if (decoId < 0) {
            *gapReason = fmt::format("press-decoration: no decoration on this map carries event {}.", wantEvent);
            return false;
        }
    } else {
        *gapReason = "press-decoration step has no 'decoration' or 'event' field.";
        return false;
    }
    if (g_publicView && (decoId < 0 || static_cast<size_t>(decoId) >= pLevelDecorations.size() ||
                         !eventInPublicView(pLevelDecorations[decoId].uEventID))) {
        *gapReason = fmt::format("press-decoration: {}.", kUnseenTargetRefusal);
        return false;
    }
    if (decoId < 0 || static_cast<size_t>(decoId) >= pLevelDecorations.size()) {
        *gapReason = fmt::format("press-decoration: decoration {} doesn't exist on this map.", decoId);
        return false;
    }
    const int targetEvent = pLevelDecorations[decoId].uEventID;
    if (!targetEvent) {
        *gapReason = fmt::format("press-decoration: decoration {} carries no event to press.", decoId);
        return false;
    }
    const Vec3f where = pLevelDecorations[decoId].vPosition;
    float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
    Pid picked;
    std::string winnerDesc;
    bool fired = false;
    float dist = 0;
    game.runGameRoutine([&] {
        turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, where)), true);
        Vec3f eye = pParty->pos;
        eye.z += pParty->eyeLevel;
        dist = distance3D(eye, where);
        float planar = planarDistance(eye, where);
        int wantPitch = 0;
        if (planar > 1.0f) {
            float pitchRadians = std::atan2(where.z - eye.z, planar);
            wantPitch = std::clamp(static_cast<int>(std::lround((pitchRadians / (2.0f * 3.14159265f)) * 2048.0f)), -320, 320);
        }
        pParty->_viewPitch = wantPitch;
        engine->setWorldDrawForced(true);
        engine->drawWorld();
        engine->setWorldDrawForced(false);
        picked = engine->PickKeyboard(maxDist, &vis_decoration_noevent_filter, &vis_door_filter).pid;
        if (picked && picked.type() != OBJECT_Decoration)
            winnerDesc = describeNonFacePick(picked, eye, where);
        if (picked && picked.type() == OBJECT_Decoration && static_cast<size_t>(picked.id()) < pLevelDecorations.size() &&
            pLevelDecorations[picked.id()].uEventID == targetEvent) {
            DoInteractionWithTopmostZObject(picked);
            fired = true;
        }
    });
    if (!fired) {
        if (!picked)
            *gapReason = fmt::format("press-decoration {}: nothing within reach to press - the honest pick found nothing ({:.0f} units away, {:.0f} max).",
                                     decoId, dist, maxDist);
        else if (picked.type() != OBJECT_Decoration || static_cast<size_t>(picked.id()) >= pLevelDecorations.size())
            *gapReason = fmt::format("press-decoration {}: something other than a decoration would win this press: {}.", decoId, winnerDesc);
        else
            *gapReason = fmt::format("press-decoration {}: a different decoration ({}, event {}) would win this press, not event {}.", decoId, picked.id(),
                                     pLevelDecorations[picked.id()].uEventID, targetEvent);
        return false;
    }
    MM_INFO("[ScenarioReplay] press-decoration {}: fired event {} honestly (engine pick + DoInteractionWithTopmostZObject).", decoId, targetEvent);
    game.tick(2);
    return true;
}

// an outdoor face press. `press-face` is indoor-only, so this mirrors its honest pick: aim at the face, run
// `PickKeyboard`, and fire only when the pick resolves a face carrying the same event.
static bool pressOutdoorFace(EngineController &game, int faceId, int eventId, std::string *gapReason) {
    const Vec3f centroid = pOutdoor->faces[faceId].boundingBox.center();
    const float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
    Pid picked;
    bool fired = false;
    game.runGameRoutine([&] {
        turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, centroid)), true);
        Vec3f eye = pParty->pos;
        eye.z += pParty->eyeLevel;
        float planar = planarDistance(eye, centroid);
        int wantPitch = 0;
        if (planar > 1.0f) {
            float pitchRadians = std::atan2(centroid.z - eye.z, planar);
            wantPitch = std::clamp(static_cast<int>(std::lround((pitchRadians / (2.0f * 3.14159265f)) * 2048.0f)), -320, 320);
        }
        pParty->_viewPitch = wantPitch;
        engine->setWorldDrawForced(true);
        engine->drawWorld();
        engine->setWorldDrawForced(false);
        picked = engine->PickKeyboard(maxDist, &vis_decoration_noevent_filter, &vis_door_filter).pid;
        if (picked && picked.type() == OBJECT_Face && static_cast<size_t>(picked.id()) < pOutdoor->faces.size() &&
            pOutdoor->faces[picked.id()].eventId == eventId) {
            DoInteractionWithTopmostZObject(picked);
            fired = true;
        }
    });
    if (!fired) {
        const bool winnerIsFace = picked && picked.type() == OBJECT_Face && static_cast<size_t>(picked.id()) < pOutdoor->faces.size();
        *gapReason = fmt::format("use-object {}: the honest pick at face {} is {}, not a face with event {}.", eventId, faceId,
                                 !picked ? "nothing" : winnerIsFace ? fmt::format("face {} (event {})", picked.id(), pOutdoor->faces[picked.id()].eventId)
                                                                    : fmt::format("object type {} id {}", static_cast<int>(picked.type()), picked.id()),
                                 eventId);
        return false;
    }
    MM_INFO("[ScenarioReplay] use-object {}: fired face {} honestly (engine pick + DoInteractionWithTopmostZObject).", eventId, faceId);
    game.tick(2);
    return true;
}

// `use-object` - walks to a world object (a well, a barrel, a buoy) and presses it through the honest click path.
// Addressed by `event`, its evt id: a level decoration carrying that event is pressed as `press-decoration`, otherwise the
// nearest outdoor face carrying it is pressed as `press-face`. The walk is `go-to event N`, which must arrive.
bool execUseObject(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto itEvent = step.fields.find("event");
    if (itEvent == step.fields.end() || itEvent->second.empty()) {
        *gapReason = "use-object step has no 'event' field (the object's evt id, e.g. 102 for Well III).";
        return false;
    }
    const int eventId = scenarioInt(itEvent->second);
    if (!pOutdoor) {
        *gapReason = fmt::format("use-object {}: you are not out in the world right now - leave the current screen first.", eventId);
        return false;
    }
    if (!eventInPublicView(eventId)) {
        *gapReason = fmt::format("use-object: {}.", kUnseenTargetRefusal);
        return false;
    }
    ScenarioStep go{"go-to", {{"do", "go-to"}, {"target", fmt::format("event {}", eventId)}}};
    execGoTo(game, go, ctx, gapReason);
    if (g_lastGoTo.stoppedBecause != "arrived") {
        *gapReason = fmt::format("use-object {}: go-to did not arrive ({}): {}", eventId, g_lastGoTo.stoppedBecause, g_lastGoTo.reason);
        return false;
    }
    const bool isDecoration = std::ranges::any_of(pLevelDecorations, [&](const LevelDecoration &d) { return d.uEventID == eventId; });
    if (isDecoration) {
        ScenarioStep press{"press-decoration", {{"do", "press-decoration"}, {"event", itEvent->second}}};
        return execPressDecoration(game, press, gapReason);
    }
    // A press a face's pick loses to (a nearer object in front of it) changes nothing, so the next nearest face is tried.
    std::vector<std::pair<float, int>> candidates;
    for (size_t f = 0; f < pOutdoor->faces.size(); f++) {
        if (pOutdoor->faces[f].eventId == eventId)
            candidates.emplace_back(distance3D(pOutdoor->faces[f].boundingBox.center(), pParty->pos), static_cast<int>(f));
    }
    if (candidates.empty()) {
        *gapReason = fmt::format("use-object {}: no decoration or outdoor face on this map carries that event.", eventId);
        return false;
    }
    std::ranges::sort(candidates);
    for (const auto &[dist, faceId] : candidates) {
        if (pressOutdoorFace(game, faceId, eventId, gapReason))
            return true;
    }
    // The pick returns the nearest face along the ray, so a hint face standing in front of the object (the Dagger Wound
    // fountain's "Fountain" label faces) blocks it from this side. The player walks round it, so the four sides are tried.
    Vec3f centre(0, 0, 0);
    for (const auto &[dist, faceId] : candidates)
        centre += pOutdoor->faces[faceId].boundingBox.center() / static_cast<float>(candidates.size());
    for (const float radius : {900.0f, 600.0f, 1200.0f}) {
        for (const Vec3f &dir : {Vec3f(1, 0, 0), Vec3f(-1, 0, 0), Vec3f(0, 1, 0), Vec3f(0, -1, 0)}) {
            game.teleportTo(engine->_currentLoadedMapId, centre + dir * radius + Vec3f(0, 0, 300), 0);
            game.tick(5);
            MM_INFO("[ScenarioReplay] use-object {}: retry from ({:.0f}, {:.0f})", eventId, pParty->pos.x, pParty->pos.y);
            for (const auto &[dist, faceId] : candidates) {
                if (pressOutdoorFace(game, faceId, eventId, gapReason))
                    return true;
            }
        }
    }
    return false;
}

// "can act" as the action verbs check it - `useItemRefusal` / `selectCharacterRefusal`. In a solo party
// `use-item` zeroes recovery first, so readiness there is CanAct alone.
static bool memberReadyToAct(const Character &member) {
    return member.CanAct() && (!isRecruitedParty() || member.timeToRecovery <= 0_ticks);
}

// `wait-ticks n clock: game until: ready` - the wait a player does when a portrait lights up. Ticks one
// frame at a time with the same retail tick + noteThreatCause() as the clock: game loop (nothing zeroed, no lava
// skipped) and stops on the first frame a member can act. `member:` (0-based index or roster name) waits for that
// member alone; otherwise any member counts. `n` is the same game-tick bound as the clock: game loop. An `any` stop
// leaves a ready member in the active slot: when the active member is not the ready one, it takes the engine's own
// `switchToNextActiveCharacter()` (the call the engine makes itself when the active member can't act). A named stop
// does not touch the slot; the card selects that member with `select-character`, as a real portrait click would.
static bool execWaitUntilReady(EngineController &game, int n, const ScenarioStep &step, std::string *gapReason) {
    int memberIndex = -1;  // -1: any member
    if (auto memberIt = step.fields.find("member"); memberIt != step.fields.end() && !memberIt->second.empty()) {
        const std::string &arg = memberIt->second;
        char *end = nullptr;
        const long parsed = std::strtol(arg.c_str(), &end, 10);
        memberIndex = -2;  // unresolved
        if (end != arg.c_str() && *end == '\0') {
            if (parsed >= 0 && parsed < pParty->activeCharacterCount())
                memberIndex = static_cast<int>(parsed);
        } else {
            for (int i = 0; i < pParty->activeCharacterCount(); i++)
                if (ascii::noCaseEquals(pParty->pCharacters[i].name, arg))
                    memberIndex = i;
        }
        if (memberIndex == -2) {
            *gapReason = fmt::format("wait-ticks member '{}': not a party member (index 0-{} or a roster name).", arg,
                                     pParty->activeCharacterCount() - 1);
            return false;
        }
    }

    auto anyReady = [&]() {
        for (int i = 0; i < pParty->activeCharacterCount(); i++)
            if ((memberIndex < 0 || memberIndex == i) && memberReadyToAct(pParty->pCharacters[i]))
                return true;
        return false;
    };
    auto recoveryTable = [&]() {
        std::string table;
        for (int i = 0; i < pParty->activeCharacterCount(); i++) {
            const Character &c = pParty->pCharacters[i];
            table += fmt::format("{}{} {} {} ({} ticks left)", i ? ", " : "", i, c.name, c.CanAct() ? "can act" : "can't act",
                                 c.timeToRecovery.ticks());
        }
        return table;
    };

    const Time start = pParty->GetPlayingTime();
    const Time target = start + Duration::fromTicks(n);
    int frames = 0;
    while (!anyReady() && pParty->GetPlayingTime() < target && frames < n) { // frames < n: a frame that moves no clock still ends
        noteThreatCause();
        game.tick(1);
        frames++;
    }
    if (!anyReady()) {
        *gapReason = fmt::format("wait-ticks until: ready {}: nobody could act within {} game tick(s). Recovery: {}.",
                                 memberIndex < 0 ? "any member" : fmt::format("member {}", memberIndex), n, recoveryTable());
        return false;
    }

    auto activeReady = [&]() { return pParty->hasActiveCharacter() && memberReadyToAct(pParty->activeCharacter()); };
    if (!pParty->hasActiveCharacter() || (memberIndex < 0 && !activeReady()))
        pParty->switchToNextActiveCharacter();
    if (!pParty->hasActiveCharacter() || (memberIndex < 0 && !activeReady())) {
        *gapReason = fmt::format("wait-ticks until: ready: a member could act, but the engine left the active slot on {} - recovery: {}.",
                                 pParty->hasActiveCharacter() ? fmt::format("slot {}", pParty->activeCharacterIndex()) : "no one", recoveryTable());
        return false;
    }

    std::string ready;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        if (memberReadyToAct(pParty->pCharacters[i]))
            ready += fmt::format("{}{} {}", ready.empty() ? "" : ", ", i, pParty->pCharacters[i].name);
    MM_INFO("[ScenarioReplay] wait-ticks until=ready: waited {} game tick(s) in {} frame(s); ready: {}; active slot {} (member {}).",
                 (pParty->GetPlayingTime() - start).ticks(), frames, ready, pParty->activeCharacterIndex() + 1, pParty->activeCharacterIndex());
    return true;
}

// "ride a lift, let a door finish" - `advance-time` only grants game-minute granularity,
// coarser than the ride's own ~200-tick settle (measured peak ~131-138 ticks). Bounded well
// above that measured settle so a scripted card never needs to guess a bigger number than it means.
bool execWaitTicks(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("n");
    if (it == step.fields.end())
        it = step.fields.find("ticks");
    if (it == step.fields.end() || it->second.empty()) {
        *gapReason = "wait-ticks step has no 'n' field (the number of engine ticks to wait).";
        return false;
    }
    int n = scenarioInt(it->second);
    constexpr int kMaxWaitTicks = 1000;
    if (n <= 0) {
        *gapReason = "wait-ticks step's 'n' field must be a positive tick count.";
        return false;
    }
    if (n > kMaxWaitTicks) {
        *gapReason = fmt::format("wait-ticks {}: exceeds the {}-tick cap - split into multiple steps if you really need more.", n, kMaxWaitTicks);
        return false;
    }
    // `clock: game` waits until the PARTY CLOCK has moved n game ticks (128/s, what lava and recovery
    // count in), not n frames. A default frame is TraceFrameTimeMs = 100 ms = 12.8 ticks, so the default `wait-ticks 220`
    // is 2816 ticks of lava and of recovery. The default stays frame-counted: the corpus cards were recorded against it.
    auto clockIt = step.fields.find("clock");
    const bool clockGame = clockIt != step.fields.end() && clockIt->second == "game";
    auto untilIt = step.fields.find("until");
    if (untilIt != step.fields.end() && !untilIt->second.empty()) {
        if (!ascii::noCaseEquals(untilIt->second, "ready")) {
            *gapReason = fmt::format("wait-ticks: 'until' must be 'ready', not '{}'.", untilIt->second);
            return false;
        }
        if (!clockGame) {
            *gapReason = "wait-ticks until: ready counts the party clock - add clock: game.";
            return false;
        }
        return execWaitUntilReady(game, n, step, gapReason);
    }
    if (step.fields.contains("member")) {
        *gapReason = "wait-ticks: 'member' only applies with until: ready.";
        return false;
    }
    // A player sees every hit as it lands: the wait of the player's own party ends once it has lost a tenth of its hit points.
    const bool stopOnHit = playersParty();
    const int hpBefore = partyHpNow(), deathsBefore = partyDeathCount();
    auto beingHit = [&](int waited) {
        if (!stopOnHit || (hpBefore - partyHpNow() < partyMaxHp() / 10 && partyDeathCount() == deathsBefore))
            return false;
        const int hostile = hostileIndexWithin(2000.0f);
        *gapReason = fmt::format("wait-ticks: stopped after {} of {} - the party is being hit, hp {} -> {} of {}{}. Members: {}.", waited, n,
                                 hpBefore, partyHpNow(), partyMaxHp(),
                                 hostile >= 0 && actorSeen(pActors[hostile])
                                     ? fmt::format(", {} is {:.0f} units away", hostileRef(pActors[hostile], hostile),
                                                   distance3D(pActors[hostile].pos, pParty->pos))
                                     : std::string(),
                                 membersHpLine());
        return true;
    };
    if (clockGame) {
        const Time target = pParty->GetPlayingTime() + Duration::fromTicks(n);
        int frames = 0;
        for (; pParty->GetPlayingTime() < target && frames < n; frames++) { // frames < n: a frame that moves no clock still ends
            noteThreatCause();
            game.tick(1);
            if (beingHit(frames + 1))
                return false;
        }
        MM_INFO("[ScenarioReplay] wait-ticks clock=game: party clock advanced to {} ticks in {} frame(s).", pParty->GetPlayingTime().ticks(), frames);
        return true;
    }
    // a lift verdict needs a PEAK over the window, not endpoints (-> 3681), so trace the
    // party's z/sector and every moving door every 10 ticks instead of one bare tick(n).
    for (int done = 0; done < n;) {
        int chunk = std::min(stopOnHit ? 1 : 10, n - done);
        noteThreatCause();
        game.tick(chunk);
        done += chunk;
        if (beingHit(done))
            return false;
        if ((done % 10 != 0 && done != n) || uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor)
            continue;
        std::string moving;
        for (const BLVDoor &door : pIndoor->doors)
            if (door.state == DOOR_OPENING || door.state == DOOR_CLOSING)
                moving += fmt::format(" door{}:state{}", door.doorId, static_cast<int>(std::to_underlying(door.state)));
        MM_INFO("[WaitTrace] tick {} party ({:.0f},{:.0f},{:.0f}) sector {}{}", done, pParty->pos.x, pParty->pos.y, pParty->pos.z,
                     pIndoor->GetSector(pParty->pos), moving);
    }
    MM_INFO("[ScenarioReplay] wait-ticks: waited {} tick(s).", n);
    return true;
}

// the car deck of door 71 (face 1509, measured) and its centroid: the mean of the face's own vertices.
constexpr int kRideDeckFace = 1509;
// the centroid of any face on the current map (a car's deck, by `deck` field).
bool rideDoorFaceCentroid(int faceId, Vec3f *out) {
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor || faceId < 0 || static_cast<size_t>(faceId) >= pIndoor->faces.size())
        return false;
    const BLVFace &deck = pIndoor->faces[faceId];
    if (deck.vertexIds.empty())
        return false;
    Vec3f sum{};
    for (int16_t id : deck.vertexIds)
        sum = sum + pIndoor->vertices[id];
    *out = sum / static_cast<float>(deck.vertexIds.size());
    return true;
}
bool rideDoorDeckCentroid(Vec3f *out) {
    return rideDoorFaceCentroid(kRideDeckFace, out);
}

/**
 * @param door                          A door on the loaded indoor map.
 * @return                              The car's deck, the widest of the door's faces that a party can stand on, or -1.
 */
static int doorDeckFace(const BLVDoor &door) {
    int best = -1;
    float bestArea = 0;
    for (int j = 0; j < door.numFaces; j++) {
        const BLVFace &face = pIndoor->faces[door.pFaceIDs[j]];
        const float area = (face.boundingBox.x2 - face.boundingBox.x1) * (face.boundingBox.y2 - face.boundingBox.y1);
        if (face.facePlane.normal.z > 0.9f && !face.Ethereal() && area > bestArea) {
            bestArea = area;
            best = door.pFaceIDs[j];
        }
    }
    return best;
}

// the first door-`doorId` face other than the deck `deckFace` whose bounding box the segment `from`->`to` passes (XY), or -1.
// A TRIGGER face re-steps the car, so a leg that would cross one is not walked.
int rideDoorTriggerCrossed(const Vec3f &from, const Vec3f &to, int doorId, int deckFace) {
    auto door = std::ranges::find(pIndoor->doors, static_cast<uint32_t>(doorId), &BLVDoor::doorId);
    if (door == pIndoor->doors.end())
        return -1;
    for (int j = 0; j < door->numFaces; j++) {
        const int16_t faceId = door->pFaceIDs[j];
        if (faceId == deckFace)
            continue;
        const BBoxf &box = pIndoor->faces[faceId].boundingBox;
        for (int s = 0; s <= 32; s++) {
            const float t = s / 32.0f;
            if (box.containsXY(from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t))
                return faceId;
        }
    }
    return -1;
}

// (PM ruling #5): walks to `at` within kRideArrivalRadius at WALKING pace, one burst per attempt. Shift held clears
// PARTY_FLAGS_2_RUNNING under AlwaysRun (KeyboardInputHandler.cpp). walkForward runs each burst dry and cuts it at the frame nearest
// `at`. `stalled` is set when the walker refuses the burst.
bool rideBurstWalkTo(EngineController &game, const Vec3f &at, bool *stalled) {
    for (int attempt = 0; attempt < 3 && planarDistance(pParty->pos, at) > kRideArrivalRadius; attempt++) {
        turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, at)));
        // The dry run reads the run flag before any frame runs, so it is cleared here; the Shift held through the burst keeps it cleared.
        pParty->uFlags2 &= ~PARTY_FLAGS_2_RUNNING;
        // Frames to cover the leg, counted at 30 u a frame (a little under the measured 36-39 u walking step), plus two spare.
        const int ticks = static_cast<int>(planarDistance(pParty->pos, at) / 30.0f) + 2;
        game.pressKey(PlatformKey::KEY_SHIFT);
        walkForward(game, ticks, &at, kRideArrivalRadius, /*leaveScreensOpen=*/false, /*allowSurvivableDrop=*/false);
        game.releaseKey(PlatformKey::KEY_SHIFT);
        if (g_lastBurstRefused) {
            *stalled = true;
            break;
        }
    }
    return planarDistance(pParty->pos, at) <= kRideArrivalRadius;
}

// `ride-door` - board a door car and ride it the way a player does: wait for the car to stop moving, walk onto the
// board point, STAND STILL (no movement input) until the car has settled (its door is at rest and the party's z has stopped
// changing), then walk to the caller's fixed step-off point. Fields: `door` (the car's door id), `x`/`y`/`z` (the board point),
// `off_x`/`off_y`/`off_z` (the step-off point). Before this verb a walk kept issuing movement input while the car carried the
// party, so the pose on top depended on when the party boarded (D=0/300/900/2000 measurement).
// Bounded: a car that never settles, or a party that is not on it afterwards, is a named gap, never a hang.
bool execRideDoor(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor) {
        *gapReason = "ride-door: needs an indoor map with the car's door on it.";
        return false;
    }
    auto number = [&](const char *key, float *out) {
        auto it = step.fields.find(key);
        if (it == step.fields.end() || it->second.empty())
            return false;
        *out = std::strtof(it->second.c_str(), nullptr);
        return true;
    };
    auto doorIt = step.fields.find("door");
    if (doorIt == step.fields.end() || doorIt->second.empty()) {
        *gapReason = "ride-door step has no 'door' field (the car's door id).";
        return false;
    }
    const uint32_t doorId = static_cast<uint32_t>(scenarioInt(doorIt->second));
    auto found = std::ranges::find(pIndoor->doors, doorId, &BLVDoor::doorId);
    if (g_publicView && (found == pIndoor->doors.end() || !doorInPublicView(*found))) {
        *gapReason = fmt::format("ride-door: {}.", kUnseenTargetRefusal);
        return false;
    }
    if (found == pIndoor->doors.end()) {
        *gapReason = fmt::format("ride-door: door {} is not on this map.", doorId);
        return false;
    }
    const size_t doorIndex = static_cast<size_t>(found - pIndoor->doors.begin());
    Vec3f board, offPoint;
    const bool pointsGiven = step.fields.contains("x") || step.fields.contains("off_x");  // without them the car's own deck is both
    if (pointsGiven && (!number("x", &board.x) || !number("y", &board.y) || !number("z", &board.z) || !number("off_x", &offPoint.x) ||
                        !number("off_y", &offPoint.y) || !number("off_z", &offPoint.z))) {
        *gapReason = "ride-door step needs x, y, z (the board point) and off_x, off_y, off_z (the step-off point), or neither.";
        return false;
    }
    // `deck` names the deck face whose centre is leg A (default: door 71's face 1509). `deck: none` skips leg A for a car
    // that lands on its own floor (door 72, ruling #2): the party is left where the car settled, and leg B walks from there.
    const auto deckField = step.fields.find("deck");
    const bool walkCentre = deckField == step.fields.end() || deckField->second != "none";
    const int deckFace = deckField != step.fields.end() && walkCentre ? scenarioInt(deckField->second)
                         : pointsGiven                                ? kRideDeckFace
                                                                      : doorDeckFace(*found);
    if (!pointsGiven && (!walkCentre || !rideDoorFaceCentroid(deckFace, &board))) {
        *gapReason = fmt::format("ride-door: door {} has no deck a party can stand on, so it needs x, y, z and off_x, off_y, off_z.", doorId);
        return false;
    }
    // the deck must be one of THIS door's faces. Face 1509 is Castle of Fire's door-71 deck; on the Plane of Earth it is an
    // unrelated face 6845 u from car 71, and leg A walked toward it. Refused before boarding, so the car is not ridden for nothing.
    if (walkCentre && std::find(found->pFaceIDs, found->pFaceIDs + found->numFaces, deckFace) == found->pFaceIDs + found->numFaces) {
        *gapReason = fmt::format("ride-door: deck face {} is not one of door {}'s faces on {}{} - name the car's deck with `deck: <face id>`, "
                                 "or `deck: none` for a car that lands on its own floor.",
                                 deckFace, doorId, pMapTable->pInfos[engine->_currentLoadedMapId].name,
                                 deckField == step.fields.end() ? " (the default deck is Castle of Fire's door 71)" : "");
        return false;
    }
    // The ride's own walks get a fresh walk deadline: a stale one left by an earlier `go-to` makes `walkTowards` refuse at once.
    WalkDeadlineScope deadline(60);
    auto moving = [&]() {
        const DoorState st = pIndoor->doors[doorIndex].state;
        return st == DOOR_OPENING || st == DOOR_CLOSING;
    };
    auto partyOnCar = [&]() {
        for (int j = 0; j < pIndoor->doors[doorIndex].numFaces; j++)
            if (pIndoor->doors[doorIndex].pFaceIDs[j] == pParty->floor_face_id)
                return true;
        return false;
    };
    constexpr int kMaxSettleTicks = 1200;
    constexpr int kQuietTicks = 8;      // the car at rest and the party's z still for this many ticks
    constexpr int kNoMotionTicks = 24;  // a car that never starts moving is settled after this (no motion to wait out)

    // Board only once the car is at rest: a step onto it while it moves does not toggle it (a TRIGGER during motion is
    // ignored), so the boarding would otherwise depend on where the car happened to be.
    int waitedForRest = 0;
    for (; waitedForRest < kMaxSettleTicks && moving(); waitedForRest++) {
        noteThreatCause();
        game.tick(1);
    }
    if (moving()) {
        *gapReason = fmt::format("ride-door: door {} still moving after {} tick(s) - it never came to rest before boarding.", doorId,
                                 kMaxSettleTicks);
        return false;
    }
    // The approach is the card's own `go-to` (navmesh route), not one straight walk leg: the board point can be far away.
    auto goToXyz = [&](const Vec3f &at) { return execGoToContinuing(game, goToPointStep(at, {}), ctx, gapReason); };
    // Boarded = the party stands on any of door `door`'s own faces, car at rest or already moving (rule). A party
    // already aboard is not walked again; otherwise the approach is the card's own go-to, finished by the walker's short walk.
    if (!partyOnCar()) {
        if (!goToXyz(board))
            return false;
        // `go-to` counts a leg within 150 units as arrived, so it can stop short: finish the last stretch with the walker's own walk.
        if (!partyOnCar() && planarDistance(pParty->pos, board) > 40.0f)
            walkTowards(game, board, 40.0f, 8);
    }
    if (!partyOnCar()) {
        *gapReason = fmt::format("ride-door: not boarded - the approach ended ({:.0f},{:.0f},{:.0f}) {:.0f} units from the board point ({:.0f},{:.0f},{:.0f}), off door {}'s faces.",
                                 pParty->pos.x, pParty->pos.y, pParty->pos.z, planarDistance(pParty->pos, board), board.x, board.y, board.z, doorId);
        return false;
    }
    MM_INFO("[ScenarioReplay] ride-door {}: boarded at ({:.0f},{:.0f},{:.0f}) on face {} after {} rest tick(s); door state {}",
                 doorId, pParty->pos.x, pParty->pos.y, pParty->pos.z, pParty->floor_face_id, waitedForRest,
                 magic_enum::enum_name(pIndoor->doors[doorIndex].state));

    // Stand still: no movement input from here until the car has settled.
    float lastZ = pParty->pos.z;
    int quiet = 0, settleTicks = 0;
    bool sawMotion = false;
    DoorState lastState = pIndoor->doors[doorIndex].state;
    for (; settleTicks < kMaxSettleTicks; settleTicks++) {
        noteThreatCause();
        game.tick(1);
        const bool doorMoving = moving();
        sawMotion |= doorMoving;
        const bool zStill = std::abs(pParty->pos.z - lastZ) < 0.5f;
        lastZ = pParty->pos.z;
        quiet = (!doorMoving && zStill) ? quiet + 1 : 0;
        if (pIndoor->doors[doorIndex].state != lastState) {
            MM_INFO("[ScenarioReplay] ride-door {}: tick {} door {} -> {} (party z {:.0f})", doorId, settleTicks + 1,
                         magic_enum::enum_name(lastState), magic_enum::enum_name(pIndoor->doors[doorIndex].state), pParty->pos.z);
            lastState = pIndoor->doors[doorIndex].state;
        }
        if (quiet >= kQuietTicks && (sawMotion || settleTicks + 1 >= kNoMotionTicks))
            break;
    }
    settleTicks++;
    if (quiet < kQuietTicks) {
        *gapReason = fmt::format("ride-door: door {} did not settle within {} tick(s) (state {}, party z {:.0f}).", doorId, kMaxSettleTicks,
                                 magic_enum::enum_name(pIndoor->doors[doorIndex].state), pParty->pos.z);
        return false;
    }
    if (!partyOnCar()) {
        *gapReason = fmt::format("ride-door: the party is not on door {} after it settled (at ({:.0f},{:.0f},{:.0f}) on face {}).", doorId,
                                 pParty->pos.x, pParty->pos.y, pParty->pos.z, pParty->floor_face_id);
        return false;
    }
    MM_INFO("[ScenarioReplay] ride-door {}: settled after {} tick(s) at ({:.0f},{:.0f},{:.0f}) on face {}", doorId, settleTicks,
                 pParty->pos.x, pParty->pos.y, pParty->pos.z, pParty->floor_face_id);

    // Walk off to the fixed step-off point, as the card's own go-to would.
    // A straight walk, not a navmesh route: the step-off point is on the same car plate (face 1509, itself a TRIGGER face), and a route
    // that leaves the plate for the rim re-steps a trigger and sends the car down under the party (measured: falls off the west edge).
    // The arrival radius is kRideArrivalRadius (20 u), not go-to's 150: every pair of exits is then within 2x that of each other (triangle inequality).
    // Two legs (PM ruling). Leg A walks to the centroid of the car deck, so every boarding pose reaches the same interior
    // point first. Leg B walks from there to the caller's point, unless the straight segment crosses another door-71 face (a TRIGGER
    // face re-steps the car); then the exit is the centroid and leg B is not walked. `deck` (parsed above) picks leg A's face.
    Vec3f deck;
    if (walkCentre && !rideDoorFaceCentroid(deckFace, &deck)) {
        *gapReason = fmt::format("ride-door: car deck face {} is not on this map.", deckFace);
        return false;
    }
    bool stalled = false;
    auto gapAt = [&](const Vec3f &goal, const char *leg) {
        const std::string why = stalled ? diagnoseStall(pParty->pos, goal)
                                        : fmt::format("the bursts ended short of it, walking pace {:.1f} u a frame", g_lastExpectedTravelPerTick);
        *gapReason = fmt::format("ride-door: leg {} to ({:.0f},{:.0f},{:.0f}) not reached within {:.0f} u - stopped at ({:.0f},{:.0f},{:.0f}), {:.0f} u away: {}.",
                                 leg, goal.x, goal.y, goal.z, kRideArrivalRadius, pParty->pos.x, pParty->pos.y, pParty->pos.z,
                                 planarDistance(pParty->pos, goal), why);
    };
    if (walkCentre && !rideBurstWalkTo(game, deck, &stalled)) {
        gapAt(deck, "A (deck centre)");
        return false;
    }
    Vec3f exitAt = walkCentre ? deck : pParty->pos;
    if (!pointsGiven) {
        offPoint = deck;
    } else if (const int crossed = rideDoorTriggerCrossed(pParty->pos, offPoint, doorId, deckFace); crossed < 0) {
        if (!rideBurstWalkTo(game, offPoint, &stalled)) {
            gapAt(offPoint, "B (step-off)");
            return false;
        }
        exitAt = offPoint;
    } else {
        MM_INFO("[ScenarioReplay] ride-door {}: leg B skipped - the segment to the step-off point crosses door {} face {}; exit at the deck centre.",
                     doorId, doorId, crossed);
    }
    MM_INFO("[ScenarioReplay] ride-door {}: exit at ({:.0f},{:.0f},{:.0f}) on face {} (step-off point {})", doorId, pParty->pos.x, pParty->pos.y,
                 pParty->pos.z, pParty->floor_face_id, exitAt == offPoint ? "reached" : "not walked");
    return true;
}

// idol-run 2026-09-09: rest and heal 8 hours the way a player does - the HUD's Rest button, then the rest
// screen's own "Rest & Heal" button (UIMSG_Rest8Hour: takes food, resets days_played_without_rest, heals),
// then wait the eight game hours out and leave the screen. Refuses honestly when the game would ("You
// don't have enough food to rest").
bool restOnce(EngineController &game, std::string *gapReason);

// `until: <weekday>` (steward 2026-09-11): rest, eight hours at a time, until that day of the week -
// what a player does for a ship that sails on Tuesdays and Thursdays when it is Friday. Bounded at
// three weeks of rests; each rest still needs food and no hostile nearby, exactly like one rest.
bool execRest(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    // `times: N` - N rests of eight hours, each needing food and safety like one rest.
    if (auto timesIt = step.fields.find("times"); timesIt != step.fields.end() && !timesIt->second.empty()) {
        int times = std::max(1, scenarioInt(timesIt->second));
        for (int k = 0; k < times; k++)
            if (!restOnce(game, gapReason))
                return false;
        return true;
    }
    auto untilIt = step.fields.find("until");
    if (untilIt == step.fields.end() || untilIt->second.empty())
        return restOnce(game, gapReason);
    static const char *kWeekdays[7] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
    int target = -1;
    for (int d = 0; d < 7; d++)
        if (ascii::noCaseEquals(untilIt->second, kWeekdays[d]))
            target = d;
    if (target < 0) {
        *gapReason = fmt::format("rest: 'until' must name a weekday (Monday..Sunday), not '{}'.", untilIt->second);
        return false;
    }
    int rests = 0;
    while (pParty->uCurrentDayOfMonth % 7 != target) {
        if (++rests > 21 * 3) {
            *gapReason = fmt::format("rest: {} rests and it is still not {} - giving up.", rests - 1, kWeekdays[target]);
            return false;
        }
        if (!restOnce(game, gapReason))
            return false;
    }
    MM_INFO("[ScenarioReplay] rest until {}: {} rest(s), today is {}", kWeekdays[target], rests,
                 kWeekdays[pParty->uCurrentDayOfMonth % 7]);
    return true;
}

// (A1): the ONE predicate behind every refusal `rest` gives BEFORE it presses anything; `restOnce`
// and the situation card's `rest` row both call it, so the card can never say "allowed" for a rest the verb
// then refuses. Empty string = allowed; otherwise the verb's own words.
std::string restRefusal() {
    if (current_screen_type != SCREEN_GAME)
        return "rest: you are not out in the world right now - leave the current screen first (click-ui leave-building, or press-key ESCAPE).";
    if (pParty->GetFood() < std::max(1, foodRequiredToRest))
        return fmt::format("rest: not enough food to rest (have {}, need {}) - the game refuses too.",
                           pParty->GetFood(), std::max(1, foodRequiredToRest));
    if (CheckActors_proximity()) {
        // name who blocks it (same predicate as CheckActors_proximity) so the card's author sees id/name/distance.
        float radius = uCurrentlyLoadedLevelType == LEVEL_INDOOR ? 2560.0f : 5120.0f;
        std::string who;
        for (size_t i = 0; i < pActors.size(); i++) {
            Actor &a = pActors[i];
            float d = (a.pos - pParty->pos).length();
            if (d >= radius || a.aiState == Dead || a.aiState == Dying || a.aiState == Removed || a.aiState == Disabled ||
                a.aiState == Materializing || !(a.ActorEnemy() || a.GetActorsRelation(0) != HOSTILITY_FRIENDLY))
                continue;
            who += fmt::format(" #{} '{}' {:.0f}u;", i,
                               a.monsterId != MONSTER_INVALID ? pMonsterStats->infos[a.monsterId].internalName : "?", d);
        }
        return fmt::format("rest: there are hostile enemies near (within {:.0f} units, {}) - the game refuses to rest here; fight them or walk "
                           "away first. Blocking:{}",
                           radius, uCurrentlyLoadedLevelType == LEVEL_INDOOR ? "indoors" : "outdoors", who);
    }
    // The other two gates of the Rest button (Game.cpp UIMSG_RestWindow), named instead of "the screen did
    // not open" (measured: the anointed-potion card resting on Ravenshore's pier, which is over water).
    if (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER)
        return "rest: the party is standing over water (a pier, a ford) - the game refuses to rest here; step onto dry ground first.";
    if (pParty->uFlags & PARTY_FLAG_AIRBORNE)
        return "rest: the party is in the air - the game refuses to rest here; land first.";
    if (pParty->bTurnBasedModeOn)
        return "rest: turn-based mode is on - the game refuses to rest in it; leave it first (press-key RETURN).";
    return {};
}

bool restOnce(EngineController &game, std::string *gapReason) {
    if (std::string refusal = restRefusal(); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }
    int daysBefore = pParty->days_played_without_rest;
    const int foodBefore = pParty->GetFood();
    const int64_t minutesBefore = pParty->GetPlayingTime().toMinutes();
    game.pressGuiButton("Game_Rest");
    game.tick(5);
    if (current_screen_type != SCREEN_REST) {
        *gapReason = "rest: the rest screen did not open (enemies nearby? the game refuses to rest in danger).";
        return false;
    }
    game.pressGuiButton("Rest_RestAndHeal");
    game.tick(5);
    int spun = 0;
    while (currentRestType != REST_NONE && spun < 4000) {
        game.tick(1);
        spun++;
    }
    if (current_screen_type == SCREEN_REST) {  // the screen closes itself when the sleep ends; ESC from the world opens the game menu
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(5);
    }
    MM_INFO("[ScenarioReplay] rest: days_without_rest {} -> {}, food now {}, screen {}",
                 daysBefore, static_cast<int>(pParty->days_played_without_rest), pParty->GetFood(), situationScreenName());
    // Monsters that come up to a sleeping party wake it, and the sleep heals nobody.
    if (const int64_t slept = pParty->GetPlayingTime().toMinutes() - minutesBefore; slept < 8 * 60 - 5) {
        const std::string who = restRefusal();
        // The game wakes one member for the encounter (Game.cpp, UIMSG_Rest8Hour). The others sleep on until a hit wakes them.
        const bool asleep = std::ranges::any_of(pParty->pCharacters, [](const Character &c) { return c.conditions.has(CONDITION_SLEEP); });
        *gapReason = fmt::format("rest: interrupted after {} game minutes of 480, monsters came up and the rest healed nobody{}{}{}; members: {}", slept,
                                 who.empty() ? "" : " - ", who,
                                 asleep ? ". The game woke one member, the others sleep until a hit wakes them" : "", membersHpLine());
        return false;
    }
    g_lastMacroName = "rest";
    g_lastMacroConsequence = fmt::format("rested 8 hours: food {} -> {}; members: {}", foodBefore, pParty->GetFood(), membersHpLine());
    return true;
}

// (recruitment epic H1): what a retail player does waiting for a sailing day
// INDOORS - rent a room at a real tavern, night after night, until a named weekday - where the
// outdoor `rest`'s own `until:` loop (steward 2026-09-11, just above) is honestly refused by a
// nearby hostile at Mist's dock (`rest: there are hostile enemies near`, the exact wall C2's
// dragon-egg cards hit, stop rule). Each night is the SAME `click-world`+`dialog-choice`
// pair a scripted card already drives one night at a time - this just repeats that pair, bounded,
// so a card no longer needs to hand-author N identical steps for a wait whose length depends on
// which day the party happens to arrive.
// (A1): the tavern's own rent-a-room gold check (Tavern.cpp restDialogue), run before the night is
// picked, for the tavern window that is open right now. Shared with the situation card's `rent-room` row.
std::string rentRoomRefusal(const std::string &innName) {
    if (!window_SpeakInHouse)
        return {};
    int price = PriceCalculator::tavernRoomCostForPlayer(&pParty->activeCharacter(), houseTable[window_SpeakInHouse->houseId()]);
    if (pParty->GetGold() < price)
        return fmt::format("rent-room: the party can't afford {} gold for a room at '{}' (has {}).", price, innName, pParty->GetGold());
    return {};
}

bool execRentRoom(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto innIt = step.fields.find("inn");
    if (innIt == step.fields.end() || innIt->second.empty()) {
        *gapReason = "rent-room step is missing an 'inn' field.";
        return false;
    }
    // Without `until` the party rents one night, the same as taking the tavern's rent option once.
    auto untilIt = step.fields.find("until");
    const bool oneNight = untilIt == step.fields.end() || untilIt->second.empty();
    static const char *kWeekdays[7] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
    int target = -1;
    if (!oneNight) {
        for (int d = 0; d < 7; d++)
            if (ascii::noCaseEquals(untilIt->second, kWeekdays[d]))
                target = d;
        if (target < 0) {
            *gapReason = fmt::format("rent-room: 'until' must name a weekday (Monday..Sunday), not '{}'.", untilIt->second);
            return false;
        }
    }

    ScenarioStep clickWorldStep;
    clickWorldStep.fields["mark"] = innIt->second;

    int nights = 0;
    while (oneNight ? nights < 1 : pParty->uCurrentDayOfMonth % 7 != target) {
        if (nights >= 7) {
            *gapReason = fmt::format("rent-room: {} night(s) rented at '{}' and it is still not {} - giving up.",
                                     nights, innIt->second, kWeekdays[target]);
            return false;
        }
        // A prior night's rent may have left the party back in the world (the common case, the
        // rest screen closing itself) or still standing in the tavern's own dialogue (measured:
        // not observed, but read before assuming) - only walk through the door again when needed.
        if (!window_SpeakInHouse && !execClickWorld(game, clickWorldStep, gapReason))
            return false;

        // Select the option by its real dialogue id, not a hardcoded index - a house whose main
        // dialogue doesn't offer DIALOGUE_TAVERN_REST at all (not a tavern, e.g. The Adventurer's
        // Inn, R4 - its own listDialogueOptions() is always empty) GAPs honestly here
        // instead of misfiring dialog-choice 0 against whatever that house's slot 0 actually is.
        std::vector<DialogueId> options = window_SpeakInHouse ? window_SpeakInHouse->listDialogueOptions() : std::vector<DialogueId>();
        auto rentIt = std::ranges::find(options, DIALOGUE_TAVERN_REST);
        if (rentIt == options.end()) {
            *gapReason = fmt::format("rent-room: '{}' has no rent-a-room option - it is not a tavern.", innIt->second);
            return false;
        }
        if (std::string refusal = rentRoomRefusal(innIt->second); !refusal.empty()) {
            *gapReason = std::move(refusal);
            return false;
        }
        ScenarioStep dialogChoiceStep;
        dialogChoiceStep.fields["index"] = std::to_string(std::distance(options.begin(), rentIt));
        if (!execDialogChoice(game, dialogChoiceStep, gapReason))
            return false;
        nights++;
    }
    MM_INFO("[ScenarioReplay] rent until {}: {} night(s), today is {} {}:00", oneNight ? "one night" : kWeekdays[target], nights,
                 kWeekdays[pParty->uCurrentDayOfMonth % 7], pParty->uCurrentHour);
    return true;
}

// the refusals of a temple heal for the active member, the twin of rentRoomRefusal. Needs the temple window open.
static std::string templeHealRefusal(HouseId temple) {
    const Character &member = pParty->activeCharacter();
    if (!static_cast<GUIWindow_Temple *>(window_SpeakInHouse.get())->isPlayerHealableByTemple(member))
        return fmt::format("heal-at: {} is already at full hp, sp and condition - the temple refuses to heal him.", member.name);
    int price = PriceCalculator::templeHealingCostForPlayer(&member, houseTable[temple].fPriceMultiplier);
    if (pParty->GetGold() < price)
        return fmt::format("heal-at: the party can't afford {} gold for a heal at '{}' (has {}).", price, houseTable[temple].name, pParty->GetGold());
    return {};
}

static int partySlotOf(std::string_view arg);

// heal-at walks the party into the named temple and takes its heal option for the active member. The temple's own
// healDialogue does the healing and takes the gold, so no hp or gold is written here.
// an optional `member` (a party slot or roster name) is selected first, so the heal is for that member.
bool execHealAt(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto placeIt = step.fields.find("place");
    if (placeIt == step.fields.end() || placeIt->second.empty()) {
        *gapReason = "heal-at step is missing a 'place' field (the temple's house name).";
        return false;
    }
    if (step.fields.contains("member") && partySlotOf(step.fields.at("member")) < 1) {
        *gapReason = fmt::format("heal-at member '{}': not a real party slot (1-{}) or roster name.", step.fields.at("member"),
                                 pParty->activeCharacterCount());
        return false;
    }

    ScenarioStep clickWorldStep;
    clickWorldStep.fields["mark"] = placeIt->second;
    if (!window_SpeakInHouse && !execClickWorld(game, clickWorldStep, gapReason))
        return false;
    if (!window_SpeakInHouse) {
        *gapReason = fmt::format("heal-at: the party did not get into '{}'.", placeIt->second);
        return false;
    }
    const HouseId temple = window_SpeakInHouse->houseId();
    if (!ascii::noCaseEquals(houseTable[temple].name, placeIt->second)) {
        *gapReason = fmt::format("heal-at: the open window is '{}', not '{}'.", houseTable[temple].name, placeIt->second);
        return false;
    }
    if (window_SpeakInHouse->buildingType() != HOUSE_TYPE_TEMPLE) {
        *gapReason = fmt::format("heal-at: '{}' is not a temple.", placeIt->second);
        return false;
    }

    std::vector<DialogueId> options = window_SpeakInHouse->listDialogueOptions();
    auto healIt = std::ranges::find(options, DIALOGUE_TEMPLE_HEAL);
    if (healIt == options.end()) {
        *gapReason = fmt::format("heal-at: '{}' has no heal option on its main dialogue.", placeIt->second);
        return false;
    }
    // The member is picked inside the temple, where the portrait click takes the dead and the unconscious too.
    if (step.fields.contains("member") && !selectMemberOnPortrait(step.fields.at("member"), gapReason))
        return false;
    if (std::string refusal = templeHealRefusal(temple); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }
    ScenarioStep dialogChoiceStep;
    dialogChoiceStep.fields["index"] = std::to_string(std::distance(options.begin(), healIt));
    return execDialogChoice(game, dialogChoiceStep, gapReason);
}


// (quest rung): opens a real NPC-proximity dialogue (`SCREEN_NPC_DIALOGUE`, the same
// window S'ton's auto-triggered dialogue uses) by npc id directly, via `initializeNPCDialogue` -
// the exact function `EVENT_SpeakNPC`'s own interpreter case calls (EvtInterpreter.cpp). Needed
// because unlike S'ton (a local `OnTimer` trigger, ), the quest-giver NPCs this rung
// drives (Rohtnax, Isthric) have no proven proximity/timer trigger on the fork - unlike
// `walk-to`, this never claims to model real player movement or an in-world click, only the
// dialogue-open call any of those mechanisms bottom out in.
//
// quest NPCs above are named individuals resolvable in `pNPCStats->pNPCData`, but a
// promoted crowd peasant (`_461103_load_level_sub` promotion) lives in the disjoint
// `pAdditionalNPC`/npcId>=5000 range under a RANDOM generated name (`grng->randomSample`,
// NPCTable.cpp) - unresolvable by name and non-deterministic across runs either way. An optional
// `species` field sidesteps both: resolve the MonsterId, then find the first ALREADY-PROMOTED
// actor of that species (same `npcId != 0` condition `GAME_TEST(MM8, TierALizardmanPeasantAlso
// OpensDedicatedDialogueScreen)` checks) - deterministic across runs since promotion order
// follows the fixed map's actor list, not RNG. Passes the actor pointer through (unlike the
// `npc` path above) since the catch-phrase fallback these NPCs need (`currentSpeakingActor`,
// UIDialogue.cpp) reads it.
//
// Unlike `encounter-enemy`/`spawn`'s free-text `monster` field, this does NOT resolve via
// `GetMonsterIDByName` - MM8's real `MonsterId` enum labels (e.g. `MONSTER_ANGEL_A` for id 1)
// are stale MM7-authored names that don't describe what today's MM8 data actually ships at that
// slot (same class of enum/data mismatch as `ItemId`'s documented block-shift,
// project notes), and `internalMonsterName` (what
// `GetMonsterIDByName` actually matches against) is a separate, still-unaudited field - measured
// live, "Lizardman Peasant" does not match it. A bare numeric MonsterId sidesteps both, same
// escape-hatch idiom `resolveItemIdByName` already uses for the identical reason.
// steward 2026-09-09 (play mode): a player talks to someone who is actually in front of them -
// the NPC listed in the house screen the party is standing in, or an actor of that NPC within
// the engine's own interaction range. Opening the dialogue by id from anywhere let a quest be
// turned in from inside another dungeon (measured: Hiss thanked the party for the Idol while it
// stood in the Abandoned Temple), and the ladder counted it.
bool npcInReach(int npcId, std::string *why, bool *atDoorOnly) {
    bool present = npcId == g_mapGreeterNpcId;
    if (current_screen_type == SCREEN_HOUSE) {
        for (const HouseNpcDesc &desc : houseNpcs)
            if (desc.npc && desc.npc->name == pNPCStats->pNPCData[npcId].name)
                present = true;
    }
    if (!present) {
        float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
        for (Actor &actor : pActors)
            if (actor.npcId == npcId && !actor.IsNotAlive() && (actor.pos - pParty->pos).length() <= maxDist)
                present = true;
    }
    // The NPC's own house, with the party at its door: the serve loop reloads a save between
    // steps and a save never restores the house screen, so `click-world` then `speak-npc` -
    // the model's own two-round entry - reads as "outside" on the second round even though the
    // party is standing at that very door (measured: 16 refusals in a row, first Qwen run on
    // the go-to grammar). Being at the door is the honest precondition either way.
    if (atDoorOnly)
        *atDoorOnly = false;
    if (!present) {
        HouseId home = pNPCStats->pNPCData[npcId].house;
        float dist = 0;
        if (home != HOUSE_INVALID && houseDistanceForClickWorld(houseTable[home].name, &dist) &&
            dist <= clickWorldReach()) {
            present = true;
            if (atDoorOnly)
                *atDoorOnly = true;
        }
    }
    if (!present)
        *why = fmt::format("they are not in front of you - {}",
                           current_screen_type == SCREEN_HOUSE
                               ? "this house's own people are listed in npcs"
                               : "you are not at their house and no such person stands within reach");
    return present;
}

// House 185 is the Dagger Wound Adventurer's Inn, whose bench holds rosters 1 and 7 on a new game.
bool daggerWoundInnOpen() {
    return window_SpeakInHouse && window_SpeakInHouse->houseId() == HouseId(185);
}

// Whether the loaded outdoor map has a door into house 185, the same houses `writeSituationJson` lists.
bool daggerWoundInnOnThisMap() {
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR)
        return false;
    for (const BSPModel &model : pOutdoor->pBModels) {
        for (const BLVFace &face : bmodelFaces(model)) {
            if (face.eventId == 0 || !engine->_localEventMap.hasEvent(face.eventId))
                continue;
            for (const EvtInstruction &ins : engine->_localEventMap.function(face.eventId)) {
                if (ins.opcode == EVENT_SpeakInHouse && ins.data.house_id == HouseId(185))
                    return true;
                if (ins.opcode == EVENT_MoveToMap && ins.data.move_map_descr.house_id == HouseId(185))
                    return true;
            }
        }
    }
    return false;
}

// Every NPC whose topic slot holds roster `rosterId`'s join topic, in table order. NPCTopics.cpp's 601-649
// band: topic = 600 + roster row.
std::vector<std::pair<int, DialogueId>> joinTopicHolders(int rosterId) {
    constexpr int kJoinTopicBase = 600;
    const DialogueId lines[] = {DIALOGUE_SCRIPTED_LINE_1, DIALOGUE_SCRIPTED_LINE_2, DIALOGUE_SCRIPTED_LINE_3,
                                DIALOGUE_SCRIPTED_LINE_4, DIALOGUE_SCRIPTED_LINE_5, DIALOGUE_SCRIPTED_LINE_6};
    int joinTopic = kJoinTopicBase + rosterId;
    std::vector<std::pair<int, DialogueId>> holders;
    for (size_t id = 1; id < pNPCStats->pNPCData.size(); id++) {
        NPCData &npc = pNPCStats->pNPCData[id];
        const unsigned int *slots[] = {&npc.dialogue_1_evt_id, &npc.dialogue_2_evt_id, &npc.dialogue_3_evt_id,
                                       &npc.dialogue_4_evt_id, &npc.dialogue_5_evt_id, &npc.dialogue_6_evt_id};
        for (int slot = 0; slot < 6; slot++)
            if (static_cast<int>(*slots[slot]) == joinTopic)
                holders.emplace_back(static_cast<int>(id), lines[slot]);
    }
    return holders;
}

bool execSpeakNpc(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto speciesIt = step.fields.find("species");
    if (speciesIt != step.fields.end()) {
        const std::string &speciesField = speciesIt->second;
        MonsterId monsterId = MONSTER_INVALID;
        if (!speciesField.empty() && std::ranges::all_of(speciesField, [](char c) {
                return c >= '0' && c <= '9';
            }))
            monsterId = static_cast<MonsterId>(scenarioInt(speciesField));
        if (monsterId == MONSTER_INVALID) {
            *gapReason = fmt::format("speak-npc species '{}' doesn't resolve to a known MonsterId "
                                      "(pass the numeric id - real MM8 MonsterId enum labels don't "
                                      "describe today's data, see this function's own comment).", speciesField);
            return false;
        }
        for (Actor &actor : pActors) {
            if (actor.monsterInfo.id != monsterId || actor.npcId == 0)
                continue;
            initializeNPCDialogue(actor.npcId, false, &actor);
            game.tick(3);
            return true;
        }
        *gapReason = fmt::format("speak-npc species '{}' has no promoted (npcId != 0) actor on the current map.", speciesField);
        return false;
    }

    auto it = step.fields.find("npc");
    std::string npcName = it != step.fields.end() ? it->second : "";
    // a bare numeric `npc` is the npc table index - two npcs can share a name ("Elgar Fellmoon" is
    // npc 3 AND npc 53, the tail's), and the by-name lookup returns the first.
    int npcId = !npcName.empty() && std::ranges::all_of(npcName, [](char c) { return c >= '0' && c <= '9'; })
                    ? scenarioInt(npcName)
                    : resolveNpcIdByName(npcName);
    // a name two npcs share means the one the player can click: the one standing in the open house, else the one
    // in reach (an actor beside the party, or the party at their door). The first in the table was npc 3, the Merchanthouse
    // Fellmoon, while the Council Chamber's Fellmoon (npc 53) stood in the room - and his fleet quest could not be taken.
    if (npcId > 0 && npcId < static_cast<int>(pNPCStats->pNPCData.size()) && pNPCStats->pNPCData[npcId].name == npcName) {
        int better = 0;
        if (current_screen_type == SCREEN_HOUSE)
            for (const HouseNpcDesc &desc : houseNpcs)
                if (!better && desc.npc && desc.npc->name == npcName)
                    better = static_cast<int>(desc.npc - pNPCStats->pNPCData.data());
        if (!better && current_screen_type != SCREEN_HOUSE) {
            for (int i = 1; i < static_cast<int>(pNPCStats->pNPCData.size()) && !better; i++) {
                std::string unused;
                if (pNPCStats->pNPCData[i].name == npcName && npcInReach(i, &unused))
                    better = i;
            }
        }
        if (better > 0 && better < static_cast<int>(pNPCStats->pNPCData.size()))
            npcId = better;
    }
    if (npcId <= 0 || npcId >= static_cast<int>(pNPCStats->pNPCData.size())) {
        *gapReason = fmt::format("speak-npc target '{}' doesn't resolve to a known NPC.", npcName);
        return false;
    }
    if (envPlayMode()) {
        std::string why;
        bool atDoorOnly = false;
        if (!npcInReach(npcId, &why, &atDoorOnly)) {
            *gapReason = fmt::format("speak-npc '{}': {} (go to their house and click-world it, or stand next to them).",
                                     npcName, why);
            return false;
        }
        if (atDoorOnly) {
            // A house NPC is met by going through the house's door, and the door's event can do more than open the
            // house: d19 event 201 takes the Nightshade Brazier on the way into Sandro's throne room.
            const std::string house = houseTable[pNPCStats->pNPCData[npcId].house].name;
            std::string doorGap;
            ScenarioStep enter{"click-world", {{"do", "click-world"}, {"mark", house}}};
            const MapId mapBeforeDoor = engine->_currentLoadedMapId;
            const bool entered = execClickWorld(game, enter, &doorGap);
            if (engine->_currentLoadedMapId != mapBeforeDoor) {
                *gapReason = fmt::format("speak-npc '{}': the door of '{}' took the party to {}, they are not here.", npcName,
                                         house, pMapTable->pInfos[engine->_currentLoadedMapId].name);
                return false;
            }
            if (!entered) {
                *gapReason = fmt::format("speak-npc '{}': the door of '{}' refused the party, so they cannot talk here - {}", npcName,
                                         house, doorGap);
                return false;
            }
        }
    }
    initializeNPCDialogue(npcId, false);
    game.tick(3);
    return true;
}




// (W-STOW): `arrange-inventory` - what a player does by dragging backpack items around to
// make room (e.g. before a house dialog's `placeHeldItemInInventoryOrDrop` would drop a large held
// quest item). Only moves items between grid cells of ONE character's backpack: nothing is created,
// destroyed, sold or unequipped. `fit` (optional) = item id/name, or `held` for the cursor item;
// the packing reserves a free w x h rectangle for it (bottom-left), and for `held` also drops the
// cursor item into that rectangle. If no packing exists the backpack is left untouched and the
// step GAPs with a named reason.
static bool packBackpack(const CharacterInventory &inv, Sizei reserve, std::vector<std::pair<int, Pointi>> *placements,
                         Pointi *reservedAt) {
    const Sizei grid = inv.gridSize();
    std::vector<char> used(grid.w * grid.h, 0);
    auto fits = [&](Pointi p, Sizei sz) {
        if (p.x < 0 || p.y < 0 || p.x + sz.w > grid.w || p.y + sz.h > grid.h) return false;
        for (int y = 0; y < sz.h; y++)
            for (int x = 0; x < sz.w; x++)
                if (used[(p.y + y) * grid.w + p.x + x]) return false;
        return true;
    };
    auto mark = [&](Pointi p, Sizei sz) {
        for (int y = 0; y < sz.h; y++)
            for (int x = 0; x < sz.w; x++)
                used[(p.y + y) * grid.w + p.x + x] = 1;
    };
    *reservedAt = Pointi(0, 0);
    if (reserve.w > 0) {
        if (reserve.w > grid.w || reserve.h > grid.h) return false;
        *reservedAt = Pointi(0, grid.h - reserve.h);
        mark(*reservedAt, reserve);
    }
    struct Rec { int index; Sizei size; };
    std::vector<Rec> recs;
    for (auto e : inv.entries())
        if (e.zone() == INVENTORY_ZONE_GRID) recs.push_back({e.index(), e->inventorySize()});
    // first-fit decreasing: tallest/widest first, row-major from the top-left.
    std::stable_sort(recs.begin(), recs.end(), [](const Rec &a, const Rec &b) {
        return a.size.h != b.size.h ? a.size.h > b.size.h : a.size.w > b.size.w;
    });
    for (const Rec &r : recs) {
        bool placed = false;
        for (int y = 0; y < grid.h && !placed; y++)
            for (int x = 0; x < grid.w && !placed; x++)
                if (fits(Pointi(x, y), r.size)) {
                    mark(Pointi(x, y), r.size);
                    placements->push_back({r.index, Pointi(x, y)});
                    placed = true;
                }
        if (!placed) return false;
    }
    return true;
}

bool execArrangeInventory(const ScenarioStep &step, std::string *gapReason) {
    auto field = [&](const char *k) {
        auto it = step.fields.find(k);
        return it != step.fields.end() ? it->second : std::string();
    };
    if (std::string who = field("character"); !who.empty()) {
        ScenarioStep sel{"select-character", {{"do", "select-character"}, {"character", who}}};
        if (!execSelectCharacter(sel, gapReason)) return false;
    }
    if (!pParty->hasActiveCharacter()) {
        *gapReason = "arrange-inventory: no active character (add a 'character' field or select-character first).";
        return false;
    }
    CharacterInventory &inv = pParty->activeCharacter().inventory;

    const std::string fit = field("fit");
    const bool held = fit == "held";
    Sizei reserve(0, 0);
    if (held) {
        if (pParty->pPickedItem.itemId == ITEM_NULL) {
            *gapReason = "arrange-inventory fit=held: the cursor holds no item.";
            return false;
        }
        reserve = pParty->pPickedItem.inventorySize();
    } else if (!fit.empty()) {
        ItemId fitId = resolveItemIdByName(fit);
        if (fitId == ITEM_NULL) {
            *gapReason = fmt::format("arrange-inventory fit '{}' doesn't resolve to a known ItemId.", fit);
            return false;
        }
        Item probe;
        probe.Reset();
        probe.itemId = fitId;
        reserve = probe.inventorySize();
    }

    std::vector<std::pair<int, Pointi>> placements;
    Pointi reservedAt;
    if (!packBackpack(inv, reserve, &placements, &reservedAt)) {
        int freeCells = inv.gridSize().w * inv.gridSize().h;
        for (auto e : inv.entries())
            if (e.zone() == INVENTORY_ZONE_GRID) freeCells -= e->inventorySize().w * e->inventorySize().h;
        *gapReason = fmt::format(
            "arrange-inventory: no packing of the backpack frees a {}x{} rectangle ({} of {} grid cells free; "
            "grid area or packing infeasible) - backpack left unchanged.",
            reserve.w, reserve.h, freeCells, inv.gridSize().w * inv.gridSize().h);
        return false;
    }

    // Apply: lift every grid item out, put each back at its planned cell (same Item copies).
    std::vector<std::pair<Item, Pointi>> moved;
    for (auto &[index, pos] : placements)
        moved.push_back({*inv.entry(index), pos});
    for (auto &[index, pos] : placements) inv.take(inv.entry(index));
    for (auto &[item, pos] : moved) inv.add(pos, item);

    if (held) {
        if (!inv.tryAdd(reservedAt, pParty->pPickedItem)) {
            *gapReason = "arrange-inventory fit=held: reserved rectangle unexpectedly not free.";
            return false;
        }
        pParty->takeHoldingItem();
    }
    return true;
}

static std::string stepField(const ScenarioStep &step, const char *key) {
    auto it = step.fields.find(key);
    return it != step.fields.end() ? it->second : std::string();
}

// 1-based party slot that `arg` names (a slot number or a roster name), 0 when it names no real party slot.
/**
 * the one way every verb reads "which member". The roster stores names cut short ("Fredrick Talime"), so the full name
 * as the card shows it ("Fredrick Talimere") matches the member whose stored name it starts with.
 * @param arg                       A 1-based slot number, the stored name, the full name, or the first name, in any case.
 * @return                          The 1-based party slot, or 0 when no member or more than one member matches.
 */
static int partySlotOf(std::string_view arg) {
    const std::string text(arg);
    char *end = nullptr;
    long parsed = std::strtol(text.c_str(), &end, 10);
    if (end != text.c_str() && *end == '\0' && parsed >= 1 && parsed <= pParty->activeCharacterCount())
        return static_cast<int>(parsed);
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        if (ascii::noCaseEquals(pParty->pCharacters[i].name, arg))
            return i + 1;
    int found = 0;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const std::string &stored = pParty->pCharacters[i].name;
        const bool fullName = stored.size() >= 3 && arg.size() > stored.size() && ascii::noCaseEquals(arg.substr(0, stored.size()), stored);
        const bool firstName = !arg.empty() && stored.size() > arg.size() && stored[arg.size()] == ' ' &&
                               ascii::noCaseEquals(std::string_view(stored).substr(0, arg.size()), arg);
        if (!fullName && !firstName)
            continue;
        if (found)
            return 0;
        found = i + 1;
    }
    return found;
}

// The backpack-grid entry holding `itemId` in `member`, or an invalid entry. Equipped items are not in the grid.
static InventoryEntry backpackEntryOf(Character &member, ItemId itemId) {
    for (InventoryEntry entry : member.inventory.entries(itemId))
        if (entry.zone() == INVENTORY_ZONE_GRID)
            return entry;
    return InventoryEntry();
}

// (D4j fix, epic ): the harness's own counterpart to a portrait click / keys 1-5
// (`UIMSG_SelectCharacter` -> `GameUI_OnPlayerPortraitLeftClick`, Game.cpp/UIGame.cpp). Every item
// verb above this one reads `pParty->activeCharacter()`, and `Party::switchToNextActiveCharacter()`
// (retail behaviour, not touched here) rotates the active slot away from whoever the harness just
// used to loot a chest the instant that character enters recovery - so whichever member the
// rotation happens to leave active is the one every later item verb silently acts on. This drives
// the SAME production call the portrait button does, not a bare `setActiveCharacterIndex`, so a
// target still in recovery (or otherwise unable to act) is refused for the SAME reason a real
// portrait click is refused - the harness turns that silent no-op into a real GAP instead of
// pretending the click succeeded. `character` is a 1-based party slot or a roster name, resolved
// against `activeCharacterCount()` (the real, possibly-partial MM8 roster), never the fixed
// 5-slot `pCharacters` array.
// (A1): the portrait-click refusals of `select-character` (a 1-based `slot`, `characterArg` is the
// text the step named, quoted in the reason). Shared with the situation card's per-member rows.
std::string selectCharacterRefusal(int slot, const std::string &characterArg) {
    const Character &target = pParty->pCharacters[slot - 1];
    // `GameUI_OnPlayerPortraitLeftClick` checks the member in the world, checks only the recovery at a chest, and picks anyone
    // inside a house, where a temple heals the dead.
    const bool inWorld = current_screen_type == SCREEN_GAME;
    if (inWorld && !target.CanAct())
        return fmt::format("select-character '{}': {} can't act right now ({}) - the same reason a real portrait click refuses "
                           "in the world. Inside a house the click picks anyone: heal-at takes a temple and this member.",
                           characterArg, target.name, localization->characterConditionName(target.GetMajorConditionIdx()));
    if ((inWorld || current_screen_type == SCREEN_CHEST) && target.timeToRecovery > 0_ticks)
        return fmt::format("select-character '{}': {} is still recovering ({} ticks left) - "
                           "the same reason a real portrait click refuses.", characterArg, target.name,
                           target.timeToRecovery.ticks());
    return {};
}

bool execSelectCharacter(const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("character");
    if (it == step.fields.end())
        it = step.fields.find("member");  // the name the other verbs give the same field
    std::string characterArg = it != step.fields.end() ? it->second : "";
    if (characterArg.empty()) {
        *gapReason = "select-character step has no 'character' field (a party slot from 1, or a member's name).";
        return false;
    }

    int slot = partySlotOf(characterArg);
    if (slot < 1) {
        *gapReason = fmt::format("select-character '{}': not a real party slot (1-{}) or roster name.",
                                  characterArg, pParty->activeCharacterCount());
        return false;
    }

    // A portrait click with an item in hand puts that item into the portrait's pack instead of selecting.
    // the item went to the active member's pack "or the floor" - the Sarcophagus of Korbu, four rows wide, landed on the
    // floor of its crypt without a word. It goes to the active member's pack, else to the named member's; when it fits in
    // neither the step is refused and the item stays on the cursor.
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        const Item &held = pParty->pPickedItem;
        const bool activeHasRoom = pParty->hasActiveCharacter() && pParty->activeCharacter().inventory.canAdd(held);
        if (!activeHasRoom && !pParty->pCharacters[slot - 1].inventory.canAdd(held)) {
            *gapReason = fmt::format("select-character '{}': the {} on the cursor fits in neither the active member's pack nor theirs, and a "
                                     "click would drop it on the floor - make room first (pass-item out of a pack), then `arrange-inventory fit held`.",
                                     characterArg, pItemTable->items[held.itemId].name);
            return false;
        }
        if (!activeHasRoom) {
            Item moved = pParty->takeHoldingItem();
            pParty->pCharacters[slot - 1].inventory.tryAdd(moved);
        }
    }
    pParty->placeHeldItemInInventoryOrDrop();

    // Already the active member - a real portrait click here opens the character sheet
    // (`GameUI_OnPlayerPortraitLeftClick`'s own SCREEN_GAME branch), not a reselect. Nothing to do.
    if (pParty->hasActiveCharacter() && pParty->activeCharacterIndex() == slot - 1)
        return true;

    if (std::string refusal = selectCharacterRefusal(slot, characterArg); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }

    GameUI_OnPlayerPortraitLeftClick(slot - 1);

    if (!pParty->hasActiveCharacter() || pParty->activeCharacterIndex() != slot - 1) {
        // diagnostic: the state the portrait handler reads, so the refusal is not a guess.
        *gapReason = fmt::format("select-character '{}': the portrait click didn't select them - "
                                 "current_screen_type ({}) doesn't support selection here. [diag: target ttr {} canAct {} "
                                 "picked {} active {} hasActive {}]", characterArg, std::to_underlying(current_screen_type),
                                 pParty->pCharacters[slot - 1].timeToRecovery.ticks(), pParty->pCharacters[slot - 1].CanAct(),
                                 pParty->pPickedItem.itemId != ITEM_NULL,
                                 pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1, pParty->hasActiveCharacter());
        return false;
    }
    return true;
}

// `pass-item` with `from`, `item` and `to` moves one backpack item from `from` to `to` through `Inventory::take` and `add`,
// so nothing is created or lost. A pass that cannot happen changes nothing and names why.
bool execPassItem(const ScenarioStep &step, std::string *gapReason) {
    const std::string fromArg = stepField(step, "from");
    const std::string toArg = stepField(step, "to");
    const int fromSlot = partySlotOf(fromArg);
    const int toSlot = partySlotOf(toArg);
    if (fromSlot < 1 || toSlot < 1) {
        *gapReason = fmt::format("pass-item '{}' to '{}': not a real party slot (1-{}) or roster name.", fromArg, toArg,
                                 pParty->activeCharacterCount());
        return false;
    }
    if (fromSlot == toSlot) {
        *gapReason = fmt::format("pass-item: {} can't pass an item to themself.", pParty->pCharacters[fromSlot - 1].name);
        return false;
    }
    const std::string itemArg = stepField(step, "item");
    const ItemId itemId = resolveItemIdByName(itemArg);
    if (itemId == ITEM_NULL) {
        *gapReason = fmt::format("pass-item: item '{}' doesn't resolve to a known ItemId.", itemArg);
        return false;
    }
    Character &from = pParty->pCharacters[fromSlot - 1];
    Character &to = pParty->pCharacters[toSlot - 1];
    InventoryEntry entry = backpackEntryOf(from, itemId);
    // a name can belong to several items (the Shrapmetal spell book and the Shrapmetal scroll): the table lookup
    // gives the first id, and the giver may carry the other. The item the giver carries under that name is the one meant.
    if (!entry)
        entry = findCarriedByName(from, itemArg);
    if (!entry) {
        *gapReason = fmt::format("pass-item: {} has no {} in the backpack.", from.name, pItemTable->items[itemId].name);
        return false;
    }
    if (!to.inventory.canAdd(*entry)) {
        *gapReason = fmt::format("pass-item: {} has no room in the backpack for {}.", to.name, pItemTable->items[itemId].name);
        return false;
    }
    to.inventory.add(from.inventory.take(entry));
    return true;
}

// `drop-item` with `member` and `item` takes one backpack item out of `member` and drops it into the world the way a player's
// drop does (`Party::dropHeldItem`). `setHoldingItem` empties the hand first, so an item already held is placed before this one.
bool execDropItem(const ScenarioStep &step, std::string *gapReason) {
    const std::string memberArg = stepField(step, "member");
    const std::string itemArg = stepField(step, "item");
    if (memberArg.empty() || itemArg.empty()) {
        *gapReason = "drop-item needs `member` (who carries the item) and `item`: it takes the item out of that member's pack and drops it on "
                     "the ground. It dismisses nobody.";
        return false;
    }
    const int slot = partySlotOf(memberArg);
    if (slot < 1) {
        *gapReason = fmt::format("drop-item '{}': not a real party slot (1-{}) or roster name.", memberArg, pParty->activeCharacterCount());
        return false;
    }
    const ItemId itemId = resolveItemIdByName(itemArg);
    if (itemId == ITEM_NULL) {
        *gapReason = fmt::format("drop-item: item '{}' doesn't resolve to a known ItemId.", itemArg);
        return false;
    }
    Character &member = pParty->pCharacters[slot - 1];
    if (!backpackEntryOf(member, itemId)) {
        *gapReason = fmt::format("drop-item: {} has no {} in the backpack.", member.name, pItemTable->items[itemId].name);
        return false;
    }
    pParty->setHoldingItem(member.inventory.take(backpackEntryOf(member, itemId)));
    pParty->dropHeldItem();
    return true;
}

// Makes `name` the active member through a portrait click, after the item in hand goes into the party: a click with an item held
// puts that item into the portrait's pack instead of selecting the member.
static bool selectMemberOnPortrait(const std::string &name, std::string *refusal) {
    pParty->placeHeldItemInInventoryOrDrop();
    ScenarioStep select{"select-character", {{"do", "select-character"}, {"character", name}}};
    return execSelectCharacter(select, refusal);
}

// (doll equipment-anchor fix, DoD rule 11 fixture): equips an item into a real
// equipment slot - `Character::inventory.equip`, the same call the in-game click-to-wear handler
// makes (UICharacter.cpp) - so a scenario can checkpoint a rendered equipped state without a
// world-pickup/drag-and-drop simulation. `slot` is a minimal by-name map (only "armour" needed so
// far, same single-entry convention as `set_class`'s "necromancer") that also picks WHICH item:
// the cheapest RARITY_COMMON item of the matching `ItemType`, via `buildPaperdollIndexByType` -
// the exact same "don't guess an id, derive it from real data" idiom
// `GAME_TEST(MM8, DrawMm8DollRendersEquippedArmor)` already uses, so this verb never needs a
// scenario author to hardcode a fragile item name/id that might not exist in real MM8 data.
// The names `macro-equip` takes for a paperdoll slot, and `macro-buy` takes for an item type: each names the slot it wears and the
// item type that fits it. `weapon` is the main hand, which takes one- and two-handed weapons alike.
struct MacroSlotName {
    std::string_view name;
    ItemSlot slot;
    ItemType type;
};
static constexpr MacroSlotName kMacroSlotNames[] = {
    {"armour", ITEM_SLOT_ARMOUR, ITEM_TYPE_ARMOUR},
    {"helm", ITEM_SLOT_HELMET, ITEM_TYPE_HELMET},
    {"belt", ITEM_SLOT_BELT, ITEM_TYPE_BELT},
    {"cloak", ITEM_SLOT_CLOAK, ITEM_TYPE_CLOAK},
    {"gloves", ITEM_SLOT_GAUNTLETS, ITEM_TYPE_GAUNTLETS},
    {"boots", ITEM_SLOT_BOOTS, ITEM_TYPE_BOOTS},
    {"amulet", ITEM_SLOT_AMULET, ITEM_TYPE_AMULET},
    {"ring", ITEM_SLOT_RING1, ITEM_TYPE_RING},
    {"shield", ITEM_SLOT_OFF_HAND, ITEM_TYPE_SHIELD},
    {"weapon", ITEM_SLOT_MAIN_HAND, ITEM_TYPE_SINGLE_HANDED},
    {"bow", ITEM_SLOT_BOW, ITEM_TYPE_BOW},
};

std::string wornSlotName(ItemSlot slot) {
    for (const MacroSlotName &entry : kMacroSlotNames)
        if (entry.slot == slot)
            return std::string(entry.name);
    if (slot > ITEM_SLOT_RING1 && slot <= ITEM_SLOT_RING6)
        return fmt::format("ring{}", std::to_underlying(slot) - std::to_underlying(ITEM_SLOT_RING1) + 1);
    return {};
}

// Who in the party holds an item, for a refusal: " (Viaas wears it)", " (it is in Arius's pack)", or "" when nobody does.
static std::string heldBy(ItemId itemId) {
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        Character &member = pParty->pCharacters[i];
        for (InventoryEntry entry : member.inventory.entries())
            if (entry->itemId == itemId)
                return entry.slot() != ITEM_SLOT_INVALID ? fmt::format(" ({} wears it)", member.name) : fmt::format(" (it is in {}'s pack)", member.name);
    }
    return {};
}

static const MacroSlotName *macroSlotByName(std::string_view name) {
    for (const MacroSlotName &entry : kMacroSlotNames)
        if (ascii::noCaseEquals(name, entry.name))
            return &entry;
    return nullptr;
}

// The item type a paperdoll slot takes, ITEM_TYPE_INVALID for a slot no macro name wears.
static ItemType itemTypeOfSlot(ItemSlot slot) {
    for (const MacroSlotName &entry : kMacroSlotNames)
        if (entry.slot == slot)
            return entry.type;
    if (slot > ITEM_SLOT_RING1 && slot <= ITEM_SLOT_RING6)  // the paperdoll has six ring slots
        return ITEM_TYPE_RING;
    return ITEM_TYPE_INVALID;
}

// (H2): the swap half of `equip-item` - the slot is occupied and the step names `item:`, so
// equip THAT item out of the character's own pack (no item conjured) and put the previous occupant
// back into the pack, conserving the item count. The paperdoll click parks the old item on the mouse
// cursor instead; a scripted plan has no cursor to hold it, so the pack is where it ends up. The
// engine's own gates are the ones the click handler applies (skill, race/alignment, a two-handed
// weapon refused while an off-hand shield is worn); nothing is changed until they all pass.
// (A1): the pre-mutation gates of the swap, shared with the situation card's per-item rows.
static std::string swapEquipRefusal(Character &character, ItemSlot slot, ItemId itemId, const std::string &slotName,
                                    InventoryEntry *outCarried) {
    InventoryEntry carried = findPackEntry(character, itemId);
    if (!carried)
        return fmt::format("equip-item '{}': {} doesn't carry it in the pack{}, and nothing is conjured.",
                           pItemTable->items[itemId].name, character.name, heldBy(itemId));
    const Item &candidate = *carried.get();
    ItemType type = candidate.type();
    bool typeFits = slot == ITEM_SLOT_MAIN_HAND ? (type == ITEM_TYPE_SINGLE_HANDED || type == ITEM_TYPE_TWO_HANDED)
                                                : type == itemTypeOfSlot(slot);
    if (!typeFits)
        return fmt::format("equip-item '{}': doesn't belong in the {} slot.", pItemTable->items[itemId].name, slotName);
    // Character::HasSkill writes "does not have the skill" to the status bar, and the situation card asks this for every item row.
    // A cloak, belt, boots, amulet or ring asks no skill (its table skill is Misc), as on the paperdoll.
    if ((candidate.skill() != SKILL_MISC && !character.pActiveSkills[candidate.skill()]) || !character.CanEquip_RaceAndAlignmentCheck(itemId))
        return fmt::format("equip-item '{}': {} can't equip it (skill/race/alignment gate, same as the paperdoll click).",
                           pItemTable->items[itemId].name, character.name);
    if (type == ITEM_TYPE_TWO_HANDED && character.inventory.entry(ITEM_SLOT_OFF_HAND))
        return fmt::format("equip-item '{}': a two-handed weapon can't be wielded while {} wears an off-hand item.",
                           pItemTable->items[itemId].name, character.name);
    *outCarried = carried;
    return {};
}

static bool swapEquippedFromPack(Character &character, ItemSlot slot, ItemId itemId, const std::string &slotName,
                                 std::string *gapReason) {
    InventoryEntry carried;
    if (std::string refusal = swapEquipRefusal(character, slot, itemId, slotName, &carried); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }

    Item incoming = character.inventory.take(carried);
    Item outgoing = character.inventory.take(character.inventory.entry(slot));
    character.inventory.equip(slot, incoming);
    if (!character.inventory.tryAdd(outgoing)) {
        // No room for the old item: undo, so a refusal leaves the character untouched.
        character.inventory.take(character.inventory.entry(slot));
        character.inventory.equip(slot, outgoing);
        character.inventory.tryAdd(incoming);
        *gapReason = fmt::format("equip-item '{}': {}'s pack has no room for the swapped-out item.",
                                 pItemTable->items[itemId].name, character.name);
        return false;
    }
    return true;
}

static ItemSlot wornSlotByName(const std::string &name) {
    static const std::pair<const char *, ItemSlot> slots[] = {
        {"cloak", ITEM_SLOT_CLOAK}, {"helm", ITEM_SLOT_HELMET}, {"helmet", ITEM_SLOT_HELMET}, {"belt", ITEM_SLOT_BELT},
        {"gauntlets", ITEM_SLOT_GAUNTLETS}, {"gloves", ITEM_SLOT_GAUNTLETS}, {"boots", ITEM_SLOT_BOOTS}, {"amulet", ITEM_SLOT_AMULET},
        {"shield", ITEM_SLOT_OFF_HAND}};
    for (const auto &[slotName, slot] : slots)
        if (ascii::noCaseEquals(name, slotName))
            return slot;
    return ITEM_SLOT_INVALID;
}

// The worn-slot half of `equip-item` (cloak, helm, belt, gauntlets, boots, amulet, shield): the named item comes out of the active
// member's own pack; what was worn there goes back into the pack. An empty slot is simply filled. The gates are the swap's.
static bool equipWornFromPack(const ScenarioStep &step, ItemSlot slot, const std::string &slotName, std::string *gapReason) {
    auto itemIt = step.fields.find("item");
    if (itemIt == step.fields.end() || itemIt->second.empty()) {
        *gapReason = fmt::format("equip-item slot '{}' needs `item` - the name of a thing the active member carries.", slotName);
        return false;
    }
    Character &character = pParty->activeCharacter();
    InventoryEntry named = findCarriedByName(character, itemIt->second);
    ItemId itemId = named ? named.get()->itemId : resolveItemIdByName(itemIt->second);
    if (itemId == ITEM_NULL) {
        *gapReason = fmt::format("equip-item item '{}' doesn't resolve to a known ItemId.", itemIt->second);
        return false;
    }
    if (character.inventory.entry(slot))
        return swapEquippedFromPack(character, slot, itemId, slotName, gapReason);
    InventoryEntry carried;
    if (std::string refusal = swapEquipRefusal(character, slot, itemId, slotName, &carried); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }
    Item incoming = character.inventory.take(carried);
    character.inventory.equip(slot, incoming);
    return true;
}

bool execEquipItem(const ScenarioStep &step, std::string *gapReason) {
    auto slotIt = step.fields.find("slot");
    std::string slotName = slotIt != step.fields.end() ? slotIt->second : "";

    ItemType type;
    ItemSlot slot;
    if (ascii::noCaseEquals(slotName, "armour")) {
        type = ITEM_TYPE_ARMOUR;
        slot = ITEM_SLOT_ARMOUR;
    } else if (ascii::noCaseEquals(slotName, "bow") || ascii::noCaseEquals(slotName, "missile")) {
        // idol-run 2026-09-09: a flying couatl hovering 800 units up the stairwell is out of every melee swing
        // (measured: 77 attacks, 77 out_of_reach) - the game's answer is the bow slot, and the party carried a
        // Light Crossbow the whole time.
        type = ITEM_TYPE_BOW;
        slot = ITEM_SLOT_BOW;
    } else if (ascii::noCaseEquals(slotName, "weapon") || ascii::noCaseEquals(slotName, "main-hand")) {
        // idol-run 2026-09-08: MM8's own starting character carries no weapon, and a bare-handed party deals
        // about half a point of damage a swing - measured live, 35 swings to kill one 20-hp pirate,
        // which is minutes of engine time per fight on a route that has a dozen of them. A scenario
        // that has to cross hostile ground needs to be able to arm the party the way a player who
        // walked into a shop would.
        type = ITEM_TYPE_SINGLE_HANDED;
        slot = ITEM_SLOT_MAIN_HAND;
    } else if (const ItemSlot worn = wornSlotByName(slotName); worn != ITEM_SLOT_INVALID) {
        // (session 2026-11-23): an Archangel Wings cloak lay unworn in a pack for the whole run because the verb knew three
        // slots. A cloak, helm, belt, gauntlets, boots, amulet or shield is put on from the wearer's own pack and nothing is conjured.
        return equipWornFromPack(step, worn, slotName, gapReason);
    } else {
        *gapReason = fmt::format("equip-item slot '{}' isn't in the by-name map (armour, weapon, bow, cloak, helm, belt, gauntlets, boots, amulet, shield).", slotName);
        return false;
    }

    // An explicit `item: <name>` equips THAT item (resolved through the same `resolveItemIdByName`
    // `give-item` uses); without one, the pre-existing "first RARITY_COMMON item of this type"
    // behaviour is unchanged.
    ItemId itemId = ITEM_NULL;
    if (auto itemIt = step.fields.find("item"); itemIt != step.fields.end() && !itemIt->second.empty()) {
        // Only a swap (occupied slot) looks at what is carried; an empty slot keeps the conjure path, whose
        // named item is a table item, not whatever carried thing happens to display that name.
        InventoryEntry carried;
        if (pParty->activeCharacter().inventory.entry(slot))
            carried = findCarriedByName(pParty->activeCharacter(), itemIt->second);
        itemId = carried ? carried.get()->itemId : resolveItemIdByName(itemIt->second);
        if (itemId == ITEM_NULL) {
            *gapReason = fmt::format("equip-item item '{}' doesn't resolve to a known ItemId.", itemIt->second);
            return false;
        }
    } else {
        for (const auto &[candidateId, index] : buildPaperdollIndexByType(type)) {
            if (index == 0) {
                itemId = candidateId;
                break;
            }
        }
    }
    if (itemId == ITEM_NULL) {
        *gapReason = fmt::format("equip-item slot '{}': no RARITY_COMMON item of the matching type found in real item data.", slotName);
        return false;
    }

    Character &character = pParty->activeCharacter();
    // (H2): an occupied slot + an explicit `item:` is a swap of the CARRIED item (see above).
    if (character.inventory.entry(slot) && step.fields.contains("item"))
        return swapEquippedFromPack(character, slot, itemId, slotName, gapReason);
    if (!character.inventory.canEquip(slot)) {
        *gapReason = fmt::format("equip-item slot '{}': active character can't equip that slot (already occupied or no free inventory space).", slotName);
        return false;
    }

    Item item;
    item.Reset();
    item.itemId = itemId;
    character.inventory.equip(slot, item);
    return true;
}

// (doll un-equip fix, DoD rule 11 fixture): sends a REAL simulated left-click at a
// computed opaque pixel of the currently-equipped item's own doll layer, through the exact same
// `pCharacterScreen_DollBtn`/`equipmentHitMap` machinery a real player's click goes through - same
// "blind-replayable via a computed coordinate" idiom `click-ui`'s `pBtn_ExitCancel` case and
// `buy-item`/`sell-item` already use, not an `EngineController` shortcut around the equip logic
// itself (that's what `equip-item` above is for). `slot` is the same minimal by-name map
// `equip-item` uses (currently just "armour"). Reuses `ComputeMm8DollBodyLayout`/
// `ComputeMm8DollEquipmentLayers` - the SAME pure functions `DrawMm8Doll` and the production
// `equipmentHitMap` fill (`UICharacter.cpp`) both call - so this verb can't compute a coordinate
// the real hit-test wouldn't also agree with.
bool execClickDoll(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto slotIt = step.fields.find("slot");
    std::string slotName = slotIt != step.fields.end() ? slotIt->second : "";

    Mm8DollLayerKind kind;
    if (ascii::noCaseEquals(slotName, "armour")) {
        kind = Mm8DollLayerKind::Armor;
    } else {
        *gapReason = fmt::format("click-doll slot '{}' isn't in the minimal by-name map (only 'armour' today).", slotName);
        return false;
    }

    if (gameType() != GAME_TYPE_MM8) {
        *gapReason = "click-doll only covers MM8's own doll (DrawMm8Doll) - MM7's paperdoll already fills equipmentHitMap on every CharacterUI_DrawPaperdoll draw.";
        return false;
    }

    // Same box UICharacter.cpp's own `kMm8CharacterRecordDollBox` constant declares - not
    // cross-file-linkable (namespace-scope `constexpr`, internal linkage), restated with a citation
    // rather than a second source of truth, same convention GameTests_MM8.cpp's own doll tests use.
    constexpr Recti kDollBox = {467, 22, 173, 345};

    Character &character = pParty->activeCharacter();
    Mm8DollBodyLayout layout = ComputeMm8DollBodyLayout(character, kDollBox);
    if (!layout.body) {
        *gapReason = "click-doll: no doll body art for this portrait.";
        return false;
    }
    std::vector<Mm8DollEquipmentLayer> layers = ComputeMm8DollEquipmentLayers(character, layout.body, layout.bodyPos, layout.rhand, layout.rhandPos);
    const Mm8DollEquipmentLayer *target = nullptr;
    for (const Mm8DollEquipmentLayer &layer : layers)
        if (layer.kind == kind)
            target = &layer;
    if (!target) {
        *gapReason = fmt::format("click-doll slot '{}': no equipped item layer to click (run an equip-item step first?).", slotName);
        return false;
    }

    // A real click only ever lands inside pCharacterScreen_DollBtn's own hitbox - clamp the search
    // to that (intersected with the doll box) so this verb can't pick an opaque pixel a real player
    // could never actually click (own finding: the armour layer can overflow the doll
    // box/screen edge).
    if (!pCharacterScreen_DollBtn) {
        *gapReason = "click-doll: no pCharacterScreen_DollBtn in the current window (not on the character screen?).";
        return false;
    }
    Recti clickableRegion = kDollBox & pCharacterScreen_DollBtn->rect;
    std::shared_ptr<GraphicsImage> texture = assets->getImage_Alpha(target->assetName);
    Pointi hitPoint = findClickableOpaquePixel(texture, target->dstRect.topLeft(), clickableRegion);
    if (hitPoint.x < 0) {
        *gapReason = fmt::format("click-doll slot '{}': layer asset '{}' has no opaque pixel reachable by a real click.", slotName, target->assetName);
        return false;
    }

    game.pressAndReleaseButton(BUTTON_LEFT, hitPoint.x, hitPoint.y);
    game.tick(3);
    return true;
}


// (magic epic rung 1 - learn a spell at a guild): Dagger Wound Island's own
// magic guild ("Cures and Curses", house id 139) is currently unreachable as a *working* magic
// guild - its real MM8 house-type string "Elemental Guild" has no entry in `HouseTable.cpp`'s
// `houseTypeMap` (only the MM6-only singular "Element Guild" is mapped), so it silently falls
// back to `HOUSE_TYPE_MERCENARY_GUILD` and never constructs a `GUIWindow_MagicGuild` at all -
// filed as a new divergence sub-issue of (see this ticket's own Linear comment), not
// fixed here (out of this scenario-authoring ticket's scope). This is the fork-only path (b) the
// ticket itself sanctions for exactly this case: a REAL simulated pixel click on `houseScreenClick`
// isn't possible without a working guild screen to click on, so this calls the exact same
// `PriceCalculator::itemBuyingPriceForPlayer` + inventory-space + gold-deduct sequence
// `GUIWindow_MagicGuild::houseScreenClick`'s buy-books branch runs (MagicGuild.cpp), using house
// 139's own real (and, price-wise, unaffected-by-the-uType-bug) `fPriceMultiplier`.
bool execBuySpellbook(const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("item");
    std::string itemName = it != step.fields.end() ? it->second : "";
    ItemId itemId = resolveItemIdByName(itemName);
    if (itemId == ITEM_NULL) {
        *gapReason = fmt::format("buy-spellbook item '{}' doesn't resolve to a known ItemId.", itemName);
        return false;
    }

    Item book;
    book.Reset();
    book.itemId = itemId;
    book.SetIdentified();

    int price = PriceCalculator::itemBuyingPriceForPlayer(&pParty->activeCharacter(), book.GetValue(), houseTable[HouseId(139)].fPriceMultiplier);
    if (pParty->GetGold() < price) {
        *gapReason = fmt::format("buy-spellbook '{}': party can't afford {} gold.", itemName, price);
        return false;
    }

    std::optional<Pointi> pos = pParty->activeCharacter().inventory.findSpace(book);
    if (!pos) {
        *gapReason = fmt::format("buy-spellbook '{}': active character's inventory has no free space.", itemName);
        return false;
    }
    pParty->activeCharacter().inventory.add(*pos, book);
    pParty->TakeGold(price);
    return true;
}

// The gates `Character::useItem` applies to a spellbook, in its order, as the GAP text names them. Reads the book
// from `pPickedItem`, so the caller must hold it on the cursor.
static std::string learnSpellRefusal(Character &learner, SpellId spell, std::string_view itemName) {
    const std::string bookName = pParty->pPickedItem.GetDisplayName();
    if (learner.bHaveSpell[spell])
        return fmt::format("learn-spell '{}': {} already knows {}.", itemName, learner.name, bookName);
    if (!learner.CanAct())
        return fmt::format("learn-spell '{}': {} can't act right now (dead/unconscious/asleep).", itemName, learner.name);
    const Skill skill = skillForSpell(spell);
    const CombinedSkillValue val = learner.getSkillValue(skill);
    if (pSpellDatas[spell].skillMastery > val.mastery() || val.level() == 0)
        return fmt::format("learn-spell '{}': {} doesn't have the {} skill to learn {}.", itemName, learner.name,
                           localization->skillName(skill), bookName);
    return {};
}

// reads the spellbook off the active character (a book a previous attempt left on the cursor, or one
// taken out of the pack) and calls the REAL `Character::useItem` production path (Character.cpp). `useItem`
// returns nothing, so success is read back from the cursor: every successful use takes the item off it, and a
// refused one leaves it there. A refusal is a GAP, and the item goes back into the active character's pack.
bool execLearnSpell(const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("item");
    std::string itemName = it != step.fields.end() ? it->second : "";
    ItemId itemId = resolveItemIdByName(itemName);
    // a spell's scroll and its book carry one name, and the name alone resolves to the scroll.
    // A numeric id stays the exact item (as in resolveItemIdByName), so a scroll read by id is not turned into its book.
    bool namedItem = !itemName.empty() && !std::ranges::all_of(itemName, [](char c) { return c >= '0' && c <= '9'; });
    if (namedItem && itemId != ITEM_NULL && !isSpellbook(itemId)) {
        for (ItemId book = ITEM_FIRST_SPELLBOOK; book <= ITEM_LAST_SPELLBOOK; book = static_cast<ItemId>(std::to_underlying(book) + 1)) {
            if (pItemTable->items[book].name == pItemTable->items[itemId].name) {
                itemId = book;
                break;
            }
        }
    }
    if (itemId == ITEM_NULL) {
        *gapReason = fmt::format("learn-spell item '{}' doesn't resolve to a known ItemId.", itemName);
        return false;
    }
    // `member` names who reads the book, picked on the portrait the way a player picks whose pack to open.
    if (const std::string member = stepField(step, "member"); !member.empty()) {
        const Character *reader = memberNamed(member);
        if (!reader) {
            *gapReason = fmt::format("learn-spell: no party member named '{}'.", member);
            return false;
        }
        if (!selectMemberOnPortrait(reader->name, gapReason))
            return false;
    }

    if (pParty->pPickedItem.itemId != itemId) {
        InventoryEntry entry = pParty->activeCharacter().inventory.find(itemId);
        if (!entry) {
            *gapReason = fmt::format("learn-spell '{}': not in the active character's inventory or already held.", itemName);
            return false;
        }
        pParty->setHoldingItem(pParty->activeCharacter().inventory.take(entry));
    }

    Character &learner = pParty->activeCharacter();
    const std::string refusal = pParty->pPickedItem.isBook() ? learnSpellRefusal(learner, spellForSpellbook(itemId), itemName) : std::string();
    learner.useItem(pParty->activeCharacterIndex(), false);
    if (pParty->pPickedItem.itemId == ITEM_NULL)
        return true;

    Item back = pParty->takeHoldingItem();
    learner.inventory.tryAdd(back);
    *gapReason = refusal.empty() ? fmt::format("learn-spell '{}': the engine declined to use it.", itemName) : refusal;
    return false;
}

// (H2): drinks a potion / reads a spell scroll out of the ACTIVE member's pack - the
// drag-it-onto-a-portrait gesture, which ends in the same REAL `Character::useItem` production path
// `execLearnSpell` uses for spellbooks (potion effect, scroll queued as `UIMSG_SpellScrollUse` exactly
// like the retail Feather Fall scroll of D4f/consumed by the engine). `item` is a display
// name or numeric id (`resolveItemIdByName`); `target-character` is the 0-based party index the item
// is used ON (default: the user), same convention as `cast-spell`. Actor rules match `cast-spell`
//: in a recruited MM8 party the active member, refused with a reason if unable/recovering;
// a solo party's recovery is zeroed. Anything `useItem` declines (wrong item kind, underwater, a
// scroll that needs an item target) leaves the item in the pack and is a GAP.
// (A1): every refusal `use-item` gives before it drinks/reads, for the active member and the
// carried item `itemName` resolves to (`findCarriedByName`, the same resolver the card lists candidates
// with). `*outEntry` receives the carried entry on success. Empty = allowed.
static std::string useItemDeclinedText(std::string_view itemName) {
    return fmt::format("use-item '{}': the engine declined to use it (not a potion/scroll, or not usable right now).", itemName);
}

std::string useItemRefusal(std::string_view itemName, InventoryEntry *outEntry) {
    if (!pParty->hasActiveCharacter())
        return "use-item: no active character (select-character first).";
    Character &user = pParty->activeCharacter();
    if (!user.CanAct())
        return fmt::format("use-item: {} can't act right now (dead/unconscious/asleep).", user.name);
    if (isRecruitedParty() && user.timeToRecovery > 0_ticks)
        return fmt::format("use-item: {} is still recovering ({} ticks left).", user.name, user.timeToRecovery.ticks());
    InventoryEntry entry = findCarriedByName(user, itemName);
    if (!entry)
        return resolveItemIdByName(itemName) == ITEM_NULL
            ? fmt::format("use-item item '{}' doesn't resolve to a known ItemId.", itemName)
            : fmt::format("use-item '{}': {} doesn't carry it in the pack.", itemName, user.name);
    if (entry.get()->isSpellScroll() && isSpellTargetsItem(spellForScroll(entry.get()->itemId)))
        return fmt::format("use-item '{}': an item-targeting scroll isn't supported by this verb.", itemName);
    if (entry.get()->itemId == ITEM_POTION_BOTTLE)  // an empty bottle is a potion by type but `useItem` declines it
        return useItemDeclinedText(itemName);
    if (outEntry)
        *outEntry = entry;
    return {};
}

// The scrolls whose spell waits for a portrait pick, the ON_CAST_TargetedCharacter group of pushSpellOrRangedAttack.
static bool scrollWaitsForCharacterPick(ItemId scroll) {
    switch (spellEffect(spellForScroll(scroll))) {
        case SPELL_EARTH_STONE_TO_FLESH:
        case SPELL_SPIRIT_REMOVE_CURSE:
        case SPELL_SPIRIT_RAISE_DEAD:
        case SPELL_SPIRIT_RESSURECTION:
        case SPELL_MIND_REMOVE_FEAR:
        case SPELL_MIND_CURE_PARALYSIS:
        case SPELL_MIND_CURE_INSANITY:
        case SPELL_BODY_CURE_WEAKNESS:
        case SPELL_BODY_REGENERATION:
        case SPELL_BODY_CURE_POISON:
        case SPELL_BODY_CURE_DISEASE:
            return true;
        default:
            return false;
    }
}

// The parts of a member a use can change: health, spell points, the seven stats, which conditions it has, each spell buff's expiry
// and the spells it knows.
// spell points and stats were not counted, so a drunk Magic Potion or Pure potion looked unused and was put back in the pack.
static std::vector<int> memberEffectsOf(const Character &c) {
    std::vector<int> effects{c.health, c.mana};
    for (Attribute stat : allStatAttributes())
        effects.push_back(c.GetBaseStat(stat));
    for (Condition condition : allConditions())
        effects.push_back(c.conditions.has(condition));
    for (int buff = std::to_underlying(CHARACTER_BUFF_FIRST); buff <= std::to_underlying(CHARACTER_BUFF_LAST); buff++)
        effects.push_back(c.pCharacterBuffs[static_cast<CharacterBuff>(buff)].expireTime.ticks());
    // a read spellbook changes only the spells the member knows; uncounted, the book was put back after teaching.
    for (SpellId spell : c.bHaveSpell.indices())
        effects.push_back(c.bHaveSpell[spell]);
    return effects;
}

// An item is used on a thing in the world by clicking the thing while the item is in a pack: the thing's event checks the
// party's packs and takes the item, as Murmurwoods' petrified statues (out07.evt 132-136) do with a Stone to Flesh scroll.
static bool useItemOnWorldObject(EngineController &game, const std::string &itemName, const std::string &target, std::string *gapReason) {
    const bool carried = std::ranges::any_of(std::span(pParty->pCharacters.data(), pParty->activeCharacterCount()),
                                             [&](Character &c) { return bool(findCarriedByName(c, itemName)); });
    if (!carried) {
        *gapReason = resolveItemIdByName(itemName) == ITEM_NULL ? fmt::format("use-item item '{}' doesn't resolve to a known ItemId.", itemName)
                                                                : fmt::format("use-item '{}': nobody in the party carries it.", itemName);
        return false;
    }
    int decoId = -1;
    for (int id : listedDecorations()) {
        const LevelDecoration &d = pLevelDecorations[id];
        if (ascii::noCaseEquals(decorationLabel(d), target) || target == fmt::format("event {}", d.uEventID)) {
            decoId = id;
            break;
        }
    }
    if (decoId < 0) {
        *gapReason = fmt::format("use-item on '{}': {} - name a decoration row of `interactables`.", target, kUnseenTargetRefusal);
        return false;
    }
    ScenarioStep press{"press-decoration", {{"do", "press-decoration"}, {"decoration", std::to_string(decoId)}}};
    return execPressDecoration(game, press, gapReason);
}

static constexpr int kTownPortalBookWaitTicks = 5;

bool execUseItem(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("item");
    std::string itemName = it != step.fields.end() ? it->second : "";
    // `Character::useItem` does nothing in a turn-based movement phase. The party stands through the phase and uses the item on its turn.
    if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_MOVEMENT)
        waitForPartyTurn(game);
    if (pParty->hasActiveCharacter() && !isRecruitedParty())
        pParty->activeCharacter().timeToRecovery = 0_ticks;
    if (auto targetIt = step.fields.find("target"); targetIt != step.fields.end() && !targetIt->second.empty())
        return useItemOnWorldObject(game, itemName, targetIt->second, gapReason);
    // `member` names who the item is used on, or whose pack it comes from when `target-character` names who it is used on.
    // When the active member does not carry it, the first member who does and can act uses it.
    int namedTarget = -1;
    if (auto memberIt = step.fields.find("member"); memberIt != step.fields.end() && !memberIt->second.empty()) {
        const Character *named = memberNamed(memberIt->second);
        if (!named) {
            *gapReason = fmt::format("use-item: no party member named '{}'.", memberIt->second);
            return false;
        }
        if (!step.fields.contains("target-character"))
            namedTarget = static_cast<int>(named - &pParty->pCharacters[0]);
        else if (!selectMemberOnPortrait(named->name, gapReason))
            return false;
    }
    if (pParty->hasActiveCharacter() && !findCarriedByName(pParty->activeCharacter(), itemName) &&
        !(step.fields.contains("member") && step.fields.contains("target-character"))) {
        for (int i = 0; i < pParty->activeCharacterCount(); i++) {
            Character &carrier = pParty->pCharacters[i];
            if (!carrier.CanAct() || carrier.timeToRecovery > 0_ticks || !findCarriedByName(carrier, itemName))
                continue;
            if (!selectMemberOnPortrait(carrier.name, gapReason))
                return false;
            break;
        }
    }
    InventoryEntry entry;
    if (std::string refusal = useItemRefusal(itemName, &entry); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }
    if (!pParty->hasActiveCharacter()) {
        *gapReason = "use-item: no party member is active right now (turn-based mode, nobody's turn).";
        return false;
    }
    Character &user = pParty->activeCharacter();
    const int userIndex = pParty->activeCharacterIndex() + 1;

    int targetIndex = namedTarget >= 0 ? namedTarget : userIndex - 1;
    if (auto charIt = step.fields.find("target-character"); charIt != step.fields.end())
        targetIndex = scenarioInt(charIt->second);
    if (targetIndex < 0 || targetIndex >= pParty->activeCharacterCount()) {
        *gapReason = fmt::format("use-item target-character '{}': not a real party index (0-{}).", targetIndex,
                                 pParty->activeCharacterCount() - 1);
        return false;
    }

    const bool readsScroll = entry.get()->isSpellScroll();
    const bool waitsForPick = readsScroll && scrollWaitsForCharacterPick(entry.get()->itemId);
    const bool opensTownPortalBook = readsScroll && spellEffect(spellForScroll(entry.get()->itemId)) == SPELL_WATER_TOWN_PORTAL;
    const Item used = *entry.get();
    const std::vector<int> effectsBefore = memberEffectsOf(pParty->pCharacters[targetIndex]);
    pParty->setHoldingItem(user.inventory.take(entry)); // puts an item already held into the pack first
    // The portrait an item is used on is who drinks a potion and who reads a scroll. A scroll that then waits for a portrait pick is
    // read by the member who carries it, and the pick below names who it is cast on, so it reaches a member who cannot act.
    user.useItem(waitsForPick ? userIndex - 1 : targetIndex, false);
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        // useItem declined: give the item back rather than leaving it on the cursor.
        Item back = pParty->takeHoldingItem();
        user.inventory.tryAdd(back);
        *gapReason = useItemDeclinedText(itemName);
        return false;
    }
    // A pick-waiting scroll is queued as UIMSG_SpellScrollUse, which runs on the frame after the one that queues it, and that opens the target window.
    game.tick(waitsForPick ? 2 : 1);
    // a Town Portal scroll opens its book a frame later still; the step runs on until the book is up, or says it is not.
    if (opensTownPortalBook) {
        for (int tick = 0; tick < kTownPortalBookWaitTicks && !(pGUIWindow_CurrentMenu && pGUIWindow_CurrentMenu->eWindowType == WINDOW_TOWN_PORTAL); tick++)
            game.tick(1);
        if (!(pGUIWindow_CurrentMenu && pGUIWindow_CurrentMenu->eWindowType == WINDOW_TOWN_PORTAL)) {
            *gapReason = fmt::format("use-item '{}': no Town Portal book opened within {} ticks; the status bar says '{}'.", itemName,
                                     kTownPortalBookWaitTicks, engine->_statusBar->get());
            return false;
        }
    }
    const bool targetPickOpen = pGUIWindow_CastTargetedSpell && (pGUIWindow_CastTargetedSpell->spellInfo()->flags & ON_CAST_TargetedCharacter);
    if (targetPickOpen)
        game.resolveTargetedSpell(Pid(), targetIndex); // a character-targeted scroll (Cure Disease) waits for a portrait pick
    // A read scroll with no pick open has not been cast yet, so its effect cannot be checked here.
    if ((!readsScroll || targetPickOpen) && memberEffectsOf(pParty->pCharacters[targetIndex]) == effectsBefore) {
        user.inventory.tryAdd(used);
        // SCROLL_OR_NPC_SPELL_SKILL_VALUE: a scroll's cure reaches a condition no older than Master skill 5 allows.
        *gapReason = fmt::format("use-item '{}': {} is unchanged, so the item was not used up.{}", itemName, pParty->pCharacters[targetIndex].name,
                                 targetPickOpen ? " A scroll is cast at Master skill 5, and its cure does not reach a condition older than that allows. A temple does."
                                                : "");
        return false;
    }
    return true;
}

// (H0): the reflexes a card turns on with `setup: reflexes`, run between walk bursts. A ready, living member
// drinks a carried Cure Wounds potion under the HP threshold. Otherwise the first ready member swings at the nearest
// hostile in melee reach. One action per call, so a member is never asked to act before it has recovered.

static bool reflexMemberReady(const Character &c) {
    return c.CanAct() && c.timeToRecovery <= 0_ticks;
}

static int reflexReadyMember() {
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        if (reflexMemberReady(pParty->pCharacters[i]))
            return i;
    }
    return -1;
}

static bool reflexHostileInReach(Actor &actor) {
    if (actor.IsNotAlive() || actor.monsterId == MONSTER_INVALID)
        return false;
    if (actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY)
        return false;
    return distance3D(actor.pos, pParty->pos) - actor.radius <= kReflexMeleeReach;
}

bool reflexCanStrikeActor(int actorIndex) {
    return g_reflexes.enabled && g_reflexes.attackInReach && reflexReadyMember() >= 0 &&
           reflexHostileInReach(pActors[actorIndex]);
}

static bool reflexDrinkIfLow(EngineController &game) {
    if (g_reflexes.potionBelowHpPct <= 0)
        return false;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        Character &c = pParty->pCharacters[i];
        if (i == g_reflexes.h1DrankMember || !reflexMemberReady(c) || c.GetHealth() * 100 >= c.GetMaxHealth() * g_reflexes.potionBelowHpPct)
            continue;
        if (!findCarriedByName(c, "Cure Wounds"))
            continue;
        int hpBefore = c.GetHealth();
        pParty->setActiveCharacterIndex(i);
        ScenarioStep drink{"use-item", {{"do", "use-item"}, {"item", "Cure Wounds"}}};
        std::string gap;
        if (!execUseItem(game, drink, &gap))
            continue;
        MM_INFO("[Reflex] tick={} member={} action=potion target={} hp_before={} hp_after={}",
                pParty->GetPlayingTime().ticks(), c.name, c.name, hpBefore, c.GetHealth());
        return true;
    }
    return false;
}

static bool reflexSwing(EngineController &game) {
    if (!g_reflexes.attackInReach)
        return false;
    // an attack ends Invisibility. The reflex swung at the first pirate in reach inside the Abandoned Pirate Keep and the
    // party was seen at the door; a player who walks invisible does not attack, so the walk hands control back instead.
    if (pParty->Invisible())
        return false;
    int member = reflexReadyMember();
    if (member < 0)
        return false;
    Actor *target = nullptr;
    for (Actor &actor : pActors) {
        if (!reflexHostileInReach(actor))
            continue;
        if (!target || distance3D(actor.pos, pParty->pos) < distance3D(target->pos, pParty->pos))
            target = &actor;
    }
    if (!target)
        return false;
    int hpBefore = target->hp;
    std::string targetName = actorTypeName(*target);
    const int targetIndex = actorIndexOf(target);
    const Json partyBefore = partyHealthByName();
    pParty->setActiveCharacterIndex(member);
    if (!swingAtActor(game, targetIndex))
        return false;
    MM_INFO("[Reflex] tick={} member={} action=attack target={} hp_before={} hp_after={}", pParty->GetPlayingTime().ticks(),
            pParty->pCharacters[member].name, targetName, hpBefore, target->hp);
    reportFight("reflex", targetName, {"", 1, 1, target->IsNotAlive(), threatOf({targetIndex}), partyBefore, partyHealthByName()});
    return true;
}

bool reflexTick(EngineController &game) {
    if (!g_reflexes.enabled)
        return false;
    bool acted = reflexDrinkIfLow(game) || reflexSwing(game);
    if (acted)
        g_reflexes.actions++;
    return acted;
}

// (H0): the walk that a hostile interrupted enters turn-based through the `turn-based on` verb's path, once per
// hostile. A refusal is logged and the walk stays interrupted.
void reflexTurnBasedOnEncounter(EngineController &game, int actorIndex) {
    if (!g_reflexes.turnBasedOnEncounter || g_reflexes.turnBasedEncounterActor == actorIndex)
        return;
    g_reflexes.turnBasedEncounterActor = actorIndex;
    ScenarioStep on{"turn-based", {{"do", "turn-based"}, {"mode", "on"}}};
    std::string gap;
    if (execTurnBased(game, on, &gap))
        MM_INFO("[Reflex] tick={} action=turn-based target={} mode=on", pParty->GetPlayingTime().ticks(),
                actorTypeName(pActors[actorIndex]));
    else
        MM_INFO("[Reflex] tick={} action=turn-based target={} refused: {}", pParty->GetPlayingTime().ticks(),
                actorTypeName(pActors[actorIndex]), gap);
}

// mirrors `GUIWindow_House::learnSelectedSkill` (UIHouses.cpp) exactly - that function
// needs a live `GUIWindow_House` instance (`buildingType()`/`houseId()`), which this rung can't
// construct for the same reason `execBuySpellbook` above can't drive a real click - so this
// replicates its gold-check/deduct/grant body directly against a corrected copy of house 139's
// real data (`uType` overridden to what it SHOULD resolve to, `HOUSE_TYPE_FIRE_GUILD` - matching
// the enum constant this house id is named after, `HOUSE_FIRE_GUILD_EMERALD_ISLAND` - since the
// real `skillLearningCostForPlayer` branches its price formula on `uType`, and using the row's own
// currently-broken `HOUSE_TYPE_MERCENARY_GUILD` fallback would bake the very bug this ticket
// files into the price this test asserts).
// (A1): every refusal `train-skill` gives, shared with the situation card's shop rows.
// the Fire Guild's price for `character`, the same corrected house copy `train-skill` pays.
int fireGuildPriceFor(const Character &character) {
    HouseData houseFireGuild = houseTable[HOUSE_FIRE_GUILD_EMERALD_ISLAND];
    houseFireGuild.uType = HOUSE_TYPE_FIRE_GUILD;
    return PriceCalculator::skillLearningCostForPlayer(&character, houseFireGuild);
}

std::string trainSkillRefusal(const std::string &skillName, Character &character, Skill *outSkill) {
    Skill skill;
    if (ascii::noCaseEquals(skillName, "fire"))
        skill = SKILL_FIRE;
    else
        return fmt::format("train-skill skill '{}' isn't a known skill name (extend execTrainSkill when a future scenario needs another).", skillName);

    if (skillMaxMasteryForClass(character.classType, skill) == MASTERY_NONE)
        return fmt::format("train-skill '{}': {} can never learn this skill.", skillName, localization->className(character.classType));
    if (character.pActiveSkills[skill])
        return fmt::format("train-skill '{}': already trained.", skillName);

    int price = fireGuildPriceFor(character);
    if (pParty->GetGold() < price)
        return fmt::format("train-skill '{}': party can't afford {} gold.", skillName, price);
    *outSkill = skill;
    return {};
}

bool parseMemberField(const ScenarioStep &step, int *member, std::string *gapReason);

// an optional `member` (1-based party slot) names who learns it; without one the active member does.
bool execTrainSkill(const ScenarioStep &step, std::string *gapReason) {
    int member = 0;
    if (step.fields.contains("member") && !parseMemberField(step, &member, gapReason))
        return false;
    auto it = step.fields.find("skill");
    std::string skillName = it != step.fields.end() ? it->second : "";
    Character &character = member ? pParty->pCharacters[member - 1] : pParty->activeCharacter();
    Skill skill;
    if (std::string refusal = trainSkillRefusal(skillName, character, &skill); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }

    pParty->TakeGold(fireGuildPriceFor(character));
    character.pActiveSkills[skill] = CombinedSkillValue::novice();
    return true;
}

// the `member` field is a 1-based party slot or a member's name, as `select-character` reads it.
bool parseMemberField(const ScenarioStep &step, int *member, std::string *gapReason) {
    auto it = step.fields.find("member");
    if (it == step.fields.end()) {
        *gapReason = fmt::format("{} step is missing a 'member' field.", step.verb);
        return false;
    }
    int value = partySlotOf(it->second);
    if (!value)
        value = scenarioInt(it->second);
    if (value < 1 || value > static_cast<int>(pParty->pCharacters.size())) {
        *gapReason = fmt::format("{} member '{}' isn't a party slot (1-{}) or a member's name.", step.verb, it->second, pParty->pCharacters.size());
        return false;
    }
    *member = value;
    return true;
}

bool houseIsOpenNow(HouseId house);

// every refusal `train-level` gives before it drives the hall, in the order
// `GUIWindow_Training::mainDialogue`/`trainDialogue` (Training.cpp) gate on. The XP and fee lines
// use the same formulas as those two functions and `PriceCalculator::trainingCostForPlayer`.
std::string trainLevelRefusal(int member) {
    auto *hall = dynamic_cast<GUIWindow_Training *>(window_SpeakInHouse.get());
    if (!hall)
        return "train-level: not inside a training hall (click-world into one first).";
    HouseId houseId = hall->houseId();
    if (!houseIsOpenNow(houseId))
        return fmt::format("train-level: {} is closed right now.", houseTable[houseId].name);
    if (hall->currentDialogue() != DIALOGUE_MAIN)
        return "train-level: the hall isn't showing its main menu (back out of the current dialogue first).";
    if (pParty->activeCharacterIndex() != member - 1)
        return fmt::format("train-level member {}: the hall trains the active member - select-character {} first.", member, member);

    Character &character = pParty->pCharacters[member - 1];
    if (character.uLevel >= trainingHallMaxLevel(houseId))
        return fmt::format("train-level member {}: {} trains up to level {} only.", member, houseTable[houseId].name, trainingHallMaxLevel(houseId));
    uint64_t expForNextLevel = 1000ull * character.uLevel * (character.uLevel + 1) / 2;
    if (character.experience < expForNextLevel)
        return fmt::format("train-level member {}: needs {} more XP to train to level {}.", member, expForNextLevel - character.experience, character.uLevel + 1);
    int price = PriceCalculator::trainingCostForPlayer(&character, houseTable[houseId]);
    if (pParty->GetGold() < price)
        return fmt::format("train-level member {}: training to level {} costs {} gold, party has {}.", member, character.uLevel + 1, price, pParty->GetGold());
    return {};
}

// `train-level` drives the hall's own main-menu option 0 (DIALOGUE_TRAINING_HALL_TRAIN), so the
// level-up itself runs in `GUIWindow_Training::trainDialogue`, not in this verb.
bool execTrainLevel(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    int member = 0;
    if (!parseMemberField(step, &member, gapReason))
        return false;
    if (std::string refusal = trainLevelRefusal(member); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }
    int levelBefore = pParty->pCharacters[member - 1].uLevel;
    ScenarioStep choose{"dialog-choice", {{"do", "dialog-choice"}, {"index", "0"}}};
    if (!execDialogChoice(game, choose, gapReason))
        return false;
    if (pParty->pCharacters[member - 1].uLevel == levelBefore) {
        *gapReason = fmt::format("train-level member {}: the hall took no level.", member);
        return false;
    }
    return true;
}

// the cost and cap of `UIMSG_SkillUp` (Application/Game.cpp), applied to `ranks` steps in a row -
// rank N -> N+1 costs N+1 points and stops at `skills_max_level`.
std::string spendSkillPointsRefusal(int member, const std::string &skillName, int ranks, Skill *outSkill) {
    Skill skill{};
    bool found = false;
    // Skips the hidden skills between the visible range and the MM8 race skills.
    for (int s = std::to_underlying(SKILL_FIRST_VISIBLE); s <= std::to_underlying(SKILL_LAST_MM8_ONLY) && !found; s++) {
        if (s > std::to_underlying(SKILL_LAST_VISIBLE) && s < std::to_underlying(SKILL_FIRST_MM8_ONLY))
            continue;
        if (ascii::noCaseEquals(localization->skillName(static_cast<Skill>(s)), skillName)) {
            skill = static_cast<Skill>(s);
            found = true;
        }
    }
    if (!found)
        return fmt::format("spend-skill-points skill '{}' isn't a known skill name.", skillName);
    if (ranks < 1)
        return fmt::format("spend-skill-points '{}': ranks must be 1 or more.", skillName);

    Character &character = pParty->pCharacters[member - 1];
    if (skillMaxMasteryForClass(character.classType, skill) == MASTERY_NONE)
        return fmt::format("spend-skill-points '{}': {} can never learn this skill.", skillName, localization->className(character.classType));
    if (!character.pActiveSkills[skill])
        return fmt::format("spend-skill-points '{}': member {} hasn't learned this skill.", skillName, member);

    int level = character.getSkillValue(skill).level();
    if (level + ranks > skills_max_level[skill])
        return fmt::format("spend-skill-points '{}': {} ranks would pass the mastery cap of {}.", skillName, ranks, skills_max_level[skill]);
    int cost = 0;
    for (int rank = 0; rank < ranks; rank++)
        cost += level + rank + 1;
    if (character.uSkillPoints < cost)
        return fmt::format("spend-skill-points '{}': member {} has {} skill points, {} ranks cost {}.", skillName, member, character.uSkillPoints, ranks, cost);
    *outSkill = skill;
    return {};
}

bool execSpendSkillPoints(const ScenarioStep &step, std::string *gapReason) {
    int member = 0;
    if (!parseMemberField(step, &member, gapReason))
        return false;
    auto skillIt = step.fields.find("skill");
    auto ranksIt = step.fields.find("ranks");
    std::string skillName = skillIt != step.fields.end() ? skillIt->second : "";
    int ranks = ranksIt != step.fields.end() ? scenarioInt(ranksIt->second) : 0;
    Skill skill{};
    if (std::string refusal = spendSkillPointsRefusal(member, skillName, ranks, &skill); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }

    Character &character = pParty->pCharacters[member - 1];
    for (int rank = 0; rank < ranks; rank++) {
        CombinedSkillValue skillValue = character.getSkillValue(skill);
        character.setSkillValue(skill, CombinedSkillValue::increaseLevel(skillValue));
        character.uSkillPoints -= skillValue.level() + 1;
    }
    character.playReaction(SPEECH_SKILL_INCREASE);
    return true;
}

// (economy rung 1, shop buy/sell): buys a shop's slot-`index` standard/special item by
// computing the exact same on-screen pixel `GUIWindow_Shop::houseScreenClick`'s own
// HOUSE_TYPE_WEAPON_SHOP hit-test math (Shops.cpp) would place it at, then sending a REAL
// simulated mouse click there - this runs the actual production buy handler (PriceCalculator
// price, gold check, inventory add), not an EngineController shortcut, same "blind-replayable via
// a computed coordinate" idiom `execClickUi`'s `pBtn_ExitCancel` case already uses. Only
// HOUSE_TYPE_WEAPON_SHOP's layout is implemented (True Mettle, this rung's only shop) - a future
// rung covering armor/magic/alchemy shops needs its own hit-test formula added here, mirroring
// houseScreenClick's own per-buildingType switch.
//
// (magic rung 1) added the combined-magic-guild branch below: same real-click idiom,
// `GUIWindow_MagicGuild::houseScreenClick`'s own 12-slot spellbook shelf (MagicGuild.cpp) instead
// of the 6-slot weapon rack - the column math is identical (`(pt.x - 32) / 70`), just two rows of
// 6 (top y=90, bottom y=250, slot index + 6) instead of one row of 6 at a per-slot randomized Y.
// (A1): every refusal `buy-item` gives before it clicks, plus the gold and bag-room checks the shop's own click
// handler applies afterwards (Shops.cpp/MagicGuild.cpp: `itemBuyingPriceForPlayer` vs the party's gold, `findSpace`) -
// shared with the situation card's per-slot rows. `*outItem` receives the shelf item, `*outPrice` its price.
std::string buyItemRefusal(int index, const Item **outItem, int *outPrice) {
    if (!window_SpeakInHouse)
        return "buy-item step: no house window open.";
    DialogueId dialogue = window_SpeakInHouse->currentDialogue();
    const Item *shelfItem = nullptr;
    if (isMagicGuild(window_SpeakInHouse->houseId())) {
        if (dialogue != DIALOGUE_GUILD_BUY_BOOKS)
            return "buy-item step: guild isn't showing its buy-spells dialogue (select DIALOGUE_GUILD_BUY_BOOKS via dialog-choice first).";
        if (index < 0 || index >= 12)
            return fmt::format("buy-item index {} out of range (guild shelf stocks 12 slots).", index);
        const Item &slot = pParty->spellBooksInGuilds[window_SpeakInHouse->houseId()][index];
        if (slot.itemId == ITEM_NULL || !shop_ui_items_in_store[index])
            return fmt::format("buy-item index {}: guild shelf slot is empty.", index);
        shelfItem = &slot;
    } else {
        bool isSpecial = dialogue == DIALOGUE_SHOP_BUY_SPECIAL;
        if (dialogue != DIALOGUE_SHOP_BUY_STANDARD && !isSpecial)
            return "buy-item step: shop isn't showing a buy dialogue (select DIALOGUE_SHOP_BUY_STANDARD/SPECIAL via dialog-choice first).";
        // the alchemist 2x6 shelf - 12 slots, top row 0-5 (special row: recipe scrolls), bottom row 6-11 (special row: potions).
        HouseType type = window_SpeakInHouse->buildingType();
        if (type != HOUSE_TYPE_WEAPON_SHOP && type != HOUSE_TYPE_ARMOR_SHOP && type != HOUSE_TYPE_ALCHEMY_SHOP && type != HOUSE_TYPE_MAGIC_SHOP)
            return "buy-item step: wrong house type - only HOUSE_TYPE_WEAPON_SHOP, HOUSE_TYPE_ARMOR_SHOP, HOUSE_TYPE_ALCHEMY_SHOP and HOUSE_TYPE_MAGIC_SHOP click layouts are implemented.";
        // the magic shop shares the alchemist's 2x6 shelf. the armoury's shelf is two rows of four.
        int slots = type == HOUSE_TYPE_WEAPON_SHOP ? 6 : type == HOUSE_TYPE_ARMOR_SHOP ? 8 : 12;
        if (index < 0 || index >= slots)
            return fmt::format("buy-item index {} out of range (this shop stocks up to {} slots).", index, slots);
        const Item &slot = (isSpecial ? pParty->specialItemsInShops[window_SpeakInHouse->houseId()] : pParty->standartItemsInShops[window_SpeakInHouse->houseId()])[index];
        if (slot.itemId == ITEM_NULL || !shop_ui_items_in_store[index])
            return fmt::format("buy-item index {}: shop slot is empty.", index);
        shelfItem = &slot;
    }
    int price = PriceCalculator::itemBuyingPriceForPlayer(&pParty->activeCharacter(), shelfItem->GetValue(),
                                                          houseTable[window_SpeakInHouse->houseId()].fPriceMultiplier);
    if (pParty->GetGold() < price)
        return fmt::format("buy-item index {}: the party can't afford {} gold (has {}) - the shop refuses too.", index, price, pParty->GetGold());
    if (!pParty->activeCharacter().inventory.findSpace(*shelfItem))
        return fmt::format("buy-item index {}: {}'s bag has no room for {} - the shop refuses too (pack is full).", index,
                           pParty->activeCharacter().name, pItemTable->items[shelfItem->itemId].name);
    *outItem = shelfItem;
    *outPrice = price;
    return {};
}

// `buy-item item:<x> restock-until:<N>` - the retail restock loop. The shelf rolls only in `houseDialogueOptionSelected`
// when `shopNextRefreshTime` has lapsed, so each round leaves the house, lets one generation interval pass (+1 minute, then on to
// opening hours - the R-S17R drift trap), re-enters and opens the standard buy dialogue (which regenerates BOTH shelves), then looks
// at both. At most N restocks; none left is a named GAP. On a hit the dialogue showing the item is left open for the normal buy.
bool restockUntilItem(EngineController &game, const std::string &itemText, int maxRestocks, ReplayContext &ctx, std::string *gapReason) {
    if (!window_SpeakInHouse) {
        *gapReason = "buy-item restock-until: no house window open.";
        return false;
    }
    ItemId wanted = resolveItemIdByName(itemText);
    if (wanted == ITEM_NULL) {
        *gapReason = fmt::format("buy-item item '{}' doesn't resolve to a known ItemId.", itemText);
        return false;
    }
    const HouseId house = window_SpeakInHouse->houseId();
    const int interval = houseTable[house].generation_interval_days;
    // (item 8): an item none of this shop's rows can roll (their item classes, their treasure levels, the item's own
    // chance) never comes, and the loop only passed game days (a Fire Resistance potion at a magic shop, 60 restocks: 547 days).
    // Say so before the first day goes by.
    if (!shopCanEverStock(house, wanted) && maxRestocks > 0) {
        *gapReason = fmt::format("buy-item item '{}' ({}): this shop never stocks it (no row of house {} rolls it at its treasure level), restock-until would only pass "
                                 "up to {} game days.", itemText, pItemTable->items[wanted].name, std::to_underlying(house), maxRestocks * interval);
        return false;
    }
    const int dayAtStart = pParty->GetPlayingTime().toDays();
    auto holds = [&](const auto &shelf) {
        for (int i = 0; i < 12; i++)
            if (shelf[i].itemId == wanted) return true;
        return false;
    };
    ctx.lastBuyRestocks = 0;
    for (;;) {
        selectProprietorDialogueOption(DIALOGUE_SHOP_BUY_STANDARD);
        game.tick(6);
        bool inStandard = holds(pParty->standartItemsInShops[house]);
        if (inStandard || holds(pParty->specialItemsInShops[house])) {
            if (!inStandard) {
                // The standard buy screen has no option buttons, so selectProprietorDialogueOption() would refuse here.
                game.runGameRoutine([&] {
                    window_SpeakInHouse->houseDialogueOptionSelected(DIALOGUE_SHOP_BUY_SPECIAL);
                    window_SpeakInHouse->reinitDialogueWindow();
                    window_SpeakInHouse->initializeProprietorDialogue();
                });
                game.tick(6);
            }
            MM_INFO("[ScenarioReplay] buy-item restock-until: '{}' on the {} shelf of house {} after {} restocks (day {})", itemText, inStandard ? "standard" : "special",
                         std::to_underlying(house), ctx.lastBuyRestocks, pParty->GetPlayingTime().toDays());
            return true;
        }
        if (ctx.lastBuyRestocks >= maxRestocks) {
            *gapReason = fmt::format("buy-item item '{}': not on house {} shelves after {} restocks (restock-until exhausted). {} game days went by.", itemText,
                                     std::to_underlying(house), maxRestocks, pParty->GetPlayingTime().toDays() - dayAtStart);
            return false;
        }
        for (int k = 0; k < 4 && window_SpeakInHouse; k++) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(6);
        }
        ScenarioStep adv{"advance-time", {{"days", std::to_string(interval)}, {"minutes", "1"}}};
        ScenarioStep open{"advance-time", {{"until_open", houseTable[house].name.c_str()}}};
        if (!execAdvanceTime(game, adv, gapReason) || !execAdvanceTime(game, open, gapReason)) return false;
        const bool entered = enterHouseWithUI(game, house);
        game.tick(6);
        if (!entered || !window_SpeakInHouse) {
            *gapReason = fmt::format("buy-item restock-until: cannot re-enter house {} after restock {}.", std::to_underlying(house), ctx.lastBuyRestocks + 1);
            return false;
        }
        ctx.lastBuyRestocks++;
    }
}

// the shelf slot `buy-item item:` names, on the shelf the open buy dialogue shows (a magic guild's books or a
// shop's standard/special row). A name that matches no row, or more than one, gives -1 and a reason: a name never
// falls through to slot 0.
int shelfSlotForItemName(std::string_view name, std::string *gapReason) {
    const HouseId house = window_SpeakInHouse->houseId();
    const bool guild = isMagicGuild(house);
    const bool special = window_SpeakInHouse->currentDialogue() == DIALOGUE_SHOP_BUY_SPECIAL;
    const std::array<Item, 12> &shelf = guild ? pParty->spellBooksInGuilds[house] : special ? pParty->specialItemsInShops[house] : pParty->standartItemsInShops[house];
    int slots = 12;
    if (!guild && window_SpeakInHouse->buildingType() == HOUSE_TYPE_WEAPON_SHOP)
        slots = 6;
    else if (!guild && window_SpeakInHouse->buildingType() == HOUSE_TYPE_ARMOR_SHOP)
        slots = 8;

    const ItemId wanted = resolveItemIdByName(name);
    std::vector<int> rows;
    for (int i = 0; i < slots; i++) {
        const Item &row = shelf[i];
        if (row.itemId == ITEM_NULL)
            continue;
        if (row.itemId == wanted || ascii::noCaseEquals(pItemTable->items[row.itemId].name, name) ||
            ascii::noCaseEquals(row.GetIdentifiedName(), name) || ascii::noCaseEquals(row.GetDisplayName(), name))
            rows.push_back(i);
    }
    if (rows.size() == 1)
        return rows[0];

    auto describe = [&shelf](const std::vector<int> &slotsToList) {
        std::string text;
        for (int i : slotsToList)
            text += fmt::format("{}slot {} {} ({})", text.empty() ? "" : ", ", i, shelf[i].GetDisplayName(), std::to_underlying(shelf[i].itemId));
        return text;
    };
    if (!rows.empty()) {
        *gapReason = fmt::format("buy-item item '{}' matches {} shelf rows ({}). buy-item can't tell them apart, so nothing was bought.", name, rows.size(), describe(rows));
    } else if (wanted == ITEM_NULL) {
        *gapReason = fmt::format("buy-item item '{}' doesn't resolve to a known ItemId.", name);
    } else {
        std::vector<int> stocked;
        for (int i = 0; i < slots; i++)
            if (shelf[i].itemId != ITEM_NULL)
                stocked.push_back(i);
        *gapReason = fmt::format("buy-item item '{}': not in stock on this shelf. It holds: {}.", name, stocked.empty() ? "nothing" : describe(stocked));
    }
    return -1;
}

bool execBuyItem(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto it = step.fields.find("index");
    int index = it != step.fields.end() ? scenarioInt(it->second) : 0;
    ctx.lastBuyRestocks = 0;
    ctx.lastBuyGoldSpent = 0;
    if (auto restock = step.fields.find("restock-until"); restock != step.fields.end()) {
        auto named = step.fields.find("item");
        if (named == step.fields.end()) {
            *gapReason = "buy-item restock-until needs an 'item'.";
            return false;
        }
        if (!restockUntilItem(game, named->second, scenarioInt(restock->second), ctx, gapReason)) return false;
    }
    const int goldBefore = pParty->GetGold();
    // optional `row: standard|special` must match the open buy dialogue; optional `item: <name|id>` picks the one
    // shelf slot holding that item instead of `index`.
    if (auto row = step.fields.find("row"); row != step.fields.end() && window_SpeakInHouse) {
        DialogueId shown = window_SpeakInHouse->currentDialogue();
        if ((row->second == "standard" && shown != DIALOGUE_SHOP_BUY_STANDARD) || (row->second == "special" && shown != DIALOGUE_SHOP_BUY_SPECIAL)) {
            *gapReason = fmt::format("buy-item row '{}': the shop is not showing that row (select it via dialog-choice first).", row->second);
            return false;
        }
    }
    // the name is resolved only where a buy dialogue shows; anywhere else buyItemRefusal below gives the reason.
    const DialogueId shownDialogue = window_SpeakInHouse ? window_SpeakInHouse->currentDialogue() : DIALOGUE_NULL;
    const bool buyDialogueShown = window_SpeakInHouse && (isMagicGuild(window_SpeakInHouse->houseId()) ? shownDialogue == DIALOGUE_GUILD_BUY_BOOKS
                                                                                                         : shownDialogue == DIALOGUE_SHOP_BUY_STANDARD || shownDialogue == DIALOGUE_SHOP_BUY_SPECIAL);
    if (auto named = step.fields.find("item"); named != step.fields.end() && buyDialogueShown) {
        index = shelfSlotForItemName(named->second, gapReason);
        if (index < 0)
            return false;
    }
    const Item *item = nullptr;
    int price = 0;
    if (std::string refusal = buyItemRefusal(index, &item, &price); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }

    int x, y;
    if (isMagicGuild(window_SpeakInHouse->houseId())) {
        // Mirrors houseScreenClick's own testx/testpos column math (top row: index == column,
        // y=90; bottom row: index == column + 6, y=250) - the click center always lands inside
        // its accepted [testpos, testpos+width) x [rowY, rowY+height) box.
        x = 32 + 70 * (index % 6) + shop_ui_items_in_store[index]->width() / 2;
        y = (index < 6 ? 90 : 250) + shop_ui_items_in_store[index]->height() / 2;
    } else if (window_SpeakInHouse->buildingType() == HOUSE_TYPE_ARMOR_SHOP) {
        // Mirrors the armoury branch of houseScreenClick: four pieces per row, the top row's box ends at y=98 and the bottom row
        // starts at y=126, the top row's column centre is 86 + 105 * column and the bottom row's is 90 + 105 * column.
        const int column = index % 4;
        x = index < 4 ? 86 + 105 * column : 90 + 105 * column;
        y = index < 4 ? 98 - shop_ui_items_in_store[index]->height() / 2 : 126 + shop_ui_items_in_store[index]->height() / 2;
    } else if (window_SpeakInHouse->buildingType() == HOUSE_TYPE_ALCHEMY_SHOP || window_SpeakInHouse->buildingType() == HOUSE_TYPE_MAGIC_SHOP) {
        // Mirrors the alchemy/magic-shop branch of houseScreenClick: column = x / 75, the item box ends at y=152 (top row) or
        // y=308 (bottom row, index >= 6), is `height` tall, and is centred on x = 75 * column + 40.
        x = 75 * (index % 6) + 40;
        y = (index < 6 ? 152 : 308) - shop_ui_items_in_store[index]->height() / 2;
    } else {
        // Mirrors houseScreenClick's own testpos/weaponYPos hit-test for HOUSE_TYPE_WEAPON_SHOP - the
        // click center always lands inside its accepted [testpos, testpos+width) x [weaponYPos+30,
        // weaponYPos+30+height) box, whatever the runtime-loaded icon's own size turns out to be.
        x = 60 + index * 70;
        y = weaponYPos[index] + 30 + shop_ui_items_in_store[index]->height() / 2;
    }

    ItemId itemId = item->itemId;
    game.pressAndReleaseButton(BUTTON_LEFT, x, y);
    game.tick(5);
    ctx.lastBoughtItemId = itemId;
    ctx.lastBuyGoldSpent = goldBefore - pParty->GetGold();
    return true;
}

// sells a named inventory item back through the real DIALOGUE_SHOP_SELL click path
// (`GUIWindow_Shop::houseScreenClick` -> `Character::SalesProcess` ->
// `PriceCalculator::itemSellingPriceForPlayer`) - clicks the exact pixel `mapToInventoryGrid`'s
// own inverse (`mapFromInventoryGrid`) places the item's inventory-grid cell at, same reasoning
// as `execBuyItem` above.
// (A1): the refusals of `sell-item` before it clicks - shared with the situation card's per-item rows.
std::string sellItemRefusal(std::string_view itemName, InventoryEntry *outEntry) {
    if (!window_SpeakInHouse || window_SpeakInHouse->currentDialogue() != DIALOGUE_SHOP_SELL)
        return "sell-item step: shop isn't showing the sell dialogue (select DIALOGUE_SHOP_SELL via dialog-choice first).";
    InventoryEntry entry = findCarriedByName(pParty->activeCharacter(), itemName);
    if (!entry)
        return resolveItemIdByName(itemName) == ITEM_NULL
            ? fmt::format("sell-item item '{}' doesn't resolve to a known ItemId.", itemName)
            : fmt::format("sell-item '{}': not in the active character's inventory.", itemName);
    if (outEntry)
        *outEntry = entry;
    return {};
}

bool execSellItem(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("item");
    std::string itemName = it != step.fields.end() ? it->second : "";
    InventoryEntry entry;
    if (std::string refusal = sellItemRefusal(itemName, &entry); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }

    Recti geometry = entry.geometry();
    Pointi center = mapFromInventoryGrid(geometry.topLeft(), Pointi(14, 17)) + Pointi(geometry.w * 32 / 2, geometry.h * 32 / 2);

    game.pressAndReleaseButton(BUTTON_LEFT, center.x, center.y);
    game.tick(5);
    return true;
}

// the readiness macros. Each runs one existing verb and reports what it did as a `MACRO consequence=<name>:` line.
// A refusal is an outcome, so it returns true with the engine's own reason; only a malformed step is a gap.
static bool reportMacro(std::string_view macro, std::string outcome) {
    MM_INFO("[ScenarioReplay] MACRO consequence={}: {}", macro, outcome);
    g_lastMacroName = std::string(macro);
    g_lastMacroConsequence = std::move(outcome);
    return true;
}

static Character *memberNamed(std::string_view name) {
    const int slot = partySlotOf(name);
    return slot ? &pParty->pCharacters[slot - 1] : nullptr;
}

static int activePackCount() {
    if (!pParty->hasActiveCharacter())
        return 0;
    return static_cast<int>(std::ranges::distance(pParty->activeCharacter().inventory.entries()));
}

static std::string itemLabel(const InventoryEntry &entry) {
    return entry ? std::string(pItemTable->items[entry.get()->itemId].name) : "nothing";
}


// `equip(member, slot, item)`: moves a carried item from the member's pack into the slot, or swaps it with the item there.
// Nothing is conjured, so a named item the pack does not carry is a refusal.
bool execMacroEquip(const ScenarioStep &step, std::string *gapReason) {
    auto field = [&](const char *key) {
        auto it = step.fields.find(key);
        return it != step.fields.end() ? it->second : std::string();
    };
    std::string memberName = field("member");
    std::string slotName = field("slot");
    std::string itemName = field("item");

    if (memberName.empty() || slotName.empty() || itemName.empty()) {
        *gapReason = "macro-equip takes three fields: member (a party member's name), slot (armour, helm, belt, cloak, gloves, boots, amulet, ring, "
                     "shield, weapon, bow) and item (a name from that member's pack, party.members[].pack in the situation).";
        return false;
    }
    Character *character = memberNamed(memberName);
    if (!character)
        return reportMacro("equip", fmt::format("refused: no party member named '{}'", memberName));
    const MacroSlotName *wear = macroSlotByName(slotName);
    if (!wear) {
        *gapReason = fmt::format("macro-equip slot '{}' isn't a paperdoll slot name (armour, helm, belt, cloak, gloves, boots, amulet, ring, shield, weapon, bow).", slotName);
        return false;
    }
    ItemSlot slot = wear->slot;
    // `ring` named the first ring slot only, so a second ring replaced the first and five of the six ring slots stayed
    // empty for a whole run. A ring goes onto the first free finger, as a player puts it; with all six worn the first is swapped.
    if (slot == ITEM_SLOT_RING1) {
        for (ItemSlot ring : {ITEM_SLOT_RING1, ITEM_SLOT_RING2, ITEM_SLOT_RING3, ITEM_SLOT_RING4, ITEM_SLOT_RING5, ITEM_SLOT_RING6})
            if (!character->inventory.entry(ring)) {
                slot = ring;
                break;
            }
    }
    ItemId itemId = resolveItemIdByName(itemName);
    if (itemId == ITEM_NULL) {
        *gapReason = fmt::format("macro-equip item '{}' doesn't resolve to a known ItemId.", itemName);
        return false;
    }

    InventoryEntry carried;
    if (std::string refusal = swapEquipRefusal(*character, slot, itemId, slotName, &carried); !refusal.empty())
        return reportMacro("equip", "refused: " + refusal);
    std::string slotBefore = itemLabel(character->inventory.entry(slot));
    int entriesBefore = static_cast<int>(std::ranges::distance(character->inventory.entries()));
    if (character->inventory.entry(slot)) {
        std::string swapRefusal;
        if (!swapEquippedFromPack(*character, slot, itemId, slotName, &swapRefusal))
            return reportMacro("equip", "refused: " + swapRefusal);
    } else {
        Item incoming = character->inventory.take(carried);
        character->inventory.equip(slot, incoming);
    }
    return reportMacro("equip", fmt::format("{} equips {} in {}: slot {} -> {}, inventory entries {} -> {}", character->name,
                                            pItemTable->items[itemId].name, slotName, slotBefore,
                                            itemLabel(character->inventory.entry(slot)), entriesBefore,
                                            std::ranges::distance(character->inventory.entries())));
}

bool execMacroUnequip(const ScenarioStep &step, std::string *gapReason) {
    auto field = [&](const char *key) {
        auto it = step.fields.find(key);
        return it != step.fields.end() ? it->second : std::string();
    };
    const std::string memberName = field("member");
    const std::string slotName = field("slot");
    if (memberName.empty() || slotName.empty()) {
        *gapReason = "macro-unequip takes two fields: member (a party member's name) and slot (armour, helm, belt, cloak, gloves, boots, "
                     "amulet, ring, ring2 to ring6, shield, weapon, bow - the names party.members[].worn lists).";
        return false;
    }
    Character *character = memberNamed(memberName);
    if (!character)
        return reportMacro("unequip", fmt::format("refused: no party member named '{}'", memberName));
    std::optional<ItemSlot> slot;
    for (ItemSlot candidate : allItemSlots())
        if (ascii::noCaseEquals(slotName, wornSlotName(candidate)))
            slot = candidate;
    if (!slot) {
        *gapReason = fmt::format("macro-unequip slot '{}' isn't a paperdoll slot name (armour, helm, belt, cloak, gloves, boots, amulet, ring, "
                                 "ring2 to ring6, shield, weapon, bow).", slotName);
        return false;
    }
    // "ring" is the first ring slot; a member whose first finger is bare takes off the first ring worn.
    if (*slot == ITEM_SLOT_RING1 && !character->inventory.entry(ITEM_SLOT_RING1)) {
        for (ItemSlot ring : {ITEM_SLOT_RING2, ITEM_SLOT_RING3, ITEM_SLOT_RING4, ITEM_SLOT_RING5, ITEM_SLOT_RING6})
            if (character->inventory.entry(ring)) {
                slot = ring;
                break;
            }
    }
    InventoryEntry worn = character->inventory.entry(*slot);
    if (!worn)
        return reportMacro("unequip", fmt::format("refused: {} wears nothing in {}", character->name, slotName));
    const std::string itemName = itemLabel(worn);
    if (!character->inventory.canAdd(*worn))
        return reportMacro("unequip", fmt::format("refused: {} has no room in the pack for {}", character->name, itemName));
    const int entriesBefore = static_cast<int>(std::ranges::distance(character->inventory.entries()));
    character->inventory.add(character->inventory.take(worn));
    return reportMacro("unequip", fmt::format("{} takes off {} from {} into the pack: slot {} -> {}, inventory entries {} -> {}", character->name,
                                              itemName, wornSlotName(*slot), itemName, itemLabel(character->inventory.entry(*slot)), entriesBefore,
                                              std::ranges::distance(character->inventory.entries())));
}

// `drink(member, potion)`: the member drinks a carried potion through `use-item`, the same path the drag-on-portrait gesture takes.
// The first party member, in party order, whose pack holds the potion is the one who uses it, and the potion goes onto `member`
//. A potion no member carries is a refusal, and nothing is healed by hand.
bool execMacroDrink(EngineController &game, const ScenarioStep &step) {
    auto field = [&](const char *key) {
        auto it = step.fields.find(key);
        return it != step.fields.end() ? it->second : std::string();
    };
    std::string memberName = field("member");
    Character *drinker = memberNamed(memberName);
    if (!drinker)
        return reportMacro("drink", fmt::format("refused: no party member named '{}'", memberName));
    if (std::string wait = waitForPartyTurn(game); !wait.empty())
        return reportMacro("drink", "refused: " + wait);
    const std::string potion = field("potion");
    int holder = -1;
    // the first holder who can act hands it over. A dead or unconscious member's pack is not opened in the world
    // (the portrait click refuses), and with the knight dead the last one standing could not drink her own potion.
    for (int pass = 0; pass < 2 && holder < 0; pass++)
        for (int i = 0; i < pParty->activeCharacterCount() && holder < 0; i++)
            if ((pass == 1 || pParty->pCharacters[i].CanAct()) && findCarriedByName(pParty->pCharacters[i], potion))
                holder = i;
    // a quest reward handed "in hand" (Add(ItemInHand, ...)) sits on the cursor, in no pack. The player clicks it on a
    // portrait; here it goes into the drinker's pack first (anyone's if that is full), and is drunk from there.
    const Item &held = pParty->pPickedItem;
    if (holder < 0 && held.itemId != ITEM_NULL && held.isPotion() &&
        (pItemTable->items[held.itemId].name == potion || held.GetDisplayName() == potion || held.GetIdentifiedName() == potion ||
         std::to_string(std::to_underlying(held.itemId)) == potion)) {
        const int drinkerSlot = static_cast<int>(drinker - &pParty->pCharacters[0]);
        for (int k = -1; k < pParty->activeCharacterCount() && holder < 0; k++) {
            const int i = k < 0 ? drinkerSlot : k;
            if (pParty->pCharacters[i].inventory.tryAdd(held)) {
                pParty->takeHoldingItem();
                holder = i;
            }
        }
        if (holder < 0)
            return reportMacro("drink", fmt::format("refused: {} is on the cursor and no pack has room to take it - make room first", potion));
    }
    if (holder < 0)
        return reportMacro("drink", fmt::format("refused: no party member carries {}", potion));
    Character &giver = pParty->pCharacters[holder];
    const int drinkerIndex = static_cast<int>(drinker - &pParty->pCharacters[0]);
    std::string refusal;
    // In a turn-based fight only the member on turn acts, and no portrait click makes another member the active one. That member
    // takes the bottle out of the holder's pack and clicks the drinker's portrait with it, which spends the turn.
    if (InventoryEntry bottle = findCarriedByName(giver, potion); pParty->bTurnBasedModeOn && pParty->hasActiveCharacter() &&
                                                                  pParty->activeCharacterIndex() != holder && bottle && bottle->isPotion() &&
                                                                  bottle->itemId != ITEM_POTION_BOTTLE) {
        Character &onTurn = pParty->activeCharacter();
        const int onTurnIndex = pParty->activeCharacterIndex();
        const std::vector<int> effectsBefore = memberEffectsOf(*drinker);
        const int hpBeforeTheBottle = drinker->GetHealth();
        const Item taken = *bottle.get();
        pParty->setHoldingItem(giver.inventory.take(bottle));
        onTurn.useItem(drinkerIndex, false);
        game.tick(1);
        if (pParty->pPickedItem.itemId != ITEM_NULL || memberEffectsOf(*drinker) == effectsBefore) {
            giver.inventory.tryAdd(pParty->pPickedItem.itemId != ITEM_NULL ? pParty->takeHoldingItem() : taken);
            return reportMacro("drink", fmt::format("refused: {} took {} from {}'s pack for {} and the game did not use it, the bottle is back in the pack",
                                                    onTurn.name, potion, giver.name, drinker->name));
        }
        g_reflexes.h1DrankMember = onTurnIndex;
        reportFightItem("drink", drinker->name, potion, true, hpBeforeTheBottle, drinker->GetHealth());
        return reportMacro("drink", fmt::format("{} drinks {} from {}'s pack, handed over by {}, who is on turn", drinker->name, potion, giver.name, onTurn.name));
    }
    if (!selectMemberOnPortrait(giver.name, &refusal))
        return reportMacro("drink", "refused: " + refusal);
    if (!pParty->hasActiveCharacter())
        return reportMacro("drink", "refused: no party member is active right now (turn-based mode, nobody's turn), try again after the next pause");
    const int hpBefore = drinker->GetHealth();
    ScenarioStep use{"use-item", {{"do", "use-item"}, {"item", potion}, {"target-character", std::to_string(drinkerIndex)}}};
    if (!execUseItem(game, use, &refusal))
        return reportMacro("drink", "refused: " + refusal);
    // the drink spends the giver's turn, so the H0 potion reflex does not drink for them again before the next pause.
    g_reflexes.h1DrankMember = holder;
    reportFightItem("drink", drinker->name, potion, pParty->bTurnBasedModeOn, hpBefore, drinker->GetHealth());
    return reportMacro("drink", fmt::format("{} drinks {}{}", drinker->name, potion,
                                            holder == drinkerIndex ? "" : fmt::format(" from {}'s pack", giver.name)));
}

static Pointi inventoryCellCenter(InventoryEntry entry) {
    return mapFromInventoryGrid(entry.geometry().topLeft(), Pointi(14, 17)) + Pointi(16, 16);
}

// `mix(bottle, reagent)`: the first member, in party order, whose pack holds both mixes them with the engine's own right-click
// combine. The reagent is picked up from its cell, then a right click on the bottle's cell runs `UI_OnMouseRightClick`, so the
// potion and its power come from the engine's combine table. A combine that leaves the bottle as it was is a refusal.
bool execMacroMix(EngineController &game, const ScenarioStep &step) {
    auto field = [&](const char *key) {
        auto it = step.fields.find(key);
        return it != step.fields.end() ? it->second : std::string();
    };
    std::string bottleName = field("bottle");
    std::string reagentName = field("reagent");
    int holder = -1;
    for (int i = 0; i < pParty->activeCharacterCount() && holder < 0; i++)
        if (findCarriedByName(pParty->pCharacters[i], bottleName) && findCarriedByName(pParty->pCharacters[i], reagentName))
            holder = i;
    if (holder < 0)
        return reportMacro("mix", fmt::format("refused: no party member carries both a {} and a {}", bottleName, reagentName));
    Character *mixer = &pParty->pCharacters[holder];
    if (!mixer->CanAct())
        return reportMacro("mix", fmt::format("refused: {} can't act right now (dead/unconscious/asleep).", mixer->name));

    std::string refusal;
    ScenarioStep select{"select-character", {{"do", "select-character"}, {"character", mixer->name}}};
    if (!execSelectCharacter(select, &refusal))
        return reportMacro("mix", "refused: " + refusal);
    if (current_screen_type != SCREEN_CHARACTERS || current_character_screen_window != WINDOW_CHARACTER_INVENTORY)
        game.goToInventory(holder);

    // a Haste scroll in the same pack was picked for the Haste potion and "the engine did not combine" them.
    auto mixable = [&](const std::string &name) {
        for (InventoryEntry entry : mixer->inventory.entries()) {
            if (entry.zone() == INVENTORY_ZONE_EQUIPMENT)
                continue;
            const Item &item = *entry.get();
            if ((item.type() == ITEM_TYPE_POTION || item.type() == ITEM_TYPE_REAGENT) && pItemTable->items[item.itemId].name == name)
                return entry;
        }
        return findCarriedByName(*mixer, name);
    };
    InventoryEntry bottle = mixable(bottleName);
    InventoryEntry reagent = mixable(reagentName);
    const Pointi bottleGrid = bottle.geometry().topLeft();
    const ItemId reagentId = reagent->itemId;
    const int healthBeforeMix = mixer->health;
    game.pressAndReleaseButton(BUTTON_LEFT, inventoryCellCenter(reagent));
    game.tick(1);
    if (pParty->pPickedItem.itemId != reagentId)
        return reportMacro("mix", fmt::format("refused: {} did not come into the hand from the pack.", reagentName));
    // The combine runs on each frame the right button is held (GUIWindow's update), so the release comes after a tick.
    game.pressButton(BUTTON_RIGHT, inventoryCellCenter(bottle));
    game.tick(2);
    game.releaseButton(BUTTON_RIGHT, inventoryCellCenter(bottle));
    game.tick(2);

    InventoryEntry mixed = mixer->inventory.entry(bottleGrid);
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        mixer->inventory.tryAdd(pParty->takeHoldingItem());
        return reportMacro("mix", fmt::format("refused: the engine did not combine {} with {}.", reagentName, bottleName));
    }
    // a mix beyond the mixer's Alchemy explodes - both potions are gone and the mixer is hurt. The cell is empty
    // then, and reading the potion out of it aborted the engine. An explosion is an outcome like any other.
    if (!mixed) {
        std::string blast = fmt::format("the mix failed: {} mixed {} into the {} beyond their Alchemy - it exploded, both are gone, hit points {} -> {}",
                                        mixer->name, reagentName, bottleName, healthBeforeMix, mixer->health);
        if (current_screen_type == SCREEN_CHARACTERS) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(2);
        }
        return reportMacro("mix", blast);
    }
    std::string outcome = fmt::format("{} mixes {} into the {}: the bottle is now {}, power {}", mixer->name, reagentName,
                                      bottleName, pItemTable->items[mixed->itemId].name, mixed->potionPower);
    if (current_screen_type == SCREEN_CHARACTERS) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }
    return reportMacro("mix", outcome);
}

// `shop:<name>` on `macro-buy`/`macro-sell`: walks in through `click-world` (the house's own door event rolls the buy stock),
// then opens `row`. Without `shop` the open house is used as it is.
static bool enterShopForMacro(EngineController &game, const std::string &shop, DialogueId row, std::string *gapReason) {
    if (shop.empty())
        return true;
    ScenarioStep walk;
    walk.fields["mark"] = shop;
    if (!execClickWorld(game, walk, gapReason))
        return false;
    if (!window_SpeakInHouse) {
        *gapReason = fmt::format("shop '{}': no house window after walking in.", shop);
        return false;
    }
    // A combined magic guild has no standard row, its buy row is the spellbook shelf.
    if (row == DIALOGUE_SHOP_BUY_STANDARD && isMagicGuild(window_SpeakInHouse->houseId()))
        row = DIALOGUE_GUILD_BUY_BOOKS;
    if (window_SpeakInHouse->currentDialogue() != row) {
        selectProprietorDialogueOption(row);
        game.tick(6);
    }
    if (window_SpeakInHouse->currentDialogue() != row) {
        *gapReason = fmt::format("shop '{}' did not open the row the macro sells from.", shop);
        return false;
    }
    return true;
}

// The cheapest item of `wanted` on the open buy row, as its index, or -1 with the row's listing for the refusal.
static int cheapestOfTypeOnBuyRow(ItemType wanted, std::string *listing) {
    const HouseId house = window_SpeakInHouse->houseId();
    const bool special = window_SpeakInHouse->currentDialogue() == DIALOGUE_SHOP_BUY_SPECIAL;
    const auto &shelf = special ? pParty->specialItemsInShops[house] : pParty->standartItemsInShops[house];
    int best = -1, bestPrice = 0;
    for (int i = 0; i < 12; i++) {
        if (shelf[i].itemId == ITEM_NULL)
            continue;
        int price = PriceCalculator::itemBuyingPriceForPlayer(&pParty->activeCharacter(), shelf[i].GetValue(), houseTable[house].fPriceMultiplier);
        *listing += fmt::format("{}{} {}g", listing->empty() ? "" : ", ", pItemTable->items[shelf[i].itemId].name, price);
        if (shelf[i].type() == wanted && (best < 0 || price < bestPrice)) {
            best = i;
            bestPrice = price;
        }
    }
    return best;
}

// The shelf slot `macro-buy` buys from a magic guild, or -1 with the refusal. A named `item` is the book on that slot. Without one it
// is the cheapest book the active member can learn.
static int guildBookIndexForMacro(const ScenarioStep &step, std::string *refusal) {
    const HouseId house = window_SpeakInHouse->houseId();
    Character &learner = pParty->activeCharacter();
    auto named = step.fields.find("item");
    const bool byName = named != step.fields.end() && !named->second.empty();
    const ItemId wanted = byName ? resolveItemIdByName(named->second) : ITEM_NULL;
    int best = -1, bestPrice = 0;
    std::string listing;
    for (int i = 0; i < 12; i++) {
        const Item &slot = pParty->spellBooksInGuilds[house][i];
        if (slot.itemId == ITEM_NULL)
            continue;
        const auto &name = pItemTable->items[slot.itemId].name;
        listing += fmt::format("{}{}", listing.empty() ? "" : ", ", name);
        if (byName) {
            // a spell's scroll and its book carry one name, and the name alone resolves to the scroll.
            if (slot.itemId == wanted || ascii::toLower(name) == ascii::toLower(named->second))
                return i;
            continue;
        }
        const SpellId spell = spellForSpellbook(slot.itemId);
        const CombinedSkillValue val = learner.getSkillValue(skillForSpell(spell));
        if (learner.bHaveSpell[spell] || !learner.CanAct() || val.level() == 0 || pSpellDatas[spell].skillMastery > val.mastery())
            continue;
        int price = PriceCalculator::itemBuyingPriceForPlayer(&learner, slot.GetValue(), houseTable[house].fPriceMultiplier);
        if (best < 0 || price < bestPrice) {
            best = i;
            bestPrice = price;
        }
    }
    if (byName)
        *refusal = fmt::format("refused: buy: '{}' isn't on the guild's shelf - it stocks: {}", named->second, listing);
    else if (best < 0)
        *refusal = fmt::format("refused: buy: {} can learn none of the books on the guild's shelf - it stocks: {}", learner.name, listing);
    return best;
}

// `buy-spellbook "Regeneration"` in the Self Guild resolved the name globally to the scroll (370), built it by id and
// priced it with house 139's multiplier: a scroll for 92 gold, or the book for 920 where the shelf asks 1380, and from any spot
// in the world. In the original a book is bought by clicking it on the open guild's shelf, so that is what this does.
bool execBuySpellbookFromGuild(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    const bool guildOpen = window_SpeakInHouse && isMagicGuild(window_SpeakInHouse->houseId());
    if (!guildOpen) {
        if (!playersParty())
            return execBuySpellbook(step, gapReason);  // setup-style cards on a new game, as before
        *gapReason = "buy-spellbook buys from the shelf of an open magic guild, and no guild is open here - walk in first "
                     "(click-world the guild, or macro-buy with shop = the guild)";
        return false;
    }
    if (window_SpeakInHouse->currentDialogue() != DIALOGUE_GUILD_BUY_BOOKS) {
        selectProprietorDialogueOption(DIALOGUE_GUILD_BUY_BOOKS);
        game.tick(6);
    }
    if (window_SpeakInHouse->currentDialogue() != DIALOGUE_GUILD_BUY_BOOKS) {
        *gapReason = fmt::format("buy-spellbook: {} did not open its book shelf (is the active member a member of the guild?)",
                                 houseTable[window_SpeakInHouse->houseId()].name);
        return false;
    }
    std::string refusal;
    const int index = guildBookIndexForMacro(step, &refusal);
    if (index < 0) {
        *gapReason = "buy-spellbook " + refusal.substr(refusal.rfind("buy: ") == std::string::npos ? 0 : refusal.rfind("buy: ") + 5);
        return false;
    }
    ScenarioStep buy = step;
    buy.verb = "buy-item";
    buy.fields["index"] = std::to_string(index);
    buy.fields.erase("item");  // the row is already chosen, a name would resolve it a second time
    const int goldBefore = pParty->GetGold();
    if (!execBuyItem(game, buy, ctx, gapReason))
        return false;
    if (pParty->GetGold() == goldBefore) {
        *gapReason = fmt::format("buy-spellbook: the shelf click did not buy {} (gold stays {})", pItemTable->items[ctx.lastBoughtItemId].name, goldBefore);
        return false;
    }
    return true;
}

// `buy(item)`: the shop's own buy click (`execBuyItem`) with the gold and inventory facts before and after.
// With no `item` it buys the cheapest of `type` (a `macro-equip` slot name, potion by default) on the open row, and a row without
// one is a refusal that lists the row. `member` makes that member the active one before the walk in, so the piece lands in their bag.
bool execMacroBuy(EngineController &game, const ScenarioStep &step, ReplayContext &ctx) {
    auto shop = step.fields.find("shop");
    auto row = step.fields.find("row");
    auto type = step.fields.find("type");
    auto member = step.fields.find("member");
    ItemType wanted = ITEM_TYPE_POTION;
    if (type != step.fields.end()) {
        const MacroSlotName *entry = macroSlotByName(type->second);
        if (!entry)
            return reportMacro("buy", fmt::format("refused: buy: type '{}' isn't a slot name (armour, helm, belt, cloak, gloves, boots, amulet, ring, shield, weapon, bow).", type->second));
        wanted = entry->type;
    }
    if (member != step.fields.end() && !member->second.empty()) {
        ScenarioStep select{"select-character", {{"do", "select-character"}, {"character", member->second}}};
        std::string refusal;
        if (!execSelectCharacter(select, &refusal))
            return reportMacro("buy", "refused: " + refusal);
    }
    std::string gap;
    if (!enterShopForMacro(game, shop != step.fields.end() ? shop->second : "",
                           row != step.fields.end() && row->second == "special" ? DIALOGUE_SHOP_BUY_SPECIAL : DIALOGUE_SHOP_BUY_STANDARD, &gap))
        return reportMacro("buy", "refused: " + gap);

    int goldBefore = pParty->GetGold();
    int entriesBefore = activePackCount();
    ScenarioStep buy = step;
    buy.verb = "buy-item";
    auto named = step.fields.find("item");
    if (window_SpeakInHouse && isMagicGuild(window_SpeakInHouse->houseId())) {
        std::string refusal;
        int index = guildBookIndexForMacro(step, &refusal);
        if (index < 0)
            return reportMacro("buy", refusal);
        buy.fields["index"] = std::to_string(index);
    } else if (named == step.fields.end() || named->second.empty()) {
        if (!window_SpeakInHouse || (window_SpeakInHouse->currentDialogue() != DIALOGUE_SHOP_BUY_STANDARD && window_SpeakInHouse->currentDialogue() != DIALOGUE_SHOP_BUY_SPECIAL))
            return reportMacro("buy", "refused: buy: the shop is not showing a buy row.");
        std::string listing;
        int index = cheapestOfTypeOnBuyRow(wanted, &listing);
        if (index < 0)
            return reportMacro("buy", fmt::format("refused: buy: no {} on the {} row of '{}' - it stocks: {}",
                                                  type != step.fields.end() ? type->second : "potion",
                                                  window_SpeakInHouse->currentDialogue() == DIALOGUE_SHOP_BUY_SPECIAL ? "special" : "standard",
                                                  houseTable[window_SpeakInHouse->houseId()].name, listing));
        buy.fields["index"] = std::to_string(index);
    }
    if (!execBuyItem(game, buy, ctx, &gap))
        return reportMacro("buy", "refused: " + gap);
    if (pParty->GetGold() == goldBefore)
        return reportMacro("buy", fmt::format("refused: buy: the shop's click did not buy {} (gold stays {}).", pItemTable->items[ctx.lastBoughtItemId].name, goldBefore));
    return reportMacro("buy", fmt::format("bought {} for {} gold: gold {} -> {}, inventory entries {} -> {}",
                                          pItemTable->items[ctx.lastBoughtItemId].name, ctx.lastBuyGoldSpent, goldBefore,
                                          pParty->GetGold(), entriesBefore, activePackCount()));
}

// `sell(item)`: the shop's own sell click (`execSellItem`) with the gold fact before and after.
bool execMacroSell(EngineController &game, const ScenarioStep &step) {
    auto it = step.fields.find("item");
    std::string itemName = it != step.fields.end() ? it->second : "";
    auto shop = step.fields.find("shop");
    std::string gap;
    if (!enterShopForMacro(game, shop != step.fields.end() ? shop->second : "", DIALOGUE_SHOP_SELL, &gap))
        return reportMacro("sell", "refused: " + gap);
    // a step boundary reopens a shop at its first menu, so the sell row of the shop the party stands in is opened here.
    const HouseType houseType = window_SpeakInHouse ? window_SpeakInHouse->buildingType() : HOUSE_TYPE_INVALID;
    const bool buysItems = houseType == HOUSE_TYPE_WEAPON_SHOP || houseType == HOUSE_TYPE_ARMOR_SHOP || houseType == HOUSE_TYPE_MAGIC_SHOP ||
                           houseType == HOUSE_TYPE_ALCHEMY_SHOP;
    if (buysItems && window_SpeakInHouse->currentDialogue() != DIALOGUE_SHOP_SELL) {
        selectProprietorDialogueOption(DIALOGUE_SHOP_SELL);
        game.tick(6);
    }
    int goldBefore = pParty->GetGold();
    int entriesBefore = activePackCount();
    ScenarioStep sell = step;
    sell.verb = "sell-item";
    if (!execSellItem(game, sell, &gap))
        return reportMacro("sell", "refused: " + gap);
    bool itemLeftPack = activePackCount() < entriesBefore;
    bool goldRose = pParty->GetGold() > goldBefore;
    if (!itemLeftPack || !goldRose)
        return reportMacro("sell", fmt::format("refused: sell: the shop did not take {} (gold {} -> {}, inventory entries {} -> {})",
                                               itemName, goldBefore, pParty->GetGold(), entriesBefore, activePackCount()));
    return reportMacro("sell", fmt::format("sold {}: gold {} -> {}, inventory entries {} -> {}", itemName, goldBefore,
                                           pParty->GetGold(), entriesBefore, activePackCount()));
}

// `repair(member, shop)`: the shop's own Repair row mends every broken item the member wears or carries. The row shows
// only the backpack, so a worn item is taken off, clicked there and put back on - what a player does. A shop of the wrong kind
// or too little gold leaves the item broken, and the report says so.
bool execMacroRepair(EngineController &game, const ScenarioStep &step) {
    auto field = [&](const char *key) {
        auto it = step.fields.find(key);
        return it != step.fields.end() ? it->second : std::string();
    };
    Character *character = memberNamed(field("member"));
    if (!character)
        return reportMacro("repair", fmt::format("refused: no party member named '{}' (member is whose gear the shop mends)", field("member")));
    std::string gap;
    if (!enterShopForMacro(game, field("shop"), DIALOGUE_SHOP_REPAIR, &gap))
        return reportMacro("repair", "refused: " + gap);
    if (!window_SpeakInHouse)
        return reportMacro("repair", "refused: the party is not in a shop - walk into one (click-world) or name it in `shop`");
    if (!selectMemberOnPortrait(character->name, &gap))
        return reportMacro("repair", "refused: " + gap);
    if (window_SpeakInHouse->currentDialogue() != DIALOGUE_SHOP_REPAIR) {
        selectProprietorDialogueOption(DIALOGUE_SHOP_REPAIR);
        game.tick(6);
    }
    if (window_SpeakInHouse->currentDialogue() != DIALOGUE_SHOP_REPAIR)
        return reportMacro("repair", "refused: this house has no Repair row");

    struct Broken { ItemSlot slot; ItemId itemId; };
    std::vector<Broken> broken;
    for (InventoryEntry entry : character->inventory.entries())
        if (entry->IsBroken())
            broken.push_back({entry.slot(), entry->itemId});
    if (broken.empty())
        return reportMacro("repair", fmt::format("refused: {} wears and carries nothing broken", character->name));

    const int goldBefore = pParty->GetGold();
    std::string mended, left;
    for (const Broken &one : broken) {
        const std::string name = pItemTable->items[one.itemId].name;
        InventoryEntry inPack;
        std::optional<Item> setAside;
        Pointi setAsideAt;
        if (one.slot != ITEM_SLOT_INVALID) {
            Item worn = character->inventory.take(character->inventory.entry(one.slot));
            inPack = character->inventory.tryAdd(worn);
            if (!inPack) {  // a full pack: a player sets a pack item aside to make room, so one that frees enough space is lifted out for the click
                for (InventoryEntry candidate : character->inventory.entries()) {
                    if (candidate.slot() != ITEM_SLOT_INVALID || candidate->IsBroken())
                        continue;
                    const Pointi at = candidate.geometry().topLeft();
                    const Item aside = character->inventory.take(candidate);
                    inPack = character->inventory.tryAdd(worn);
                    if (inPack) {
                        setAside = aside;
                        setAsideAt = at;
                        break;
                    }
                    character->inventory.add(at, aside);
                }
            }
            if (!inPack) {
                character->inventory.equip(one.slot, worn);
                left += fmt::format("{}{} (no room in the pack to take it off)", left.empty() ? "" : ", ", name);
                continue;
            }
        } else {
            for (InventoryEntry entry : character->inventory.entries())
                if (entry.slot() == ITEM_SLOT_INVALID && entry->itemId == one.itemId && entry->IsBroken())
                    inPack = entry;
        }
        if (inPack) {
            Recti geometry = inPack.geometry();
            Pointi center = mapFromInventoryGrid(geometry.topLeft(), Pointi(14, 17)) + Pointi(geometry.w * 32 / 2, geometry.h * 32 / 2);
            const int goldAtClick = pParty->GetGold();
            game.pressAndReleaseButton(BUTTON_LEFT, center.x, center.y);
            game.tick(5);
            if (inPack->IsBroken())
                left += fmt::format("{}{} ({})", left.empty() ? "" : ", ", name,
                                    inPack->canSellRepairIdentifyAt(window_SpeakInHouse->houseId()) ? "not enough gold" : "this shop does not mend its kind");
            else
                mended += fmt::format("{}{} for {} gold", mended.empty() ? "" : ", ", name, goldAtClick - pParty->GetGold());
            if (one.slot != ITEM_SLOT_INVALID) {
                Item back = character->inventory.take(inPack);
                character->inventory.equip(one.slot, back);
                if (setAside)
                    character->inventory.add(setAsideAt, *setAside);
            }
        }
    }
    if (mended.empty())
        return reportMacro("repair", fmt::format("refused: repair: {} mended nothing - still broken [{}]: gold {} -> {}", character->name, left, goldBefore, pParty->GetGold()));
    return reportMacro("repair", fmt::format("{}: mended [{}], still broken [{}]: gold {} -> {}", character->name, mended, left, goldBefore, pParty->GetGold()));
}

// `loot(nearby)`: loots the body in reach with `loot-actor`'s `if_any` (nothing in reach is a refusal, not a gap).
bool execMacroLoot(EngineController &game, const ScenarioStep &step, ReplayContext &ctx) {
    int goldBefore = pParty->GetGold();
    int entriesBefore = activePackCount();
    ScenarioStep loot = step;
    loot.verb = "loot-actor";
    loot.fields["if_any"] = "1";
    std::string gap;
    if (!execLootActor(game, loot, ctx, &gap))
        return reportMacro("loot", "refused: " + gap);
    // the answer said how far the nearest body lies and not where, and said nothing at all when no body was in reach -
    // after a strike that killed across the whole map the player could not walk to the loot. The place is named in both answers.
    int bodies = 0;
    float nearestBody = 0;
    Vec3f nearestBodyPos;
    for (const Actor &actor : pActors) {
        if (actor.aiState != Dead)
            continue;
        const float dist = distance3D(actor.pos, pParty->pos);
        if (!bodies || dist < nearestBody) {
            nearestBody = dist;
            nearestBodyPos = actor.pos;
        }
        bodies++;
    }
    const std::string where = bodies ? fmt::format("the nearest {:.0f} units away at ({:.0f}, {:.0f})", nearestBody, nearestBodyPos.x, nearestBodyPos.y) : std::string();
    if (!ctx.lastActorLooted)
        return reportMacro("loot", bodies ? fmt::format("refused: nothing to loot in reach - {} bodies lie on the map, {}", bodies, where)
                                          : std::string("refused: nothing to loot in reach"));
    const std::string left = bodies ? fmt::format("{} more bodies to loot, {}", bodies, where) : std::string("no body left to loot");
    return reportMacro("loot", fmt::format("looted: gold {} -> {}, inventory entries {} -> {}, {}", goldBefore, pParty->GetGold(),
                                           entriesBefore, activePackCount(), left));
}

// `macro-hunt` (the brain's hunt). Each engagement walks to a group member, preferring one already in melee reach,
// fights it with macroFight, and loots the bodies it left. It repeats until max_kills, until no member is left to engage, or
// until the lowest member is under hp_floor (then the party walks back to where the hunt began). A member that flees out of
// reach ends only that engagement, so the hunt goes on to the next member in reach.
// the walk to a member is real time until the member is within kHuntEngageDistance, and the fight is turn-based.
// a member another actor is fighting is skipped, so every kill the hunt counts is one the party makes.
constexpr int kHuntMaxTriesPerMember = 3;  // engagements that end with the member still alive before it is set aside
constexpr int kHuntMaxEngagements = 60;
constexpr float kHuntEngageDistance = 1000.0f;
constexpr float kHuntWalkStopDistance = kHuntEngageDistance / 2;  // go-to stops up to ~120 units short of its goal
constexpr float kHuntWalkLeg = 200.0f;  // the longest stretch a hunt walks before it looks at the party's hp

// Whether the navmesh route from `from` to `goal` runs over a teleporter pad's footprint.
static bool routeRidesAPad(const Vec3f &from, const Vec3f &goal) {
    const EngineRoute route = navEngineRoute(from, goal);
    Vec3f previous = from;
    for (const Vec3f &waypoint : route.waypoints) {
        const float length = distance3D(previous, waypoint);
        for (int i = 0; i * 25.0f <= length; i++) {
            const float along = i * 25.0f;
            const Vec3f at = previous + (waypoint - previous) * (length > 0 ? along / length : 0.0f);
            for (const PadBox &box : teleporterPadBoxes())
                if (at.x >= box.x0 && at.x <= box.x1 && at.y >= box.y0 && at.y <= box.y1)
                    return true;
        }
        previous = waypoint;
    }
    return false;
}

// The water an unprotected party drowns in, on the route `go-to` plans to `goal`.
static bool routeCrossesWater(const Vec3f &from, const Vec3f &goal) {
    return !partyCanSurviveWater() && wetUnitsAlong(from, navEngineRoute(from, goal).waypoints) > 0.0f;
}

// `group` is a monster id, or a name the monster's internal or displayed name starts with.
static bool isHuntMember(const Actor &actor, const std::string &group) {
    MonsterId row = actor.monsterInfo.id != MONSTER_INVALID ? actor.monsterInfo.id : actor.monsterId;
    bool numeric = !group.empty() && group.find_first_not_of("0123456789") == std::string::npos;
    if (numeric)
        return row != MONSTER_INVALID && std::stoi(group) == static_cast<int>(row);
    return actorNameMatches(actor, group);
}

// the engine's own target pick for the member, not the party. Another actor that would fight the member first
// finishes it during the hunt's walk, so the party gets no kill for it.
Actor *contestingRival(Actor &member) {
    Pid rival;
    Actor::_SelectTarget(actorIndexOf(&member), &rival, false);
    return rival.type() == OBJECT_Actor ? &pActors[rival.id()] : nullptr;
}

static int partyHealth() {
    int total = 0;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        total += pParty->pCharacters[i].GetHealth();
    return total;
}

static uint64_t partyExperience() {
    uint64_t total = 0;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        total += pParty->pCharacters[i].experience;
    return total;
}

static int partyItemCount() {
    int total = 0;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        total += static_cast<int>(std::ranges::distance(pParty->pCharacters[i].inventory.entries()));
    return total;
}

bool execMacroHunt(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto field = [&](const char *key) {
        auto it = step.fields.find(key);
        return it != step.fields.end() ? it->second : std::string();
    };
    const std::string group = field("group");
    if (group.empty() || field("hp_floor").empty() || field("max_kills").empty()) {
        std::string missing;
        for (const char *key : {"group", "hp_floor", "max_kills"})
            if (field(key).empty())
                missing += fmt::format("{}'{}'", missing.empty() ? "" : ", ", key);
        *gapReason = fmt::format("macro-hunt is missing {}. It takes 'group' (a monster name or id, as hunting_grounds lists it), 'hp_floor' (percent), "
                                 "'max_kills', and 'radius' when the group is farther than 4000 units.", missing);
        return false;
    }
    const int hpFloor = scenarioInt(field("hp_floor"));
    const int maxKills = scenarioInt(field("max_kills"));
    const float huntRadius = field("radius").empty() ? 4000.0f : std::stof(field("radius"));
    ScenarioStep on{"turn-based", {{"do", "turn-based"}, {"mode", "on"}}};

    MacroHuntOutcome out;
    out.ran = true;
    const Vec3f safePoint = pParty->pos;
    const int hpBefore = partyHealth();
    const uint64_t xpBefore = partyExperience();
    const int goldBefore = pParty->GetGold();
    const int itemsBefore = partyItemCount();
    const int deathsAtStart = partyDeathCount();
    const float interactionDepth = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
    auto inReach = [](const Actor &a) { return distance3D(a.pos, pParty->pos) - a.radius <= kReflexMeleeReach; };
    // A fight leaves turn-based on and nothing ends it, so every walk first tries the Enter toggle off.
    bool ridPad = false;  // a guarded walk's go-to rode a pad, which carries the party to another pack
    bool rideWater = false;  // the walk's next leg runs through water, so the walk stopped before it
    auto walkTo = [&](Vec3f where, bool guarded = false) {
        const Vec3f before = pParty->pos;
        rideWater = false;
        ScenarioStep off{"turn-based", {{"do", "turn-based"}, {"mode", "off"}}};
        out.turnBasedRefusal.clear();
        if (pParty->bTurnBasedModeOn)
            execTurnBased(game, off, &out.turnBasedRefusal);
        if (pParty->bTurnBasedModeOn)
            out.walkedTurnBased = true;
        // The walk goes in legs. A leg that cost the party hp ends it, so a walk past a pack never runs on to the target, and the
        // go-to's own fights stay off so the party never brawls its way along.
        const bool autoFightBefore = g_disableAutoFight;
        g_disableAutoFight = true;
        for (int leg = 0; leg < 100; leg++) {
            const Vec3f legStart = pParty->pos;
            const float remaining = distance3D(where, legStart);
            const Vec3f legEnd = remaining > kHuntWalkLeg ? legStart + (where - legStart) * (kHuntWalkLeg / remaining) : where;
            const int hpBeforeLeg = partyHealth();
            if (guarded && routeRidesAPad(legStart, legEnd)) {  // the route's detour steps on a pad before the leg is walked
                ridPad = true;
                break;
            }
            if (routeCrossesWater(legStart, legEnd)) {
                rideWater = true;
                break;
            }
            ScenarioStep walk{"go-to", {{"do", "go-to"}, {"x", fmt::format("{:.0f}", legEnd.x)}, {"y", fmt::format("{:.0f}", legEnd.y)}}};
            if (guarded)
                walk.fields["stop_on_pad"] = "1";
            execGoToContinuing(game, walk, ctx, gapReason);
            gapReason->clear();
            if (guarded && g_lastGoTo.padsRidden > 0)
                ridPad = true;
            if (ridPad || partyHealth() < hpBeforeLeg || lowestMemberPercent().first < hpFloor || (pParty->pos - legStart).length() < 1.0f)
                break;
            if (remaining <= kHuntWalkLeg)
                break;
        }
        g_disableAutoFight = autoFightBefore;
        out.walkUnits += (pParty->pos - before).length();
    };

    std::map<int, int> tries;  // actor index -> engagements that ended with it still alive
    std::set<int> counted;     // actor indices already counted as kills, the members dead before the hunt among them
    for (Actor &actor : pActors)
        if (actor.aiState == Dead && isHuntMember(actor, group))
            counted.insert(actorIndexOf(&actor));
    std::string stop;
    bool retreated = false;
    bool padSkipped = false;
    std::string waterRefused;  // the first member set aside because its only route is through water
    for (int engagement = 0; stop.empty(); engagement++) {
        if (partyDeathCount() != deathsAtStart) {
            stop = "party died";
            break;
        }
        if (out.kills >= maxKills) {
            stop = "max kills";
            break;
        }
        auto [lowestPct, lowestName] = lowestMemberPercent();
        if (lowestPct < hpFloor) {
            stop = fmt::format("hp floor {}% ({} at {}%)", hpFloor, lowestName, lowestPct);
            execMacroRetreat(game, ScenarioStep{"macro-retreat", {{"do", "macro-retreat"}, {"x", fmt::format("{:.0f}", safePoint.x)},
                                                                  {"y", fmt::format("{:.0f}", safePoint.y)}, {"waypoint", "hunt-start"}}},
                             gapReason);
            gapReason->clear();
            retreated = true;
            break;
        }
        if (engagement >= kHuntMaxEngagements) {
            stop = "engagement limit";
            break;
        }

        // The member in reach nearest first, else the nearest member on the map. A member another actor is fighting is skipped.
        Actor *target = nullptr;
        bool contestedSkipped = false;
        buildMapComponents();
        const int partyComponent = componentAt(pParty->pos);
        // The nearest member left out for standing past the hunt radius, and for standing on ground no walk reaches, -1 for none.
        float pastRadius = -1.0f, cutOff = -1.0f;
        auto nearer = [](float known, float found) { return known < 0 ? found : std::min(known, found); };
        for (Actor &actor : pActors) {
            if (actor.IsNotAlive() || !isHuntMember(actor, group) || tries[actorIndexOf(&actor)] >= kHuntMaxTriesPerMember)
                continue;
            if (distance3D(actor.pos, safePoint) > huntRadius) {
                pastRadius = nearer(pastRadius, distance3D(actor.pos, pParty->pos));
                continue;
            }
            // A member on another walkable component is reached only over a teleporter pad, which lands the party among its pack.
            const int memberComponent = componentAt(actor.pos);
            if (partyComponent >= 0 && memberComponent >= 0 && memberComponent != partyComponent) {
                cutOff = nearer(cutOff, distance3D(actor.pos, pParty->pos));
                continue;
            }
            if (contestingRival(actor)) {
                contestedSkipped = true;
                continue;
            }
            auto rank = [&](const Actor &a) { return std::pair{inReach(a), -distance3D(a.pos, pParty->pos)}; };
            if (!target || rank(actor) > rank(*target))
                target = &actor;
        }
        if (target && routeRidesAPad(pParty->pos, target->pos)) {
            // The route's pad lands the party in another pack's ground, so the member is set aside without a step.
            MM_INFO("[ScenarioReplay] MACRO hunt: the route to actor {} rides a pad, set aside", actorIndexOf(target));
            tries[actorIndexOf(target)] = kHuntMaxTriesPerMember;
            padSkipped = true;
            continue;
        }
        if (target && routeCrossesWater(pParty->pos, target->pos)) {
            MM_INFO("[ScenarioReplay] MACRO hunt: the route to actor {} is through water, set aside", actorIndexOf(target));
            if (waterRefused.empty())
                waterRefused = hostileRef(*target, actorIndexOf(target));
            tries[actorIndexOf(target)] = kHuntMaxTriesPerMember;
            continue;
        }
        if (!target) {
            if (!waterRefused.empty())
                stop = fmt::format("no target left on dry ground: {} is reachable only through water", waterRefused);
            else
                stop = padSkipped ? "no target left without a pad ride" : contestedSkipped ? "no uncontested target left" : "no target left";
            if (cutOff >= 0)
                stop += fmt::format(": the nearest one, {:.0f} units away, stands on ground no walk from here reaches", cutOff);
            else if (pastRadius >= 0)
                stop += fmt::format(": the nearest one is {:.0f} units away, past the hunt radius of {:.0f}", pastRadius, huntRadius);
            break;
        }
        const int targetIndex = actorIndexOf(target);
        MM_INFO("[ScenarioReplay] MACRO hunt: engaging {} (actor {}, {:.0f} away, in reach {})", actorTypeName(*target), targetIndex,
                distance3D(target->pos, pParty->pos), inReach(*target));
        const float targetGap = distance3D(target->pos, pParty->pos);
        if (targetGap > kHuntEngageDistance) {
            walkTo(target->pos + (pParty->pos - target->pos) * (kHuntWalkStopDistance / targetGap), true);
            if (ridPad) {
                stop = fmt::format("a pad carried the party away from {}", hostileRef(*target, targetIndex));
                execMacroRetreat(game, ScenarioStep{"macro-retreat", {{"do", "macro-retreat"}, {"x", fmt::format("{:.0f}", safePoint.x)},
                                                                      {"y", fmt::format("{:.0f}", safePoint.y)}, {"waypoint", "hunt-start"}}},
                                 gapReason);
                gapReason->clear();
                retreated = true;
                break;
            }
            if (rideWater) {
                MM_INFO("[ScenarioReplay] MACRO hunt: the walk to actor {} would wade, set aside", targetIndex);
                if (waterRefused.empty())
                    waterRefused = hostileRef(*target, targetIndex);
                tries[targetIndex] = kHuntMaxTriesPerMember;
                continue;
            }
            if (distance3D(target->pos, pParty->pos) > kHuntEngageDistance) {
                tries[targetIndex]++;
                continue;
            }
        }
        if (!execTurnBased(game, on, gapReason))
            return false;

        const uint64_t xpBeforeEngagement = partyExperience();
        MacroFightResult fight = macroFight(game, actorTypeName(*target), targetIndex, std::max(1, maxKills - out.kills), [&]() -> std::string {
            auto [pct, who] = lowestMemberPercent();
            return pct < hpFloor ? fmt::format("hp floor {}% ({} at {}%)", hpFloor, who, pct) : "";
        });
        out.swings.push_back(fight.swings);
        MM_INFO("[ScenarioReplay] MACRO hunt: engagement {} on {} ({} swings): {}", engagement, targetIndex, fight.swings, fight.outcome);
        reportFight("hunt", actorTypeName(*target), fight);
        if (target->aiState != Dead)
            tries[targetIndex]++;

        // A death the party made pays the party XP, so a death in an engagement that paid nothing was not the party's kill.
        // A member an actor hit last was killed by that actor, never by the party (only actor-on-actor hits set the field).
        const bool partyGotXp = partyExperience() > xpBeforeEngagement;
        std::vector<int> bodies;
        for (Actor &actor : pActors) {
            int index = actorIndexOf(&actor);
            if (actor.aiState == Dead && isHuntMember(actor, group) && !counted.contains(index)) {
                counted.insert(index);
                const bool killedByActor = actor.lastCharacterIdToHit.type() == OBJECT_Actor;
                const std::string killer = killedByActor ? fmt::format("{} (actor {})", actorTypeName(pActors[actor.lastCharacterIdToHit.id()]),
                                                                       actor.lastCharacterIdToHit.id())
                                                         : "none";
                MM_INFO("[ScenarioReplay] MACRO hunt: {} (actor {}) died: table exp {}, last hit by an actor {}, killer {}, party xp rose {}",
                        actorTypeName(actor), index, actor.monsterInfo.exp, killedByActor, killer, partyGotXp);
                if (partyGotXp && !killedByActor) {
                    out.kills++;
                    bodies.push_back(index);
                } else {
                    out.othersKilled++;
                }
            }
        }
        for (int index : bodies) {
            Vec3f bodyPos = pActors[index].pos;
            if (distance3D(bodyPos, pParty->pos) > interactionDepth)
                walkTo(bodyPos);
            execMacroLoot(game, ScenarioStep{"macro-loot", {{"do", "macro-loot"}}}, ctx);
        }
    }

    // The party walks back to the hunt's start unless the hp floor already retreated it or the party died.
    if (!retreated && partyDeathCount() == deathsAtStart && distance3D(pParty->pos, safePoint) > interactionDepth)
        walkTo(safePoint);
    out.stop = stop;
    out.hpAfter = partyHealth();
    out.xpGained = partyExperience() - xpBefore;
    out.goldGained = pParty->GetGold() - goldBefore;
    out.itemsLooted = partyItemCount() - itemsBefore;
    g_lastMacroHunt = out;
    const std::string refusal = out.turnBasedRefusal.empty() ? "" : fmt::format(", turn-based off refused: {}", out.turnBasedRefusal);
    reportMacro("hunt", fmt::format("hunt {}: walked {:.0f} units, walked turn-based {}, kills {}, others killed {}, xp +{}, gold {:+}, "
                                    "items looted {}, hp {} -> {}, stop: {}{}",
                                    group, out.walkUnits, out.walkedTurnBased ? "yes" : "no", out.kills, out.othersKilled, out.xpGained,
                                    out.goldGained, out.itemsLooted, hpBefore, out.hpAfter, stop, refusal));
    return true;
}

// Walks the party to the Dagger Wound inn's door and clicks it, as the plan's `go-to` then `click-world` do.
bool enterDaggerWoundInn(EngineController &game, ReplayContext &ctx, std::string *gapReason) {
    ScenarioStep walk{"go-to", {{"do", "go-to"}, {"target", "The Adventurer's Inn"}}};
    ScenarioStep enter{"click-world", {{"do", "click-world"}, {"mark", "The Adventurer's Inn"}}};
    return execGoToContinuing(game, walk, ctx, gapReason) && execClickWorld(game, enter, gapReason) && daggerWoundInnOpen();
}

// `recruit(roster)`: walks to the NPC whose topic slot holds the roster row's 601-649 join topic, picks that topic
// through `dialog-choice`, and reports the party size before and after.
bool execMacroRecruit(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto it = step.fields.find("roster");
    std::string rosterField = it != step.fields.end() ? it->second : "";
    int rosterId = !rosterField.empty() && std::ranges::all_of(rosterField, [](char c) { return c >= '0' && c <= '9'; })
                       ? scenarioInt(rosterField)
                       : 0;
    if (rosterId == 0 && !rosterField.empty()) {  // the entrant sees names, not row numbers
        for (size_t row = 1; row < rosterMm8.size(); row++) {
            if (rosterMm8[row].name == rosterField) {
                rosterId = static_cast<int>(row);
                break;
            }
        }
    }
    if (rosterId <= 0 || rosterId >= static_cast<int>(rosterMm8.size())) {
        *gapReason = fmt::format("macro-recruit roster '{}' isn't a roster row (1-{}).", rosterField, rosterMm8.size() - 1);
        return false;
    }
    if (pParty->isRosterInParty(rosterId))
        return reportMacro("recruit", fmt::format("refused: roster {} is already in the party", rosterId));
    if (pParty->mm8Roster.isInInn(rosterId)) {
        bool walked = !daggerWoundInnOpen();
        if (walked) {
            if (!daggerWoundInnOnThisMap())
                return reportMacro("recruit", fmt::format("refused: roster {} is on the inn bench and the Dagger Wound inn is not on this map", rosterId));
            std::string gap;
            if (!enterDaggerWoundInn(game, ctx, &gap))
                return reportMacro("recruit", "refused: could not walk into the Dagger Wound inn (" + gap + ")");
        }
        int partyBefore = pParty->activeCharacterCount();
        bool activated = pParty->activateFromInn(rosterId);
        if (walked) {
            for (int i = 0; i < 5 && current_screen_type != SCREEN_GAME; i++) {
                game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
                game.tick(2);
            }
        }
        if (!activated)
            return reportMacro("recruit", fmt::format("refused: roster {} could not leave the bench, party {}", rosterId, partyBefore));
        return reportMacro("recruit", fmt::format("joined roster {}: party {}→{}, cost=0", rosterId, partyBefore,
                                                  pParty->activeCharacterCount()));
    }

    auto holders = joinTopicHolders(rosterId);
    if (holders.empty())
        return reportMacro("recruit", fmt::format("refused: no join topic for roster {}", rosterId));

    int partyBefore = pParty->activeCharacterCount();
    std::string gap;
    DialogueId line = DIALOGUE_MAIN;
    bool spoke = false;
    for (const auto &[npcId, npcLine] : holders) {
        ScenarioStep talk{"speak-npc", {{"do", "speak-npc"}, {"npc", std::to_string(npcId)}}};
        if (execSpeakNpc(game, talk, &gap)) {  // a refused speak opens nothing, so the next holder can be tried
            line = npcLine;
            spoke = true;
            break;
        }
    }
    if (!spoke)
        return reportMacro("recruit", "refused: NPC not reachable (" + gap + ")");
    std::vector<DialogueId> options = listActiveNpcDialogueOptions();
    auto optionIt = std::ranges::find(options, line);
    if (optionIt == options.end())
        return reportMacro("recruit", fmt::format("refused: no join topic offered to roster {} right now", rosterId));
    ScenarioStep pick{"dialog-choice", {{"do", "dialog-choice"}, {"index", std::to_string(optionIt - options.begin())}}};
    if (!execDialogChoice(game, pick, &gap))
        return reportMacro("recruit", "refused: " + gap);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }

    int partyAfter = pParty->activeCharacterCount();
    if (pParty->isRosterInParty(rosterId))
        return reportMacro("recruit", fmt::format("joined roster {}: party {}→{}, cost=0", rosterId, partyBefore, partyAfter));
    if (pParty->mm8Roster.isInInn(rosterId))
        return reportMacro("recruit", fmt::format("refused: party full → bench, party {}→{}, cost=0", partyBefore, partyAfter));
    return reportMacro("recruit", fmt::format("refused: join topic for roster {} recruited nobody, party {}→{}", rosterId,
                                              partyBefore, partyAfter));
}

// `macro-dismiss` (the brain's dismiss): the named hired member leaves the party for the Dagger Wound inn's bench. The
// inn's Dismiss button asks to be clicked twice, so both presses happen inside this one step, as a player double-clicks it.
bool execMacroDismiss(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto memberField = step.fields.find("member");
    if (memberField == step.fields.end()) {
        *gapReason = "macro-dismiss step is missing a 'member' field.";
        return false;
    }
    Character *member = memberNamed(memberField->second);
    if (!member || member == &pParty->pCharacters[0] || member->rosterId == 0)
        return reportMacro("dismiss", fmt::format("refused: '{}' is not a hired member of the party", memberField->second));
    const int rosterId = member->rosterId;

    const bool walked = !daggerWoundInnOpen();
    if (walked) {
        if (!daggerWoundInnOnThisMap())
            return reportMacro("dismiss", "refused: the Dagger Wound inn is not on this map");
        std::string gap;
        if (!enterDaggerWoundInn(game, ctx, &gap))
            return reportMacro("dismiss", "refused: could not walk into the Dagger Wound inn (" + gap + ")");
    }
    const int partyBefore = pParty->activeCharacterCount();
    for (int press = 0; press < 2; press++) {
        engine->_messageQueue->addMessageCurrentFrame(UIMSG_InnClickDismiss, rosterId, 0);
        game.tick(2);
    }
    if (walked) {
        for (int i = 0; i < 5 && current_screen_type != SCREEN_GAME; i++) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(2);
        }
    }
    if (pParty->isRosterInParty(rosterId))
        return reportMacro("dismiss", fmt::format("refused: roster {} is still in the party, {}", rosterId, engine->_statusBar->lastEvent()));
    return reportMacro("dismiss", fmt::format("dismissed roster {}: party {}→{}", rosterId, partyBefore, pParty->activeCharacterCount()));
}

// `macro-train` (the brain's train). The party walks to the member's training hall and waits for it to open
// (`trainingHallOnThisMap`, the hall the dump names), then the member is selected and trained one level with `train-level`,
// and the party leaves the hall. Every refusal, the engine's own line included, is the macro's outcome.
bool execMacroTrain(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    // `member: all` trains every member, as many levels as each can take, in ONE visit to the hall. A player trains the
    // party one after another without leaving; the week of training passes per level step of the visit (Training.cpp), not per
    // member. Member-by-member calls each walk in and out, and each paid the week: 4 members x 2 levels cost 64 days, not 14.
    const bool everyone = ascii::noCaseEquals(stepField(step, "member"), "all");
    int member = 0;
    if (!everyone && !parseMemberField(step, &member, gapReason))
        return false;
    HouseId hall = trainingHallOnThisMap();
    if (hall == HOUSE_INVALID)
        return reportMacro("train", fmt::format("refused: there is no training hall on {} - go to a map that has one", currentMapDisplayName()));
    const std::string hallName = houseTable[hall].name;
    bool entered = false;
    std::string gap;
    if (!dynamic_cast<GUIWindow_Training *>(window_SpeakInHouse.get())) {
        ScenarioStep walk{"go-to", {{"do", "go-to"}, {"target", hallName}}};
        if (!execGoToContinuing(game, walk, ctx, &gap))
            return reportMacro("train", fmt::format("refused: could not walk to {} ({})", hallName, gap));
        ScenarioStep wait{"advance-time", {{"do", "advance-time"}, {"until_open", hallName}}};
        if (!execAdvanceTime(game, wait, &gap))
            return reportMacro("train", "refused: " + gap);
        ScenarioStep enter{"click-world", {{"do", "click-world"}, {"mark", hallName}}};
        if (!execClickWorld(game, enter, &gap))
            return reportMacro("train", fmt::format("refused: could not walk into {} ({})", hallName, gap));
        entered = true;
    }
    if (everyone) {
        std::string done, lastRefusal;
        const int64_t hoursBefore = pParty->GetPlayingTime().toHours();
        for (bool progress = true; progress;) {
            progress = false;
            for (int m = 1; m <= pParty->activeCharacterCount(); m++) {
                const int before = pParty->pCharacters[m - 1].uLevel;
                ScenarioStep pick{"select-character", {{"do", "select-character"}, {"character", std::to_string(m)}}};
                ScenarioStep level{"train-level", {{"do", "train-level"}, {"member", std::to_string(m)}}};
                std::string why;
                if (execSelectCharacter(pick, &why) && execTrainLevel(game, level, &why) && pParty->pCharacters[m - 1].uLevel > before) {
                    done += fmt::format("{}{} L{}->L{}", done.empty() ? "" : ", ", pParty->pCharacters[m - 1].name, before,
                                        pParty->pCharacters[m - 1].uLevel);
                    progress = true;
                } else if (!why.empty()) {
                    lastRefusal = why;
                }
            }
        }
        if (entered) {
            for (int i = 0; i < 5 && current_screen_type != SCREEN_GAME; i++) {
                game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
                game.tick(2);
            }
        }
        if (done.empty())
            return reportMacro("train", "refused: nobody could train (" + lastRefusal + ")");
        return reportMacro("train", fmt::format("trained in one visit to {}: {}; {} game hours passed; last refusal: {}", hallName, done,
                                                pParty->GetPlayingTime().toHours() - hoursBefore, lastRefusal));
    }
    int levelBefore = pParty->pCharacters[member - 1].uLevel;
    const int64_t hoursBeforeOne = pParty->GetPlayingTime().toHours();
    ScenarioStep select{"select-character", {{"do", "select-character"}, {"character", std::to_string(member)}}};
    ScenarioStep train{"train-level", {{"do", "train-level"}, {"member", std::to_string(member)}}};
    bool trained = execSelectCharacter(select, &gap) && execTrainLevel(game, train, &gap);
    if (entered) {
        for (int i = 0; i < 5 && current_screen_type != SCREEN_GAME; i++) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(2);
        }
    }
    if (!trained)
        return reportMacro("train", "refused: " + gap);
    // The player's own party is told what the visit cost: the hall charges its week once per level step of a visit.
    const std::string cost = !playersParty() ? std::string()
                                             : fmt::format("; {} game hours passed. A visit pays the week of training once per level step, `member: all` trains "
                                                           "everyone in one visit", pParty->GetPlayingTime().toHours() - hoursBeforeOne);
    return reportMacro("train", fmt::format("trained member {}: L{}->L{}{}", member, levelBefore, pParty->pCharacters[member - 1].uLevel, cost));
}

/**
 * A mastery teacher lives in a house with no Learn Skills row, and the rank is one of the teacher's own topics. The topic that
 * names the skill is opened and its one option is clicked, as `dialog-choice` does twice.
 * @param game                      The engine controller.
 * @param learner                   The party member who buys the rank, already picked on the portrait.
 * @param skillName                 The skill as the game names it, "Fire Magic".
 * @param leaveAfter                Whether the macro walked into the house itself and leaves it again.
 * @param[out] gapReason            Why no rank was bought, in the teacher's own words when the teacher refused.
 * @return                          True after the rank was bought.
 */
static bool learnRankFromTeacher(EngineController &game, Character &learner, const std::string &skillName, bool leaveAfter, std::string *gapReason) {
    const std::string house = houseTable[window_SpeakInHouse->houseId()].name;
    auto leave = [&] {
        for (int i = 0; leaveAfter && i < 5 && current_screen_type != SCREEN_GAME; i++) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(2);
        }
    };
    auto refuse = [&](std::string why) {
        leave();
        *gapReason = "macro-learn: " + why;
        reportMacro("learn", "refused: " + why);
        return false;
    };
    Skill skill = SKILL_INVALID;
    for (Skill candidate : allSkills())
        if (ascii::noCaseEquals(localization->skillName(candidate), skillName))
            skill = candidate;
    if (skill == SKILL_INVALID)
        return refuse(fmt::format("'{}' is not a skill name, write it as the game does: Sword, Fire Magic, Body Magic", skillName));

    std::string topics;
    for (int npc = 0; npc < std::ssize(houseNpcs); npc++) {
        if (houseNpcs[npc].type != HOUSE_NPC)
            continue;
        game.runGameRoutine([&] {
            if (houseNpcs[npc].button) {
                updateHouseNPCTopics(npc);  // from the house's lobby, what a click on the NPC's portrait does
                return;
            }
            // The portraits are gone once somebody's topics are open, and an offer left open is a topic list again.
            currentHouseNpc = npc;
            window_SpeakInHouse->setCurrentDialogue(DIALOGUE_MAIN);
            window_SpeakInHouse->reinitDialogueWindow();
            window_SpeakInHouse->initializeNPCDialogue(npc);
        });
        game.tick(1);
        for (DialogueId topic : listActiveNpcDialogueOptions()) {
            if (topic < DIALOGUE_SCRIPTED_LINE_1 || topic > DIALOGUE_SCRIPTED_LINE_6)
                continue;
            const std::string label = npcDialogueOptionString(topic, houseNpcs[npc].npc);
            topics += fmt::format("{}'{}'", topics.empty() ? "" : ", ", label);
            if (ascii::toLower(label).find(ascii::toLower(skillName)) == std::string::npos)
                continue;
            g_lastChosenTopic = topic;
            selectHouseNPCDialogueOption(topic);
            game.tick(5);
            if (listActiveNpcDialogueOptions() != std::vector<DialogueId>{DIALOGUE_MASTERY_TEACHER_LEARN})
                return refuse(fmt::format("the topic '{}' in {} offers no lesson", label, house));
            const std::string offer = npcDialogueOptionString(DIALOGUE_MASTERY_TEACHER_LEARN, houseNpcs[npc].npc);
            const CombinedSkillValue before = learner.getSkillValue(skill);
            const int goldBefore = pParty->GetGold();
            selectHouseNPCDialogueOption(DIALOGUE_MASTERY_TEACHER_LEARN);
            game.tick(5);
            const CombinedSkillValue after = learner.getSkillValue(skill);
            if (after.mastery() == before.mastery())
                return refuse(fmt::format("{} bought no rank in {} at '{}', the teacher says: {}", learner.name, skillName, label, offer));
            leave();
            return reportMacro("learn", fmt::format("{} is now {} in {}: gold {} -> {}", learner.name, localization->masteryNameLong(after.mastery()),
                                                    skillName, goldBefore, pParty->GetGold()));
        }
    }
    return refuse(fmt::format("nobody in {} teaches a rank in {} (their topics: {})", house, skillName, topics.empty() ? "none" : topics));
}

// `macro-learn` (the brain's learn). Fields `member` (party slot), `skill` (its name) and `teacher` (the house to walk
// into when no house window is open). The member is selected, the house's Learn Skills row is opened, and the skill's own option
// is clicked, so `learnSelectedSkill` charges the gold and grants the skill inside this one step.
bool execMacroLearn(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    int member = 0;
    if (!parseMemberField(step, &member, gapReason))
        return false;
    auto skillField = step.fields.find("skill");
    const std::string skillName = skillField != step.fields.end() ? skillField->second : "";
    auto teacher = step.fields.find("teacher");
    std::string gap;
    const bool walkedIn = !window_SpeakInHouse && teacher != step.fields.end();
    if (walkedIn) {
        ScenarioStep walk{"click-world", {{"do", "click-world"}, {"mark", teacher->second}}};
        if (!execClickWorld(game, walk, &gap))
            return reportMacro("learn", fmt::format("refused: could not walk into {} ({})", teacher->second, gap));
        game.tick(6);
    }
    if (!window_SpeakInHouse)
        return reportMacro("learn", "refused: no house window to learn in.");

    ScenarioStep select{"select-character", {{"do", "select-character"}, {"character", std::to_string(member)}}};
    if (!execSelectCharacter(select, &gap))
        return reportMacro("learn", "refused: " + gap);
    const bool teacherHouse = window_SpeakInHouse->currentDialogue() != DIALOGUE_LEARN_SKILLS && window_SpeakInHouse->listDialogueOptions().empty() &&
                              std::ranges::any_of(houseNpcs, [](const HouseNpcDesc &npc) { return npc.type == HOUSE_NPC; });
    if (teacherHouse)
        return learnRankFromTeacher(game, pParty->pCharacters[member - 1], skillName, walkedIn, gapReason);
    if (window_SpeakInHouse->currentDialogue() != DIALOGUE_LEARN_SKILLS) {
        selectProprietorDialogueOption(DIALOGUE_LEARN_SKILLS);
        game.tick(6);
    }

    DialogueId learnOption = DIALOGUE_NULL;
    std::string listing;
    for (DialogueId option : window_SpeakInHouse->listDialogueOptions()) {
        if (!IsSkillLearningDialogue(option))
            continue;
        const std::string &name = localization->skillName(GetLearningDialogueSkill(option));
        listing += fmt::format("{}{}", listing.empty() ? "" : ", ", name);
        if (ascii::noCaseEquals(name, skillName))
            learnOption = option;
    }
    if (learnOption == DIALOGUE_NULL)
        return reportMacro("learn", fmt::format("refused: '{}' is not on the Learn Skills row (it teaches: {})", skillName, listing));

    Character &character = pParty->pCharacters[member - 1];
    const Skill skill = GetLearningDialogueSkill(learnOption);
    const bool hadSkill = static_cast<bool>(character.pActiveSkills[skill]);
    const int goldBefore = pParty->GetGold();
    // the price is read while the house is still open - the refusal below used to read it after the walk back out and
    // the engine fell over a house that was no longer there.
    const int price = PriceCalculator::skillLearningCostForPlayer(&character, houseTable[window_SpeakInHouse->houseId()]);
    selectProprietorDialogueOption(learnOption);
    if (walkedIn) {
        for (int i = 0; i < 5 && current_screen_type != SCREEN_GAME; i++) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(2);
        }
    }
    if (hadSkill)
        return reportMacro("learn", fmt::format("refused: {} already has {} - a shop teaches a skill once; ranks are bought with skill points, masteries from a teacher.",
                                                character.name, skillName));
    if (!character.pActiveSkills[skill])
        return reportMacro("learn", fmt::format("refused: {} did not learn {}: it costs {} gold, the party has {}.", character.name, skillName, price,
                                                pParty->GetGold()));
    return reportMacro("learn", fmt::format("{} learns {}: gold {} -> {}", character.name, skillName, goldBefore, pParty->GetGold()));
}

// (economy epic rung 3 - bank deposit/withdraw round-trip across a save):
// calls the exact same `Party::TakeGold`/`AddBankGold` pair `GUIWindow_Bank::putGoldDialogue`
// itself calls on a confirmed deposit (Bank.cpp) - real production API, just skipping the GUI
// navigation and the numeric keyboard-text-input layer
// (`Io::KeyboardInputHandler::StartTextInput`/`ProcessTextInput`) the replay harness has no
// primitive for yet (a real, separate gap from "is a Bank house reachable" - see this rung's own
// KB solution doc). No clamp-to-available-gold fallback here (unlike Bank.cpp's own UI path,
// which silently clamps `sum` down instead of failing) - a scenario author picks an affordable
// `sum` up front, and GAPping loudly on a bad one is more useful than silently succeeding with a
// different number than what was asked for.
// a recruited party banks at the bank's counter, as a player does. A solo party's scripted cards move the gold from anywhere.
static std::string notInABank(std::string_view verb) {
    if (!isRecruitedParty() || (window_SpeakInHouse && window_SpeakInHouse->buildingType() == HOUSE_TYPE_BANK))
        return {};
    return fmt::format("{}: the party is not in a bank. Walk into one first (go-to and click-world with the bank's name), the bank keeps the gold "
                       "at its counter.", verb);
}

bool execDepositBankGold(const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("sum");
    if (it == step.fields.end()) {
        *gapReason = "deposit-bank-gold step has no 'sum' field.";
        return false;
    }
    if (*gapReason = notInABank("deposit-bank-gold"); !gapReason->empty())
        return false;
    int sum = scenarioInt(it->second);
    if (sum <= 0 || sum > pParty->GetGold()) {
        *gapReason = fmt::format("deposit-bank-gold sum {} isn't affordable (party has {} gold).", sum, pParty->GetGold());
        return false;
    }
    pParty->TakeGold(sum);
    pParty->AddBankGold(sum);
    return true;
}

// Mirrors `execDepositBankGold` above for `GUIWindow_Bank::getGoldDialogue`'s own
// `TakeBankGold`/`AddGold` pair.
bool execWithdrawBankGold(const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("sum");
    if (it == step.fields.end()) {
        *gapReason = "withdraw-bank-gold step has no 'sum' field.";
        return false;
    }
    if (*gapReason = notInABank("withdraw-bank-gold"); !gapReason->empty())
        return false;
    int sum = scenarioInt(it->second);
    if (sum <= 0 || sum > pParty->GetBankGold()) {
        *gapReason = fmt::format("withdraw-bank-gold sum {} exceeds bank balance ({}).", sum, pParty->GetBankGold());
        return false;
    }
    pParty->TakeBankGold(sum);
    pParty->AddGold(sum);
    return true;
}

// the first do-verb pair to drive a real mid-scenario save/load round-trip from inside
// a single continuous replay (every prior save/load coverage - own snapshot/resume,
// `save-load-roundtrip.yaml`'s own rung - re-runs the SAME GAME_TEST filter across a process
// boundary instead, see that scenario's header comment). `save-game` calls
// `EngineController::saveGame()` directly - the exact `createSaveData` production write path, but
// without navigating any menu (same "no in-game UI to click" shape `autoSave()` itself has).
bool execSaveGame(EngineController &game, ReplayContext &ctx, std::string *gapReason) {
    ctx.savedGame = game.saveGame();
    return true;
}

// `load-game` DOES drive the real Load Game menu UI (`EngineController::loadGame()`'s own
// `goToMainMenu`/`pressGuiButton` sequence) against the blob a prior `save-game` step produced.
bool execLoadGame(EngineController &game, ReplayContext &ctx, std::string *gapReason) {
    if (ctx.savedGame.empty()) {
        *gapReason = "load-game step: no prior save-game step produced a save in this scenario.";
        return false;
    }
    game.loadGame(ctx.savedGame);
    game.tick(2);
    if (pParty->activeCharacterCount() == 0) {
        *gapReason = "load-game step: loaded save produced no active character.";
        return false;
    }
    return true;
}

// Parses a scenario YAML flow-list value like "[200, 0, 0]" into a Vec3f. `spawn.offset` is the
// only place a setup op needs a numeric list today - a general list-of-numbers parser belongs in
// ScenarioYaml.h only once a second call site actually needs one (that header's own file-level
// comment: extend the parser only when a real scenario file needs a construct it can't read yet).
bool parseOffset(std::string_view raw, Vec3f *out) {
    std::string_view s = raw;
    size_t b = s.find_first_not_of(' ');
    size_t e = s.find_last_not_of(' ');
    if (b == std::string_view::npos)
        return false;
    s = s.substr(b, e - b + 1);
    if (s.size() < 2 || s.front() != '[' || s.back() != ']')
        return false;
    s = s.substr(1, s.size() - 2);

    std::vector<float> nums;
    std::stringstream ss{std::string(s)};
    std::string tok;
    while (std::getline(ss, tok, ','))
        nums.push_back(std::stof(tok));
    if (nums.size() != 3)
        return false;
    *out = Vec3f(nums[0], nums[1], nums[2]);
    return true;
}

// named-condition lookup for `apply_condition`'s `value` field, same by-name idiom as
// `execSetupSetClass`'s class-name check and `magicSchoolByName` below - extend only when a future
// scenario needs another condition.
bool conditionByName(std::string_view name, Condition *condition) {
    static constexpr std::pair<std::string_view, Condition> kNames[] = {
        {"weak", CONDITION_WEAK},
        {"paralyzed", CONDITION_PARALYZED},
        {"unconscious", CONDITION_UNCONSCIOUS},
        {"dead", CONDITION_DEAD},
    };
    for (const auto &[candidateName, candidateCondition] : kNames) {
        if (ascii::noCaseEquals(name, candidateName)) {
            *condition = candidateCondition;
            return true;
        }
    }
    return false;
}

// (magic rung 2): drives `EngineController::castSpell` against the tracked spawned
// hostile (`ctx.combatEnemy`, from `setup: spawn` - same target-tracking idiom `move-to-actor`
// already uses), always casting with the active (solo, MM8) character. (magic rung 3)
// relaxed the earlier hard "must have a tracked target" requirement: an untargeted spell (e.g. a
// party buff like Torch Light, no `ON_CAST_TargetedActor` flag) never opens
// `pGUIWindow_CastTargetedSpell` in the first place, so `EngineController::castSpell` simply never
// looks at its own `target` argument for those - passing `ctx.combatEnemy` verbatim (null when no
// `setup: spawn` ran) is correct for both cases without a branch here.
//
// (magic rung 3 - utility casting): for a solo party targets a FIXED character index 1 (`pCharacters[0]`,
// the only real character in solo MM8), not `pParty->activeCharacterIndex()` read fresh at call
// time. Found by this ticket's own back-to-back double-cast scenario: `Character::SetRecoveryTime`
// (called by every successful cast's `setSpellRecovery`, not only a targeted one -
// `CastSpellInfoHelpers::castSpell()`'s common post-switch tail) switches the active character
// away from the caster whenever her own `timeToRecovery` becomes positive, landing on whichever
// unrecruited MM8 placeholder slot 2-4 can act - a real engine behavior (own comment on
// the "mana"/"enemy_hp" facts already found this for the targeted-cast path; it turns out to apply
// to every cast, not just targeted ones).
//
// That alone isn't enough to make a second `cast-spell` step work, though: `GameUI_
// OnPlayerPortraitLeftClick` (UIGame.cpp), the handler `EngineController::castSpell`'s own digit-
// key reactivation press ultimately drives, REFUSES to switch to a character with `timeToRecovery
// > 0` at all (`if (player->timeToRecovery || !player->CanAct()) return;`) - a real gameplay rule,
// not a driver bug. Waiting out `timeToRecovery` for real would mean looping `game.tick()` an
// UNBOUNDED, wall-clock-dependent number of times (`Character::Recover` decrements it by each
// frame's REAL elapsed `dt`, `Engine.cpp`/`Timer.cpp` - unlike `pParty->GetPlayingTime()`'s
// in-universe clock, `advance-time` can't shortcut this one), which would break this scenario's own
// 3x-byte-identical replay requirement. So: zero the caster's `timeToRecovery` directly before
// every cast, the same "construct the vantage offline" doctrine `grant_sp`/`learn_spell`
// above already use - a scripted `cast-spell` step means "cast this now," not "wait until allowed
// to," and whether the caster COULD currently act is a UI-availability concern orthogonal to what
// this rung's own cap check (`max_summoned`) is testing.
// (magic rung 3 - utility casting fallback): optional `item` field, the numeric ItemId of
// an inventory item to resolve an `ON_CAST_TargetedEnchantment` spell's (e.g. Enchant Item) target
// against - see `EngineController::castSpell`'s own comment for why this needs a dedicated
// resolution path distinct from the actor-target one above.
// (magic rung 4 - heal/cure on a party member): optional `target-character` field, the
// 0-based index of the party member to resolve an `ON_CAST_TargetedCharacter`/
// `ON_CAST_TargetedActorOrCharacter` spell's (e.g. heal, cure) target against - same dedicated
// resolution path idiom as `item` above, see `EngineController::castSpell`'s own comment.
// unlike every other verb handler in this file, this one used to check nothing before
// delegating to `EngineController::castSpell`, which presses real spellbook GUI buttons that only
// exist if the caster has actually learned the spell (`existingButton` throws an uncaught
// `Exception` when a button isn't found) and, for an item-targeted enchant, looks up `itemTarget`
// in the caster's inventory and throws if it isn't held. A mutated scenario that casts a spell its
// own `setup:` never granted, or that reorders an enchant-item cast before the `give-item` step
// that grants the target, hit exactly that: an uncaught exception killed the whole scenario before
// its first checkpoint, misreporting a benign precondition violation as a crash-shaped
// `missing_output` FINDING. Both are checked up front now, same "check first, gap on failure"
// idiom as `execGiveItem`/`execLearnSpell`/every other handler above.
bool isRecruitedParty() {
    return gameType() == GAME_TYPE_MM8 && pParty->activeCharacterCount() > 1;
}

// (A1): every refusal `cast-spell` gives before it casts, for the member who would cast (the ACTIVE
// one in a recruited party, member 1 otherwise; `memberOverride` = 1-based member the card asks about) - shared
// with the situation card's per-member rows.
std::string castSpellRefusal(SpellId spell, int memberOverride) {
    int casterIndex = 1;
    if (isRecruitedParty()) {
        if (!memberOverride && !pParty->hasActiveCharacter())
            return "cast-spell: no active character (select-character first).";
        casterIndex = memberOverride ? memberOverride : pParty->activeCharacterIndex() + 1;
        const Character &active = pParty->pCharacters[casterIndex - 1];
        if (!active.CanAct())
            return fmt::format("cast-spell: {} can't act right now (dead/unconscious/asleep).", active.name);
        if (active.timeToRecovery > 0_ticks)
            return fmt::format("cast-spell: {} is still recovering ({} ticks left).", active.name, active.timeToRecovery.ticks());
    }
    const Character &caster = pParty->pCharacters[casterIndex - 1];
    if (!caster.knowsSpell(spell))
        return fmt::format("cast-spell spell '{}': active character {} hasn't learned this spell.", std::to_underlying(spell), caster.name);
    return {};
}

// The spellbook opener drops its click with no message in a movement phase or while the caster recovers, so the cast says why first.
static std::string spellbookRefusal(const Character &caster) {
    if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_MOVEMENT)
        return "the party's movement phase is still running";
    if (caster.timeToRecovery > 0_ticks)
        return fmt::format("{} is still recovering ({} ticks left)", caster.name, caster.timeToRecovery.ticks());
    return {};
}

// Casts from the spellbook as a player does. A button the game does not show is answered in player terms, its name stays out.
static void castFromSpellbook(EngineController &game, int casterIndex, SpellId spell, Actor *target, ItemId itemTarget, int targetCharacter) {
    const Character &caster = pParty->pCharacters[casterIndex - 1];
    if (std::string refusal = spellbookRefusal(caster); !refusal.empty())
        throw Exception("{} can't cast from the spellbook right now: {}", caster.name, refusal);
    try {
        game.castSpell(casterIndex - 1, spell, target, itemTarget, targetCharacter);
    } catch (const GuiButtonNotFound &) {
        throw Exception("{} can't cast from the spellbook right now, nothing was cast", caster.name);
    }
}

// What a `target` naming a monster takes: a living one, or a corpse for Dark Reanimate.
enum class BodyAim { Living, Corpse };

/**
 * Finds the monster a `target` field names and puts it under the pointer, turning the party to it as a player turns to click it.
 * Each look draws one frame. When nothing is in reach and the nearest one is out of view, the refusal is the unseen-target wording.
 * @param game                          The engine controller.
 * @param name                          The monster's name, as the situation's threat rows give it.
 * @param x                             With `y`, the place the wanted monster stands at, to tell it from others of its name. Empty
 *                                      for the one nearest the party.
 * @param y                             See `x`.
 * @param aim                           Which bodies the spell takes, living monsters or corpses.
 * @param[out] refusal                  Why no monster of the name can be pointed at, set when -1 is returned.
 * @return                              The actor's index in `pActors`, or -1.
 */
static int pointAtMonsterNamed(EngineController &game, const std::string &name, const std::string &x, const std::string &y, BodyAim aim,
                               std::string *refusal) {
    constexpr int kLooks = 6;
    const bool placed = !x.empty() && !y.empty();
    const Vec3f place(scenarioFloat(x), scenarioFloat(y), 0);
    const float depth = engine->config->gameplay.RangedAttackDepth.value();
    const auto takes = [aim](Actor &actor) {
        return aim == BodyAim::Corpse ? actor.aiState == Dead || actor.aiState == Dying : !actor.IsNotAlive();
    };
    std::vector<std::pair<float, int>> candidates;
    const Actor *nearest = nullptr;
    for (Actor &actor : pActors) {
        if (actor.id < 0 || actorTypeName(actor) != name || !takes(actor))
            continue;
        const float gap = distance3D(actor.pos, pParty->pos);
        if (!nearest || gap < distance3D(nearest->pos, pParty->pos))
            nearest = &actor;
        if (gap <= depth)
            candidates.emplace_back(placed ? std::hypot(actor.pos.x - place.x, actor.pos.y - place.y) : gap, actor.id);
    }
    if (!nearest) {
        *refusal = aim == BodyAim::Corpse ? "no corpse of that name is on this map" : "no live monster of that name is on this map";
        return -1;
    }
    if (candidates.empty()) {
        *refusal = actorSeen(*nearest) ? fmt::format("the nearest one is {:.0f} units away and the pointer reaches {:.0f}",
                                                     distance3D(nearest->pos, pParty->pos), depth)
                                       : kUnseenTargetRefusal;
        return -1;
    }
    std::ranges::sort(candidates);
    if (candidates.size() > kLooks)
        candidates.resize(kLooks);
    for (const auto &[order, id] : candidates) {
        lookAt(game, pActors[id]);
        if (pointerReaches(pActors[id]))
            return id;
        if (placed)
            break;  // the monster at the named place is the one asked for, another of its name is not
    }
    *refusal = placed ? fmt::format("the one at ({:.0f},{:.0f}) cannot be pointed at from where the party stands", place.x, place.y)
                      : fmt::format("none of the {} within {:.0f} units can be pointed at from where the party stands", candidates.size(), depth);
    return -1;
}

// the one sentence a cast that waits for a pick is refused with - the affordance card quotes it for the spells it cannot
// offer without an item.
static const char *const kCastWaitsForItem = "an item of the caster's own pack - name it with `item`";
static std::string castWaitsForTargetText(const std::string &spellField, const char *wants) {
    return fmt::format("cast-spell {}: the spell waits for {}; nothing was cast and no spell points were spent.", spellField, wants);
}

/**
 * What a Telekinesis `target` names, as the things the pointer can be put on.
 * @param target                        An `interactables` row's name or `event N`, `chest N`, or the name of a ground item the
 *                                      situation lists.
 * @return                              The decorations, faces or loose items it can be, nearest first. Empty when the target is
 *                                      not in the party's view or names nothing.
 */
static std::vector<Pid> telekinesisCandidates(const std::string &target) {
    constexpr size_t kMostCandidates = 6;
    std::vector<std::pair<float, Pid>> found;
    int eventId = 0;
    const ScenarioStep named{"cast-spell", {}};
    if (const int chestId = parseChestTarget(named, target); chestId >= 0) {
        float reach = 0;
        const std::optional<ChestFaceEntry> entry = static_cast<size_t>(chestId) < vChests.size() ? resolveChestFaceEntry(chestId) : std::nullopt;
        if (!entry || !chestEntranceDistance(chestId, &reach) || reach > 3000.0f)
            return {};
        eventId = entry->eventId;
    } else if (eventId = parseFaceEventTarget(named, target); eventId || (!target.empty() && std::ranges::all_of(target, [](unsigned char c) { return std::isdigit(c); }))) {
        eventId = eventId ? eventId : scenarioInt(target);
        if (!eventInPublicView(eventId))
            return {};
    } else if (std::vector<int> events = listedEventsNamed(target); !events.empty()) {
        eventId = events.front();
    }
    if (eventId) {
        for (size_t i = 0; i < pLevelDecorations.size(); i++)
            if (pLevelDecorations[i].uEventID == eventId)
                found.emplace_back(distance3D(pLevelDecorations[i].vPosition, pParty->pos), Pid::decoration(static_cast<int>(i)));
        const auto faces = [&]() -> std::span<const BLVFace> {
            if (uCurrentlyLoadedLevelType == LEVEL_INDOOR)
                return pIndoor ? std::span<const BLVFace>(pIndoor->faces) : std::span<const BLVFace>();
            return pOutdoor ? std::span<const BLVFace>(pOutdoor->faces) : std::span<const BLVFace>();
        }();
        for (size_t i = 0; i < faces.size(); i++)
            if (faces[i].eventId == eventId)
                found.emplace_back(distance3D(faces[i].boundingBox.center(), pParty->pos), Pid::face(static_cast<int>(i)));
    } else {
        for (size_t i = 0; i < pSpriteObjects.size(); i++) {
            SpriteObject &object = pSpriteObjects[i];
            if (groundItemSeen(object) && ascii::noCaseEquals(pItemTable->items[object.containing_item.itemId].name, target))
                found.emplace_back(distance3D(object.vPosition, pParty->pos), Pid::sprite(static_cast<int>(i)));
        }
    }
    std::ranges::sort(found, {}, &std::pair<float, Pid>::first);
    std::vector<Pid> out;
    for (const auto &[gap, pid] : found)
        if (out.size() < kMostCandidates)
            out.push_back(pid);
    return out;
}

// Puts the pointer on the first of the candidates it reaches and clicks, as a player does while Telekinesis waits for a pick.
// The game takes the click only for a thing that can be worked (an event, a loose item, a body), and a click it does not take
// leaves the pick open.
static void clickTelekinesisTarget(EngineController &game, const std::vector<Pid> &candidates) {
    for (Pid pid : candidates) {
        try {
            if (pid.type() == OBJECT_Decoration)
                game.pointMouseAtDecoration(pid.id());
            else if (pid.type() == OBJECT_Face)
                game.pointMouseAtFace(pid.id());
            else
                game.pointMouseAtSprite(pid.id());
        } catch (const Exception &) {
            continue;
        }
        game.pressAndReleaseButton(BUTTON_LEFT);
        game.tick(2);
        if (!pGUIWindow_CastTargetedSpell)
            return;
    }
}

bool execCastSpell(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto it = step.fields.find("spell");
    if (it == step.fields.end()) {
        *gapReason = "cast-spell step is missing a 'spell' field.";
        return false;
    }
    if (destinationWindowOpen()) {
        *gapReason = fmt::format("cast-spell {}: the Town Portal or Lloyd's Beacon window is open and waits for a row - pick one with `dialog-choice`, nothing was cast.",
                                 it->second);
        return false;
    }
    SpellId spell = static_cast<SpellId>(scenarioInt(it->second));
    // the spell is also taken by the name the macro verbs take, the enum's or the book's. MM8's spells.txt numbers the
    // Dark Elf abilities 100 to 103, where the engine keeps its arrow and blaster shots.
    if (gameType() == GAME_TYPE_MM8 && std::to_underlying(spell) >= 100 && std::to_underlying(spell) <= 103)
        spell = static_cast<SpellId>(std::to_underlying(spell) - 100 + std::to_underlying(SPELL_DARK_ELF_GLAMOUR));
    if (!isSpellbookSpell(spell))
        if (auto named = spellNamed(it->second))
            spell = *named;
    if (!isSpellbookSpell(spell)) {
        *gapReason = fmt::format("cast-spell spell '{}' doesn't resolve to a known regular spell. Give its number, its enum name "
                                 "(SPELL_FIRE_FIRE_BOLT) or the name its book shows.", it->second);
        return false;
    }
    // (H1'): with a recruited MM8 party (2+ members) the caster is the ACTIVE member - whoever
    // `select-character` (or the engine's own rotation) left selected - so a cleric can heal. A member
    // who can't act or is still recovering is refused with the same reasons a real portrait click gives,
    // not skipped. A solo party (and MM7) keeps the fixed member 1 with recovery zeroed, byte-identical
    // to every existing card (see the note above).
    bool recruitedParty = isRecruitedParty();
    auto textField = [&](const char *key) {
        auto fieldIt = step.fields.find(key);
        return fieldIt != step.fields.end() ? fieldIt->second : std::string();
    };
    // The game takes no cast in a turn-based movement phase. The party stands through the phase and casts on its turn.
    if (pParty->bTurnBasedModeOn && pTurnEngine->turn_stage == TE_MOVEMENT)
        waitForPartyTurn(game);
    // `member` is the caster, picked on the portrait the way a player picks whose book to open.
    const std::string memberArg = textField("member");
    const int memberSlot = recruitedParty && !memberArg.empty() ? partySlotOf(memberArg) : 0;
    if (recruitedParty && !memberArg.empty() && memberSlot < 1) {
        *gapReason = fmt::format("cast-spell member '{}': not a real party slot (1-{}) or roster name. `member` is the caster.", memberArg,
                                 pParty->activeCharacterCount());
        return false;
    }
    if (std::string refusal = castSpellRefusal(spell, memberSlot); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }
    const std::string targetName = textField("target");
    const bool telekinesis = spellEffect(spell) == SPELL_EARTH_TELEKINESIS;
    std::vector<Pid> telekinesisPicks;
    if (telekinesis && !targetName.empty()) {
        telekinesisPicks = telekinesisCandidates(targetName);
        if (telekinesisPicks.empty()) {
            *gapReason = fmt::format("cast-spell target '{}': {}, nothing was cast.", targetName, kUnseenTargetRefusal);
            return false;
        }
    }
    // Dark Reanimate takes a corpse, Spirit Fate and Body First Aid a living monster, as the player clicks one.
    const SpellId targetEffect = spellEffect(spell);
    const bool aimsAtCorpse = targetEffect == SPELL_DARK_REANIMATE;
    if (!targetName.empty() && !telekinesis && !spellAimsAtBody(spell)) {
        *gapReason = fmt::format("cast-spell target '{}': {} is not cast at a monster. `target-character` (a party index from 0) names the "
                                 "member a spell is cast on.", targetName, magic_enum::enum_name(targetEffect));
        return false;
    }
    if (memberSlot && !selectMemberOnPortrait(pParty->pCharacters[memberSlot - 1].name, gapReason))
        return false;
    Actor *target = spellAimsAtMonster(spell) ? ctx.combatEnemy : nullptr;
    if (!targetName.empty() && !telekinesis) {
        std::string refusal;
        const int targetId = pointAtMonsterNamed(game, targetName, textField("x"), textField("y"),
                                                 aimsAtCorpse ? BodyAim::Corpse : BodyAim::Living, &refusal);
        if (targetId < 0) {
            *gapReason = fmt::format("cast-spell target '{}': {}, nothing was cast.", targetName, refusal);
            return false;
        }
        target = &pActors[targetId];
    }
    // at the start of a turn-based round nobody is on turn for a moment, and reading the active member asserted and took
    // the engine down. The turn is let come round; with still nobody to act the cast is refused, as a key press then does nothing.
    for (int i = 0; recruitedParty && !pParty->hasActiveCharacter() && i < 64; i++)
        game.tick(1);
    if (recruitedParty && !pParty->hasActiveCharacter()) {
        *gapReason = "cast-spell: no party member can act right now (nobody is on turn), nothing was cast - pass-turn or wait, then cast again.";
        return false;
    }
    int casterIndex = recruitedParty ? pParty->activeCharacterIndex() + 1 : 1;
    Character &caster = pParty->pCharacters[casterIndex - 1];
    ItemId itemTarget = ITEM_NULL;
    if (auto itemIt = step.fields.find("item"); itemIt != step.fields.end()) {
        itemTarget = static_cast<ItemId>(scenarioInt(itemIt->second));
        // a name was read as 0, the item picker opened and stayed open with nothing cast. The name is taken as every
        // other verb takes it; a word that names no item is refused before the spell is paid for.
        if (itemTarget == ITEM_NULL && !itemIt->second.empty()) {
            itemTarget = resolveItemIdByName(itemIt->second);
            if (itemTarget == ITEM_NULL) {
                *gapReason = fmt::format("cast-spell item '{}' doesn't resolve to a known item (its name or its number), nothing was cast.", itemIt->second);
                return false;
            }
        }
    }
    if (itemTarget != ITEM_NULL && !caster.inventory.find(itemTarget)) {
        *gapReason = fmt::format("cast-spell item '{}': active character doesn't hold this item to target.", std::to_underlying(itemTarget));
        return false;
    }
    int targetCharacter = -1;
    if (auto charIt = step.fields.find("target-character"); charIt != step.fields.end())
        targetCharacter = scenarioInt(charIt->second);
    if (step.fields.contains("target-character") && (targetCharacter < 0 || targetCharacter >= pParty->activeCharacterCount())) {
        *gapReason = fmt::format("cast-spell target-character '{}': not a real party index (0-{}, 0 is the first member), nothing was cast.",
                                 step.fields.at("target-character"), pParty->activeCharacterCount() - 1);
        return false;
    }
    if (!recruitedParty)
        caster.timeToRecovery = 0_ticks;
    const int statusSeqBeforeCast = engine->_statusBar->lastEventSeq();
    const int manaBeforeCast = caster.mana;
    castFromSpellbook(game, casterIndex, spell, target, itemTarget, targetCharacter);
    if (pGUIWindow_CastTargetedSpell && !telekinesisPicks.empty()) {
        clickTelekinesisTarget(game, telekinesisPicks);
        if (pGUIWindow_CastTargetedSpell) {
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
            game.tick(2);
            *gapReason = fmt::format("cast-spell target '{}': Telekinesis can't work it from where the party stands (it must be pressable, "
                                     "within the pointer's reach and in the open view), nothing was cast and no spell points were spent.",
                                     targetName);
            return false;
        }
    }
    // Armageddon strikes 256 ticks after the cast. The step ended before that, and the level load between two steps
    // clears the countdown (as leaving the map does), so the spell took its points and hurt nobody. The strike is waited out here.
    for (int i = 0; pParty->armageddon_timer && i < 64; i++)
        game.tick(1);
    // Town Portal and Lloyd's Beacon open their window a frame or two after the cast and spend the points when a row is picked. The
    // answer names the window the cast waits at, and a cast that opened none is refused with the game's own line.
    const SpellId castEffect = spellEffect(spell);
    const bool opensDestinationWindow = castEffect == SPELL_WATER_TOWN_PORTAL || castEffect == SPELL_WATER_LLOYDS_BEACON;
    if (opensDestinationWindow) {
        for (int tick = 0; tick < kTownPortalBookWaitTicks && !destinationWindowOpen(); tick++)
            game.tick(1);
        if (destinationWindowOpen() && destinationWindowRows().empty()) {
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
            game.tick(2);
            *gapReason = fmt::format("cast-spell {}: the window has no row to pick (no town the party has visited, or no beacon set), nothing was cast "
                                     "and no spell points were spent.", it->second);
            return false;
        }
        if (destinationWindowOpen()) {
            g_lastMacroName = "cast-spell";
            g_lastMacroConsequence = fmt::format("cast-spell {}: the window is open and waits for a row - pick one with `dialog-choice` (the rows are the situation's "
                                                 "`dialogue_options`). Spell points are spent when a row is picked, not before.", it->second);
            return true;
        }
    }
    // a spell that waits for a pick - a party member (Heal, Fate, Regeneration), an item of the caster's pack (Fire Aura,
    // Enchant Item) - and was given none answered ok with nothing cast and the pick left open. The pick is cancelled as Escape
    // cancels it and the answer names what the spell waits for.
    if (pGUIWindow_CastTargetedSpell && caster.mana == manaBeforeCast) {
        const SpellCastFlags flags = pGUIWindow_CastTargetedSpell->spellInfo()->flags;
        const char *wants = (flags & ON_CAST_TargetedTelekinesis) ? "a thing in the world - name a listed interactable, a chest or a ground item with `target`"
                          : (flags & ON_CAST_TargetedEnchantment) ? kCastWaitsForItem
                          : (flags & (ON_CAST_TargetedCharacter | ON_CAST_TargetedActorOrCharacter)) ? "a party member - name it with `target-character` (a party index from 0)"
                          : (flags & ON_CAST_TargetedHireling) ? "a hireling" : "a target - name a hostile with `target`";
        engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 0, 0);
        game.tick(2);
        *gapReason = castWaitsForTargetText(it->second, wants);
        return false;
    }
    // a cast the game refused ("Spell failed" - a fifth Armageddon in one day, for one) answered ok. The game's own
    // line is the answer: nothing was spent, nothing was cast.
    // the same for every line the game refuses a cast with (Invisibility with hostile creatures nearby answered ok).
    static constexpr LstrId kRefusals[] = {LSTR_SPELL_FAILED, LSTR_THERE_ARE_HOSTILE_CREATURES_NEARBY, LSTR_CAN_NOT_CAST_FLY_INDOORS,
                                           LSTR_CANT_CAST_ARMAGEDDON_INDOORS, LSTR_CANT_CAST_INFERNO_OUTDOORS, LSTR_CANT_CAST_JUMP_WHILE_AIRBORNE,
                                           LSTR_CANT_CAST_METEOR_SHOWER_INDOORS, LSTR_CANT_CAST_PRISMATIC_LIGHT_OUTDOORS,
                                           LSTR_CANT_CAST_STARBURST_INDOORS, LSTR_NOT_ENOUGH_SPELL_POINTS, LSTR_NO_VALID_TARGET_EXISTS,
                                           LSTR_THIS_CHARACTER_CANT_SUMMON_ANY_MORE};
    if (engine->_statusBar->lastEventSeq() != statusSeqBeforeCast && caster.mana == manaBeforeCast &&
        std::ranges::any_of(kRefusals, [](LstrId line) { return engine->_statusBar->lastEvent() == localization->str(line); })) {
        *gapReason = fmt::format("cast-spell {}: the game answered \"{}\" - nothing was cast and no spell points were spent.", it->second, engine->_statusBar->lastEvent());
        return false;
    }
    // the same line after the points are gone (Control Undead with no undead to take it: 35 spell points, "Spell
    // failed") answered ok too. The cast is the game's own and stays as it is; the answer says that nothing took effect.
    if (engine->_statusBar->lastEventSeq() != statusSeqBeforeCast && engine->_statusBar->lastEvent() == localization->str(LSTR_SPELL_FAILED)) {
        *gapReason = fmt::format("cast-spell {}: the game answered \"{}\" - {} spell points were spent and nothing took effect (no target the spell works on, as a rule).",
                                 it->second, engine->_statusBar->lastEvent(), manaBeforeCast - caster.mana);
        return false;
    }
    if (opensDestinationWindow) {
        *gapReason = fmt::format("cast-spell {}: no destination window opened and no spell points were spent. The status bar says '{}'.", it->second,
                                 engine->_statusBar->get());
        return false;
    }
    return true;
}

// `macro-buff` and `macro-detect` (the brain's buff and detect). Each casts one named spell as the caster
// `cast-spell` picks, and reports the SP and the buffs (or the hostiles the minimap draws) before and after.
/**
 * a spell as a verb's `spell` field names it.
 * @param value                         The enum name (SPELL_DARK_TOXIC_CLOUD) or the name the spell book shows (Toxic Cloud), in any case.
 * @return                              The spell, or nothing when no regular spell has that name.
 */
static std::optional<SpellId> spellNamed(const std::string &value) {
    if (auto named = magic_enum::enum_cast<SpellId>(value, magic_enum::case_insensitive))
        return spellWithEffect(*named);
    if (value.empty())
        return std::nullopt;
    // Two spells can share a book name, so one a party member knows goes first.
    std::optional<SpellId> byBook;
    for (SpellId id : allSpellbookSpells()) {
        if (!ascii::noCaseEquals(pSpellStats->pInfos[id].name, value))
            continue;
        const bool known = std::ranges::any_of(pParty->pCharacters, [id](const Character &c) { return c.knowsSpell(id); });
        if (known)
            return id;
        if (!byBook)
            byBook = id;
    }
    if (byBook)
        return byBook;
    // MM8's books rename some spells of the enum, First Aid is Heal there. The enum's own words are read too, "First Aid" for SPELL_BODY_FIRST_AID.
    std::string words = ascii::toUpper(value);
    std::ranges::replace(words, ' ', '_');
    for (SpellId id : allRegularSpells()) {
        const std::string_view enumName = magic_enum::enum_name(id);
        const size_t school = enumName.find('_', 6);  // past "SPELL_" and the school
        if (school != std::string_view::npos && enumName.substr(school + 1) == words)
            return spellWithEffect(id);
    }
    return std::nullopt;
}

// The refusal for a `spell` field `spellNamed` does not know, with the format the field takes.
static std::string notASpellName(const std::string &value) {
    if (value.empty())
        return "the step names no spell, give 'spell' as the spell book shows it (Bless) or as SPELL_SPIRIT_BLESS";
    return fmt::format("'{}' is not a spell name, give it as the spell book shows it (Bless) or as SPELL_SPIRIT_BLESS", value);
}

/**
 * The brain writes the enum name (SPELL_SPIRIT_BLESS), and a numeric id is still read as one.
 * @param step                          The step whose `spell` field is read.
 * @param[out] spell                    The spell the field names, set when no refusal is returned.
 * @return                              The refusal, or empty when `spell` is set.
 */
static std::string macroSpellField(const ScenarioStep &step, SpellId *spell) {
    auto it = step.fields.find("spell");
    std::string value = it != step.fields.end() ? it->second : std::string();
    if (!value.empty() && value.find_first_not_of("0123456789") == std::string::npos) {
        *spell = static_cast<SpellId>(scenarioInt(value));
        return {};
    }
    auto named = spellNamed(value);
    if (!named)
        return notASpellName(value);
    *spell = *named;
    return {};
}

// The SP `castSpell` charges a regular spell at the caster's mastery in its school (CastSpellInfo's own lookup), -1 when
// the caster has no mastery there.
static int macroSpellCost(Character &caster, SpellId spell) {
    Mastery mastery = caster.getActualSkillValue(skillForSpell(spell)).mastery();
    return mastery == MASTERY_NONE ? -1 : pSpellDatas[spell].mana_per_skill[mastery];
}

// The refusals `cast-spell` applies, plus the SP check the engine would fail with a status-bar message instead.
// Returns the reason, or empty with `casterIndex` (1-based party slot) and `cost` set. `memberOverride` is the
// 1-based caster `castSpellRefusal` checks, 0 for the active member.
static std::string macroCastRefusal(SpellId spell, int memberOverride, int *casterIndex, int *cost) {
    if (!isRegularSpell(spell) && !isRacialSpell(spell))
        return fmt::format("spell '{}' is not a regular or racial spell", std::to_underlying(spell));
    if (std::string refusal = castSpellRefusal(spell, memberOverride); !refusal.empty())
        return refusal;
    *casterIndex = memberOverride ? memberOverride : (isRecruitedParty() ? pParty->activeCharacterIndex() + 1 : 1);
    Character &caster = pParty->pCharacters[*casterIndex - 1];
    *cost = macroSpellCost(caster, spell);
    if (*cost < 0)
        return fmt::format("{} has no mastery in this spell's school", caster.name);
    if (caster.GetMana() < *cost)
        return fmt::format("{} needs {} SP, has {}", caster.name, *cost, caster.GetMana());
    return {};
}

static void macroCastAs(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, int casterIndex, SpellId spell) {
    Character &caster = pParty->pCharacters[casterIndex - 1];
    if (!isRecruitedParty())
        caster.timeToRecovery = 0_ticks;
    // A character-targeted spell with no named target waits for a portrait pick that never comes, so it defaults to the caster.
    int targetCharacter = casterIndex - 1;
    if (auto charIt = step.fields.find("target-character"); charIt != step.fields.end())
        targetCharacter = scenarioInt(charIt->second);
    // castSpell aims at an actor before a character index, so a character-targeted spell must not get the nearest hostile.
    castFromSpellbook(game, casterIndex, spell, spellAimsAtMonster(spell) ? ctx.combatEnemy : nullptr, ITEM_NULL, targetCharacter);
    game.tick(1);  // castSpell queues the cast; the next frame spends the SP and applies the effect
}

static int activeBuffCount(const Character &caster) {
    int count = 0;
    for (const SpellBuff &buff : pParty->pPartyBuffs)
        count += buff.Active();
    for (const SpellBuff &buff : caster.pCharacterBuffs)
        count += buff.Active();
    return count;
}

// The longest time left on any party or caster buff, in ticks; 0 when none is active.
static int64_t longestBuffTicksLeft(const Character &caster) {
    int64_t longest = 0;
    auto consider = [&](const SpellBuff &buff) {
        if (buff.Active())
            longest = std::max(longest, (buff.expireTime - pParty->GetPlayingTime()).ticks());
    };
    for (const SpellBuff &buff : pParty->pPartyBuffs)
        consider(buff);
    for (const SpellBuff &buff : caster.pCharacterBuffs)
        consider(buff);
    return longest;
}

// The hostiles the minimap draws under Wizard Eye (UIGame's minimap: an awake actor flagged ACTOR_NEARBY, drawn only while
// the eye is up). `beyondView` counts those outside the party's forward half-plane, the threat card's `in_view` test.
// The hostiles the minimap draws under Wizard Eye, the set `macro-detect` counts and `macro-route-around` plans around.
static std::vector<const Actor *> minimapHostiles() {
    std::vector<const Actor *> shown;
    if (!pParty->wizardEyeActive())
        return shown;
    for (const Actor &actor : pActors) {
        if (actor.aiState == Removed || actor.aiState == Disabled || actor.aiState == Dead || !actor.ActorNearby() ||
            !(actor.attributes & ACTOR_HOSTILE))
            continue;
        shown.push_back(&actor);
    }
    return shown;
}

static int minimapHostilesRevealed(int *beyondView) {
    *beyondView = 0;
    std::vector<const Actor *> shown = minimapHostiles();
    for (const Actor *actor : shown) {
        int bearingGame = angleDelta(yawToGame(yawToward(pParty->pos, actor->pos)), pParty->_viewYaw);
        if (std::abs(bearingGame * 360.0f / 2048.0f) > 90.0f)
            (*beyondView)++;
    }
    return static_cast<int>(shown.size());
}

// a named `member` casts as itself. It is waited out and checked the way `macro-heal` checks its caster, then picked on
// its portrait, since `cast-spell` only switches the active member and a non-active caster would cast from the wrong book.
bool execMacroBuff(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    SpellId spell;
    if (std::string refusal = macroSpellField(step, &spell); !refusal.empty())
        return reportMacro("buff", "refused: " + refusal);
    auto memberIt = step.fields.find("member");
    Character *member = nullptr;
    int memberOverride = 0, casterIndex = 0, cost = 0;
    if (memberIt != step.fields.end() && !memberIt->second.empty()) {
        member = memberNamed(memberIt->second);
        if (!member)
            return reportMacro("buff", fmt::format("refused: no party member named '{}'", memberIt->second));
        if (std::string wait = waitForPartyTurn(game); !wait.empty())
            return reportMacro("buff", "refused: " + wait);
        for (int waited = 0; !pParty->bTurnBasedModeOn && waited < kMacroWaitTicks && member->timeToRecovery > 0_ticks; waited++)
            game.tick(1);
        memberOverride = static_cast<int>(member - &pParty->pCharacters[0]) + 1;
    }
    if (std::string refusal = macroCastRefusal(spell, memberOverride, &casterIndex, &cost); !refusal.empty())
        return reportMacro("buff", "refused: " + refusal + (member ? " `member` names the caster of the buff, `receiver` names who receives it." : ""));
    if (member) {
        std::string refusal;
        if (!selectMemberOnPortrait(member->name, &refusal))
            return reportMacro("buff", "refused: " + refusal);
    }
    Character &caster = pParty->pCharacters[casterIndex - 1];
    int manaBefore = caster.GetMana(), buffsBefore = activeBuffCount(caster);
    auto partyBuffCount = [] { return static_cast<int>(std::ranges::count_if(pParty->pPartyBuffs, &SpellBuff::Active)); };
    // The latest any of a member's own buffs runs out, in ticks. A buff cast again on its holder moves this and adds nothing.
    auto memberBuffsEnd = [](const Character &c) {
        int64_t end = 0;
        for (const SpellBuff &buff : c.pCharacterBuffs)
            if (buff.Active())
                end = std::max(end, buff.expireTime.ticks());
        return end;
    };
    std::vector<int> memberBuffsBefore;
    std::vector<int64_t> memberBuffsEndBefore;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        memberBuffsBefore.push_back(activeBuffCount(pParty->pCharacters[i]));
        memberBuffsEndBefore.push_back(memberBuffsEnd(pParty->pCharacters[i]));
    }
    const int partyBuffsBefore = partyBuffCount();
    auto partyBuffsEnd = [] {
        std::vector<int64_t> ends;
        for (const SpellBuff &buff : pParty->pPartyBuffs)
            ends.push_back(buff.Active() ? buff.expireTime.ticks() : 0);
        return ends;
    };
    const std::vector<int64_t> partyBuffsEndBefore = partyBuffsEnd();
    const int statusSeqBefore = engine->_statusBar->lastEventSeq();
    // The buff of one member goes to `receiver`, and to the caster when the step names none.
    ScenarioStep cast = step;
    if (auto receiverIt = step.fields.find("receiver"); receiverIt != step.fields.end() && !receiverIt->second.empty()) {
        const Character *receiver = memberNamed(receiverIt->second);
        if (!receiver)
            return reportMacro("buff", fmt::format("refused: no party member named '{}' to receive the buff", receiverIt->second));
        cast.fields["target-character"] = std::to_string(receiver - &pParty->pCharacters[0]);
    }
    macroCastAs(game, cast, ctx, casterIndex, spell);
    std::string landedOn = partyBuffCount() > partyBuffsBefore ? "the whole party"
                           : partyBuffsEnd() != partyBuffsEndBefore ? "the whole party again (the buff was on already and was cast anew)"
                                                                   : "";
    for (int i = 0; landedOn != "the whole party" && i < pParty->activeCharacterCount(); i++) {
        if (activeBuffCount(pParty->pCharacters[i]) > memberBuffsBefore[i])
            landedOn += (landedOn.empty() ? "" : ", ") + pParty->pCharacters[i].name;
        else if (memberBuffsEnd(pParty->pCharacters[i]) > memberBuffsEndBefore[i])
            landedOn += (landedOn.empty() ? "" : ", ") + pParty->pCharacters[i].name + " again (the buff was on already and runs longer now)";
    }
    // A failed cast still costs the spell points, and a Cursed caster's spells can fail.
    std::string nobodyLine = "nobody new";
    if (landedOn.empty() && caster.GetMana() < manaBefore)
        nobodyLine = fmt::format("nobody - the spell failed and its SP are spent{}{}",
                                 engine->_statusBar->lastEventSeq() != statusSeqBefore ? fmt::format(" (\"{}\")", engine->_statusBar->lastEvent()) : "",
                                 caster.conditions.has(CONDITION_CURSED) ? fmt::format(", {} is Cursed", caster.name) : "");
    return reportMacro("buff", fmt::format("{} casts {} for {} SP: SP {} -> {}, it landed on {}, buffs active {} -> {} (longest {} ticks left)",
                                           caster.name, magic_enum::enum_name(spellEffect(spell)), cost, manaBefore, caster.GetMana(),
                                           !landedOn.empty() ? landedOn : nobodyLine, buffsBefore, activeBuffCount(caster),
                                           longestBuffTicksLeft(caster)));
}

bool execMacroDetect(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    SpellId spell;
    if (std::string refusal = macroSpellField(step, &spell); !refusal.empty())
        return reportMacro("detect", "refused: " + refusal);
    int casterIndex = 0, cost = 0;
    if (std::string refusal = macroCastRefusal(spell, 0, &casterIndex, &cost); !refusal.empty())
        return reportMacro("detect", "refused: " + refusal);
    if (auto charIt = step.fields.find("target-character");
        charIt != step.fields.end() && (scenarioInt(charIt->second) < 0 || scenarioInt(charIt->second) >= pParty->activeCharacterCount()))
        return reportMacro("detect", fmt::format("refused: target-character '{}' is not a real party index (0-{})", charIt->second,
                                                 pParty->activeCharacterCount() - 1));
    Character &caster = pParty->pCharacters[casterIndex - 1];
    int manaBefore = caster.GetMana(), beyondBefore = 0;
    int revealedBefore = minimapHostilesRevealed(&beyondBefore);
    macroCastAs(game, step, ctx, casterIndex, spell);
    int beyondAfter = 0;
    int revealedAfter = minimapHostilesRevealed(&beyondAfter);
    return reportMacro("detect", fmt::format("{} casts {} for {} SP: SP {} -> {}, Wizard Eye {}, hostiles revealed {} -> {} "
                                             "({} beyond view)",
                                             caster.name, magic_enum::enum_name(spellEffect(spell)), cost, manaBefore, caster.GetMana(),
                                             pParty->wizardEyeActive() ? "up" : "down", revealedBefore, revealedAfter,
                                             beyondAfter));
}

// The 1-based party member who casts `spell` for `macro-heal`: the first, in party order, who knows it, can act and has the SP.
// Recovery is waited out after the pick, so it does not decide the pick. 0 when no member can.
static int healCasterFor(SpellId spell, const std::vector<int> *among = nullptr) {
    for (int i = 1; i <= pParty->activeCharacterCount(); i++) {
        Character &member = pParty->pCharacters[i - 1];
        int cost = macroSpellCost(member, spell);
        if (among && std::ranges::find(*among, i) == among->end())
            continue;
        if (member.knowsSpell(spell) && member.CanAct() && cost >= 0 && member.GetMana() >= cost)
            return i;
    }
    return 0;
}

// The party members who act first when the party's turn comes: the turn queue's party entries with the least initiative, 1-based.
static std::vector<int> membersFirstOnTurn() {
    std::vector<int> first;
    int least = 0;
    for (const TurnBased_QueueElem &entry : pTurnEngine->pQueue) {
        if (entry.uPackedID.type() != OBJECT_Character)
            continue;
        if (first.empty() || entry.actor_initiative < least) {
            least = entry.actor_initiative;
            first.clear();
        }
        if (entry.actor_initiative == least)
            first.push_back(entry.uPackedID.id() + 1);
    }
    return first;
}

// Why `healCasterFor` found no caster, named for the refusal: no member knows the spell, none who knows it can act, or none has the SP.
static std::string healRefusal(SpellId spell, std::string_view spellName) {
    bool knows = false, canAct = false;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &member = pParty->pCharacters[i];
        if (!member.knowsSpell(spell))
            continue;
        knows = true;
        if (member.CanAct())
            canAct = true;
    }
    if (!knows)
        return fmt::format("no party member knows {}", spellName);
    if (!canAct)
        return fmt::format("no party member who knows {} can act", spellName);
    return fmt::format("no party member who knows {} has the SP for it", spellName);
}

// `macro-heal` casts through `cast-spell` as the caster `healCasterFor` picks, aimed at `member`.
// the caster is selected on its portrait first, since `cast-spell`'s digit-key switch does not reach members 2 to 4 with a
// held item; outside a fight the caster waits out its recovery first, as `macro-cast` does.
bool execMacroHeal(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto field = [&](const char *key) {
        auto it = step.fields.find(key);
        return it != step.fields.end() ? it->second : std::string();
    };
    auto spell = spellNamed(field("spell"));
    if (!spell)
        return reportMacro("heal", "refused: " + notASpellName(field("spell")));
    Character *target = memberNamed(field("member"));
    if (!target)
        return reportMacro("heal", fmt::format("refused: no party member named '{}'", field("member")));
    // In turn-based mode a member casts on its own turn, so the healer is looked for among the members who act first, before any wait.
    const std::vector<int> first = pParty->bTurnBasedModeOn ? membersFirstOnTurn() : std::vector<int>();
    int casterIndex = healCasterFor(*spell, pParty->bTurnBasedModeOn ? &first : nullptr);
    if (!casterIndex && !first.empty()) {
        if (const int later = healCasterFor(*spell)) {
            const Character &healer = pParty->pCharacters[later - 1];
            const std::string onTurn = pParty->pCharacters[first[0] - 1].name;
            return reportMacro("heal", fmt::format("refused before any time passed: the party's next turn is {}'s and {}, who can cast {}, is {} ticks behind in the round. "
                                                   "Act with {} or call pass-turn with until: {}, then heal",
                                                   onTurn, healer.name, field("spell"), healer.timeToRecovery.ticks(), onTurn, healer.name));
        }
    }
    if (!casterIndex)
        return reportMacro("heal", "refused: " + healRefusal(*spell, field("spell")));
    if (std::string wait = waitForPartyTurn(game); !wait.empty())
        return reportMacro("heal", "refused: " + wait);
    Character &caster = pParty->pCharacters[casterIndex - 1];
    // The spellbook refuses to open for a member still recovering, and turn-based mode does not wait that out for him.
    if (pParty->bTurnBasedModeOn && caster.timeToRecovery > 0_ticks)
        return reportMacro("heal", fmt::format("refused: {} is still recovering ({} ticks left) and can't cast {} yet", caster.name,
                                               caster.timeToRecovery.ticks(), field("spell")));
    for (int waited = 0; !pParty->bTurnBasedModeOn && waited < kMacroWaitTicks && caster.timeToRecovery > 0_ticks; waited++)
        game.tick(1);
    std::string refusal;
    if (!selectMemberOnPortrait(caster.name, &refusal))
        return reportMacro("heal", "refused: " + refusal);
    int cost = macroSpellCost(caster, *spell), manaBefore = caster.GetMana(), hpBefore = target->GetHealth();
    ScenarioStep cast = step;
    cast.fields["target-character"] = std::to_string(target - &pParty->pCharacters[0]);
    macroCastAs(game, cast, ctx, casterIndex, *spell);
    reportFightItem("heal", target->name, field("spell"), pParty->bTurnBasedModeOn, hpBefore, target->GetHealth());
    return reportMacro("heal", fmt::format("{} casts {} on {} for {} SP: SP {} -> {}, HP {} -> {}", caster.name, field("spell"),
                                           target->name, cost, manaBefore, caster.GetMana(), hpBefore, target->GetHealth()));
}

constexpr int kPassTurnSteps = 40;

bool execPassTurn(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    if (!pParty->bTurnBasedModeOn) {
        *gapReason = "pass-turn works in turn-based mode only, turn it on with turn-based mode: on. In real time wait-ticks lets time pass.";
        return false;
    }
    const std::string untilName = stepField(step, "until");
    Character *until = untilName.empty() ? nullptr : memberNamed(untilName);
    if (!untilName.empty() && !until) {
        *gapReason = fmt::format("pass-turn: no party member named '{}' to pass until.", untilName);
        return false;
    }
    // `turns: N` passes N member turns, one press of the pass key each, and hands back with the next member on turn.
    const int turnsToPass = scenarioInt(stepField(step, "turns"));
    if (!stepField(step, "turns").empty() && (turnsToPass < 1 || turnsToPass >= kPassTurnSteps || until)) {
        *gapReason = fmt::format("pass-turn: 'turns' is a count of member turns from 1 to {}, and is not given together with 'until'.", kPassTurnSteps - 1);
        return false;
    }
    // a member who cannot act has no place in the turn queue, so `until` him passed every other turn until the whole
    // party fell (run 81: Fredrick at 17 hp, nine turns passed, 184 -> 0 hp). Refused before any turn is passed.
    if (until && !until->CanAct())
        return reportMacro("pass-turn", fmt::format("refused before any turn passed: {} can't act ({}), so no turn of his comes up - "
                                                    "heal or wake him first, or pass without until; members: {}",
                                                    until->name, localization->characterConditionName(until->GetMajorConditionIdx()), membersHpLine()));
    const std::string distanceBefore = nearestHostileDistance();
    const Json hpBefore = partyHealthByName();
    const int deathsBefore = partyDeathCount();
    std::string passed, stop;
    std::vector<const Character *> passedMembers;
    bool monstersActed = false;
    // who could act when the pass began. `until` waits through the named member's recovery, which can outlast a
    // round after a spell, and used to pass on while the whole party fell; now it hands back at the first member down.
    std::vector<const Character *> ableBefore;
    for (int m = 0; m < pParty->activeCharacterCount(); m++)
        if (pParty->pCharacters[m].CanAct())
            ableBefore.push_back(&pParty->pCharacters[m]);
    auto newlyFallen = [&] {
        std::string names;
        for (const Character *member : ableBefore)
            if (!member->CanAct())
                names += (names.empty() ? "" : ", ") + member->name;
        return names;
    };
    for (int i = 0; i < kPassTurnSteps && stop.empty(); i++) {
        for (int waited = 0; waited < kMacroWaitTicks && pParty->bTurnBasedModeOn && !partyTurnUp(); waited++) {
            const bool movement = pTurnEngine->turn_stage == TE_MOVEMENT;
            if (movement || (!pTurnEngine->pQueue.empty() && pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Actor))
                monstersActed = true;
            if (movement)
                game.pressAndReleaseKey(PlatformKey::KEY_A);  // the party stands through its movement phase
            game.tick(10);
        }
        if (partyDeathCount() != deathsBefore) {
            stop = "the whole party fell";
        } else if (until && !until->CanAct()) {
            stop = fmt::format("{} fell, so no turn of his comes up", until->name);
        } else if (std::string fallen = newlyFallen(); until && !fallen.empty()) {
            stop = fmt::format("{} fell before {} came up", fallen, until->name);
        } else if (!pParty->bTurnBasedModeOn) {
            stop = "turn-based mode ended";
        } else if (!partyTurnUp()) {
            stop = "no party turn came up";
        } else {
            const Character &onTurn = pParty->pCharacters[pTurnEngine->pQueue[0].uPackedID.id()];
            // A member on turn for the second time in one call has seen every monster move in between, whether or not the wait
            // above caught the monsters' phase.
            const bool roundPassed = !until && std::ranges::find(passedMembers, &onTurn) != passedMembers.end();
            const bool turnsPassed = turnsToPass > 0 && std::ssize(passedMembers) >= turnsToPass;
            if (until ? &onTurn == until : turnsToPass > 0 ? turnsPassed : monstersActed || roundPassed) {
                stop = fmt::format("{} is on turn", onTurn.name);
            } else {
                passedMembers.push_back(&onTurn);
                passed += (passed.empty() ? "" : ", ") + onTurn.name;
                game.pressAndReleaseKey(PlatformKey::KEY_B);
                game.tick(10);
                // the game ignores B while the member on turn still shows a stray recovery tick (seen live: Viaas on turn
                // with 1 tick left; four calls in a row "passed" him and he stayed on turn, no monster moved). A player presses B
                // again; so does the verb, while that same member is still the one on turn.
                for (int again = 0; again < 5 && pParty->bTurnBasedModeOn && partyTurnUp() &&
                                    &pParty->pCharacters[pTurnEngine->pQueue[0].uPackedID.id()] == &onTurn;
                     again++) {
                    game.pressAndReleaseKey(PlatformKey::KEY_B);
                    game.tick(10);
                }
            }
        }
    }
    const bool wholeRound = !until && turnsToPass == 0 && passedMembers.size() > 1;
    return reportMacro("pass-turn", fmt::format("passed the turn of {}{}; {}; nearest hostile {} -> {}; party hp {} -> {}; members: {}",
                                                passed.empty() ? "nobody" : passed,
                                                wholeRound ? " (the round, until the monsters moved. `turns: 1` passes one member's turn only)" : "",
                                                stop.empty() ? "stopped at the pass limit" : stop, distanceBefore,
                                                nearestHostileDistance(), sumHp(hpBefore), sumHp(partyHealthByName()), membersHpLine()));
}

// the damage group `CastSpellInfoHelpers`' flag switch queues with ON_CAST_TargetedActor, the spells a
// `castSpell` call aims at the actor it is given.
bool spellTargetsMonster(SpellId spell) {
    switch (spellEffect(spell)) {
        case SPELL_FIRE_FIRE_BOLT:
        case SPELL_FIRE_FIREBALL:
        case SPELL_FIRE_INCINERATE:
        case SPELL_AIR_LIGHTNING_BOLT:
        case SPELL_AIR_IMPLOSION:
        case SPELL_WATER_POISON_SPRAY:
        case SPELL_WATER_ICE_BOLT:
        case SPELL_WATER_ACID_BURST:
        case SPELL_WATER_ICE_BLAST:
        case SPELL_EARTH_STUN:
        case SPELL_EARTH_SLOW:
        case SPELL_EARTH_DEADLY_SWARM:
        case SPELL_EARTH_BLADES:
        case SPELL_EARTH_MASS_DISTORTION:
        case SPELL_SPIRIT_SPIRIT_LASH:
        case SPELL_MIND_MIND_BLAST:
        case SPELL_MIND_CHARM:
        case SPELL_MIND_PSYCHIC_SHOCK:
        case SPELL_BODY_HARM:
        case SPELL_BODY_FLYING_FIST:
        case SPELL_LIGHT_LIGHT_BOLT:
        case SPELL_LIGHT_DESTROY_UNDEAD:
        case SPELL_LIGHT_SUNRAY:
        case SPELL_DARK_TOXIC_CLOUD:
        case SPELL_DARK_SHRINKING_RAY:
        case SPELL_DARK_SHARPMETAL:
        case SPELL_DARK_DRAGON_BREATH:
            return true;
        default:
            return false;
    }
}

// the spells the player aims at a monster. The damage group above, plus the five the engine's flag switch also gives
// ON_CAST_TargetedActor (CastSpellInfo.cpp): Berserk, Enslave, Paralyze, Control Undead and Telepathy are cast at the monster the
// player clicks. `spellTargetsMonster` stays the damage group: the macro's affordable-spell fallback picks from it.
bool spellAimsAtMonster(SpellId spell) {
    if (spellTargetsMonster(spell))
        return true;
    switch (spellEffect(spell)) {
        case SPELL_MIND_TELEPATHY:
        case SPELL_MIND_BERSERK:
        case SPELL_MIND_ENSLAVE:
        case SPELL_LIGHT_PARALYZE:
        case SPELL_DARK_CONTROL_UNDEAD:
        case SPELL_DRAGON_FLAME_BLAST:  // Fear takes a target below Master. Wing Buffet and Flight take none.
        case SPELL_DRAGON_FEAR:
            return true;
        case SPELL_DARK_SACRIFICE:
            return gameType() == GAME_TYPE_MM8;  // Dark Grasp
        default:
            return false;
    }
}

bool spellAimsAtBody(SpellId spell) {
    switch (spellEffect(spell)) {
        case SPELL_DARK_REANIMATE:
        case SPELL_SPIRIT_FATE:
        case SPELL_BODY_FIRST_AID:
            return true;
        default:
            return spellAimsAtMonster(spell);
    }
}

std::string hostileRef(const Actor &actor, int index) {
    return actorSeen(actor) ? fmt::format("'{}' #{}", actorTypeName(actor), index) : "a hostile out of view";
}

bool aimableAfterALook(const Actor &actor) {
    const Vec3f center = actor.pos + Vec3f(0, 0, actor.height / 2.0f);
    Vec3f lookedAt = center;
    const Vec3f view = pCamera3D->ViewTransform(&lookedAt);
    auto viewport = std::ranges::find(pPrimaryWindow->vButtons, "Game_Viewport", &GUIButton::id);
    if (view.x > 0 && viewport != pPrimaryWindow->vButtons.end() && (*viewport)->Contains(pCamera3D->Project(view).toInt()))
        return pointerReaches(actor);  // on the screen the pick itself answers
    return distance3D(actor.pos, pParty->pos) <= engine->config->gameplay.RangedAttackDepth.value() && std::abs(lookPitchTo(actor)) <= kMouseLookPitch &&
           Check_LineOfSight(center, pParty->pos + Vec3f(0, 0, pParty->eyeLevel));
}

// The live monsters named `name` inside the party's forward half-plane, nearest first.
static std::vector<Actor *> monstersInViewNamed(const std::string &name) {
    std::vector<Actor *> inView;
    for (Actor &actor : pActors) {
        if (actor.id < 0 || actor.IsNotAlive() || (name.empty() ? !(actor.attributes & ACTOR_HOSTILE) : actorTypeName(actor) != name))
            continue;
        int bearingGame = angleDelta(yawToGame(yawToward(pParty->pos, actor.pos)), pParty->_viewYaw);
        if (std::abs(bearingGame * 360.0f / 2048.0f) > 90.0f)
            continue;
        inView.push_back(&actor);
    }
    std::ranges::sort(inView, {}, [](const Actor *actor) { return distance3D(actor->pos, pParty->pos); });
    return inView;
}

// The turn-based queue head is this party member, with no initiative left to wait out.
static bool memberHasTurn(int memberIndex) {
    return partyTurnUp() && pTurnEngine->pQueue[0].uPackedID.id() == memberIndex;
}

// what a macro-cast watches from its start to its cast. Its waits and aims tick the world, so the party can die or the
// map change under it, and a member who lost hp in the call can fall under the floor.
struct CastWatch {
    MapId mapId;
    std::vector<int> hpAtStart;
};

/**
 * Why a macro-cast must stop now, checked after every tick it makes.
 * @param watch                         The map and the member hp the macro-cast started with.
 * @return                              The reason, or "" while the party can keep acting.
 */
static std::string castStopReason(const CastWatch &watch) {
    bool allDead = true;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        allDead &= pParty->pCharacters[i].IsDead();
    if (allDead)
        return "the party died";
    if (engine->_currentLoadedMapId != watch.mapId)
        return "the map changed";
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        if (c.GetHealth() < watch.hpAtStart[i] && c.GetHealth() < c.GetMaxHealth() * kPartyHpFloorFraction)
            return fmt::format("{} is at {} of {} hp", c.name, c.GetHealth(), c.GetMaxHealth());
    }
    return "";
}

/**
 * Why the party cannot aim at an actor from where it stands. Turns and tilts the view to the actor as a player's mouse look would.
 * @param game                          The engine controller.
 * @param actorId                       Index of the actor in `pActors`.
 * @return                              The reason, or empty when nothing explains it.
 */
std::string aimBlocker(EngineController &game, int actorId) {
    const Actor &actor = pActors[actorId];
    const int wanted = lookPitchTo(actor);
    if (std::abs(wanted) > kMouseLookPitch)
        return fmt::format("it needs a look {} units {} and mouse look reaches 320", std::abs(wanted), wanted < 0 ? "down" : "up");
    turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, actor.pos)));
    pParty->_viewPitch = wanted;
    game.tick(1);
    if (pointerReaches(pActors[actorId]))
        return {};
    Vec3f center = pActors[actorId].pos + Vec3f(0, 0, pActors[actorId].height / 2);
    Vec3f view = pCamera3D->ViewTransform(&center);
    if (view.x <= 0)
        return "it is behind the camera";
    Pointi screen = pCamera3D->Project(view).toInt();
    Pid hit = engine->PickMouse(engine->config->gameplay.RangedAttackDepth.value(), screen.x, screen.y, &vis_anything_filter, &vis_face_filter).pid;
    if (hit.type() == OBJECT_Face)
        return "map geometry stands between";
    return {};
}

// `macro-cast` (the brain's cast). The named member casts a monster-targeted spell at the named monster in view, on
// that member's turn in a turn-based fight. A refusal is reported like the other macros, and nothing is cast.
bool execMacroCast(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto field = [&](const char *key) {
        auto it = step.fields.find(key);
        return it != step.fields.end() ? it->second : std::string();
    };
    auto spell = spellNamed(field("spell"));
    if (!spell)
        return reportMacro("cast", "refused: " + notASpellName(field("spell")));
    // the spells cast-spell aims are cast through cast-spell, so the two verbs take the same targets.
    auto castAsCastSpell = [&]() {
        ScenarioStep cast{"cast-spell", {{"do", "cast-spell"}, {"spell", field("spell")}, {"member", field("member")}, {"target", field("target")}}};
        std::string gap;
        return reportMacro("cast", execCastSpell(game, cast, ctx, &gap) ? fmt::format("cast {} at '{}'", field("spell"), field("target"))
                                                                         : "refused: " + gap);
    };
    if (spellEffect(*spell) == SPELL_EARTH_TELEKINESIS)
        return castAsCastSpell();
    if (!spellAimsAtBody(*spell))
        return reportMacro("cast", fmt::format("refused: '{}' is not a spell that casts at a monster", field("spell")));
    Character *member = memberNamed(field("member"));
    if (!member)
        return reportMacro("cast", fmt::format("refused: no party member named '{}'", field("member")));
    if (!spellAimsAtMonster(*spell)) {
        if (field("target").empty())
            return reportMacro("cast", fmt::format("refused: '{}' needs a target, the corpse or the living monster it is cast at, nothing was cast",
                                                   field("spell")));
        // A recruited party's member waits out the recovery outside a fight, as the monster spells do below.
        for (int waited = 0; isRecruitedParty() && !pParty->bTurnBasedModeOn && waited < kMacroWaitTicks && member->CanAct() &&
                             member->timeToRecovery > 0_ticks;
             waited++)
            game.tick(1);
        return castAsCastSpell();
    }
    if (!member->knowsSpell(*spell))
        return reportMacro("cast", fmt::format("refused: {} hasn't learned {}", member->name, field("spell")));
    const int cost = macroSpellCost(*member, *spell);
    if (cost < 0)
        return reportMacro("cast", fmt::format("refused: {} has no mastery in {}'s school", member->name, field("spell")));
    if (member->GetMana() < cost)
        return reportMacro("cast", fmt::format("refused: not enough SP: {} needs {} SP, has {}", member->name, cost, member->GetMana()));
    if (!nearestLiveActorNamed(field("target")) && currentInRangeHostiles().empty())
        return reportMacro("cast", fmt::format("refused: no live monster named '{}' on this map and no hostile near the party", field("target")));

    CastWatch watch{engine->_currentLoadedMapId, {}};
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        watch.hpAtStart.push_back(pParty->pCharacters[i].GetHealth());
    // Every tick of the macro goes through here, so the macro stops on the tick that shows the party in danger.
    int aimTicks = 0;
    auto tickOrStop = [&](int ticks) {
        game.tick(ticks);
        aimTicks += ticks;
        return castStopReason(watch);
    };
    auto stopped = [&](const std::string &why) { return reportMacro("cast", "refused: stopped, " + why + ", nothing was cast"); };

    // what refuses a cast from where the party stands is answered before any game time passes.
    if (const Actor *named = nearestLiveActorNamed(field("target")); named && distance3D(named->pos, pParty->pos) <= kCastApproachFrom) {
        if (const std::string friendly = friendlyInLineOfFire(*named); !friendly.empty())
            return reportMacro("cast", fmt::format("refused: friendly {} in the line of fire, nothing was cast", friendly));
        if (const std::string blast = blastOnTheParty(*spell, *named); !blast.empty())
            return reportMacro("cast", fmt::format("refused: {}, nothing was cast", blast));
    }
    // In real time the wait for a recovering caster is paid in hits when a monster is near enough to reach the party during it.
    // Only the player's own party is spared that wait, a quest card's party waits.
    auto waitPaidInHits = [&]() -> std::string {
        if (!playersParty() || pParty->bTurnBasedModeOn || !member->CanAct() || member->timeToRecovery <= 0_ticks)
            return {};
        for (Actor &actor : pActors) {
            // An ogre that has not struck yet carries no hostile flag, its relation to the party is what makes it charge.
            if (actor.IsNotAlive() || actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY)
                continue;
            const float gap = distance3D(actor.pos, pParty->pos) - actor.radius;
            if (gap <= kCastWaitClearance)
                return fmt::format("{} is still recovering and {} is {}, the wait would be paid in hits. Cast with a member who "
                                   "is ready, or fight turn-based (turn-based mode: on), where a cast waits for nobody",
                                   member->name, hostileRef(actor, actorIndexOf(&actor)),
                                   actorSeen(actor) ? fmt::format("{:.0f} units away", gap) : std::string("close by"));
        }
        return {};
    };
    auto hitWhileWaiting = [&]() -> std::string {
        for (int i = 0; playersParty() && i < pParty->activeCharacterCount(); i++) {
            const Character &c = pParty->pCharacters[i];
            if (c.GetHealth() < watch.hpAtStart[i])
                return fmt::format("{} was hit while {} recovered ({} -> {} hp)", c.name, member->name, watch.hpAtStart[i], c.GetHealth());
        }
        return {};
    };
    if (const std::string paid = waitPaidInHits(); !paid.empty())
        return reportMacro("cast", fmt::format("refused: {}, nothing was cast", paid));

    // The walk can end turn-based mode, and a cast that began in a fight stays in it.
    const bool wasTurnBased = pParty->bTurnBasedModeOn;
    // The pointer picks a monster within the ranged attack depth and no farther, so that is the farthest one a cast is aimed at.
    const float castDepth = engine->config->gameplay.RangedAttackDepth.value();
    const std::string blocked = approachToReach(game, field("target"), {kCastApproachFrom, 250.0f, castDepth, true, 32, 768.0f, true}, "cast");
    // the fight is entered again before any answer is given, a refused walk-up used to leave the party in real time
    // next to the pack.
    if (wasTurnBased && !pParty->bTurnBasedModeOn) {
        ScenarioStep on{"turn-based", {{"do", "turn-based"}, {"mode", "on"}}};
        if (!execTurnBased(game, on, gapReason))
            return false;
    }
    if (!blocked.empty())
        return reportMacro("cast", "refused: " + blocked);
    if (std::string why = castStopReason(watch); !why.empty())
        return stopped(why);
    const int memberIndex = static_cast<int>(member - &pParty->pCharacters[0]);
    const bool inFight = pParty->bTurnBasedModeOn;
    // Outside a fight a member who is still recovering from their last action waits, as a player waits on the portrait.
    for (int waited = 0; !inFight && waited < kMacroWaitTicks && member->CanAct() && member->timeToRecovery > 0_ticks; waited++) {
        // A pack that comes up during the wait strikes in one frame, so the wait ends while it is still on its way.
        if (const std::string paid = waitPaidInHits(); !paid.empty())
            return reportMacro("cast", fmt::format("refused: {}, nothing was cast", paid));
        if (std::string why = tickOrStop(1); !why.empty())
            return stopped(why);
        if (std::string hit = hitWhileWaiting(); !hit.empty())
            return stopped(hit);
    }

    // a party member who holds the turn keeps it while the macro waits, because the queue advances only when its
    // initiative runs down. Waiting for another member's turn therefore never ends, so the refusal is immediate.
    // The same holds while that member's initiative still runs down: the turn is theirs before it is anybody else's.
    const bool partyHeadsQueue = !pTurnEngine->pQueue.empty() && pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character;
    if (inFight && partyHeadsQueue && pTurnEngine->pQueue[0].uPackedID.id() != memberIndex)
        return reportMacro("cast", fmt::format("refused: member not active: {} is not on turn, {} has it", member->name,
                                               pParty->pCharacters[pTurnEngine->pQueue[0].uPackedID.id()].name));
    int waited = 0;
    for (; inFight && waited < kMacroWaitTicks && !memberHasTurn(memberIndex) && !partyTurnUp(); waited++) {
        if (pTurnEngine->turn_stage == TE_MOVEMENT)
            game.pressAndReleaseKey(PlatformKey::KEY_A);  // the movement phase lasts until the party ends it, here it stands through it
        if (std::string why = tickOrStop(10); !why.empty())
            return stopped(why);
    }
    if (inFight && !memberHasTurn(memberIndex))
        return reportMacro("cast", fmt::format("refused: member not active: {} is not on turn after {} ticks, {} has it", member->name, waited * 10,
                                               partyTurnUp() ? pParty->pCharacters[pTurnEngine->pQueue[0].uPackedID.id()].name : "a monster"));
    if (!memberReadyToAct(*member))
        return reportMacro("cast", fmt::format("refused: member not active: {} can't act right now", member->name));

    if (!isRecruitedParty())
        member->timeToRecovery = 0_ticks;
    // The pointer reaches only what is on screen and within the ranged attack depth, and a flyer moves while the member waits,
    // so the candidates are read again on every attempt. When none is on screen the party turns to one of them, a different one
    // on each attempt, because the nearest can sit too steeply below the view to ever be pointed at.
    aimTicks = 0;
    for (int castTry = 0;; castTry++) {  // the caster can be hit between the pointing and the key press that selects them
        constexpr int kPointAttempts = 8;
        // Every pointing ticks the world once, so a crowd of candidates is paid for in game time. Two game minutes of aiming.
        constexpr int kAimTickBudget = 48;
        bool sawCandidate = false;
        // The pick reads the last frame drawn, so one frame is drawn from where the party stands now.
        if (std::string why = tickOrStop(1); !why.empty())
            return stopped(why);
        int targetId = -1;
        std::exception_ptr firstFailure;
        float nearestDistance = 0.0f;
        bool nearestSeen = false;
        for (int attempt = 0; targetId < 0 && attempt < 2 * kPointAttempts && aimTicks < kAimTickBudget; attempt++) {
            // A monster hit on the caster while the pointer moved starts a new recovery, and a recovering member cannot be selected.
            while (!inFight && aimTicks < kAimTickBudget && member->CanAct() && member->timeToRecovery > 0_ticks)
                if (std::string why = tickOrStop(1); !why.empty())
                    return stopped(why);
            // The named monster may stand where no view reaches it, so the second half of the attempts takes any hostile in view.
            const bool anyHostile = attempt >= kPointAttempts;
            std::vector<Actor *> candidates = monstersInViewNamed(anyHostile ? std::string() : field("target"));
            if (candidates.empty() && anyHostile) {
                if (!firstFailure && memberReadyToAct(*member))
                    return reportMacro("cast", fmt::format("refused: no {} in view, and no other hostile either", field("target")));
                break;
            }
            if (candidates.empty()) {
                // Behind the party, a player turns around to it before aiming.
                Actor *behind = nullptr;
                for (Actor &actor : pActors)
                    if (!actor.IsNotAlive() && actorTypeName(actor) == field("target") &&
                        (!behind || distance3D(actor.pos, pParty->pos) < distance3D(behind->pos, pParty->pos)))
                        behind = &actor;
                if (!behind || attempt >= 3)
                    attempt = kPointAttempts - 1;  // none of the named kind is left or in reach, so another hostile in view takes the cast
                else
                    turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, behind->pos)));
                if (std::string why = tickOrStop(1); !why.empty())
                    return stopped(why);
                continue;
            }
            // Ticks can spawn actors and move pActors, so the candidates are followed by id and looked up again after each tick.
            std::vector<int> candidateIds;
            for (const Actor *candidate : candidates)
                candidateIds.push_back(candidate->id);
            sawCandidate = true;
            for (int candidateId : candidateIds) {
                if (aimTicks >= kAimTickBudget)
                    break;
                if (!pointerReaches(pActors[candidateId]))
                    continue;  // every pointing costs a tick, so only a pick that would land is made
                try {
                    // The quick cast takes the actor under the pointer, as a player aims it.
                    aimTicks++;
                    game.pointMouseAtActor(candidateId);
                    targetId = memberReadyToAct(*member) ? candidateId : -1;
                    break;
                } catch (const Exception &) {
                    if (!firstFailure)
                        firstFailure = std::current_exception();
                }
            }
            if (targetId < 0) {
                // A flyer below eye level projects under the viewport, so the view also tilts to it, as mouse look does.
                const Actor &nearest = pActors[candidateIds[attempt % candidateIds.size()]];
                nearestDistance = (nearest.pos - pParty->pos).length();
                nearestSeen = actorSeen(nearest);
                turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, nearest.pos)));
                Vec3f eye = pParty->pos;
                eye.z += pParty->eyeLevel;
                const float planar = std::hypot(nearest.pos.x - eye.x, nearest.pos.y - eye.y);
                const float aimZ = nearest.pos.z + nearest.height / 2.0f - eye.z;
                pParty->_viewPitch = std::clamp(static_cast<int>(std::lround(std::atan2(aimZ, planar) / (2.0f * 3.14159265f) * 2048.0f)), -300, 300);
                if (std::string why = tickOrStop(1); !why.empty())
                    return stopped(why);
            }
        }
        if (targetId < 0 && !firstFailure && !sawCandidate)
            return reportMacro("cast", fmt::format("refused: member not active: {} kept recovering from hits", member->name));
        if (targetId < 0 && !firstFailure && aimTicks < kAimTickBudget) {
            // No pick landed on any candidate. The pointer is put on the nearest one for the engine's own failure.
            std::vector<Actor *> named = monstersInViewNamed(field("target"));
            if (!named.empty()) {
                nearestDistance = (named.front()->pos - pParty->pos).length();
                nearestSeen = actorSeen(*named.front());
                try {
                    game.pointMouseAtActor(named.front()->id);
                } catch (const Exception &) {
                    firstFailure = std::current_exception();
                }
            }
        }
        if (targetId < 0 && (aimTicks >= kAimTickBudget || !firstFailure)) {
            const Actor *named = nearestLiveActorNamed(field("target"));
            if (!named)
                return reportMacro("cast", fmt::format("refused: no live {} is on this map, and the pointer reached no other hostile in {} game "
                                                       "ticks of aiming, nothing was cast", field("target"), aimTicks));
            return reportMacro("cast", fmt::format("refused: could not point at {} in {} game ticks of aiming, {}, nothing was cast",
                                                   field("target"), aimTicks,
                                                   actorSeen(*named) ? fmt::format("{:.0f} units away", distance3D(named->pos, pParty->pos))
                                                                     : std::string("out of view")));
        }
        if (targetId < 0) {
            // Every candidate with a reason the view cannot reach it is a refusal that names it, not a failed pointer.
            std::vector<int> blocked;
            for (const Actor *candidate : monstersInViewNamed(field("target")))
                blocked.push_back(candidate->id);
            std::map<std::string, int> reasons;
            for (int id : blocked) {
                std::string reason = aimBlocker(game, id);
                if (std::string why = castStopReason(watch); !why.empty())
                    return stopped(why);
                if (reason.empty()) {
                    reasons.clear();
                    break;
                }
                reasons[reason]++;
            }
            if (!reasons.empty()) {
                std::string summary;
                for (const auto &[reason, count] : reasons)
                    summary += fmt::format("{}{} of them: {}", summary.empty() ? "" : "; ", count, reason);
                return reportMacro("cast", fmt::format("refused: none of the {} {} in view can be aimed at from here ({})", blocked.size(),
                                                       field("target"), summary));
            }
        }
        if (targetId < 0) {
            g_lastMacroName = "macro-cast";
            g_lastMacroConsequence = fmt::format("refused: could not point at {}, {}", field("target"),
                                                 nearestSeen ? fmt::format("{:.0f} units away", nearestDistance) : std::string("out of view"));
            std::rethrow_exception(firstFailure);
        }
        if (std::string why = castStopReason(watch); !why.empty())
            return stopped(why);
        if (const std::string friendly = friendlyInLineOfFire(pActors[targetId]); !friendly.empty())
            return reportMacro("cast", fmt::format("refused: friendly {} in the line of fire, nothing was cast", friendly));
        if (const std::string blast = blastOnTheParty(*spell, pActors[targetId]); !blast.empty())
            return reportMacro("cast", fmt::format("refused: {}, nothing was cast", blast));
        const int manaBefore = member->GetMana(), hpBefore = pActors[targetId].hp, casterHpBefore = member->GetHealth();
        try {
            game.castQuickSpell(memberIndex, *spell);
        } catch (const Exception &) {
            if (castTry == 2)
                throw;
            continue;
        }
        if (cost > 0 && member->GetMana() == manaBefore) {
            // A hit on the caster between the pointing and the key press starts a recovery, and the key casts nothing.
            if (castTry == 2)
                return reportMacro("cast", fmt::format("refused: the cast did not go off in {} tries, {} was hit each time and is at {} of {} hp, "
                                                       "nothing was cast", castTry + 1, member->name, member->GetHealth(), member->GetMaxHealth()));
            continue;
        }
        reportFightItem("cast", member->name, field("spell"), inFight, casterHpBefore, member->GetHealth());
        const Actor &target = pActors[targetId];
        const std::string hitName = actorTypeName(target);
        return reportMacro("cast", fmt::format("{} casts {} at {} for {} SP: SP {} -> {}, {} HP {} -> {}{}", member->name, field("spell"),
                                               hitName == field("target") ? hitName : hitName + " (the named " + field("target") + " is out of reach)",
                                               cost, manaBefore, member->GetMana(), hitName, hpBefore,
                                               target.hp, target.hp < hpBefore ? fmt::format(" (dealt {} damage)", hpBefore - target.hp) : std::string(" (no hp lost)")));
    }
}

// The awake hostile nearest the party, named for the engagement line.
static std::string nearestAwakeHostileName() {
    const Actor *nearest = nullptr;
    float best = std::numeric_limits<float>::max();
    for (const Actor &actor : pActors) {
        if (actor.aiState == Removed || actor.aiState == Disabled || actor.aiState == Dead ||
            !(actor.attributes & ACTOR_HOSTILE))
            continue;
        float dist = (actor.pos - pParty->pos).length();
        if (dist < best) {
            best = dist;
            nearest = &actor;
        }
    }
    return nearest ? actorTypeName(*nearest) : "an unidentified source";
}

// `macro-route-around` (the brain's route_around). Plans to x/y/z with each minimap hostile closing the disc of its
// engine aggro range, then walks the planned route. The walk stops the moment the party takes damage or turn-based combat
// starts, and names the nearest awake hostile then.
bool execMacroRouteAround(EngineController &game, const ScenarioStep &step, ReplayContext &, std::string *gapReason) {
    auto coord = [&](const char *key, float *out) {
        auto it = step.fields.find(key);
        if (it == step.fields.end()) {
            *gapReason = fmt::format("{} step is missing a '{}' field.", step.verb, key);
            return false;
        }
        *out = scenarioFloat(it->second);
        return true;
    };
    Vec3f target;
    if (!coord("x", &target.x) || !coord("y", &target.y) || !coord("z", &target.z))
        return false;

    std::vector<navmesh::HazardDisc> hazards;
    for (const Actor *hostile : minimapHostiles())
        if (int range = Actor::hostilityAggroRange(hostile->monsterInfo.hostilityType); range > 0)
            hazards.push_back({hostile->pos, static_cast<float>(range)});
    const int hazardCount = static_cast<int>(hazards.size());

    const Vec3f start = pParty->pos;
    const float direct = (target - start).length();
    EngineRoute route = navEngineRoute(start, target, hazards);
    if (!route.found || route.truncated)
        return reportMacro("route-around", fmt::format("no_route: no path to ({:.0f},{:.0f},{:.0f}) around {} hazard(s), direct {:.0f} "
                                                       "units; the party did not move",
                                                       target.x, target.y, target.z, hazardCount, direct));

    constexpr float kRouteAroundTolerance = 60.0f;
    const int hpBefore = partyHpNow();
    bool engaged = false;
    std::string engagedBy;
    auto engagedNow = [&]() {
        if (!pParty->bTurnBasedModeOn && partyHpNow() >= hpBefore)
            return false;
        engaged = true;
        engagedBy = nearestAwakeHostileName();
        return true;
    };
    const int padRidesBefore = g_padRides;
    bool arrived = true;
    for (const Vec3f &waypoint : route.waypoints) {
        arrived = walkTowards(game, waypoint, kRouteAroundTolerance, 0, nullptr, false, engagedNow);
        if (engaged || !arrived)
            break;
    }

    const int hpAfter = partyHpNow();
    if (engaged)
        return reportMacro("route-around", fmt::format("engaged by {} after {:.0f} units: HP {} -> {}", engagedBy,
                                                       (pParty->pos - start).length(), hpBefore, hpAfter));
    if (!arrived && g_padRides != padRidesBefore)  // the pad moved the party, so the distance to the planned route means nothing
        return reportMacro("route-around", fmt::format("teleported: a pad moved the party {:.0f} units to ({:.0f},{:.0f},{:.0f}), HP {} -> {}",
                                                       planarDistance(start, pParty->pos), pParty->pos.x, pParty->pos.y, pParty->pos.z,
                                                       hpBefore, hpAfter));
    if (!arrived) {
        *gapReason = fmt::format("route-around stalled {:.0f} units short of ({:.0f},{:.0f},{:.0f})",
                                 (pParty->pos - route.waypoints.back()).length(), target.x, target.y, target.z);
        return false;
    }
    return reportMacro("route-around", fmt::format("avoided: path {:.0f} units vs direct {:.0f}, {} hazard(s) routed around, HP {} -> {}",
                                                   route.lengthUnits, direct, hazardCount, hpBefore, hpAfter));
}

// (magic rung 3 - buff duration): forced time-advance, never a real-time/rest-grind wait
//. Directly bumps `pParty->playing_time` (the same field `Party::Rest`/`restAndHeal`
// advance) by a deterministic `Duration`, ticking the engine along the way so the normal per-frame
// update (`_494035_timed_effects__water_walking_damage__etc`, called every frame with
// `gameTimer->dt()` from `Game.cpp`) observes the jump and runs its own
// `SpellBuff::IsBuffExpiredToTime` check against the new `GetPlayingTime()` - the same transition
// that would happen if the party had genuinely idled that long, just constructed instead of waited
// out.
//
// root fix: this used to be a single raw `pParty->GetPlayingTime() += delta; game.tick(1);`
// - one engine tick after a multi-hour clock jump. No real player input sequence can produce that:
// the real Rest/Wait UI (`GUIWindow_Rest::Update()`/`Party::restOneFrame()`) advances the clock in
// small chunks with a full engine tick after each one, so `onTimer()` (`Evt/Processor.cpp`) - which
// fires each due `MapTimer` at most ONCE per call, however large the jump - gets a chance to run
// once per chunk instead of once for the whole multi-hour delta. Skipping that starves houses/NPCs
// of the incremental per-frame housekeeping a real player's clock always gets, which live
// A/B isolation proved was the actual cause of two "crashes" ("True Mettle"'s
// `GUIWindow_Dialogue::~GUIWindow_Dialogue()` double-free, "Merchant Guildhouse"'s
// `GUIWindow_House::drawOptions()` assertion) that don't reproduce at all without the raw jump.
// Chunk size is 1 in-game hour: a typical sweep step (`advance-time hours: 3`) costs 3 ticks
// instead of 1 - cheap - while still giving each hour boundary its own `onTimer()` pass, unlike the
// old one-shot jump. (A finer chunk would catch sub-hour timer intervals too, but 1 hour was
// measured to already fix both known repros - see Linear comment for the cost table.)
//
// (W45): `until_open: <house name>` waits for that house's opening hours instead of a fixed span - the
// way a player waits for a shop to open. A fixed `minutes: 90` assumed the pier is reached Saturday 05:00; a
// bridge whose walk took a different course (any earlier walker change moves the arrival clock) reached
// Mist at 02:00 and found it shut. Already open = no time passes. Same open-hours test as `enterHouse`.
bool houseIsOpenNow(HouseId house) {
    Time now = pParty->GetPlayingTime();
    Time day = Time::fromDays(now.toDays());
    Time openTime = day + Duration::fromHours(houseTable[house].uOpenTime);
    Time closeTime = day + Duration::fromHours(houseTable[house].uCloseTime);
    if (houseTable[house].uCloseTime > houseTable[house].uOpenTime)
        return now >= openTime && now <= closeTime;
    return now <= closeTime || now >= openTime;
}

bool execAdvanceTime(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    // the player's own party waits through the game's rest screen, and beside monsters the game does not open it.
    if (isRecruitedParty() && playersParty() && current_screen_type == SCREEN_GAME && CheckActors_proximity()) {
        *gapReason = "advance-time: there are hostile enemies near and the game lets no time be waited away here, its rest screen does not open. "
                     "Fight them or walk away first. wait-ticks lets time pass with the monsters acting in it.";
        return false;
    }
    if (auto it = step.fields.find("until_open"); it != step.fields.end()) {
        HouseId house = resolveHouseByNameInText(it->second);
        if (house == HOUSE_INVALID) {
            *gapReason = fmt::format("advance-time until_open '{}' doesn't resolve to a known house.", it->second);
            return false;
        }
        if (houseIsOpenNow(house) && doorRefusedHouses().count(house)) {
            *gapReason = fmt::format("advance-time until_open '{}': its hours are already open and its door refused you for a story reason - "
                                     "waiting does not change that.", it->second);
            return false;
        }
        for (int hours = 0; !houseIsOpenNow(house); hours++) {
            if (hours >= 24) {
                *gapReason = fmt::format("advance-time until_open '{}': still closed after a full day.", it->second);
                return false;
            }
            pParty->GetPlayingTime() += Duration::fromHours(1);
            game.tick(1);
        }
        MM_INFO("[ScenarioReplay] advance-time until_open '{}': open at hour {}", it->second, pParty->uCurrentHour);
        return true;
    }
    Duration delta;
    if (auto it = step.fields.find("hours"); it != step.fields.end())
        delta += Duration::fromHours(scenarioInt(it->second));
    if (auto it = step.fields.find("minutes"); it != step.fields.end())
        delta += Duration::fromMinutes(scenarioInt(it->second));
    if (auto it = step.fields.find("days"); it != step.fields.end())
        delta += Duration::fromDays(scenarioInt(it->second));
    if (delta.ticks() == 0) {
        *gapReason = "advance-time step needs at least one of 'hours'/'minutes'/'days'.";
        return false;
    }
    static constexpr Duration kAdvanceTimeChunk = Duration::fromHours(1);
    Duration remaining = delta;
    while (remaining) {
        Duration chunk = remaining < kAdvanceTimeChunk ? remaining : kAdvanceTimeChunk;
        pParty->GetPlayingTime() += chunk;
        game.tick(1);
        remaining -= chunk;
    }
    return true;
}

// (magic epic rung 2 - spellbook page state facts): minimal by-name map for the
// `open-spellbook` step's optional `page` field, same idiom as `execTrainSkill`'s skill-name lookup
// above - extend only when a future scenario needs another school.
bool magicSchoolByName(std::string_view name, MagicSchool *school) {
    static constexpr std::pair<std::string_view, MagicSchool> kNames[] = {
        {"fire", MAGIC_SCHOOL_FIRE}, {"air", MAGIC_SCHOOL_AIR}, {"water", MAGIC_SCHOOL_WATER},
        {"earth", MAGIC_SCHOOL_EARTH}, {"spirit", MAGIC_SCHOOL_SPIRIT}, {"mind", MAGIC_SCHOOL_MIND},
        {"body", MAGIC_SCHOOL_BODY}, {"light", MAGIC_SCHOOL_LIGHT}, {"dark", MAGIC_SCHOOL_DARK}
    };
    for (const auto &[candidateName, candidateSchool] : kNames) {
        if (ascii::noCaseEquals(name, candidateName)) {
            *school = candidateSchool;
            return true;
        }
    }
    return false;
}

// opens the real spellbook via the same `Game_CastSpell` button `EngineController::
// castSpell` itself presses, then optionally switches to a named school's page via the real
// `SpellBook_School{n}` tab button - no `current_screen_type`/`lastOpenedSpellbookPage` poking, both
// production buttons a player could click too. Unlike `cast-spell`, this never presses a
// `SpellBook_Spell{index}` button or opens a targeting UI - its only job is landing the party on a
// specific spellbook page for the following checkpoint's facts to inspect.
bool execOpenSpellbook(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    game.goToGame();
    if (GetCurrentMenuID() != MENU_NONE) {
        *gapReason = "open-spellbook step: can't open the spellbook from a menu.";
        return false;
    }

    // MM8's spellbook opener is the skull bookend ("Game_Spellbook"), not MM7's
    // Game_CastSpell top-bar button.
    game.pressGuiButton(gameType() == GAME_TYPE_MM8 ? "Game_Spellbook" : "Game_CastSpell");
    game.tick(1);

    if (auto it = step.fields.find("page"); it != step.fields.end()) {
        MagicSchool school;
        if (!magicSchoolByName(it->second, &school)) {
            *gapReason = fmt::format("open-spellbook page '{}' isn't a known school name.", it->second);
            return false;
        }
        game.pressGuiButton(fmt::format("SpellBook_School{}", std::to_underlying(school)));
        game.tick(1);
    }

    // (spellbook art/functionality port): optional 'press-spell' (a SpellBook_Spell{n}
    // index) + 'press-spell-count' (default 1) drive the book's own real 2-click arm/cast flow
    // (Game.cpp's UIMSG_SelectSpell handler) - the same production button GameTests_MM8.cpp's
    // SpellbookCastsSelectedSpellOnSecondClick presses directly, now reachable from a replayable
    // scenario too. One press arms (book stays open); a second press on the same index casts (or
    // is refused, per CanCastSpell) and always closes the book, win or lose.
    if (auto it = step.fields.find("press-spell"); it != step.fields.end()) {
        int index = scenarioInt(it->second);
        int presses = 1;
        if (auto countIt = step.fields.find("press-spell-count"); countIt != step.fields.end())
            presses = scenarioInt(countIt->second);
        std::string buttonId = fmt::format("SpellBook_Spell{}", index);
        for (int i = 0; i < presses; i++) {
            game.pressGuiButton(buttonId);
            game.tick(2);
        }
    }
    return true;
}


// minimal by-name map for `ui-msg`'s `msg` field, same "extend only when a concrete
// scenario needs another name" idiom as `magicSchoolByName`/`resolvePlatformKey` above - a bare
// numeric id (see `execUiMsg`) already covers every UIMSG_* value, this table is only a
// readability convenience for the ones a scenario has actually named so far. Names taken from
// own MMExtension-proven set (project notes) -
// ids confirmed byte-identical to the retail original's own scheme, not guessed from this repo's
// enum alone. Accepts either the bare name or the full "UIMSG_"-prefixed one.
bool uiMessageTypeByName(std::string_view name, UIMessageType *outMsg) {
    std::string_view bare = name.starts_with("UIMSG_") ? name.substr(6) : name;
    static const std::pair<std::string_view, UIMessageType> kNames[] = {
        {"OpenQuestBook", UIMSG_OpenQuestBook},
        {"OpenAutonotes", UIMSG_OpenAutonotes},
        {"OpenMapBook", UIMSG_OpenMapBook},
        {"OpenHistoryBook", UIMSG_OpenHistoryBook},
        {"OnCastTownPortal", UIMSG_OnCastTownPortal},
        {"OnCastLloydsBeacon", UIMSG_OnCastLloydsBeacon},
        {"LloydBookFlipButton", UIMSG_LloydBookFlipButton},
        {"InstallOrRecallBeacon", UIMSG_InstallOrRecallBeacon},
        {"QuickReference", UIMSG_QuickReference},
        {"Escape", UIMSG_Escape},
        // character-record tab switches - the exact ids `pCharacterScreen_StatsBtn`/etc's
        // own real click handlers post through (UICharacter.cpp's `CreateButton` calls above).
        {"ClickStatsBtn", UIMSG_ClickStatsBtn},
        {"ClickSkillsBtn", UIMSG_ClickSkillsBtn},
        {"ClickInventoryBtn", UIMSG_ClickInventoryBtn},
        {"ClickAwardsBtn", UIMSG_ClickAwardsBtn},
        // the character-record magnifier/"slots" toggle - the exact id
        // `pCharacterScreen_DetalizBtn`'s own real click handler posts through (UICharacter.cpp).
        {"ChangeDetaliz", UIMSG_ChangeDetaliz},
        // the in-game ESC menu and its 4 non-destructive sub-screens - internal-only
        // ids (same "not from proven set, just this fork's own enum" caveat as the
        // character-record ids above), each the exact message
        // `GUIWindow_GameMenu`/`GUIWindow_GameOptions`'s own buttons post (UIGame.cpp/GameMenu.cpp).
        {"GameMenuButton", UIMSG_GameMenuButton},
        {"Game_OpenOptionsDialog", UIMSG_Game_OpenOptionsDialog},
        {"Game_OpenSaveGameDialog", UIMSG_Game_OpenSaveGameDialog},
        {"Game_OpenLoadGameDialog", UIMSG_Game_OpenLoadGameDialog},
        {"GameMenu_ReturnToGame", UIMSG_GameMenu_ReturnToGame},
        // the Controls (options) screen's WALKSOUND toggle - lets a scenario checkpoint
        // the screen after a toggle flips, not just at rest (the persistent up/down draw this
        // ticket fixed only shows a real difference once a setting actually changes).
        {"ToggleWalkSound", UIMSG_ToggleWalkSound},
    };
    for (const auto &[candidateName, candidateMsg] : kNames) {
        if (bare == candidateName) {
            *outMsg = candidateMsg;
            return true;
        }
    }
    return false;
}

// posts a UIMessageType directly through `engine->_messageQueue` - the exact queue a
// real UI button click's own handler posts through (`GUIButton::Click`, `pressGuiButton`'s
// click-based equivalent goes through the same queue one layer up), just without a button/hitbox
// in between. `fork-only`: no do-verb on the original-side executor
// (`oe-replay-scenario.py`) can post a raw engine message, only real key/mouse events - but the
// numeric ids themselves are proven byte-identical to the retail original's own scheme,
// so this verb is a legitimate direct-open shortcut, not a fork-only invention that could diverge
// from what a real click would do.
bool execUiMsg(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("msg");
    if (it == step.fields.end()) {
        *gapReason = "ui-msg step is missing a 'msg' field.";
        return false;
    }
    const std::string &msgField = it->second;

    UIMessageType msg;
    if (!msgField.empty() && std::ranges::all_of(msgField, [](char c) {
            return c >= '0' && c <= '9';
        })) {
        msg = static_cast<UIMessageType>(scenarioInt(msgField));
    } else if (!uiMessageTypeByName(msgField, &msg)) {
        *gapReason = fmt::format("ui-msg msg '{}' doesn't resolve to a numeric id or a known UIMSG_* name (extend uiMessageTypeByName when a future scenario needs another).", msgField);
        return false;
    }

    int param1 = 0;
    if (auto p1It = step.fields.find("param1"); p1It != step.fields.end())
        param1 = scenarioInt(p1It->second);
    int param2 = 0;
    if (auto p2It = step.fields.find("param2"); p2It != step.fields.end())
        param2 = scenarioInt(p2It->second);

    engine->_messageQueue->addMessageCurrentFrame(msg, param1, param2);
    // Settle a few frames so `processQueuedMessages()` (called once per game loop iteration,
    // Application/Game.cpp) actually drains the queue and the resulting window/screen change is
    // visible to the very next checkpoint - same tick budget `execClickUi`/`execDialogChoice`
    // already give a real button click to take effect.
    game.tick(5);
    return true;
}

// (magic epic rung 2 - spellbook page state facts): the currently open
// `GUIWindow_Spellbook` instance, or nullptr - looked up by `eWindowType` on the real `lWindowList`
// registry, the same list `EngineController::existingButton` walks to find a button to press. This
// is the "live window state" anchor every spellbook fact below reads from, never `bHaveSpell`.
GUIWindow *findWindow(WindowType type) {
    for (GUIWindow *window : lWindowList)
        if (window->eWindowType == type)
            return window;
    return nullptr;
}

// Sorted spell/school indices parsed out of every live `<prefix><N>` button id currently on the
// given window - e.g. `buttonIndices(spellbookWindow, "SpellBook_Spell")` returns exactly the
// spell indices `GUIWindow_Spellbook::openSpellbook()` actually created a button for on the
// CURRENTLY open page (UISpellbook.cpp), not the full school roster or `bHaveSpell` restated: a
// regression that breaks the button-creation wiring while leaving `bHaveSpell`/`pActiveSkills`
// untouched would still turn this fact red.
std::vector<int> buttonIndices(GUIWindow *window, std::string_view prefix) {
    std::vector<int> result;
    if (!window)
        return result;
    for (GUIButton *button : window->vButtons)
        if (button->id.starts_with(prefix))
            result.push_back(scenarioInt(std::string_view(button->id).substr(prefix.size())));
    std::ranges::sort(result);
    return result;
}

std::string dialogueName(DialogueId dialogue) {
    // Extend as new corpus scenarios reach other named dialogue states.
    if (dialogue == DIALOGUE_LEARN_SKILLS)
        return "learn-skills";
    return "unknown";
}

// `ctx.combatEnemy` is a raw `Actor*` captured once (`trackNearestHostileIfAny`/
// `setup: spawn`/combat verbs) and never re-validated - a map transition (walking/teleporting to a
// new map, `EngineController::loadGame`'s MM8 actor-delta restore) can tear down and rebuild
// `pActors` out from under it with no notification. Dereferencing that stale pointer while building
// a fail-trace dump crashed the harness's OWN error path instead of reporting the gap (a `walk-route`
// GAP right after entering an indoor map, steward-reported). This never dereferences the pointer to
// check it - only compares its raw VALUE against every currently-live actor's own address, so a
// genuinely freed/stale pointer is never touched, just recognized as gone.
bool isLiveActor(const Actor *actor) {
    if (!actor)
        return false;
    for (const Actor &a : pActors)
        if (&a == actor)
            return true;
    return false;
}

// (combat rung, episode 6): a `save:` precondition fixture recorded near a real,
// organically-placed hostile (unlike `encounter-enemy`'s synthetic spawn) has no explicit setup
// step to tell the replay which actor is "the enemy" - find the closest genuinely hostile actor
// the same way `GAME_TEST(MM8, SaveFixture_LoadFounderCombat)` and `SaveFixture_NearHostilePirate`
// already do, so `enemy_present`/`enemy_type`/`press-key A` work for a save-precondition combat
// scenario without a redundant setup verb. No-op (leaves ctx.combatEnemy null) if the loaded save
// has no hostile nearby - most `save:` scenarios aren't combat scenarios at all.
//
// deliberately does NOT filter by distance/range here - excluding a hostile just because
// it's currently far away would have thrown out the very actor `move-to-actor` exists to walk
// toward (this fixture's real tracked pirate starts ~6140 units off). Whether a tracked hostile is
// actually reachable is decided empirically, by attempting the approach: `execMoveToActor`'s own
// bounded loop either closes the distance (reachability confirmed) or GAPs with an honest
// "no reachable hostile" reason - that is this ticket's reachability check, not a static
// pre-filter here. What this function DOES still guarantee is the "never target a friendly actor"
// half of that contract, via the `HOSTILITY_FRIENDLY` skip below.
void trackNearestHostileIfAny(ReplayContext &ctx) {
    Actor *closestHostile = nullptr;
    float closestDist = std::numeric_limits<float>::max();
    for (Actor &actor : pActors) {
        if (actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY)
            continue;
        float dist = (actor.pos - pParty->pos).length();
        if (dist < closestDist) {
            closestDist = dist;
            closestHostile = &actor;
        }
    }
    ctx.combatEnemy = closestHostile;
}

// (dialogue rung, epic D13): the resume path's own counterpart to the
// `dismissIntroDialogue` split `applyPrecondition` already does for a fresh run - but
// unlike that fresh-run case, a resumed run has NOTHING left to conditionally dismiss:
// `EngineController::loadGame()`'s own `goToMainMenu()`->load->skip-loading-screen round-trip
// (measured live, this ticket's own GAME_TEST) already tears down any GUI window before this
// function ever runs, so `current_screen_type` is never `SCREEN_NPC_DIALOGUE` here in practice. A
// dialogue the previous round's own action deliberately opened is instead REOPENED via
// `ctx.dialogueNpcIdToReopen`, the exact `initializeNPCDialogue` primitive `execSpeakNpc` already
// uses (own comment on `ReplayContext::dialogueNpcIdToReopen`). The `SCREEN_NPC_DIALOGUE` dismiss
// below is a defensive fallback only (belt-and-suspenders parity with `applyPrecondition`'s own
// `save:` branch, for a hand-crafted fixture this function has no reason to assume can't
// surprise it) - not reproduced live, since `loadGame` never restores one. A separate top-level
// function (not inlined in `replayScenario`) so the new GAME_TEST below can call the EXACT branch
// a real two-process resume runs, rather than a hand-copied approximation.
void restoreActiveMemberOnResume(const ReplayContext &ctx) {
    if (ctx.activeCharacterIndex < 0 || ctx.activeCharacterIndex >= pParty->activeCharacterCount())
        return;
    // A portrait click in the world picks only a member who can act, inside a house or a dialogue it picks anyone.
    if (current_screen_type == SCREEN_GAME && !pParty->pCharacters[ctx.activeCharacterIndex].CanAct())
        return;
    pParty->setActiveCharacterIndex(ctx.activeCharacterIndex);
}

void restoreDialogueOnResume(EngineController &game, const ReplayContext &ctx) {
    // A dialogue that is open this early is the map's own load script greeting the party, as Simon Templar does in the Abandoned
    // Temple on every load.
    g_mapGreeterNpcId = current_screen_type == SCREEN_NPC_DIALOGUE ? speakingNpcId : 0;
    if (ctx.destinationWindowToReopen != 0 && !destinationWindowOpen()) {
        // The cast's own message opens the window, the points are spent when a row is picked.
        MM_INFO("[ScenarioReplay] resume: reopening destination window {} for packed caster {} with flags {}", ctx.destinationWindowToReopen,
                ctx.destinationCasterToReopen, ctx.destinationFlagsToReopen);
        engine->_messageQueue->addMessageCurrentFrame(ctx.destinationWindowToReopen == 1 ? UIMSG_OnCastTownPortal : UIMSG_OnCastLloydsBeacon,
                                                      ctx.destinationCasterToReopen, ctx.destinationFlagsToReopen);
        for (int tick = 0; tick < kTownPortalBookWaitTicks && !destinationWindowOpen(); tick++)
            game.tick(1);
        MM_INFO("[ScenarioReplay] resume: reopened the destination window the previous round ended at: {}", destinationWindowOpen() ? "ok" : "refused");
        return;
    }
    if (ctx.houseToReopen != 0 && !window_SpeakInHouse && current_screen_type == SCREEN_GAME) {
        HouseId house = static_cast<HouseId>(ctx.houseToReopen);
        bool entered = false;
        game.runGameRoutine([&] { entered = enterHouse(house); });
        if (entered)
            game.runGameRoutine([&] { createHouseUI(house); });  // the window itself - `click-world` does both
        game.tick(5);
        MM_INFO("[ScenarioReplay] resume: re-entered house '{}' the previous round ended inside: {}",
                     houseTable[house].name, entered ? "ok" : "refused");
        if (window_SpeakInHouse)
            restoreActiveMemberOnResume(ctx);  // an offer is worded, and approved, for the member it is opened by
        if (auto *hall = dynamic_cast<GUIWindow_Training *>(window_SpeakInHouse.get()); hall && !ctx.hallTrainedLevels.empty()) {
            std::vector<int> levels;
            for (std::string_view part : split(ctx.hallTrainedLevels).by(','))
                if (!part.empty())
                    levels.push_back(scenarioInt(std::string(part)));
            hall->continueVisit(levels);
        }
        if (window_SpeakInHouse && ctx.houseNpcToReopen >= 0 && ctx.houseNpcToReopen < std::ssize(houseNpcs) &&
            currentHouseNpc != ctx.houseNpcToReopen) {
            updateHouseNPCTopics(ctx.houseNpcToReopen);  // what a click on the NPC's portrait does
            game.tick(1);
        }
        // Selecting a teacher's or a guild's topic only shows its offer, so selecting it again reopens the offer as it was.
        if (window_SpeakInHouse && ctx.offerTopicToReopen != 0 && currentHouseNpc >= 0 && houseNpcs[currentHouseNpc].type == HOUSE_NPC) {
            selectHouseNPCDialogueOption(static_cast<DialogueId>(ctx.offerTopicToReopen));
            game.tick(1);
            MM_INFO("[ScenarioReplay] resume: reopened the offer of topic {} the previous round ended in", ctx.offerTopicToReopen);
        }
        // the proprietor's row the previous round ended in - a pick of Learn Skills or of a buy shelf is a place to
        // stand, and the next step's pick is made from there, as a player's second click is.
        if (window_SpeakInHouse && ctx.houseRowToReopen != 0) {
            const DialogueId row = static_cast<DialogueId>(ctx.houseRowToReopen);
            const std::vector<DialogueId> options = window_SpeakInHouse->listDialogueOptions();
            if (window_SpeakInHouse->currentDialogue() != row && std::ranges::find(options, row) != options.end()) {
                selectProprietorDialogueOption(row);
                game.tick(5);
                MM_INFO("[ScenarioReplay] resume: reopened the row {} of '{}' the previous round ended in", ctx.houseRowToReopen,
                        houseTable[window_SpeakInHouse->houseId()].name);
            }
        }
    }
    if (ctx.dialogueNpcIdToReopen != 0) {
        initializeNPCDialogue(ctx.dialogueNpcIdToReopen, false);
        game.tick(3);
        restoreActiveMemberOnResume(ctx);
        if (ctx.offerTopicToReopen != 0 && current_screen_type == SCREEN_NPC_DIALOGUE) {
            selectNPCDialogueOption(static_cast<DialogueId>(ctx.offerTopicToReopen));
            game.tick(1);
            MM_INFO("[ScenarioReplay] resume: reopened the offer of topic {} the previous round ended in", ctx.offerTopicToReopen);
        }
        return;
    }
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        MM_INFO("[ScenarioReplay] resume: the map greeted the party with npc {}, the dialogue is closed and speak-npc reopens it", speakingNpcId);
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }
}


// --- (A1): the card's verb rows ----------------------------------------------------------------
std::string VerbAffordance::toJson() const {
    return fmt::format("{{\"verb\": {}, {}{}\"allowed\": {}, \"reason\": {}}}", jsonQuote(verb), argsJson,
                       argsJson.empty() ? "" : ", ", allowed ? "true" : "false", jsonQuote(reason));
}

static VerbAffordance makeRow(std::string verb, std::string argsJson, std::vector<ScenarioStep> steps, std::string reason) {
    VerbAffordance row;
    row.verb = std::move(verb);
    row.argsJson = std::move(argsJson);
    row.steps = std::move(steps);
    row.allowed = reason.empty();
    row.reason = std::move(reason);
    return row;
}

static ScenarioStep stepOf(std::string verb, std::map<std::string, std::string> fields) {
    fields["do"] = verb;
    return ScenarioStep{std::move(verb), std::move(fields)};
}

VerbAffordance clickWorldAffordance(const std::string &houseName) {
    HouseId house = HOUSE_INVALID;
    return makeRow("click-world", fmt::format("\"target\": {}", jsonQuote(houseName)),
                   {stepOf("click-world", {{"mark", houseName}})}, clickWorldRefusal(houseName, &house));
}

std::optional<VerbAffordance> enterDoorAffordance(const std::string &doorName) {
    const EntranceInfo *entrance = nullptr;
    if (!resolveDoorEntranceEntry(doorName))
        return std::nullopt;  // not a door (a shop's own door is click-world's job)
    std::string refusal = enterDoorPreRefusal(doorName, &entrance);
    if (refusal.empty()) {
        float dist = 0;
        doorEntranceDistance(doorName, &dist);
        const float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
        if (dist > maxDist && planarDistance(pParty->pos, entrance->footPoint) <= 400.0f)
            return std::nullopt;  // the verb may climb the stair first - not decidable from here
        refusal = enterDoorRangeRefusal(doorName, dist, maxDist);
    }
    return makeRow("enter-door", fmt::format("\"target\": {}", jsonQuote(doorName)),
                   {stepOf("enter-door", {{"target", doorName}})}, std::move(refusal));
}

// buy/rent/train rows for the shop window that is open right now.
static void collectShopAffordances(std::vector<VerbAffordance> &rows) {
    if (!window_SpeakInHouse || !pParty->hasActiveCharacter())
        return;
    const HouseType type = window_SpeakInHouse->buildingType();
    const DialogueId dialogue = window_SpeakInHouse->currentDialogue();
    const bool buyDialogue = dialogue == DIALOGUE_SHOP_BUY_STANDARD || dialogue == DIALOGUE_SHOP_BUY_SPECIAL || dialogue == DIALOGUE_GUILD_BUY_BOOKS;
    if (buyDialogue) {
        size_t buyRows = 0;
        for (int index = 0; index < 12 && buyRows < kMaxBuyRows; index++) {
            const Item *item = nullptr;
            int price = 0;
            std::string refusal = buyItemRefusal(index, &item, &price);
            if (refusal.find("slot is empty") != std::string::npos || refusal.find("out of range") != std::string::npos)
                continue;  // not a candidate: nothing on that shelf slot
            rows.push_back(makeRow("buy-item", fmt::format("\"index\": {}", index), {stepOf("buy-item", {{"index", std::to_string(index)}})}, std::move(refusal)));
            buyRows++;
        }
    }
    if (type == HOUSE_TYPE_TAVERN) {
        static const char *kWeekdays[7] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
        std::string inn = houseTable[window_SpeakInHouse->houseId()].name;
        std::string until = kWeekdays[(pParty->uCurrentDayOfMonth + 1) % 7];  // one night
        int roomPrice = PriceCalculator::tavernRoomCostForPlayer(&pParty->activeCharacter(), houseTable[window_SpeakInHouse->houseId()]);
        rows.push_back(makeRow("rent-room", fmt::format("\"inn\": {}, \"until\": {}, \"room_price_gold\": {}", jsonQuote(inn), jsonQuote(until), roomPrice),
                               {stepOf("rent-room", {{"inn", inn}, {"until", until}})}, rentRoomRefusal(inn)));
    }
    if (isCombinedMagicGuild(type)) {
        Skill skill;
        rows.push_back(makeRow("train-skill", "\"skill\": \"fire\"", {stepOf("train-skill", {{"skill", "fire"}})},
                               trainSkillRefusal("fire", pParty->activeCharacter(), &skill)));
    }
}

std::vector<VerbAffordance> collectVerbAffordances() {
    std::vector<VerbAffordance> rows;
    if (!pParty)
        return rows;
    rows.push_back(makeRow("rest", "", {stepOf("rest", {})}, restRefusal()));

    // cast-spell: per member, up to kMaxCastRowsPerMember of the spells THAT member has learned (the card
    // lists what the party carries, it does not search). A non-active member is reached by select-character.
    const bool recruited = isRecruitedParty();
    const int activeIndex = pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() + 1 : 0;
    size_t castRows = 0;
    for (int member = 1; member <= (recruited ? pParty->activeCharacterCount() : 1) && castRows < kMaxCastRows; member++) {
        const Character &character = pParty->pCharacters[member - 1];
        size_t perMember = 0;
        for (int s = std::to_underlying(SPELL_FIRST_REGULAR); s <= std::to_underlying(SPELL_LAST_REGULAR); s++) {
            SpellId spell = static_cast<SpellId>(s);
            if (!character.bHaveSpell[spell])
                continue;
            if (perMember >= kMaxCastRowsPerMember || castRows >= kMaxCastRows)
                break;
            std::vector<ScenarioStep> steps;
            std::string reason;
            if (recruited && member != activeIndex) {
                steps.push_back(stepOf("select-character", {{"character", std::to_string(member)}}));
                reason = selectCharacterRefusal(member, std::to_string(member));
            }
            // a spell that waits for a party member is offered with one named (the caster), so the row can be cast as
            // it stands; a spell that waits for an item of the caster's pack cannot be offered without the item - its row says so
            // in the verb's own words.
            steps.push_back(stepOf("cast-spell", {{"spell", std::to_string(s)}, {"target-character", std::to_string(member - 1)}}));
            if (reason.empty())
                reason = castSpellRefusal(spell, recruited ? member : 0);
            if (reason.empty() && (spellEffect(spell) == SPELL_FIRE_FIRE_AURA || spellEffect(spell) == SPELL_WATER_RECHARGE_ITEM ||
                                   spellEffect(spell) == SPELL_WATER_ENCHANT_ITEM || spellEffect(spell) == SPELL_DARK_VAMPIRIC_WEAPON))
                reason = castWaitsForTargetText(std::to_string(s), kCastWaitsForItem);
            rows.push_back(makeRow("cast-spell", fmt::format("\"member\": {}, \"spell\": {}, \"target-character\": {}", member, s, member - 1), std::move(steps), std::move(reason)));
            perMember++;
            castRows++;
        }
    }

    collectShopAffordances(rows);
    if (!pParty->hasActiveCharacter())
        return rows;
    Character &active = pParty->activeCharacter();
    // Candidates come from what the active member actually carries (`findCarriedByName` is the verbs' own resolver).
    std::set<std::string> seenUse, seenSell;
    size_t useRows = 0, sellRows = 0;
    for (InventoryEntry entry : active.inventory.entries()) {
        if (entry.zone() == INVENTORY_ZONE_EQUIPMENT)
            continue;
        const Item &item = *entry.get();
        const std::string tableName(pItemTable->items[item.itemId].name);
        if (useRows < kMaxUseItemRows && (item.isPotion() || item.isSpellScroll()) && seenUse.insert(tableName).second) {
            rows.push_back(makeRow("use-item", fmt::format("\"item\": {}", jsonQuote(tableName)),
                                   {stepOf("use-item", {{"item", tableName}})}, useItemRefusal(tableName, nullptr)));
            useRows++;
        }
        if (window_SpeakInHouse && sellRows < kMaxSellItemRows) {
            std::string shown = item.GetDisplayName();
            if (seenSell.insert(shown).second) {
                rows.push_back(makeRow("sell-item", fmt::format("\"item\": {}", jsonQuote(shown)),
                                       {stepOf("sell-item", {{"item", shown}})}, sellItemRefusal(shown, nullptr)));
                sellRows++;
            }
        }
    }

    // equip-item: only the SWAP form (occupied slot + a carried `item:`) is about a carried item.
    struct SlotName { const char *name; ItemSlot slot; };
    size_t equipRows = 0;
    for (const SlotName &sn : {SlotName{"armour", ITEM_SLOT_ARMOUR}, SlotName{"bow", ITEM_SLOT_BOW}, SlotName{"weapon", ITEM_SLOT_MAIN_HAND}}) {
        if (!active.inventory.entry(sn.slot))
            continue;
        for (InventoryEntry entry : active.inventory.entries()) {
            if (equipRows >= kMaxEquipRows)
                break;
            if (entry.zone() == INVENTORY_ZONE_EQUIPMENT)
                continue;
            ItemType type = entry.get()->type();
            bool fits = sn.slot == ITEM_SLOT_ARMOUR ? type == ITEM_TYPE_ARMOUR
                      : sn.slot == ITEM_SLOT_BOW ? type == ITEM_TYPE_BOW
                      : (type == ITEM_TYPE_SINGLE_HANDED || type == ITEM_TYPE_TWO_HANDED);
            if (!fits)
                continue;
            const ItemId id = entry.get()->itemId;
            const std::string tableName(pItemTable->items[id].name);
            InventoryEntry carried;
            rows.push_back(makeRow("equip-item", fmt::format("\"slot\": {}, \"item\": {}", jsonQuote(sn.name), jsonQuote(tableName)),
                                   {stepOf("equip-item", {{"slot", sn.name}, {"item", tableName}})},
                                   swapEquipRefusal(active, sn.slot, findCarriedByName(active, tableName).get()->itemId, sn.name, &carried)));
            equipRows++;
        }
    }
    return rows;
}

// (model-free sweep over the story maps): `sweep-map map=<name> class=1|2|3 out=<file>` loads the map (no `map`: the
// loaded one) and writes one JSON report. Class 1 lists clickable events no entrant row names, class 2 opens every dialogue
// topic and types a wrong answer into every question, class 3 fires every door event and reports the doors that did not move.
// Class 2 appends each action to `<out>.progress` before it runs, so an engine abort leaves the last action as the culprit.
namespace {

std::string sweepDoorFingerprint(const BLVDoor &door) {
    // A door that moves passes through OPENING or CLOSING and restarts its trigger clock, so the state and the clock say it moved.
    return fmt::format("{}|{}", magic_enum::enum_name(door.state), door.timeSinceTriggered.ticks());
}

BLVDoor *sweepDoor(int doorId) {
    auto pos = std::ranges::find(pIndoor->doors, static_cast<uint32_t>(doorId), &BLVDoor::doorId);
    return pos == pIndoor->doors.end() ? nullptr : &*pos;
}

void sweepLeaveScreens(EngineController &game) {
    for (int i = 0; i < 6 && current_screen_type != SCREEN_GAME; i++) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(3);
    }
}

// The events of the loaded map that a click can reach: those of its faces and decorations, ascending.
std::set<int> sweepReachableEvents() {
    std::set<int> events;
    auto add = [&](int eventId) {
        if (eventId && engine->_localEventMap.hasEvent(eventId))
            events.insert(eventId);
    };
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && pIndoor) {
        for (const BLVFace &f : pIndoor->faces)
            add(static_cast<int>(f.eventId));
    } else if (pOutdoor) {
        for (const BSPModel &m : pOutdoor->pBModels)
            for (const BLVFace &f : bmodelFaces(m))
                add(static_cast<int>(f.eventId));
    }
    for (const LevelDecoration &d : pLevelDecorations)
        add(d.uEventID);
    return events;
}

bool sweepEventHas(int eventId, std::initializer_list<EvtOpcode> opcodes) {
    for (const EvtInstruction &ins : engine->_localEventMap.function(eventId))
        if (std::ranges::find(opcodes, ins.opcode) != opcodes.end())
            return true;
    return false;
}

std::string sweepDoorEvents(EngineController &game, const std::string &progressPath) {
    std::string rows;
    std::ofstream progress(progressPath, std::ios::app);
    auto note = [&](const std::string &line) {
        progress << line << "\n";
        progress.flush();
    };
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor)
        return rows;
    for (int eventId : sweepReachableEvents()) {
        if (!sweepEventHas(eventId, {EVENT_ChangeDoorState}))
            continue;
        std::vector<std::pair<int, DoorAction>> doors;
        for (const EvtInstruction &ins : engine->_localEventMap.function(eventId))
            if (ins.opcode == EVENT_ChangeDoorState && sweepDoor(ins.data.door_descr.door_id))
                doors.emplace_back(ins.data.door_descr.door_id, ins.data.door_descr.door_action);
        if (doors.empty())
            continue;
        std::vector<std::string> before;
        std::string states;
        for (auto &[id, action] : doors)
            before.push_back(sweepDoorFingerprint(*sweepDoor(id)));
        if (sweepEventHas(eventId, {EVENT_MoveToMap, EVENT_SpeakInHouse, EVENT_SpeakNPC, EVENT_OpenChest}))
            continue;  // these leave the map or open a screen, and class 2 covers the dialogues
        note(fmt::format("fire event {}", eventId));
        const Vec3f partyBefore = pParty->pos;
        game.runGameRoutine([&] {
            runEvent(EvtContext(EVT_SOURCE_MAP, eventId));
            if (!pIndoor->GetSector(pParty->pos))  // the next frame draws from a sector, so an event that threw the party out is undone
                pParty->pos = partyBefore;
        });
        game.tick(2);
        bool moved = false, lostMap = false;
        for (int waited = 0; waited < 130; waited += 10) {
            moved = false;
            bool settled = true;
            for (size_t i = 0; i < doors.size(); i++) {
                const BLVDoor *d = uCurrentlyLoadedLevelType == LEVEL_INDOOR && pIndoor ? sweepDoor(doors[i].first) : nullptr;
                if (!d) {  // the event changed the map under the sweep: nothing more can be read from this one
                    lostMap = true;
                    break;
                }
                moved |= sweepDoorFingerprint(*d) != before[i];
                settled &= d->state == DOOR_OPEN || d->state == DOOR_CLOSED;
            }
            if (lostMap)
                break;
            if (moved && settled)
                break;
            game.tick(10);
        }
        if (lostMap) {
            note(fmt::format("event {} left the map", eventId));
            return rows;  // the rest of the map's events cannot be fired from here
        }
        for (size_t i = 0; i < doors.size(); i++) {
            states += fmt::format("{}{{\"door\": {}, \"action\": {}, \"state_before\": {}, \"state_after\": \"{}\"}}", i ? ", " : "", doors[i].first,
                                  std::to_underlying(doors[i].second), jsonQuote(before[i].substr(0, before[i].find('|'))),
                                  magic_enum::enum_name(sweepDoor(doors[i].first)->state));
        }
        rows += fmt::format("{}{{\"event\": {}, \"moved\": {}, \"doors\": [{}]}}", rows.empty() ? "" : ", ", eventId, moved, states);
        sweepLeaveScreens(game);
    }
    return rows;
}

size_t sweepDialogueOptionCount() {
    if (window_SpeakInHouse && currentHouseNpc != -1 && houseNpcs[currentHouseNpc].type == HOUSE_NPC && pDialogueWindow)
        return listActiveNpcDialogueOptions().size();
    if (window_SpeakInHouse)
        return 0;  // shop and guild menus hold no questions
    if (current_screen_type == SCREEN_NPC_DIALOGUE && pDialogueWindow)
        return listActiveNpcDialogueOptions().size();
    return 0;
}

struct SweepDialogueRun {
    std::ofstream progress;
    std::string rows;
    int nodes = 0;
    void note(const std::string &line) {
        progress << line << "\n";
        progress.flush();
    }
};

// Opens event `eventId`, replays `path` (topic indices, a wrong answer typed where a question opens), then tries each topic of the
// level it reaches. Returns the paths of the topics that changed the options.
std::vector<std::vector<int>> sweepDialogueLevel(EngineController &game, SweepDialogueRun &run, int eventId, int houseNpc, const std::vector<int> &path) {
    std::vector<std::vector<int>> deeper;
    auto openRoot = [&] {
        sweepLeaveScreens(game);
        game.runGameRoutine([&] { runEvent(EvtContext(EVT_SOURCE_MAP, eventId)); });
        game.tick(5);
        if (window_SpeakInHouse && houseNpc >= 0 && static_cast<size_t>(houseNpc) < houseNpcs.size())
            game.runGameRoutine([&] { updateHouseNPCTopics(houseNpc); });
        game.tick(3);
    };
    auto choose = [&](int index) {
        ScenarioStep pick{"dialog-choice", {{"do", "dialog-choice"}, {"index", std::to_string(index)}}};
        std::string gap;
        bool ok = execDialogChoice(game, pick, &gap);
        bool asked = current_screen_type == SCREEN_BRANCHLESS_NPC_DIALOG;
        if (asked) {
            run.note("answer x");
            ScenarioStep typed{"dialog-input", {{"do", "dialog-input"}, {"text", "x"}}};
            std::string gap2;
            execDialogInput(game, typed, &gap2);
            game.tick(5);
        }
        return std::pair<bool, bool>(ok, asked);
    };
    openRoot();
    for (int index : path) {
        if (sweepDialogueOptionCount() == 0)
            return deeper;
        choose(index);
    }
    const size_t count = std::min<size_t>(sweepDialogueOptionCount(), 8);
    const std::string base = dialogueFingerprint();
    for (size_t k = 0; k < count && run.nodes < 80; k++) {
        if (k > 0) {
            openRoot();
            for (int index : path)
                if (sweepDialogueOptionCount() > 0)
                    choose(index);
        }
        std::vector<int> next = path;
        next.push_back(static_cast<int>(k));
        std::string label;
        for (int i : next)
            label += fmt::format("{}/", i);
        run.note(fmt::format("event {} npc {} topic {}", eventId, houseNpc, label));
        run.nodes++;
        auto [ok, asked] = choose(static_cast<int>(k));
        const bool changed = dialogueFingerprint() != base;
        run.rows += fmt::format("{}{{\"event\": {}, \"npc\": {}, \"path\": {}, \"ok\": {}, \"question\": {}, \"options_changed\": {}}}",
                                run.rows.empty() ? "" : ", ", eventId, houseNpc, jsonQuote(label), ok, asked, changed);
        if (changed && !asked && next.size() < 5 && sweepDialogueOptionCount() > 0)
            deeper.push_back(next);
    }
    return deeper;
}

std::string sweepDialogues(EngineController &game, const std::string &progressPath) {
    SweepDialogueRun run;
    run.progress.open(progressPath, std::ios::app);
    for (int eventId : sweepReachableEvents()) {
        if (!sweepEventHas(eventId, {EVENT_SpeakInHouse, EVENT_SpeakNPC}) || run.nodes >= 80)
            continue;
        sweepLeaveScreens(game);
        run.note(fmt::format("open event {}", eventId));
        game.runGameRoutine([&] { runEvent(EvtContext(EVT_SOURCE_MAP, eventId)); });
        game.tick(5);
        const size_t npcs = window_SpeakInHouse ? houseNpcs.size() : 0;
        sweepLeaveScreens(game);
        std::vector<int> npcSlots;
        for (size_t i = 0; i < npcs; i++)
            npcSlots.push_back(static_cast<int>(i));
        if (npcSlots.empty())
            npcSlots.push_back(-1);
        for (int slot : npcSlots) {
            std::vector<std::vector<int>> queue{{}};
            while (!queue.empty() && run.nodes < 80) {
                std::vector<int> path = queue.back();
                queue.pop_back();
                for (auto &deeper : sweepDialogueLevel(game, run, eventId, slot, path))
                    queue.push_back(deeper);
            }
        }
        sweepLeaveScreens(game);
    }
    return run.rows;
}

}  // namespace

bool execSweepMap(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto field = [&](const char *name) {
        auto it = step.fields.find(name);
        return it == step.fields.end() ? std::string() : it->second;
    };
    const std::string out = field("out"), mapName = field("map");
    const int sweepClass = scenarioInt(field("class"));
    if (out.empty() || sweepClass < 1 || sweepClass > 3) {
        *gapReason = "sweep-map needs out=<file> and class=1|2|3.";
        return false;
    }
    // Teleporting to the origin of the map the party already stands on puts it outside every sector, and drawing there asserts.
    // A map to teleport to is found by its trimmed name, the tables write some names with a trailing space.
    if (!mapName.empty()) {
        auto trimmed = [](std::string s) {
            while (!s.empty() && s.back() == ' ')
                s.pop_back();
            return s;
        };
        MapId destMap = MAP_INVALID;
        for (MapId id : pMapTable->pInfos.indices())
            if (trimmed(pMapTable->pInfos[id].name) == trimmed(mapName))
                destMap = id;
        if (destMap == MAP_INVALID) {
            *gapReason = fmt::format("sweep-map: no map named '{}'.", mapName);
            return false;
        }
        if (destMap != engine->_currentLoadedMapId) {
            game.teleportTo(destMap, Vec3f(0, 0, 0), 0);
            game.tick(5);
        }
    }
    MM_INFO("[ScenarioReplay] sweep-map class {} on '{}' at ({:.0f},{:.0f},{:.0f}) sector {}", sweepClass, pMapTable->pInfos[engine->_currentLoadedMapId].name,
            pParty->pos.x, pParty->pos.y, pParty->pos.z, pIndoor && uCurrentlyLoadedLevelType == LEVEL_INDOOR ? pIndoor->GetSector(pParty->pos) : -1);
    std::string rows;
    if (sweepClass == 1)
        rows = sweepUnlistedEventsJson();
    else if (sweepClass == 2)
        rows = "[" + sweepDialogues(game, out + ".progress") + "]";
    else
        rows = "[" + sweepDoorEvents(game, out + ".progress") + "]";
    std::ofstream(out) << fmt::format("{{\"map\": {}, \"class\": {}, \"rows\": {}}}\n", jsonQuote(pMapTable->pInfos[engine->_currentLoadedMapId].name), sweepClass, rows);
    return true;
}
}  // namespace mm8replay
