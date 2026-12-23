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
#include "ScenarioReplay.h"
#include "NavMeshPlanner.h"

namespace mm8replay {

// (epic "the engine is the source of truth"): which house/dungeon name a model
// belongs to, via the same eventId -> EVENT_SpeakInHouse/EVENT_MoveToMap chain used throughout
// this file. A free function (not a per-call-site lambda) so the movement log, the stall
// diagnostic and the situation brief's house resolution all name obstructions identically.
// (P4): factored out of `houseNameForModel` below so a single indoor face (which has no
// wrapping `BSPModel` to iterate - see the OBJECT_Face/`pIndoor` branch of `buildContactGeometry`)
// can resolve its own `eventId` the same way, without duplicating the EVENT_SpeakInHouse/
// EVENT_MoveToMap decode.
std::string houseNameForEventId(uint16_t eventId) {
    if (eventId == 0 || !engine->_localEventMap.hasEvent(eventId))
        return std::string();
    for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
        HouseId houseId = HOUSE_INVALID;
        if (ins.opcode == EVENT_SpeakInHouse)
            houseId = ins.data.house_id;
        else if (ins.opcode == EVENT_MoveToMap)
            houseId = ins.data.move_map_descr.house_id;
        else
            continue;
        // HOUSE_INVALID (0) is a real, valid decode but `houseTable` is only
        // indexed [1, 525] - reading it here crashes.
        if (houseId == HOUSE_INVALID)
            continue;
        if (!houseTable[houseId].name.empty())
            return houseTable[houseId].name;
    }
    return std::string();
}

// The map an EVENT_MoveToMap event leads to, by DISPLAY name ("Dagger Wound Island"), resolved
// off the instruction's own destination file string via `pMapTable`. A dungeon's own exit face
// carries `house_id == HOUSE_INVALID` in MM8's data (only an outdoor entrance names a house), so
// `houseNameForEventId` returns nothing for it - this is the name a player actually reads on the
// engine's own transition prompt, and the one an exit row can be addressed by.
std::string moveToMapDestNameForEventId(uint16_t eventId) {
    if (eventId == 0 || !engine->_localEventMap.hasEvent(eventId))
        return std::string();
    for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
        if (ins.opcode != EVENT_MoveToMap)
            continue;
        for (MapId id : pMapTable->pInfos.indices())
            if (ascii::noCaseEquals(pMapTable->pInfos[id].fileName, ins.str))
                return pMapTable->pInfos[id].name;
    }
    return std::string();
}

std::string houseNameForModel(const BSPModel &model) {
    for (const BLVFace &face : bmodelFaces(model)) {
        std::string name = houseNameForEventId(face.eventId);
        if (!name.empty())
            return name;
    }
    return std::string();
}

EngineMoveProbe engineProbeMove(const Vec3f &from, const Vec3f &toward, float maxDistance, bool jump,
                                bool ignoreActors) {
    EngineMoveProbe result;
    result.position = from;
    bool walking = maxDistance > 0.0f;
    int yaw = walking ? yawToGame(yawToward(from, toward)) : pParty->_viewYaw;
    PartyStepInput input;
    input.forward = walking;
    input.jump = walking && jump;
    input.ignoreActors = ignoreActors;
    // The key is held until the asked distance is covered or the party stops making ground. The frame
    // budget is generous (half the pace of open ground) so a slope the engine quarter-speeds and
    // slides the party on reads as "did not get there", never as "slow".
    int walkTicks = walking ? static_cast<int>(std::ceil(maxDistance / kUnitsPerWalkTick)) * 2 + 1 : 0;
    Vec3f lastPos = from;
    PartyStepResult sim = simulatePartySteps(
        from, yaw, input, walkTicks, kProbeSettleTicks,
        [&](int tick, const Vec3f &pos, bool, const PartyMotionEffects &) {
            if (tick >= walkTicks)
                return true;
            bool covered = planarDistance(from, pos) >= maxDistance;
            bool stalled = tick > 0 && planarDistance(lastPos, pos) < 1.0f;
            lastPos = pos;
            return !(covered || stalled);
        });
    result.noFloor = sim.noFloor;
    if (sim.noFloor) {
        result.blocked = true;
        return result;
    }
    result.position = sim.end;
    result.traveled = sim.planarTravel();
    result.blocked = walking && (result.traveled < maxDistance * 0.5f || sim.leftMap);
    result.airborne = sim.airborne;
    result.fallDamage = sim.effects.fallDamageDistance;
    result.faceEvent = sim.effects.faceEvent;
    result.floorFaceId = sim.floorFaceId;
    result.onWater = sim.onWater;
    result.collidedWith = sim.collidedWith;
    result.collidedAt = sim.collidedAt;
    result.expectedTravelPerTick = sim.expectedTravelPerTick;
    return result;
}

// The flood's own edge test, shared by `computeReachabilityGrid`, `computeStairRun` and
// `sampleTraversabilityField`: one real walk of the edge, in the direction
// the PARTY will travel it, judged by the engine's own outcome (`EngineMoveProbe::passable`).
// The destination cell's floor is where the engine puts a body arriving at the neighbour's height:
// indoors the sector query is z-windowed, so the hint is the neighbour's own height; outdoors the
// search runs downward from the query point, so it starts a party's height above the neighbour - a
// floor further up than that is another storey, not this cell's.
// `travelIsTowardSeed`: the caller floods from the DESTINATION and the party walks each edge back
// toward it (`computeStairRun`), so the walk is simulated the other way round -
// a descent the party could never climb back, or a slope it can only slide down, is judged from the
// side it will actually come from. Left false for a flood seeded at the party.
// Leaving land for water takes the jump a player presses (`walkForward` presses the same key); a
// land-to-water step without it is refused by the engine itself, not by anything here.
// The floor the engine puts under `p`, searching down from `p` itself - so a point in the middle
// of a door face resolves to the floor the door stands on, never to a terrace above it; `p.z` if none.
float floorUnderPoint(const Vec3f &p) {
    bool w = false;
    int f = 0;
    float z = floorLevelDispatch(p, &w, &f);
    return z <= -29999.0f ? p.z : z;
}

// `ignoreActors`: a map-scale flood or a stair run is a fact about the level; whoever stands in the
// way today is the walker's business, not the map's (measured: a couatl beside Backdoor of Abandoned Temple made
// its stair run vanish after the pad ride, and the door's foot point jumped 3400 units across the
// water). The local field keeps actors - it is what the walker routes around them with.
EdgeVerdict probeFloodEdge(const Vec3f &from, const Vec3f &to, float cellSize, float refHeight,
                           bool travelIsTowardSeed, bool ignoreActors) {
    EdgeVerdict v;
    bool indoor = uCurrentlyLoadedLevelType == LEVEL_INDOOR;
    bool onWaterFrom = false, onWaterTo = false;
    int faceFrom = 0;
    floorLevelDispatch(Vec3f{from.x, from.y, refHeight}, &onWaterFrom, &faceFrom);
    float zTo = floorLevelDispatch(Vec3f{to.x, to.y, indoor ? refHeight : refHeight + pParty->height},
                                   &onWaterTo, &v.floorFaceId);
    if (zTo <= -29999.0f)
        return v;
    Vec3f a{from.x, from.y, refHeight};
    if (travelIsTowardSeed) {
        // Flooding away from the seed, the new cell's floor is asked of the engine the same way: walk
        // there from the known cell and take the floor it leaves the party on - and if that walk does
        // not arrive (a wall, a drop off a platform's edge), the cell is not reached from here at all.
        // The placement query alone, hinted a body's height above the known cell, prefers a building's
        // own floor or roof over the ground beside it (measured: Hiss' Hut's stair run wandered 41
        // cells across the hillside, over the hut's own roof, because no cell next to the hut ever read
        // as ground). The walk back up, below, still decides whether the edge is climbable.
        EngineMoveProbe down = engineProbeMove(a, Vec3f{to.x, to.y, zTo}, cellSize, onWaterTo && !onWaterFrom, ignoreActors);
        if (!down.passable())
            return v;
        {
            Vec2f dir{to.x - from.x, to.y - from.y};
            float len = dir.length();
            if (len > 1e-3f)
                dir = dir / len;
            Vec2f moved{down.position.x - from.x, down.position.y - from.y};
            float along = moved.x * dir.x + moved.y * dir.y;
            float lateral = std::abs(moved.x * dir.y - moved.y * dir.x);
            if (along < cellSize - 0.5f * pParty->radius || lateral > std::max(2.0f * pParty->radius, 0.5f * cellSize))
                return v;
        }
        zTo = down.position.z;
        onWaterTo = down.onWater;
        v.floorFaceId = down.floorFaceId;
    }
    v.height = zTo;
    v.onWater = onWaterTo;
    Vec3f b{to.x, to.y, zTo};
    bool jump = travelIsTowardSeed ? (onWaterFrom && !onWaterTo) : (onWaterTo && !onWaterFrom);
    // The walk itself, in the direction the party will travel it.
    Vec3f walkFrom = travelIsTowardSeed ? b : a;
    Vec3f walkTo = travelIsTowardSeed ? a : b;
    v.probe = engineProbeMove(walkFrom, walkTo, cellSize, jump, ignoreActors);
    if (!v.probe.passable() || eventIsSameMapTeleport(v.probe.faceEvent))
        return v;
    // ...and the walk has to have gone THROUGH the destination: at least the edge's length along it
    // (the key is released on the frame that crosses the distance, so it overshoots by up to a frame -
    // a 75-unit stair cell is passed by a 78-unit frame every time) and no wider than the party's own
    // body off the line. A party deflected along a wall covers the distance but not the line.
    const Vec3f &start = walkFrom;
    const Vec3f &dest = walkTo;
    {
        Vec2f dir{dest.x - start.x, dest.y - start.y};
        float len = dir.length();
        if (len > 1e-3f)
            dir = dir / len;
        Vec2f moved{v.probe.position.x - start.x, v.probe.position.y - start.y};
        float along = moved.x * dir.x + moved.y * dir.y;
        float lateral = std::abs(moved.x * dir.y - moved.y * dir.x);
        // ...no wider than the party's own body off the line, or half the cell for a coarse edge,
        // whose band is as wide as the cell (a walk that slides round a hut and still crosses the
        // band has crossed the edge - measured in Ravenshore's town, where the drift round a house
        // was 153 units and every 500-unit edge from the Guild Caravans' foot read blocked).
        if (along < cellSize - 0.5f * pParty->radius || lateral > std::max(2.0f * pParty->radius, 0.5f * cellSize))
            return v;
    }
    float residual = planarDistance(v.probe.position, dest);
    // Walked toward the seed, the destination is a cell whose height the flood already KNOWS, and
    // the party has to end at that height: a party walking toward a platform's edge covers the
    // distance along the ground beside it and would read "passable" by distance alone (measured:
    // the Abandoned Temple's stair run dropped 1152 units from its platform straight to the ground
    // that way, and the foot point landed under the platform). The last stretch may be a slope, so
    // the engine's own close-to-ground step (32, `ODM_ProcessPartyActions`) plus the residual is
    // allowed - a rise steeper than 1:1 over it is a wall the party stopped under. Walked outward,
    // the destination's height is simply where the engine left the party.
    if (travelIsTowardSeed && std::abs(v.probe.position.z - dest.z) > 32.0f + residual)
        return v;
    v.blocked = false;
    if (!travelIsTowardSeed) {
        v.height = v.probe.position.z;
        v.onWater = v.probe.onWater;
        v.floorFaceId = v.probe.floorFaceId;
    }
    return v;
}

// `blockWater` is a GAME rule layered on the physics above, not a physics one: a party that cannot
// survive water must not plan a swim (`computeReachabilityGrid`), and a house's own foot point is
// never on water (`computeStairRun`).
bool floodEdgeBlocked(const Vec3f &from, const Vec3f &to, float cellSize, float refHeight, float *outHeight,
                      bool blockWater, bool *outOnWater, int *outFloorFaceId,
                      bool travelIsTowardSeed) {
    EdgeVerdict v = probeFloodEdge(from, to, cellSize, refHeight, travelIsTowardSeed, /*ignoreActors=*/true);
    if (v.blocked)
        return true;
    *outHeight = v.height;
    if (outOnWater)
        *outOnWater = v.onWater;
    if (outFloorFaceId)
        *outFloorFaceId = v.floorFaceId;
    return blockWater && v.onWater;
}

// `travelIsTowardSeed`: the caller floods from the DESTINATION and the party walks the resulting
// path back toward that seed. Left false for a flood seeded at the party, where the flood
// direction and the direction of travel already agree.
ReachabilityGrid computeReachabilityGrid(const Vec3f &start, std::vector<int> *outParent,
                                          bool avoidPads, bool blockWater,
                                          bool travelIsTowardSeed) {
    // made water a swim cost rather than a wall, which is right about the ENGINE: the
    // party really can swim. It is wrong about the GAME for a party with no protection from it -
    // MM8 takes 10% of each character's max HP every 128 ticks in water
    // (`_494035_timed_effects__water_walking_damage__etc`), so a 16000-unit crossing is a funeral,
    // not a route. `reachable_on_foot` is answered from this flood, so it has to know the
    // difference or the card promises places the party cannot come back from (idol-run 2026-09-08).
    blockWater = blockWater || !partyCanSurviveWater();
    constexpr float kCell = 500.0f;
    constexpr int kSpan = 90;  // matches walkRoute's own kMaxSpan - 45000 units each way
    int n = 2 * kSpan + 1;

    ReachabilityGrid grid;
    grid.mid = start;
    grid.span = kSpan;
    grid.cell = kCell;
    grid.height.assign(n * n, -1e9f);
    grid.seen.assign(n * n, 0);
    grid.onWater.assign(n * n, 0);
    grid.swimUnits.assign(n * n, 0.0f);
    if (outParent)
        outParent->assign(n * n, -1);

    auto cellPos = [&](int i, int j) {
        return Vec3f{grid.mid.x + (i - kSpan) * kCell, grid.mid.y + (j - kSpan) * kCell, grid.mid.z};
    };

    int si = grid.index(start.x, start.y);
    // The seed's height is the floor under it - a door's centroid sits in the middle of its face,
    // a party's height above the floor, and the first edge is judged against the seed's height.
    grid.height[si] = floorUnderPoint(start);
    grid.seen[si] = 1;
    std::deque<int> queue;
    queue.push_back(si);
    while (!queue.empty()) {
        int cur = queue.front();
        queue.pop_front();
        int ci = cur / n, cj = cur % n;
        for (int di = -1; di <= 1; di++) {
            for (int dj = -1; dj <= 1; dj++) {
                if (!di && !dj)
                    continue;
                int ni = ci + di, nj = cj + dj;
                if (ni < 0 || nj < 0 || ni >= n || nj >= n)
                    continue;
                int next = ni * n + nj;
                if (grid.seen[next])
                    continue;
                Vec3f from = cellPos(ci, cj);
                from.z = grid.height[cur];
                Vec3f p = cellPos(ni, nj);
                if (avoidPads) {
                    bool onPad = false;
                    for (const PadBox &b : teleporterPadBoxes())
                        if (p.x >= b.x0 - kCell / 2 && p.x <= b.x1 + kCell / 2 &&
                            p.y >= b.y0 - kCell / 2 && p.y <= b.y1 + kCell / 2) {
                            onPad = true;
                            break;
                        }
                    if (onPad)
                        continue;
                }
                // (D22): `blockWater=false` - the engine's own collision is still a real
                // block (walls/impassable slope), but a water edge is now a SWIM cost, not a
                // refusal - see `floodEdgeBlocked`'s own header comment. `computeStairRun` (the
                // other caller) keeps the old block via its default argument.
                float h = 0.0f;
                bool onWater = false;
                if (floodEdgeBlocked(from, p, kCell, grid.height[cur], &h, blockWater, &onWater,
                                     /*outFloorFaceId=*/nullptr, travelIsTowardSeed))
                    continue;
                grid.height[next] = h;
                grid.seen[next] = 1;
                grid.onWater[next] = onWater ? 1 : 0;
                grid.swimUnits[next] = grid.swimUnits[cur] + (onWater ? kCell : 0.0f);
                if (outParent)
                    (*outParent)[next] = cur;
                queue.push_back(next);
            }
        }
    }
    return grid;
}

// Every teleporter pad footprint on the current outdoor map (idol-run 2026-09-08). A pad is a hazard for any
// route that is not aiming at it: walking over one moves the party kilometres away, which is how a
// party heading for the temple door kept being sent home from the dock, round after round. The
// flood below treats these cells as blocked unless the goal itself is on one - the same thing a
// player does, walking around the plate they do not want to use.
const std::vector<PadBox> &teleporterPadBoxes() {
    static MapId cachedMap = MAP_INVALID;
    static std::vector<PadBox> boxes;
    if (cachedMap == engine->_currentLoadedMapId)
        return boxes;
    cachedMap = engine->_currentLoadedMapId;
    boxes.clear();
    if (!pOutdoor || uCurrentlyLoadedLevelType != LEVEL_OUTDOOR)
        return boxes;
    for (const BSPModel &model : pOutdoor->pBModels) {
        for (const BLVFace &face : bmodelFaces(model)) {
            if (!face.Pressure_Plate() || face.eventId == 0 || face.vertexIds.empty())
                continue;
            PadBox b{1e30f, -1e30f, 1e30f, -1e30f};
            b.eventId = static_cast<int>(face.eventId);
            for (int vid : face.vertexIds) {
                const Vec3f &v = pOutdoor->vertices[vid];
                b.x0 = std::min(b.x0, v.x); b.x1 = std::max(b.x1, v.x);
                b.y0 = std::min(b.y0, v.y); b.y1 = std::max(b.y1, v.y);
            }
            boxes.push_back(b);
        }
    }
    return boxes;
}

// A 500-unit cell key - the map flood's own cell size - shared by the island-component labels and
// the pad-landing history below.
std::pair<int, int> routeCellKey(const Vec3f &p) {
    return {static_cast<int>(std::lround(p.x / 500.0f)), static_cast<int>(std::lround(p.y / 500.0f))};
}

// steward 2026-09-11: the memory is one WALK's, not the run's. In a serve session the process lives
// through the whole quest, and cells refused on the way OUT (the Windling's shore) stayed refused on
// the way HOME days later: the flood from pad 471 could not reach the dock the party stood on and
// "40 walks did not get there" while the scripted replay - a fresh process per step - walked it.
void forgetRouteRefusals() {
    navmesh::forgetRefusals();
    // ...and the island components with them: labelled from wherever the party stood when first
    // asked, and a serve session asks once per quest. A fresh process (the scripted proof) labels
    // from the party's own spot every step - the walk home from the dock found "no route" in the
    // session and a pad ride in the replay, same binary, same spot. One go-to = one labelling from
    // here; the floods cost well under a second.
    g_componentMapId = MAP_INVALID;
}

// Can this party be in water at all? MM8 answers precisely, in
// `_494035_timed_effects__water_walking_damage__etc` (Engine.cpp): while `PARTY_FLAG_WATER_DAMAGE`
// is set, EVERY 128 ticks each character takes 10% of their max HP ("You are drowning!") unless
// they wear Hareck's Leather, an item enchanted with water walking, carry the Water Walk buff, or
// have an underwater suit equipped. Ten ticks of that kills a full-health party.
//
// So swimming is not a route - it is a way to die slowly (founder, 2026-09-08: on the Dagger Wound
// Islands the party is meant to move between islands through the portals, and cannot have Water
// Walk this early). The harness only ever got away with it because our own measurement runs make
// the party invulnerable (`no_damage`, D7), which hid the cost from the router. The
// router must answer the same question the game does, not the question our fixture asks
// (idol-run 2026-09-08).
// The engine's own answer to "is the party in water RIGHT NOW, taking damage for it" - the same
// flag `_494035_timed_effects__water_walking_damage__etc` reads before it starts draining HP
// (idol-run 2026-09-08). Planning refuses to route through water for a party that drowns; this is the other
// half, for the walker: a leg that has waded in stops there and says so, instead of paddling on
// while our invulnerable fixture quietly absorbs what would kill a real party.
bool partyIsDrowning() {
    return (pParty->uFlags & PARTY_FLAG_WATER_DAMAGE) && !partyCanSurviveWater();
}

std::vector<int64_t> damageTotals(int64_t Character::*field) {
    std::vector<int64_t> totals;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        totals.push_back(pParty->pCharacters[i].*field);
    return totals;
}

std::string damageSince(const std::vector<int64_t> &before, int64_t Character::*field) {
    std::string lost;
    for (int i = 0; i < static_cast<int>(before.size()) && i < pParty->activeCharacterCount(); i++) {
        const int64_t now = pParty->pCharacters[i].*field;
        if (now > before[i])
            lost += fmt::format("{}{} -{}", lost.empty() ? "" : ", ", pParty->pCharacters[i].name, now - before[i]);
    }
    return lost;
}

bool partyCanSurviveWater() {
    // the Water Walk PARTY buff walks everyone on the water. Live per call, so an expired buff drowns again.
    if (pParty->WaterWalkActive())
        return true;
    bool anyone = false;
    // bounded to activeCharacterCount(), not raw pCharacters (grown to 5) - the
    // 5th slot is an unrecruited placeholder that's never actually in the party (CanAct() defaults
    // to true on it since nothing ever sets a condition on it, so the "already down" skip above
    // never catches it either), and it was never covered by any water-walk grant loop that iterates
    // the real party the same way, so scanning it here could report a route unsafe (or, depending on
    // that grant's own bound, safe) for a slot nobody is actually swimming with.
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        Character &character = pParty->pCharacters[i];
        if (!character.CanAct() && character.GetHealth() <= 0)
            continue;  // already down - not what makes a route viable
        anyone = true;
        if (character.wearsItem(ITEM_RELIC_HARECKS_LEATHER) ||
            character.wearsEnchantedItem(ITEM_ENCHANTMENT_OF_WATER_WALKING) ||
            character.pCharacterBuffs[CHARACTER_BUFF_WATER_WALK].Active() ||
            character.hasUnderwaterSuitEquipped())
            continue;
        return false;  // this one drowns, so the party does not go that way
    }
    return anyone;
}

bool padScriptOpens(int eventId, std::string_view ownFileName) {
    const std::vector<EvtInstruction> &code = engine->_localEventMap.function(eventId);
    auto indexOfStep = [&](int step) {
        return static_cast<size_t>(std::find_if(code.begin(), code.end(), [step](const EvtInstruction &ir) { return ir.step == step; }) - code.begin());
    };
    size_t pc = 0;
    for (size_t executed = 0; pc < code.size() && executed < code.size(); executed++) {
        const EvtInstruction &ir = code[pc];
        if (ir.opcode == EVENT_MoveToMap && isSameMapMoveToMapDest(ir.str, ownFileName))
            return true;
        if (ir.opcode == EVENT_Exit)
            return false;
        if (ir.opcode == EVENT_Jmp) {
            pc = indexOfStep(ir.target_step);
            continue;
        }
        bool taken = false;
        if (ir.opcode == EVENT_Compare) {
            for (int i = 0; i < pParty->activeCharacterCount() && !taken; i++)
                taken = compareEvtVariable(pParty->pCharacters[i], ir.data.variable_descr.type, ir.data.variable_descr.value);
        }
        pc = taken ? indexOfStep(ir.target_step) : pc + 1;
    }
    return false;
}

std::vector<PadLink> padLinks() {
    std::vector<PadLink> links;
    if (!pOutdoor || uCurrentlyLoadedLevelType != LEVEL_OUTDOOR)
        return links;
    std::string ownFileName = ascii::toLower(pMapTable->pInfos[engine->_currentLoadedMapId].fileName);
    std::map<int, std::vector<Vec3f>> facesByEvent;
    for (const BSPModel &model : pOutdoor->pBModels) {
        for (const BLVFace &face : bmodelFaces(model)) {
            if (!face.Pressure_Plate() || face.eventId == 0)
                continue;
            Vec3f sum{};
            for (int vid : face.vertexIds)
                sum += pOutdoor->vertices[vid];
            facesByEvent[static_cast<int>(face.eventId)].push_back(
                face.vertexIds.empty() ? model.position : sum / static_cast<float>(face.vertexIds.size()));
        }
    }
    for (const auto &[eventId, positions] : facesByEvent) {
        if (!engine->_localEventMap.hasEvent(eventId))
            continue;
        PadLink link;
        link.eventId = eventId;
        const EvtInstruction *guardIns = nullptr;
        bool sameMapMove = false;
        for (const EvtInstruction &ir : engine->_localEventMap.function(eventId)) {
            if (ir.opcode == EVENT_Compare && guardIns == nullptr)
                guardIns = &ir;
            if (ir.opcode == EVENT_MoveToMap && isSameMapMoveToMapDest(ir.str, ownFileName)) {
                sameMapMove = true;
                link.landing = Vec3f{static_cast<float>(ir.data.move_map_descr.x),
                                     static_cast<float>(ir.data.move_map_descr.y),
                                     static_cast<float>(ir.data.move_map_descr.z)};
                break;
            }
        }
        if (!sameMapMove)
            continue;
        for (const Vec3f &p : positions)
            link.plate += p;
        link.plate /= static_cast<float>(positions.size());
        link.faces = positions;
        link.open = padScriptOpens(eventId, ownFileName);
        if (guardIns)
            link.gate = guardIns->toString(EVT_SOURCE_MAP);
        links.push_back(link);
    }
    return links;
}

void buildMapComponents() {
    bool dryOnly = !partyCanSurviveWater();
    if (g_componentMapId == engine->_currentLoadedMapId && g_componentDryOnly == dryOnly)
        return;
    g_componentLabel.clear();
    g_componentMapId = engine->_currentLoadedMapId;
    g_componentDryOnly = dryOnly;

    std::vector<Vec3f> seeds{pParty->pos};
    for (const PadLink &link : padLinks()) {
        seeds.push_back(link.plate);
        seeds.push_back(link.landing);
    }
    int nextId = 0;
    auto start = std::chrono::steady_clock::now();
    for (const Vec3f &seed : seeds) {
        if (g_componentLabel.count(routeCellKey(seed)))
            continue;
        ReachabilityGrid grid = computeReachabilityGrid(seed);
        int n = 2 * grid.span + 1;
        int id = nextId++;
        int cells = 0;
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                if (!grid.seen[i * n + j])
                    continue;
                std::pair<int, int> key{
                    static_cast<int>(std::lround((grid.mid.x + (i - grid.span) * grid.cell) / 500.0f)),
                    static_cast<int>(std::lround((grid.mid.y + (j - grid.span) * grid.cell) / 500.0f))};
                if (g_componentLabel.emplace(key, id).second)
                    cells++;
            }
        }
        if (cells == 0)
            nextId--;  // the seed itself was unwalkable - no component to name
    }
    MM_INFO("[ScenarioReplay] map components: {} component(s) over {} cell(s), dry_only={}, {:.0f}ms",
                 nextId, g_componentLabel.size(), dryOnly,
                 std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
}

// Which component a point sits in, or -1. Checks the point's own cell first, then its neighbours -
// a pad landing routinely drops the party a few dozen units off the cell the script names.
int componentAt(const Vec3f &p) {
    buildMapComponents();
    std::pair<int, int> key = routeCellKey(p);
    for (int dx = -1; dx <= 1; dx++) {
        for (int dy = -1; dy <= 1; dy++) {
            auto it = g_componentLabel.find({key.first + dx, key.second + dy});
            if (it != g_componentLabel.end())
                return it->second;
        }
    }
    // A place none of the seeds' floods ever covered - a beach the party wandered onto, say
    // (measured: it got stuck on one at (2419,-6045) and the planner had nothing to say, because
    // "unknown component" reads the same as "no pads from here"). Label it now, from here, rather
    // than answering -1 forever (idol-run 2026-09-08).
    ReachabilityGrid grid = computeReachabilityGrid(p);
    int n = 2 * grid.span + 1;
    int id = -1;
    int cells = 0;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            if (!grid.seen[i * n + j])
                continue;
            std::pair<int, int> cellKey{
                static_cast<int>(std::lround((grid.mid.x + (i - grid.span) * grid.cell) / 500.0f)),
                static_cast<int>(std::lround((grid.mid.y + (j - grid.span) * grid.cell) / 500.0f))};
            auto existing = g_componentLabel.find(cellKey);
            if (existing != g_componentLabel.end()) {
                id = existing->second;  // this patch of ground is part of a component we already know
                continue;
            }
            if (id < 0) {
                int maxId = -1;
                for (const auto &[k, v] : g_componentLabel)
                    maxId = std::max(maxId, v);
                id = maxId + 1;
            }
            g_componentLabel.emplace(cellKey, id);
            cells++;
        }
    }
    if (cells > 0 || id >= 0)
        MM_INFO("[ScenarioReplay] map components: labelled {} new cell(s) around ({:.0f},{:.0f}) as "
                     "component {}", cells, p.x, p.y, id);
    return id;
}

void noteLandedAt(const Vec3f &pos) {
    if (g_padLandingHistoryMapId != engine->_currentLoadedMapId) {
        g_padLandingHistory.clear();
        g_padLandingHistoryMapId = engine->_currentLoadedMapId;
    }
    g_padLandingHistory.insert(g_padLandingHistory.begin(), routeCellKey(pos));
    if (g_padLandingHistory.size() > 3)
        g_padLandingHistory.pop_back();
}

std::vector<int> planPadRoute(const Vec3f &from, const Vec3f &goal) {
    int fromComp = componentAt(from);
    int goalComp = componentAt(goal);
    if (fromComp < 0 || goalComp < 0 || fromComp == goalComp)
        return {};  // same island (just walk), or somewhere the labelling never reached

    std::vector<PadLink> links = padLinks();
    // a point off the walk mesh (The Windling's door and pier on Dagger Wound) labels a patch of its own that no pad
    // stands on or lands on. As the goal, no chain reached it and the walk swam for it; as the start, no pad was found and the walk
    // stepped off the pier into the sea. For the player's party the search also starts from the open pads within a walk of the
    // party, and when no chain reaches the goal's patch it rides to the landing nearest the goal (under half the party's
    // distance) and walks the rest. Every other party keeps the old search: quest cards were proven with it.
    float nearestLanding = planarDistance(from, goal) * 0.5f;
    std::vector<int> nearestChain;
    auto search = [&](int startComp) -> std::vector<int> {
        struct Node { int comp; std::vector<int> chain; };
        std::vector<Node> frontier{{startComp, {}}};
        std::set<int> visited{startComp};
        for (int depth = 0; depth < 4 && !frontier.empty(); depth++) {
            std::vector<Node> next;
            for (const Node &node : frontier) {
                for (const PadLink &link : links) {
                    if (!link.open || componentAt(link.plate) != node.comp)
                        continue;
                    int landingComp = componentAt(link.landing);
                    if (landingComp < 0 || visited.count(landingComp))
                        continue;
                    std::vector<int> chain = node.chain;
                    chain.push_back(link.eventId);
                    if (landingComp == goalComp)
                        return chain;
                    if (float d = planarDistance(link.landing, goal); d < nearestLanding) {
                        nearestLanding = d;
                        nearestChain = chain;
                    }
                    visited.insert(landingComp);
                    next.push_back({landingComp, chain});
                }
            }
            frontier = next;
        }
        return {};
    };
    if (std::vector<int> chain = search(fromComp); !chain.empty())
        return chain;
    if (!playersParty())
        return {};
    constexpr float kPadWalkReach = 6000.0f;
    std::vector<std::pair<float, int>> nearPlates;
    for (const PadLink &link : links)
        if (link.open && componentAt(link.plate) != fromComp && planarDistance(link.plate, from) < kPadWalkReach)
            nearPlates.push_back({planarDistance(link.plate, from), componentAt(link.plate)});
    std::ranges::sort(nearPlates);
    for (const auto &[dist, comp] : nearPlates) {
        if (comp < 0 || comp == goalComp)
            continue;
        if (std::vector<int> chain = search(comp); !chain.empty()) {
            MM_INFO("[ScenarioReplay] pad route: the party's patch has no pad; starting from a pad {:.0f} units away", dist);
            return chain;
        }
    }
    if (!nearestChain.empty()) {
        MM_INFO("[ScenarioReplay] pad route: no pad lands where the goal ({:.0f},{:.0f}) is; riding to the landing {:.0f} units from it",
                goal.x, goal.y, nearestLanding);
        return nearestChain;
    }
    return {};
}

// `ignoreHostileActors`/`probeCountOut` (epic C12): both default to the
// original behaviour (false / nullptr) so every pre-existing call site is unaffected. `ignoreHostileActors` is C12's own founder-mandated carve
// out - "hostile NOT auto-avoided, that is the model's call" - so a route consumer can plan THROUGH
// a hostile actor's own collision cylinder as if it weren't there, while a non-hostile one still
// blocks normally (the "soft obstacle at plan time" the ticket asks for). `probeCountOut`
// accumulates the real `engineProbeMove` call count so a caller can report planning cost (probes,
// not just milliseconds) without this function needing to know why the caller wants it.
// (epic D4): every pre-existing call site of this field is outdoor-only (the
// long-range/stair-run legs in `execWalkTo`'s own comments say so explicitly), so this floor query
// was always `ODM_GetFloorLevel` - genuinely outdoor-only (BSPModel-backed, Outdoor.cpp), never
// dispatched by level type the way `engineProbeMove` already is. This ticket is the field's first
// INDOOR caller (the switchback-stair leg below); reusing `ODM_GetFloorLevel` unconditionally there
// would silently query outdoor terrain height for indoor (x, y) coordinates, corrupting every
// cell's `floorZ` (and, since `floorZ` seeds the NEXT probe's own z, every subsequent
// `engineProbeMove` call downstream of it too). `BLV_GetFloorLevel` is the real indoor
// counterpart (Indoor.cpp) - same "use the engine's own per-mode function, never a re-derived one"
// rule this whole file already follows for collision, extended here to floor height.
float floorLevelDispatch(const Vec3f &posRaw, bool *onWater, int *faceId) {
    Vec3f pos = offTileCorner(posRaw);  // a flood cell centre can sit exactly on a tile corner - see PartyStep.h
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        *onWater = false;  // indoor floors are never water - the engine has no indoor-water concept here
        int sectorId = pIndoor->GetSector(pos);
        if (sectorId == 0) {
            *faceId = -1;
            return -30000.0f;  // `BLV_GetFloorLevel`'s own "no floor face found here" sentinel
        }
        return BLV_GetFloorLevel(pos, sectorId, faceId);
    }
    return ODM_GetFloorLevel(pos, onWater, faceId);
}

TraversabilityField sampleTraversabilityField(const Vec3f &center, int halfSpanCells, float cellSize,
                                              bool ignoreHostileActors, int *probeCountOut) {
    std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();

    TraversabilityField field;
    field.center = center;
    field.halfSpan = halfSpanCells;
    field.cell = cellSize;
    field.map = pMapTable->pInfos[engine->_currentLoadedMapId].name;
    int n = field.n();
    field.cells.assign(static_cast<size_t>(n) * n, TraversabilityCell{});

    auto cellPos = [&](int i, int j) {
        return Vec3f{center.x + (i - halfSpanCells) * cellSize, center.y + (j - halfSpanCells) * cellSize, center.z};
    };
    auto inBounds = [&](int i, int j) { return i >= 0 && j >= 0 && i < n && j < n; };
    auto dist3D = [](const Vec3f &a, const Vec3f &b) {
        float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    };
    int ci0 = halfSpanCells, cj0 = halfSpanCells;  // the party's own cell, the flood's seed
    if (!inBounds(ci0, cj0))
        return field;  // defensive; halfSpanCells >= 1 always keeps this in-bounds

    {
        bool onWater = false;
        int faceId = 0;
        float h = floorLevelDispatch(center, &onWater, &faceId);
        TraversabilityCell &seedCell = field.cells[field.index(ci0, cj0)];
        seedCell.seen = true;
        seedCell.floorZ = h;
        seedCell.onWater = onWater;
    }

    std::deque<int> queue;
    queue.push_back(field.index(ci0, cj0));
    while (!queue.empty()) {
        int cur = queue.front();
        queue.pop_front();
        int ci = cur / n, cj = cur % n;
        TraversabilityCell &curCell = field.cells[cur];
        Vec3f fromXY = cellPos(ci, cj);
        Vec3f from{fromXY.x, fromXY.y, curCell.floorZ};

        // Does the party's body fit here: a cell the flood WALKED INTO is stood on by construction -
        // the edge that reached it ended with the party settled there. Only the seed, where nothing
        // walked, is asked of the engine's own settle-in-place. (A stationary settle on a sloped
        // floor reads as a push, and every cell of Smuggler's Cove's exit ramp was "unfit" that way -
        // the field's A* then never climbed out of the pool.)
        if (cur == field.index(ci0, cj0)) {
            EngineMoveProbe stationary = engineProbeMove(from, from, 0.0f);
            if (probeCountOut)
                (*probeCountOut)++;
            curCell.bodyFits = !stationary.noFloor && planarDistance(from, stationary.position) < 1.0f;
        }

        for (int dir = 0; dir < 8; dir++) {
            int ni = ci + kTraversalDi[dir], nj = cj + kTraversalDj[dir];
            if (!inBounds(ni, nj))
                continue;
            Vec3f to = cellPos(ni, nj);
            EdgeVerdict edge = probeFloodEdge(from, to, cellSize, curCell.floorZ);
            if (probeCountOut)
                (*probeCountOut)++;
            bool blocked = edge.blocked;
            // (C12): a step refused SOLELY by a hostile actor's own body is planned through -
            // whether to fight, flee or route round it is the model's own next decision, not the router's.
            if (blocked && ignoreHostileActors && edge.probe.blocked && !edge.probe.airborne &&
                edge.probe.fallDamage == 0 && edge.probe.collidedWith.type() == OBJECT_Actor) {
                int id = edge.probe.collidedWith.id();
                if (id >= 0 && static_cast<size_t>(id) < pActors.size() &&
                    pActors[id].GetActorsRelation(nullptr) != HOSTILITY_FRIENDLY)
                    blocked = false;
            }
            curCell.steppable[dir] = !blocked;
            curCell.steppableBlocker[dir] = edge.probe.collidedWith;
            float h = edge.height;
            bool onWaterDest = edge.onWater;

            int next = field.index(ni, nj);
            if (!curCell.steppable[dir] || field.cells[next].seen)
                continue;

            TraversabilityCell &nextCell = field.cells[next];
            nextCell.seen = true;
            nextCell.bodyFits = true;  // reached by a walk that ended standing here
            nextCell.floorZ = h;
            // (D23): was hardcoded false - a leftover from when `floorOk` refused every
            // `onWater` edge outright, so a water cell could never become `seen` in the first
            // place. Now that a water edge is steppable, record the real value (re-derived below,
            // `onWaterDest`, since `onWater` above is scoped inside the `if (!blocked)` block) so
            // `planFieldRoute` and the artifact dump can see which cells are water, same as
            // `ReachabilityGrid::onWater` (D22).
            nextCell.onWater = onWaterDest;
            nextCell.swimUnits = curCell.swimUnits + (onWaterDest ? cellSize : 0.0f);
            queue.push_back(next);
        }
    }

    field.sampleMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return field;
}

std::vector<CorridorActor> computeCorridor(const Vec3f &from, const Vec3f &to) {
    std::vector<CorridorActor> result;
    Vec3f delta = to - from;
    delta.z = 0.0f;
    float len = delta.length();
    if (len < 1.0f)
        return result;  // degenerate (already at the destination) - nothing to project onto
    Vec3f dir = delta / len;
    Vec3f perp{-dir.y, dir.x, 0.0f};  // 90-degree rotation of `dir`, defines the "left" side below

    for (Actor &actor : pActors) {
        if (actor.IsNotAlive())
            continue;
        Vec3f rel = actor.pos - from;
        rel.z = 0.0f;
        float along = dot(rel, dir);
        // A small margin behind `from`/beyond `to` - an actor a step off either end of the leg is
        // still worth reporting a beat early/late, unlike own physically-touching-blocker
        // scope.
        if (along < -50.0f || along > len + 50.0f)
            continue;
        float offset = dot(rel, perp);
        if (std::fabs(offset) > kCorridorHalfWidth)
            continue;

        CorridorActor c;
        c.index = actor.id;
        // `IndexedArray::operator[]` (`pMonsterStats->infos`) does no bounds check of its
        // own (a thin `std::array` wrapper, UB out of range in release) - `!= MONSTER_INVALID` alone
        // is not enough for an actor list that can be reconstructed from a snapshot with a
        // garbage/never-set `monsterId` (measured live:
        // `ScenarioReplayFailTraceSurvivesStaleTrackedActorIndoors`'s own deliberately-degenerate
        // fixture actor crashed `computeCorridor`, the first caller to walk `pActors` from inside
        // this exact fail-trace path - original call sites never ran here before this
        // ticket wired `computeCorridor` into `navEngineRoute`).
        std::string rawName = actor.monsterId != MONSTER_INVALID && actor.monsterId >= MONSTER_FIRST &&
                                       actor.monsterId <= MONSTER_LAST
                                   ? pMonsterStats->infos[actor.monsterId].internalName
                                   : "?";
        c.name = fmt::format("{} #{}", rawName, actor.id);
        c.hostile = actor.GetActorsRelation(nullptr) != HOSTILITY_FRIENDLY;
        c.distAlong = along;
        c.side = offset >= 0.0f ? "left" : "right";
        c.offset = std::fabs(offset);
        c.x = actor.pos.x;
        c.y = actor.pos.y;

        Vec3f velXY = actor.velocity;
        velXY.z = 0.0f;
        float speed = velXY.length();
        c.moving = speed > kCorridorMovingThreshold;
        if (!c.moving) {
            // No real direction to report - "along" is the closest of the three enum values to
            // "not meaningfully approaching or receding from the line", not a claim of motion.
            c.headingRelPath = "along";
        } else {
            Vec3f velN = velXY / speed;
            float lateral = dot(velN, perp);
            float alongComp = dot(velN, dir);
            if (std::fabs(lateral) > std::fabs(alongComp)) {
                // Moving mostly PERPENDICULAR to the path: same sign as its own current offset
                // means it's moving further from the line (away); opposite sign means it's closing
                // the gap toward the line (toward) - both read off live velocity, never predicted.
                bool sameSignAsOffset = (lateral >= 0.0f) == (offset >= 0.0f);
                c.headingRelPath = sameSignAsOffset ? "away" : "toward";
            } else {
                c.headingRelPath = "along";  // moving mostly parallel to the path either direction
            }
        }
        result.push_back(c);
    }

    std::sort(result.begin(), result.end(),
              [](const CorridorActor &l, const CorridorActor &r) { return l.distAlong < r.distAlong; });
    if (result.size() > static_cast<size_t>(kCorridorCap))
        result.resize(kCorridorCap);
    return result;
}

// A spot the party can actually occupy next to `pos` (a chest, a button): eight compass
// candidates on a 300-unit ring, kept only if the engine's own stationary body-fit probe says a
// party fits there, nearest to the party first; `pos` itself when nothing on the ring fits. The
// card's `chests[].stand_at` and `go-to chest N` read the SAME spot (idol-run 2026-09-08: the model
// walked at the safe's own coordinates round after round - there is no standing room inside
// furniture).
// (W-WW): `facing` is the outward normal of the face `pos` is the centre of (a door, a button). A wall face is
// stood in front of - the nearest-to-the-party ring spot can be BEHIND it, inside the building's footprint, where the body
// fits but no route leads (P09: the Uplifted Library door, ev503, a south-facing wall; the spot picked was 300 u inside,
// `no-route` 40/40). Only the spots on the front side are considered; none fits -> the unfiltered ring, as before.
Vec3f standingSpotNear(const Vec3f &pos, const Vec3f *facing) {
    constexpr float kRing = 300.0f;
    static constexpr float kDirs[8][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1},
                                           {0.7f, 0.7f}, {-0.7f, 0.7f}, {0.7f, -0.7f}, {-0.7f, -0.7f}};
    const bool wallFace = facing && std::hypot(facing->x, facing->y) > 0.5f;  // a floor/ceiling plate has no front side
    Vec3f standAt = pos, frontAt = pos;
    float best = 1e30f, frontBest = 1e30f;
    for (const auto &d : kDirs) {
        Vec3f cand{pos.x + d[0] * kRing, pos.y + d[1] * kRing, pos.z};
        // The engine's own stationary body-fit probe, straight - `sampleTraversabilityField`'s BFS
        // flood (N5) never explored past this ring candidate's own seed cell anyway, so
        // the flood was pure overhead for a single-point check.
        bool onWater = false;
        int faceId = 0;
        float floorZ = floorLevelDispatch(cand, &onWater, &faceId);
        Vec3f settled{cand.x, cand.y, floorZ};
        EngineMoveProbe stationary = engineProbeMove(settled, settled, 0.0f);
        bool bodyFits = !stationary.noFloor && planarDistance(settled, stationary.position) < 1.0f;
        if (!bodyFits)
            continue;
        float dist = planarDistance(cand, pParty->pos);
        if (dist < best) {
            best = dist;
            standAt = settled;
        }
        // A front spot is taken only if the planner can reach it: a face's stored normal is not always the walkable side
        // (a secret door's can point into the hidden room), and a spot nobody can route to is worse than the old pick.
        if (wallFace && d[0] * facing->x + d[1] * facing->y > 0.1f && dist < frontBest &&
            navmesh::findPathSwimming(pParty->pos, settled).found) {
            frontBest = dist;
            frontAt = settled;
        }
    }
    return frontBest < 1e30f ? frontAt : standAt;
}

ContactGeometry buildContactGeometry(Pid pid) {
    ContactGeometry g;
    if (!pid)
        return g;
    // dispatch on `uCurrentlyLoadedLevelType`, NOT `pOutdoor`'s nullity - `pOutdoor` is
    // allocated ONCE at `Engine::Initialize` and NEVER reset to null on a map transition either way
    // (only its own CONTENTS empty out via `Release()`; see `engineProbeMove`'s own comment on this
    // exact bug class, fix there). The stale claim below that "pOutdoor is always null
    // indoors" was never true, which made this outdoor branch ALWAYS win over the indoor sibling
    // below for every indoor face collision - decoding a plain indoor face id as a bit-packed
    // outdoor model/face id (measured live: an indoor collision on face id 2377 misdecoded as
    // "face#9 of model#37", with an out-of-bounds/empty vertices/normal/extent read - `model#37`'s
    // own `faces` array on the OUTDOOR map has no index 9 worth reading).
    if (pid.type() == OBJECT_Face && uCurrentlyLoadedLevelType != LEVEL_INDOOR) {
        // Outdoor face pids index OutdoorLocation::faces, each BSP model owns a contiguous run of them.
        int modelId = -1, faceId = -1;
        for (size_t i = 0; i < pOutdoor->pBModels.size(); ++i) {
            const std::vector<int> &faces = pOutdoor->pBModels[i].faces;
            if (!faces.empty() && pid.id() >= faces.front() && pid.id() <= faces.back()) {
                modelId = static_cast<int>(i);
                faceId = pid.id() - faces.front();
                break;
            }
        }
        g.kind = "face";
        g.modelId = modelId;
        g.faceId = faceId;
        if (modelId >= 0 && static_cast<size_t>(modelId) < pOutdoor->pBModels.size()) {
            const BSPModel &model = pOutdoor->pBModels[modelId];
            g.houseName = houseNameForModel(model);
            if (faceId >= 0 && static_cast<size_t>(faceId) < model.faces.size()) {
                const BLVFace &face = pOutdoor->faces[model.faces[faceId]];
                for (int vertexId : face.vertexIds)
                    if (vertexId >= 0 && static_cast<size_t>(vertexId) < pOutdoor->vertices.size())
                        g.vertices.push_back(pOutdoor->vertices[vertexId]);
                g.normal = face.facePlane.normal;
                g.polygonType = polygonTypeName(face.polygonType);
                g.extentXY = std::max(face.boundingBox.x2 - face.boundingBox.x1, face.boundingBox.y2 - face.boundingBox.y1);
                g.extentZ = face.boundingBox.z2 - face.boundingBox.z1;
            }
        }
        g.oneLine = g.houseName.empty() ? fmt::format("face#{} of model#{}", faceId, modelId)
                                        : fmt::format("face#{} of model#{} ('{}')", faceId, modelId, g.houseName);
        return g;
    }
    // (epic P4, AC4): the indoor sibling of the OBJECT_Face branch above - before
    // fix to that branch's own dispatch condition, this was DEAD CODE (the outdoor
    // branch's `pOutdoor` nullity check always won, indoors or not). Indoor faces have no wrapping
    // `BSPModel`/model-id encoding - `Pid.h`'s own comment: "Pid id is ... face_id indoors" - so
    // this indexes `pIndoor->faces` directly, and names the SECTOR (`BLVFace::sectorId`) and the
    // DOOR the face belongs to (if any, via `BLVDoor::pFaceIDs`) instead of a house/model.
    if (pid.type() == OBJECT_Face && uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        int faceId = pid.id();
        g.kind = "face";
        g.faceId = faceId;
        if (faceId >= 0 && static_cast<size_t>(faceId) < pIndoor->faces.size()) {
            const BLVFace &face = pIndoor->faces[faceId];
            for (int vertexId : face.vertexIds)
                if (vertexId >= 0 && static_cast<size_t>(vertexId) < pIndoor->vertices.size())
                    g.vertices.push_back(pIndoor->vertices[vertexId]);
            g.normal = face.facePlane.normal;
            g.polygonType = polygonTypeName(face.polygonType);
            g.extentXY = std::max(face.boundingBox.x2 - face.boundingBox.x1, face.boundingBox.y2 - face.boundingBox.y1);
            g.extentZ = face.boundingBox.z2 - face.boundingBox.z1;
            g.sectorId = face.sectorId;
            g.houseName = houseNameForEventId(face.eventId);
            for (const BLVDoor &door : pIndoor->doors) {
                bool belongsToDoor = false;
                for (uint16_t f = 0; f < door.numFaces; f++) {
                    if (door.pFaceIDs[f] == faceId) {
                        belongsToDoor = true;
                        break;
                    }
                }
                if (belongsToDoor) {
                    g.doorId = static_cast<int>(door.doorId);
                    break;
                }
            }
        }
        g.oneLine = g.doorId >= 0 ? fmt::format("face#{} of sector#{} (door#{})", faceId, g.sectorId, g.doorId)
                                  : fmt::format("face#{} of sector#{}", faceId, g.sectorId);
        return g;
    }
    if (pid.type() == OBJECT_Decoration && pid.id() >= 0 && static_cast<size_t>(pid.id()) < pLevelDecorations.size()) {
        g.kind = "decoration";
        const DecorationData *desc = pDecorationTable->decoration(pLevelDecorations[pid.id()].uDecorationDescID);
        g.decorationName = desc ? desc->internalName : "?";
        if (desc) {
            // The exact cylinder `CollideOutdoorWithDecorations` collides against
            // (`Collisions.cpp`), not a harness guess at the sprite's footprint.
            g.decorationRadius = desc->uRadius;
            g.decorationHeight = desc->uDecorationHeight;
        }
        g.oneLine = fmt::format("decoration '{}'", g.decorationName);
        return g;
    }
    if (pid.type() == OBJECT_Actor && pid.id() >= 0 && static_cast<size_t>(pid.id()) < pActors.size()) {
        g.kind = "actor";
        Actor &actor = pActors[pid.id()];
        g.actorName = actorTypeName(actor);
        g.actorHp = actor.hp;
        if (actor.monsterId != MONSTER_INVALID)
            g.actorMaxHp = static_cast<int>(pMonsterStats->infos[actor.monsterId].hp);
        g.actorIndex = pid.id();
        // Same engine hostility check `fightBlockingActorIfHostile` already uses -
        // no harness-authored name list.
        switch (actor.GetActorsRelation(nullptr)) {
            case HOSTILITY_FRIENDLY: g.hostility = "friendly"; break;
            case HOSTILITY_CLOSE:    g.hostility = "hostile-close"; break;
            case HOSTILITY_SHORT:    g.hostility = "hostile-short"; break;
            case HOSTILITY_MEDIUM:   g.hostility = "hostile-medium"; break;
            case HOSTILITY_LONG:     g.hostility = "hostile-long"; break;
            default:                 g.hostility = "unknown"; break;
        }
        g.oneLine = fmt::format("actor '{}' #{}", g.actorName, g.actorIndex);
        return g;
    }
    g.kind = "object";
    g.oneLine = fmt::format("object type={} id={}", static_cast<int>(pid.type()), pid.id());
    return g;
}

std::string actorTypeName(const Actor &actor) {
    // `monsterInfo.id` is the actor's real table row (what `Actor::GetDisplayName` reads); `monsterId` is the
    // map's spawn id and is off by one against it (a Warleader read back as 'Ogre Warrior C'). So it wins, with
    // `monsterId` the fallback for an actor whose monsterInfo was never filled.
    if (actor.monsterInfo.id != MONSTER_INVALID)
        return pMonsterStats->infos[actor.monsterInfo.id].internalName;
    if (actor.monsterId != MONSTER_INVALID)
        return pMonsterStats->infos[actor.monsterId].internalName;
    return "?";
}

Actor *nearestLiveActorNamed(const std::string &name) {
    Actor *best = nullptr;
    for (Actor &actor : pActors)
        if (!actor.IsNotAlive() && actorTypeName(actor) == name &&
            (!best || distance3D(actor.pos, pParty->pos) < distance3D(best->pos, pParty->pos)))
            best = &actor;
    return best;
}

std::string monsterNameForVerbs(const std::string &typed) {
    const Actor *shown = nullptr;
    for (Actor &actor : pActors) {
        if (actor.IsNotAlive() || actor.monsterInfo.id == MONSTER_INVALID)
            continue;
        if (actorTypeName(actor) == typed)
            return typed;
        if (ascii::noCaseEquals(actor.GetDisplayName(), typed) && (!shown || distance3D(actor.pos, pParty->pos) < distance3D(shown->pos, pParty->pos)))
            shown = &actor;
    }
    return shown ? actorTypeName(*shown) : typed;
}

bool actorNameMatches(const Actor &actor, const std::string &target) {
    if (ascii::noCaseStartsWith(actorTypeName(actor), target))
        return true;
    // The displayed name is the table row's, never the actor's unique/NPC name (`Actor::GetDisplayName`).
    MonsterId row = actor.monsterInfo.id != MONSTER_INVALID ? actor.monsterInfo.id : actor.monsterId;
    return row != MONSTER_INVALID && ascii::noCaseStartsWith(pMonsterStats->infos[row].name, target);
}

std::string describeCollision(Pid pid) {
    return buildContactGeometry(pid).oneLine;
}

// Where a named house physically IS: the same BSPModel.faces -> eventId -> EVENT_SpeakInHouse
// chain the situation brief lists houses with, so a planner can only aim at places the brief
// actually offered it.
// The centre of the face that actually carries the event - i.e. the DOOR, not the middle of the
// building. Aiming at a model's bounding centre puts the goal inside the walls, so the party
// stops ~1000 units short and a dungeon entrance (whose EVENT_MoveToMap fires on touching its own
// faces) can never be reached at all (measured: 31080 units walked, still "1056 away", forever).
bool eventFaceCenter(const BSPModel &model, int eventId, Vec3f *out) {
    for (const BLVFace &face : bmodelFaces(model)) {
        if (face.eventId != eventId || face.vertexIds.empty())
            continue;
        Vec3f sum{0, 0, 0};
        int count = 0;
        for (int vertexId : face.vertexIds) {
            if (vertexId < 0 || static_cast<size_t>(vertexId) >= pOutdoor->vertices.size())
                continue;
            sum += pOutdoor->vertices[vertexId];
            count++;
        }
        if (!count)
            continue;
        *out = Vec3f{sum.x / count, sum.y / count, sum.z / count};
        return true;
    }
    return false;
}

bool resolveHouseCenterByName(std::string_view name, Vec3f *out, std::string *resolvedName) {
    if (!pOutdoor)
        return false;
    float best = 1e30f;
    bool found = false;
    for (const BSPModel &model : pOutdoor->pBModels) {
        std::set<int> eventIds;
        for (const BLVFace &face : bmodelFaces(model))
            if (face.eventId != 0)
                eventIds.insert(face.eventId);
        for (int eventId : eventIds) {
            if (!engine->_localEventMap.hasEvent(eventId))
                continue;
            for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
                // A dungeon entrance (EVENT_MoveToMap - "Abandoned Temple", "Pirate Outpost") is
                // just as walkable a destination as a shop, and it is the ONLY honest way onto
                // another map: `teleport-map` is refused in play mode.
                HouseId houseId = HOUSE_INVALID;
                if (ins.opcode == EVENT_SpeakInHouse)
                    houseId = ins.data.house_id;
                else if (ins.opcode == EVENT_MoveToMap)
                    houseId = ins.data.move_map_descr.house_id;
                else
                    continue;
                // HOUSE_INVALID (0) is a real, valid decode (e.g. a house-less map
                // transition, measured live: `EVENT_MoveToMap` on the real MM8 outdoor map data
                // decodes to house_id 0 for at least one model) but `houseTable` is only indexed
                // [1, 525] - reading it here crashed (libc++ hardening abort) on every single
                // `MM8.ScenarioReplay_*` play-mode run, this ticket's own included, before this fix.
                if (houseId == HOUSE_INVALID)
                    continue;
                const std::string &houseName = houseTable[houseId].name;
                if (houseName.empty() || name.find(houseName) == std::string_view::npos)
                    continue;
                // Aim at the building itself. Aiming at the event face's centroid instead was
                // tried and measured WORSE: the goal moves ~400 units into the wall, the walker
                // near-misses it and the run ends further away than it started approaching from
                // (1056 away with the centre, 10843 with the face). `eventFaceCenter` is kept for
                // the door-touch work that needs it, and is not used for navigation.
                Vec3f point = model.boundingCenter;
                // (epic P5, AC5): "which of several same-named candidate
                // buildings is nearest" is a lateral pick, not a progress/arrival/budget decision
                // this ticket's 3D-conversion rule covers - planar is the right metric here.
                float dist = planarDistance(point, pParty->pos);
                if (dist < best) {
                    best = dist;
                    *out = point;
                    *resolvedName = houseName;
                    found = true;
                }
            }
        }
    }
    return found;
}

// the DOOR face itself, for the final few hundred units of an approach - not for
// long-range navigation (see `resolveHouseCenterByName`'s own comment on why the face measured
// WORSE as a long-range goal: it sits ~400 units into the wall, so a walker starting far away
// near-misses it and ends up further off than aiming at the building). Once the party is already
// standing next to the building, that near-miss problem does not apply - closing the last stretch
// against the real face is what makes "arrived" mean touching range instead of "somewhere within
// 1200 units of the middle of the building", which is what `resolveHouseCenterByName` alone can
// promise.
//
// Unlike `eventFaceCenter` (which returns the FIRST face carrying a given event id), a real door
// is often modelled as several faces sharing one event id - a frame plus a threshold, say - and
// the first one in face order is not necessarily the one actually facing the party (measured
// live: picking it put the goal on the far side of the building, 384 units further away than the
// centre it was supposed to be closer than). So this scans every face of every matching
// model/event and keeps whichever single face's own centroid is nearest the party's CURRENT
// position - the side of the door actually being approached. Returns false (caller falls back to
// the building centre) when no matching model/event carries a decodable face - e.g. a plain shop
// door with no `EVENT_MoveToMap`/`EVENT_SpeakInHouse` face geometry this scan can resolve.
bool resolveHouseFaceByName(std::string_view name, Vec3f *out, std::string *resolvedName) {
    if (!pOutdoor)
        return false;
    float best = 1e30f;
    bool found = false;
    for (const BSPModel &model : pOutdoor->pBModels) {
        std::map<int, std::string> matchingEventHouseName;
        std::set<int> eventIds;
        for (const BLVFace &face : bmodelFaces(model))
            if (face.eventId != 0)
                eventIds.insert(face.eventId);
        for (int eventId : eventIds) {
            if (!engine->_localEventMap.hasEvent(eventId))
                continue;
            for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
                HouseId houseId = HOUSE_INVALID;
                if (ins.opcode == EVENT_SpeakInHouse)
                    houseId = ins.data.house_id;
                else if (ins.opcode == EVENT_MoveToMap)
                    houseId = ins.data.move_map_descr.house_id;
                else
                    continue;
                // HOUSE_INVALID (0) is a real, valid decode (e.g. a house-less map
                // transition) but `houseTable` is only indexed [1, 525] - reading it here crashes.
                if (houseId == HOUSE_INVALID)
                    continue;
                const std::string &houseName = houseTable[houseId].name;
                if (!houseName.empty() && name.find(houseName) != std::string_view::npos)
                    matchingEventHouseName[eventId] = houseName;
            }
        }
        if (matchingEventHouseName.empty())
            continue;

        for (const BLVFace &face : bmodelFaces(model)) {
            auto it = matchingEventHouseName.find(face.eventId);
            if (it == matchingEventHouseName.end() || face.vertexIds.empty())
                continue;
            Vec3f sum{0, 0, 0};
            int count = 0;
            for (int vertexId : face.vertexIds) {
                if (vertexId < 0 || static_cast<size_t>(vertexId) >= pOutdoor->vertices.size())
                    continue;
                sum += pOutdoor->vertices[vertexId];
                count++;
            }
            if (!count)
                continue;
            Vec3f point{sum.x / count, sum.y / count, sum.z / count};

            // The raw vertex average can sit inside the wall's own thickness, or further still -
            // measured live: 384 units past this building's bounding centre, AWAY from the party
            // (i.e. the door polygon's own vertices are set back into the building past the
            // actual outer wall surface). A real player stands OUTSIDE the door, on whichever
            // side they are already approaching from, so pull the target back along the face's
            // own normal by a fixed margin toward the party's CURRENT position - not toward or
            // away from the building's centre, which does not reliably say which side of an
            // irregular building the party is on (measured: picking the centre-relative "outward"
            // direction here made the goal 472 units FARTHER away instead of closer).
            if (face.vertexIds.size() >= 3) {
                Vec3f v0, v1, v2;
                int found3 = 0;
                for (int vertexId : face.vertexIds) {
                    if (vertexId < 0 || static_cast<size_t>(vertexId) >= pOutdoor->vertices.size())
                        continue;
                    if (found3 == 0)
                        v0 = pOutdoor->vertices[vertexId];
                    else if (found3 == 1)
                        v1 = pOutdoor->vertices[vertexId];
                    else if (found3 == 2)
                        v2 = pOutdoor->vertices[vertexId];
                    if (++found3 >= 3)
                        break;
                }
                if (found3 >= 3) {
                    Vec3f normal = cross(v1 - v0, v2 - v0);
                    Vec2f planar{normal.x, normal.y};
                    float planarLen = planar.length();
                    if (planarLen > 1e-3f) {
                        planar = planar / planarLen;
                        constexpr float kDoorApproachMargin = 500.0f;
                        Vec3f toward{point.x + planar.x * kDoorApproachMargin, point.y + planar.y * kDoorApproachMargin, point.z};
                        Vec3f away{point.x - planar.x * kDoorApproachMargin, point.y - planar.y * kDoorApproachMargin, point.z};
                        // (AC5): "which side of the door is the party already on" is a
                        // lateral pick (both candidates share `point.z`) - not a vertical
                        // progress/arrival/budget metric, so planar is correct here too.
                        point = planarDistance(toward, pParty->pos) < planarDistance(away, pParty->pos) ? toward : away;
                    }
                }
            }

            // (AC5): same "nearest candidate face, laterally" justification as
            // `resolveHouseCenterByName` above.
            float dist = planarDistance(point, pParty->pos);
            if (dist < best) {
                best = dist;
                *out = point;
                *resolvedName = it->second;
                found = true;
            }
        }
    }
    return found;
}

std::vector<EntranceFaceCandidate> collectEntranceFaceCandidates() {
    std::vector<EntranceFaceCandidate> out;
    if (!pOutdoor)
        return out;
    for (size_t modelIdx = 0; modelIdx < pOutdoor->pBModels.size(); modelIdx++) {
        const BSPModel &model = pOutdoor->pBModels[modelIdx];
        std::map<int, std::pair<std::string, HouseId>> eventHouseName;
        std::set<int> eventIds;
        for (const BLVFace &face : bmodelFaces(model))
            if (face.eventId != 0)
                eventIds.insert(face.eventId);
        for (int eventId : eventIds) {
            if (!engine->_localEventMap.hasEvent(eventId))
                continue;
            for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
                HouseId houseId = HOUSE_INVALID;
                if (ins.opcode == EVENT_SpeakInHouse)
                    houseId = ins.data.house_id;
                else if (ins.opcode == EVENT_MoveToMap)
                    houseId = ins.data.move_map_descr.house_id;
                else
                    continue;
                // HOUSE_INVALID (0) is a real, valid decode but `houseTable` is only
                // indexed [1, 525] - reading it here crashes.
                if (houseId == HOUSE_INVALID)
                    continue;
                const std::string &houseName = houseTable[houseId].name;
                if (!houseName.empty())
                    eventHouseName[eventId] = {houseName, houseId};
            }
            // a plane's way out is a MoveToMap with NO house (house_id HOUSE_INVALID) - elemw ev505 -> 'Out08.odm',
            // measured on 58 BModel-0 faces. Name it by its destination map, the fallback `indoorExitRows` already uses, so the
            // outdoor table admits it instead of skipping every exit that isn't a house. Same-map pads ('0') name nothing.
            if (!eventHouseName.count(eventId)) {
                std::string destName = moveToMapDestNameForEventId(eventId);
                if (!destName.empty())
                    eventHouseName[eventId] = {destName, HOUSE_INVALID};
            }
        }
        if (eventHouseName.empty())
            continue;

        // Best (largest-area) face per event id seen on this model.
        std::map<int, EntranceFaceCandidate> bestPerEvent;
        for (size_t faceIdx = 0; faceIdx < model.faces.size(); faceIdx++) {
            const BLVFace &face = pOutdoor->faces[model.faces[faceIdx]];
            auto it = eventHouseName.find(face.eventId);
            if (it == eventHouseName.end() || face.vertexIds.size() < 3)
                continue;

            Vec3f sum{0, 0, 0};
            int count = 0;
            for (int vertexId : face.vertexIds) {
                if (vertexId < 0 || static_cast<size_t>(vertexId) >= pOutdoor->vertices.size())
                    continue;
                sum += pOutdoor->vertices[vertexId];
                count++;
            }
            if (!count)
                continue;
            Vec3f centroid{sum.x / count, sum.y / count, sum.z / count};

            // `facePlane.normal` is the engine's own real geometry - unit, and per its own doc
            // ("usually outside the model") already the approach side this ticket wants, so this
            // reuses it directly instead of re-deriving a normal from raw vertices (as
            // `resolveHouseFaceByName` does for its own, differently-scoped purpose).
            Vec3f normal = face.facePlane.normal;

            // Real polygon area (fan triangulation from the first vertex, projected onto the
            // face's own normal) - the "which face is the actual door opening, not its frame"
            // tie-break, measured in real world units rather than approximated by vertex count.
            float area = 0;
            Vec3f v0{};
            bool haveV0 = false;
            Vec3f prev{};
            bool havePrev = false;
            for (int vertexId : face.vertexIds) {
                if (vertexId < 0 || static_cast<size_t>(vertexId) >= pOutdoor->vertices.size())
                    continue;
                Vec3f v = pOutdoor->vertices[vertexId];
                if (!haveV0) {
                    v0 = v;
                    haveV0 = true;
                    continue;
                }
                if (!havePrev) {
                    prev = v;
                    havePrev = true;
                    continue;
                }
                Vec3f cr = cross(prev - v0, v - v0);
                area += std::abs(dot(cr, normal));
                prev = v;
            }
            area *= 0.5f;

            auto existing = bestPerEvent.find(face.eventId);
            if (existing == bestPerEvent.end() || area > existing->second.area) {
                std::vector<Vec3f> corners;
                for (int vertexId : face.vertexIds)
                    if (vertexId >= 0 && static_cast<size_t>(vertexId) < pOutdoor->vertices.size())
                        corners.push_back(pOutdoor->vertices[vertexId]);
                bestPerEvent[face.eventId] = EntranceFaceCandidate{
                    static_cast<int>(modelIdx), static_cast<int>(faceIdx), it->second.first, it->second.second,
                    face.eventId, centroid, normal, area, std::move(corners)};
            }
        }
        for (const auto &[eventId, candidate] : bestPerEvent)
            out.push_back(candidate);
    }
    return out;
}

// The door face's own nearest corner to `from` - `doorEntranceDistance`'s real interaction-range
// answer, since a big, steeply-set face's own centroid can be far from the part of it nearest the
// party (Smuggler's Cove: centroid 532 units from the closest walkable ground, the same face's own
// lowest corner 39 units from it).
Vec3f nearestPointOnEntranceFace(const EntranceInfo &entrance, const Vec3f &from) {
    const Vec3f *best = nullptr;
    float bestDist = 1e30f;
    for (const Vec3f &v : entrance.faceVertices) {
        float d = distance3D(v, from);
        if (d < bestDist) {
            bestDist = d;
            best = &v;
        }
    }
    return best ? *best : entrance.centroid;
}

// Every indoor face whose event program carries EVENT_MoveToMap - a dungeon's own way OUT.
// Before this, `entranceTableForCurrentMap` bailed out indoors and left the PREVIOUS (outdoor)
// map's rows in the cache, so `enter-door`/`walk-route <name>` inside a dungeon either refused
// ("doesn't resolve to a real door face") or silently aimed at coordinates on another map - i.e.
// a party that walked into a dungeon could not walk back out at all. Same shape as the outdoor
// rows (name, centroid, event id) so `resolveDoorEntranceEntry`/`doorEntranceDistance`/the
// `affordances` row/`walk-route`'s own name branch all work indoors unchanged; the reachability
// fields are left at their "not computed" defaults because the flood
// (`computeReachabilityGrid`) is an outdoor-terrain sampler with nothing to say here.
std::vector<EntranceInfo> indoorExitRows() {
    std::vector<EntranceInfo> rows;
    if (!pIndoor)
        return rows;
    for (size_t i = 0; i < pIndoor->faces.size(); i++) {
        const BLVFace &face = pIndoor->faces[i];
        if (!face.eventId)
            continue;
        std::string name = houseNameForEventId(face.eventId);
        if (name.empty())
            name = moveToMapDestNameForEventId(face.eventId);
        if (name.empty())
            continue;  // not a map transition (an ordinary chest/button/plate face)
        EntranceInfo info;
        info.modelId = -1;
        info.faceId = static_cast<int>(i);
        info.houseName = name;
        info.eventId = face.eventId;
        info.centroid = face.boundingBox.center();
        info.normal = face.facePlane.normal;
        info.z = info.centroid.z;
        info.footPoint = info.centroid;
        info.reachabilityComputed = false;
        rows.push_back(std::move(info));
    }
    return rows;
}

const std::vector<EntranceInfo> &entranceTableForCurrentMap(double *outComputeMs) {
    if (outComputeMs)
        *outComputeMs = 0;
    // Rebuilt when the party has walked a cell away from where this table's own reachability flood
    // was seeded (idol-run 2026-09-08): `reachable_on_foot`/`distanceToReachableSet` are measured FROM the
    // party, so a table built 5000 units ago answers about a party that is no longer there. A
    // per-round process rebuilt it every round by construction; a serve session keeps one process
    // across the whole quest, so the staleness has to be named here.
    constexpr float kEntranceTableRebuildDist = 500.0f;
    // Rebuilt whenever the party has walked a cell away from where this table's own reachability
    // flood was seeded - in EVERY mode (idol-run 2026-09-08). This was serve-mode-only back when a rebuild
    // cost 0.71 s; with the static per-face geometry cached it costs ~30 ms, and the staleness it
    // was hiding is far worse than that cost: in a scripted run the table kept answering about the
    // village while the party stood at the temple 30 km away, so every entrance there read
    // `reachable_on_foot: false` and every route to one was planned away from it.
    if (engine->_currentLoadedMapId == g_entranceTableMapId &&
        planarDistance(g_entranceTablePartyPos, pParty->pos) <= kEntranceTableRebuildDist)
        return g_entranceTable;
    // NOT `!pOutdoor`: that global keeps pointing at the last outdoor map after an indoor load
    // (measured live inside the Abandoned Temple - it read non-null with the party underground,
    // which is why this table used to hand back the previous map rows there). The level type is
    // the same test `resolveChestFaceEntry` and the chest block already use.
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR) {
        auto indoorStart = std::chrono::steady_clock::now();
        g_entranceTable = indoorExitRows();
        g_entranceTableMapId = engine->_currentLoadedMapId;
        g_entranceTablePartyPos = pParty->pos;
        if (outComputeMs)
            *outComputeMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - indoorStart).count();
        return g_entranceTable;
    }

    auto startTime = std::chrono::steady_clock::now();

    g_entranceTable.clear();
    g_entranceTableMapId = engine->_currentLoadedMapId;
    g_entranceTablePartyPos = pParty->pos;

    std::vector<EntranceFaceCandidate> candidates = collectEntranceFaceCandidates();

    for (const EntranceFaceCandidate &c : candidates) {
        EntranceInfo info;
        info.modelId = c.modelId;
        info.faceId = c.faceId;
        info.houseName = c.houseName;
        info.eventId = c.eventId;
        info.centroid = c.centroid;
        info.normal = c.normal;
        info.faceVertices = c.vertices;
        info.z = c.centroid.z;

        bool isBoat = c.houseId != HOUSE_INVALID && houseTable[c.houseId].uType == HOUSE_TYPE_BOAT;

        // Serve-mode only, on purpose: this cache outlives a single `replayScenario` by design,
        // and the GAME_TEST binary runs dozens of scenarios back to back in ONE process, where a
        // global that survives a scenario is exactly the test-isolation leak this file resets its
        // other globals to avoid (measured: kept unconditionally, it turned
        // `PlayModeQuestPortalCrystalAcceptAndTurnIn` red in a batch run while it passed alone).
        // A serve session is one process dedicated to one run, which is where the cost is.
        if (!envServeMode() || g_entranceGeomCacheMapId != engine->_currentLoadedMapId) {
            g_entranceGeomCache.clear();
            g_entranceGeomCacheMapId = envServeMode() ? engine->_currentLoadedMapId : MAP_INVALID;
        }
        auto geomKey = std::make_pair(c.modelId, c.faceId);
        auto geomIt = g_entranceGeomCache.find(geomKey);
        if (geomIt == g_entranceGeomCache.end()) {
            EntranceGeom geom;
            if (isBoat) {
                // a boat house's door sits ON water by design - the door face itself IS
                // the interaction/boarding point (measured live:
                // `MM8.TransportTableTakesTheBoatToRavenshore` stood the party at the centroid and
                // clicked-world at touching range) - never displaced toward the nearest dry land.
                geom.footPoint = c.centroid;
                geom.footPointBodyFits = false;
            } else {
                // steward 2026-09-10 (kept from the pre-navmesh code): seeded where the door meets
                // its floor - the midpoint of the face's lowest edge, not the face's mid-height
                // centroid (a raised/inclined face's centroid can be nowhere near the ground; the
                // Abandoned Temple's door is 128 above its own platform, Smuggler's Cove's face
                // runs a thousand units down a cliff to the beach) - plus a body's width out along
                // the approach normal, so the snap target is not still inside the door's own wall.
                Vec3f doorFoot = c.centroid;
                if (!c.vertices.empty()) {
                    float lowestZ = c.vertices.front().z;
                    for (const Vec3f &v : c.vertices)
                        lowestZ = std::min(lowestZ, v.z);
                    Vec3f sum{};
                    int count = 0;
                    for (const Vec3f &v : c.vertices) {
                        if (v.z <= lowestZ + 1.0f) {
                            sum += v;
                            count++;
                        }
                    }
                    if (count > 0)
                        doorFoot = sum / static_cast<float>(count);
                }
                doorFoot += c.normal * (2.0f * pParty->radius);
                // (N5): "foot point = nearest walkable navmesh point in front of the door
                // face" (the ticket's own words) - the navmesh is already built to the party's
                // radius/height (`NavMeshPlanner.h::Params`), so a successful snap IS a body-fit
                // answer, no separate collision probe needed.
                navmesh::SnapResult snap = navmesh::snapToMesh(doorFoot);
                // a raised door face (the Mad Necromancer's Lab's lowest edge is 263 above its
                // ground) snaps to the roof of the structure over it, never the ground column open under
                // the door (the navmesh itself is cut under that 255-high roof). When the snap lands well
                // above the party's own level, take the engine's own floor under the door foot instead,
                // searched down from the party's level - the route's goal snap then stops at the mesh edge.
                // that ground column must still belong to the door. The Abandoned Temple's door stands on
                // the pyramid top (z 1857) and the column found from a party at sea level was the base 1150 below,
                // so the route "dropped" 798 u onto the party's hp. A door is raised a few hundred units at most.
                constexpr float kMaxDoorRaise = 512.0f;
                if (snap.onMesh && snap.point.z > pParty->pos.z + 128.0f) {
                    float ground = floorUnderPoint(Vec3f(doorFoot.x, doorFoot.y, pParty->pos.z + 64.0f));
                    if (ground > -9000.0f && ground < snap.point.z - 128.0f && ground > doorFoot.z - kMaxDoorRaise) {
                        snap.onMesh = false;
                        doorFoot.z = ground;
                    }
                }
                geom.footPoint = snap.onMesh ? snap.point : doorFoot;
                geom.footPointBodyFits = snap.onMesh;
            }
            geomIt = g_entranceGeomCache.emplace(geomKey, std::move(geom)).first;
        }
        info.footPoint = geomIt->second.footPoint;
        info.footPointBodyFits = geomIt->second.footPointBodyFits;

        // Reachability is never cached - it depends on where the party stands right now, not on
        // the door's own (position-independent) geometry above.
        navmesh::Path path = navmesh::findPathSwimming(pParty->pos, info.footPoint);
        // steward 2026-09-11 (kept from the pre-navmesh code): a ship's door is on the water and
        // its foot IS the door - the navmesh models water as walkable-but-costly
        // (`AREA_WATER`, `NavMeshPlanner.cpp`), so `path.found` alone already answers "can the
        // party get there", but a party already standing within `click-world`'s own boarding reach
        // counts too, same as before.
        bool boatReached = isBoat && (path.found || planarDistance(pParty->pos, info.centroid) <= 1200.0f);
        if (boatReached) {
            info.reachableOnFoot = true;
            info.distanceToReachableSet = 0;
            info.swimUnits = 0;
        } else if (path.found) {
            // (D22)'s own fact, now read off the navmesh's real returned path instead of
            // the flood's per-cell `swimUnits` - the midpoint of each leg, sampled against the
            // engine's own terrain (`floorLevelDispatch`, not a navmesh internal), same ground
            // truth the flood used to report water crossings against.
            float swim = 0.0f;
            Vec3f prev = pParty->pos;
            for (const Vec3f &pt : path.points) {
                Vec3f mid{(prev.x + pt.x) * 0.5f, (prev.y + pt.y) * 0.5f, (prev.z + pt.z) * 0.5f};
                bool onWater = false;
                int faceId = 0;
                floorLevelDispatch(mid, &onWater, &faceId);
                if (onWater)
                    swim += distance3D(prev, pt);
                prev = pt;
            }
            // (D22), preserved verbatim from the pre-navmesh flood
            // (`computeReachabilityGrid`'s own `blockWater = blockWater || !partyCanSurviveWater()`):
            // the navmesh models water as a swim COST, not a wall, because the engine really can
            // cross it - but MM8 takes 10% max HP every 128 ticks in water, so a route that only
            // exists by swimming is a funeral for a party that cannot survive it, not a real route.
            // `reachable_on_foot` must say so, or the card promises a crossing the party cannot
            // come back from.
            // a wade of one walking hop is over before the water takes its first tenth of hp, and `go-to` walks it.
            if (swim > kOffMeshApproachMaxStep && !partyCanSurviveWater()) {
                info.reachableOnFoot = false;
                // The gap is the unreachable TAIL of the route, not the whole trip from the party -
                // "the door sits `swim` units past the last dry ground an unprotected party could
                // reach" (same local-gap framing `distanceToReachableSet` always used, ).
                info.distanceToReachableSet = swim;
                info.swimUnits = 0;
                info.unprotectedSwimUnits = swim;
            } else {
                info.reachableOnFoot = true;
                info.distanceToReachableSet = 0;
                info.swimUnits = swim;
            }
        } else {
            info.reachableOnFoot = false;
            // No route at all, not even through water - the gap is measured from wherever the
            // navmesh's own partial route (toward the goal, along whatever IS connected) got
            // closest, not a straight line from the party's own current position (a party on the
            // far side of the map from a genuinely close-but-cut-off door must not read as if the
            // door were merely far away).
            Vec3f nearest = path.points.empty() ? pParty->pos : path.points.back();
            info.distanceToReachableSet = distance3D(nearest, info.footPoint);
        }
        g_entranceTable.push_back(std::move(info));
    }

    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - startTime).count();
    if (outComputeMs)
        *outComputeMs = ms;
    MM_INFO("[ScenarioReplay] entrance table: {} entrances over {} candidate faces, {:.1f}ms.",
                 g_entranceTable.size(), candidates.size(), ms);
    return g_entranceTable;
}

// Cheap: a direct read over the engine's own already-loaded arrays (no search/flood-fill), so
// unlike P1/P3's own per-map caching this is just recomputed fresh every call - the only way
// door `state` can ever show a real before/after change across two checkpoints of the same map.
IndoorGraph buildIndoorGraph() {
    IndoorGraph g;
    if (!pIndoor)
        return g;
    g.mapName = pMapTable ? pMapTable->pInfos[engine->_currentLoadedMapId].name : std::string();

    // Sector 0 is not a real sector - `IndoorLocation::GetSector`'s own search loop starts at 1
    // and returns 0 as its "not found" sentinel (Indoor.cpp).
    for (size_t i = 1; i < pIndoor->sectors.size(); i++) {
        const BLVSector &sector = pIndoor->sectors[i];
        IndoorSectorInfo info;
        info.sectorId = static_cast<int>(i);

        float zMin = 1e9f, zMax = -1e9f;
        // The representative walkable point is the FIRST valid floor face's own centroid, not an
        // average across every floor face in the sector - an L-shaped/multi-face sector's floor
        // faces don't all share one convex hull, so an all-face average can land in a gap between
        // them (outside every individual face, and sometimes outside the sector entirely).
        bool haveWalkablePoint = false;
        int floorVertexCount = 0;
        for (uint16_t faceId : sector.floorIds) {
            info.floorFaceIds.push_back(faceId);
            if (static_cast<size_t>(faceId) >= pIndoor->faces.size())
                continue;
            const BLVFace &face = pIndoor->faces[faceId];
            Vec3f faceSum{};
            int faceVertexCount = 0;
            for (int vertexId : face.vertexIds) {
                if (vertexId < 0 || static_cast<size_t>(vertexId) >= pIndoor->vertices.size())
                    continue;
                const Vec3f &v = pIndoor->vertices[vertexId];
                zMin = std::min(zMin, v.z);
                zMax = std::max(zMax, v.z);
                faceSum += v;
                faceVertexCount++;
                floorVertexCount++;
            }
            if (!haveWalkablePoint && faceVertexCount > 0) {
                info.walkablePoint = faceSum / static_cast<float>(faceVertexCount);
                haveWalkablePoint = true;
            }
        }
        info.floorZMin = floorVertexCount > 0 ? zMin : 0.0f;
        info.floorZMax = floorVertexCount > 0 ? zMax : 0.0f;

        for (uint16_t portalFaceId : sector.portalIds) {
            if (static_cast<size_t>(portalFaceId) >= pIndoor->faces.size())
                continue;
            const BLVFace &portalFace = pIndoor->faces[portalFaceId];
            int toSector = portalFace.sectorId == static_cast<int>(i) ? portalFace.backSectorId : portalFace.sectorId;
            info.portals.push_back({static_cast<int>(portalFaceId), toSector});
        }

        if (haveWalkablePoint) {
            int sectorHint = info.sectorId;
            int floorFaceId = 0;
            float floorZ = GetIndoorFloorZ(info.walkablePoint, &sectorHint, &floorFaceId);
            if (floorZ != -30000 && floorZ != -29000)
                info.walkablePoint.z = floorZ;
            // /P1's own stationary-probe idiom (`sampleTraversabilityField`'s `bodyFits`),
            // mirrored here via the indoor probe: a real physical-fit answer, not a height-match
            // guess.
            EngineMoveProbe stationary = engineProbeMove(info.walkablePoint, info.walkablePoint, 0.0f);
            info.walkablePointBodyFits = !stationary.noFloor && planarDistance(info.walkablePoint, stationary.position) < 1.0f;
        }

        g.sectors.push_back(std::move(info));
    }

    for (const BLVDoor &door : pIndoor->doors) {
        if (door.numVertices == 0)
            continue;  // not a real door on this map (same guard `execTriggerDoor` uses)
        IndoorDoorInfo info;
        info.doorId = door.doorId;
        Vec3f sum{};
        for (uint16_t v = 0; v < door.numVertices; v++) {
            int16_t vertexId = door.pVertexIDs[v];
            if (vertexId >= 0 && static_cast<size_t>(vertexId) < pIndoor->vertices.size())
                sum += pIndoor->vertices[vertexId];
        }
        info.position = sum / static_cast<float>(door.numVertices);
        for (uint16_t f = 0; f < door.numFaces; f++)
            info.faceIds.push_back(door.pFaceIDs[f]);
        // `BLVDoor::pSectorIDs`/`numSectors` reads 0 for every real door measured on this map
        // (d09.blv) - rather than report an empty list, derive the same fact from the door's own
        // faces' `sectorId`/`backSectorId` (still engine data, just via a different array the
        // engine populates), deduplicated.
        for (uint16_t s = 0; s < door.numSectors; s++)
            info.sectorIds.push_back(door.pSectorIDs[s]);
        if (info.sectorIds.empty()) {
            std::set<int> sectorSet;
            for (uint16_t f = 0; f < door.numFaces; f++) {
                int faceId = door.pFaceIDs[f];
                if (faceId < 0 || static_cast<size_t>(faceId) >= pIndoor->faces.size())
                    continue;
                const BLVFace &face = pIndoor->faces[faceId];
                if (face.sectorId != 0)
                    sectorSet.insert(face.sectorId);
                if (face.backSectorId != 0)
                    sectorSet.insert(face.backSectorId);
            }
            info.sectorIds.assign(sectorSet.begin(), sectorSet.end());
        }
        info.state = std::string(magic_enum::enum_name(door.state));
        g.doors.push_back(std::move(info));
    }

    return g;
}

// (epic C3): resolves a `walk-toward` target the same two ways `walk-to` already
// resolves one (an explicit x/y[/z] waypoint, or a place name via `resolveHouseCenterByName`), plus
// a THIRD kind `walk-to` never needed - an actor by the name C1's own `nearby` block emits it as
// (`pMonsterStats->infos[actor.monsterId].internalName`), so the agent can name anything
// it was just shown without inventing a fourth id scheme. Resolved ONCE up front: re-tracking a
// moving actor mid-leg would be a planning decision, not target resolution, and this ticket's own
// stop rule reserves any new decision mechanism for a future ticket.
// A `teleporters` row's own name, as the situation brief writes it ("teleporter pad 472"), back to
// the pad's real face position (idol-run 2026-09-08). The card advertises those rows WITH a position, so the
// walk verbs have to accept the name the card used - measured live otherwise: the model read the
// pad row, aimed `walk-toward` at "teleporter pad 472", drew "no actor or place with that name
// found" four rounds running, and fell back to walking at the nearest named building instead.
// Same face scan the `teleporters` block itself runs (outdoor `FACE_PRESSURE_PLATE` faces keyed by
// event id), so a name that block can print is always a name this can resolve.
bool resolveTeleporterPadByName(const std::string &name, Vec3f *out) {
    static constexpr std::string_view kPrefix = "teleporter pad ";
    if (!pOutdoor || uCurrentlyLoadedLevelType != LEVEL_OUTDOOR)
        return false;
    size_t at = ascii::toLower(name).find(kPrefix);
    if (at == std::string::npos)
        return false;
    int eventId = scenarioInt(std::string_view(name).substr(at + kPrefix.size()));
    if (eventId <= 0)
        return false;
    // Aim at the NEAREST point of the pad's own footprint, nudged a little inside it - not at the
    // average of its vertices. A pad is a big floor polygon (event 472's main face spans 512x256
    // units) and its centre can sit past a platform edge the router will not cross, while its near
    // edge is a step away: measured live, aiming at the centre parked the party 91 units short of
    // the face for round after round, with the pad never firing.
    bool found = false;
    float bestDist = 1e30f;
    for (const BSPModel &model : pOutdoor->pBModels) {
        for (const BLVFace &face : bmodelFaces(model)) {
            if (!face.Pressure_Plate() || static_cast<int>(face.eventId) != eventId)
                continue;
            if (face.vertexIds.empty())
                continue;
            Vec3f lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
            for (int vid : face.vertexIds) {
                const Vec3f &v = pOutdoor->vertices[vid];
                lo.x = std::min(lo.x, v.x); hi.x = std::max(hi.x, v.x);
                lo.y = std::min(lo.y, v.y); hi.y = std::max(hi.y, v.y);
                lo.z = std::min(lo.z, v.z); hi.z = std::max(hi.z, v.z);
            }
            Vec3f mid{(lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2};
            // Aim at the MIDDLE of the nearest single face of this pad, not at the average of all
            // its faces. MM8 fires the plate when the party's own floor face CHANGES to it
            // (`ODM_ProcessPartyActions`), so the party has to end up standing on that face - and
            // a pad is usually several faces: one big plate plus a ramp up to it. Measured live on
            // pad 472: the all-faces average sits past a platform edge the router will not climb,
            // so the party circled the platform at ground level for dozens of rounds; aiming at
            // the nearest face's own middle takes it up the ramp first, and from the ramp the
            // plate itself becomes the nearest face.
            Vec3f aim = mid;
            float dist = planarDistance(mid, pParty->pos);
            if (dist < bestDist) {
                bestDist = dist;
                *out = aim;
                found = true;
            }
        }
    }
    return found;
}

bool targetIsTeleporterPad(const std::string &resolvedName) {
    return ascii::toLower(resolvedName).find("teleporter pad ") != std::string::npos;
}

/**
 * @param entry                         A chest-opening face.
 * @return                              The party's reach to it: the flat distance to the face's centre, with the height between
 *                                      the party's body and the face added, so a chest on another floor is out of reach.
 */
static float chestFaceReach(const ChestFaceEntry &entry) {
    return std::hypot(planarDistance(entry.position, pParty->pos), partyHeightGap(entry.box.z1, entry.box.z2));
}

std::optional<ChestFaceEntry> resolveChestFaceEntry(int chestId) {
    std::optional<ChestFaceEntry> best;
    float bestDist = 1e30f;
    auto consider = [&](int eventId, const BBoxf &box) {
        if (!engine->_localEventMap.hasEvent(eventId))
            return;
        for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
            if (ins.opcode != EVENT_OpenChest || ins.data.chest_id != chestId)
                continue;
            ChestFaceEntry entry{eventId, box.center(), box};
            float dist = chestFaceReach(entry);
            if (dist < bestDist) {
                bestDist = dist;
                best = entry;
            }
            return;
        }
    };
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        if (pOutdoor)
            for (const BSPModel &model : pOutdoor->pBModels)
                for (const BLVFace &face : bmodelFaces(model))
                    if (face.eventId)
                        consider(face.eventId, face.boundingBox);
    } else {
        if (pIndoor)
            for (const BLVFace &face : pIndoor->faces)
                if (int eventId = face.eventId)
                    consider(eventId, face.boundingBox);
    }
    return best;
}

float partyHeightGap(float zLow, float zHigh) {
    return std::max({0.0f, zLow - (pParty->pos.z + pParty->height), pParty->pos.z - zHigh});
}

// `outDist` is the party's reach to that face (`chestFaceReach`) - `execInteractChest`'s
// own proximity gate and `writeSituationJson`'s `chests`/`affordances` rows all call THIS, never a
// separately re-derived distance (the exact `houseDistanceForClickWorld`/`doorEntranceDistance`
// precedent), so they can never disagree about what's inside the engine's own interaction range.
bool chestEntranceDistance(int chestId, float *outDist) {
    std::optional<ChestFaceEntry> entry = resolveChestFaceEntry(chestId);
    if (!entry)
        return false;
    *outDist = chestFaceReach(*entry);
    return true;
}

// (epic D3): finds the underlying EVENT_MoveToMap instruction for `eventId`, if
// any - `entranceTableForCurrentMap`'s own `EntranceInfo` rows are built off EITHER
// EVENT_SpeakInHouse (an ordinary shop) OR EVENT_MoveToMap (a real map transition, e.g. a dungeon
// door) sharing the same "resolves to a named house/dungeon" chain (`collectEntranceFaceCandidates`)
// and do not themselves record which - `click-world` is the honest verb for the former,
// `enter-door` (below) for the latter, and this is the one place that tells them apart.
bool eventIsMoveToMap(int eventId, EvtInstruction *outIns) {
    if (!engine->_localEventMap.hasEvent(eventId))
        return false;
    for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
        if (ins.opcode == EVENT_MoveToMap) {
            if (outIns)
                *outIns = ins;
            return true;
        }
    }
    return false;
}

// a face whose event's FIRST action is a `MoveToMap` back into the SAME map ('0'/empty, or this
// level's own file) is a teleport-back trap floor (Church of Eep d46 ev451), not ground - the flood treats the
// edge onto it as blocked. A cross-map `MoveToMap` (an exit door, d46 ev501) is a walk target and stays open.
bool eventIsSameMapTeleport(int eventId) {
    if (eventId == 0 || !engine->_localEventMap.hasEvent(eventId))
        return false;
    const auto &fn = engine->_localEventMap.function(eventId);
    // step -1 is the mouse-over label pseudo-instruction, not an action.
    auto first = std::find_if(fn.begin(), fn.end(), [](const EvtInstruction &i) { return i.opcode != EVENT_MouseOver; });
    if (first == fn.end() || first->opcode != EVENT_MoveToMap)
        return false;
    const std::string &dest = first->str;
    if (dest.empty() || dest[0] == '0')
        return true;
    return uCurrentlyLoadedLevelType == LEVEL_INDOOR && engine->_indoor && ascii::noCaseEquals(dest, engine->_indoor->filename);
}

// resolves `doorName` to the entrance table's own nearest matching door FACE (
// per-map `EntranceInfo`, the same engine-sourced geometry `resolveHouseFaceByName`'s cousin
// functions already read) that carries a real EVENT_MoveToMap - never a re-scan of `pOutdoor`
// duplicating `collectEntranceFaceCandidates`'s own chain. Returns nullptr when no matching
// EVENT_MoveToMap face exists (e.g. `doorName` names an ordinary shop, which is `click-world`'s
// job, not this one).
const EntranceInfo *resolveDoorEntranceEntry(const std::string &doorName) {
    const EntranceInfo *best = nullptr;
    float bestDist = 1e30f;
    // prefer exact case-insensitive match over substring match. First pass: look for
    // exact matches. Second pass (if no exact match found): fall back to substring matching.
    for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr)) {
        if (!ascii::noCaseEquals(doorName, e.houseName))
            continue;
        if (!eventIsMoveToMap(e.eventId, nullptr))
            continue;
        float dist = doorFaceReach(e);
        if (dist < bestDist) {
            bestDist = dist;
            best = &e;
        }
    }
    // Substring fallback: only used if no exact match was found.
    if (!best) {
        for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr)) {
            if (e.houseName.find(doorName) == std::string::npos)
                continue;
            if (!eventIsMoveToMap(e.eventId, nullptr))
                continue;
            float dist = doorFaceReach(e);
            if (dist < bestDist) {
                bestDist = dist;
                best = &e;
            }
        }
    }
    return best;
}

// `outDist` is the party's reach to that door's face (`doorFaceReach`) - `execEnterDoor`'s own
// proximity gate and `writeSituationJson`'s `affordances` row both call THIS, never a separately
// re-derived number (the exact D2 precedent, `houseDistanceForClickWorld`), so the two can never
// disagree about what's inside the engine's own interaction range.
bool doorEntranceDistance(const std::string &doorName, float *outDist) {
    const EntranceInfo *entrance = resolveDoorEntranceEntry(doorName);
    if (!entrance)
        return false;
    *outDist = doorFaceReach(*entrance);
    return true;
}

float reachToEntranceFace(const EntranceInfo &entrance) {
    const float planar = planarDistance(nearestPointOnEntranceFace(entrance, pParty->pos), pParty->pos);
    float low = entrance.centroid.z, high = entrance.centroid.z;
    for (const Vec3f &v : entrance.faceVertices) {
        low = std::min(low, v.z);
        high = std::max(high, v.z);
    }
    return std::hypot(planar, partyHeightGap(low, high));
}

// The party's distance to a door, by the measure `go-to`'s arrival, its climb gate and `enter-door` all refuse by.
float doorFaceReach(const EntranceInfo &entrance) {
    return playersParty() ? reachToEntranceFace(entrance) : planarDistance(nearestPointOnEntranceFace(entrance, pParty->pos), pParty->pos);
}

// (D20, epic ): a same-map `EVENT_MoveToMap` teleport writes its destination
// string as the literal sentinel `"0"`, not the current map's own filename - the interpreter's own
// same-map-vs-cross-map branch (`EvtInterpreter.cpp`) keys on `house_id`/`exit_pic_id`, never on
// `ir.str`, so it never needed to special-case this. D18's own classification below checked ONLY
// `ends_with(ownFileName)`, so every one of `out01`'s 8 real same-map pads (map='0') silently fell
// into the "cross-map" bucket, producing D18's wrong "13 total, zero same-map" count. Shared by
// both the D18 recon test (kept, now fixed) and D20's own pad-graph recon below so the two can
// never re-diverge on what "same map" means.
bool isSameMapMoveToMapDest(std::string_view destFile, std::string_view ownFileName) {
    return destFile == "0" || ascii::toLower(destFile).ends_with(ownFileName);
}

}  // namespace mm8replay
