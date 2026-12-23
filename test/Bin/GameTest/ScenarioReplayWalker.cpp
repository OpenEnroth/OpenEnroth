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
#include <memory>
#include <optional>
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
#include <unordered_set>
#include <utility>
#include <vector>
#include <cctype>
#include <magic_enum.hpp>

#include "Engine/Benchmark/RunRecord.h"
#include "Engine/Components/Control/WatchControl.h"

#include "ScenarioReplayDev.h"
#include "NavMeshPlanner.h"

namespace mm8replay {

// === Real walking (2026-09-04) ========================================================
// `walk-to` below queues four forward bursts and returns true no matter what - it never turns,
// never checks that the party got anywhere, and reports success even when the party did not move
// a single unit (measured live: five consecutive walk-to steps, position identical throughout).
// Under play mode it is replaced by the real thing: turn with LEFT/RIGHT KEY PRESSES (not by
// writing `_viewYaw`, so every turn is a genuine platform event and lands in a recorded trace
// exactly like a human's), walk forward in bursts, re-aim each burst, and report a GAP with the
// remaining distance if the party did not arrive.
float yawToward(const Vec3f &from, const Vec3f &to) {
    return std::atan2(to.y - from.y, to.x - from.x);   // radians, 0 = +X
}

int yawToGame(float radians) {
    float turns = radians / (2.0f * 3.14159265f);
    return static_cast<int>(std::lround(turns * 2048.0f)) & 2047;
}

int angleDelta(int target, int current) {
    int d = (target - current) & 2047;
    return d > 1024 ? d - 2048 : d;                    // signed shortest turn
}

void turnTowardsYaw(EngineController &game, int wantYaw, bool instant) {
    // steward 2026-09-09: turn the way a player with a mouse turns - at once (mouse look writes
    // `_viewYaw` directly, Game.cpp). The keyboard turn cost one engine tick per ~40 yaw units:
    // indoors the fine detour turns before every tick and the game clock paid for it (37 -> 10
    // game minutes across two temple rooms), and a party standing on a steep outdoor bank slides
    // downhill for every tick it spends turning (measured on the crossing to pad 453: with
    // keyboard turns - anywhere in the walk, coarse bursts or fine hops - the party ended each leg
    // lower on the bank and never climbed back, 3 runs of 3). `MM8_SCENARIO_KEYBOARD_TURN=1`
    // forces the keyboard turn everywhere for a comparison run; `instant=false` asks for it at
    // one call site.
    static const bool keyboardOnly = [] {
        const char *v = std::getenv("MM8_SCENARIO_KEYBOARD_TURN");
        return v && std::string_view(v) == "1";
    }();
    static const bool instantEverywhere = [] {
        const char *v = std::getenv("MM8_SCENARIO_INSTANT_TURN");
        return v && std::string_view(v) == "1";
    }();
    bool instantTurn = !keyboardOnly && (instant || instantEverywhere);
    if (instantTurn) {
        int delta = angleDelta(wantYaw, pParty->_viewYaw);
        if (std::abs(delta) <= 40)
            return;
        pParty->_viewYaw = ((wantYaw % 2048) + 2048) % 2048;
        return;
    }
    for (int turn = 0; turn < 24; turn++) {
        int delta = angleDelta(wantYaw, pParty->_viewYaw);
        if (std::abs(delta) <= 40)
            return;
        PlatformKey key = delta > 0 ? PlatformKey::KEY_LEFT : PlatformKey::KEY_RIGHT;
        game.pressKey(key);
        game.tick(1);
        game.releaseKey(key);
    }
}

// One row per real walking frame: where the party is and what it stands on. A record only - "blocked"
// is the burst's own dry-run verdict in `walkForward`, never a per-tick re-probe here (
// contamination of `collision_state` by actors processed later in the same frame is why).
void logMovementTick() {
    MovementLogEntry entry;
    entry.map = ascii::toLower(pMapTable->pInfos[engine->_currentLoadedMapId].fileName);
    entry.pos = pParty->pos;
    entry.frame = g_watch.frame;
    bool onWater = false;
    int floorFaceId = 0;
    // `ODM_GetFloorLevel` reads OUTDOOR terrain only - indoors, dispatch to `GetIndoorFloorZ`
    // (sectorHint=0 resolves the sector from XY), the same discriminant `engineProbeMove` uses.
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        int sectorHint = 0;
        float floorZ = GetIndoorFloorZ(pParty->pos, &sectorHint, &floorFaceId);
        entry.floorZ = (floorZ != -30000 && floorZ != -29000) ? floorZ : entry.pos.z;
    } else {
        entry.floorZ = ODM_GetFloorLevel(pParty->pos, &onWater, &floorFaceId);
        entry.onWater = onWater;
    }
    entry.floorFaceId = pParty->floor_face_id;
    observeEvents();  // catch a change (damage, a hostile crossing R, a map/screen flip) as it happens
    g_movementLog.push_back(std::move(entry));
}

void writeMovementLog(const std::filesystem::path &dir) {
    if (g_movementLog.empty())
        return;
    std::ofstream out(dir / "movement-log.ndjson", std::ios::binary);
    for (const MovementLogEntry &e : g_movementLog)
        out << fmt::format("{{\"frame\":{},\"x\":{:.1f},\"y\":{:.1f},\"z\":{:.1f},\"floor_z\":{:.1f},\"floor_face_id\":{},\"on_water\":{},\"map\":\"{}\"}}\n",
                           e.frame, e.pos.x, e.pos.y, e.pos.z, e.floorZ, e.floorFaceId, e.onWater ? "true" : "false", e.map);
}

bool aboutToLeaveLandForWater(const Vec3f &pos, int viewYaw) {
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR)
        return false;
    // a dry-mesh walk (hunt-set, a party that cannot survive water) never leaves land on purpose. Its last waypoint
    // is the shore, the burst looks 200 ahead into the water and jumped in (Alvar #30: drowned at 10% max HP / 128 ticks).
    if (navmesh::isDry())
        return false;
    bool hereOnWater = false;
    int faceId = 0;
    ODM_GetFloorLevel(pos, &hereOnWater, &faceId);
    if (hereOnWater)
        return false;  // already swimming - no jump needed to keep going
    Vec3f forward{TrigLUT.cos(viewYaw), TrigLUT.sin(viewYaw), 0.0f};
    Vec3f ahead = pos + forward * 200.0f;  // one burst's worth of forward travel
    bool aheadOnWater = false;
    ODM_GetFloorLevel(ahead, &aheadOnWater, &faceId);
    return aheadOnWater;
}

// mirrors `Party::giveFallDamage` (Party.cpp) exactly - the walker's own guard has to
// agree with the engine's own damage formula, never a threshold of its own invention. Deliberately
// conservative where it can't be exact: `receiveDamage` may reduce this further (resistances), so
// treating the raw formula as the damage taken can only make a survivable drop look LESS safe, never
// more.
bool fallIsSurvivable(int distance) {
    if (distance <= 0)
        return true;
    for (Character &player : pParty->pCharacters) {
        if (player.GetMaxHealth() <= 0)
            continue;  // not a real party slot
        // a member who is already dead cannot be killed by this fall; with hp 0 the check below is false for
        // any distance, so one corpse vetoed every route drop (dst --survivable step 56, Alexis).
        if (player.conditions.hasAny({CONDITION_DEAD, CONDITION_ERADICATED}))
            continue;
        if (player.wearsEnchantedItem(ITEM_ENCHANTMENT_OF_FEATHER_FALLING) || player.wearsItem(ITEM_ARTIFACT_HERMES_SANDALS))
            continue;  // immune, exactly like `giveFallDamage` itself
        int damage = static_cast<int>((distance) * (uint64_t)(player.GetMaxHealth() / 10)) / 256;
        if (player.GetHealth() - damage <= 0)
            return false;
    }
    return true;
}

// a normal burst's `kProbeSettleTicks` (30) is tuned to confirm an ordinary ledge-edge
// landing, not to watch a real dungeon-scale plunge all the way down - `simulatePartySteps` stops
// early once landed, so a generous window here costs nothing when the fall is short and only
// matters when it genuinely is not. Only ever consulted for a leg the sector graph itself flagged
// as its own drop (`allowSurvivableDrop`), never for ordinary walking.
constexpr int kRouteDropSettleTicks = 400;

bool routeDropIsSafeToTake(int ticks, bool jump, const PartyStepResult &shortSim) {
    if (!shortSim.airborne)
        return fallIsSurvivable(shortSim.effects.fallDamageDistance);
    PartyStepInput input;
    input.forward = true;
    input.jump = jump;
    PartyStepResult deep = simulatePartySteps(pParty->pos, pParty->_viewYaw, input, ticks, kRouteDropSettleTicks);
    if (deep.airborne)
        return false;  // even a generous settle window never saw it land - not a drop, a bottomless one
    return fallIsSurvivable(deep.effects.fallDamageDistance);
}

// the final goal of the walk-route call in progress (null outside one). The riding-car shortcut ends a walk "at the
// goal"; for a route's intermediate waypoints that was wrong - the car top's leg goal (-160,640) sat inside 2x the leg's 150 u
// tolerance of the boarding point, so the party never stepped off the rim it boarded on (Castle of Fire default lane).
// Only a route's own leg walk toward an intermediate waypoint, while the route's FINAL goal is still out of the ride's reach, is exempt: when
// the final goal is within 2x tolerance too (boarding a car AT the destination) the ride, not the walk, goes on, and the off-mesh approach
// steps and other verbs keep the shortcut (the survivable lane and the pinned teleport-start route rely on it).
const Vec3f *g_routeFinalGoal = nullptr;
float g_routeFinalTolerance = 0.0f;
bool g_inRouteLegWalk = false;
// how far the party stood from the nearest plain opener face of the door `openIndoorDoorIfClosed` last tried, after
// its attempt to walk there (-1 = the door has none). Read by the plan-time door check to tell "not reached yet" from "unreachable".
float g_lastDoorOpenerUnits = -1.0f;
Vec3f g_lastDoorOpenerCenter{};   // ...and the centre of that opener face
bool g_walkingToOpener = false;   // set while navOpenDoorsAndReplan walks the route to a far opener (no nesting)
std::map<uint32_t, int> g_openerWalkTries;  // (map id << 16 | door id) -> opener walks started, capped
// a door that travels 768+ units vertically is a ride-car (a lift the party can stand on and be carried by, see partyRidesMovingCar).
bool isRideCar(const BLVDoor &door) { return door.moveLength >= 768 && std::abs(door.direction.z) > 0.5f; }

// the ride-car door a step onto face event `eventId` would send - the door its own program toggles (EVENT_ChangeDoorState).
// -1 for any other event.
int rideCarDoorToggledBy(int eventId) {
    if (eventId == 0 || uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor || !engine->_localEventMap.hasEvent(eventId))
        return -1;
    for (const EvtInstruction &ins : engine->_localEventMap.function(eventId)) {
        if (ins.opcode != EVENT_ChangeDoorState)
            continue;
        auto door = std::ranges::find(pIndoor->doors, static_cast<uint32_t>(ins.data.door_descr.door_id), &BLVDoor::doorId);
        if (door != pIndoor->doors.end() && isRideCar(*door))
            return ins.data.door_descr.door_id;
    }
    return -1;
}

// a car the party would step onto from outside, while it rests at its top (DOOR_CLOSED, where the next toggle sends it DOWN) and
// stands away from the call's final goal. The party standing on the car already is a ride it chose; a car AT the goal is the boarding the
// goal wants (column 72 down to its destination). Measured boarding pins (column 71 up from its bottom, DOOR_OPEN) are not at rest on top.
constexpr float kRideCarAtGoalReach = 256.0f;  // planar reach from the goal to the nearest car face centre counted as "at the goal"
const Vec3f *g_approachFinalGoal = nullptr;    // the go-to goal an off-mesh approach is walking toward (approachOffMeshGoal)

// `standingOnFaceId` is the party's floor face before the burst: the dry run moves `floor_face_id` as it steps, so it is no longer the start face.
bool rideCarStepRefused(int doorId, const Vec3f &goal, int standingOnFaceId) {
    auto door = std::ranges::find(pIndoor->doors, static_cast<uint32_t>(doorId), &BLVDoor::doorId);
    if (door == pIndoor->doors.end() || door->state != DOOR_CLOSED || !isRideCar(*door))
        return false;
    for (int j = 0; j < door->numFaces; j++)
        if (door->pFaceIDs[j] == standingOnFaceId)
            return false;  // already on the car
    float nearest = std::numeric_limits<float>::max();
    for (int j = 0; j < door->numFaces; j++)
        nearest = std::min(nearest, planarDistance(pIndoor->faces[door->pFaceIDs[j]].boundingBox.center(), goal));
    return nearest > kRideCarAtGoalReach;
}

// the go-to call in progress had its off-mesh approach refused by the engine probe for a harmful fall (its goal is the
// call's goal). The call's fallback legs have no route to that goal, and their partial route walks the rim the approach was refused
// on (Castle of Fire step 22: refused for `fall 1193`, then a 5-frame burst stepped off the car top, `[FallEvent] distance=1215`).
// While this is set, a harmful drop the dry run predicts is cut back by kRefusedFallMarginTicks, not taken on its exact frame.
// Measured (Castle of Fire card step 22, movement-log.ndjson, 9af60816): a 5-tick burst at ~54 u a tick went airborne on its 5th tick
// (0-based index 4), where the dry run had predicted index 5 - the real edge came one frame early. The dry run starts from rest
// (simulatePartySteps zeroes the party's velocity) and the real burst carries the walk's speed, which fits that gap.
// ponytail: one frame, measured on one edge. Upgrade path: a dry run seeded with the party's real velocity (src/Engine/PartyStep.cpp).
bool g_fallRefusedForGoal = false;
constexpr int kRefusedFallMarginTicks = 1;

// set while execWalkRouteOnce's wedged-call shuffle walks (see there). A drop the engine charges nothing for (< 512 u)
// is still a one-way trip when it lands well below the navmesh and no engine walk leads from the landing up to it: M17 step
// 139, Plane of Fire - the shuffle's 1-frame burst stepped off the plateau lip (-978,-17000,3060) -> (-923,-16945,3020) over a
// floor at 2756 (its dry run read 3026, held up by a hovering Fire Elemental's body), and from there the leg back up was gone
// (no-route). Every other drop the shuffle took before is kept (see oneWayDropOffMesh) - the corpus needs them (Church of Eep,
// Castle of Fire: refusing them failed six fast-tier tests, measured).
bool g_shuffleRefusesOneWayDrops = false;
constexpr float kOneWayDropSlack = 64.0f;  // ponytail: two of the engine's 32 u close-to-ground steps; measured on M17 step 139 only

// One-way: the navmesh nearest the landing is well ABOVE it (a cliff face under the lip) and the engine cannot walk the party up
// to it. Measured rises: M17 step 139 landing 2805 -> mesh 3063 (258, the walk back stalls at 2766) and the test's 2777 -> 3104
// (327) are one-way; Castle of Fire 3761 -> 3848 (87) and 3512 -> mesh below it are drops master takes and recovers from.
constexpr float kOneWayRise = 2.0f * kOneWayDropSlack;  // ponytail: between the measured 87 (kept) and 258 (one-way)

bool oneWayDropOffMesh(const Vec3f &landing) {
    navmesh::SnapResult snap = navmesh::snapToMesh(landing);
    if (!snap.onMesh || snap.point.z - landing.z <= kOneWayRise)
        return false;
    float back = planarDistance(landing, snap.point);
    if (back < pParty->radius)
        return true;  // the mesh is straight overhead: a wall, not a walk
    EngineMoveProbe ret = engineProbeMove(landing, snap.point, back);
    return !ret.passable() || ret.position.z < snap.point.z - kOneWayDropSlack;
}

int safeWalkTicksAhead(int ticks, bool jump, const Vec3f *goal, float goalTolerance, bool allowSurvivableDrop) {
    if (ticks <= 0)
        return 0;
    PartyStepInput input;
    input.forward = true;
    input.jump = jump;
    int firstAirborneTick = -1;
    int closestTick = -1;
    int firstTrapTick = -1;
    // a step that sends a ride-car the party is not on, while the call's final goal is not at that car (see rideCarStepRefused).
    int firstCarTick = -1, firstCarDoor = -1, firstCarEvent = 0;
    const Vec3f *carGoal = g_routeFinalGoal ? g_routeFinalGoal : g_approachFinalGoal;
    const int standingOnFaceId = pParty->floor_face_id;
    float closest = goal ? distance3D(pParty->pos, *goal) : 0.0f;
    std::vector<Vec3f> tickPos;  // where each held-key frame leaves the party
    std::vector<int> tickFloorFace;  // and the floor face it stands on there
    PartyStepResult sim = simulatePartySteps(
        pParty->pos, pParty->_viewYaw, input, ticks, kProbeSettleTicks,
        [&](int tick, const Vec3f &pos, bool airborne, const PartyMotionEffects &effects) {
            if (tick < ticks) {
                tickPos.push_back(pos);
                tickFloorFace.push_back(pParty->floor_face_id);  // the dry run's party, mid-simulation
            }
            if (airborne && firstAirborneTick < 0)
                firstAirborneTick = tick;
            // a floor tile that teleports the party back inside the map is not ground - stop short of it.
            if (firstTrapTick < 0 && eventIsSameMapTeleport(effects.faceEvent))
                firstTrapTick = tick;
            if (firstCarTick < 0 && carGoal) {
                int carDoor = rideCarDoorToggledBy(effects.faceEvent);
                if (carDoor >= 0 && rideCarStepRefused(carDoor, *carGoal, standingOnFaceId)) {
                    firstCarTick = tick;
                    firstCarDoor = carDoor;
                    firstCarEvent = effects.faceEvent;
                }
            }
            if (goal && tick < ticks && distance3D(pos, *goal) < closest) {
                closest = distance3D(pos, *goal);
                closestTick = tick;
            }
            return true;
        });
    g_lastExpectedTravelPerTick = sim.expectedTravelPerTick;
    g_lastDryRunCollision = sim.collidedWith;
    g_lastDryRunCollisionAt = sim.collidedAt;
    if (sim.noFloor)
        return ticks;
    int safe = ticks;
    // a running step is longer than a small tolerance, so a burst that passes the goal within one step ends there too.
    // ponytail: the player's party only, the quest cards were proven on bursts that run past such a goal. Upgrade = re-prove the corpus.
    const float goalReach = playersParty() ? std::max(goalTolerance, sim.expectedTravelPerTick) : goalTolerance;
    if (goal && closestTick >= 0 && closestTick + 1 < ticks && closest <= goalReach)
        safe = std::max(1, closestTick);  // the frame after the key goes up still coasts one step
    // a touch ends Invisibility, so the player's go-to lets the key go before the frame that presses against a living body.
    g_bodyAheadOfInvisibleParty.clear();
    if (playerGoToHandsBackAtContact() && pParty->Invisible() && sim.collidedWith.type() == OBJECT_Actor) {
        int pressed = 0;
        while (pressed < static_cast<int>(tickPos.size()) && planarDistance(tickPos[pressed], sim.collidedAt) > 1.0f)
            pressed++;
        safe = std::min(safe, std::max(0, pressed - 1));
        if (safe == 0) {
            const Actor &body = pActors[sim.collidedWith.id()];
            g_bodyAheadOfInvisibleParty = fmt::format("{} at ({:.0f},{:.0f},{:.0f})", actorTypeName(body), body.pos.x, body.pos.y, body.pos.z);
            return 0;
        }
    }
    if (firstTrapTick >= 1 && firstTrapTick - 1 < safe) {  // the callback runs after each step: the frame that stepped on it is firstTrapTick - 1 (0-based)
        MM_INFO("[ScenarioReplay] walkForward: {} frames ahead the party would step on a teleport-back floor (ev{}) - walking {} of {}",
                     firstTrapTick, sim.effects.faceEvent, firstTrapTick - 1, ticks);
        safe = firstTrapTick - 1;
    }
    if (firstCarTick >= 1 && firstCarTick - 1 < safe) {  // same frame rule as the teleport trim above
        MM_INFO("[ScenarioReplay] walkForward: {} frames ahead the party would step onto ride-car {} (ev{}) away from its goal - walking {} of {}",
                     firstCarTick, firstCarDoor, firstCarEvent, firstCarTick - 1, ticks);
        safe = firstCarTick - 1;
    }
    if (sim.airborne || sim.effects.fallDamageDistance > 0) {
        int beforeTheDrop = firstAirborneTick < 0 ? ticks : firstAirborneTick;
        if (g_fallRefusedForGoal)  // stop the margin short of the predicted edge (see g_fallRefusedForGoal)
            beforeTheDrop = std::max(0, beforeTheDrop - kRefusedFallMarginTicks);
        // this leg is the sector graph's OWN drop - never set for free-form walking - so a
        // survivable landing is taken for real instead of being cut short like any other ledge.
        bool takeTheDrop = allowSurvivableDrop && routeDropIsSafeToTake(ticks, jump, sim);
        if (takeTheDrop) {
            // the goal-based trim above (`closestTick`) measures 3D distance against a
            // goal that is normally pinned to the party's CURRENT z (the coarse drop-taking walk's
            // own "aim at the XY only" idiom - see its call site) - the instant the party goes
            // airborne, z diverges from that pinned value and 3D distance only GROWS, so the
            // "closest" tick the loop above ever recorded is always the one right BEFORE the fall,
            // not through it. Left as `closestTick`, taking the drop was a no-op: this leg still got
            // cut short at the edge, every burst, forever (measured: stalled 54, then 435, units
            // short, z never leaving the hall floor). Taking the drop means walking the FULL
            // requested ticks, through the fall, overriding that trim entirely.
            safe = ticks;
            MM_INFO("[ScenarioReplay] walkForward: taking the route's own drop ({} units down) - survivable",
                         sim.effects.fallDamageDistance);
        } else if (beforeTheDrop < safe) {
            safe = beforeTheDrop;
            MM_INFO("[ScenarioReplay] walkForward: {} frames ahead the party would {} - walking {} of {}",
                         beforeTheDrop, sim.airborne ? "still be falling"
                                                     : fmt::format("land {} units down and be hurt", sim.effects.fallDamageDistance),
                         safe, ticks);
        }
    }
    // A frame that brings the party down onto a floor too steep to stand on starts a slide off it, and no frame of the slide reads as
    // airborne. The hub of the Earth Lord's prison (d39) ends in such a bevel, over the pit floor 1200 units down.
    if (playersParty() && !allowSurvivableDrop && safe > 0 && uCurrentlyLoadedLevelType == LEVEL_INDOOR && pIndoor) {
        auto tooSteep = [](int faceId) {
            if (faceId < 0 || static_cast<size_t>(faceId) >= pIndoor->faces.size())
                return false;
            const BLVFace &face = pIndoor->faces[faceId];
            const float nz = face.facePlane.normal.z;
            return nz > 0.0f && nz < 0.70767211914f && !IsIndoorFaceSlopeExempt(engine->_currentLoadedMapId, faceId, face) &&
                   !(face.Invisible() && face.polygonType == POLYGON_InBetweenFloorAndWall);  // the engine's too-steep test (Collisions.cpp)
        };
        constexpr float kFallDrop = 512.0f;  // the engine deals fall damage past this drop (Indoor.cpp)
        float landingZ = sim.end.z;
        if (sim.airborne) {
            for (int t = std::max(firstAirborneTick, 0); t < static_cast<int>(tickFloorFace.size()); t++)
                if (tickFloorFace[t] >= 0 && static_cast<size_t>(tickFloorFace[t]) < pIndoor->faces.size())
                    landingZ = std::min(landingZ, static_cast<float>(pIndoor->faces[tickFloorFace[t]].boundingBox.z1));  // the floor under a fall still under way
        }
        if (firstAirborneTick >= 0 && firstAirborneTick < safe && landingZ < pParty->pos.z - kFallDrop) {
            MM_INFO("[ScenarioReplay] walkForward: {} frames ahead the party would fall {:.0f} units - walking {} of {}", firstAirborneTick + 1,
                    pParty->pos.z - landingZ, firstAirborneTick, safe);
            safe = firstAirborneTick;
        }
        // The hub of the Earth Lord's prison (d39) ends at a rim over the pit floor 1200 units down. A frame past the edge of the
        // floor face, held up only by the party's radius, is where every later step starts as a fall. Only a dry run that does fall
        // is cut this way, a frame past the edge of one floor face onto a ramp or a step beside it is no rim.
        const bool fallAhead = firstAirborneTick >= 0 && landingZ < pParty->pos.z - kFallDrop;
        for (int t = 0; fallAhead && !jump && t < safe && t < static_cast<int>(tickFloorFace.size()); t++) {
            const int face = tickFloorFace[t];
            if (face < 0 || static_cast<size_t>(face) >= pIndoor->faces.size())
                continue;
            const Vec3f &at = tickPos[t];
            if (pIndoor->faces[face].Contains(at, MODEL_INDOOR, 0, FACE_XY_PLANE))
                continue;
            int sector = 0, floorFace = -1;
            const float under = GetIndoorFloorZ(at, &sector, &floorFace);
            if (under < at.z - kFallDrop) {
                MM_INFO("[ScenarioReplay] walkForward: {} frames ahead the party would stand past the edge of face {} over a floor {:.0f} units "
                        "down - walking {} of {}", t + 1, face, at.z - under, t, safe);
                safe = t;
                break;
            }
        }
        if (safe > 0 && !tooSteep(standingOnFaceId)) {
            for (int t = 0; t < safe && t < static_cast<int>(tickFloorFace.size()); t++) {
                if (tickPos[t].z < pParty->pos.z - 1.0f && tooSteep(tickFloorFace[t])) {
                    MM_INFO("[ScenarioReplay] walkForward: {} frames ahead the party would step down onto face {}, too steep to stand on - walking {} of {}",
                            t + 1, tickFloorFace[t], t, safe);
                    safe = t;
                    break;
                }
            }
        }
    }
    // the floor under the burst's end, not its z - a body can hold the party up over the drop for the dry run.
    if (g_shuffleRefusesOneWayDrops && safe > 0) {
        const float startZ = pParty->pos.z;
        PartyStepResult cut = simulatePartySteps(pParty->pos, pParty->_viewYaw, input, safe, kProbeSettleTicks);
        Vec3f landing{cut.end.x, cut.end.y, std::min(cut.end.z, floorUnderPoint(cut.end))};
        if (landing.z < startZ - kOneWayDropSlack && oneWayDropOffMesh(landing)) {
            int keep = 0;
            while (keep < safe && keep < static_cast<int>(tickPos.size()) && floorUnderPoint(tickPos[keep]) >= startZ - kOneWayDropSlack)
                keep++;
            MM_INFO("[ScenarioReplay] walkForward: the shuffle's burst would land at ({:.0f},{:.0f},{:.0f}), a one-way drop under the "
                         "navmesh - walking {} of {}", landing.x, landing.y, landing.z, keep, safe);
            safe = keep;
        }
    }
    // the shuffle must not leave the party where no sector holds it. M17 step 67, Castle of Fire: the free direction
    // (bearing 315 from (-2177,2707,1158)) probed "passable" - a 39 u drop, no fall damage - onto floor at z~1119 that
    // IndoorLocation::GetSector cannot resolve, and the next frame aborted in BLVRenderParams::Reset (Indoor.cpp:175, 10/10 runs).
    // Cut the burst before the first frame that leaves every sector, and refuse it whole if it only lands out there.
    if (g_shuffleRefusesOneWayDrops && safe > 0 && uCurrentlyLoadedLevelType == LEVEL_INDOOR && pIndoor) {
        int keep = 0;
        while (keep < safe && keep < static_cast<int>(tickPos.size()) && pIndoor->GetSector(tickPos[keep]) != 0)
            keep++;
        if (keep >= safe) {
            PartyStepResult cut = simulatePartySteps(pParty->pos, pParty->_viewYaw, input, safe, kProbeSettleTicks);
            if (pIndoor->GetSector(cut.end) == 0)
                keep = 0;
        }
        if (keep < safe) {
            MM_INFO("[ScenarioReplay] walkForward: the shuffle's burst would leave every sector (z {:.0f}) - walking {} of {}",
                         pParty->pos.z, keep, safe);
            safe = keep;
        }
    }
    return safe;
}

// standing on the floor face of a lift car that is moving right now. A car is a door that travels far along z; an
// ordinary door the walker just opened (Eep door 71 travels 512) is not. A settled door's face is ordinary floor for every other leg.
bool partyRidesMovingCar() {
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor)
        return false;
    for (const BLVDoor &door : pIndoor->doors) {
        if ((door.state != DOOR_OPENING && door.state != DOOR_CLOSING) || std::abs(door.direction.z) <= 0.5f || door.moveLength < 768)
            continue;
        for (int j = 0; j < door.numFaces; j++)
            if (door.pFaceIDs[j] == pParty->floor_face_id)
                return true;
    }
    return false;
}

bool rideEndsWalkAt(const Vec3f &goal, float tolerance) {
    // ...and a final goal far BELOW the party means the car (door 72 down to the pit) is the way there: ridden out, as before.
    // and only a COARSE leg (the lookahead's 150 u soft-corner tolerance, whose 2x zone is wider than the car): the exemption firing on the
    // fine 12/40 u corner legs of the same rides changed their timing and, through the chaotic Fire Elemental fight in the pit, made the slab-stair
    // pin's first leg overshoot the stair (walkForward trim samples 78 u steps against a 40 u tolerance) and fall off it.
    if (g_inRouteLegWalk && tolerance >= 150.0f && g_routeFinalGoal && planarDistance(*g_routeFinalGoal, goal) > 1.0f &&
        planarDistance(pParty->pos, *g_routeFinalGoal) > 2.0f * g_routeFinalTolerance && g_routeFinalGoal->z > pParty->pos.z - 200.0f)
        return false;
    return partyRidesMovingCar() && planarDistance(pParty->pos, goal) <= 2.0f * tolerance;
}

// One burst of real key presses: `ticks` frames of KEY_UP (plus the jump key when the step leaves
// land for water, see `aboutToLeaveLandForWater`), then the release and the frame that follows it.
// The burst is first run dry (`safeWalkTicksAhead`) and cut back to the frames before the party
// would leave the floor - refused outright, `g_lastTickBlocked`, when not even one frame is safe.
// Every mover in this file walks through here, so the fight path that turns the party at an actor
// and the local detour that steers frame by frame get the same guard as a plain burst, along the
// direction the party is actually facing.
// `go-to`'s opt-in `max_game_ticks` slice, armed by `WalkTickBudgetScope` (below `walkDeadlinePassed`). Unarmed it
// is the far-future sentinel, so nothing here changes. Read per FRAME by `walkForward`: a burst is `ticks` frames of ~12.8
// game ticks each, and a slice must end within one frame of its budget, not one burst past it.
Time g_walkTickDeadline = Time::fromTicks(std::numeric_limits<int64_t>::max() / 4);
bool walkTickSliceEnded() { return pParty->GetPlayingTime() >= g_walkTickDeadline; }

// one `[RideTrace]` row for the tick that just ran, while chain steps g_rideTraceSteps are running. Read-only:
// the party, the two columnar doors (71 and 72, with their vertex z range = car top/bottom), and the collision state.
// `vel` is the input velocity the tick integrated (keys and jumps set it; a zero xy with a moving pos = a non-key cause).
void rideTraceRow(const char *driver) {
    if (g_rideTraceStep < g_rideTraceSteps.first || g_rideTraceStep > g_rideTraceSteps.second)
        return;
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor)
        return;
    auto carRow = [](int doorId) {
        auto door = std::ranges::find(pIndoor->doors, static_cast<uint32_t>(doorId), &BLVDoor::doorId);
        if (door == pIndoor->doors.end())
            return fmt::format("d{}:none", doorId);
        float zLo = std::numeric_limits<float>::max(), zHi = std::numeric_limits<float>::lowest();
        for (int j = 0; j < door->numVertices; j++) {
            zLo = std::min(zLo, pIndoor->vertices[door->pVertexIDs[j]].z);
            zHi = std::max(zHi, pIndoor->vertices[door->pVertexIDs[j]].z);
        }
        return fmt::format("d{}:state{}:z[{:.0f},{:.0f}]:dir({:.2f},{:.2f},{:.2f})", doorId,
                           static_cast<int>(std::to_underlying(door->state)), zLo, zHi, door->direction.x, door->direction.y,
                           door->direction.z);
    };
    int sectorHint = 0, faceId = -1;
    float floorZ = GetIndoorFloorZ(pParty->pos, &sectorHint, &faceId);
    MM_INFO("[RideTrace] step {} drv {} pos ({:.1f},{:.1f},{:.1f}) vel ({:.1f},{:.1f},{:.1f}) floorZ {:.1f} floorFace {} "
                 "sector {} hpid {} pid {} {} {}",
                 g_rideTraceStep, driver, pParty->pos.x, pParty->pos.y, pParty->pos.z, pParty->velocity.x, pParty->velocity.y,
                 pParty->velocity.z, floorZ, faceId, pBLVRenderParams->uPartySectorID, describeCollision(collision_state.horizontalPid),
                 describeCollision(collision_state.pid), carRow(71), carRow(72));
}

// every engine tick (EngineController::tick's observer), not only the walker's own, so no tick in a step is missed.
static const bool s_rideTraceInstalled = [] {
    if (g_rideTraceSteps.first <= g_rideTraceSteps.second)
        g_engineTickObserver = [] { rideTraceRow("tick"); };
    return true;
}();

void walkForward(EngineController &game, int ticks, const Vec3f *goal, float goalTolerance,
                 bool leaveScreensOpen, bool allowSurvivableDrop) {
    g_lastTickBlocked = false;
    g_lastBurstRefused = false;
    bool jumpForWater = g_navForceJump || aboutToLeaveLandForWater(pParty->pos, pParty->_viewYaw);
    int safeTicks = safeWalkTicksAhead(ticks, jumpForWater, goal, goalTolerance, allowSurvivableDrop);
    if (safeTicks <= 0) {
        g_lastTickBlocked = true;
        g_lastBurstRefused = true;
        MM_INFO("[ScenarioReplay] walkForward: not walking off the ledge at ({:.0f},{:.0f},{:.0f})",
                     pParty->pos.x, pParty->pos.y, pParty->pos.z);
        return;
    }
    ticks = safeTicks;
    Vec3f burstStart = pParty->pos;
    Pid namedDuringBurst{};
    game.pressKey(PlatformKey::KEY_UP);
    if (jumpForWater)
        game.pressKey(PlatformKey::KEY_X);  // GameConfig.h: default outdoor Jump key
    for (int i = 0; i < ticks && !walkTickSliceEnded(); i++) {
        // reproduce the engine's own head call (Indoor.cpp `BLV_ProcessPartyActions`
        // ~1552-1562) from the test side BEFORE the tick runs, so a recon test can attribute a
        // frozen party to a named branch without any src/ instrumentation. Opt-in and read-only.
        Vec3f beforeTickBranchProbe{};
        bool tickBranchIndoor = g_recordTickBranchCounts && uCurrentlyLoadedLevelType == LEVEL_INDOOR;
        if (tickBranchIndoor) {
            beforeTickBranchProbe = pParty->pos;
            int sectorHint = pBLVRenderParams->uPartySectorID;
            int faceId = -1;
            float floorZ = GetIndoorFloorZ(beforeTickBranchProbe + Vec3f(0, 0, pParty->radius), &sectorHint, &faceId);
            bool primaryFailed = floorZ == -30000 || faceId == -1;
            bool fallbackFailed = false;
            if (primaryFailed) {
                g_tickBranchCounts.primaryFailed++;
                int fbSectorHint = sectorHint, fbFaceId = faceId;
                float floorZFallback = GetApproximateIndoorFloorZ(beforeTickBranchProbe + Vec3f(0, 0, pParty->radius),
                                                                    &fbSectorHint, &fbFaceId);
                fallbackFailed = floorZFallback == -30000 || fbFaceId == -1;
                if (fallbackFailed)
                    g_tickBranchCounts.fallbackFailed++;
            }
            if (!fallbackFailed)
                g_tickBranchCounts.reachedCollisionLoop++;
            if (!g_tickBranchCounts.haveFirst) {
                g_tickBranchCounts.firstFloorZ = floorZ;
                g_tickBranchCounts.firstFaceId = faceId;
                g_tickBranchCounts.firstSectorHint = pBLVRenderParams->uPartySectorID;
                g_tickBranchCounts.haveFirst = true;
            }
        }
        game.tick(1);
        if (tickBranchIndoor) {
            g_tickBranchCounts.ticks++;
            if (planarDistance(beforeTickBranchProbe, pParty->pos) > 0.5f)
                g_tickBranchCounts.movedNonZero++;
        }
        logMovementTick();
        // boarded the car at the shaft bottom - it carries the party up; walking on slides it into the plate/wall (ev16 toggle).
        if (goal && rideEndsWalkAt(*goal, goalTolerance))
            break;
        // A frame the engine reports a collision on is a blocked frame, named by a fresh party-scoped
        // probe along the party's facing - `collision_state` is one global shared with every actor's
        // AI moved later in the same frame, so the raw pid is a cue, never the name. Per
        // frame, not once at the end: a door touched at an angle is slid off within the burst, and a
        // probe from where the slide ended names the wall beside it (measured: Smuggler's Cove's
        // door#52 read as face#2089 and was never opened).
        if (collision_state.pid) {
            Vec3f forward{TrigLUT.cos(pParty->_viewYaw), TrigLUT.sin(pParty->_viewYaw), 0.0f};
            EngineMoveProbe partyProbe = engineProbeMove(pParty->pos, pParty->pos + forward, kTraversabilityCellSize);
            if (partyProbe.collidedWith) {
                g_lastTickBlocked = true;
                namedDuringBurst = partyProbe.collidedWith;
                g_lastNonEmptyCollision = partyProbe.collidedWith;
            }
        }
    }
    game.releaseKey(PlatformKey::KEY_UP);
    if (jumpForWater)
        game.releaseKey(PlatformKey::KEY_X);
    // a slice that ended mid-burst is the budget's end - it does not get the settling frame too.
    if (!walkTickSliceEnded())
        game.tick(1);
    // A burst that covered less than half of what the keys asked for by the engine's own speed formula
    // is blocked - the same rule `engineProbeMove` judges a probe by. `logMovementTick` above only
    // re-checks a tick whose raw collision state is still the party's own, and an actor processed
    // later in the same frame routinely overwrites it - a party sliding along a wall at a
    // few units a frame walked a whole burst budget away unflagged (measured: 40 replans against one
    // shop wall on the portal-crystal card). The dry run already named what it was pressing against.
    bool shortOfExpected = g_lastExpectedTravelPerTick > 0.0f &&
                           planarDistance(burstStart, pParty->pos) < 0.5f * g_lastExpectedTravelPerTick * ticks;
    if (g_traceBursts)
        MM_INFO("[ScenarioReplay] walkForward: {} of {} frames, ({:.0f},{:.0f},{:.0f}) -> ({:.0f},{:.0f},{:.0f}) moved {:.0f} expected {:.0f}{}{}{}",
                     ticks, safeTicks, burstStart.x, burstStart.y, burstStart.z, pParty->pos.x, pParty->pos.y, pParty->pos.z,
                     planarDistance(burstStart, pParty->pos), g_lastExpectedTravelPerTick * ticks,
                     g_lastTickBlocked ? " tick-blocked" : "", shortOfExpected ? " short" : "",
                     g_lastDryRunCollision ? fmt::format(" dry-run-contact {} at ({:.0f},{:.0f},{:.0f})", describeCollision(g_lastDryRunCollision),
                                                         g_lastDryRunCollisionAt.x, g_lastDryRunCollisionAt.y, g_lastDryRunCollisionAt.z) : "");
    if (shortOfExpected) {
        g_lastTickBlocked = true;
        // Nothing named during the burst (an actor's own move overwrote the pid every frame) - the
        // dry run's contact is what stopped THIS burst; whatever `g_lastNonEmptyCollision` held
        // before is older (measured: a wall face 1300 units back, so the closed door in front of the
        // party was never recognised as a door and never opened).
        if (!namedDuringBurst && g_lastDryRunCollision)
            g_lastNonEmptyCollision = g_lastDryRunCollision;
    }

    // MM8 pops incidental dialogue at you while you walk (S'ton's is on a daily timer, out01.evt
    // event 500). A player presses Escape and keeps going; leaving it open ends the walk on a
    // dialogue screen and the NEXT step then fails with "you are not out in the world right now".
    if (!leaveScreensOpen && current_screen_type != SCREEN_GAME) {
        pressEscapeOrAnswerLeave(game);
        game.tick(2);
    }
}

float planarDistance(const Vec3f &a, const Vec3f &b) {
    float dx = a.x - b.x, dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

// (AC3): a cell on the ground below a raised door is planar-close but not actually
// adjacent to it - arrival against a door face has to account for height too.
float distance3D(const Vec3f &a, const Vec3f &b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

int bearingBucket(float bearingDeg) {
    int b = static_cast<int>(std::lround(bearingDeg / 45.0f)) % 8;
    return b < 0 ? b + 8 : b;
}

// the unwedge shuffle's memory (see ScenarioReplay.h). One process-wide chain: a go-to chain is sequential.
UnwedgeChain g_unwedgeChain;

const char *UnwedgePlan::tactic() const {
    static const char *const kNames[] = {"first-tries", "exclude-bearing", "wide-probe", "replan", "stall"};
    return kNames[level];
}

UnwedgePlan unwedgePlan(UnwedgeChain &chain, int mapId, const Vec3f &goal, const Vec3f &pos) {
    if (chain.mapId != mapId || planarDistance(chain.goal, goal) > 200.0f ||
        planarDistance(chain.anchor, pos) > kUnwedgeProgress) {
        chain = UnwedgeChain{};
        chain.mapId = mapId;
        chain.goal = goal;
        chain.anchor = pos;
    }
    UnwedgePlan plan;
    for (const UnwedgeAttempt &a : chain.attempts) {
        if (std::hypot(a.x - pos.x, a.y - pos.y) > kUnwedgeSameCell)
            continue;
        plan.attemptsHere++;
    }
    plan.level = 0;
    while (plan.level < 4 && plan.attemptsHere >= kUnwedgeLevelAfter[plan.level])
        plan.level++;
    // Exclude only what was tried at THIS level: a wider probe or a longer step is a new tactic, so the bearings that failed
    // narrow may be tried again. An exact reversal (b+4) counts as a repeat of the pair. Level 0 is the old plain shuffle; levels 3 (replan) and
    // 4 (stall, by count only) exclude nothing.
    for (;;) {
        plan.excludeMask = 0;
        for (const UnwedgeAttempt &a : chain.attempts) {
            if (plan.level == 0 || plan.level >= 3 || std::hypot(a.x - pos.x, a.y - pos.y) > kUnwedgeSameCell || a.level != plan.level)
                continue;
            plan.excludeMask |= (1u << a.bearing) | (1u << ((a.bearing + 4) % 8));
        }
        if (plan.excludeMask != 0xffu)
            break;
        plan.level++;  // every bearing already failed at this level: the tactic is spent, escalate now instead of shuffling nowhere
    }
    plan.firstRing = plan.level >= 2 ? 1 : 0;
    plan.shuffle = plan.level >= 3 ? 700.0f : 300.0f;
    return plan;
}

void unwedgeRecord(UnwedgeChain &chain, const Vec3f &pos, int bearing, int level) {
    chain.attempts.push_back({pos.x, pos.y, bearing, level});
}

// (epic P2, AC2): "which way do I go around" - reuses the exact 8-neighbour
// direction enumeration (`kTraversalDi`/`kTraversalDj`) and the `engineProbeMove` primitive
// traversability field samples per cell/edge, evaluated live at the CONTACT position
// rather than replaying a cached field sample (a checkpoint's field can be thousands of units
// stale by the time a stall is read). Doubles the probe distance outward (bounded by `kMaxRings`) if every immediate neighbour is
// blocked (e.g. a corner), so a genuinely boxed-in contact still returns something instead of
// silently reporting "no free direction" at the first ring.
FreeDirection nearestFreeDirection(const Vec3f &from, unsigned excludeMask, int firstRing) {
    constexpr int kMaxRings = 4;
    float probeDistance = kTraversabilityCellSize * 4.0f * static_cast<float>(1 << firstRing);  // 200 units - a step beyond a single field cell
    for (int ring = firstRing; ring < kMaxRings; ring++, probeDistance *= 2.0f) {
        FreeDirection best;
        int bestTurn = 0;
        for (int dir = 0; dir < 8; dir++) {
            Vec2f unit{static_cast<float>(kTraversalDi[dir]), static_cast<float>(kTraversalDj[dir])};
            unit = unit / unit.length();
            Vec3f to{from.x + unit.x * probeDistance, from.y + unit.y * probeDistance, from.z};
            if (excludeMask & (1u << bearingBucket(yawToward(from, to) * 180.0f / 3.14159265f)))
                continue;  // this bearing already failed from here
            EngineMoveProbe probe = engineProbeMove(from, to, probeDistance);
            if (!probe.passable())
                continue;  // a way round that ends in a fall is not a way round
            // Among the free directions, report whichever one the engine actually lets the party
            // travel FARTHEST along - the most open way around. A direction that covers the whole
            // probe is as open as any other that does (the walk stops on the frame it crosses the
            // distance, so "farther" past it is only the frame's own overshoot); between those, the
            // one nearest the party's own current heading - a player steps round toward where they
            // were going, not back the way they came.
            float achieved = std::min(distance3D(from, probe.position), probeDistance);
            int turn = std::abs(angleDelta(yawToGame(yawToward(from, to)), pParty->_viewYaw));
            if (!best.found || achieved > best.distance + 1.0f ||
                (std::abs(achieved - best.distance) <= 1.0f && turn < bestTurn)) {
                best.found = true;
                best.distance = achieved;
                bestTurn = turn;
                float bearing = yawToward(from, to) * 180.0f / 3.14159265f;
                best.bearingDeg = bearing < 0.0f ? bearing + 360.0f : bearing;
                best.x = probe.position.x;
                best.y = probe.position.y;
            }
        }
        if (best.found) {
            if (g_traceBursts)
                MM_INFO("[ScenarioReplay] free direction from ({:.0f},{:.0f}): bearing {:.0f} deg, {:.0f} units to ({:.0f},{:.0f})",
                             from.x, from.y, best.bearingDeg, best.distance, best.x, best.y);
            return best;
        }
    }
    return FreeDirection{};
}

// (E2-F): is the way from the party to the route's last waypoint open - the engine's own probe covers
// it and ends on its feet? A party already standing on the first stair step has its route's end inside the
// leg tolerance, so no leg walked and the call looks wedged; the contact it still holds (face#50, a leaning
// wall beside the stair, not a riser) is not what stopped it, and the free direction from there is straight
// back down the stair (measured: idol card step 18, bearing 180, 459 units away, forty walks).
bool routeEndIsOpenAhead(const Vec3f &end) {
    constexpr float kMinWalk = 30.0f, kMaxProbe = 300.0f;
    // Indoor with a face contact only: outdoors an "open" probe still ended wedged on a slope (measured:
    // MM8.HuntSetAvalonGarrote, 42 firings, party moved 0 and the free-direction shuffle was what un-stuck it).
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR || !g_lastNonEmptyCollision || g_lastNonEmptyCollision.type() != OBJECT_Face)
        return false;
    // A door's own face is the door ladder's business, not a stair (measured: destroy-skeleton-transformer
    // step 101 stood against door#4 and the free-direction shuffle there is part of its green course).
    const ContactGeometry contact = buildContactGeometry(g_lastNonEmptyCollision);
    if (contact.doorId >= 0)
        return false;
    // (W45): only a LEANING face is the stair's wall. A plain vertical wall (normal.z 0) is a real barrier:
    // chain B seg 4 (rescue-the-minotaurs, Balthazar Lair) stood against vertical face#34 with a partial route
    // 83 units on, took this branch once, and the shifted course left seg 5 reaching the Mist pier hours early.
    // Measured: idol face#48 `in-between-ceiling-wall` normal.z -0.71; Balthazar face#34 `wall` normal.z 0.00.
    if (std::abs(contact.normal.z) < 0.1f)
        return false;
    float dist = planarDistance(pParty->pos, end);
    if (dist <= kMinWalk || dist > kMaxProbe)
        return false;
    return engineProbeMove(pParty->pos, end, dist).passable();
}

void noteVisitedSector() {
    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR || !pIndoor)
        return;
    if (g_visitedSectorsMap != engine->_currentLoadedMapId) {
        g_visitedSectorsMap = engine->_currentLoadedMapId;
        g_visitedSectors.clear();
    }
    g_visitedSectors.insert(pIndoor->GetSector(pParty->pos));
}

// the tick slice is read here next to the game-minute deadline, so every leg, fight and stair climb of the walk
// honours it.
bool walkDeadlinePassed() { return pParty->GetPlayingTime() >= g_walkDeadline || walkTickSliceEnded(); }

// arms the tick slice for one `go-to` and puts the previous value back on the way out.
struct WalkTickBudgetScope {
    Time saved;
    explicit WalkTickBudgetScope(int64_t gameTicks) : saved(g_walkTickDeadline) {
        g_walkTickDeadline = pParty->GetPlayingTime() + Duration::fromTicks(gameTicks);
    }
    ~WalkTickBudgetScope() { g_walkTickDeadline = saved; }
};

// Would walking `maxLook` units that way (an unnormalised direction and its length) end in a fall -
// the party still in the air when the frames run out, or landing hard enough for the engine to
// charge it? The same dry run `walkForward` guards its own bursts with, for the movers that hold
// the key themselves (`execMoveToActor`) and for "is it safe to stop and fight here".
bool ledgeAheadRefused(const Vec3f &dir2, float len, float maxLook) {
    if (len <= 1.0f || maxLook <= 0.0f)
        return false;
    Vec3f toward{pParty->pos.x + dir2.x / len * maxLook, pParty->pos.y + dir2.y / len * maxLook, pParty->pos.z};
    bool jump = aboutToLeaveLandForWater(pParty->pos, yawToGame(yawToward(pParty->pos, toward)));
    EngineMoveProbe probe = engineProbeMove(pParty->pos, toward, maxLook, jump);
    if (probe.noFloor || (!probe.airborne && probe.fallDamage == 0))
        return false;
    MM_INFO("[ScenarioReplay] walkTowards: {} within {:.0f} units toward ({:.0f},{:.0f}) - not walking off the ledge",
                 probe.airborne ? "no floor" : fmt::format("a {}-unit fall", probe.fallDamage), maxLook, toward.x, toward.y);
    return true;
}

bool walkTowards(EngineController &game, const Vec3f &goal, float tolerance, int maxBursts, bool *stalled,
                 bool allowSurvivableDrop, const std::function<bool()> &interrupted) {
    if (stalled)
        *stalled = false;
    float startDist = distance3D(pParty->pos, goal);
    if (maxBursts <= 0)
        maxBursts = std::min(1500, static_cast<int>(startDist / 12.0f) + 120);

    int consecutiveBlocked = 0;
    for (int burst = 0; burst < maxBursts; burst++) {
        if (distance3D(pParty->pos, goal) <= tolerance)
            return true;
        if (rideEndsWalkAt(goal, tolerance))
            return true;  // the ride, not the walk, goes on
        if (walkDeadlinePassed()) {
            g_walkDeadlineHit = true;
            return false;
        }

        turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, goal)));
        Vec3f beforeBurst = pParty->pos;
        // `walkForward` runs the burst dry first, cuts it short of any drop and stops it at the goal;
        // a burst it will not take at all is this leg's stall - the field route finds the stair instead.
        walkForward(game, kWalkBurstTicks, &goal, tolerance, /*leaveScreensOpen=*/false, allowSurvivableDrop);
        if (g_traceBursts)
            MM_INFO("[ScenarioReplay] burst {}: ({:.0f},{:.0f},{:.0f}) -> ({:.0f},{:.0f},{:.0f}) yaw {} goal ({:.0f},{:.0f}) left {:.0f}{}{}",
                         burst, beforeBurst.x, beforeBurst.y, beforeBurst.z, pParty->pos.x, pParty->pos.y, pParty->pos.z,
                         pParty->_viewYaw, goal.x, goal.y, distance3D(pParty->pos, goal),
                         g_lastTickBlocked ? " BLOCKED" : "", g_lastBurstRefused ? " refused" : "");
        if (g_lastBurstRefused) {
            if (stalled)
                *stalled = true;
            return false;
        }
        noteVisitedSector();
        reflexTick(game);
        if (interrupted && interrupted())
            return false;

        // steward 2026-09-09: a teleporter pad fired under this burst - the party is somewhere else
        // entirely, and the goal this walk was aiming at is now thousands of units away in the
        // direction it just came from. Keep walking and the party marches straight off the landing
        // into the sea (measured: pad 453 lands at (-21528,-1384); the party was found 4800 units
        // south-east of it in the water, drowning, and every plan from there was poisoned). Eight
        // ticks of walking never move the party a thousand units.
        if (planarDistance(beforeBurst, pParty->pos) > 1000.0f) {
            MM_INFO("[ScenarioReplay] walkTowards: the party jumped {:.0f} units in one burst (a pad fired) - "
                         "stopping here at ({:.0f},{:.0f},{:.0f})", planarDistance(beforeBurst, pParty->pos),
                         pParty->pos.x, pParty->pos.y, pParty->pos.z);
            g_padRides++;
            return false;
        }

        // A burst that pressed against something but still brought the party closer to the goal is
        // a slide along a wall - the way a player rounds a building with the key held - not a stall.
        if (g_lastTickBlocked && distance3D(pParty->pos, goal) < distance3D(beforeBurst, goal) - 1.0f)
            g_lastTickBlocked = false;
        if (g_lastTickBlocked) {
            // Two consecutive blocked bursts (not one - a single tick can clip a corner and
            // recover on its own) - stop this leg and report the stall honestly.
            if (++consecutiveBlocked >= 2) {
                if (stalled)
                    *stalled = true;
                return false;
            }
        } else {
            consecutiveBlocked = 0;
        }
    }
    return distance3D(pParty->pos, goal) <= tolerance;
}

// (binding rule 3): "stuck" is the engine's own collision result for the tick that
// actually stalled - `collision_state.pid`, still holding whatever the last real movement tick
// left in it - never an external ray probe re-searching the world for walls after the fact (four
// rounds of that probe's own "none found within 300 units" verdict, because it was reimplementing
// geometry the engine already knew). `houseNameForModel`/`describeCollision` (defined above) do
// the naming; this just formats the verdict alongside the floor query every prior round also had.
std::string diagnoseStall(const Vec3f &pos, const Vec3f &goal) {
    bool onWater = false;
    int floorFaceId = -1;
    ODM_GetFloorLevel(pos, &onWater, &floorFaceId);
    // (AC2): "which way do I go around" alongside the named obstruction, not just the id.
    FreeDirection freeDir = g_lastNonEmptyCollision ? nearestFreeDirection(pos) : FreeDirection{};
    std::string freeDirText = freeDir.found
        ? fmt::format("; nearest free direction: bearing {:.0f} deg, {:.0f} units", freeDir.bearingDeg, freeDir.distance)
        : "";
    return fmt::format("obstruction at ({:.0f}, {:.0f}, {:.0f}): floor faceId={} (onWater={}); "
                        "{:.0f} units from goal; engine's own last collision at the stall: {}{}",
                        pos.x, pos.y, pos.z, floorFaceId, onWater, distance3D(pos, goal),
                        describeCollision(g_lastNonEmptyCollision), freeDirText);
}

int partyHpNow() {
    int hp = 0;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        if (c.GetMaxHealth() > 0)
            hp += std::max(0, c.GetHealth());
    }
    return hp;
}

int partyMaxHp() {
    int maxHp = 0;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        if (c.GetMaxHealth() > 0)
            maxHp += c.GetMaxHealth();
    }
    return maxHp;
}

bool partyBelowHpFloor() {
    if (pParty->survivableHp > 0)
        return pParty->canActCount() == 0;
    return partyHpNow() <= static_cast<int>(partyMaxHp() * kPartyHpFloorFraction);
}

std::string membersHpLine() {
    std::string line;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        std::string state;
        for (Condition condition : allConditions())
            if (condition != CONDITION_GOOD && c.conditions.has(condition))
                state += (state.empty() ? "" : ", ") + localization->characterConditionName(condition);
        line += fmt::format("{}{} {}/{}{}", i ? ", " : "", c.name, c.GetHealth(), c.GetMaxHealth(), state.empty() ? "" : " (" + state + ")");
    }
    return line;
}

bool partyBelowHalfHp() {
    const int maxHp = partyMaxHp();
    return maxHp > 0 && partyHpNow() * 2 < maxHp;
}

// diagnostic (harness logging only): per member hp + set conditions, the party's environmental flags, and every
// awake hostile within 3000 units with its attack/special/spell ids - splits "hp drained by hits" from "a condition from a
// special attack" from "environmental" when a walk-fight ends in a party wipe. A line repeating the previous one is not logged.
void logWalkFightVitals(const char *tag, const Actor &engaged) {
    std::string members;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        std::string conds;
        for (Condition cond : allConditions())
            if (c.conditions.has(cond))
                conds += fmt::format("{},", std::to_underlying(cond));
        members += fmt::format(" [{}] hp {}/{} cond=({})", i, c.GetHealth(), c.GetMaxHealth(), conds);
    }
    // Lines repeat once per frame in recovery, so each is logged only when its content (the tag aside) changed.
    static std::string lastParty;
    std::string party = fmt::format("water={} burning={} engaged '{}' atk1 type={} {}d{}+{} special={}/{} spell1={} spell2={} |{}",
                 static_cast<bool>(pParty->uFlags & PARTY_FLAG_WATER_DAMAGE), static_cast<bool>(pParty->uFlags & PARTY_FLAG_BURNING),
                 engaged.monsterInfo.internalName, std::to_underlying(engaged.monsterInfo.attack1Type),
                 engaged.monsterInfo.attack1DamageDiceRolls, engaged.monsterInfo.attack1DamageDiceSides, engaged.monsterInfo.attack1DamageBonus,
                 std::to_underlying(engaged.monsterInfo.specialAttackType), engaged.monsterInfo.specialAttackLevel,
                 std::to_underlying(engaged.monsterInfo.spell1Id), std::to_underlying(engaged.monsterInfo.spell2Id), members);
    if (party != lastParty) {
        MM_INFO("[WALK-FIGHT-VITALS] {}: {}", tag, party);
        lastParty = party;
    }
    static std::unordered_set<const Actor *> nearLogged;  // a standing monster flips ai and distance every frame
    for (const Actor &a : pActors) {
        if (a.aiState == AIState::Dead || a.aiState == AIState::Dying || a.aiState == AIState::Removed)
            continue;
        float d = distance3D(pParty->pos, a.pos);
        if (d > 3000.0f || a.monsterInfo.hostilityType == HOSTILITY_FRIENDLY)
            continue;
        std::string line = fmt::format("near '{}' d={:.0f} ai={} hp={} atk1 type={} {}d{}+{} special={}/{} spell1={} spell2={}",
                     a.monsterInfo.internalName, d, std::to_underlying(a.aiState), a.hp, std::to_underlying(a.monsterInfo.attack1Type),
                     a.monsterInfo.attack1DamageDiceRolls, a.monsterInfo.attack1DamageDiceSides, a.monsterInfo.attack1DamageBonus,
                     std::to_underlying(a.monsterInfo.specialAttackType), a.monsterInfo.specialAttackLevel,
                     std::to_underlying(a.monsterInfo.spell1Id), std::to_underlying(a.monsterInfo.spell2Id));
        const bool isNew = nearLogged.insert(&a).second;
        if (isNew)  // once per actor per process, the engaged actor's hp per swing is in the swing lines
            MM_INFO("[WALK-FIGHT-VITALS]   {}", line);
    }
}

bool swingWindowStalled(int hpAtWindowStart, int hpNow) {
    return hpNow >= hpAtWindowStart;
}

int deriveSwingCeiling(int hpRemaining, int swingsSoFar, int hpDealtSoFar, int minCeiling, int maxCeiling) {
    float ratePerSwing = static_cast<float>(hpDealtSoFar) / static_cast<float>(swingsSoFar);
    int neededMore = static_cast<int>(std::ceil(static_cast<float>(hpRemaining) / ratePerSwing));
    return std::clamp(swingsSoFar + neededMore, minCeiling, maxCeiling);
}

// set by `execMoveToActor` when the approach itself cannot close on the actor (a hovering/vertical gap, a
// blocked or dropped line) - as opposed to a spent time budget. Read by `fightBlockingActorIfHostile` right after.
static bool g_moveToActorUnreachable = false;

FightOutcome fightBlockingActorIfHostile(EngineController &game, ReplayContext &ctx, int *fightsFought, std::string *gapReason) {
    Pid pid = g_lastNonEmptyCollision;
    if (!pid || pid.type() != OBJECT_Actor || pid.id() < 0 || static_cast<size_t>(pid.id()) >= pActors.size())
        return FightOutcome::NoHostile;
    Actor &actor = pActors[pid.id()];
    if (actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY)
        return FightOutcome::NoHostile;
    // NOT excluding `Fleeing` here (unlike the mid-fight resolution check below): measured live,
    // a hostile actor can sit in `Fleeing` at rest, still physically in the party's path, for as
    // long as the party keeps trying to walk through it (Dagger Wound Island's "Wimpy Pirate
    // Warrior Male B" - aiState already 7/Fleeing at the very first stall, after 22380 units and
    // two full attempts of real walking, never once vacating the cell on its own). Only a truly
    // gone actor (dead/dying/removed) is not worth engaging.
    if (actor.aiState == AIState::Dead || actor.aiState == AIState::Dying || actor.aiState == AIState::Removed)
        return FightOutcome::NoHostile;  // stale collision entry - nothing live left to fight

    std::string actorName = actorTypeName(actor);

    // an actor an earlier fight proved undamageable is weather - walk on, do not re-engage it on a go-to re-issue.
    const std::pair<int, int> undamageableKey{static_cast<int>(engine->_currentLoadedMapId), pid.id()};
    if (g_undamageableActors.contains(undamageableKey))
        return FightOutcome::NoHostile;
    // ... and so is, for now, an actor that has eaten its cumulative game-minute cap over earlier engagements. A cap
    // disengage only counts if the walk then makes progress: path-blockers are defined by behaviour. The walk stalling against the
    // same actor AGAIN (this function is only entered on a stall) proves it blocks the route - re-admit it with no cap, fight to the kill.
    if (g_cappedActors.erase(undamageableKey)) {
        MM_INFO("[WALK-FIGHT] actor '{}' stalls the walk again after its cap disengage - a path-blocker, re-admitted with no cap.",
                     actorTypeName(actor));
        g_uncappedActors.insert(undamageableKey);
    }
    if (fineSwingWait() && !g_uncappedActors.contains(undamageableKey) && g_actorFightMinutes[undamageableKey] >= kActorFightMinuteCap) {
        MM_INFO("[WALK-FIGHT] actor '{}' already cost {:.1f} game-min over earlier engagements (cap {}) - walking on.",
                     actorTypeName(actor), g_actorFightMinutes[undamageableKey], kActorFightMinuteCap);
        g_cappedActors.insert(undamageableKey);
        return FightOutcome::NoHostile;
    }

    // (epic C4): a genuine hostile-actor stall, but this scenario's own
    // `disable_auto_fight` flag says the agent path owns the decision - abort exactly like hitting
    // the party-HP floor or the fights-per-walk bound already do (an EXISTING `Aborted` branch,
    // not a new one in the walker), rather than swinging on the agent's behalf. Checked AFTER
    // the hostility/staleness checks above so a genuinely non-hostile stall (a wall) still replans
    // exactly as before regardless of this flag.
    if (g_disableAutoFight) {
        *gapReason = fmt::format("walk-and-fight: disabled by this scenario's own 'disable_auto_fight' flag - "
                                  "stalled against hostile actor '{}' (hp {}); the agent must issue its own "
                                  "'attack' step to fight.", actorName, actor.hp);
        return FightOutcome::Aborted;
    }
    // No one to swing with - `activeCharacter()` asserts outright in that state (Party.h:397), and
    // the walk verbs can reach here with the party mid-transition (measured: a walk-route leg on
    // the way to a teleporter pad crashed the whole run this way, idol-run 2026-09-08). The caller's own
    // blocked/replan path is the right answer then, exactly as if nothing hostile were there.
    if (!pParty->hasActiveCharacter())
        return FightOutcome::NoHostile;
    // the WHOLE party's health, not `activeCharacter()`'s. In turn-based combat the active
    // character rotates between swings, so the old reading took `partyMaxHp` from whoever was active
    // when the fight opened and compared it against whoever was active on a later swing - which is
    // not a survival test of anything. Measured live on project data, that
    // reading reported a healthy "55/55" for a party that was one member dead and at 104/154, and
    // the fight ran on until the party was wiped. Same summation `execGoTo`'s own hostile branch has
    // always used before deciding to swing.
    int partyMaxHpTotal = partyMaxHp();
    int partyHp = partyHpNow();
    const int deathsAtStart = partyDeathCount();

    if (*fightsFought >= kMaxFightsPerWalk) {
        *gapReason = fmt::format("walk-and-fight: hit the {}-fight bound for this walk against actor '{}' "
                                  "(hp {}); party hp {}/{} - stopping rather than fight indefinitely.",
                                  kMaxFightsPerWalk, actorName, actor.hp, partyHp, partyMaxHpTotal);
        return FightOutcome::Aborted;
    }
    if (partyBelowHpFloor()) {
        *gapReason = fmt::format("walk-and-fight: party hp {}/{} at or below the {:.0f}% floor before engaging "
                                  "actor '{}' (hp {}) - stopping rather than risk the party.",
                                  partyHp, partyMaxHpTotal, kPartyHpFloorFraction * 100.0f, actorName, actor.hp);
        return FightOutcome::Aborted;
    }

    // steward 2026-09-10: never stop to fight where standing is unsafe. In the temple's
    // illusory-floor room the couatls fly over the void; a party that stops to swing on a real
    // tile is pushed sideways by the actor's own collision and falls 700 units (three runs of
    // three, the party's own log: no key held, x zig-zagging, z dropping). The game's own
    // walkthrough says the same - cross, do not fight. A ledge within a step in any direction
    // means keep walking; the blocker is a walk problem, not a fight.
    {
        static const float kDirs[8][2] = {{1, 0}, {0.7071f, 0.7071f}, {0, 1}, {-0.7071f, 0.7071f},
                                          {-1, 0}, {-0.7071f, -0.7071f}, {0, -1}, {0.7071f, -0.7071f}};
        for (const auto &d : kDirs) {
            if (ledgeAheadRefused(Vec3f{d[0], d[1], 0.0f}, 1.0f, 80.0f)) {
                MM_INFO("[WALK-FIGHT] hostile actor '{}' blocks, but a ledge is within 80 units - not stopping to fight here.",
                             actorName);
                return FightOutcome::NoHostile;
            }
        }
    }
    (*fightsFought)++;
    MM_INFO("[WALK-FIGHT] stall named hostile actor '{}' (hp {}) - engaging (fight {}/{} for this walk).",
                 actorName, actor.hp, *fightsFought, kMaxFightsPerWalk);

    Actor *previousEnemy = ctx.combatEnemy;
    ctx.combatEnemy = &actor;

    // own nav verb: `g_lastNonEmptyCollision` can be stale by thousands of units (the
    // last tick that ever recorded a block during a long attempt, not necessarily where the party
    // ended up after subsequent sidestepping) - measured live, this actor's own collision fired
    // while genuinely adjacent, but the party was 6858 units away by the time the outer walk loop
    // decided it was stalled. Close real distance with real movement (own
    // `execMoveToActor`, real-time - turn-based blocks key-hold movement) before attempting a
    // swing, same as a real player would walk up to a monster before swinging at it.
    std::string approachGap;
    if (!execMoveToActor(game, ctx, &approachGap)) {
        if (g_moveToActorUnreachable) {
            // a hostile no walk can close on (a dragon hovering overhead) is weather, not a reason to end the
            // trip - a retail player takes its fire and walks on. Same answer as the ledge check above: keep walking.
            // Measured evidence for "does its collision touch the party": planar gap vs the two radii, and the height gap.
            float planarGap = planarDistance(pParty->pos, actor.pos);
            MM_INFO("[WALK-FIGHT] hostile actor '{}' blocks but cannot be reached ({}) - walking on, not a fight. "
                         "aiState={} planar={:.0f} radii={}+{} dz={:.0f} party=({:.0f},{:.0f},{:.0f}) actor=({:.0f},{:.0f},{:.0f})",
                         actorName, approachGap, static_cast<int>(std::to_underlying(actor.aiState)), planarGap, actor.radius,
                         pParty->radius, actor.pos.z - pParty->pos.z, pParty->pos.x, pParty->pos.y, pParty->pos.z, actor.pos.x,
                         actor.pos.y, actor.pos.z);
            (*fightsFought)--;
            ctx.combatEnemy = previousEnemy;
            return FightOutcome::NoHostile;
        }
        *gapReason = fmt::format("walk-and-fight: {}", approachGap);
        ctx.combatEnemy = previousEnemy;
        return FightOutcome::Aborted;
    }

    // idol-run 2026-09-08: this used to switch the game INTO turn-based mode to swing. Turn-based drags a
    // fight out over many engine ticks and, worse, blocks every walk verb until something switches
    // it back - a run that fought once could then be stuck forever (measured live). MM8 fights in
    // real time perfectly well with the same attack key, so the party now swings where it stands.
    // If the game is ALREADY in turn-based (something else put it there), leave first - the same
    // repair `leaveTurnBasedIfNeeded` does for the walk verbs.
    bool weToggledTurnBased = false;
    leaveTurnBasedIfNeeded(game);

    auto restoreRealTime = [&]() {
        // /memory (episodes 3-5): turn-based mode blocks key-hold movement - undo the
        // toggle we made so the resumed walk's own KEY_UP holds actually move the party.
        if (weToggledTurnBased && pParty->bTurnBasedModeOn) {
            game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
            game.tick(10);
        }
    };

    bool resolved = false;
    std::string swingGap;
    // no fixed swing count - keep swinging while `actor.hp` is measurably dropping every
    // `kSwingProgressWindow` swings, and (re)derive the ceiling each window from the damage rate
    // observed so far, rather than trusting a constant guessed against one specific fixture/actor.
    int actorHpAtFightStart = actor.hp;
    int hpAtWindowStart = actor.hp;
    int swingCeiling = kMinSwingsPerFight;
    int swing = 0;
    g_lastFightBudgetStop.clear();
    // diagnostic: what each member swings with against this actor (open question: 1-2 hp/swing).
    const Time fightStartTime = pParty->GetPlayingTime();
    const float minutesBeforeFight = g_actorFightMinutes[undamageableKey];
    const auto fightMinutes = [&] {
        return static_cast<float>((pParty->GetPlayingTime() - fightStartTime).ticks()) / static_cast<float>(Duration::fromMinutes(1).ticks());
    };
    // Every exit of this fight books its game-minutes against the actor (see kActorFightMinuteCap).
    struct MinuteBooker {
        std::function<void()> book;
        ~MinuteBooker() { book(); }
    } minuteBooker{[&] { g_actorFightMinutes[undamageableKey] = minutesBeforeFight + fightMinutes(); }};
    static std::unordered_set<std::string> swingersLogged;  // the same party meets the same actor in many fights
    for (const Character &c : std::span(pParty->pCharacters).first(pParty->activeCharacterCount())) {
        std::string swinger = fmt::format("[WALK-FIGHT] swinger lvl={} might={} acc={} unarmed={} melee={}-{} | actor ac={} resPhysical={} hp={} flying={}",
                     c.GetActualLevel(), c.GetActualMight(), c.GetActualAccuracy(), c.IsUnarmed(), c.GetMeleeDamageMinimal(),
                     c.GetMeleeDamageMaximal(), actor.monsterInfo.ac, actor.monsterInfo.resPhysical, actor.hp, actor.monsterInfo.flying);
        if (swingersLogged.insert(swinger).second)
            MM_INFO("{}", swinger);
    }
    int lastLoggedSwingHp = -1;
    for (; swing < swingCeiling && !resolved; swing++) {
        // A swing that left the actor's hp unchanged adds nothing to the per-swing damage census, so only every 25th is logged.
        if (actor.hp != lastLoggedSwingHp || swing % 25 == 0) {
            lastLoggedSwingHp = actor.hp;
            MM_INFO("[WALK-FIGHT] swing {} (active member {}) actor hp {} +{:.1f} game-min", swing,
                         pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : 0, actor.hp,
                         static_cast<float>((pParty->GetPlayingTime() - fightStartTime).ticks()) / static_cast<float>(Duration::fromMinutes(1).ticks()));
        }
        // the walk's game-minute budget binds INSIDE a fight too. Measured (R-LA ): one Vampire fight
        // spent 1133 game minutes against a 180-minute go-to budget because only the legs between fights tested it.
        // Not a refund or a rollback - the minutes already spent stay spent; the fight just stops being extended.
        if (walkDeadlinePassed()) {
            g_walkDeadlineHit = true;
            g_lastFightSwingsTaken = swing;
            g_lastFightSwingCeiling = swingCeiling;
            g_lastFightBudgetStop = fmt::format("fight '{}' (hp {} of {} at start) used up the walk's game-minute budget after {} swings",
                                                actorName, actor.hp, actorHpAtFightStart, swing);
            *gapReason = "walk-and-fight: " + g_lastFightBudgetStop + " - stopping the fight, the minutes already spent stay spent.";
            ctx.combatEnemy = previousEnemy;
            restoreRealTime();
            return FightOutcome::Aborted;
        }
        if (fineSwingWait() && !g_uncappedActors.contains(undamageableKey) && minutesBeforeFight + fightMinutes() >= kActorFightMinuteCap) {
            MM_INFO("[WALK-FIGHT] actor '{}' (hp {} of {} at start) cost {:.1f} game-min in total (cap {}) - walking on, "
                         "unless it stalls the walk again.", actorName, actor.hp, actorHpAtFightStart, minutesBeforeFight + fightMinutes(),
                         kActorFightMinuteCap);
            g_cappedActors.insert(undamageableKey);
            g_lastFightSwingsTaken = swing;
            g_lastFightSwingCeiling = swingCeiling;
            (*fightsFought)--;
            ctx.combatEnemy = previousEnemy;
            restoreRealTime();
            return FightOutcome::NoHostile;
        }
        logWalkFightVitals("pre-swing", actor);
        turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, actor.pos)));
        ScenarioStep attackStep{"press-key", {{"do", "press-key"}, {"key", "A"}}};
        if (!execPressKey(game, attackStep, ctx, &swingGap)) {
            if (g_lastPressTargetUndamageable) {
                // the retail swings were spent and the actor lost nothing - immune/unhittable to this party.
                MM_INFO("[WALK-FIGHT] actor '{}' (hp {}) took no damage in {} game-min - undamageable, walking on "
                             "and not re-engaging it.", actorName, actor.hp, kUndamagedWindowMinutes);
                g_undamageableActors.insert(undamageableKey);
                g_lastFightSwingsTaken = swing + 1;
                g_lastFightSwingCeiling = swingCeiling;
                (*fightsFought)--;
                ctx.combatEnemy = previousEnemy;
                restoreRealTime();
                return FightOutcome::NoHostile;
            }
            // The attack never connected this swing. a LIVE actor still within ~150u 3D
            // is not "fled" - a ranged caster in contact range fails the pick yet keeps living
            // (Necromancer B on the dst lift top). Close in and swing again; the swing ceiling
            // bounds this. Only an actor genuinely out of reach counts as fled.
            if (walkDeadlinePassed())
                continue;  // the budget ran out mid-swing - not a fled actor; the loop head names the stop
            if (distance3D(pParty->pos, actor.pos) <= 150.0f) {
                std::string closeGap;
                execMoveToActor(game, ctx, &closeGap);
                game.tick(2);
                continue;
            }
            resolved = true;
            break;
        }
        // NOT resolving on `Fleeing` here - measured live (Dagger Wound Island's "Wimpy Pirate
        // Warrior Male B"), an actor can already BE in `Fleeing` before engagement and stay in it
        // through a connected swing without ever actually vacating the party's path - `Fleeing`
        // is this actor's resting AI state, not a one-time flight reaction worth trusting as
        // "resolved". Only a truly gone actor counts; a genuine flight-out-of-reach is instead
        // caught above by `execPressKey` failing to connect at all.
        if (actor.aiState == AIState::Dead || actor.aiState == AIState::Dying || actor.aiState == AIState::Removed) {
            resolved = true;
            break;
        }

        // steward 2026-09-11: in real time too - a swing leaves every character in recovery for a few
        // ticks, and "no active character" right after one is that, not a dead party (measured: the
        // cove's fights aborted on it four times in one walk, each abort a whole go-to iteration).
        logWalkFightVitals("post-swing", actor);
        // one frame at a time (see execPressKey): wait only until a character can act, not in 0.5 game-min blocks.
        const bool fineWait = fineSwingWait();
        for (int attempt = 0; attempt < (fineWait ? 1000 : 100) && !pParty->hasActiveCharacter() && !walkDeadlinePassed(); attempt++) {
            game.tick(fineWait ? 1 : 10);
            if (!fineWait || attempt % 10 == 9)
                logWalkFightVitals("recovery-tick", actor);
        }
        if (!pParty->hasActiveCharacter() && walkDeadlinePassed())
            continue;  // out of budget mid-recovery - the loop head stops the fight with its named reason
        if (!pParty->hasActiveCharacter()) {
            *gapReason = fmt::format("walk-and-fight: no active character available after a swing against "
                                      "actor '{}' - treating as an aborted fight (cheated-death loop or queue "
                                      "stall) rather than guessing party state.", actorName);
            ctx.combatEnemy = previousEnemy;
            restoreRealTime();
            return FightOutcome::Aborted;
        }
        // a wipe mid-swing-ladder ends this fight outright - the party is no longer where
        // it was, may not even be on this map, and `actor` is a reference into another map's list.
        if (partyDeathCount() != deathsAtStart) {
            g_lastFightSwingsTaken = swing + 1;
            g_lastFightSwingCeiling = swingCeiling;
            *gapReason = fmt::format("walk-and-fight: the party was killed fighting '{}' and the engine revived it on "
                                      "{} at ({:.0f},{:.0f},{:.0f}) - heal and start over from there.",
                                      actorName, currentMapDisplayName(), pParty->pos.x, pParty->pos.y, pParty->pos.z);
            ctx.combatEnemy = previousEnemy;
            restoreRealTime();
            return FightOutcome::Aborted;
        }
        partyHp = partyHpNow();
        if (partyBelowHpFloor()) {
            *gapReason = fmt::format("walk-and-fight: party hp dropped to {}/{} (at/below the {:.0f}% floor) "
                                      "mid-fight against actor '{}' (hp {} at abort) - stopping rather than "
                                      "risk the party further.",
                                      partyHp, partyMaxHpTotal, kPartyHpFloorFraction * 100.0f, actorName, actor.hp);
            ctx.combatEnemy = previousEnemy;
            restoreRealTime();
            return FightOutcome::Aborted;
        }

        // every `kSwingProgressWindow` swings, check real progress off the actor's own hp
        // and (re)derive the ceiling from the damage rate observed so far. A window with no net
        // drop is the genuine "unkillable to this fixture" case the old fixed cap existed to catch;
        // a window WITH progress instead stretches the ceiling by however many more swings the
        // observed rate says are actually needed, clamped to `kAbsoluteSwingCeiling`.
        if ((swing + 1) % kSwingProgressWindow == 0) {
            if (swingWindowStalled(hpAtWindowStart, actor.hp)) {
                g_lastFightSwingsTaken = swing + 1;
                g_lastFightSwingCeiling = swingCeiling;
                *gapReason = fmt::format("walk-and-fight: actor '{}' (hp {}) made no measurable progress over "
                                          "the last {} swings ({} total) - stopping rather than fight "
                                          "indefinitely.", actorName, actor.hp, kSwingProgressWindow, swing + 1);
                ctx.combatEnemy = previousEnemy;
                restoreRealTime();
                return FightOutcome::Aborted;
            }
            int damageDealt = actorHpAtFightStart - actor.hp;  // > 0: hp only ever fell to get here
            swingCeiling = deriveSwingCeiling(actor.hp, swing + 1, damageDealt, kMinSwingsPerFight, kAbsoluteSwingCeiling);
            if (pParty->survivableHp > 0 && swingCeiling > kSurvivableWeatherSwings) {
                MM_INFO("[WALK-FIGHT] actor '{}' (hp {}) needs ~{} swings at the observed {} dmg/swing (> {}) - weather on the "
                             "survivable lane, walking on instead of finishing the fight.", actorName, actor.hp, swingCeiling,
                             damageDealt / (swing + 1), kSurvivableWeatherSwings);
                g_lastFightSwingsTaken = swing + 1;
                g_lastFightSwingCeiling = swingCeiling;
                (*fightsFought)--;
                ctx.combatEnemy = previousEnemy;
                restoreRealTime();
                return FightOutcome::NoHostile;
            }
            hpAtWindowStart = actor.hp;
        }
    }

    ctx.combatEnemy = previousEnemy;
    restoreRealTime();
    // `swing` is the loop's 0-based index: a natural exit (ceiling reached) already incremented
    // past the last swing taken, but a `break` (resolved via kill/flee) has not - normalize both to
    // an actual count here rather than leaving the off-by-one to every caller of this diagnostic.
    int swingsTaken = resolved ? swing + 1 : swing;
    g_lastFightSwingsTaken = swingsTaken;
    g_lastFightSwingCeiling = swingCeiling;

    if (!resolved) {
        float rate = swingsTaken > 0 ? static_cast<float>(actorHpAtFightStart - actor.hp) / static_cast<float>(swingsTaken) : 0.0f;
        *gapReason = fmt::format("walk-and-fight: actor '{}' (hp {}) still standing after {} swings (ceiling "
                                  "derived from an observed {:.1f} dmg/swing) - stopping rather than fight "
                                  "indefinitely.", actorName, actor.hp, swingsTaken, rate);
        return FightOutcome::Aborted;
    }

    // This stall is resolved - clear it so a later, genuinely different stall isn't misdiagnosed
    // against this actor's now-stale collision record.
    g_lastNonEmptyCollision = Pid();
    MM_INFO("[WALK-FIGHT] actor '{}' resolved (aiState={}) - resuming the walk.",
                 actorName, static_cast<int>(std::to_underlying(actor.aiState)));
    return FightOutcome::Resumed;
}

// (P7 item 3): open a door the planned route flagged DOOR_CLOSED, via the SAME
// production entrypoint `execTriggerDoor`/a lever's own
// `EVENT_ChangeDoorState` event program call - `DOOR_ACTION_OPEN` rather than `_TRIGGER` so this
// is idempotent no matter which state the door lands in between replans (TRIGGER would instead
// close an already-open door). Ticks until the engine's own `door.state` actually reaches
// DOOR_OPEN - a route waypoint through a still-OPENING door is only nominally correct, the mesh
// is still physically in the way (`Indoor.h`'s own "distance the door is displaced" comment) -
// bounded so a door with a broken/looping animation fails honestly instead of hanging the walk.
bool openIndoorDoorIfClosed(EngineController &game, uint32_t doorId, std::string *gapReason, bool walkToOpener) {
    // steward 2026-09-10: `MM8_SCENARIO_HONEST_DOORS=1` refuses this shortcut outright - the card
    // must then open the door the way a player does (the lever/button face, `interact-face`), and a
    // door with no such trigger on the card reads as a gap instead of silently swinging open.
    // read fresh every call, not memoized - a `static const` here latches whatever the
    // FIRST call in the process saw, so a single GAME_TEST scoping the flag on with `ScopedHonestDoors`
    // (`ScenarioReplay.h`) only takes effect if it happens to be the very first caller in the whole
    // corpus binary, silently ignored by every other test order.
    // the player's own party opens a door as a player does whatever the environment says.
    bool honestDoors = playersParty() || [] {
        const char *v = std::getenv("MM8_SCENARIO_HONEST_DOORS");
        return v && std::string_view(v) == "1";
    }();
    auto pos = std::ranges::find(pIndoor->doors, doorId, &BLVDoor::doorId);
    if (pos == pIndoor->doors.end()) {
        *gapReason = fmt::format("indoor door {}: doesn't resolve to a real door on the current map.", doorId);
        return false;
    }
    BLVDoor &door = *pos;
    g_lastDoorOpenerUnits = -1.0f;
    // a door on its way open is waited for. Its switch toggles it, so a second press sends it shut again: in the Troll
    // Tomb a go-to in calls of a few game minutes pressed a slow door at every call and never passed it.
    constexpr int kMaxDoorOpenTicks = 128;  // generous bound over any real door's own open animation
    for (int waited = 0; door.state == DOOR_OPENING && waited < kMaxDoorOpenTicks && !walkDeadlinePassed(); waited++)
        game.tick(1);
    if (door.state == DOOR_OPEN)
        return true;
    if (door.state == DOOR_OPENING) {
        *gapReason = fmt::format("indoor door {}: on its way open and not there yet - walk on once it is.", doorId);
        return false;
    }
    // steward 2026-09-10: open it the way a PLAYER does first - press the face whose own event
    // program opens this door (the "Door" face itself, a lever), walking up to it if it is out of
    // reach. Only a plain opener counts: a program that gates the ChangeDoorState behind an If (a
    // puzzle) or does something else first (a trap that summons monsters or drops the floor) is
    // the head's problem, not the legs'. Read off the map's own event programs, never a table.
    {
        float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
        int bestEv = 0;
        Vec3f bestC{};
        float bestD = 1e30f;
        for (const BLVFace &f : pIndoor->faces) {
            if (!f.eventId || !engine->_localEventMap.hasEvent(f.eventId))
                continue;
            bool opens = false, movesAnother = false;
            for (const EvtInstruction &ins : engine->_localEventMap.function(f.eventId)) {
                if (ins.opcode == EVENT_MouseOver)
                    continue;
                if (ins.opcode == EVENT_ChangeDoorState) {
                    const bool ours = ins.data.door_descr.door_id == static_cast<int>(doorId);
                    if (ours)
                        opens = opens || ins.data.door_descr.door_action == DOOR_ACTION_OPEN ||
                                ins.data.door_descr.door_action == DOOR_ACTION_TRIGGER;
                    else
                        movesAnother = movesAnother || ins.data.door_descr.door_action != DOOR_ACTION_OPEN;
                    continue;
                }
                break;  // the door run is over: anything before ours (If, SummonMonsters, ...) means not a plain opener
            }
            // A switch that also closes another door is a puzzle (the Abandoned Temple's maze: each button opens one gate and
            // closes its twin), and which one to press is the player's choice.
            if (movesAnother && playersParty()) {
                MM_INFO("[INDOOR-DOOR] door {}: event {} also moves another door - a switch, not pressed by the walk", doorId, f.eventId);
                continue;
            }
            if (!opens)
                continue;
            Vec3f c = f.boundingBox.center();
            float d = distance3D(c, pParty->pos);
            if (d < bestD) {
                bestD = d;
                bestEv = static_cast<int>(f.eventId);
                bestC = c;
            }
        }
        if (bestEv) {
            if (bestD > maxDist && walkToOpener) {
                bool stalledUnused = false;
                walkTowards(game, bestC, maxDist * 0.6f, 40, &stalledUnused);
                bestD = distance3D(bestC, pParty->pos);
            }
            g_lastDoorOpenerUnits = bestD;
            g_lastDoorOpenerCenter = bestC;
            if (bestD <= maxDist) {
                DoorState was = door.state;
                game.runGameRoutine([&] { runEvent(EvtContext(EVT_SOURCE_MAP, bestEv)); });
                constexpr int kMaxPressTicks = 128;
                int waited = 0;
                for (; waited < kMaxPressTicks && door.state != DOOR_OPEN && !walkDeadlinePassed(); waited++)
                    game.tick(1);
                MM_INFO("[INDOOR-DOOR] door {} pressed via its own event {} ({:.0f} units away): {} -> {} after {} ticks",
                             doorId, bestEv, bestD, magic_enum::enum_name(was), magic_enum::enum_name(door.state), waited);
                if (door.state == DOOR_OPEN)
                    return true;
            } else {
                MM_INFO("[INDOOR-DOOR] door {}: its opener face (event {}) is {:.0f} units away and could not be reached",
                             doorId, bestEv, bestD);
            }
        } else {
            MM_INFO("[INDOOR-DOOR] door {}: no plain opener face on this map (puzzle/trap-gated or none)", doorId);
        }
    }
    // the fallback below swings a ride-car open from the driver, and a car resting on its top then rides DOWN. Refused when the party is
    // not on it and the call's goal is not at it (Castle of Fire step 22: car 71 rode down 1152 u with the party left on the catwalk). A goal at
    // the car (column 72's top) keeps the descent, the boarding the goal asks for.
    if (g_routeFinalGoal && rideCarStepRefused(doorId, *g_routeFinalGoal, pParty->floor_face_id)) {
        *gapReason = fmt::format("indoor door {}: a ride-car resting on its top, the party not on it and the goal not at it - not sent down from here.", doorId);
        return false;
    }
    if (honestDoors) {
        *gapReason = fmt::format("indoor door {}: closed on the route and no plain opener face worked. The walk opens no door from "
                                 "afar - find its lever/puzzle (interact-face).", doorId);
        return false;
    }
    DoorState before = door.state;
    switchDoorAnimation(door.doorId, DOOR_ACTION_OPEN);
    int waited = 0;
    for (; waited < kMaxDoorOpenTicks && door.state != DOOR_OPEN && !walkDeadlinePassed(); waited++)
        game.tick(1);
    if (door.state != DOOR_OPEN)
        MM_INFO("[ScenarioReplay] door {}: still {} after waiting {} ticks (deadline passed: {})", doorId,
                     magic_enum::enum_name(door.state), waited, walkDeadlinePassed());
    MM_INFO("[INDOOR-DOOR] door {} state {} -> {} (target: DOOR_OPEN)", doorId,
                 magic_enum::enum_name(before), magic_enum::enum_name(door.state));
    if (door.state != DOOR_OPEN) {
        *gapReason = fmt::format("indoor door {}: did not finish opening within {} ticks (state={}).",
                                  doorId, kMaxDoorOpenTicks, magic_enum::enum_name(door.state));
        return false;
    }
    return true;
}

// (PM tick 5): the live centroid of an indoor door's own portal face on the CURRENT map -
// looked up by door id at call time (never a coordinate copied out of a log), the same
// `pIndoor->doors`/`pFaceIDs[0]` pattern `ScenarioReplaySituation.cpp`'s own door dump already uses.
bool doorPortalFaceCentroid(uint32_t doorId, Vec3f *out) {
    if (!pIndoor)
        return false;
    auto pos = std::ranges::find(pIndoor->doors, doorId, &BLVDoor::doorId);
    if (pos == pIndoor->doors.end() || pos->numFaces <= 0 || !pos->pFaceIDs)
        return false;
    int faceId = pos->pFaceIDs[0];
    if (faceId < 0 || static_cast<size_t>(faceId) >= pIndoor->faces.size())
        return false;
    *out = pIndoor->faces[faceId].boundingBox.center();
    return true;
}

bool execWalkTo(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    auto it = step.fields.find("target");
    std::string target = it != step.fields.end() ? it->second : "";
    HouseId house = resolveHouseByNameInText(target);

    if (envPlayMode()) {
        ScenarioStep goToStep{"go-to", {{"do", "go-to"}}};
        if (step.fields.count("x") && step.fields.count("y")) {
            goToStep.fields["target"] = "xy";
            for (const char *key : {"x", "y", "z"})
                if (auto f = step.fields.find(key); f != step.fields.end())
                    goToStep.fields[key] = f->second;
        } else {
            goToStep.fields["target"] = target;
        }
        if (auto reachIt = step.fields.find("reach"); reachIt != step.fields.end())
            goToStep.fields["reach"] = reachIt->second;
        std::string goToGap;
        bool ran = execGoTo(game, goToStep, ctx, &goToGap);
        bool arrived = ran && g_lastGoTo.stoppedBecause == "arrived";
        ctx.buildingInView = arrived ? g_lastGoTo.resolved : std::string();
        if (!arrived) {
            *gapReason = fmt::format("walk-to '{}': did not arrive - {}", target.empty() ? "xy" : target, goToGap);
            return false;
        }
        return true;
    }

    // Fork-only replay (no play mode): real forward bursts, not route-file replay. The S'ton
    // scenario's own trigger is TIME-based (a daily `EVENT_OnTimer` at 10am, out01.evt:500 -
    // ), with no spatial gate in the bytecode, so a walk-to targeting him keeps
    // walking/waiting until his dialogue opens or the tick budget runs out; a walk-to targeting a
    // house dismisses that dialogue as incidental. Same guarded bursts as every other walk
    // (`walkForward`), with the screen left open so the dialogue can be the arrival.
    for (int burst = 0; burst < 4; burst++) {
        walkForward(game, 40, nullptr, 0.0f, /*leaveScreensOpen=*/true);
        if (current_screen_type == SCREEN_NPC_DIALOGUE) {
            if (house != HOUSE_INVALID) {
                game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
                game.tick(2);
            } else {
                break;
            }
        }
    }
    // near an NPC target (not a house), wait for his daily timer to actually fire
    // (measured ~1200 ticks from a fresh `startNewGame()` to reach 10am).
    if (house == HOUSE_INVALID) {
        const int step = 100;
        const int maxTicks = 2000;
        int ticksElapsed = 0;
        while (current_screen_type != SCREEN_NPC_DIALOGUE && ticksElapsed < maxTicks) {
            game.tick(step);
            ticksElapsed += step;
        }
    }
    // Unresolvable target (an NPC name, a house not in `houseTable`) clears the context rather than
    // keeping a stale building name: an honest "unknown" beats a plausible-but-wrong one.
    ctx.buildingInView = house != HOUSE_INVALID ? houseTable[house].name : std::string();
    return true;
}

// Turn-based mode blocks the key-hold movement every walk verb drives, so a party left in it
// simply cannot walk: every leg reports `tick_limit` having moved zero, forever. The harness's own
// `attack` verb is what puts the party there (it enters turn-based to swing, and its restore does
// not always take - measured live on the Idol run: one killed pirate, then every later walk-route
// stuck at `moved: 0, tick_limit` with `screen: combat`). Pressing Enter is exactly what a real
// player does to leave; this repairs the harness's own side effect rather than making a game
// decision for the agent (no verb offered to the agent can enter turn-based deliberately).
void leaveTurnBasedIfNeeded(EngineController &game) {
    for (int attempt = 0; attempt < 3 && pParty->bTurnBasedModeOn; attempt++) {
        game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
        game.tick(10);
    }
}

bool resolveWalkTowardTarget(const ScenarioStep &step, Vec3f *out, std::string *resolvedName, std::string *gapReason) {
    auto it = step.fields.find("target");
    std::string target = it != step.fields.end() ? it->second : "";
    // An explicit x/y IS a target - requiring the word "xy" alongside it is a harness formality,
    // and refusing over it costs a whole round. Measured live: the model, 12 units too far from a
    // chest to open it, alternated "walk to these coordinates" (refused for the missing field) and
    // "open the chest" (refused for the distance) until the run ran out.
    if (target.empty() && step.fields.count("x") && step.fields.count("y"))
        target = "xy";
    if (target.empty()) {
        *gapReason = "walk-toward step has no 'target' field (give a name, or x and y).";
        return false;
    }

    // A teleporter pad by name beats an x/y echoed alongside it. The card lists a pad with BOTH
    // its name and its `pos`, and the model copies both into one action - measured live, 42
    // consecutive rounds aiming at the pad's own centre point, which is past a platform edge the
    // router will not climb, while the pad's ramp was a step away. Same precedent as `walk-route`'s
    // own house-entrance branch, which already checks the name before the x/y.
    if (resolveTeleporterPadByName(target, out)) {
        *resolvedName = target;
        return true;
    }

    auto xIt = step.fields.find("x");
    auto yIt = step.fields.find("y");
    if (xIt != step.fields.end() && yIt != step.fields.end()) {
        auto zIt = step.fields.find("z");
        float z = zIt != step.fields.end() ? static_cast<float>(parseDouble(zIt->second.c_str())) : pParty->pos.z;
        *out = Vec3f{static_cast<float>(parseDouble(xIt->second.c_str())),
                     static_cast<float>(parseDouble(yIt->second.c_str())), z};
        *resolvedName = fmt::format("({}, {})", xIt->second, yIt->second);
        return true;
    }

    // Actor-by-name: same case-insensitive prefix match `raid-clear`'s own species lookup already
    // uses (`execRaidClear`) - nearest LIVE match, mirroring `nearby`'s own nearest-first ordering.
    float bestActorDist = 1e30f;
    bool foundActor = false;
    for (Actor &actor : pActors) {
        if (actor.IsNotAlive() || actorTypeName(actor) == "?")
            continue;
        if (!actorNameMatches(actor, target))
            continue;
        float dist = (actor.pos - pParty->pos).length();
        if (dist < bestActorDist) {
            bestActorDist = dist;
            *out = actor.pos;
            *resolvedName = actorTypeName(actor);
            foundActor = true;
        }
    }
    if (foundActor)
        return true;

    // a face the situation lists under this label is walked to the spot in front of it, as `go-to event N` does.
    if (const std::vector<int> named = listedEventsNamed(target); named.size() == 1) {
        Vec3f c, n;
        if (faceCentroidForEventId(named[0], &c, &n)) {
            *out = standingSpotNear(c, &n);
            *resolvedName = target;
            return true;
        }
    }

    if (groundItemSpotNamed(target, out)) {
        *resolvedName = target;
        return true;
    }

    if (passageSpotNamed(target, out)) {
        *resolvedName = target;
        return true;
    }

    if (resolveHouseCenterByName(target, out, resolvedName))
        return true;

    *gapReason = fmt::format("walk-toward '{}': no actor or place with that name found - use a name "
                              "from the situation brief's 'nearby' or houses list, or give an "
                              "explicit x/y waypoint.", target);
    return false;
}

// (epic C11): a short plan, not a script - `walk-via` commits to 2-4 x/y
// waypoints in one agent action, but every leg still runs through the SAME step-until-event
// discipline `execWalkToward` (C3) already established, plus one new stop condition scoped to
// this verb: `corridor-changed`. Fields are flat `x1`/`y1` .. `x4`/`y4` pairs (`ScenarioStep`'s own
// flow-mapping grammar has no list type, same reasoning `resolveWalkTowardTarget`'s single x/y
// pair already follows) with an optional per-point `zN` (defaults to the party's own z at the
// moment that leg STARTS, same convention `resolveWalkTowardTarget` uses for its single-point z).
bool resolveWalkViaWaypoints(const ScenarioStep &step, std::vector<Vec3f> *out, std::string *gapReason) {
    out->clear();
    for (int i = 1; i <= 4; i++) {
        auto xIt = step.fields.find(fmt::format("x{}", i));
        auto yIt = step.fields.find(fmt::format("y{}", i));
        if (xIt == step.fields.end() || yIt == step.fields.end())
            break;
        auto zIt = step.fields.find(fmt::format("z{}", i));
        float z = zIt != step.fields.end() ? static_cast<float>(parseDouble(zIt->second.c_str()))
                                            : pParty->pos.z;
        out->push_back(Vec3f{static_cast<float>(parseDouble(xIt->second.c_str())),
                             static_cast<float>(parseDouble(yIt->second.c_str())), z});
    }
    if (out->size() < 2 || out->size() > 4) {
        *gapReason = fmt::format("walk-via needs 2-4 waypoints as x1/y1 .. x4/y4 pairs (consecutive, "
                                  "starting at x1/y1) - found {}.", out->size());
        return false;
    }
    return true;
}

// (F-S28W): a committed wade. Retail MM8 lets a party walk into water and take drowning damage, so when NO dry route
// to the goal exists and a wet one does, the walker crosses the channel in one leg instead of the refuse-and-step-back
// drain loop (Ravage Roaming, `go-to "event 509"`: the ramp to the Church of Eep door is reached only across a z-641 channel).
// Bound: R-S28R measured that channel as 6-7 engine steps of 78 u of water, ~470-540 u, costing ~2% party HP
// (seven steps = 546 u is the upper end of those measurements). A wetter route is still refused as before (Alvar/Garrote deep
// water, ).
// (W-S29): raised to 2304 u. Regna's pier island is cut from the crescent (One-eye's Lair) by a 2142 u strait that retail
// parties simply wade (`wetUnits=2142` measured on the S29 pier save): ~27 steps = ~2-3 drowning ticks (10% max HP per 128 ticks,
// ~26% HP) for an unprotected party - costly, not lethal. Anything wetter (the 3444 u Fire-prison lake, 16000 u crossings) stays refused.
constexpr float kMaxWadeUnits = 2304.0f;
constexpr float kWadeSampleStep = 32.0f;

// (W-WADE): a party under the Water Walk party buff walks ON the water (retail), so the bound above is for the
// unprotected party only. Read live per plan, never cached: the buff can expire mid-crossing, and the next re-plan then
// sees the cap again (the drowning step-back ladder keeps holding).
float wadeCapUnits() {
    return pParty->WaterWalkActive() ? std::numeric_limits<float>::infinity() : kMaxWadeUnits;
}
bool g_wadeLegCommitted = false;  // set by the walk-route loop around a leg that crosses the wade; read by runWalkViaLeg

// Units of the polyline `a -> pts...` that stand in water, sampled every `kWadeSampleStep`.
float wetUnitsAlong(Vec3f a, const std::vector<Vec3f> &pts) {
    float wet = 0.0f;
    for (const Vec3f &b : pts) {
        float len = planarDistance(a, b);
        int n = std::max(1, static_cast<int>(std::ceil(len / kWadeSampleStep)));
        for (int i = 1; i <= n; i++) {
            float t = static_cast<float>(i) / n;
            Vec3f p = a + (b - a) * t;
            bool onWater = false;
            int faceId = 0;
            ODM_GetFloorLevel(p, &onWater, &faceId);
            if (onWater)
                wet += len / n;
        }
        a = b;
    }
    return wet;
}

// (W-SBD): the drowning step-back loop. A step-back leaves the party on a shore, so the re-plan picked the same
// water-entering leg 0 and every re-entry cost a drowning tick until the party died (S07 step 57, Alvar west shore).
// The 2nd drowning stall within one step-back distance of the previous one refuses the wet stretch of that leg (and the
// shore cell before it); the 3rd means no dry route avoids it, and the go-to stops with `kNoDryRouteReason` instead.
constexpr float kDrownStepBackReach = 700.0f;
// a drowning leg finishes the crossing only this near its dry goal (measured 58 u short).
constexpr float kDrownFinishUnits = 200.0f;
constexpr const char *kNoDryRouteReason = "no dry route: every plan from here enters water that drowns the party";
Vec3f g_drownStallStart;
int g_drownStallRun = 0;
bool g_drownWadeNext = false;  // the next leg is walked as a committed wade (3rd drowning stall at one spot)

// A leg is walked as a committed wade when the route is a wade, or after the 3rd drowning stall at one spot when
// the wet stretch is within the same bound.
bool commitsWade(bool routeWade, float wetUnits) {
    return wetUnits > 0.0f && (routeWade || (g_drownWadeNext && wetUnits <= kMaxWadeUnits));
}

void refuseWetStretch(Vec3f from, Vec3f to) {
    int n = std::max(1, static_cast<int>(std::ceil(planarDistance(from, to) / kWadeSampleStep)));
    Vec3f prev = from;
    for (int i = 1; i <= n; i++) {
        Vec3f p = from + (to - from) * (static_cast<float>(i) / n);
        bool onWater = false;
        int faceId = 0;
        ODM_GetFloorLevel(p, &onWater, &faceId);
        if (onWater) {
            navmesh::markBlockedPoint(prev);
            navmesh::markBlockedPoint(p);
        }
        prev = p;
    }
}

// `preseededBaseline` (C12): actor indices to treat as ALREADY part of every leg's own
// corridor baseline, never a "new" arrival - `execWalkRoute` passes its own route's
// `planned_around` here. Without this, a non-hostile actor the A* plan already routed AROUND (a
// real, accounted-for obstacle) can still read as newly "in the corridor" of one INDIVIDUAL
// straight-line leg (the corridor check has no notion of the curved multi-leg plan around it),
// triggering a spurious replan that ends up walking the party straight at the very actor the
// original plan avoided (measured live, this ticket - `stopped_because: blocked` against the
// route's own charmed fixture actor). `execWalkVia`'s own call site leaves this at its default
// (empty) - the model supplies via's own waypoints with no such plan for this to reference.
// `ctx`/`fightsFought` (idol-run 2026-09-08): present when the caller can afford to fight what blocks the
// leg - see the hostile branch at the bottom of the burst loop. Null (the default, and what every
// direct-call test passes) keeps the pre-existing behaviour exactly: report `blocked` and let the
// caller decide.
constexpr float kGoToStopWithin = 1000.0f;  // the distance macro-fight starts its turn-based fight from, with no walk-up
constexpr float kHostileClosedIn = 150.0f;  // a hostile already inside the stop distance counts once it has come this much nearer

// The player's own go-to on real hp ends when a hostile comes this near, 0 for a walk that does not look.
static float g_goToStopWithin = 0;
// Each hostile inside `g_goToStopWithin` when the go-to started, by actor index, with its distance then.
static std::map<int, float> g_goToHostilesAtStart;
static std::string g_goToHostileNear;

static float hostileGapOf(const Actor &actor) {
    return distance3D(actor.pos, pParty->pos) - actor.radius;
}

// A player who sees a pack ahead stops. Sets `g_goToHostileNear` and returns true when a live hostile on the side the party walks
// to has come inside the stop distance since the go-to started, or has come `kHostileClosedIn` nearer inside it. A hostile
// behind the party does not stop a walk away from it.
static bool hostileCameNear(const Vec3f &ahead) {
    if (g_goToStopWithin <= 0)
        return false;
    // lava burns a party that stops to look at a pack, so the walk goes on to floor that does not burn. The engine's
    // flag is down while the party steps off a ledge onto the lava, the mesh under it is not.
    if ((pParty->uFlags & PARTY_FLAG_BURNING) || navmesh::pointIsLava(pParty->pos))
        return false;

    for (Actor &actor : pActors) {
        if (actor.IsNotAlive() || !(actor.attributes & ACTOR_HOSTILE))
            continue;
        if ((actor.pos.x - pParty->pos.x) * (ahead.x - pParty->pos.x) + (actor.pos.y - pParty->pos.y) * (ahead.y - pParty->pos.y) <= 0)
            continue;
        const float gap = hostileGapOf(actor);
        auto atStart = g_goToHostilesAtStart.find(actor.id);
        if (gap > g_goToStopWithin || (atStart != g_goToHostilesAtStart.end() && gap > atStart->second - kHostileClosedIn))
            continue;
        g_goToHostileNear = fmt::format("{} is {:.0f} units away", actorTypeName(actor), gap);
        return true;
    }
    return false;
}

WalkViaLegResult runWalkViaLeg(EngineController &game, const Vec3f &legGoal, float tolerance,
                                int maxBurstsPerLeg, int maxDetoursPerLeg,
                                const std::set<int> &preseededBaseline,
                                ReplayContext *ctx, int *fightsFought, bool allowSurvivableDrop,
                                const std::vector<Vec3f> &corridorCheckpoints) {
    WalkViaLegResult r;
    r.stoppedBecause = "arrived";
    Vec3f legStart = pParty->pos;
    // the last burst start where the party stood dry. A drowning leg steps back to it, not to the leg start,
    // which the leg may have begun already in the shallows.
    Vec3f lastDryPos = legStart;
    r.allowedSurvivableDrop = allowSurvivableDrop;  // mirrors the navmesh's own drop flag; never reclassified mid-leg anymore

    // A `walk-via` waypoint means "pass through/near here en route to the next one", not "stop on
    // this exact point" - a short leg can be overshot within a single burst at this engine's real
    // per-tick movement rate (measured: 588/600 units of overall route closed in one burst, yet the
    // literal euclidean check to the immediate leg's own target never fired because the party had
    // already run past it). Project the party's live position onto the leg's own direction vector
    // and treat having traveled at least the leg's own length as arrived too, regardless of lateral
    // drift or overshoot past the literal point.
    Vec3f legVec = legGoal - legStart;
    float legLen = std::sqrt(legVec.x * legVec.x + legVec.y * legVec.y);
    Vec2f legDir = legLen > 1.0f ? Vec2f{legVec.x / legLen, legVec.y / legLen} : Vec2f{0.0f, 0.0f};
    auto alongLegDistance = [&](const Vec3f &pos) {
        return (pos.x - legStart.x) * legDir.x + (pos.y - legStart.y) * legDir.y;
    };
    auto arrivedAtLeg = [&](const Vec3f &pos) {
        if (distance3D(pos, legGoal) <= tolerance)
            return true;
        // the projection shortcut below assumes crossing the leg's own XY extent means the
        // leg is walked - true for ordinary flat/sloped ground, false for the sector graph's own
        // drop leg, where forward momentum carries the party past that XY threshold while still
        // FALLING, well before it lands on the far side's floor (measured live: the party was
        // marked "arrived" at the drop waypoint mid-air, then the next leg aimed at a target reached
        // through the sector it never actually landed in, and stalled bouncing off that sector's own
        // walls). Require the party to be grounded before this shortcut counts a drop leg as
        // arrived; never applies to an ordinary leg.
        //
        // later: grounded alone is not enough either - measured live in the Mad
        // Necromancer's Lab, the fine field never leaves the entry hall's own floor at all (every
        // cell it samples there is a real, solid, ungrounded-never-triggers standing spot), so the
        // party walks the leg's own XY extent WITHOUT EVER FALLING and this shortcut still fired,
        // "arriving" at a waypoint 1024 units above the real target with the next leg then aimed at
        // a point reached through a sector the party never actually entered. A drop leg's own
        // shortcut additionally has to land near the TARGET'S floor, not just any floor.
        //
        // (tried and reverted, see project notes): making this
        // unconditional (dropping the `allowSurvivableDrop` gate) so the Mad Necromancer's Lab's
        // own un-flagged drop leg can't falsely "arrive" via plain XY-overshoot while still on the
        // hall's own floor regresses `WalkRouteIndoorCrossesFirstPortalTowardChestSector`'s own
        // leg 0 - an un-flagged, legitimate 1520-unit one-burst elevation change that apparently
        // does NOT land within `tolerance` of its own target Z in that same burst (measured:
        // distance_closed 722 -> 434, legs_done 1 -> 0). Left exactly as `allowSurvivableDrop`
        // gates it; the lab's own false-arrival-before-reclassification problem is still open.
        if (allowSurvivableDrop) {
            if (pParty->isAirborne())
                return false;
            if (std::abs(pos.z - legGoal.z) > tolerance)
                return false;
        }
        return legLen > 1.0f && alongLegDistance(pos) >= legLen;
    };

    // own new stop condition: which live actors are inside the corridor as PLANNED - the
    // leg's own line from where it STARTS to its target - at the moment the leg begins. The ongoing
    // check below re-projects from the party's CURRENT (live) position every burst instead of this
    // fixed snapshot: as the party advances, the remaining tunnel shortens and shifts with it (the
    // "remaining legs" the epic's own AC names), so an actor the original plan never saw - whether
    // because it moved or because the party's own progress brought it into view - shows up as "new"
    // exactly once, the moment it's first inside the LIVE corridor. Same "not predicted, just
    // reported" rule the rest of this fact family follows: nothing here is anticipated in advance.
    std::set<int> legStartBaseline = preseededBaseline;
    for (const CorridorActor &c : computeCorridor(legStart, legGoal))
        legStartBaseline.insert(c.index);
    std::set<int> baselineIds = legStartBaseline;

    // `corridorCheckpoints` are the ORIGINAL navmesh waypoints a pursuit-merged leg
    // passes through (empty for every other caller). Without this, a long merged leg keeps ONE
    // baseline snapshot for its entire length, and the "seen but not yet hostile, so learned as
    // baseline" rule two paragraphs below (`matters` false -> `baselineIds.insert`) then EXEMPTS
    // that actor for the rest of the leg even once it later closes to melee range - a real leg
    // boundary would have re-snapshotted the corridor fresh at each corner instead (measured live,
    // this ticket: `WalkRouteReplansWhenActorEntersCorridor`'s stalker, dismissed as too-far near
    // the start of a lookahead-merged single-leg route, closed in and hit the party for `event
    // (damage-taken)` well before any corridor-changed fired). At each checkpoint crossing, forget
    // only the MID-LEG dismissals (back to `legStartBaseline`, never a blind re-scan here) - the
    // very next corridor scan below (using the live `burstStartPos`) re-judges anything not in
    // that set against its CURRENT position, so nothing gets silently re-exempted without a
    // `matters` check the way an extra blind scan right here would.
    size_t nextCheckpoint = 0;
    auto refreshBaselineAtCheckpoints = [&]() {
        while (nextCheckpoint < corridorCheckpoints.size() &&
               alongLegDistance(pParty->pos) >= alongLegDistance(corridorCheckpoints[nextCheckpoint])) {
            baselineIds = legStartBaseline;
            nextCheckpoint++;
        }
    };

    size_t eventsBefore = g_pendingEvents.size();
    int consecutiveBlocked = 0;
    constexpr int kBurstTicks = 8;

    // a flagged drop leg gets a few more door-open attempts than an ordinary leg -
    // its own fine-field routing wandered unpredictably before N4 removed the fine-field
    // machinery entirely; the wider bound is still useful for the door-open reaction below.
    constexpr int kMaxRecoveryAttemptsForDropLeg = 3;
    int doorOpenAttempts = 0;  // at most one open-attempt per ordinary leg, see its use below

    // steward 2026-09-09: a leg that slides along a wall or among a knot of pirates keeps "moving"
    // without ever getting nearer, and used to spend its whole tick budget doing so - measured: 400
    // ticks, 24 game minutes, 200 units of back-and-forth, three legs in a row, the exhaustion clock
    // ticking. Eight bursts without gaining 25 units on the leg goal is a stall, and says so.
    // bounded neutral back-off. 3 per leg (the wall-block ladder gives a leg three tries elsewhere);
    // 200 u back-off (> actor r=60 + party radius, so contact ends). No extra tick wait: 0/256/1024 all arrive (KB).
    constexpr int kMaxNeutralWaitsPerLeg = 3;
    bool detouredAroundNeutral = false;  // latch: a detour on this leg went round a non-hostile actor
    const bool neutralBackOffOff = std::getenv("MM8_NEUTRAL_BACKOFF_OFF") != nullptr;  // test-only: shows the pinning test red without the reaction
    constexpr float kNeutralBackOffUnits = 200.0f;
    int neutralWaits = 0;
    constexpr int kNoProgressBursts = 8;
    constexpr float kProgressUnits = 25.0f;
    float bestLegDist = planarDistance(pParty->pos, legGoal);
    int burstsSinceProgress = 0;
    int detoursAtLastProgress = 0;
    for (int burst = 0; burst < maxBurstsPerLeg; burst++) {
        r.bursts = burst;
        Vec3f burstStartPos = pParty->pos;  // teleporter detection, see the check below
        if (!partyIsDrowning()) {
            // The engine sets its drowning flag a tick late, so the floor under the party must be dry as well.
            bool burstOnWater = false;
            int burstFace = 0;
            if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR)
                ODM_GetFloorLevel(pParty->pos, &burstOnWater, &burstFace);
            if (!burstOnWater)
                lastDryPos = pParty->pos;
        }
        if (g_traceBursts)
            MM_INFO("[ScenarioReplay] leg burst {} at ({:.0f},{:.0f},{:.0f}) yaw {} legDist {:.0f} blocked={} detours={} "
                         "contact={}", burst, pParty->pos.x, pParty->pos.y, pParty->pos.z, pParty->_viewYaw,
                         planarDistance(pParty->pos, legGoal), g_lastTickBlocked, r.detours.size(),
                         describeCollision(g_lastNonEmptyCollision));
        {
            float legDist = planarDistance(pParty->pos, legGoal);
            if (legDist < bestLegDist - kProgressUnits) {
                bestLegDist = legDist;
                burstsSinceProgress = 0;
            } else if (g_lastTickBlocked || static_cast<int>(r.detours.size()) != detoursAtLastProgress) {
                // A burst that ended against something, or spent on a sidestep around an actor, is
                // the block ladder's business below - only free-moving-yet-not-nearer bursts count
                // as sliding (measured: the friendly-blocker route test's own sidesteps read as a
                // stall and its leg was cut short 199 units out).
                detoursAtLastProgress = static_cast<int>(r.detours.size());
            } else if (++burstsSinceProgress > kNoProgressBursts) {
                r.stoppedBecause = "tick_limit";
                r.blockedBy = fmt::format("no progress toward the leg goal over {} bursts (sliding, not blocked)",
                                          kNoProgressBursts);
                MM_INFO("[ScenarioReplay] leg to ({:.0f},{:.0f},{:.0f}) stalled at ({:.0f},{:.0f},{:.0f}), {:.0f} units short{}",
                             legGoal.x, legGoal.y, legGoal.z, pParty->pos.x, pParty->pos.y, pParty->pos.z, legDist,
                             describeGroundAround(game));
                return r;
            }
        }
        if (arrivedAtLeg(pParty->pos))
            return r;  // "arrived" - the default set above

        // The leg goal is already a navmesh waypoint (fine-grained, doors/drops already accounted
        // for by the planner) - the executor just walks the straight line to it. `allowSurvivableDrop`
        // (set by the navmesh's own `waypointNeedsJump`/drop-link flags via `legAllowsSurvivableDrop`,
        // see the caller) still lets `walkForward` take a genuine drop across this leg.
        bool stalledUnused = false;
        g_inRouteLegWalk = true;
        walkTowards(game, legGoal, tolerance, 1, &stalledUnused, allowSurvivableDrop);
        g_inRouteLegWalk = false;
        r.bursts = burst + 1;
        if (!g_bodyAheadOfInvisibleParty.empty()) {
            r.stoppedBecause = "event";
            r.eventType = "body-in-the-way";
            return r;
        }

        if (partyIsDrowning() && !g_wadeLegCommitted) {
            // Walk back out - a party left standing in water is a party whose next plan has no dry
            // cell to start from (measured: every following round then reported "no route" from
            // inside the sea).
            bool backOut = false;
            // a party already nearer the dry leg goal than the leg start finishes the crossing - stepping back
            // walked the same water twice (measured Alvar (-17408,-6104): drowned 58 u short of the far shore, then waded
            // 460 u back, and the next plan did it all again until the party died).
            bool goalWet = false;
            int goalFace = 0;
            if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR)
                ODM_GetFloorLevel(legGoal, &goalWet, &goalFace);
            // for the player's party only when the far shore is a few steps away, and one burst (a burst carries ~600 u and
            // more of them swing across the goal). Alvar town (16880,18426): 507 u short, four bursts toward the goal swam on and the
            // step back that followed left the party in the water, 6 drowning ticks a round. Other parties keep the old walk: the
            // quest cards were proven with it (ravenshore-arions-daughter goes red on the new one).
            const bool playerWalk = playersParty();
            if (!goalWet && (!playerWalk || planarDistance(pParty->pos, legGoal) <= kDrownFinishUnits) &&
                planarDistance(pParty->pos, legGoal) < planarDistance(pParty->pos, legStart)) {
                // Out of the water, not merely "within tolerance".
                walkTowards(game, legGoal, std::min(tolerance, 20.0f), playerWalk ? 1 : 4, &backOut, allowSurvivableDrop);
                if (!partyIsDrowning())
                    continue;
            }
            if (playerWalk)
                walkTowards(game, lastDryPos, 20.0f, 6, &backOut);
            else
                walkTowards(game, legStart, 60.0f, 2, &backOut);
            if (playerWalk && partyIsDrowning()) {
                // still in the water after the step back. A re-plan from here walks the same water again, a
                // round of drowning each time (measured: three rounds, the party at 11 of 466 hp), so control goes back now.
                r.stoppedBecause = "event";
                r.eventType = "damage-taken";
                r.blockedBy = "the party walked into water, is drowning and could not step back out of it";
                return r;
            }
            r.stoppedBecause = "blocked";
            r.blockedBy = "the party walked into water and is drowning (10% of max HP every 128 ticks) - MM8 "
                          "crosses this water by teleporter pad, not by swimming; the party has stepped back out";
            return r;
        }
        int hostileIndex = -1;
        if (std::optional<std::string> stopper = firstInterferingEvent(eventsBefore, &hostileIndex)) {
            r.eventType = *stopper;
            r.stoppedBecause = "event";
            if (hostileIndex >= 0)
                reflexTurnBasedOnEncounter(game, hostileIndex);
            return r;
        }
        if (hostileCameNear(legGoal)) {
            r.eventType = "actor-hostile-in-range";
            r.stoppedBecause = "event";
            return r;
        }

        // Same teleporter stop as `walkTowards`' own loop above - see its comment. Measured
        // against the BURST's own start, never the leg's: a legitimate leg routinely covers more
        // than 1500 units across its bursts, and comparing against the leg start flagged ordinary
        // walking as a teleport (measured live: every walk in the run stopped after one burst).
        if (planarDistance(burstStartPos, pParty->pos) > 1500.0f) {
            r.stoppedBecause = "teleported";
            return r;
        }

        refreshBaselineAtCheckpoints();

        // The corridor of the stretch this burst just walked plus what remains of the leg - from the
        // burst's own start, not the party's current position: a burst now ends AT its goal
        // (`safeWalkTicksAhead`), where a party-to-goal corridor is zero-length and a newcomer that
        // stepped in during the burst would never be seen.
        for (const CorridorActor &c : computeCorridor(burstStartPos, legGoal)) {
            if (!baselineIds.count(c.index)) {
                // idol-run 2026-09-09: a newcomer in the corridor ends the leg only when it matters - a hostile
                // close enough to swing at (407), or one standing on the line. Twelve couatls circling a
                // stairwell had every leg "corridor-changed" 34 rounds running, the party never moving
                // (measured). Anything else is noted and the walk goes on.
                float toParty = planarDistance(Vec3f{c.x, c.y, 0.0f}, Vec3f{pParty->pos.x, pParty->pos.y, 0.0f});
                bool matters = c.hostile && (toParty <= 407.0f || c.offset <= 64.0f);
                if (matters) {
                    r.stoppedBecause = "corridor-changed";
                    g_corridorFrom = burstStartPos;
                    g_corridorFromValid = true;
                    return r;
                }
                baselineIds.insert(c.index);
            }
        }

        // a flagged drop leg mid-fall reads as "blocked" here for a reason that has
        // nothing to do with an obstruction - `walkForward`'s `shortOfExpected` check compares the
        // burst's horizontal travel against GROUND speed, and a falling party legitimately covers
        // less XY per tick than that while it's still in the air. Measured live: two straight
        // bursts of genuine mid-air descent both came back `g_lastTickBlocked=true` with no
        // collision ever named, tripped the same 2-strikes ladder below, and ended the leg
        // `blocked (none)` while the party was still over the drop - not on solid ground
        // (`bodyFits=false` on the resulting stall cell). Airborne is never a stall for this kind
        // of leg; keep letting the coarse walk retry until it actually lands.
        if (allowSurvivableDrop && pParty->isAirborne()) {
            g_lastTickBlocked = false;
            consecutiveBlocked = 0;
        }

        if (g_lastTickBlocked) {
            if (++consecutiveBlocked >= 2) {
                // Same bounded non-hostile sidestep C10 gave `execWalkToward` - a plan should not
                // be derailed by the exact recurring situation that ticket already solved.
                ContactGeometry blocker = buildContactGeometry(g_lastNonEmptyCollision);
                // (find-the-prophecies-of-the-snake): a closed door that sits INSIDE one
                // sector (not on a portal boundary) is invisible to a route's own
                // `closedDoorIdsAlongRoute` - that only flags doors on the path's own portal/link
                // faces, and this one never crosses a sector boundary at all (measured live in the
                // Abandoned Temple: "blocked (face#2201 of sector#12 (door#109))", the SAME sector
                // on both sides). Open it here, at the point of contact, the same production
                // entrypoint `openIndoorDoorIfClosed` already uses for the portal-chain case -
                // bounded to once per leg (a few more for a flagged drop leg, see above) so a door
                // that genuinely will not open (no lever pulled, a real dead end) still reports
                // blocked instead of retrying forever.
                int maxDoorOpenAttempts = allowSurvivableDrop ? kMaxRecoveryAttemptsForDropLeg : 1;
                if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && blocker.kind == "face" && blocker.doorId >= 0 && doorOpenAttempts < maxDoorOpenAttempts) {
                    doorOpenAttempts++;
                    std::string doorGap;
                    if (openIndoorDoorIfClosed(game, static_cast<uint32_t>(blocker.doorId), &doorGap)) {
                        MM_INFO("[ScenarioReplay] leg blocked by closed door#{} - opened it, retrying the leg",
                                     blocker.doorId);
                        consecutiveBlocked = 0;
                        g_lastTickBlocked = false;
                        continue;
                    }
                    MM_INFO("[ScenarioReplay] leg blocked by door#{} - it would not open: {}", blocker.doorId, doorGap);
                }
                if (blocker.kind == "actor" && blocker.hostility == "friendly" &&
                    static_cast<int>(r.detours.size()) < maxDetoursPerLeg * (1 + neutralWaits) && burst + 1 < maxBurstsPerLeg) {
                    // steward 2026-09-09: go ROUND the villager, not away from it. The free-direction
                    // sidestep walked ~600 units to the engine's free spot and then aimed straight
                    // back at the leg goal - through the same villager - six times running
                    // (measured with MM8_SCENARIO_TRACE_BURSTS=1 on `WalkRouteCompletesMultiLegRoute`).
                    // A player steps past a person: aim at a point beside the actor, on the side of
                    // the leg's line the actor is NOT on, one body's width clear of its cylinder,
                    // then carry on toward the leg goal from there.
                    if (blocker.actorIndex >= 0 && static_cast<size_t>(blocker.actorIndex) < pActors.size()) {
                        const Actor &villager = pActors[blocker.actorIndex];
                        // a villager standing ON the waypoint (Shadowspire: the peasant at
                        // the Mystical Mayhem door stands 29 u from leg 0's aim) makes that waypoint
                        // unreachable for every detour - each one re-aims straight back at it. The
                        // body is the reason the party can come no closer, so the leg is as walked as
                        // it can be: carry on from here to the next waypoint, the way a player walks
                        // past a person standing on the spot they were heading for.
                        float goalToVillager = planarDistance(legGoal, villager.pos);
                        float partyToVillager = planarDistance(pParty->pos, villager.pos);
                        if (goalToVillager < static_cast<float>(villager.radius) + 100.0f &&
                            partyToVillager < static_cast<float>(villager.radius) + 200.0f) {
                            MM_INFO("[ScenarioReplay] LEG-OCCUPIED actor='{}' #{} stands {:.0f} u from the leg goal, party {:.0f} u from it - leg counted walked",
                                         blocker.actorName, blocker.actorIndex, goalToVillager, partyToVillager);
                            r.stoppedBecause = "arrived";
                            return r;
                        }
                        Vec3f dir{legGoal.x - pParty->pos.x, legGoal.y - pParty->pos.y, 0.0f};
                        float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
                        if (len > 1.0f) {
                            dir.x /= len;
                            dir.y /= len;
                            // a villager that presses the party against a wall (Shadowspire's
                            // Mystical Mayhem apron: wall to the west, peasant to the north) refuses every
                            // step toward her side, and the one side the wall leaves open is only found by
                            // asking the engine - so back off first, then take the side whose walk to a
                            // point beside her AND on past her the engine says is clear. Neither clear
                            // (or both): the old alternation.
                            const float villagerR = static_cast<float>(villager.radius);
                            Vec3f beforeAround = pParty->pos;
                            bool aroundStalled = false;
                            // Only from the second detour of a leg: the first keeps the plain walk-round the corpus was proven on; a
                            // detour that did not get past her is the one that needs the engine-probed side.
                            const bool pressed = !r.detours.empty() && partyToVillager < villagerR + 115.0f;
                            if (pressed && partyToVillager > 1.0f) {
                                Vec3f away{pParty->pos.x + (pParty->pos.x - villager.pos.x) / partyToVillager * 140.0f,
                                           pParty->pos.y + (pParty->pos.y - villager.pos.y) / partyToVillager * 140.0f, pParty->pos.z};
                                if (engineProbeMove(pParty->pos, away, 140.0f).traveled > 60.0f)
                                    walkTowards(game, away, 40.0f, 1, &aroundStalled);
                            }
                            float clearance = villagerR + 160.0f;
                            auto besideFor = [&](float s) {
                                return Vec3f{villager.pos.x - dir.y * s * clearance, villager.pos.y + dir.x * s * clearance, pParty->pos.z};
                            };
                            auto pastFor = [&](const Vec3f &b) {
                                return Vec3f{b.x + dir.x * (villagerR * 2.0f + 200.0f), b.y + dir.y * (villagerR * 2.0f + 200.0f), b.z};
                            };
                            auto segClear = [&](const Vec3f &a, const Vec3f &b) {
                                float want = planarDistance(a, b);
                                EngineMoveProbe pr = engineProbeMove(a, b, want);
                                return !pr.noFloor && !pr.onWater && pr.traveled >= want * 0.8f;
                            };
                            auto sideClear = [&](float s) {
                                Vec3f b = besideFor(s);
                                return segClear(pParty->pos, b) && segClear(b, pastFor(b));
                            };
                            Vec3f toActor{villager.pos.x - pParty->pos.x, villager.pos.y - pParty->pos.y, 0.0f};
                            float cross = dir.x * toActor.y - dir.y * toActor.x;
                            float sideSign = cross > 0 ? -1.0f : 1.0f;  // the actor sits on the +cross side: pass on the other
                            // ...unless that side was tried and stalled (a wall beside the villager -
                            // measured: the control's own spawn stands between a hut and the party):
                            // every other detour takes the other side.
                            if (r.detours.size() % 2 == 1)
                                sideSign = -sideSign;
                            bool preferredClear = !pressed || sideClear(sideSign);
                            if (pressed && !preferredClear && sideClear(-sideSign))
                                sideSign = -sideSign;
                            Vec3f beside = besideFor(sideSign);
                            std::string side = sideSign > 0 ? "left" : "right";
                            walkTowards(game, beside, 60.0f, 3, &aroundStalled);
                            if (pressed && planarDistance(pParty->pos, beside) < 90.0f)
                                walkTowards(game, pastFor(beside), 60.0f, 2, &aroundStalled);
                            // Already pressed against the villager, the step beside it is refused by the
                            // same body (measured: `WalkTowardSidestepsNonHostileActor`, three detours of
                            // 0 units). Then the engine's own free direction - a step back or aside first,
                            // the way `walk-toward`'s sidestep always worked - and round from there.
                            if (planarDistance(beforeAround, pParty->pos) < 30.0f) {
                                FreeDirection freeDir = nearestFreeDirection(pParty->pos);
                                if (freeDir.found)
                                    walkTowards(game, Vec3f{freeDir.x, freeDir.y, pParty->pos.z}, 60.0f, 1, &aroundStalled);
                            }
                            burst++;
                            MM_INFO("[ScenarioReplay] DETOUR {} actor='{}' #{} side={} pressed={} at=({:.0f},{:.0f},{:.0f}) moved={:.0f}",
                                         r.detours.size() + 1, blocker.actorName, blocker.actorIndex, side, pressed, pParty->pos.x,
                                         pParty->pos.y, pParty->pos.z, planarDistance(beforeAround, pParty->pos));
                            r.detours.push_back({fmt::format("{} #{}", blocker.actorName, blocker.actorIndex), side});
                            detouredAroundNeutral = true;
                            consecutiveBlocked = 0;
                            continue;
                        }
                    }
                    FreeDirection freeDir = nearestFreeDirection(pParty->pos);
                    if (freeDir.found) {
                        int freeYawGame = yawToGame(freeDir.bearingDeg * 3.14159265f / 180.0f);
                        std::string side = angleDelta(freeYawGame, pParty->_viewYaw) > 0 ? "left" : "right";
                        bool sidestepStalled = false;
                        walkTowards(game, Vec3f{freeDir.x, freeDir.y, pParty->pos.z}, 60.0f, 1, &sidestepStalled);
                        burst++;
                        r.detours.push_back({fmt::format("{} #{}", blocker.actorName, blocker.actorIndex), side});
                        detouredAroundNeutral = true;
                        consecutiveBlocked = 0;
                        continue;
                    }
                }
                // A hostile standing in the road is the single most common way a long walk ends
                // (measured on the idol quest, both with a model driving and with the plan
                // replayed straight). left it to the agent on purpose - "the primitive
                // executes, it does not choose" - but a wandering pirate is not a choice, it is
                // weather: every route across Dagger Wound Island meets one, and every one of
                // them cost a whole round (or forty replans) to notice and answer. So the leg now
                // swings, through the SAME bounded ladder `walk-to` already used since
                // at most `kMaxFightsPerWalk` fights per call, never below the party-hp floor,
                // and never at all when a scenario sets `disable_auto_fight`.
                // ...but only in a lane that actually fights. With `disable_auto_fight` set (the
                // model lane, where the agent owns fight-or-flee) the ladder can only ever return
                // `Aborted`, and taking that branch replaced the leg's own `blocked_by` - the
                // engine's own collision description - with the ladder's refusal text. Measured:
                // the model lane then needed 54 rounds to reach Hiss' Hut instead of 7, twice in
                // a row, for a message change alone (idol-run 2026-09-08).
                if (ctx && fightsFought && !g_disableAutoFight) {
                    std::string fightGap;
                    FightOutcome outcome = fightBlockingActorIfHostile(game, *ctx, fightsFought, &fightGap);
                    if (outcome == FightOutcome::Resumed) {
                        consecutiveBlocked = 0;
                        g_lastTickBlocked = false;
                        continue;  // the road is clear now - keep walking this same leg
                    }
                    if (outcome == FightOutcome::Aborted) {
                        r.stoppedBecause = "blocked";
                        r.blockedBy = fightGap;
                        return r;
                    }
                }
                // last resort, only where the leg would end `blocked`. A friendly actor that touches the
                // party faces it and stops (`Actor::AI_FaceObject`: `Interacting`, renewed per contact), so a row of
                // neutrals stays frozen while the party presses it, and the detour round it ends against a wall beside
                // the row (Necromancers' Guild step 97, face#1231) once contact has already ended. Latch: an earlier
                // detour on THIS leg went round a non-hostile actor. Then step
                // back off 200 u out of contact and walk the leg again with a fresh detour budget. Arriving legs never get here.
                if (!neutralBackOffOff && detouredAroundNeutral && neutralWaits < kMaxNeutralWaitsPerLeg && burst + 1 < maxBurstsPerLeg) {
                    neutralWaits++;
                    r.neutralWaits = neutralWaits;
                    Vec3f back{legStart.x - pParty->pos.x, legStart.y - pParty->pos.y, 0.0f};
                    float backLen = std::sqrt(back.x * back.x + back.y * back.y);
                    if (backLen > 1.0f) {
                        float step = std::min(backLen, kNeutralBackOffUnits);
                        bool backStalled = false;
                        walkTowards(game, Vec3f{pParty->pos.x + back.x / backLen * step, pParty->pos.y + back.y / backLen * step,
                                                pParty->pos.z}, 40.0f, 4, &backStalled);
                    }
                    MM_INFO("[ScenarioReplay] NEUTRAL-WAIT {}/{} backed off to ({:.0f},{:.0f}), re-walking the leg", neutralWaits,
                                 kMaxNeutralWaitsPerLeg, pParty->pos.x, pParty->pos.y);
                    consecutiveBlocked = 0;
                    g_lastTickBlocked = false;
                    continue;
                }
                r.stoppedBecause = "blocked";
                r.blockedBy = describeCollision(g_lastNonEmptyCollision);
                return r;
            }
        } else {
            consecutiveBlocked = 0;
        }
    }

    if (arrivedAtLeg(pParty->pos))
        r.stoppedBecause = "arrived";  // final burst's own arrival, same catch `execWalkToward` uses
    else
        r.stoppedBecause = "tick_limit";
    return r;
}

// (epic C3): the step-until-event primitive - ONE bounded leg, handed straight
// back to the agent at the first thing that happens (an event, a block, a teleporter, the tick
// budget); it never replans and never fights. steward 2026-09-11: the leg itself is `runWalkViaLeg`,
// the same leg `walk-via` and `walk-route` (and so `go-to`) walk - this verb used to carry its own
// copy of that loop, minus whatever the shared one had learned since. `max_ticks` is honoured in
// units of the 8-tick burst.
bool execWalkToward(EngineController &game, const ScenarioStep &step, std::string *gapReason, ReplayContext *ctx) {
    // the card's own `walk-toward` crosses a sector seam the way a player does (see `setSeamFloorResolve`).
    // Scoped to this verb on purpose: the planner's route legs, and `go-to`'s own drops (the survivable lane takes the
    // same d19 seam as a flagged drop), keep reading a seam's pit as a drop, so no earlier step of any card moves.
    struct SeamFloorScope {
        bool previous = seamFloorResolve();
        SeamFloorScope() { setSeamFloorResolve(true); }
        ~SeamFloorScope() { setSeamFloorResolve(previous); }
    } seamFloorScope;
    leaveTurnBasedIfNeeded(game);
    Vec3f goal;
    std::string resolved;
    if (!resolveWalkTowardTarget(step, &goal, &resolved, gapReason))
        return false;

    // (C11): this leg's own target becomes the corridor's projection endpoint for every
    // `situation.json` dump until the next walk verb.
    g_corridorGoal = goal;
    g_corridorGoalValid = true;
    g_corridorFromValid = false;

    // A teleporter pad has to be stepped ON, not merely reached (`kPadArriveTolerance`).
    float tolerance = targetIsTeleporterPad(resolved) ? kPadArriveTolerance : 150.0f;
    if (auto reachIt = step.fields.find("reach"); reachIt != step.fields.end())
        tolerance = static_cast<float>(parseDouble(reachIt->second.c_str()));

    constexpr int kBurstTicks = 8;
    constexpr int kDefaultMaxTicks = 400;
    int maxTicks = kDefaultMaxTicks;
    if (auto ticksIt = step.fields.find("max_ticks"); ticksIt != step.fields.end())
        maxTicks = parseInt(ticksIt->second.c_str());
    int maxBursts = std::max(1, (maxTicks + kBurstTicks - 1) / kBurstTicks);
    constexpr int kMaxDetoursPerLeg = 3;  // (C10): bounded per leg

    // `event_radius` scopes an override of the events channel's own `g_situationHostileRangeR`
    // (default 500) to this one leg, restored once it is done.
    float savedRangeR = g_situationHostileRangeR;
    if (auto rIt = step.fields.find("event_radius"); rIt != step.fields.end())
        g_situationHostileRangeR = static_cast<float>(parseDouble(rIt->second.c_str()));

    Vec3f before = pParty->pos;
    int fightsFought = 0;
    WalkViaLegResult leg = runWalkViaLeg(game, goal, tolerance, maxBursts, kMaxDetoursPerLeg, {}, ctx,
                                         ctx ? &fightsFought : nullptr);
    g_situationHostileRangeR = savedRangeR;

    // the leg counts a goal it ran past as walked. A player who asked for this spot turns round and steps back to it,
    // and a walk that still ends outside `reach` has stopped short of the spot, it has not arrived.
    if (playersParty() && leg.stoppedBecause == "arrived") {
        for (int back = 0; back < 3 && distance3D(pParty->pos, goal) > tolerance; back++) {
            const float left = distance3D(pParty->pos, goal);
            walkTowards(game, goal, tolerance, 1);
            leg.bursts++;
            if (distance3D(pParty->pos, goal) >= left)
                break;
        }
        if (distance3D(pParty->pos, goal) > tolerance)
            leg.stoppedBecause = "short";
    }
    int ticksElapsed = leg.bursts * kBurstTicks;
    float distanceClosed = distance3D(before, goal) - distance3D(pParty->pos, goal);
    float distanceRemaining = distance3D(pParty->pos, goal);
    g_lastWalkToward = WalkTowardOutcome{true,          resolved,          leg.stoppedBecause, leg.eventType,
                                          leg.blockedBy, distanceClosed,    distanceRemaining,  ticksElapsed,
                                          maxTicks,      fightsFought, leg.detours};

    *gapReason = fmt::format(
        "walk-toward '{}': stopped_because={}{}{} distance_closed={:.0f} distance_remaining={:.0f} "
        "ticks={}/{} detours={}",
        resolved, leg.stoppedBecause, leg.stoppedBecause == "event" ? fmt::format(" ({})", leg.eventType) : "",
        leg.stoppedBecause == "blocked" ? fmt::format(" ({})", leg.blockedBy) : "", distanceClosed,
        distanceRemaining, ticksElapsed, maxTicks, leg.detours.size());
    // A primitive EXECUTES, it does not choose - every stop is a valid outcome the agent decides
    // about next, never a scenario-replay GAP the way an unresolved target above already is.
    return true;
}

bool execWalkVia(EngineController &game, const ScenarioStep &step, std::string *gapReason,
                 ReplayContext *ctx) {
    int fightsFought = 0;  // idol-run 2026-09-08: bounded per call by `kMaxFightsPerWalk`, see runWalkViaLeg
    leaveTurnBasedIfNeeded(game);
    g_localFieldRoutesBuilt = 0;  // run 3: one counter per verb call, not cumulative across calls
    std::vector<Vec3f> waypoints;
    if (!resolveWalkViaWaypoints(step, &waypoints, gapReason))
        return false;

    float tolerance = 150.0f;  // same "how close counts as arrived" default `walk-toward` uses
    if (auto it = step.fields.find("reach"); it != step.fields.end())
        tolerance = static_cast<float>(parseDouble(it->second.c_str()));
    constexpr int kBurstTicks = 8;
    constexpr int kDefaultMaxTicksPerLeg = 400;  // same default `walk-toward` uses, applied PER LEG
    int maxTicksPerLeg = kDefaultMaxTicksPerLeg;
    if (auto it = step.fields.find("max_ticks"); it != step.fields.end())
        maxTicksPerLeg = parseInt(it->second.c_str());
    int maxBurstsPerLeg = std::max(1, (maxTicksPerLeg + kBurstTicks - 1) / kBurstTicks);
    constexpr int kMaxDetoursPerLeg = 3;  // same bound C10's own execWalkToward uses

    Vec3f overallStart = pParty->pos;
    Vec3f finalGoal = waypoints.back();
    std::string stoppedBecause = "arrived";
    std::string eventType, blockedBy;
    std::vector<WalkTowardDetour> allDetours;
    int legsDone = 0;

    for (size_t legIdx = 0; legIdx < waypoints.size(); legIdx++) {
        Vec3f legGoal = waypoints[legIdx];
        // this leg's own target becomes the corridor's projection endpoint for every
        // `situation.json` dump - refreshed every leg, so a card read mid-`walk-via` (or after an
        // early stop) always shows the corridor of the leg actually in flight.
        g_corridorGoal = legGoal;
        g_corridorGoalValid = true;
        g_corridorFromValid = false;

        // A tighter-than-ordinary arrival tolerance (a teleporter pad, which must be stepped ON)
        // belongs to the FINAL leg only. Applied to every intermediate waypoint it starves the
        // walk instead: the coarse burst-follower cannot land within 30 units of a mid-route grid
        // cell, so leg 1 burns its whole tick budget without ever counting as arrived - measured
        // live, 95 rounds of `tick_limit` a few hundred units from the pad, against 6 rounds
        // before the tight tolerance was introduced.
        bool isFinalLeg = legIdx + 1 == waypoints.size();
        float legTolerance = isFinalLeg ? tolerance : std::max(tolerance, 150.0f);
        WalkViaLegResult leg = runWalkViaLeg(game, legGoal, legTolerance, maxBurstsPerLeg, kMaxDetoursPerLeg,
                                              {}, ctx, &fightsFought);
        allDetours.insert(allDetours.end(), leg.detours.begin(), leg.detours.end());

        if (leg.stoppedBecause != "arrived") {
            stoppedBecause = leg.stoppedBecause;
            eventType = leg.eventType;
            blockedBy = leg.blockedBy;
            break;  // legsDone stays at the count of FULLY completed legs before this one
        }
        legsDone++;
        stoppedBecause = "arrived";  // stands as the final value if the loop runs out of legs
    }

    std::vector<Vec3f> remaining(waypoints.begin() + legsDone, waypoints.end());
    float distanceClosed = distance3D(overallStart, finalGoal) - distance3D(pParty->pos, finalGoal);
    float distanceRemaining = distance3D(pParty->pos, finalGoal);

    g_lastWalkVia = WalkViaOutcome{true,      legsDone,          static_cast<int>(waypoints.size()),
                                    stoppedBecause, eventType,   blockedBy,
                                    allDetours, distanceClosed,   distanceRemaining, remaining};

    *gapReason = fmt::format(
        "walk-via: legs_done={}/{} stopped_because={}{}{} distance_closed={:.0f} distance_remaining={:.0f} "
        "detours={}",
        legsDone, waypoints.size(), stoppedBecause,
        stoppedBecause == "event" ? fmt::format(" ({})", eventType) : "",
        stoppedBecause == "blocked" ? fmt::format(" ({})", blockedBy) : "", distanceClosed,
        distanceRemaining, allDetours.size());
    // Same "a primitive executes, it does not choose" rule `execWalkToward` follows - every one of
    // `arrived`/`event`/`blocked`/`tick_limit`/`corridor-changed` is a valid, expected outcome the
    // agent decides what to do about next, never a scenario-replay GAP.
    return true;
}

// the engine's own verdict on the straight last stretch to an off-mesh goal. A fall is accepted only
// when it is what lands the party on the goal (the house rule: damage only to actually get there).
constexpr float kOffMeshApproachMaxReach = 600.0f;

bool offMeshApproachFeasible(const Vec3f &from, const Vec3f &goal) {
    float dist = planarDistance(from, goal);
    if (dist <= 8.0f)
        return true;
    if (dist > kOffMeshApproachMaxReach)
        return false;
    EngineMoveProbe probe = engineProbeMove(from, Vec3f{goal.x, goal.y, from.z}, dist);
    return !probe.noFloor && !probe.blocked && !probe.airborne && planarDistance(probe.position, goal) <= 100.0f &&
           std::abs(probe.position.z - goal.z) <= 128.0f;  // ending on the goal's own floor, not under a ledge it hangs on
}

// after the path's end, walk to an off-mesh goal in steps the engine's own movement probe allows -
// refuse only what the engine refuses, never what a local ledge/oscillation rule merely suspects.
void approachOffMeshGoal(EngineController &game, const Vec3f &goal, float tolerance) {
    // each approach step aims at `next`; the call's own goal is what a car step must be at (see rideCarStepRefused).
    struct ApproachGoalScope {
        const Vec3f *prev = g_approachFinalGoal;
        explicit ApproachGoalScope(const Vec3f *g) { g_approachFinalGoal = g; }
        ~ApproachGoalScope() { g_approachFinalGoal = prev; }
    } approachGoalScope(&goal);
    float best3d = distance3D(pParty->pos, goal);
    for (int step = 0; step < 24 && distance3D(pParty->pos, goal) > tolerance; step++) {
        // Walking away (a ramp down while the goal is up, a slope the party slides off): stop, do not chase it.
        best3d = std::min(best3d, distance3D(pParty->pos, goal));
        if (distance3D(pParty->pos, goal) > best3d + 150.0f)
            return;
        float dist = planarDistance(pParty->pos, goal);
        if (dist < 8.0f)
            return;
        float len = std::min(dist, kOffMeshApproachMaxStep);
        bool last = len >= dist;
        Vec3f next{pParty->pos.x + (goal.x - pParty->pos.x) / dist * len,
                   pParty->pos.y + (goal.y - pParty->pos.y) / dist * len, pParty->pos.z};
        // The step's own floor height, not the party's: `walkForward` trims a burst where it passes within tolerance of
        // its goal in 3D, so a step on a slope aimed at the party's current z is never "reached" and runs a full burst.
        next.z = last ? goal.z : floorUnderPoint(next);
        EngineMoveProbe probe = engineProbeMove(pParty->pos, next, len);
        bool ok = probe.passable() || (last && !probe.noFloor && !probe.blocked && !probe.airborne);
        // A step that does not end on the floor it aims at (a goal on a ledge above a wall the party only slides along)
        // is not a step toward the goal.
        if (ok && last && std::abs(probe.position.z - next.z) > 128.0f)
            ok = false;
        // ...and one the engine would not carry toward the goal (a slide along a wall, off a ledge the goal is above) is
        // a step away from it, not a step the engine "allows".
        float progress = (probe.position.x - pParty->pos.x) * (goal.x - pParty->pos.x) / dist +
                         (probe.position.y - pParty->pos.y) * (goal.y - pParty->pos.y) / dist;
        if (ok && (progress < len * 0.5f || (goal.z > pParty->pos.z + 64.0f && probe.position.z < pParty->pos.z - 8.0f)))
            ok = false;
        MM_INFO("[ScenarioReplay] off-mesh approach step {}: ({:.0f},{:.0f},{:.0f}) -> ({:.0f},{:.0f}) {:.0f}u goal ({:.0f},{:.0f},{:.0f}): "
                     "{} (traveled {:.0f}, blocked {}, airborne {}, fall {}, noFloor {})", step, pParty->pos.x, pParty->pos.y,
                     pParty->pos.z, next.x, next.y, len, goal.x, goal.y, goal.z, ok ? "taken" : "refused by the engine probe",
                     probe.traveled, probe.blocked, probe.airborne, probe.fallDamage, probe.noFloor);
        if (!ok) {
            if (probe.fallDamage > 0)
                g_fallRefusedForGoal = true;  // this call's fallback legs keep off the rim (see safeWalkTicksAhead)
            return;
        }
        Vec3f before = pParty->pos;
        bool stalledUnused = false;
        walkTowards(game, next, 20.0f, 2, &stalledUnused, /*allowSurvivableDrop=*/last);
        if (planarDistance(before, pParty->pos) < 5.0f || walkDeadlinePassed())
            return;
    }
}

// The navmesh planner's own `Path` (`NavMeshPlanner.h`), translated into the planner-agnostic
// `EngineRoute` shape every walk-verb caller and `writeSituationJson`'s own `route` field read.
EngineRoute navEngineRoute(const Vec3f &from, const Vec3f &goal, const std::vector<navmesh::HazardDisc> &hazards) {
    EngineRoute r;
    navmesh::Path np = navmesh::findPath(from, goal, hazards);
    // no dry route but a bounded wet one - take the wet one, committed (see `kMaxWadeUnits`). Never on the dry
    // mesh (it has no water polygons, so refusals are untouched) and never when the dry query found one.
    if (!np.found && uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && !navmesh::isDry()) {
        navmesh::Path wet = navmesh::findPathSwimming(from, goal, hazards);
        if (wet.found && !wet.points.empty()) {
            float wetUnits = wetUnitsAlong(from, wet.points);
            MM_INFO("[NavRes] WADE candidate: dry route absent, wet route found, wetUnits={:.0f} cap={:.0f}", wetUnits, wadeCapUnits());
            if (wetUnits > 0.0f && wetUnits <= wadeCapUnits()) {
                np = std::move(wet);
                r.wade = true;
            }
        }
    }
    r.planMs = np.queryMs;
    if (!np.points.empty()) {
        r.found = true;
        r.waypoints = np.points;
        r.waypointIsRouteDrop = np.legIsDrop;
        r.waypointNeedsJump = np.legIsJump;
        r.navFirstIsApproach = np.firstIsApproach;
        r.lengthUnits = np.length;
        r.truncated = !np.found;
        // an off-mesh goal is only honestly reached when the engine lets the party walk the last stretch
        // from the path's end - `found` alone means "reaches the snapped ground near it".
        r.goalOffMesh = !np.goalOnMesh;
        if (r.goalOffMesh && !r.truncated && !offMeshApproachFeasible(r.waypoints.back(), goal))
            r.truncated = true;
    }
    int drops = 0;
    for (bool d : np.legIsDrop) drops += d ? 1 : 0;
    r.closedDoorIdsAlongRoute = np.doorsOnPath;
    r.closedDoorCrossings = np.doorCrossings;
    r.closedDoorFaceOnly = np.doorFaceOnly;
    // (N5): re-wires `plannedAround` to its own doc comment - deleted the old
    // planner's per-sector-leg population of this field and left it permanently empty (the
    // navmesh planner never filled it either), so `route.planned_around`/the corridor-changed
    // preseed silently went dead. `computeCorridor` itself never depended on the deleted
    // machinery - a straight line over the WHOLE route (start to final goal, not per-leg) is the
    // same "at plan time" scope the field's own comment promises.
    for (const CorridorActor &c : computeCorridor(from, goal))
        if (!c.hostile)
            r.plannedAround.push_back(c.index);
    MM_INFO("[NavRes] PATH from=({:.0f},{:.0f},{:.0f}) goal=({:.0f},{:.0f},{:.0f}) startOnMesh={} goalOnMesh={} "
                 "reachesGoal={} points={} length={:.0f} drops={} steep={} ms={:.1f}", from.x, from.y, from.z, goal.x, goal.y,
                 goal.z, np.startOnMesh, np.goalOnMesh, np.found, np.points.size(), np.length, drops, np.steepClimbs, np.queryMs);
    return r;
}

// `walk-route` (epic C12): resolves a target exactly like `walk-toward`
// (`resolveWalkTowardTarget`, C3/C8 - a name from reachable/nearby or an x/y pair), computes the
// route itself (the model never supplies waypoints, unlike `walk-via`), then executes it leg by leg
// reusing `runWalkViaLeg` verbatim - same bounded per-leg sidestep (C10) and `corridor-changed`
// interrupt (C11) `walk-via` already has. On `corridor-changed`, replans from wherever the party
// actually is (bounded - `kMaxReplans`) instead of failing the call outright, and reports
// `replanned`/`replans` so the card's next round shows what changed (the ticket's own AC-c).
/**
 * deep water takes a tenth of every member's full hit points at the first step into it and once a second after
 * that, the same clock as lava. Water Walk is the game's answer to it.
 *
 * @param route                         The way the walk would take from where the party stands.
 * @param goal                          Where the walk is going when the party stands there at its end, null for a map's
 *                                      edge. A way that ends short of it is walked on straight.
 * @param name                          The goal's name, for the answer.
 * @return                              Why the player's party should not walk it as it is, empty when the way is dry or
 *                                      the party does not drown.
 */
static std::string swimOnTheWayRefusal(const EngineRoute &route, const Vec3f *goal, const std::string &name) {
    constexpr float kSwimUnitsPerDrowning = 550.0f;  // the walk covers as much between two drownings as between two burns
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR || partyCanSurviveWater() || partyIsDrowning())
        return {};
    // A way found on dry ground holds no water whatever the tiles under its straight lines say: a bridge is one.
    float wet = route.wade ? wetUnitsAlong(pParty->pos, route.waypoints) : 0.0f;
    if (goal && route.goalOffMesh && !route.waypoints.empty())
        wet += wetUnitsAlong(route.waypoints.back(), {*goal});
    if (wet <= 0)
        return {};
    return fmt::format("the way to {} swims about {:.0f} units of deep water, about {} drownings of a tenth of each member's full hit "
                       "points, so the party stopped before it. Cast Water Walk and go-to again, fly over it with fly-toward, or go-to "
                       "again with swim: 1 to swim it as it is",
                       name, wet, 1 + static_cast<int>(wet / kSwimUnitsPerDrowning));
}

/**
 * a landing takes the fall's height in 2560ths of each member's full hit points (`Party::giveFallDamage`), and
 * nothing under Feather Fall.
 *
 * @param route                         The way the walk would take from where the party stands.
 * @param name                          The goal's name, for the answer.
 * @return                              Why the player's party should not walk it as it is, empty when no drop of the
 *                                      way hurts.
 */
static std::string dropOnTheWayRefusal(const EngineRoute &route, const std::string &name) {
    int drops = 0, worst = 0;
    Vec3f worstEdge, at = pParty->pos;
    for (size_t i = 0; i < route.waypoints.size(); at = route.waypoints[i++]) {
        if (i >= route.waypointIsRouteDrop.size() || !route.waypointIsRouteDrop[i])
            continue;
        const bool jump = i < route.waypointNeedsJump.size() && route.waypointNeedsJump[i];
        EngineMoveProbe fall = engineProbeMove(at, route.waypoints[i], std::max(planarDistance(at, route.waypoints[i]), 1.0f), jump, true);
        int distance = fall.fallDamage;
        for (int settle = 0; fall.airborne && settle < 8 && !fall.noFloor; settle++) {
            fall = engineProbeMove(fall.position, fall.position, 0.0f, false, true);
            distance = std::max(distance, fall.fallDamage);
        }
        if (distance <= 0)
            continue;
        drops++;
        if (distance > worst) {
            worst = distance;
            worstEdge = at;
        }
    }
    if (drops == 0)
        return {};
    std::string dies;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &member = pParty->pCharacters[i];
        if (member.CanAct() && member.GetHealth() <= worst * (member.GetMaxHealth() / 10) / 256)
            dies += fmt::format("{}{}", dies.empty() ? "" : ", ", member.name);
    }
    return fmt::format("the way to {} takes {} at ({:.0f},{:.0f},{:.0f}): a landing that takes about {}% of each member's full hit "
                       "points{}, so the party stopped before it. Feather Fall lands the party unhurt: cast it and go-to again, or go-to "
                       "again with take_drop: 1 to fall as it is",
                       name, drops == 1 ? fmt::format("a drop of {} units", worst) : fmt::format("{} drops, the deepest {} units", drops, worst),
                       worstEdge.x, worstEdge.y, worstEdge.z, worst * 100 / 2560,
                       dies.empty() ? "" : fmt::format(" and would leave {} down", dies));
}

// set for the player's go-to. Which tolls of a planned way stop the walk before its first step, and the refusal of the
// last plan.
static bool g_asksBeforeASwim = false, g_asksBeforeADrop = false;
static std::string g_tollOfTheWay, g_tollKind;

// A field that says yes: present, and not "0" or "false".
static bool fieldIsOn(const ScenarioStep &step, const char *key) {
    auto it = step.fields.find(key);
    return it != step.fields.end() && it->second != "0" && it->second != "false";
}

bool execWalkRouteOnce(EngineController &game, const ScenarioStep &step, std::string *gapReason,
                       ReplayContext *ctx) {
    int fightsFought = 0;  // idol-run 2026-09-08: bounded per call by `kMaxFightsPerWalk`, see runWalkViaLeg
    leaveTurnBasedIfNeeded(game);
    g_localFieldRoutesBuilt = 0;  // run 3: one counter per verb call, not cumulative across calls
    Vec3f goal;
    std::string resolved;

    // (C13): a RAW `target` field naming a house with a known entrance (
    // per-map table) plans to that entrance's own GROUND-level foot point, not the building's
    // `boundingCenter` `resolveHouseCenterByName` hands back (a `reachable[]`-proximity point
    // tuned for walk-toward/walk-via, C8/C10 - untouched here). Checked against `target` BEFORE
    // falling into the generic `resolveWalkTowardTarget` (whose x/y branch takes priority over any
    // name lookup, by design, for walk-toward/walk-via's own explicit-waypoint use) - measured
    // live in this ticket's own closing measurement: the state card's `houses[]` listing hands the
    // model a named target's x/y ALONGSIDE its name, and the model echoes both every time, so an
    // "x/y first" order never once reaches the entrance table in real play, only in a headless
    // test that omits x/y. Same nearest-match convention `resolveHouseCenterByName` already uses
    // for "which of several same-named buildings" - here doubling as "which door of one building"
    // when a house has more than one entrance face. Scope guard: no substring-matching entrance-
    // table row (an actor, a bare x/y waypoint, or a house the table doesn't cover) falls straight
    // through to today's `resolveWalkTowardTarget` behaviour, unchanged.
    // the "xy" sentinel (a bare coordinate waypoint, never a real house name) can never
    // usefully match an entrance row - skip the lookup entirely rather than pay for building the
    // table (measured on Alvar's 111 candidate faces: 60+ real seconds per rebuild, `go-to`'s own
    // per-round wall-clock budget) only to fall through unchanged, exactly as this function's own
    // "scope guard" comment above already says a bare x/y waypoint does.
    if (auto targetIt = step.fields.find("target");
        targetIt != step.fields.end() && !ascii::noCaseEquals(targetIt->second, "xy")) {
        const std::vector<EntranceInfo> &entranceTable = entranceTableForCurrentMap(nullptr);
        float best = 1e30f;
        // prefer exact case-insensitive match over substring match. First pass: look for
        // exact matches. Second pass (if no exact match found): fall back to substring matching.
        for (const EntranceInfo &e : entranceTable) {
            // Debug: check exact match
            bool isExactMatch = ascii::noCaseEquals(targetIt->second, e.houseName);
            if (targetIt->second == "Passage Under Regna" || e.houseName == "Passage Under Regna") {
                MM_INFO("[exactpass] target='{}' vs door='{}' match={}", targetIt->second, e.houseName, isExactMatch);
            }
            if (!isExactMatch)
                continue;
            float dist = planarDistance(e.footPoint, pParty->pos) + ((e.reachabilityComputed && !e.reachableOnFoot) ? 1e6f : 0.0f);
            if (dist < best) {
                best = dist;
                goal = e.footPoint;
                resolved = e.houseName;
            }
        }
        // Substring fallback: only used if no exact match was found.
        if (resolved.empty()) {
            for (const EntranceInfo &e : entranceTable) {
                if (targetIt->second.find(e.houseName) == std::string::npos)
                    continue;
                float dist = planarDistance(e.footPoint, pParty->pos) + ((e.reachabilityComputed && !e.reachableOnFoot) ? 1e6f : 0.0f);
                if (dist < best) {
                    best = dist;
                    goal = e.footPoint;
                    resolved = e.houseName;
                }
            }
        }
    }

    if (resolved.empty() && !resolveWalkTowardTarget(step, &goal, &resolved, gapReason))
        return false;

    float tolerance = targetIsTeleporterPad(resolved) ? kPadArriveTolerance : 150.0f;
    if (auto it = step.fields.find("reach"); it != step.fields.end())
        tolerance = static_cast<float>(parseDouble(it->second.c_str()));

    // First things first: a party standing IN water plans nothing useful - every flood from a water
    // seed is empty, so the pad graph and the router both answer "no route" and the party bobs
    // there forever (measured: a pad landing on a shoreline left the party at z=1, and the plan
    // then oscillated between two pads for the rest of the run). Get out first, toward the nearest
    // dry ground the water-allowing flood can see, and accept the few ticks of drowning that
    // costs - which is what a player would do (idol-run 2026-09-08).
    if (partyIsDrowning()) {
        ReachabilityGrid wet = computeReachabilityGrid(pParty->pos, nullptr, false, /*blockWater=*/false);
        int n = 2 * wet.span + 1;
        float best = 1e30f;
        Vec3f dry{};
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                int idx = i * n + j;
                if (!wet.seen[idx] || wet.onWater[idx])
                    continue;
                Vec3f p{wet.mid.x + (i - wet.span) * wet.cell, wet.mid.y + (j - wet.span) * wet.cell,
                        wet.height[idx]};
                float d = planarDistance(p, pParty->pos);
                if (d < best) {
                    best = d;
                    dry = p;
                }
            }
        }
        if (best < 1e29f) {
            MM_INFO("[ScenarioReplay] in water - wading out to dry ground {:.0f} units away at "
                         "({:.0f},{:.0f})", best, dry.x, dry.y);
            bool wadeStalled = false;
            walkTowards(game, dry, 100.0f, 6, &wadeStalled);
        }
    }

    // The pad graph (idol-run 2026-09-08): a goal on another dry component is not walked to, it is RIDDEN to.
    // This call then aims at the first pad of the chain instead of the goal; the ride re-plans
    // from wherever it lands, so a caller with `attempts:` crosses the archipelago hop by hop, and
    // a caller without one gets an honest single hop plus a `stopped_because` that names the rest.
    // idol-run 2026-09-09: "walk-route <door>" while already within the door's own interaction range walked the
    // party AWAY to the entrance's foot point (measured 102 rounds in a row outside the temple door). At the
    // door means arrived.
    //
    // skip this for the "xy" sentinel (a bare coordinate waypoint) - `resolved` is then
    // a synthesized "(x, y)" string (`resolveWalkTowardTarget`) that can never match a real door
    // name, so `doorEntranceDistance` always returns false here anyway; paying for
    // `entranceTableForCurrentMap`'s real flood-fill rebuild (measured on Alvar's 111 candidate
    // faces: 60+ real seconds) on every single walk burst toward a bare waypoint, only to learn
    // nothing, was burning `go-to`'s own per-round wall-clock budget before any real walking
    // happened.
    bool targetIsBareXy = false;
    if (auto targetIt = step.fields.find("target"); targetIt != step.fields.end())
        targetIsBareXy = ascii::noCaseEquals(targetIt->second, "xy");
    if (!targetIsBareXy) {
        float doorDist = 0;
        if (doorEntranceDistance(resolved, &doorDist) &&
            doorDist <= static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value())) {
            g_lastWalkRoute = WalkRouteOutcome{};
            g_lastWalkRoute.ran = true;
            g_lastWalkRoute.stoppedBecause = "arrived";
            g_lastWalkRoute.distanceRemaining = doorDist;
            MM_INFO("[ScenarioReplay] walk-route '{}': already within the door's interaction range ({:.0f}) - arrived", resolved, doorDist);
            return true;
        }
    }
    std::vector<int> padChain;
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && !targetIsTeleporterPad(resolved)) {
        padChain = planPadRoute(pParty->pos, goal);
        if (!padChain.empty()) {
            std::string padName = fmt::format("teleporter pad {}", padChain.front());
            Vec3f padAim;
            if (resolveTeleporterPadByName(padName, &padAim)) {
                std::vector<std::string> chainNames;
                for (int id : padChain)
                    chainNames.push_back(std::to_string(id));
                MM_INFO("[ScenarioReplay] pad route to ({:.0f},{:.0f}): ride pads {} - this call walks onto "
                             "pad {}", goal.x, goal.y, join(chainNames, '>'), padChain.front());
                goal = padAim;
                resolved = padName;
                tolerance = kPadArriveTolerance;
            }
        }
    }
    constexpr int kBurstTicks = 8;
    constexpr int kDefaultMaxTicksPerLeg = 400;
    int maxTicksPerLeg = kDefaultMaxTicksPerLeg;
    if (auto it = step.fields.find("max_ticks"); it != step.fields.end())
        maxTicksPerLeg = parseInt(it->second.c_str());
    int maxBurstsPerLeg = std::max(1, (maxTicksPerLeg + kBurstTicks - 1) / kBurstTicks);
    // Bigger than `walk-via`'s own 3 (C10's original budget, tuned for a MODEL-picked waypoint) -
    // an engine-computed route can leave a real grid-quantized waypoint (50-unit cells) within one
    // sidestep's own margin of an actor's collision cylinder even though the PLAN already routes
    // around it (measured live, this ticket): a route execution leg is the primitive that most needs
    // its own budget's worth of slack, not a model's own retry.
    constexpr int kMaxDetoursPerLeg = 6;
    // own original budget (3) was tuned for a short outdoor route with at most one
    // blocker along the way. (indoors): a real multi-portal dungeon crossing has many more
    // legs and a real population of actors near the entrance hall/corridors, each of which can
    // legitimately trigger one `corridor-changed` replan - measured live, this ticket's own Temple
    // route needed several before actors cleared the corridor. Still bounded - "no persistent
    // world map beyond the current call" - just wide enough for a genuinely long indoor crossing,
    // not raised to "effectively unbounded".
    constexpr int kMaxReplans = 20;

    // the call's final goal is set from the plan on, not only for the legs - the door-opening walk inside
    // `navOpenDoorsAndReplan` (openIndoorDoorIfClosed) is a walk toward this goal too, and it steps onto the car face.
    struct RouteGoalScope {
        const Vec3f *prev = g_routeFinalGoal;
        const float prevTolerance = g_routeFinalTolerance;
        RouteGoalScope(const Vec3f *g, float tol) { g_routeFinalGoal = g; g_routeFinalTolerance = tol; }
        ~RouteGoalScope() { g_routeFinalGoal = prev; g_routeFinalTolerance = prevTolerance; }
    } routeGoalScope(&goal, tolerance);

    Vec3f overallStart = pParty->pos;
    double totalPlanMs = 0.0;
    int totalProbes = 0;
    int replans = 0;

    // The whole planning layer is ONE navmesh query from wherever the party stands; a partial
    // result walks to the closest reachable point.
    int navReplans = 0;
    auto navRoute = [&](const Vec3f &from) { return navEngineRoute(from, goal); };
    auto navOpenDoorsAndReplan = [&](EngineRoute r) -> EngineRoute {
        // a party riding a moving car presses nothing - re-firing the car's own plate (ev16, a toggle) here and ticking 128 frames
        // rode the car out from under the leg, which then walked on from the top toward a goal at the shaft bottom and re-fired the plate.
        if (partyRidesMovingCar())
            return r;
        constexpr float kAtDoorUnits = 250.0f;
        std::map<uint32_t, float> openerUnits;  // per door of the last attempt round: g_lastDoorOpenerUnits after it
        std::map<uint32_t, Vec3f> openerAt;
        for (int round = 0; round < 3 && !r.closedDoorIdsAlongRoute.empty(); round++) {
            bool openedAny = false;
            openerUnits.clear();
            for (size_t i = 0; i < r.closedDoorIdsAlongRoute.size(); i++) {
                const uint32_t doorId = r.closedDoorIdsAlongRoute[i];
                // a door the planner sees only through its slab faces is new to this check - leave it alone until the
                // party stands at it (what the in-leg branch did for it before), so far-off slabs do not send the plan-time walk
                // toward their openers (a 40-tick detour that re-rolled whole cards).
                if (i < r.closedDoorFaceOnly.size() && r.closedDoorFaceOnly[i] && i < r.closedDoorCrossings.size() &&
                    planarDistance(pParty->pos, r.closedDoorCrossings[i]) > kAtDoorUnits)
                    continue;
                // ...and only after a walk that ended blocked: a door met on a walk that arrives (Church of Eep's 53, pressed by its own
                // route a leg later) is no stall to answer, and a plan-time press there shifts the timing the pit-route test pins.
                if (i < r.closedDoorFaceOnly.size() && r.closedDoorFaceOnly[i] && !(g_lastWalkRoute.ran && g_lastWalkRoute.stoppedBecause == "blocked"))
                    continue;
                // ...and act on it only when the last contact is NOT a face of that very door: then the in-leg branch ("leg
                // blocked by closed door#N", which needs the blocker to be a door face) has nothing to go on - the m16 door 5 /
                // m19 door 50 shape, where the stall is blamed on the neighbouring wall. A contact with the door's own face is
                // that branch's case and stays its (hearts door 1 relies on its exact timing).
                if (i < r.closedDoorFaceOnly.size() && r.closedDoorFaceOnly[i] && g_lastNonEmptyCollision &&
                    g_lastNonEmptyCollision.type() == OBJECT_Face) {
                    auto door = std::ranges::find(pIndoor->doors, doorId, &BLVDoor::doorId);
                    bool ownFace = false;
                    if (door != pIndoor->doors.end()) {
                        for (uint16_t f = 0; f < door->numFaces; f++)
                            ownFace = ownFace || door->pFaceIDs[f] == static_cast<int16_t>(g_lastNonEmptyCollision.id());
                    }
                    if (ownFace) continue;
                }
                std::string doorGap;
                // ...and, for such a door, press only an opener already in reach: no plan-time walk toward one that is not (door 55
                // in the Church of Eep card: an opener 514 u away behind a wall pulled the party off its route on every replan).
                const bool faceOnlyDoor = i < r.closedDoorFaceOnly.size() && r.closedDoorFaceOnly[i];
                if (openIndoorDoorIfClosed(game, doorId, &doorGap, /*walkToOpener=*/!faceOnlyDoor)) openedAny = true;
                else MM_INFO("[NavRes] door {} on the path stays closed: {}", doorId, doorGap);
                openerUnits[doorId] = g_lastDoorOpenerUnits;
                openerAt[doorId] = g_lastDoorOpenerCenter;
            }
            if (!openedAny) break;
            r = navRoute(pParty->pos);
        }
        // a door the route still crosses after the press attempts is one the party cannot open honestly from here
        // (m19 door 50: opener 4912 u away; door 46: none). Walking into its slab only ends in the unwedge shuffle (81 % of the
        // residue, ) - so, in order: (b) refuse the slab's polys and take the mesh's other way if it has one, else (c) name
        // the stop. Only for a door the party stands at whose opener is out of reach (none, or farther than kOpenerUnreachableUnits
        // after the walk toward it): far from the slab the opener may simply not be reached yet, and the walk goes on as before (a
        // later iteration plans again from nearer). A deck car is not a wall - the ride-door verb boards it.
        constexpr float kOpenerUnreachableUnits = 1500.0f;
        std::vector<uint32_t> stuck;
        for (size_t i = 0; i < r.closedDoorIdsAlongRoute.size() && i < r.closedDoorCrossings.size(); i++) {
            const uint32_t doorId = r.closedDoorIdsAlongRoute[i];
            auto pos = std::ranges::find(pIndoor->doors, doorId, &BLVDoor::doorId);
            auto opener = openerUnits.find(doorId);
            bool unreachable = opener != openerUnits.end() && (opener->second < 0.0f || opener->second > kOpenerUnreachableUnits);
            if (unreachable && pos != pIndoor->doors.end() && !navmesh::isDeckCarDoor(*pos) &&
                planarDistance(pParty->pos, r.closedDoorCrossings[i]) <= kAtDoorUnits)
                stuck.push_back(doorId);
        }
        if (stuck.empty() || g_walkingToOpener)
            return r;
        // (a) A plain opener that is merely far: walk the route to it with the ordinary executor, then press it through its own event
        // (never from beyond KeyboardInteractionDepth). Once per door on a map twice at most; not while already on such a walk.
        {
            bool pressedAny = false;
            for (uint32_t doorId : stuck) {
                const float ou = openerUnits[doorId];
                int &tries = g_openerWalkTries[(static_cast<uint32_t>(engine->_currentLoadedMapId) << 16) | doorId];
                if (ou < 0.0f || tries >= 2) continue;
                tries++;
                MM_INFO("[DOOR-PLAN] door {}: walking to its opener ({:.0f} u away) to press it", doorId, ou);
                const MapId mapBefore = engine->_currentLoadedMapId;
                ScenarioStep openerStep{"walk-route", {{"do", "walk-route"}}};
                openerStep.fields["target"] = "xy";
                openerStep.fields["x"] = fmt::format("{:.0f}", openerAt[doorId].x);
                openerStep.fields["y"] = fmt::format("{:.0f}", openerAt[doorId].y);
                openerStep.fields["z"] = fmt::format("{:.0f}", openerAt[doorId].z);
                openerStep.fields["reach"] = "250";
                std::string openerGap;
                g_walkingToOpener = true;
                execWalkRouteOnce(game, openerStep, &openerGap, ctx);
                g_walkingToOpener = false;
                if (engine->_currentLoadedMapId != mapBefore) return navRoute(pParty->pos);
                std::string pressGap;
                if (openIndoorDoorIfClosed(game, doorId, &pressGap, /*walkToOpener=*/false)) pressedAny = true;
                else MM_INFO("[DOOR-PLAN] door {}: not opened after the walk to its opener: {}", doorId, openerGap.empty() ? pressGap : openerGap);
            }
            if (pressedAny) return navRoute(pParty->pos);
        }
        for (uint32_t doorId : stuck) {
            MM_INFO("[DOOR-PLAN] route crosses closed door {} inside a sector and it cannot be opened from here - refusing its slab, replanning", doorId);
            navmesh::markBlockedDoor(doorId);
        }
        const float lengthBefore = r.lengthUnits;
        EngineRoute around = navRoute(pParty->pos);
        MM_INFO("[DOOR-PLAN] replan after refusal: found={} length={:.0f} doors-on-route={}", around.found, around.lengthUnits, fmt::join(around.closedDoorIdsAlongRoute, ","));
        int stillBehind = -1;
        for (uint32_t doorId : stuck)
            if (std::ranges::find(around.closedDoorIdsAlongRoute, doorId) != around.closedDoorIdsAlongRoute.end()) {
                stillBehind = static_cast<int>(doorId);
                break;
            }
        if (around.found && stillBehind < 0) {
            MM_INFO("[DOOR-PLAN] door {}: routing around it (length {:.0f} -> {:.0f})", stuck.front(), lengthBefore, around.lengthUnits);
            return around;
        }
        // The named stop is only for an opener truly out of the way (m19 doors 50/30: 4900-8700 u). A nearer one (m18 door 79: 1861 u)
        // may be reached by the walk itself, which the corpus cards rely on - that case keeps the old walk, with only the refusal noted.
        constexpr float kStopOpenerUnits = 4000.0f;
        float farthest = 0.0f;
        for (uint32_t doorId : stuck) farthest = std::max(farthest, openerUnits[doorId] < 0.0f ? 1e9f : openerUnits[doorId]);
        if (farthest <= kStopOpenerUnits) {
            MM_INFO("[DOOR-PLAN] door {}: no other way, opener {:.0f} u away is not out of the question - walking on", stuck.front(), farthest);
            return r;
        }
        MM_INFO("[DOOR-PLAN] target behind closed door {}: the mesh has no other way and its opener cannot be reached", stuck.front());
        r.behindClosedDoor = stillBehind >= 0 ? stillBehind : static_cast<int>(stuck.front());
        return r;
    };
    const int64_t gtPhase0 = pParty->GetPlayingTime().toMinutes();
    EngineRoute route = navOpenDoorsAndReplan(navRoute(pParty->pos));
    const int64_t gtPhase1 = pParty->GetPlayingTime().toMinutes();
    totalPlanMs += route.planMs;
    totalProbes += route.probes;
    MM_DEBUG("[ScenarioReplay] GAMETIME walk-route plan+doors={}min", gtPhase1 - gtPhase0);

    if (!route.found) {
        *gapReason = fmt::format(
            "walk-route: no route found from the party's current position toward '{}'.", resolved);
        return false;
    }
    if (route.behindClosedDoor >= 0) {
        *gapReason = fmt::format("target behind closed door {}: '{}' is only reachable through it and its opener cannot be reached "
                                 "(find its lever/puzzle and press it, then walk on).", route.behindClosedDoor, resolved);
        return false;
    }
    g_tollOfTheWay.clear();
    if (g_asksBeforeASwim) {
        g_tollOfTheWay = swimOnTheWayRefusal(route, step.fields.contains("map_edge") ? nullptr : &goal, resolved);
        g_tollKind = "deep-water";
    }
    if (g_tollOfTheWay.empty() && g_asksBeforeADrop) {
        g_tollOfTheWay = dropOnTheWayRefusal(route, resolved);
        g_tollKind = "drop";
    }
    if (!g_tollOfTheWay.empty()) {
        *gapReason = g_tollOfTheWay;
        return false;
    }

    std::vector<Vec3f> waypoints = route.waypoints;
    std::vector<bool> waypointIsRouteDrop = route.waypointIsRouteDrop;
    std::vector<bool> waypointNeedsJump = route.waypointNeedsJump;  // navmesh
    bool navFirstIsApproach = route.navFirstIsApproach;
    // (PM tick 5): the LAST plan's own verdict - false when the navmesh planner could not
    // find a path all the way to the true goal and `waypoints` is its best-effort partial result
    // (`route.truncated`, `!np.found` in `navEngineRoute`). Exposed on `g_lastWalkRoute` so a caller
    // can tell "arrived at the end of a real route" from "arrived at the end of a route that never
    // reached the requested goal" - the same distinction `execWalkRouteOnce`'s own final-approach
    // leniency below silently erases into a bare `arrived`.
    bool routeReachesGoal = !route.truncated;
    bool routeWade = route.wade;
    const bool goalOffMesh = route.goalOffMesh;
    // Actors the CURRENT plan already routed around - preseeded into every leg's own corridor
    // baseline (see `runWalkViaLeg`'s own comment) so the straight-line-per-leg corridor check never
    // reads one of them as "new" just because an individual leg's own line happens to run near it.
    std::set<int> plannedAroundIds(route.plannedAround.begin(), route.plannedAround.end());
    std::string stoppedBecause = "arrived", eventType, blockedBy;
    std::vector<WalkTowardDetour> allDetours;
    int legsDone = 0;
    size_t legIdx = 0;
    bool replanned = false;
    bool lastLegAllowedDrop = false;  // see its use at the "unwedge" shuffle below

    // idol-run 2026-09-09: one call spends at most a quarter of a game hour. Measured: walk-route averaged 2.7
    // game HOURS per call (max 10) - a stuck walk kept sliding along walls through its whole tick budget, 68
    // calls aged the party 7 days and the exhaustion rule killed it. A player's walk costs the distance walked,
    // not a budget; a long route is several calls.
    const Time walkStartTime = pParty->GetPlayingTime();
    MM_DEBUG("[ScenarioReplay] GAMETIME walk-route pre-legs total={}min", walkStartTime.toMinutes() - gtPhase0);
    constexpr int64_t kWalkRouteGameMinutesPerCall = 15;
    auto timeBudgetSpent = [&]() { return g_walkDeadlineHit || walkDeadlinePassed(); };

    while (legIdx < waypoints.size()) {
        if (partyRidesMovingCar() && planarDistance(pParty->pos, goal) <= 2.0f * tolerance) {
            stoppedBecause = "arrived";  // boarded the car - the ride, not the walk, goes on
            break;
        }
        if (timeBudgetSpent()) {
            stoppedBecause = "time_budget";
            blockedBy = fmt::format("this call has spent its {} game minutes - re-issue the walk to keep going", kWalkRouteGameMinutesPerCall);
            break;
        }
        // (N6): pure-pursuit lookahead - aim at the FARTHEST upcoming waypoint that is in
        // straight, walkable sight from wherever the party actually stands right now (a Detour
        // raycast on the navmesh, so a wall the plan routes around still blocks it and the lookahead
        // stops there), instead of always the very next array entry. A drop/jump leg (or the initial
        // off-mesh approach point) is never looked past - the party has to reach that exact spot
        // before taking the link, so lookahead only ever runs for an ordinary leg.
        bool legIsDropOrJump = (legIdx < waypointIsRouteDrop.size() && waypointIsRouteDrop[legIdx]) ||
                               (legIdx < waypointNeedsJump.size() && waypointNeedsJump[legIdx]);
        size_t aimIdx = legIdx;
        if (!legIsDropOrJump && !(legIdx == 0 && navFirstIsApproach)) {
            constexpr size_t kLookaheadCap = 8;
            for (size_t j = legIdx; j + 1 < waypoints.size() && j < legIdx + kLookaheadCap; j++) {
                size_t next = j + 1;
                bool nextIsDropOrJump = (next < waypointIsRouteDrop.size() && waypointIsRouteDrop[next]) ||
                                       (next < waypointNeedsJump.size() && waypointNeedsJump[next]);
                if (!navmesh::sightClear(pParty->pos, waypoints[next]))
                    break;
                // (PM tick 8): the mesh alone is not enough on FLAT ground - the epic's own
                // research measured <=3.7% false-walkable straight segments (a mesh-only
                // `sightClear` that reports clear where the ENGINE would not actually walk that
                // line - the exact shape that stranded the party on a disconnected mesh island in
                // the puzzle-box/idol-of-the-snake corpus regression, and separately let
                // `GoToOutdoorMadNecromancersLabWedgeIsNotReachableOnFoot`'s own wall-corner
                // through). But a leg that already climbs real elevation (a stair, this ticket's
                // own motivating d19 case) is exactly where a raw straight-line probe stops being a
                // meaningful check at all: measured live, the SAME stairwell's probe can walk its
                // FULL requested distance (not blocked) but along a DIFFERENT navmesh polygon on a
                // LOWER floor, landing over 1000 units from the target's own XY despite covering
                // real ground - a coordinate-system artifact of a multi-story area, not a bad line.
                // Gate the probe on the LEVEL TYPE, not the probe's own outcome or a per-leg Z
                // delta (both measured live, this ticket, to be unreliable: a single stair STEP's
                // own Z delta is small enough to look "flat" leg to leg, yet the overall stairwell
                // is still the multi-story area a straight probe cannot judge). Indoor maps are
                // where MM8's own multi-story overlap actually happens (a dungeon stacked several
                // floors near the same XY, this ticket's own d19 case); outdoor terrain is single-
                // story by construction, exactly where the corpus regression's mesh island and
                // `GoToOutdoorMadNecromancersLabWedgeIsNotReachableOnFoot`'s own wall both live.
                bool engineShouldJudge = uCurrentlyLoadedLevelType != LEVEL_INDOOR;
                if (engineShouldJudge) {
                    float probeDist = std::max(planarDistance(pParty->pos, waypoints[next]), 1.0f);
                    EngineMoveProbe probe = engineProbeMove(pParty->pos, waypoints[next], probeDist, false, true);
                    float probeShort = planarDistance(probe.position, waypoints[next]);
                    if (probeShort > 40.0f)
                        break;
                }
                aimIdx = next;
                if (nextIsDropOrJump)
                    break;  // stop AT the drop/jump's own takeoff point - it still needs exact arrival
            }
        }
        Vec3f legGoal = waypoints[aimIdx];
        g_corridorGoal = goal;  // `route`/`corridor` on the next dump still project onto the REAL
        g_corridorGoalValid = true;  // destination, not this leg's own intermediate waypoint
        g_corridorFromValid = false;

        Vec3f legStart = pParty->pos;
        // the STATIC flag (`waypointIsRouteDrop`, from the sector graph's own cached
        // per-sector representative points at PLAN time) can miss a real drop - measured live in
        // the Mad Necromancer's Lab: the party's entry hall and the sector graph's own point for
        // that same start sector can be the SAME sector but different local floors (the hall sits
        // on an upper ledge at z=0; the graph's cached point for sector 1 is its lower floor at
        // z=-1024, so the chain-to-chain delta the planner compares never sees a start-sector drop
        // at all - the very first leg's `waypointIsRouteDrop` came back `false` even though the
        // party genuinely has to fall 1024 units to reach it). tried recomputing this live
        // from a plain `legStart`/`legGoal` Z delta and reverted it - that also flagged the
        // Abandoned Temple's own walkable spiral staircase (same kind of Z span) as a "drop",
        // regressing `WalkRouteIndoorCrossesFirstPortalTowardChestSector`. pass the
        // planner's own (possibly wrong) static flag in as a STARTING point; `runWalkViaLeg` itself
        // reclassifies it geometrically (does the fine field find any walkable path down at all?)
        // rather than by altitude, and reports back what it actually ran with via
        // `leg.allowedSurvivableDrop` - read THAT for `lastLegAllowedDrop`, not the static flag,
        // or a leg reclassified mid-call still gets shuffled away from the edge it just found.
        bool legAllowsSurvivableDrop = legIdx < waypointIsRouteDrop.size() && waypointIsRouteDrop[legIdx];
        MM_DEBUG("[ScenarioReplay] JAJ3032-DEBUG walk-route leg {}/{} (aim {}) from ({:.0f},{:.0f},{:.0f}) to ({:.0f},{:.0f},{:.0f}) allowSurvivableDrop={}",
                     legIdx, waypoints.size(), aimIdx, legStart.x, legStart.y, legStart.z, legGoal.x, legGoal.y, legGoal.z, legAllowsSurvivableDrop);
        // the sector trace the recon's "loop point" AC asks for - only when a recon has
        // opted in (see the flag's own comment), so this stays silent for every other test.
        if (g_reconLogSectorRoute && uCurrentlyLoadedLevelType == LEVEL_INDOOR && pIndoor)
            MM_INFO("[SECTORTRACE] leg {}/{} startSector={} goalSector={}", legIdx, waypoints.size(),
                         pIndoor->GetSector(legStart), pIndoor->GetSector(legGoal));
        g_navForceJump = legIdx < waypointNeedsJump.size() && waypointNeedsJump[legIdx];
        // A navmesh corner is where the path turns around something - it has to be reached, not merely
        // approached within the whole route's tolerance (else the next straight line cuts the corner into a wall).
        // the route's own looser corner tolerance is safe ONLY where the lookahead actually
        // EXTENDED past at least one waypoint (`aimIdx > legIdx`) - real evidence the party is walking a
        // long, sight-confirmed straight stretch, the exact case a burst can legitimately overshoot near
        // the end of (measured: d19's sector-15 stair top, tolerance 40 walked the party back down the
        // stairwell before "arrived" ever fired; 150 arrives). A leg the lookahead could NOT extend past
        // (aimIdx==legIdx: the very next waypoint isn't in sight yet) is exactly the kind of tight turn
        // the old flat-40 rule protected - two nearby waypoints around a switchback stair can sit well
        // within a loose tolerance of each other despite a real wall between them, so relaxing this case
        // too would "arrive" without ever having walked the turn at all (measured live, this ticket: a
        // 128-unit-apart waypoint pair inside the same stairwell falsely arrived instantly, no burst
        // walked, when this case used the loose tolerance - the real regression own flat-150
        // experiment hit under "other corpus cases cut wall corners"). Also, this leg's aim point may
        // itself be a drop/jump's own takeoff (the next leg needs it precise) or landing
        // (`legIsDropOrJump`, aimIdx==legIdx) - always exact 40 regardless of extension.
        bool navCorner = aimIdx + 1 < waypoints.size() && !(legIdx == 0 && navFirstIsApproach);
        bool hardCorner = legIsDropOrJump ||
                          (aimIdx + 1 < waypoints.size() &&
                           ((aimIdx + 1 < waypointIsRouteDrop.size() && waypointIsRouteDrop[aimIdx + 1]) ||
                            (aimIdx + 1 < waypointNeedsJump.size() && waypointNeedsJump[aimIdx + 1])));
        bool lookaheadExtended = aimIdx > legIdx;
        constexpr float kNavCornerTol = 40.0f;
        constexpr float kSoftCornerTol = 150.0f;
        float legTolerance = !navCorner ? tolerance
                            : (hardCorner || !lookaheadExtended) ? kNavCornerTol : kSoftCornerTol;
        // (NAV-M): the mesh confirms a drop link only by walking the engine probe from its EXACT takeoff point,
        // so the takeoff must be reached as exactly - arriving 30u off (inside the 40u corner tolerance) put the party
        // against the roof parapet (out01 Abandoned Temple, face#24 of model#21) where the same walk is refused.
        constexpr float kTakeoffTol = 12.0f;
        if (navCorner && !legIsDropOrJump && aimIdx + 1 < waypoints.size() &&
            ((aimIdx + 1 < waypointIsRouteDrop.size() && waypointIsRouteDrop[aimIdx + 1]) ||
             (aimIdx + 1 < waypointNeedsJump.size() && waypointNeedsJump[aimIdx + 1])))
            legTolerance = kTakeoffTol;
        // the original waypoints a lookahead-merged leg skips past - `runWalkViaLeg` uses
        // these to re-snapshot its corridor baseline at each one, the same cadence a real leg
        // boundary would give (see its own comment).
        std::vector<Vec3f> corridorCheckpoints;
        for (size_t k = legIdx; k < aimIdx; k++)
            corridorCheckpoints.push_back(waypoints[k]);
        g_wadeLegCommitted = commitsWade(routeWade, wetUnitsAlong(legStart, {legGoal}));
        WalkViaLegResult leg = runWalkViaLeg(game, legGoal, legTolerance, maxBurstsPerLeg, kMaxDetoursPerLeg,
                                             plannedAroundIds, ctx, &fightsFought, legAllowsSurvivableDrop,
                                             corridorCheckpoints);
        g_wadeLegCommitted = false;
        if (g_drownWadeNext && leg.stoppedBecause == "arrived")
            g_drownStallRun = 0;
        g_drownWadeNext = false;
        g_navForceJump = false;
        lastLegAllowedDrop = leg.allowedSurvivableDrop;
        allDetours.insert(allDetours.end(), leg.detours.begin(), leg.detours.end());

        // safety net: a pursuit-extended aim that gets physically blocked or stalls
        // before arriving falls back ONCE to master's own per-waypoint cadence - aim at the very
        // next waypoint, exact tolerance - instead of falling straight into the full-replan
        // recovery below. A long aim through a doorway/corner can flicker call to call (measured
        // live, this ticket: `GoToIndoorRoutesAroundAPortalItCannotCross...` oscillated aim 0/1/2
        // tick to tick right at a sector#2 doorway, each replan re-picking a different
        // farthest-in-sight waypoint and never settling into forward progress) where the
        // single-waypoint walk the corpus was already proven against does not. Bounded to one
        // retry per leg-call, so the worst case matches master exactly. Excludes
        // `event`/`teleported`/`corridor-changed` - each already handled on its own terms below.
        if (lookaheadExtended && (leg.stoppedBecause == "blocked" || leg.stoppedBecause == "tick_limit")) {
            aimIdx = legIdx;
            legGoal = waypoints[aimIdx];
            navCorner = aimIdx + 1 < waypoints.size() && !(legIdx == 0 && navFirstIsApproach);
            legTolerance = navCorner ? kNavCornerTol : tolerance;
            g_navForceJump = legIdx < waypointNeedsJump.size() && waypointNeedsJump[legIdx];
            g_wadeLegCommitted = commitsWade(routeWade, wetUnitsAlong(legStart, {legGoal}));
            WalkViaLegResult retryLeg = runWalkViaLeg(game, legGoal, legTolerance, maxBurstsPerLeg, kMaxDetoursPerLeg,
                                                      plannedAroundIds, ctx, &fightsFought, legAllowsSurvivableDrop);
            g_wadeLegCommitted = false;
            g_navForceJump = false;
            allDetours.insert(allDetours.end(), retryLeg.detours.begin(), retryLeg.detours.end());
            lastLegAllowedDrop = retryLeg.allowedSurvivableDrop;
            leg = retryLeg;
        }

        if (leg.stoppedBecause == "corridor-changed" && replans < kMaxReplans) {
            replans++;
            replanned = true;
            EngineRoute fresh = navOpenDoorsAndReplan(navRoute(pParty->pos));
            totalPlanMs += fresh.planMs;
            totalProbes += fresh.probes;
            if (!fresh.found) {
                stoppedBecause = "replan_failed";
                blockedBy = "no route found after corridor-changed replan";
                break;
            }
            waypoints = fresh.waypoints;
            waypointIsRouteDrop = fresh.waypointIsRouteDrop;
            waypointNeedsJump = fresh.waypointNeedsJump;
            navFirstIsApproach = fresh.navFirstIsApproach;
            plannedAroundIds = std::set<int>(fresh.plannedAround.begin(), fresh.plannedAround.end());
            routeReachesGoal = !fresh.truncated;
            routeWade = fresh.wade;
            legIdx = 0;
            legsDone = 0;  // legsDone counts progress on the CURRENT plan only, same as `walk-via`
            continue;
        }

        if (leg.stoppedBecause != "arrived" && leg.stoppedBecause != "event" &&
            leg.stoppedBecause != "teleported" && navReplans < 3) {
            // The one generic recovery (ROS-style) - replan from where the party now stands. A door
            // opened on the bump or an actor that moved changes the answer; the same answer twice means the
            // mesh and the engine disagree here, and the outer go-to loop decides what to do next.
            navReplans++;
            if (leg.blockedBy.find("is drowning") != std::string::npos) {
                g_drowningLegStalls++;
                g_drownStallRun = g_drownStallRun > 0 && planarDistance(legStart, g_drownStallStart) < kDrownStepBackReach ? g_drownStallRun + 1 : 1;
                g_drownStallStart = legStart;
                if (g_drownStallRun >= 3) {
                    // Nothing dry avoids this leg. A wade within the bound is what a player does from here (the mesh calls
                    // the stretch dry where the engine says water - measured Alvar (-17408,-6104): 489 u); a wetter one is refused.
                    if (wetUnitsAlong(legStart, {legGoal}) <= kMaxWadeUnits) {
                        g_drownWadeNext = true;
                        continue;
                    }
                    leg.blockedBy = kNoDryRouteReason;
                    stoppedBecause = leg.stoppedBecause;
                    blockedBy = leg.blockedBy;
                    break;
                }
                if (g_drownStallRun == 2)
                    refuseWetStretch(legStart, legGoal);
            }
            if (planarDistance(pParty->pos, legStart) < 60.0f || leg.stoppedBecause == "blocked")
                navmesh::markBlockedAhead(pParty->pos, legGoal);
            EngineRoute fresh = navOpenDoorsAndReplan(navRoute(pParty->pos));
            bool same = fresh.found && !fresh.waypoints.empty() && planarDistance(fresh.waypoints.front(), legGoal) < 60.0f &&
                        planarDistance(pParty->pos, legStart) < 60.0f;
            MM_INFO("[NavRes] LEG-STALL stoppedBecause={} blockedBy='{}' at=({:.0f},{:.0f},{:.0f}) replan={} same={}",
                         leg.stoppedBecause, leg.blockedBy, pParty->pos.x, pParty->pos.y, pParty->pos.z, navReplans, same);
            if (fresh.found && !same) {
                waypoints = fresh.waypoints;
                waypointIsRouteDrop = fresh.waypointIsRouteDrop;
                waypointNeedsJump = fresh.waypointNeedsJump;
                navFirstIsApproach = fresh.navFirstIsApproach;
                routeReachesGoal = !fresh.truncated;
                routeWade = fresh.wade;
                legIdx = 0;
                legsDone = 0;
                continue;
            }
        }
        if (leg.stoppedBecause != "arrived") {
            stoppedBecause = leg.stoppedBecause;
            eventType = leg.eventType;
            blockedBy = leg.blockedBy;
            break;
        }
        // a pure-pursuit leg can clear several array waypoints in one arrival (whatever the
        // lookahead saw and walked straight to) - advance past all of them, not just one.
        legsDone += static_cast<int>(aimIdx + 1 - legIdx);
        legIdx = aimIdx + 1;
        stoppedBecause = "arrived";
    }

    // Final approach. Every leg above aims at a PLANNED waypoint, and the field planner's own
    // documented fallback is to return the best cell it could reach when the goal itself is not in
    // its sample - so "every leg arrived" routinely leaves the party a short walk from the actual
    // goal and still reports `arrived`. That is exactly how a player finishes: the route gets you
    // next to the thing, then you walk the last few steps onto it. Bounded to a short walk (this
    // is a finishing step, not a second router) and only when nothing else stopped the route, so a
    // blocked/interrupted walk still reports what stopped it.
    if (stoppedBecause == "arrived") {
        // Deliberately short: this is the last step or two ONTO something the route already
        // brought the party next to, never a second router. A generous version of this (6 bursts,
        // 400 units) measured worse than none at all - it walks a straight line, so with the goal
        // across a bay it marched the party into the water and wedged it there.
        constexpr float kFinalApproachMax = 250.0f;
        float gap = planarDistance(pParty->pos, goal);
        if (gap > tolerance && gap <= kFinalApproachMax) {
            bool stalledUnused = false;
            walkTowards(game, goal, tolerance, 2, &stalledUnused);
        }
    }

    // an off-mesh bare-xy goal (a point, not a named door - a door foot point is the corpus replays' own business) is finished by the engine-probed approach, whatever
    // the local rules of the legs above made of the path's end; reaching it turns the verdict into an arrival.
    if (goalOffMesh && targetIsBareXy && (stoppedBecause == "arrived" || stoppedBecause == "blocked" || stoppedBecause == "tick_limit") &&
        distance3D(pParty->pos, goal) > tolerance && !step.fields.count("map_edge")) {  // a go-to-map's far-edge point is
        // never stood on; nudging toward it shifted the pose the corpus cards (destroy-skeleton, nightshade) replay from
        approachOffMeshGoal(game, goal, tolerance);
        if (distance3D(pParty->pos, goal) <= tolerance) {
            stoppedBecause = "arrived";
            blockedBy.clear();
            eventType.clear();
            routeReachesGoal = true;
        }
    }

    // Unwedge. A party pressed against a shoreline or a rock can end a whole call having moved
    // nothing at all, with every planned leg reporting `tick_limit` - and then the same call next
    // round does the same nothing, forever (measured live: 58 identical rounds at one water's edge,
    // the run dead). A player in that spot shuffles sideways and tries again. This does exactly
    // that, once per call, using the ENGINE's own probe for which way is actually free
    // (`nearestFreeDirection`, the same one the card already shows the model) - never a
    // harness-invented direction, and never a substitute for the route itself.
    // 150, not 30 (idol-run 2026-09-08): a friendly NPC standing in the way lets the party shuffle a few
    // dozen units and no further, and a call that closed 43 units of a 3000-unit leg is wedged in
    // every practical sense - measured live, the whole run died against one wandering villager.
    // never for a call whose last leg was a flagged drop - measured live in the Mad
    // Necromancer's Lab, a leg that closes hundreds of units of REAL fine-field wandering right up
    // to the very edge of a drop can still have a small NET displacement from the call's own start
    // (the fine field's own search stays confined near that edge), and shuffling sideways here walks
    // the party AWAY from the edge it just found instead of unwedging it from anything - the
    // opposite of what this mechanism exists for. An ordinary leg is unaffected.
    // (E2-F): ...but not while the route's own end is open ahead - nothing is wedged then, the
    // legs just arrived within tolerance of it. Walk on to it instead of back down the stair.
    const bool routeEndOpen = !lastLegAllowedDrop && planarDistance(overallStart, pParty->pos) < 150.0f &&
                              !waypoints.empty() && routeEndIsOpenAhead(waypoints.back());
    if (routeEndOpen) {
        MM_INFO("[ScenarioReplay] route end ({:.0f},{:.0f},{:.0f}) is open ahead - walking it, not a free direction "
                "(contact {}, legs {}/{}, {:.0f} units away, party z {:.0f}, face {} normal.z {:.2f} extentZ {:.0f})",
                     waypoints.back().x, waypoints.back().y, waypoints.back().z, describeCollision(g_lastNonEmptyCollision),
                     legsDone, waypoints.size(), planarDistance(pParty->pos, waypoints.back()), pParty->pos.z,
                     buildContactGeometry(g_lastNonEmptyCollision).polygonType, buildContactGeometry(g_lastNonEmptyCollision).normal.z,
                     buildContactGeometry(g_lastNonEmptyCollision).extentZ);
        bool stalledUnused = false;
        walkTowards(game, waypoints.back(), 20.0f, 6, &stalledUnused);
    } else if (!lastLegAllowedDrop && planarDistance(overallStart, pParty->pos) < 150.0f) {
        // unwedging the party must not drop it off the mesh for good (see g_shuffleRefusesOneWayDrops).
        struct OneWayDropGuard {
            OneWayDropGuard() { g_shuffleRefusesOneWayDrops = true; }
            ~OneWayDropGuard() { g_shuffleRefusesOneWayDrops = false; }
        } oneWayDropGuard;
        // remember what failed from this cell across go-to calls and change tactic (see UnwedgePlan).
        const UnwedgePlan unwedge = unwedgePlan(g_unwedgeChain, static_cast<int>(engine->_currentLoadedMapId), goal, pParty->pos);
        MM_INFO("[ScenarioReplay] unwedge tactic={} attempt={} at ({:.0f},{:.0f},{:.0f}) excluded-mask={:#04x} contact {}",
                     unwedge.tactic(), unwedge.attemptsHere + 1, pParty->pos.x, pParty->pos.y, pParty->pos.z,
                     unwedge.excludeMask, describeCollision(g_lastNonEmptyCollision));
        if (unwedge.level == 4) {
            std::string tried;
            for (const UnwedgeAttempt &a : g_unwedgeChain.attempts)
                if (std::hypot(a.x - pParty->pos.x, a.y - pParty->pos.y) <= kUnwedgeSameCell)
                    tried += fmt::format(" {}", a.bearing * 45);
            const ContactGeometry stallContact = buildContactGeometry(g_lastNonEmptyCollision);
            *gapReason = fmt::format(
                "unwedge-stall: wedged at ({:.0f},{:.0f},{:.0f}) on map {} toward ({:.0f},{:.0f},{:.0f}); blocker {}{}; {} failed attempts, bearings tried (deg):{}.",
                pParty->pos.x, pParty->pos.y, pParty->pos.z, static_cast<int>(engine->_currentLoadedMapId), goal.x, goal.y, goal.z,
                describeCollision(g_lastNonEmptyCollision),
                stallContact.doorId >= 0 ? fmt::format(" (door_closed? door#{})", stallContact.doorId) : std::string(),
                unwedge.attemptsHere, tried);
            return false;
        }
        if (unwedge.level >= 3) {
            // Wide probe and beyond: the spot this keeps wedging at is a polygon the planner should route AROUND (a preference, never a
            // wall: markBlockedPoint's own contract), not through again - the next plan then goes the long way instead of up the same face.
            navmesh::markBlockedPoint(pParty->pos);
            navmesh::markBlockedAhead(pParty->pos, waypoints.empty() ? goal : waypoints[std::min<size_t>(legsDone, waypoints.size() - 1)]);
        }
        FreeDirection free = nearestFreeDirection(pParty->pos, unwedge.excludeMask, unwedge.firstRing);
        if (free.distance > 0) {
            unwedgeRecord(g_unwedgeChain, pParty->pos, bearingBucket(free.bearingDeg), unwedge.level);
            bool stalledUnused = false;
            walkTowards(game, Vec3f(free.x, free.y, pParty->pos.z), 40.0f, 2, &stalledUnused);
        }
        // Still nowhere? Try the eight compass directions in turn until one of them actually
        // moves the party. `nearestFreeDirection` only reports a way out when the engine's own
        // collision names a blocker; a party sitting in shallow water at a shoreline has no
        // "contact" at all and no reported free direction, and simply stops - measured live, 59
        // identical rounds at the dock. Bounded, and it stops the moment something gives.
        if (planarDistance(overallStart, pParty->pos) < 150.0f) {
            const float kShuffle = unwedge.shuffle;
            static constexpr float kDirs[8][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1},
                                                   {0.7f, 0.7f}, {-0.7f, 0.7f}, {0.7f, -0.7f}, {-0.7f, -0.7f}};
            for (const auto &d : kDirs) {
                const int dirBucket = bearingBucket(std::atan2(d[1], d[0]) * 180.0f / 3.14159265f);
                if (unwedge.excludeMask & (1u << dirBucket))
                    continue;  // failed from this cell already
                Vec3f before = pParty->pos;
                unwedgeRecord(g_unwedgeChain, before, dirBucket, unwedge.level);
                bool stalledUnused = false;
                walkTowards(game, Vec3f(pParty->pos.x + d[0] * kShuffle, pParty->pos.y + d[1] * kShuffle,
                                        pParty->pos.z), 40.0f, 1, &stalledUnused);
                if (planarDistance(before, pParty->pos) > 60.0f)
                    break;
            }
        }
    }

    std::vector<Vec3f> remaining(waypoints.begin() + legsDone, waypoints.end());
    float distanceClosed = distance3D(overallStart, goal) - distance3D(pParty->pos, goal);
    float distanceRemaining = distance3D(pParty->pos, goal);

    // `route.found` only means the seed cell itself is clear - it says nothing about
    // whether the planner found any OTHER reachable cell to head toward. When it didn't, `waypoints`
    // is empty, the `while` loop above never runs a single iteration, and `stoppedBecause` never leaves the
    // "arrived" it was seeded with at declaration - even though the party never moved and the goal
    // is nowhere close. Every consumer (the card's `last_move`, the model, a milestone's own `reach`
    // predicate) reads the word "arrived" as success, so the model re-issues the identical call
    // forever (measured live: 24 consecutive rounds, Dagger Wound Island). A REAL arrival - the goal
    // already within `tolerance` when the call started - must still say "arrived": only the
    // "zero legs, still far" case gets the new word, same honesty rule `blocked`/`corridor-changed`
    // already follow.
    if (waypoints.empty() && legsDone == 0 && distanceRemaining > tolerance)
        stoppedBecause = "no-route";

    // Standing NEXT to a plate is not riding it: MM8 fires a pad when the party's own floor face
    // becomes that plate (`ODM_ProcessPartyActions`), so the last few units have to be walked, not
    // arrived at (idol-run 2026-09-08). Measured: a route that ended 293 units from pad 453's centre left the
    // party parked on the ramp, re-planning the same hop every attempt.
    if (!padChain.empty()) {
        for (const PadLink &link : padLinks()) {
            if (link.eventId != padChain.front())
                continue;
            if (planarDistance(pParty->pos, link.plate) <= 600.0f) {
                bool nudgeStalled = false;
                // Walk ACROSS the plate, not up to it: MM8 fires a pad when the party's own floor
                // face BECOMES that plate (`ODM_ProcessPartyActions`), so a party that arrives and
                // stops - already standing on it, no longer moving - never triggers a change
                // (measured: the party parked on pad 453 and the ride never fired). Aiming past
                // the far edge makes the crossing a real one (idol-run 2026-09-08).
                // Try the pad's own faces in turn, nearest-in-HEIGHT first: a pad is a plate plus
                // its ramp, and a party standing 60 units below the plate cannot step onto the
                // plate but can walk up the ramp (measured: parked at z=161 beside pad 453's own
                // z=218 plate, walking at the plate itself forever). Each try walks ACROSS the
                // face, because the pad fires when the party's floor face BECOMES it.
                std::vector<Vec3f> faces = link.faces;
                Vec3f here = pParty->pos;
                std::sort(faces.begin(), faces.end(), [&](const Vec3f &a, const Vec3f &b) {
                    float da = std::abs(a.z - here.z) + planarDistance(a, here) * 0.1f;
                    float db = std::abs(b.z - here.z) + planarDistance(b, here) * 0.1f;
                    return da < db;
                });
                // STEWARD 2026-09-08: a plate 200-600 units out needs more than 3 bursts, and a pirate
                // standing in the way is the same "fight it, then walk" case the legs handle (b592900a6) -
                // measured 4 hostiles within 300 units of pad 453 leaving the party 221 units short.
                for (int nudgeAttempt = 0; nudgeAttempt < 3; nudgeAttempt++) {
                    for (const Vec3f &face : faces) {
                        Vec3f toward = face - pParty->pos;
                        float len = std::sqrt(toward.x * toward.x + toward.y * toward.y);
                        Vec3f past = face;
                        if (len > 1.0f)
                            past += Vec3f{toward.x / len * 150.0f, toward.y / len * 150.0f, 0};
                        Vec3f beforeNudge = pParty->pos;
                        walkTowards(game, past, 20.0f, 12, &nudgeStalled);
                        if (planarDistance(beforeNudge, pParty->pos) > 1000.0f)
                            break;  // the plate fired - we are somewhere else entirely
                    }
                    if (planarDistance(pParty->pos, link.plate) > 1000.0f || !nudgeStalled)
                        break;
                    if (!ctx || g_disableAutoFight)
                        break;
                    std::string fightGap;
                    if (fightBlockingActorIfHostile(game, *ctx, &fightsFought, &fightGap) != FightOutcome::Resumed)
                        break;
                    MM_INFO("[ScenarioReplay] pad {}: a hostile blocked the step onto the plate - fought it, nudging again", link.eventId);
                }
                MM_INFO("[ScenarioReplay] pad {}: stepped onto the plate from {:.0f} units out, party now "
                             "at ({:.0f},{:.0f},{:.0f})", link.eventId, planarDistance(pParty->pos, link.plate),
                             pParty->pos.x, pParty->pos.y, pParty->pos.z);
                if (planarDistance(pParty->pos, link.plate) > 1000.0f)
                    noteLandedAt(pParty->pos);  // the plate fired: we are somewhere else entirely now
            }
            break;
        }
    }

    // every leg reaching its waypoint is not arriving when the planner's route was truncated (it never reached the goal,
    // `routeReachesGoal=false`) - the party stands at the partial route's end, possibly with zero displacement, and "arrived"
    // hid that from every caller (P-S07 4112: go-to Alvar x3 from the d12 pit floor). Say `no-route`; `go-to` reports the
    // remaining distance and its no-progress cutoff turns it into `stuck`. A goal within tolerance still arrives.
    if (stoppedBecause == "arrived" && !routeReachesGoal && distance3D(pParty->pos, goal) > tolerance)
        stoppedBecause = "no-route";

    g_lastWalkRoute = WalkRouteOutcome{true,       legsDone,        static_cast<int>(waypoints.size()),
                                       stoppedBecause, eventType,   blockedBy,
                                       allDetours,  distanceClosed, distanceRemaining,
                                       remaining,   replanned,      replans,
                                       totalPlanMs, totalProbes};
    g_lastWalkRoute.gameMinutes = static_cast<float>((pParty->GetPlayingTime() - walkStartTime).ticks()) /
                                  static_cast<float>(Duration::fromMinutes(1).ticks());
    g_lastWalkRoute.routeReachesGoal = routeReachesGoal;
    MM_INFO("[NavRes] ROUTE-END stopped={} routeReachesGoal={} goalOffMesh={} left={:.0f}", stoppedBecause, routeReachesGoal,
                 goalOffMesh, distanceRemaining);

    *gapReason = fmt::format(
        "walk-route: legs_done={}/{} stopped_because={}{}{} distance_closed={:.0f} "
        "distance_remaining={:.0f} replanned={} replans={} plan_ms={:.1f} local_field_routes={}",
        legsDone, waypoints.size(), stoppedBecause,
        stoppedBecause == "event" ? fmt::format(" ({})", eventType) : "",
        (stoppedBecause == "blocked" || stoppedBecause == "replan_failed") ? fmt::format(" ({})", blockedBy) : "",
        distanceClosed, distanceRemaining, replanned ? "true" : "false", replans, totalPlanMs,
        g_localFieldRoutesBuilt);
    // Same "a primitive executes, it does not choose" rule every other verb in this file follows.
    return true;
}

// (epic C4): resolves `attack`'s own `target` field against a LIVE actor -
// either the numeric `index` C1's own `nearby[].index` reports (a raw `pActors` slot id, ),
// or a name, same case-insensitive prefix match/nearest-live-match idiom `resolveWalkTowardTarget`
// already uses for its own actor branch, reused rather than a second lookup convention.
// Unlike that function, there is no x/y or place fallback here - `attack` only ever names an actor.
// steward 2026-09-09: one swing of the equipped weapon AT A NAMED ACTOR - the engine's own attack routine
// (`Character::_42ECB5_CharacterAttacksActor`, what the attack key runs) with the pointer set on that
// actor first, the way a player clicks a monster. The key alone hands the target to the renderer's
// screen-centre pick (`FindClosestActor` over the frustum-culled billboard list), which measured live
// chose actor #38 for six thousand ticks while the named pirate stood 42 units in front of the party.
// Same turn-based gate `UIMSG_Attack`'s own handler applies (Game.cpp). Returns false when nobody could
// swing this tick (no active character, or the turn engine is mid-move).
bool fineSwingWait() {
    if (g_forceFineSwingWait)
        return true;
    const std::string name = currentMapDisplayName();
    return ascii::noCaseEquals(name, "Plane Between Planes") || name.rfind("Prison of the Lord", 0) == 0;
}

// a bow shot flies along the party's view yaw AND pitch (SPELL_BOW_ARROW, no homing) - a player aims up at a
// dragon hovering high past the shore; yaw alone sent the arrows level under it (measured: 0 hits at 3384 units).
void aimBowPitchAt(const Actor &actor) {
    if (distance3D(actor.pos, pParty->pos) - actor.radius > 407.2f && pParty->hasActiveCharacter() &&
        pParty->activeCharacter().inventory.entry(ITEM_SLOT_BOW)) {
        Vec3f eye = pParty->pos;
        eye.z += pParty->eyeLevel;
        float planar = std::hypot(actor.pos.x - eye.x, actor.pos.y - eye.y);
        float aimZ = actor.pos.z + actor.height / 2.0f - eye.z;
        pParty->_viewPitch = std::clamp(static_cast<int>(std::lround(std::atan2(aimZ, planar) / (2.0f * 3.14159265f) * 2048.0f)), -300, 300);
    }
}

bool swingAtActor(EngineController &game, int actorIndex) {
    bool swung = false;
    game.runGameRoutine([&] {
        if (!pParty->hasActiveCharacter())
            return;
        if (pParty->bTurnBasedModeOn &&
            (pTurnEngine->turn_stage == TE_WAIT || pTurnEngine->turn_stage == TE_MOVEMENT ||
             (pTurnEngine->flags & TE_HAVE_PENDING_ACTIONS)))
            return;
        Character::attackTargetOverride = Pid(OBJECT_Actor, actorIndex);
        Character::_42ECB5_CharacterAttacksActor();
        Character::attackTargetOverride = Pid();
        swung = true;
    });
    if (!swung) {
        // Not our turn yet (turn-based) or nobody ready: let the real key go through the engine's
        // own queue, which waits for the right stage - the way `press-key A` always worked.
        game.pressAndReleaseKey(PlatformKey::KEY_A);
    }
    return swung;
}

// a bow arrow (SPELL_BOW_ARROW) flies a straight line from the party's chest and dies on the first terrain it
// meets. True if the straight line from a party standing at `from` to `to` stays 60 units clear of the outdoor floor.
bool arrowLineClear(const Vec3f &from, const Vec3f &to) {
    const Vec3f start = from + Vec3f(0, 0, pParty->height / 3.0f);
    const float len = (to - start).length();
    for (int step = 0; 100.0f + 64.0f * static_cast<float>(step) < len; step++) {
        const float t = 100.0f + 64.0f * static_cast<float>(step);
        Vec3f p = start + (to - start) * (t / len);
        bool onWater = false;
        int faceId = 0;
        if (ODM_GetFloorLevel(p, &onWater, &faceId) > p.z - 60.0f)
            return false;
    }
    return true;
}

bool resolveAttackTarget(const ScenarioStep &step, Actor **out, std::string *resolvedName, std::string *gapReason) {
    auto it = step.fields.find("target");
    std::string target = it != step.fields.end() ? it->second : "";
    if (target.empty()) {
        *gapReason = "attack step has no 'target' field.";
        return false;
    }

    // idol-run 2026-09-09: the card names a blocker as "actor 'Couatl (winged snake) A' #52" and the model
    // hands that back as "Couatl (winged snake) A #52" - an index the resolver refused as "no live actor with
    // that name" (measured: 32 refusals in one run). A trailing " #<n>" is the actor index; take it, and fall
    // back to the name if that actor is gone.
    if (size_t hash = target.rfind(" #"); hash != std::string::npos &&
        std::ranges::all_of(target.substr(hash + 2), [](unsigned char c) { return std::isdigit(c); }) && hash + 2 < target.size()) {
        int id = parseInt(target.c_str() + hash + 2);
        if (id >= 0 && static_cast<size_t>(id) < pActors.size() && !pActors[id].IsNotAlive()) {
            *out = &pActors[id];
            *resolvedName = actorTypeName(pActors[id]) != "?" ? actorTypeName(pActors[id]) : fmt::format("actor#{}", id);
            return true;
        }
        target = target.substr(0, hash);
    }
    bool isNumeric = std::ranges::all_of(target, [](unsigned char c) { return std::isdigit(c); });
    if (isNumeric) {
        int id = parseInt(target.c_str());
        if (id < 0 || static_cast<size_t>(id) >= pActors.size() || pActors[id].IsNotAlive()) {
            *gapReason = fmt::format("attack target index {}: not a live actor - use an index from the "
                                      "situation brief's 'nearby' list.", id);
            return false;
        }
        *out = &pActors[id];
        *resolvedName = actorTypeName(pActors[id]) != "?" ? actorTypeName(pActors[id]) : fmt::format("actor#{}", id);
        return true;
    }

    float bestDist = 1e30f;
    Actor *best = nullptr;
    for (Actor &actor : pActors) {
        // an actor can carry only `monsterInfo.id` (monsterId invalid) - the press-face refusal names it by
        // `actorTypeName`, so the by-name resolver must too (measured: a live 'Necromancer B' won the press while
        // 12 `attack Necromancer if_any` steps all resolved the one fleeing 'Necromancer A' and returned out_of_reach).
        if (actor.IsNotAlive())
            continue;
        if (!actorNameMatches(actor, target))
            continue;
        float dist = (actor.pos - pParty->pos).length();
        if (dist < bestDist) {
            bestDist = dist;
            best = &actor;
        }
    }
    if (!best) {
        *gapReason = fmt::format("attack target '{}': no live actor with that name found - use a name "
                                  "or index from the situation brief's 'nearby' list.", target);
        return false;
    }
    *out = best;
    *resolvedName = actorTypeName(*best);
    return true;
}

// `hunt-set` - see the declaration in ScenarioReplay.h. Loop: nearest live (not Disabled/Dead)
// actor whose monsterId is in the set -> `go-to` its current x/y -> `attack` it by index until dead.
// Retail-faithful: no HP fiat, no teleport; a peaceful actor is attacked like any other (retail-legal).
// An actor the party cannot get a kill on after kMaxTriesPerActor rounds is set aside; the verb ends
// "unreachable <name>#idx" once only set-aside actors remain.
bool g_huntActivationApproach = true;
bool execHuntSet(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    HuntSetOutcome out;
    out.ran = true;
    std::set<int> ids;
    if (auto it = step.fields.find("ids"); it != step.fields.end()) {
        std::string s = it->second;
        for (char &c : s)
            if (!std::isdigit(static_cast<unsigned char>(c)))
                c = ' ';
        std::istringstream in(s);
        for (int id; in >> id;)
            ids.insert(id);
    }
    if (ids.empty()) {
        *gapReason = "hunt-set: give 'ids', a comma list of monster ids (e.g. \"189,190,191\").";
        return false;
    }
    // optional `first` = actor indices (comma list) engaged before the default nearest-first order. Measured
    //: Garrote's #107 engaged first dies in bounds, 29/29; engaged late it has drifted off-map for good.
    std::vector<int> first;
    if (auto it = step.fields.find("first"); it != step.fields.end()) {
        std::string s = it->second;
        for (char &c : s)
            if (!std::isdigit(static_cast<unsigned char>(c)))
                c = ' ';
        std::istringstream in(s);
        for (int id; in >> id;)
            first.push_back(id);
    }
    int maxTicks = 600000;
    if (auto it = step.fields.find("max_ticks"); it != step.fields.end())
        maxTicks = std::max(1, parseInt(it->second.c_str()));
    // the player's own party fights each target as macro-fight does and hands control back at `hp_floor` (percent).
    const bool playerHunt = playersParty();
    int hpFloor = 35;
    if (auto it = step.fields.find("hp_floor"); it != step.fields.end() && !it->second.empty())
        hpFloor = parseInt(it->second.c_str());
    constexpr int kMaxTriesPerActor = 8;
    constexpr int kWaitTicksOnMiss = 300;
    constexpr int kMaxRests = 6;
    int rests = 0;
    constexpr int kMaxPatienceRounds = 6;
    constexpr int kPatienceTicks = 2000;
    int patienceRounds = 0;
    constexpr int kTicksPerWalkIteration = 60;

    // an index named in `first` is explicit intent - it is in the set even when its `monsterId` field is not in `ids`
    // (the Ogre Fortress key Warleaders carry monsterInfo.id 33 but a different `monsterId`; measured, `ids=33` hunted 2 other actors).
    auto inSet = [&](const Actor &a) {
        auto isFirst = [&](int f) { return f >= 0 && f < static_cast<int>(pActors.size()) && &pActors[f] == &a; };
        if (std::ranges::any_of(first, isFirst))
            return true;
        return a.monsterId != MONSTER_INVALID && ids.contains(static_cast<int>(a.monsterId));
    };
    auto liveCount = [&]() {
        int n = 0;
        for (Actor &a : pActors)
            n += inSet(a) && !a.IsNotAlive() && a.hp > 0;
        return n;
    };
    // the hunt walks to fliers over a whole map, water on the way; plan it on the dry mesh (scoped to this
    // verb - the dry mesh changed the routes of 2 unrelated fast-tier walks, QuestChainBD6SeamPicksUp604 and
    // WalkRouteDoesNotEndOnIslandPoly, so it is not the planner default).
    struct DryMeshScope {
        explicit DryMeshScope(bool dry) { navmesh::setDry(dry); }
        ~DryMeshScope() { navmesh::setDry(false); }
    } dryMeshScope(!partyCanSurviveWater());
    MapId startMapId = engine->_currentLoadedMapId;
    const int deathsAtStart = partyDeathCount();
    out.initialAlive = liveCount();
    std::map<int, int> tries;
    // (G2d, ): frames spent waiting for a flier to come into a clear arrow line, per actor.
    std::map<int, int> clearWait;
    constexpr int kClearWaitFrames = 7680;  // ~12 game-min at ~12 engine ticks (0.094 game-s) per frame
    std::string lastName;

    for (;;) {
        out.remaining = liveCount();
        // death first - a wiped party is revived on the start map, where the set has no actors,
        // and `remaining == 0` there was reported as "done" (measured: Avalon, 16 left, party disabled).
        if (partyDeathCount() != deathsAtStart) {
            out.outcome = "party_died";
            break;
        }
        if (out.remaining == 0) {
            out.outcome = "done";
            break;
        }
        if (playerHunt && lowestMemberPercent().first < hpFloor) {
            out.outcome = "party_hurt";
            out.detail = fmt::format("{} at {}%, under the hp floor of {}%", lowestMemberPercent().second, lowestMemberPercent().first, hpFloor);
            break;
        }
        if (engine->_currentLoadedMapId != startMapId) {
            out.outcome = "map_changed";
            break;
        }
        if (out.ticksUsed >= maxTicks) {
            out.outcome = "tick_limit";
            break;
        }
        int best = -1;
        float bestDist = 1e30f;
        auto eligible = [&](int i) {
            Actor &a = pActors[i];
            return inSet(a) && !a.IsNotAlive() && a.hp > 0 && tries[i] < kMaxTriesPerActor;
        };
        for (int f : first)
            if (f >= 0 && f < static_cast<int>(pActors.size()) && eligible(f)) {
                best = f;
                break;
            }
        for (size_t i = 0; best < 0 && i < pActors.size(); i++) {
            if (!eligible(static_cast<int>(i)))
                continue;
            float d = (pActors[i].pos - pParty->pos).length();
            if (d < bestDist) {
                bestDist = d;
                best = static_cast<int>(i);
            }
        }
        if (best >= 0 && std::ranges::find(first, best) != first.end() && !ids.contains(static_cast<int>(pActors[best].monsterId)))
            MM_INFO("[ScenarioReplay] hunt-set: engaging first-listed actor#{} outside ids: monsterId={} monsterInfo.id={}", best,
                         static_cast<int>(pActors[best].monsterId), static_cast<int>(pActors[best].monsterInfo.id));
        if (best < 0) {
            // Only set-aside actors left (e.g. a flier hovering over water with no route): hold position and
            // let the world move for a while, then give them all a fresh go, before naming the failure.
            if (patienceRounds++ < kMaxPatienceRounds) {
                game.tick(kPatienceTicks);
                out.ticksUsed += kPatienceTicks;
                tries.clear();
                continue;
            }
            out.outcome = "unreachable";
            break;
        }
        Actor &target = pActors[best];
        std::string name = fmt::format("{}#{}", actorTypeName(target), best);
        lastName = name;
        tries[best]++;
        if (out.firstTarget < 0)
            out.firstTarget = best;

        if (playerHunt) {
            // A player opens the fight at range in turn-based mode, lets the casters cast, and breaks off once a member is low.
            ScenarioStep fight{"macro-fight", {{"do", "macro-fight"}, {"target", actorTypeName(target)}, {"hp_floor", std::to_string(hpFloor)}}};
            if (auto castsIt = step.fields.find("casts"); castsIt != step.fields.end())
                fight.fields["casts"] = castsIt->second;
            const Time fightStart = pParty->GetPlayingTime();
            constexpr float kPlayerFightFrom = 1000.0f;  // macro-fight's own approach distance
            if (distance3D(target.pos, pParty->pos) - target.radius > kPlayerFightFrom) {
                const bool autoFightBefore = g_disableAutoFight;
                g_disableAutoFight = true;
                std::string goGap;
                execGoTo(game, goToPointStep(target.pos, kPlayerFightFrom), ctx, &goGap);
                g_disableAutoFight = autoFightBefore;
            }
            std::string fightGap;
            const bool fought = execMacroFight(game, fight, &fightGap);
            out.ticksUsed += std::max<int>(1, static_cast<int>((pParty->GetPlayingTime() - fightStart).ticks()));
            MM_INFO("[ScenarioReplay] hunt-set: '{}' fight -> {} | {} ({} left, lowest member {}%)", name, fought ? g_lastFightOutcome : "refused",
                    fought ? g_lastMacroConsequence : fightGap, liveCount(), lowestMemberPercent().first);
            if (!fought && fightGap.find("'casts'") != std::string::npos) {
                *gapReason = "hunt-set: " + fightGap;
                return false;
            }
            if (target.IsNotAlive() || target.hp <= 0)
                tries.clear();
            continue;
        }

        // an actor hovering over water / another island is not walked to (the walk wades into the
        // water and drowns the party - measured on Garrote Gorge, cause=drowning); stand and let it come.
        const int partyComp = componentAt(pParty->pos);
        const int targetComp = componentAt(target.pos);
        const bool otherIsland = partyComp != targetComp;
        // the dry navmesh now makes the approach water-safe, so an actor on another island still gets ONE
        // nearest-approach walk per round (an idle flier only comes once the party is near enough to aggro it).
        // an actor on another island / off the map is walked to no closer than the retail player would: the
        // nearest DRY ground the party can reach that lies inside the engine's actor-activation radius (5632, Actor.cpp
        // UpdateActive...). There an idle actor wakes up, turns hostile and flies in (or the bow reaches it).
        Vec3f goal = target.pos;
        bool activationApproach = false, noClearLine = false;
        if (g_huntActivationApproach && otherIsland && (tries[best] == 1 || clearWait[best] > 0)) {
            float bestD = 1e30f;
            constexpr float kActivation = 5632.0f, kStep = 192.0f, kEdge = maxPartyAxisDistance;
            // an arrow flies a straight line (no homing, no gravity) and dies on the first terrain it meets.
            // Measured on Garrote Gorge: from the nearest dry point the shore rises ahead (ground 1613 vs arrow 1480 at
            // 360 units), so every bow shot at #107 burst on the embankment (ArrowImpact pid none, 1 frame). A player
            // steps along the shore to where the target is in the clear; so do we - prefer dry points whose straight
            // line to the target clears the terrain, nearest of those, falling back to the nearest dry point.
            auto clearShot = [&](const Vec3f &from, const Vec3f &to) { return arrowLineClear(from, to); };
            const Vec3f aim = target.pos + Vec3f(0, 0, target.height / 2.0f);
            float bestClearD = 1e30f;
            Vec3f clearGoal = goal;
            const float xStart = std::max(-kEdge, target.pos.x - kActivation), xEnd = std::min(kEdge, target.pos.x + kActivation);
            const float yStart = std::max(-kEdge, target.pos.y - kActivation), yEnd = std::min(kEdge, target.pos.y + kActivation);
            for (int xi = 0; xStart + kStep * static_cast<float>(xi) <= xEnd; xi++)
                for (int yi = 0; yStart + kStep * static_cast<float>(yi) <= yEnd; yi++) {
                    const float x = xStart + kStep * static_cast<float>(xi);
                    const float y = yStart + kStep * static_cast<float>(yi);
                    if (std::hypot(x - target.pos.x, y - target.pos.y) >= kActivation)
                        continue;
                    navmesh::SnapResult s = navmesh::snapToMesh(Vec3f(x, y, pParty->pos.z));
                    if (!s.onMesh || pOutdoor->pTerrain.isWaterByPos(s.point))
                        continue;
                    float d = distance3D(target.pos, s.point) - target.radius;
                    if (d >= kActivation - 150.0f || componentAt(s.point) != partyComp)
                        continue;
                    if (d < bestD) {
                        bestD = d;
                        goal = s.point;
                    }
                    if (d < bestClearD && clearShot(s.point, aim)) {
                        bestClearD = d;
                        clearGoal = s.point;
                    }
                }
            activationApproach = bestD < 1e29f;
            if (bestClearD < 1e29f) {
                MM_INFO("[ScenarioReplay] hunt-set: '{}' clear-shot dry point ({:.0f},{:.0f},{:.0f}) dist3d {:.0f} (nearest dry point had {:.0f})",
                             name, clearGoal.x, clearGoal.y, clearGoal.z, bestClearD, bestD);
                goal = clearGoal;
                bestD = bestClearD;
            } else if (activationApproach) {
                MM_INFO("[ScenarioReplay] hunt-set: '{}' no dry point has a clear shot - nearest dry point", name);
                noClearLine = true;
            }
            MM_INFO("[ScenarioReplay] hunt-set: '{}' off-island: nearest dry reachable point {} (dist3d {:.0f} of 5632) aiState {}",
                         name, activationApproach ? fmt::format("({:.0f},{:.0f},{:.0f})", goal.x, goal.y, goal.z) : std::string("NONE"),
                         activationApproach ? bestD : -1.0f, static_cast<int>(target.aiState));
        }
        if ((!otherIsland || tries[best] == 1 || clearWait[best] > 0) && distance3D(target.pos, pParty->pos) - target.radius > 300.0f) {
            std::string goGap;
            execGoTo(game, goToPointStep(goal, activationApproach ? 120.0f : 250.0f), ctx, &goGap);
            out.ticksUsed += kTicksPerWalkIteration * std::max(1, g_lastGoTo.iterations);
            if (target.IsNotAlive() || target.hp <= 0)
                continue;  // a walk-fight on the way already killed it
        }
        if (noClearLine && clearWait[best] < kClearWaitFrames) {
            // (G2d): no standpoint sees the flier right now (it drifts off-map first and flies back in later). A
            // player stands and waits for it; shooting now only burns arrows on the hillside. Re-pick next round.
            game.tick(kWaitTicksOnMiss);
            out.ticksUsed += kWaitTicksOnMiss;
            clearWait[best] += kWaitTicksOnMiss;
            tries[best] = 1;
            continue;
        }
        if (noClearLine)
            MM_INFO("[ScenarioReplay] hunt-set: '{}' no clear arrow line after {} frames of waiting - shooting from the nearest point", name, clearWait[best]);
        if (distance3D(target.pos, pParty->pos) - target.radius > 407.2f) {
            // The party's normal ranged attack: a retail player wields the crossbow it carries and shoots a flier out of
            // melee reach. A flier hovering at ~3400-4300 bombards and does not close to melee, and waiting there wiped
            // the party. Name who fired.
            bool armed = false;
            for (size_t c = 0; c < pParty->pCharacters.size() && !armed; c++) {
                Character &ch = pParty->pCharacters[c];
                if (!ch.CanAct())
                    continue;
                if (ch.inventory.entry(ITEM_SLOT_BOW)) {
                    armed = true;
                } else {
                    for (InventoryEntry e : ch.inventory.entries())
                        if (e.slot() != ITEM_SLOT_BOW && pItemTable->items[e->itemId].type == ITEM_TYPE_BOW) {
                            ch.inventory.equip(ITEM_SLOT_BOW, ch.inventory.take(e));
                            armed = true;
                            break;
                        }
                }
                if (armed) {
                    pParty->setActiveCharacterIndex(static_cast<int>(c));
                    MM_INFO("[ScenarioReplay] hunt-set: '{}' ranged: {} shoots with the bow in the bow slot", name, ch.name);
                }
            }
            if (!armed)
                MM_INFO("[ScenarioReplay] hunt-set: '{}' ranged: nobody carries a bow - holding for aggro", name);
        }
        ScenarioStep attackStep{"attack", {{"do", "attack"}, {"target", std::to_string(best)}, {"max_ticks", "1500"}}};
        std::string attackGap;
        execAttack(game, attackStep, ctx, &attackGap);
        out.ticksUsed += std::max(1, g_lastAttack.ticksElapsed);
        MM_INFO("[ScenarioReplay] hunt-set: '{}' attack -> {} ({} left, party canAct {})", name, g_lastAttack.outcome, liveCount(), pParty->canActCount());
        if (g_lastAttack.outcome == "killed") {
            tries.clear();  // the world changed: earlier set-aside actors get a fresh go
        } else if (g_lastAttack.outcome == "out_of_reach" || g_lastAttack.outcome == "no_hit") {
            // Can't get a swing on it from here (no route / hovering): stand and let the hostiles come to
            // the party, like a player holding a chokepoint, then try again.
            game.tick(kWaitTicksOnMiss);
            out.ticksUsed += kWaitTicksOnMiss;
        }
        if (g_lastAttack.outcome == "party_too_weak") {
            // A player heals up and comes back: rest (needs food and no hostile in sight, like any rest).
            std::string restGap;
            ScenarioStep restStep{"rest", {{"do", "rest"}}};
            if (++rests > kMaxRests || !execRest(game, restStep, &restGap)) {
                out.outcome = "party_too_weak";
                out.detail = restGap;
                break;
            }
            tries.clear();
        }
    }
    if (out.outcome == "unreachable") {
        out.detail = fmt::format("unreachable {}", lastName);
        for (size_t i = 0; i < pActors.size(); i++)  // name where the set-aside actors stand
            if (inSet(pActors[i]) && !pActors[i].IsNotAlive() && pActors[i].hp > 0)
                MM_INFO("[ScenarioReplay] hunt-set: left #{} at ({:.0f},{:.0f},{:.0f}) comp {} (party ({:.0f},{:.0f},{:.0f}) comp {}) hp {} aiState {}",
                             i, pActors[i].pos.x, pActors[i].pos.y, pActors[i].pos.z, componentAt(pActors[i].pos),
                             pParty->pos.x, pParty->pos.y, pParty->pos.z, componentAt(pParty->pos), pActors[i].hp,
                             static_cast<int>(pActors[i].aiState));
    }
    out.remaining = liveCount();
    out.kills = out.initialAlive - out.remaining;
    g_lastHuntSet = out;
    MM_INFO("[ScenarioReplay] hunt-set: ids={} outcome={}{} remaining={} kills={}/{} ticks={}", step.fields.at("ids"),
                 out.outcome, out.detail.empty() ? "" : " (" + out.detail + ")", out.remaining, out.kills, out.initialAlive, out.ticksUsed);
    if (out.outcome == "party_hurt") {
        *gapReason = fmt::format("hunt-set: stopped - {}; {} of {} killed, {} left. Members: {}.", out.detail, out.kills, out.initialAlive,
                                 out.remaining, membersHpLine());
        return false;
    }
    return true;
}

// (epic C4): `attack`, the agent's own combat primitive - swings at the NAMED
// actor (real `press-key A` input, S4/own proven combat verb) until the ENGINE reports
// it dead, unreachable, or this step's own `max_ticks` elapses. Binding epic constraint: a
// primitive executes, it does not choose - unlike `fightBlockingActorIfHostile` (still
// used, untouched, by the existing auto-fight ladder), this has no party-HP floor and no
// fights-per-walk bound; whether/when to keep swinging is entirely the agent's own decision, made
// between `attack` steps by reading `party`/`nearby` (C1) fresh each time.
//
// Doesn't call `execPressKey`'s own KEY_A path (which already retries internally, ):
// that path has no notion of a TICK budget, only a fixed 100-attempt cap, so it can't honour this
// verb's own `max_ticks` field. The retry loop below is that same real-input idiom re-run with
// per-tick accounting instead.
bool execAttack(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    Actor *actor = nullptr;
    std::string resolved;
    if (!resolveAttackTarget(step, &actor, &resolved, gapReason)) {
        // `if_any` - the card's layout-independent "fight whatever of this name is left"; nobody
        // left to fight is a no-op, not a gap (a walk-fight upstream may already have killed them).
        if (!step.fields.contains("if_any"))
            return false;
        MM_INFO("[ScenarioReplay] attack '{}': if_any and no live target - skipped ({})", step.fields.at("target"), *gapReason);
        gapReason->clear();
        return true;
    }

    // No default picked by this function - the scenario states its own budget, same "no
    // hand-tuning across tickets" rule `execWalkToward`'s own `max_ticks` follows. A missing/zero
    // field means no swing is ever attempted, honestly reported as "tick_limit" (0/0) rather than
    // a guessed generous default this ticket has no measurement to justify.
    int maxTicks = 0;
    if (auto it = step.fields.find("max_ticks"); it != step.fields.end())
        maxTicks = parseInt(it->second.c_str());
    // idol-run 2026-09-09: a swing needs its recovery time; the model sent max_ticks 10 and got one swing per
    // round (measured: 20 "no_hit" rounds, 4 kills in 120). Below 500 ticks an attack cannot mean anything.
    maxTicks = std::max(maxTicks, 500);

    int partyHpBefore = pParty->hasActiveCharacter() ? pParty->activeCharacter().GetHealth() : 0;
    int hpAtStart = actor->hp;

    turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, actor->pos)));
    aimBowPitchAt(*actor);

    // idol-run 2026-09-09: the engine's own hand attack (Character::_42ECB5_CharacterAttacksActor) only swings
    // when the target is within 407 units (3D, minus its radius) and otherwise shoots ONLY with a bow in the
    // bow slot - measured: 77 melee "attacks" on couatls hovering 800-1500 units away, 1000 ticks each, all
    // out_of_reach. Say so at once instead of burning the budget.
    {
        float reach = distance3D(actor->pos, pParty->pos) - actor->radius;
        bool hasBow = pParty->hasActiveCharacter() && static_cast<bool>(pParty->activeCharacter().inventory.entry(ITEM_SLOT_BOW));
        if (reach > 407.2f && !hasBow) {
            g_lastAttack = AttackOutcome{true, resolved, "out_of_reach", 0, partyHpBefore, partyHpBefore, 0, maxTicks};
            *gapReason = fmt::format("attack '{}': outcome=out_of_reach - it is {:.0f} units away (melee reaches 407) and no bow is equipped",
                                     resolved, reach);
            return true;
        }
    }

    // under the assisted `survivable_damage` lane one living, acting member is enough - but with none the
    // swings can never happen, so refuse at once instead of spinning to max_ticks.
    if (pParty->survivableDamage > 0) {
        bool anyCanAct = false;
        for (int i = 0; i < pParty->activeCharacterCount(); i++)
            anyCanAct |= pParty->pCharacters[i].CanAct();
        if (!anyCanAct) {
            g_lastAttack = AttackOutcome{true, resolved, "party_cannot_act", 0, partyHpBefore, partyHpBefore, 0, maxTicks};
            *gapReason = fmt::format("attack '{}': REFUSED - no party member can act (survivable_damage lane has no revive)", resolved);
            return false;
        }
    }

    Actor *previousEnemy = ctx.combatEnemy;
    ctx.combatEnemy = actor;
    int actorIndex = std::max(0, actorIndexOf(actor));

    // steward 2026-09-09: who is swinging, and whom the engine's own keyboard pick would hit - the
    // facts behind a "no_hit" (measured: four 1500-tick attacks at 102 units, not one connected).
    {
        std::string members;
        for (size_t i = 0; i < pParty->pCharacters.size(); i++) {
            const Character &c = pParty->pCharacters[i];
            members += fmt::format("{}[{}] {} hp {}/{} act={}", i ? ", " : "", i, c.name, c.GetHealth(), c.GetMaxHealth(),
                                   c.CanAct() ? "yes" : "no");
        }
        Pid pick = stru_50C198.FindClosestActor(5120, 0, 0);
        MM_INFO("[ScenarioReplay] attack '{}': active={} yaw={} target#{} aiState={} canAct={} at ({:.0f},{:.0f},{:.0f}) reach {:.0f}; "
                     "engine pick={} type={} id={}; party pos ({:.0f},{:.0f},{:.0f}); members: {}",
                     resolved, pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1, pParty->_viewYaw,
                     actorIndex, std::to_underlying(actor->aiState), actor->CanAct() ? "yes" : "no",
                     actor->pos.x, actor->pos.y, actor->pos.z,
                     distance3D(actor->pos, pParty->pos) - actor->radius, static_cast<bool>(pick),
                     std::to_underlying(pick.type()), pick.id(), pParty->pos.x, pParty->pos.y, pParty->pos.z, members);
    }

    bool weToggledTurnBased = false;
    if (!pParty->bTurnBasedModeOn) {
        game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
        game.tick(10);
        weToggledTurnBased = true;
    }
    auto restoreRealTime = [&]() {
        // Same /memory undo `fightBlockingActorIfHostile` already needs - turn-based mode
        // blocks key-hold movement, so a resumed `walk-toward` needs real time restored.
        if (weToggledTurnBased && pParty->bTurnBasedModeOn) {
            game.pressAndReleaseKey(PlatformKey::KEY_RETURN);
            game.tick(10);
        }
    };

    constexpr int kConnectAttempts = 100;  // same connect-retry bound execPressKey's own KEY_A path uses
    std::string outcome = "tick_limit";
    int ticksElapsed = 0;
    // a fight this primitive does not get to walk away from is still a fight it has to
    // STOP. Measured on project data: one `attack` call against a Shadowspire
    // vampire pack ran its whole 1500-tick budget while the party was wiped part-way through, and
    // the engine's own `GAME_STATE_PARTY_DIED` branch resurrected the party on Dagger Wound Island
    // mid-call - after which every remaining swing was aimed at an actor on a map the party was no
    // longer standing on. Two engine-read stops, in the same "the fight is over" sense as the
    // target's own death, neither of them a target choice this primitive is forbidden to make:
    //   * the party died (`Party::uNumDeaths` moved) - nothing about this fight is true any more;
    //   * the party fell to the same `kPartyHpFloorFraction` floor `execGoTo`'s own hostile branch
    //     already applies BEFORE it decides to swing, and `fightBlockingActorIfHostile` applies
    //     between swings. `execAttack` was the one swing loop in the file with no such floor, so a
    //     caller that checked the floor and then handed 1500 ticks to this function had no say in
    //     what happened inside them.
    const int deathsAtStart = partyDeathCount();
    for (;;) {
        if (partyDeathCount() != deathsAtStart) {
            outcome = "party_died";
            break;
        }
        if (partyBelowHpFloor()) {
            outcome = "party_too_weak";
            break;
        }
        if (actor->aiState == AIState::Dead || actor->aiState == AIState::Dying) {
            outcome = "killed";
            break;
        }
        if (actor->IsNotAlive()) {
            // Removed/Summoned/Disabled/Stoned - gone for a reason other than this attack's own
            // swings (see `Actor::IsNotAlive`'s own state list), not credited as a kill.
            outcome = "target_gone";
            break;
        }
        if (ticksElapsed >= maxTicks)
            break;  // tick_limit - still alive, still reachable, just out of budget

        int startingHp = actor->hp;
        // The engine aims at the mouse target or the CLOSEST actor within 5120, not at the one we named -
        // a shot that lands in another hostile is still a hit, not "out of reach".
        long otherHpBefore = 0;
        for (Actor &a : pActors) if (&a != actor && !a.IsNotAlive()) otherHpBefore += a.hp;
        bool connected = false, hitOther = false;
        for (int attempt = 0; attempt < kConnectAttempts && ticksElapsed < maxTicks && !connected &&
                              partyDeathCount() == deathsAtStart && !partyBelowHpFloor();
             attempt++) {
            // steward 2026-09-09: swing AT THE NAMED ACTOR. The attack key hands the target choice to the
            // renderer's own pick (`FindClosestActor` over the frustum-culled billboard list, nearest
            // along the screen-centre ray), which measured live picked actor #38 four attacks in a row
            // while the named pirate stood 42 units in front of the party - 6000 ticks, not one hit.
            // A player points at the monster; `_42ECB5_CharacterAttacksActor` reads that pointer first
            // and only falls back to the pick when nothing is pointed at. Same routine the key runs,
            // same turn-based gate `UIMSG_Attack`'s handler applies (Game.cpp), just with the pointer set.
            // a player does not loose arrows into the hillside - hold the shot until the target is in the clear
            // (a hovering dragon flies in and out of line of sight as it circles), the budget bounds the wait.
            if (distance3D(actor->pos, pParty->pos) - actor->radius > 407.2f && pParty->hasActiveCharacter() &&
                pParty->activeCharacter().inventory.entry(ITEM_SLOT_BOW) && pOutdoor &&
                !arrowLineClear(pParty->pos, actor->pos + Vec3f(0, 0, actor->height / 2.0f))) {
                game.tick(10);
                ticksElapsed += 10;
                if (ticksElapsed >= maxTicks)
                    break;
                continue;
            }
            swingAtActor(game, actorIndex);
            game.tick(10);
            ticksElapsed += 10;
            if (actor->hp < startingHp || actor->aiState == AIState::Dying || actor->aiState == AIState::Dead) {
                connected = true;
            } else {
                long otherHpNow = 0;
                for (Actor &a : pActors)
                    if (&a != actor && !a.IsNotAlive())
                        otherHpNow += a.hp;
                if (otherHpNow < otherHpBefore) {
                    hitOther = true;
                    break;
                }
            }
        }
        if (hitOther) {
            outcome = "hit_other";
            break;
        }
        if (!connected) {
            // In reach and still no hit means the swings MISSED (measured: 38 "out_of_reach" verdicts at 98-135
            // units, in turn-based mode where one swing per turn gets through). Keep swinging while the budget
            // lasts; only a target genuinely beyond reach gives up at once.
            float reachNow = distance3D(actor->pos, pParty->pos) - actor->radius;
            if (reachNow <= 407.2f && ticksElapsed < maxTicks) {
                outcome = "no_hit";
                continue;
            }
            outcome = reachNow <= 407.2f ? "no_hit" : "out_of_reach";
            break;
        }
        if (actor->aiState == AIState::Dead || actor->aiState == AIState::Dying) {
            outcome = "killed";
            break;
        }
        // Same turn-queue drain `execPressKey` already needs after a landed swing -
        // other AI-active actors act between this hit and the party's next turn.
        for (int attempt = 0; attempt < 100 && pParty->bTurnBasedModeOn && !pParty->hasActiveCharacter() &&
                               ticksElapsed < maxTicks;
             attempt++) {
            game.pressAndReleaseKey(PlatformKey::KEY_A);
            game.tick(10);
            ticksElapsed += 10;
        }
    }

    ctx.combatEnemy = previousEnemy;
    restoreRealTime();

    int partyHpAfter = pParty->hasActiveCharacter() ? pParty->activeCharacter().GetHealth() : partyHpBefore;
    int damageDealt = std::max(0, hpAtStart - actor->hp);

    g_lastAttack = AttackOutcome{true, resolved, outcome, damageDealt, partyHpBefore, partyHpAfter, ticksElapsed, maxTicks};

    *gapReason = fmt::format("attack '{}': outcome={} damage_dealt={} party_hp {}->{} ticks={}/{}",
                              resolved, outcome, damageDealt, partyHpBefore, partyHpAfter, ticksElapsed, maxTicks);
    if (outcome == "party_died") {
        *gapReason += fmt::format(" - the party was killed and the engine revived it on {} at ({:.0f},{:.0f},{:.0f})",
                                  currentMapDisplayName(), pParty->pos.x, pParty->pos.y, pParty->pos.z);
    } else if (outcome == "party_too_weak") {
        *gapReason += fmt::format(" - broke off at party hp {}/{} (at or below the {:.0f}% floor); rest or heal before swinging again",
                                  partyHpNow(), partyMaxHp(), kPartyHpFloorFraction * 100.0f);
    }
    MM_INFO("[ScenarioReplay] ATTACK_RESULT {}", *gapReason);  // outcome/ticks of every attack, in the log
    // A primitive EXECUTES, it does not choose - killed/out_of_reach/tick_limit/target_gone are all
    // valid, expected outcomes the agent decides what to do about next, never a scenario-replay GAP
    // the way an unresolved target above already is (same `execWalkToward` convention).
    return true;
}

// (epic #2): the nav verb the blind `press-key A` alone can't provide - closes
// distance to `ctx.combatEnemy` via real arrow-key movement (KEY_UP/KEY_LEFT/KEY_RIGHT, same as
// `execWalkTo`'s forward bursts and a real player's own turn/walk keys - see the format doc's
// do-verb table, tagged blind-replayable), rather than a fork-only teleport shortcut.
// found `press-key A`'s own real targeting (`stru_50C198.FindClosestActor`) can never connect
// with an actor this far out (beyond its own 5120 pick_depth, Actor.cpp:3892) - this verb is what
// makes that targeting radius achievable by ordinary movement instead of reimplementing it.
// steward 2026-09-11: closing on a hostile is a walk like any other. This used to be the one mover
// in the file outside the walker - a raw key hold with its own fine turns, its own descent guard and
// its own stall count - so every rule the walker learned (the dry run before a burst, slide-is-not-a-
// stall, the pad stop) had to be re-added here by hand or was missing (the couatls over the temple's
// pit walked the party into the void three runs of three). Now: the whole approach run dry first,
// then `walkTowards` at the actor's live position, one burst at a time.
bool execMoveToActor(EngineController &game, ReplayContext &ctx, std::string *gapReason) {
    g_moveToActorUnreachable = false;
    if (!ctx.combatEnemy) {
        *gapReason = "move-to-actor: no reachable hostile tracked - no hostile actor found in the loaded state (run encounter-enemy/setup spawn first, or check the save has a hostile at all).";
        return false;
    }
    // Comfortably inside real melee range (~407 units, own measurement) with margin to
    // spare, so a `press-key A` immediately after this verb reliably finds the tracked actor as the
    // real attack key's own closest-actor pick.
    constexpr float kMeleeRange = 300.0f;
    constexpr int kMaxBursts = 500;
    // An approach that stops closing on the actor is over (measured: a couatl hovering over the
    // temple's pit kept the party pushing at the trail's edge for 292 game minutes).
    constexpr int kMaxBurstsWithoutClosing = 12;
    const Actor &actor = *ctx.combatEnemy;
    auto distanceNow = [&]() { return (actor.pos - pParty->pos).length(); };
    // the range is measured to the actor's centre, so a big body can never be "within 300": a Garrote dragon
    // (radius 500) touching the party sits at 537 and was reported "538 units short" while pressed against it. Count the
    // two bodies' radii plus the same margin the fixed range always carried; small actors keep exactly 300.
    const float kReach = std::max(kMeleeRange, actor.radius + pParty->radius + kMeleeRange * 0.67f);

    // The whole approach run dry before a single real frame: a straight line, so the dry run IS
    // its outcome - a wererat on a ledge above the cove's pool, a couatl over the pit, anything the
    // line cannot reach costs nothing to refuse instead of 360 frames of pushing.
    if (float distance0 = distanceNow(); distance0 > kReach) {
        EngineMoveProbe approach = engineProbeMove(pParty->pos, actor.pos, distance0 - kReach * 0.5f);
        float after = (actor.pos - approach.position).length();
        if (approach.noFloor || approach.blocked || approach.airborne || approach.fallDamage > 0 || after > kReach) {
            *gapReason = fmt::format(
                "move-to-actor: no reachable hostile - the walk toward '{}' at ({:.0f},{:.0f},{:.0f}) ends {:.0f} units short{}{}.",
                actor.monsterInfo.name, actor.pos.x, actor.pos.y, actor.pos.z, after,
                approach.collidedWith ? " against " + describeCollision(approach.collidedWith) : "",
                approach.airborne || approach.fallDamage > 0 ? " (a drop on the way)" : "");
            g_moveToActorUnreachable = true;
            return false;
        }
    }

    float closestSoFar = distanceNow();
    int burstsWithoutClosing = 0;
    for (int burst = 0; burst < kMaxBursts; burst++) {
        Vec3f delta = actor.pos - pParty->pos;
        float distance = delta.length();
        if (distance <= kReach) {
            turnTowardsYaw(game, yawToGame(yawToward(pParty->pos, actor.pos)));  // the attack key picks from the view
            return true;
        }
        // water drowns a party without Water Walk from the first step, and a monster wades where the party cannot.
        if (playersParty() && uCurrentlyLoadedLevelType == LEVEL_OUTDOOR && !partyCanSurviveWater() && !partyIsDrowning()) {
            const Vec3f stand = pParty->pos + delta * ((distance - kReach) / distance);
            if (const float wet = wetUnitsAlong(pParty->pos, {stand}); wet > 0.0f) {
                *gapReason = fmt::format("move-to-actor: {:.0f} units of water lie between the party and '{}' at ({:.0f},{:.0f},{:.0f}) and the party "
                                         "would drown in it - not walking in. Shoot it or cast at it from here, or wait for it on dry ground.",
                                         wet, actor.monsterInfo.name, actor.pos.x, actor.pos.y, actor.pos.z);
                g_moveToActorUnreachable = true;
                return false;
            }
        }
        // Melee range is a 3D distance: an actor further above or below the party than that range
        // cannot be brought into it by any amount of walking on this floor (a couatl hovering over
        // the temple's pit, 500 units down). The range's own arithmetic, not a guess about geometry.
        if (std::abs(delta.z) > kMeleeRange) {
            *gapReason = fmt::format(
                "move-to-actor: no reachable hostile - '{}' is {:.0f} units {} the party at ({:.0f},{:.0f},{:.0f}); no walk on this floor closes that.",
                actor.monsterInfo.name, std::abs(delta.z), delta.z > 0 ? "above" : "below", actor.pos.x, actor.pos.y, actor.pos.z);
            g_moveToActorUnreachable = true;
            return false;
        }
        if (distance < closestSoFar - 1.0f) {
            closestSoFar = distance;
            burstsWithoutClosing = 0;
        } else if (++burstsWithoutClosing >= kMaxBurstsWithoutClosing) {
            *gapReason = fmt::format(
                "move-to-actor: no reachable hostile - the party cannot get nearer than {:.0f} units to '{}' at ({:.0f},{:.0f},{:.0f}) "
                "(no closer in {} bursts{}).",
                closestSoFar, actor.monsterInfo.name, actor.pos.x, actor.pos.y, actor.pos.z, kMaxBurstsWithoutClosing,
                g_lastNonEmptyCollision ? "; last contact " + describeCollision(g_lastNonEmptyCollision) : "");
            g_moveToActorUnreachable = true;
            return false;
        }
        if (g_traceBursts)
            MM_INFO("[ScenarioReplay] move-to-actor {}: party ({:.0f},{:.0f},{:.0f}) actor ({:.0f},{:.0f},{:.0f}) distance {:.0f} closest {:.0f}",
                         burst, pParty->pos.x, pParty->pos.y, pParty->pos.z, actor.pos.x, actor.pos.y, actor.pos.z, distance, closestSoFar);
        bool stalled = false;
        walkTowards(game, actor.pos, kReach, 1, &stalled);
        if (g_lastBurstRefused) {
            *gapReason = fmt::format("move-to-actor: a drop or no floor lies between the party and '{}' - not chasing it off a ledge",
                                     actor.monsterInfo.name);
            return false;
        }
        if (g_walkDeadlineHit) {
            *gapReason = fmt::format("move-to-actor: the walk's game-time budget ran out {:.0f} units from '{}'",
                                     distanceNow(), actor.monsterInfo.name);
            return false;
        }
    }
    *gapReason = fmt::format(
        "move-to-actor: no reachable hostile - could not close distance to '{}' (still {:.0f} units away) after {} bursts.",
        actor.monsterInfo.name, distanceNow(), kMaxBursts);
    return false;
}

// (epic D3): the one honest way ONTO another map through a house-gated entrance
// (a real dungeon/building door - `house_id != HOUSE_INVALID` in the door's own EVENT_MoveToMap,
// EvtInterpreter.cpp - `teleportThroughDoor` above explicitly SKIPS these: "a house-entry-popup
// transition is a different mechanism"). Fires the SAME production entrypoint a real interaction
// keypress does for an OBJECT_Face pick (`Game::onPressSpace` -> `engine->PickKeyboard` ->
// `DoInteractionWithTopmostZObject`'s own OBJECT_Face branch -> `eventProcessor(faceEventId, pid,
// 1)`, Indoor.cpp) - skipping only the screen-space raycast this text harness cannot aim at (the
// same "fork substitutes a direct call for the literal 3D action" idiom `execClickWorld` already
// uses for a house's own front door), never a hand-picked position/yaw the way `teleportThroughDoor`
// reads out of the event data and re-applies itself with `game.teleportTo`. For a house-gated door
// this ALWAYS opens `GUIWindow_IndoorEntryExit` and halts (EvtInterpreter's own
// `EVENT_MoveToMap` branch) - confirmed through the real "Yes" button the same way `click-ui
// confirm-yes` already does, never a second bespoke click path. The proximity gate is the engine's
// OWN keyboard-interaction-depth config value (`KeyboardInteractionDepth`, `Game::onPressSpace`'s
// own real distance bound - not a fork-invented radius), so this can never advertise a touch the
// engine's own real interact key would refuse.
// `attempts: N` (idol-run 2026-09-08): re-issue this same walk until it arrives, up to N times, stopping
// early the moment a whole attempt gains nothing. One call plans at most `kMaxLegsPerCall` legs of
// 500 units, which is deliberate - a shorter plan replans sooner against a world that has moved -
// and a MODEL simply re-issues the verb, round after round, which is how the party crosses an
// island. A scripted plan has no one to re-issue it: project data's own
// "cross to the north-east dock" is a single step over ~21000 units, and without this it reported
// its 14 legs and left the party 21041 units from the door it was supposed to reach next.
// Absent (every existing scenario and every direct-call test) this is 1, i.e. exactly today's
// behaviour.
bool execWalkRoute(EngineController &game, const ScenarioStep &step, std::string *gapReason,
                   ReplayContext *ctx) {
    int attempts = 1;
    if (auto it = step.fields.find("attempts"); it != step.fields.end())
        attempts = std::max(1, parseInt(it->second.c_str()));
    // idol-run 2026-09-09: ONE game-time budget per walk-route call, across all its attempts. Measured: a
    // per-attempt budget times six attempts cost 100 game minutes per model round (the exhaustion clock).
    WalkDeadlineScope deadline(kWalkGameMinutesPerCall);
    for (int attempt = 0; attempt < attempts; attempt++) {
        Vec3f before = pParty->pos;
        if (!execWalkRouteOnce(game, step, gapReason, ctx))
            return false;
        if (g_walkDeadlineHit || walkDeadlinePassed())
            return true;  // this call's 15 game minutes are spent - the outcome says so, the caller may re-issue
        if (g_lastWalkRoute.stoppedBecause == "arrived")
            return true;
        if (planarDistance(before, pParty->pos) < 60.0f)
            return true;  // that whole attempt gained nothing - report it rather than grind
    }
    return true;
}

// The stair up to a raised door, walked when the party already stands at its foot (the comment on
// the call in `execEnterDoor` below tells the temple story). Shared by `enter-door` and `go-to`'s
// own door approach. Returns the door-face distance afterwards - unchanged when nothing was climbed.
float climbEntranceStairIfNeeded(EngineController &game, const EntranceInfo &entrance, float dist, float maxDist) {
    if (dist <= maxDist || !entrance.stairRunFound || entrance.stairRun.size() < 2)
        return dist;
    float toFoot = planarDistance(pParty->pos, entrance.footPoint);
    if (toFoot > 1600.0f)
        return dist;
    std::vector<Vec3f> upward(entrance.stairRun.rbegin(), entrance.stairRun.rend());
    MM_INFO("[ScenarioReplay] door '{}': {:.0f} units to the door face but {:.0f} to the foot of its "
                 "stair - climbing {} step(s)", entrance.houseName, dist, toFoot, upward.size());
    // steward 2026-09-10: the climb is the last stretch of a `go-to` whose own walk budget the
    // approach may already have spent - then every `walkTowards` below quit on its first burst
    // (measured: "climbing 32 step(s)" and 0 units moved). The stair gets its own budget, sized to
    // the run (a few game minutes per step), never less than what is left.
    {
        Time fresh = pParty->GetPlayingTime() + Duration::fromMinutes(static_cast<int64_t>(2 * upward.size() + 10));
        if (fresh > g_walkDeadline)
            g_walkDeadline = fresh;
        g_walkDeadlineHit = false;
    }
    // steward 2026-09-10: a straight ramp is climbed in ONE continuous walk to its top (the run's
    // last point before the door face). Walking it point by point in short bursts lost the party
    // to the slope: each stop let the engine carry it back down (measured: 340 units lost between
    // two 75-unit steps), and the turn back to a point now below it walked it off the ramp's open
    // edge. The proven card step for this door was exactly one long `walk-toward` to the platform.
    // First to the foot itself. The approach arrives within its own tolerance of the foot point,
    // which beside a ramp can be on the ground next to it (measured: 122 units west of the temple
    // ramp's foot, at ground level) - and a straight walk to the top from there runs along the
    // ramp's side into the pyramid's base. A stair is climbed from its foot.
    {
        bool footStalled = false;
        walkTowards(game, entrance.footPoint, 40.0f, 30, &footStalled);
    }
    // The one continuous walk is for a STRAIGHT run. A run that bends (the pier out to The Windling
    // turns along the shore, 2900 units of it) has no straight line to its top that stays on it -
    // measured: the walk left the pier for the sea and the party drowned. Bent runs are walked point
    // by point below.
    bool runIsStraight = true;
    if (upward.size() >= 2) {
        const Vec3f &a = upward.front();
        const Vec3f &b = upward[upward.size() - 2];
        Vec2f dir{b.x - a.x, b.y - a.y};
        float len = dir.length();
        if (len > 1.0f) {
            dir = dir / len;
            for (const Vec3f &p : upward) {
                float lateral = std::abs((p.x - a.x) * dir.y - (p.y - a.y) * dir.x);
                if (lateral > 2.0f * pParty->radius) {
                    runIsStraight = false;
                    break;
                }
            }
        }
    }
    if (upward.size() >= 2 && runIsStraight) {
        const Vec3f &top = upward[upward.size() - 2];
        bool stalledUnused = false;
        walkTowards(game, top, 120.0f, 200, &stalledUnused);
        float nowDist = planarDistance(entrance.centroid, pParty->pos);
        MM_INFO("[ScenarioReplay]   stair: straight walk to the top ({:.0f},{:.0f},{:.0f}) ended at ({:.0f},{:.0f},{:.0f}), "
                     "{:.0f} from the door", top.x, top.y, top.z, pParty->pos.x, pParty->pos.y, pParty->pos.z, nowDist);
        if (nowDist <= maxDist || planarDistance(pParty->pos, top) <= 150.0f) {
            dist = nowDist;
            MM_INFO("[ScenarioReplay] door '{}': after the climb the door face is {:.0f} units away", entrance.houseName, dist);
            return dist;
        }
    }
    int stepNo = 0;
    // steward 2026-09-10: never walk BACK down the run. A burst overshoots a 75-unit step (a point
    // "short" only by its z on a slope), the next point is then behind and below the party, and
    // turning round to it walked the party clean off the ramp's edge (measured: step 3 of 32, off
    // the west side to the ground, every time). Skip to whichever run point is nearest ahead.
    for (size_t k = 0; k < upward.size(); k++) {
        size_t nearest = k;
        float bestD = planarDistance(pParty->pos, upward[k]);
        for (size_t m = k + 1; m < upward.size(); m++) {
            float d = planarDistance(pParty->pos, upward[m]);
            if (d < bestD) {
                bestD = d;
                nearest = m;
            }
        }
        if (nearest > k)
            k = nearest;
        const Vec3f &stepPoint = upward[k];
        bool climbStalled = false;
        bool reached = walkTowards(game, stepPoint, 80.0f, 4, &climbStalled);
        stepNo++;
        if (!reached || climbStalled || g_walkDeadlineHit)
            MM_INFO("[ScenarioReplay]   stair step {}/{} to ({:.0f},{:.0f},{:.0f}): {} at ({:.0f},{:.0f},{:.0f}){}{}",
                         stepNo, upward.size(), stepPoint.x, stepPoint.y, stepPoint.z, reached ? "reached" : "short",
                         pParty->pos.x, pParty->pos.y, pParty->pos.z, climbStalled ? " stalled" : "",
                         g_walkDeadlineHit ? " deadline" : "");
    }
    dist = planarDistance(entrance.centroid, pParty->pos);
    MM_INFO("[ScenarioReplay] door '{}': after the climb the door face is {:.0f} units away",
                 entrance.houseName, dist);
    return dist;
}

// (A1): the refusals of `enter-door`, shared with the situation card's per-door rows. The range
// refusal is only decisive when the party is NOT at the stair's foot (there `execEnterDoor` may climb first).
std::string enterDoorPreRefusal(const std::string &target, const EntranceInfo **outEntrance) {
    if (target.empty())
        return "enter-door step has no 'target' field.";
    if (current_screen_type != SCREEN_GAME)
        return "enter-door: you are not out in the world right now - leave the current "
               "screen first (click-ui leave-building, or press-key ESCAPE).";
    *outEntrance = resolveDoorEntranceEntry(target);
    if (!*outEntrance)
        return fmt::format("enter-door target '{}' doesn't resolve to a real door face carrying "
                           "EVENT_MoveToMap on the current map (a shop's own door is click-world's "
                           "job, not this one).", target);
    return {};
}

std::string enterDoorRangeRefusal(const std::string &target, float dist, float maxDist) {
    if (dist > maxDist)
        return fmt::format("enter-door '{}': you are standing {:.0f} units from the door face - "
                           "walk to it first (the engine's own interaction range here is {:.0f} units).",
                           target, dist, maxDist);
    return {};
}

bool execEnterDoor(EngineController &game, const ScenarioStep &step, std::string *gapReason) {
    auto it = step.fields.find("target");
    std::string target = it != step.fields.end() ? it->second : "";
    const EntranceInfo *entrance = nullptr;
    if (std::string refusal = enterDoorPreRefusal(target, &entrance); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }
    // Re-resolves through the SAME call `writeSituationJson`'s `affordances` row makes (not a
    // locally re-derived distance) - see `doorEntranceDistance`'s own comment above.
    float dist = 0;
    doorEntranceDistance(target, &dist);

    // Play mode (2026-09-06): same "must be standing at the door" precondition `execClickWorld`'s
    // own comment already established for a house's own front door - a real player cannot
    // trigger a dungeon door's transition from the other end of the map.
    float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());

    // CLIMB THE STAIR (idol-run 2026-09-08). A raised entrance is not out of reach - it is up a run of steps
    // this file has decoded since and never walked. `EntranceInfo::stairRun` holds the
    // real path from the door face down to its ground-level foot point (measured for the Abandoned
    // Temple: door at z=1984, three steps, foot point at z=704, `foot_point_body_fits: true`), and
    // `walk-to` has always aimed at the foot point while THIS check measures to the door face
    // 1280 units above it - so a party could stand perfectly at the bottom of the stair and be
    // told it was 1406 units away.
    //
    // That gap is why the temple's front door was written off as "unreachable on foot" in
    // September and routed around through a back door which, it turned out, could only ever be
    // reached by swimming. Walk the run instead: bottom to top, one short leg per step, and only
    // when the party is already at its foot.
    // ...and only from the stair's own foot, which is the same gate `execGoTo` already puts on this
    // call. `enter-door` is a within-`KeyboardInteractionDepth` verb - `go-to <map name>` is what
    // does the walking - but a stair run can be long: the Abandoned Temple's front ramp descends
    // 2325 units from its door, so without this gate `enter-door` walked a party standing 3000
    // units out all the way up the ramp and into the dungeon, which is what
    // `EnterDoorRefusesOutOfRange` catches (red on this branch since the stair-climb work landed,
    // 2026-09-10).
    if (planarDistance(pParty->pos, entrance->footPoint) <= 400.0f)
        dist = climbEntranceStairIfNeeded(game, *entrance, dist, maxDist);

    if (std::string refusal = enterDoorRangeRefusal(target, dist, maxDist); !refusal.empty()) {
        *gapReason = std::move(refusal);
        return false;
    }

    // On the GAME thread, never this one. A door whose `EVENT_MoveToMap` has no house/exit
    // picture behind it (every dungeon's own way OUT, e.g. the Abandoned Temple's) takes the
    // interpreter's direct-transition branch, which calls `GUIProgressBar::Initialize()` ->
    // `Draw()` -> `swapBuffers()`. Called from the control thread that is what a deadlock looks
    // like: the control thread waits inside `swapBuffers` for a frame, and the game thread waits
    // for the control thread to yield. Measured live with a process sample - both threads parked
    // in `EngineControlComponent::swapBuffers`, the party unable to leave the temple, ever. The
    // way IN never hit it (a house-gated door opens a confirm window and returns without drawing),
    // which is why this survived until a quest needed the way back. Same `runGameRoutine` idiom
    // `execHouseNpc` already uses for the same reason.
    MapId mapBefore = engine->_currentLoadedMapId;
    game.runGameRoutine([&] { runEvent(EvtContext(EVT_SOURCE_MAP, entrance->eventId)); });
    game.tick(2);

    // A direct transition (no confirm window) only SCHEDULES the map change - `uGameState` goes to
    // GAME_STATE_CHANGE_LOCATION and the game loop does the actual load on a later frame. Returning
    // before that lands leaves the world half-built, and the very next thing this harness does is
    // render a checkpoint screenshot, which asserts inside `Engine::drawWorld` (measured live).
    // Wait for the engine's own settled state, bounded.
    for (int spun = 0; spun < 200 && uGameState != GAME_STATE_PLAYING; spun++)
        game.tick(1);
    if (engine->_currentLoadedMapId != mapBefore)
        game.tick(2);  // let the new map's own first frames run before anything reads it

    // `EvtInterpreter`'s own EVENT_MoveToMap branch always opens this confirm window for a
    // house-gated door (see this function's own header comment) - clicking its real "Yes" button
    // is what actually fires `Transition_StopSound_Autosave`/the map load, exactly the way a human
    // player confirms the "Enter the Abandoned Temple" prompt.
    answerLeaveWindow(game);  // a way out's window has no house behind it, and its Yes button is not clicked by position
    if (engine->_currentLoadedMapId != mapBefore)
        game.tick(2);  // the new map's own first frames run its arrival events, such as the ending's certificate
    if (current_screen_type == SCREEN_INPUT_BLV && pBtn_YES) {
        Pointi center = pBtn_YES->rect.center();
        game.pressAndReleaseButton(BUTTON_LEFT, center.x, center.y);
        game.tick(10);
    }

    // A primitive EXECUTES, it does not choose (the same `execWalkToward`/`execClickWorld`
    // convention) - the engine's own resulting map/screen is on the NEXT situation card's own
    // `map`/`screen` fields (writeSituationJson), and the `location` checkpoint fact reads the
    // identical `pMapTable->pInfos[engine->_currentLoadedMapId].name` a headless assertion needs -
    // this never asserts the transition succeeded.
    return true;
}

// (E4): a map-edge foot-travel crossing, the edge-transition sibling of `execEnterDoor`
// above. `go-to`'s own approach walk (`resolveGoToGoal`'s "edge" goal kind) only gets the party
// within its usual approach tolerance of the boundary - real edge terrain right at
// `maxPartyAxisDistance` is not guaranteed walkable ground (a cliff, water, a decoration), so the
// final push past the bound is a direct teleport, exactly the way `execEnterDoor`'s stair climb
// ends with a direct map transition rather than clipping through geometry. That teleport is what a
// real walked step across the line would do too: `ODM_UpdateUserInputAndOther` (`Outdoor.cpp`)
// treats "past `maxPartyAxisDistance`" identically regardless of how the party got there.
bool execCrossFootTravelEdge(EngineController &game, int edgeDirection, MapId expectedDestination, std::string *gapReason) {
    constexpr float pastEdge = maxPartyAxisDistance + 1000.0f;
    Vec3f crossPos;
    switch (edgeDirection) {
        case 0: crossPos = Vec3f(0, pastEdge, 0); break;   // north
        case 1: crossPos = Vec3f(0, -pastEdge, 0); break;  // south
        case 2: crossPos = Vec3f(pastEdge, 0, 0); break;   // east
        case 3: crossPos = Vec3f(-pastEdge, 0, 0); break;  // west
        default:
            *gapReason = fmt::format("cross-edge: invalid edge direction {}.", edgeDirection);
            return false;
    }

    MapId mapBefore = engine->_currentLoadedMapId;
    game.teleportTo(mapBefore, crossPos, 0);
    game.tick(3);

    if (!pDialogueWindow || pDialogueWindow->eWindowType != WINDOW_TRAVEL) {
        *gapReason = "cross-edge: no travel dialogue offered past the edge (getTravelDestination "
                     "returned MAP_INVALID here).";
        return false;
    }

    engine->_messageQueue->addMessageCurrentFrame(UIMSG_OnTravelByFoot, 0, 0);
    for (int spun = 0; spun < 200 && engine->_currentLoadedMapId == mapBefore; spun++)
        game.tick(1);

    if (engine->_currentLoadedMapId != expectedDestination) {
        *gapReason = fmt::format("cross-edge: confirming travel landed on '{}', not the expected destination.",
                                 pMapTable->pInfos[engine->_currentLoadedMapId].name);
        return false;
    }

    for (int spun = 0; spun < 200 && uGameState != GAME_STATE_PLAYING; spun++)
        game.tick(1);
    if (uGameState != GAME_STATE_PLAYING) {
        *gapReason = "cross-edge: uGameState did not reach GAME_STATE_PLAYING within 200 ticks after map transition.";
        return false;
    }
    game.tick(2);  // let the new map's own first frames run before anything reads it

    return true;
}

std::string currentMapDisplayName() {
    return pMapTable->pInfos[engine->_currentLoadedMapId].name;
}

bool isMapDisplayName(const std::string &name) {
    if (name.empty())
        return false;
    for (MapId id : pMapTable->pInfos.indices())
        if (!pMapTable->pInfos[id].name.empty() && ascii::noCaseEquals(pMapTable->pInfos[id].name, name))
            return true;
    return false;
}

// "chest 19" / "chest #19" / `chest_id: 19` -> 19; -1 when the target is not a chest.
int parseChestTarget(const ScenarioStep &step, const std::string &target) {
    if (auto it = step.fields.find("chest_id"); it != step.fields.end() && !it->second.empty())
        return parseInt(it->second.c_str());
    std::string lower = ascii::toLower(target);
    if (!lower.starts_with("chest"))
        return -1;
    size_t i = 5;
    while (i < lower.size() && !(lower[i] >= '0' && lower[i] <= '9'))
        i++;
    return i < lower.size() ? parseInt(lower.c_str() + i) : -1;
}

// "event 25" / "face 25" / `event: 25` -> 25; 0 when the target is not a pressable face.
int parseFaceEventTarget(const ScenarioStep &step, const std::string &target) {
    if (auto it = step.fields.find("event"); it != step.fields.end() && !it->second.empty())
        return parseInt(it->second.c_str());
    std::string lower = ascii::toLower(target);
    if (!lower.starts_with("event") && !lower.starts_with("face"))
        return 0;
    size_t i = 0;
    while (i < lower.size() && !(lower[i] >= '0' && lower[i] <= '9'))
        i++;
    return i < lower.size() ? parseInt(lower.c_str() + i) : 0;
}

// The nearest face on the current map carrying `eventId` - the same "nearest face carrying it"
// `execInteractFace` fires.
bool faceCentroidForEventId(int eventId, Vec3f *out, Vec3f *normal) {
    float best = 1e30f;
    bool found = false;
    auto consider = [&](const BLVFace &f) {
        if (static_cast<int>(f.eventId) != eventId)
            return;
        Vec3f c = f.boundingBox.center();
        float d = planarDistance(c, pParty->pos);
        if (d < best) {
            best = d;
            *out = c;
            if (normal)
                *normal = f.facePlane.normal;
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
    return found;
}

// What a name means on the CURRENT map. Resolved afresh every iteration of the loop, because a pad
// ride or a door changes the map under the party's feet and the same name means something else
// there ("Dagger Wound Island" is the way out while inside the temple, and "here" once outside).
// A name no map, house, NPC or monster of the game carries is a mistyped one, and leaving a dungeon to look for it helps nobody.
// A numbered target, "chest 19" or "event 11", is the outdoor map's own.
static bool goToTargetNamedInTheGame(const std::string &target) {
    const bool numbered = std::ranges::any_of(target, [](char c) { return c >= '0' && c <= '9'; });
    const bool house = std::ranges::any_of(houseTable.indices(), [&](HouseId id) { return ascii::noCaseEquals(houseTable[id].name, target); });
    const bool npc = std::ranges::any_of(pNPCStats->pNPCData, [&](const NPCData &data) { return ascii::noCaseEquals(data.name, target); });
    if (numbered || isMapDisplayName(target) || house || npc)
        return true;
    return std::ranges::any_of(pMonsterStats->infos, [&](const MonsterInfo &monster) { return ascii::noCaseEquals(monster.internalName, target); });
}

std::string goToUnresolvedRefusal(const ScenarioStep &step) {
    if (g_publicView) {
        auto target = step.fields.find("target");
        const int eventId = parseFaceEventTarget(step, target != step.fields.end() ? target->second : "");
        if (eventId && !eventInPublicView(eventId))
            return fmt::format("go-to event: {}.", kUnseenTargetRefusal);
    }
    GoToGoal goal;
    std::string why;
    if (resolveGoToGoal(step, &goal, &why))
        return {};
    auto it = step.fields.find("target");
    const std::string target = it != step.fields.end() ? it->second : "";
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && goToTargetNamedInTheGame(target))
        return {};  // the walk heads out of the dungeon first, the name is the outdoor map's
    return fmt::format("go-to '{}': unresolved - '{}' is not a place on {}: {}", target, target, currentMapDisplayName(), why);
}

bool resolveGoToGoal(const ScenarioStep &step, GoToGoal *g, std::string *why) {
    *g = GoToGoal{};
    auto it = step.fields.find("target");
    std::string target = it != step.fields.end() ? it->second : "";
    bool haveXy = step.fields.count("x") && step.fields.count("y");
    if (auto r = step.fields.find("reach"); r != step.fields.end())
        g->tolerance = static_cast<float>(parseDouble(r->second.c_str()));

    // 1. Here already: the target names the map the party is standing on.
    if (ascii::noCaseEquals(target, currentMapDisplayName())) {
        g->kind = "map";
        g->resolved = target;
        g->point = pParty->pos;
        g->tolerance = 1e30f;
        return true;
    }
    // 2. A door - a house, a dungeon entrance, a dungeon's own way out - by its name, or by the map
    //    it leads to. A map name means "be on that map": the door is gone through, not just reached.
    if (!target.empty() && !ascii::noCaseEquals(target, "xy")) {
        bool targetIsMap = isMapDisplayName(target);

        const EntranceInfo *bestEntrance = nullptr;
        float best = 1e30f;

        // prefer exact matches over substring matches. Two-pass search:
        // Pass 1: exact matches on house name
        // Pass 2: substring matches (only if no exact match found)
        bool foundExactMatch = false;
        for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr)) {
            bool byNameExact = ascii::noCaseEquals(target, e.houseName);
            bool byDest = targetIsMap && ascii::noCaseEquals(moveToMapDestNameForEventId(e.eventId), target);
            if (!byNameExact && !byDest)
                continue;
            foundExactMatch = foundExactMatch || byNameExact;
            // Which of several matching doors: one the party-seeded flood can reach first (a pad ride
            // can still get to the others - the walk itself decides that), then the nearest.
            float score = planarDistance(e.footPoint, pParty->pos);
            if (e.reachabilityComputed && !e.reachableOnFoot)
                score += 1e6f;
            if (score < best) {
                best = score;
                bestEntrance = &e;
            }
        }

        // substring fallback pass - only if no exact match was found
        if (!bestEntrance && !foundExactMatch) {
            for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr)) {
                bool byNameSubstring = target.find(e.houseName) != std::string::npos;
                bool byDest = targetIsMap && ascii::noCaseEquals(moveToMapDestNameForEventId(e.eventId), target);
                if (!byNameSubstring && !byDest)
                    continue;
                // Which of several matching doors: one the party-seeded flood can reach first, then nearest.
                float score = planarDistance(e.footPoint, pParty->pos);
                if (e.reachabilityComputed && !e.reachableOnFoot)
                    score += 1e6f;
                if (score < best) {
                    best = score;
                    bestEntrance = &e;
                }
            }
        }
        if (bestEntrance) {
            g->kind = targetIsMap ? "map" : "door";
            g->resolved = bestEntrance->houseName;
            g->entrance = std::make_shared<const EntranceInfo>(*bestEntrance);
            g->point = bestEntrance->footPoint;
            g->enter = targetIsMap;
            return true;
        }

        // (E4) — corpus regression fix (QA): the edge check used to run BEFORE
        // this door search, on the theory that `footTravelEdgeDirectionTo` "only answers for the
        // specific MM8 outdoor grid this ticket added, so it returns -1 ... for every other
        // from/to pair" — true, but that pair only needs to be the SAME map name this ticket's own
        // wiki-sourced adjacency table already covers (many pairs, not just Alvar/Garrote
        // Gorge/Murmurwoods) for a card's `go-to` to a REAL door/caravan/ship destination to get
        // silently hijacked onto the edge route instead, landing on the wrong spot entirely
        // (measured: 15/21 PROVEN corpus cards broke, one 24426 units from its own target chest).
        // A door/caravan connection - the thing an existing PROVEN card was already relying on -
        // must always win over a merely-possible edge crossing, so the edge is now only tried once
        // the door search above has already come up empty, same precedence every other target
        // kind in this function already uses (door beats every later fallback).
        if (targetIsMap) {
            MapId destMapId = MAP_INVALID;
            for (MapId id : pMapTable->pInfos.indices()) {
                if (ascii::noCaseEquals(pMapTable->pInfos[id].name, target)) {
                    destMapId = id;
                    break;
                }
            }
            int edgeDirection = destMapId != MAP_INVALID
                ? OutdoorLocation::footTravelEdgeDirectionTo(engine->_currentLoadedMapId, destMapId)
                : -1;
            if (edgeDirection >= 0) {
                // Approach point keeps the party's own current position on the axis PARALLEL to
                // the edge, and only pushes the PERPENDICULAR axis to just inside the boundary -
                // real edge terrain right at `maxPartyAxisDistance` is not guaranteed walkable
                // (`execCrossFootTravelEdge` does the final teleport past it once arrived), so
                // this only asks the walker for a roughly-straight-line approach, not a landing on
                // an exact point.
                Vec3f approach = pParty->pos;
                constexpr float margin = 300.0f;
                switch (edgeDirection) {
                    case 0: approach.y = maxPartyAxisDistance - margin; break;   // north
                    case 1: approach.y = -(maxPartyAxisDistance - margin); break; // south
                    case 2: approach.x = maxPartyAxisDistance - margin; break;   // east
                    case 3: approach.x = -(maxPartyAxisDistance - margin); break; // west
                }
                // the straight-line approach point above is only a goal if the party can
                // actually stand there. Alvar's south start (comp 0) aims at (-22228,-22200), a ridge
                // top (floorZ 2995) in another component, so the route climbs the hill beside it and
                // slides back forever. Cells the flood from the party's own position never reached
                // are no goal: take the reachable cell nearest the edge instead (then nearest the
                // straight-line point along it). A reachable approach point is left untouched, so
                // every crossing that already worked keeps its exact pose.
                // of the reachable cells the crossing takes, the one the fewest flood steps from the party is the goal.
                // A cell as near the edge line can lie a map away, on Alvar's west edge a ridge top in the south-west corner.
                // The quest cards were proven against the cell the comparison ends on when it measures from the cell it took last,
                // so every party but the player's own keeps that cell.
                constexpr float kCrossingBand = 500.0f;  // the edge goal's own tolerance
                const bool provenPick = !playersParty();
                // a point the mesh reaches only over terrain the engine does not climb is no goal either. From Alvar's
                // southern hills the straight point lies behind such a hill, and the walk stood on its top for a call at a time.
                auto walkable = [](const Vec3f &to) {
                    const navmesh::Path way = navmesh::findPath(pParty->pos, to);
                    return way.found && way.steepClimbs == 0;
                };
                std::vector<int> parent;
                ReachabilityGrid grid = computeReachabilityGrid(pParty->pos, &parent);
                if (!grid.seen[grid.index(approach.x, approach.y)] || (!provenPick && !walkable(approach))) {
                    const Vec3f straight = approach;
                    int n = 2 * grid.span + 1;
                    struct Cell {
                        float perp;
                        int steps;
                        float along;
                        Vec3f at;
                    };
                    std::vector<Cell> cells;
                    float bestPerp = 1e30f, bestAlong = 1e30f;
                    for (int i = 0; i < n; i++) {
                        for (int j = 0; j < n; j++) {
                            if (!grid.seen[i * n + j])
                                continue;
                            float cx = grid.mid.x + (i - grid.span) * grid.cell;
                            float cy = grid.mid.y + (j - grid.span) * grid.cell;
                            if (std::abs(cx) > maxPartyAxisDistance || std::abs(cy) > maxPartyAxisDistance)
                                continue;
                            bool eastWest = edgeDirection >= 2;
                            const Vec3f &from = provenPick ? approach : straight;
                            float perp = std::abs((eastWest ? cx : cy) - (eastWest ? from.x : from.y));
                            float along = std::abs((eastWest ? cy : cx) - (eastWest ? from.y : from.x));
                            if (provenPick) {
                                if (perp < bestPerp || (perp == bestPerp && along < bestAlong)) {
                                    bestPerp = perp;
                                    bestAlong = along;
                                    approach = Vec3f(cx, cy, grid.height[i * n + j]);
                                }
                                continue;
                            }
                            int steps = std::numeric_limits<int>::max();
                            if (perp <= kCrossingBand) {
                                steps = 0;
                                for (int cell = i * n + j; parent[cell] >= 0; cell = parent[cell])
                                    steps++;
                                perp = 0;  // every cell of the band crosses, so the flood steps decide among them
                            }
                            cells.push_back({perp, steps, along, Vec3f(cx, cy, grid.height[i * n + j])});
                        }
                    }
                    std::ranges::stable_sort(cells, [](const Cell &a, const Cell &b) {
                        return std::tie(a.perp, a.steps, a.along) < std::tie(b.perp, b.steps, b.along);
                    });
                    if (!cells.empty()) {
                        constexpr size_t kCellsTried = 12;
                        const auto tried = cells.begin() + std::min(cells.size(), kCellsTried);
                        const auto pick = std::find_if(cells.begin(), tried, [&](const Cell &cell) { return walkable(cell.at); });
                        approach = (pick != tried ? *pick : cells.front()).at;
                    }
                    MM_INFO("[ScenarioReplay] go-to '{}': edge approach point unreachable from the party, using reachable cell ({:.0f},{:.0f},{:.0f})",
                                 target, approach.x, approach.y, approach.z);
                }
                g->kind = "edge";
                g->resolved = target;
                g->point = approach;
                g->edgeDirection = edgeDirection;
                g->tolerance = 500.0f;
                return true;
            }
            *why = fmt::format("no door on {} leads to '{}'", currentMapDisplayName(), target);
            return false;
        }
    }
    // 3a. A dead body, by actor index ("body 0") - where a hunt's kill ends up depends on how long the walk
    //     before it took, so a card cannot hard-code the xy it loots at. `loot-actor` range is 512 u; stop inside 300.
    if (std::string lower = ascii::toLower(target); lower.starts_with("body ")) {
        int id = parseInt(lower.c_str() + 5);
        if (id < 0 || static_cast<size_t>(id) >= pActors.size() || pActors[id].aiState != Dead) {
            *why = fmt::format("body {} is not a dead actor on this map ({})", id, currentMapDisplayName());
            return false;
        }
        g->kind = "point";
        g->resolved = fmt::format("body {}", id);
        g->point = pActors[id].pos;
        g->tolerance = 300.0f;
        return true;
    }
    // 3. A chest, by id - aimed at the spot next to it a party can stand in.
    if (int chestId = parseChestTarget(step, target); chestId >= 0) {
        // a chest slot keeps the position another map gave it when this map's own faces do not place it, so
        // `go-to chest 3` inside the Abandoned Pirate Keep aimed at Regna's chest 3 outdoors. The chest is where the face that
        // opens it is; a slot no face on this map opens is not a chest here.
        const std::optional<ChestFaceEntry> face =
            chestId < static_cast<int>(vChests.size()) ? resolveChestFaceEntry(chestId) : std::optional<ChestFaceEntry>();
        if (!face) {
            *why = fmt::format("chest {} is not on this map ({})", chestId, currentMapDisplayName());
            return false;
        }
        g->kind = "chest";
        g->chestId = chestId;
        g->resolved = fmt::format("chest {}", chestId);
        // The chest's own place (the middle of its faces) stays the aim where the map gives one - the Church of Eep's chest 1 is
        // reached that way and not from one face's own middle; the face is the aim only for a chest the map gives no place.
        g->point = standingSpotNear(placedChestPosition(chestId) ? *placedChestPosition(chestId) : face->position);
        g->tolerance = 120.0f;
        return true;
    }
    // 4. A pressable face (button, plate, handle), by its event id, or by the label the situation lists it under.
    int faceEvent = parseFaceEventTarget(step, target);
    if (faceEvent <= 0) {
        const std::vector<int> named = listedEventsNamed(target);
        if (named.size() > 1) {
            std::string events;
            for (int ev : named)
                events += fmt::format("{}{}", events.empty() ? "" : ", ", ev);
            *why = fmt::format("'{}' is the label of {} faces here (events {}) - go-to 'event N' names one", target, named.size(), events);
            return false;
        }
        faceEvent = named.empty() ? 0 : named[0];
    }
    if (faceEvent > 0) {
        const int ev = faceEvent;
        Vec3f c, n;
        if (!faceCentroidForEventId(ev, &c, &n)) {
            *why = fmt::format("no face on {} carries event {}", currentMapDisplayName(), ev);
            return false;
        }
        g->kind = "face";
        g->faceEventId = ev;
        g->resolved = fmt::format("event {}", ev);
        g->point = standingSpotNear(c, &n);
        g->tolerance = 120.0f;
        return true;
    }
    // 5. A pad, an actor, a place, a bare x/y - the walk verbs' own resolver. A pad means "take it":
    //    the goal is where the pad LANDS, so the route planner rides it on the way.
    std::string gap;
    if (resolveWalkTowardTarget(step, &g->point, &g->resolved, &gap)) {
        g->isPad = targetIsTeleporterPad(g->resolved);
        g->kind = g->isPad ? "pad" : (haveXy ? "point" : "place");
        g->zGiven = haveXy && !g->isPad && step.fields.count("z");
        if (g->isPad) {
            int padId = parseInt(g->resolved.c_str() + g->resolved.find_last_of(' ') + 1);
            for (const PadLink &link : padLinks()) {
                if (link.eventId != padId)
                    continue;
                if (!link.open) {
                    *why = fmt::format("teleporter pad {} is closed to this party (gate: {})", padId, link.gate);
                    return false;
                }
                g->point = link.landing;
                g->tolerance = 600.0f;
            }
        }
        return true;
    }
    *why = gap;
    return false;
}

bool goToArrived(const GoToGoal &g, float *dist) {
    float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
    if (g.kind == "map" && !g.entrance) {
        *dist = 0;
        return true;
    }
    if (g.entrance) {
        // steward 2026-09-10: the nearest point of the door FACE, the same measure
        // `doorEntranceDistance` and `enter-door` use. A door face is metres across and can be
        // steeply set - Smuggler's Cove's centroid sits on a cliff 532 units from the closest
        // walkable ground while the same face reaches the beach 39 units away - so measuring to the
        // centroid refused an arrival the engine's own interact key would accept.
        // for the player's party the measure `click-world` and `enter-door` refuse by, so an arrival is a door in reach.
        auto doorDistance = [](const EntranceInfo &e) {
            return playersParty() ? reachToEntranceFace(e) : planarDistance(nearestPointOnEntranceFace(e, pParty->pos), pParty->pos);
        };
        *dist = doorDistance(*g.entrance);
        // steward 2026-09-11: a house is entered by ANY of its doors. The resolved row is the one that
        // looked best from where the walk started; a ship has several door faces and the gangway leads
        // to one of them (measured: The Windling, the party 377 units from the near face and the
        // go-to reporting 1384 to the far one, forty iterations of walking into the sea).
        for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr)) {
            if (e.houseName != g.entrance->houseName)
                continue;
            *dist = std::min(*dist, doorDistance(e));
        }
        return *dist <= maxDist;
    }
    if (g.chestId >= 0) {
        if (!chestEntranceDistance(g.chestId, dist))
            *dist = distance3D(pParty->pos, g.point);
        return *dist <= maxDist;
    }
    if (g.faceEventId > 0) {
        Vec3f c;
        // steward 2026-09-10: the same 3D distance `execInteractFace` checks (a wall button sits 128
        // above the floor: planar 498 read as arrived while 3D 517 refused the press), plus a
        // 32-unit margin so arrival always lands inside the press range.
        *dist = faceCentroidForEventId(g.faceEventId, &c) ? distance3D(c, pParty->pos) + 32.0f
                                                          : distance3D(pParty->pos, g.point);
        return *dist <= maxDist;
    }
    *dist = planarDistance(pParty->pos, g.point);
    // standing on a door's own face is riding it (a lift car), and the ride moves the party's z and can wall-slide it a
    // few hundred units sideways: D14's door-6 car read 145 u "arrived" on the default lane but 207 u (after a +y slide) on the
    // survivable one, so the leg walked on, rode to the shaft bottom and re-stepped onto plate face 1011 (ev16 toggles the car
    // up empty). While riding, the leg ends z-agnostic and with a doubled planar tolerance; the ride, not the walk, goes on.
    // Only a door that is moving right now (OPENING/CLOSING) counts: a settled door's face is ordinary floor for every other leg.
    if (*dist <= 2.0f * g.tolerance && partyRidesMovingCar())
        return true;
    // a point on a ledge ~250 above the floor the route ends on is not reached by standing under it (census
    // R4-d05-00 / R4-out01-08 reported "arrived" 58-79 units away, a floor below): the call goes on to say it is stuck.
    constexpr float kSameFloorDz = 200.0f;
    if (g.zGiven && std::fabs(pParty->pos.z - g.point.z) > kSameFloorDz)
        return false;
    return *dist <= g.tolerance;
}

// The one hostile that a walk cannot ignore: within the same 250 units the walk verbs' own
// `actor-hostile-in-range` interruption uses (a distant hostile stops nothing).
int hostileIndexWithin(float radius) {
    int best = -1;
    float bestDist = radius;
    for (size_t i = 0; i < pActors.size(); i++) {
        Actor &actor = pActors[i];
        // `hp <= 0` too - a corpse whose aiState has not yet reached Dying/Dead was counted
        // as "in the way" (chain seg 5: `'Triton A' #57 (hp 0)`). survivable lane ONLY - on the
        // default lane that same corpse still blocks the walk until the walker attacks it (chain B seg 5,
        // `'Triton C' #56`: skipping it stalled the D4->D6 bridge's first go-to at step 1).
        bool skipCorpse = pParty->survivableHp > 0 && actor.hp <= 0;
        if (actor.IsNotAlive() || skipCorpse || actor.monsterId == MONSTER_INVALID)
            continue;
        if (actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY)
            continue;
        float d = (actor.pos - pParty->pos).length();
        if (d <= bestDist) {
            bestDist = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

// Why a goal on another island cannot be reached right now: the pads that would take the party
// there and what shuts them - the model's cue to go and satisfy the gate, not to walk harder.
std::string closedPadsExplanation(const Vec3f &goal) {
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR)
        return "";
    int goalComp = componentAt(goal);
    int hereComp = componentAt(pParty->pos);
    if (goalComp < 0 || hereComp < 0 || goalComp == hereComp)
        return "";
    std::string closed;
    for (const PadLink &link : padLinks()) {
        if (link.open)
            continue;
        closed += fmt::format("{}teleporter pad {} is closed (gate: {})", closed.empty() ? "" : "; ",
                              link.eventId, link.gate);
    }
    if (closed.empty())
        return "the destination is on another island and no chain of open teleporter pads joins it to this one";
    return "the destination is on another island; " + closed;
}

// steward 2026-09-09: the engine's own facts about the ground around the party, for a stall that
// no collision explains - the 3x3 tiles (name, dtile flags, water/shore), one collision-pass probe
// per compass direction, and one REAL tick of walking each way (`ODM_ProcessPartyActions` adds the
// water/shore/slope gates on top of the collision pass). Read in the `go-to` stuck reason and the
// leg cutoff's own log line.
std::string describeGroundAround(EngineController &game) {
    if (uCurrentlyLoadedLevelType != LEVEL_OUTDOOR || !pOutdoor)
        return "";
    // The engine's own tile facts around the party - what its movement gate reads.
    std::string tiles;
    Pointi here = worldToGrid(pParty->pos);
    tiles += fmt::format("grid({},{}) water_damage={} on_water={}", here.x, here.y,
                         (pParty->uFlags & PARTY_FLAG_WATER_DAMAGE) ? "yes" : "no",
                         (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER) ? "yes" : "no");
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            Pointi grid{here.x + dx, here.y + dy};
            int tileId = pOutdoor->pTerrain.tileIdByGrid(grid);
            const TileData &desc = pTileTable->tile(tileId);
            tiles += fmt::format(" [{:+d},{:+d}]=tile{}'{}'/{:#x}{}{}", dx, dy, tileId, desc.textureName,
                                 static_cast<unsigned>(static_cast<TileFlags::underlying_type>(desc.flags)),
                                 pOutdoor->pTerrain.isWaterByGrid(grid) ? "/water" : "",
                                 pOutdoor->pTerrain.isWaterOrShoreByGrid(grid) && !pOutdoor->pTerrain.isWaterByGrid(grid) ? "/shore" : "");
        }
    }
    // ...and what the engine's own movement does from here: one probe per compass
    // direction, 100 units, the position it ends at and what it hit.
    static constexpr const char *kDirNames[4] = {"E", "N", "W", "S"};
    static constexpr float kDirVecs[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    for (int k = 0; k < 4; k++) {
        Vec3f to{pParty->pos.x + kDirVecs[k][0] * 100.0f, pParty->pos.y + kDirVecs[k][1] * 100.0f, pParty->pos.z};
        EngineMoveProbe probe = engineProbeMove(pParty->pos, to, 100.0f);
        tiles += fmt::format(" probe{}: moved {:.0f} to ({:.0f},{:.0f},{:.0f}){}{}", kDirNames[k],
                             planarDistance(pParty->pos, probe.position), probe.position.x, probe.position.y,
                             probe.position.z, probe.blocked ? " BLOCKED" : "",
                             probe.collidedWith ? " by " + describeCollision(probe.collidedWith) : "");
        tiles += fmt::format("{}", pOutdoor->pTerrain.isSlopeTooHighByPos(Vec3f{to.x, to.y, 0.0f}) ? " steep" : "");
    }
    // ...and one REAL tick of walking each way (the probe above is the collision pass alone;
    // `ODM_ProcessPartyActions` adds the water/shore gate on top of it).
    for (int k = 0; k < 4; k++) {
        Vec3f before = pParty->pos;
        Vec3f aim{before.x + kDirVecs[k][0] * 300.0f, before.y + kDirVecs[k][1] * 300.0f, before.z};
        turnTowardsYaw(game, yawToGame(yawToward(before, aim)));
        walkForward(game, 1);
        Pointi gridBefore = worldToGrid(before);
        Pointi gridAfter = worldToGrid(pParty->pos);
        tiles += fmt::format(" step{}: ({:+.0f},{:+.0f}) grid({},{})->({},{}) water_damage={} floor_face={}",
                             kDirNames[k], pParty->pos.x - before.x, pParty->pos.y - before.y, gridBefore.x,
                             gridBefore.y, gridAfter.x, gridAfter.y,
                             (pParty->uFlags & PARTY_FLAG_WATER_DAMAGE) ? "yes" : "no", pParty->floor_face_id);
    }
    return "; terrain: " + tiles;
}

static std::optional<Vec3f> g_hitStopPos;  // where the last go-to stopped on a hit, cleared by any other ending

/**
 * lava takes a tenth of every member's full hit points at the first step onto it and once a second after
 * that, so a party can count the burns of a way before it walks it.
 *
 * @param to                            Where the walk is going, on this map.
 * @param name                          The goal's name, for the answer.
 * @return                              Why the player's party should not walk there as it is, empty when the planned
 *                                      way holds no lava or every member who can act outlasts its burns.
 */
static std::string lavaOnTheWayRefusal(const Vec3f &to, const std::string &name) {
    constexpr float kLavaUnitsPerBurn = 550.0f;  // a go-to covers 550 to 610 units between two burns (measured, Prison of the Lord of Water)
    const navmesh::Path path = navmesh::findPath(pParty->pos, to);
    float lava = 0;
    Vec3f at = pParty->pos;
    for (const Vec3f &point : path.points) {
        const float length = distance3D(at, point);
        const int samples = std::max(1, static_cast<int>(length / 40.0f));
        for (int i = 0; i < samples; i++)
            if (navmesh::pointIsLava(at + (point - at) * ((i + 0.5f) / samples)))
                lava += length / samples;
        at = point;
    }
    if (lava <= 0)
        return {};
    const int burns = 1 + static_cast<int>(lava / kLavaUnitsPerBurn);
    const Character *weakest = nullptr;
    int weakestTakes = 0;
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &member = pParty->pCharacters[i];
        if (!member.CanAct())
            continue;
        const int takes = (member.GetHealth() - 1) * 10 / std::max<int>(1, member.GetRetailMaxHealth());
        if (!weakest || takes < weakestTakes) {
            weakest = &member;
            weakestTakes = takes;
        }
    }
    if (!weakest || burns <= weakestTakes)
        return {};
    return fmt::format("the way to {} crosses lava for about {:.0f} units, about {} burns of a tenth of each member's full hit points "
                       "(less with Fire Resistance). {} stands {} of them at {} hit points, so the party has not moved. Heal or protect the "
                       "party first, draw a way over floor that does not burn with walk-path, or go-to again with cross_lava: 1 to walk it as it is",
                       name, lava, burns, weakest->name, weakestTakes, weakest->GetHealth());
}

/**
 * A face event on a raised floor the party cannot climb to, like the Abandoned Temple corridor before its four buttons
 * raise the steps, is out of every walk's reach until something in the level changes.
 *
 * @param goal                          A face goal, its point the standing spot by the face.
 * @return                              Why no walk gets there, empty when the mesh has a way there, the gap left is
 *                                      not a ledge, or the face is in reach from the nearest floor a walk gets to.
 */
static std::string raisedFloorRefusal(const GoToGoal &goal) {
    constexpr float kLedgeRise = 80.0f;  // twice the step the party walks up
    const navmesh::Path path = navmesh::findPathSwimming(pParty->pos, goal.point);
    if (path.found || !path.startOnMesh || !path.goalOnMesh)
        return {};
    const Vec3f nearest = path.points.empty() ? path.startSnap : path.points.back();
    const float rise = path.goalSnap.z - nearest.z;
    if (rise < kLedgeRise)
        return {};
    Vec3f face;
    const float reach = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
    if (!faceCentroidForEventId(goal.faceEventId, &face) || distance3D(face, nearest) + 32.0f <= reach)  // goToArrived's measure
        return {};
    return fmt::format("{} is up on a ledge {:.0f} units above the nearest floor a walk from here reaches, ({:.0f},{:.0f},{:.0f}), and no stair "
                       "or ramp leads up to it, so the party has not moved. A button, a lever or a lift elsewhere in the level has to make a way up first",
                       goal.resolved, rise, nearest.x, nearest.y, nearest.z);
}

ScenarioStep goToPointStep(const Vec3f &at, std::optional<float> reach) {
    ScenarioStep step{"go-to", {{"do", "go-to"}, {"target", "xy"}, {"x", fmt::format("{:.0f}", at.x)}, {"y", fmt::format("{:.0f}", at.y)},
                                {"z", fmt::format("{:.0f}", at.z)}}};
    if (reach)
        step.fields["reach"] = fmt::format("{:.0f}", *reach);
    return step;
}

bool execGoTo(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    g_fallRefusedForGoal = false;  // a refusal belongs to this call's goal only
    GoToOutcome out;
    out.ran = true;
    if (auto it = step.fields.find("target"); it != step.fields.end())
        out.target = it->second;
    if (out.target.empty() && step.fields.count("x") && step.fields.count("y"))
        out.target = "xy";
    if (out.target.empty()) {
        *gapReason = "go-to: name a place (a house, a dungeon, a map, 'chest N', 'event N', 'teleporter pad N', an actor) or give x/y.";
        return false;
    }
    // `max_game_ticks` is opt-in. Absent = no tick slice at all, so the walk is exactly what it was before.
    std::optional<int64_t> maxGameTicks;
    if (auto it = step.fields.find("max_game_ticks"); it != step.fields.end()) {
        char *end = nullptr;
        long long ticks = std::strtoll(it->second.c_str(), &end, 10);
        if (end == it->second.c_str() || *end != '\0' || ticks < 1) {
            *gapReason = fmt::format("go-to: max_game_ticks '{}' must be a whole number of game ticks, 1 or more.", it->second);
            return false;
        }
        maxGameTicks = ticks;
    }
    // A player who has finished talking walks out: a dialogue or a house screen left open by the
    // previous step is stepped out of here (Escape, the same key the walk verbs' own bursts press
    // when MM8 pops an incidental dialogue), and only a screen that will not close is refused.
    for (int i = 0; i < 5 && current_screen_type != SCREEN_GAME; i++) {
        pressEscapeOrAnswerLeave(game);
        game.tick(4);
    }
    if (current_screen_type != SCREEN_GAME) {
        *gapReason = "go-to: you are not out in the world right now and Escape did not close the current screen - "
                     "leave it first (click-ui leave-building / exit-dialogue).";
        return false;
    }
    int64_t maxGameMinutes = 180;
    if (const char *v = std::getenv("MM8_GOTO_MAX_GAME_MINUTES"))  // a test scope's default, e.g. the Castle of Fire's awake Fire Elementals
        maxGameMinutes = std::max<int64_t>(1, parseInt64(v));
    if (auto it = step.fields.find("max_game_minutes"); it != step.fields.end())
        maxGameMinutes = std::max<int64_t>(1, parseInt64(it->second.c_str()));
    // the real-time cutoff is a HANG GUARD only, never what decides where the party stands when the
    // next card step runs. It used to be 90 s (card field `max_wall_ms` could raise it, ), so under
    // host load fewer engine iterations fit in the same real seconds and a long maze/crossing stopped
    // `wall_clock` earlier - a card outcome that depended on mac-host load. A stop is now decided by
    // deterministic bounds: `kMaxIterations`, the no-progress counters and the game-minute budget. 20 real
    // minutes is far above any idle run (a measured idle go-to is seconds, the worst ~3 min); `max_wall_ms`
    // can still raise the guard but can no longer lower it below that.
    constexpr double kHangGuardMs = 1200000.0;
    double maxWallMs = kHangGuardMs;
    if (auto it = step.fields.find("max_wall_ms"); it != step.fields.end())
        maxWallMs = std::max(kHangGuardMs, parseDouble(it->second.c_str()));
    const double kMaxWallMs = g_watch.enabled ? 1e300 : maxWallMs;  // no real-time guard when watched
    constexpr int kMaxIterations = 40;
    constexpr int kMaxFights = 20;  // a won fight is progress; the hp floor is the real stop (a pirate camp is ~10 pirates)
    constexpr float kHostileRadius = 250.0f;

    constexpr float kTurnBasedFightRadius = 2000.0f;  // a turn-based party with no hostile this close is the harness's own leftover, repaired below
    if (g_executorMode && pParty->bTurnBasedModeOn && hostileIndexWithin(kTurnBasedFightRadius) >= 0) {
        // key-hold travel cannot run turn by turn, and silently leaving turn-based walked a party through hostiles.
        out.stoppedBecause = "turn_based";
        out.reason = "the party is in turn-based mode and go-to walks in real time. Fight or flee turn by turn, or switch turn-based off first.";
        g_lastGoTo = out;
        *gapReason = fmt::format("go-to '{}': {} - {}", out.target, out.stoppedBecause, out.reason);
        return false;
    }
    constexpr float kRepeatRefuseRadius = 1000.0f;  // a hit-stopped party with a hostile this close that asks again is walking into the pack
    if (g_executorMode && g_hitStopPos && g_lastGoTo.endMap == currentMapDisplayName() &&
        planarDistance(*g_hitStopPos, pParty->pos) < 100.0f) {
        if (int idx = hostileIndexWithin(kRepeatRefuseRadius); idx >= 0) {
            // the last go-to stopped on a hit, and walking on from inside a hostile pack cost a whole party in one call.
            out.stoppedBecause = "hostile";
            out.reason = fmt::format("the last go-to stopped on a hit and '{}' #{} is {:.0f} units away - fight or flee first, do not walk on",
                                     actorTypeName(pActors[idx]), idx, (pActors[idx].pos - pParty->pos).length());
            g_lastGoTo = out;
            *gapReason = fmt::format("go-to '{}': {} - {}", out.target, out.stoppedBecause, out.reason);
            return false;
        }
    }
    leaveTurnBasedIfNeeded(game);
    std::vector<int> hpAtStart;
    for (int i = 0; i < pParty->activeCharacterCount(); i++)
        hpAtStart.push_back(pParty->pCharacters[i].GetHealth());
    forgetRouteRefusals();  // this walk's own memory, not the last one's - see `forgetRouteRefusals`
    WalkDeadlineScope deadline(maxGameMinutes);
    struct TollScope {
        TollScope(bool swim, bool drop) {
            g_asksBeforeASwim = swim;
            g_asksBeforeADrop = drop;
        }
        ~TollScope() { g_asksBeforeASwim = g_asksBeforeADrop = false; }
    } tollScope(playerGoToHandsBackAtContact() && !fieldIsOn(step, "swim"), playerGoToHandsBackAtContact() && !fieldIsOn(step, "take_drop"));
    // a hit ends the walk's leg at once, not only once the party is below its hp floor.
    struct StopOnHitScope {
        bool saved = g_goToStopsOnHit;
        StopOnHitScope() { g_goToStopsOnHit = g_executorMode || playerGoToHandsBackAtContact(); }
        ~StopOnHitScope() { g_goToStopsOnHit = saved; }
    } stopOnHit;
    struct StopNearHostileScope {
        explicit StopNearHostileScope(const ScenarioStep &step) {
            // The executor pauses the plan on its own encounter events, and without the reflexes a stopped walk is not handed back.
            if (g_executorMode || !g_reflexes.enabled || !playerGoToHandsBackAtContact())
                return;
            auto asked = step.fields.find("stop_within");
            g_goToStopWithin = asked != step.fields.end() ? std::stof(asked->second) : kGoToStopWithin;
            for (Actor &actor : pActors)
                if (!actor.IsNotAlive() && (actor.attributes & ACTOR_HOSTILE) && hostileGapOf(actor) <= g_goToStopWithin)
                    g_goToHostilesAtStart[actor.id] = hostileGapOf(actor);
        }
        ~StopNearHostileScope() {
            g_goToStopWithin = 0;
            g_goToHostilesAtStart.clear();
        }
    } stopNearHostile(step);
    g_goToHostileNear.clear();
    g_lastFightBudgetStop.clear();
    auto started = std::chrono::steady_clock::now();
    const Time startTime = pParty->GetPlayingTime();
    std::optional<WalkTickBudgetScope> tickSlice;  // armed from the same instant `startTime` is taken
    if (maxGameTicks)
        tickSlice.emplace(*maxGameTicks);
    const Vec3f overallStart = pParty->pos;
    constexpr float kStoodStillDistance = 32.0f;  // less than this over a whole call is standing still
    out.startMap = currentMapDisplayName();
    MapId startMapId = engine->_currentLoadedMapId;
    // see the loop's own party-death check below.
    const int deathsAtStart = partyDeathCount();

    auto wallMs = [&]() {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    };
    auto dismissIncidentalScreen = [&]() {
        for (int i = 0; i < 5 && current_screen_type != SCREEN_GAME; i++) {
            pressEscapeOrAnswerLeave(game);
            game.tick(4);
        }
    };

    GoToGoal goal;
    float dist = 0;
    float startDistToGoal = -1.0f;
    MapId lavaCountedOn = MAP_INVALID;  // the map whose lava this call has counted
    int noProgress = 0;
    float stallBest = -1.0f;  // best distance to the goal seen on this map since the last pad ride
    int stallCount = 0;
    int stuckCount = 0;  // consecutive iterations that did not beat bestDist (the stuck cutoff; noProgress also gates the auto-fight)
    // steward 2026-09-10: where the party stood when it last made real progress. "Stuck" means the
    // party is not GETTING ANYWHERE, which is not the same as not getting NEARER: a route whose next
    // hop is a teleporter pad on another island walks AWAY from the target in a straight line for
    // several iterations by design (measured: `deliver-cure-disease-scrolls`' last leg is
    // north -> west -> home over two pads; each west-island iteration increased the straight-line
    // distance to Aislen's House, so four of them in a row tripped the cutoff and the quest died
    // 28756 units out while its route was perfectly sound).
    Vec3f lastProgressPos = pParty->pos;
    float bestDist = -1.0f;  // nearest the goal this call has been (-1 = none yet); an oscillation never beats its own best
    std::vector<Vec3f> walksEndedAt;  // where each walk of this call left the party
    float bestRouteLeft = -1.0f;  // shortest planned route remaining seen this call (-1 = none yet)
    // Every pad landing this call has already used. A pad ride is normally progress (it is how the
    // islands connect), but riding BACK to a landing already visited is a loop, not a journey:
    // measured 2026-09-10, `go-to "Abandoned Temple"` bounced (21060,18680) <-> (8760,4258) for 40
    // iterations because each ride reset the no-progress counter.
    std::vector<Vec3f> padLandingsSeen;
    int swingsThatMissed = 0;
    bool ignoreHostiles = false;
    std::string lastWalkGap;
    g_bodyAheadOfInvisibleParty.clear();
    MapId enteredByTheNamedDoor = MAP_INVALID;  // the map this call walked into through the door the target names
    for (;;) {
        if (out.iterations >= kMaxIterations) {
            out.stoppedBecause = "stuck";
            out.reason = fmt::format("{} walks did not get there - still {:.0f} units from {}", out.iterations,
                                     dist, goal.resolved.empty() ? out.target : goal.resolved);
            break;
        }
        out.iterations++;
        if (g_replayIterationDelayMs > 0)  // test-only load simulation (MM8.ReplayWalkIsLoadInvariant)
            std::this_thread::sleep_for(std::chrono::milliseconds(g_replayIterationDelayMs));

        // the party can be killed on the way. The engine does not end the game for it -
        // `GAME_STATE_PARTY_DIED` resurrects the party on `gameplay.StartingMap` (MM8: Dagger Wound
        // Island) at the hardcoded respawn point, seven days later, with no gold. Measured from
        // project data: `go-to "Mad Necromancer's Lab"` walked into a vampire
        // pack ~12000 units short of the door, was wiped, woke up on another island, and then spent
        // every remaining iteration re-failing to resolve a Shadowspire house name on a map that has
        // no such house - reporting "'Mad Necromancer's Lab' is not a place on Dagger Wound Island",
        // which is true and completely misleading about what happened.
        //
        // A death is not a routing problem and there is nothing to re-plan: the goal was not moved,
        // the party was. Say so, once, in the words a player would use. `uNumDeaths` is the engine's
        // own counter and the only durable trace the resurrection leaves behind.
        if (partyDeathCount() != deathsAtStart) {
            out.stoppedBecause = "died";
            out.mapChanged = out.mapChanged || engine->_currentLoadedMapId != startMapId;
            out.reason = fmt::format(
                "the party was killed on the way to {} and the engine revived it on {} at ({:.0f},{:.0f},{:.0f}), "
                "seven days later and out of gold - heal, re-equip and start the journey again from there",
                goal.resolved.empty() ? out.target : goal.resolved, currentMapDisplayName(),
                pParty->pos.x, pParty->pos.y, pParty->pos.z);
            break;
        }

        if (current_screen_type != SCREEN_GAME) {
            dismissIncidentalScreen();
            if (current_screen_type != SCREEN_GAME) {
                out.stoppedBecause = "screen";
                out.reason = "a window opened on the way (a dialogue or a prompt) and Escape did not close it - deal with it first, then go-to again";
                break;
            }
        }

        std::string why;
        if (!resolveGoToGoal(step, &goal, &why)) {
            // Indoors, a name that means nothing here usually means the world outside: go out first,
            // then the same name resolves on the outdoor map (the temple's chest 19 is not the
            // island's chest 19; a house is never inside a dungeon).
            if (engine->_currentLoadedMapId == enteredByTheNamedDoor) {
                // A door can carry a name that is no place behind it. Walking back out to look for the name again finds the same
                // door: the Plane's door to the Water prison took the party in and out forty times over the lava at its foot.
                out.stoppedBecause = "arrived";
                out.reason = fmt::format("through the door named '{}': the party is on {} now, and no place here has that name", out.target,
                                         currentMapDisplayName());
                break;
            }
            if (uCurrentlyLoadedLevelType == LEVEL_INDOOR && goToTargetNamedInTheGame(out.target)) {
                const std::vector<EntranceInfo> &exits = entranceTableForCurrentMap(nullptr);
                const EntranceInfo *exitDoor = nullptr;
                float best = 1e30f;
                for (const EntranceInfo &e : exits) {
                    if (!eventIsMoveToMap(e.eventId, nullptr))
                        continue;
                    float d = planarDistance(e.centroid, pParty->pos);
                    if (d < best) {
                        best = d;
                        exitDoor = &e;
                    }
                }
                if (exitDoor) {
                    MM_INFO("[ScenarioReplay] go-to '{}': not on {} ({}) - heading out through '{}' first",
                                 out.target, currentMapDisplayName(), why, exitDoor->houseName);
                    goal = GoToGoal{};
                    goal.kind = "map";
                    goal.resolved = exitDoor->houseName;
                    goal.entrance = std::make_shared<const EntranceInfo>(*exitDoor);
                    goal.point = exitDoor->footPoint;
                    goal.enter = true;
                    why.clear();
                }
            }
            if (!why.empty()) {
                out.stoppedBecause = "unresolved";
                out.reason = fmt::format("'{}' is not a place on {}: {}", out.target, currentMapDisplayName(), why);
                out.resolved = "";
                break;
            }
        }
        out.resolved = goal.resolved;
        out.kind = goal.kind;

        if (goToArrived(goal, &dist)) {
            if (goal.enter && goal.entrance) {
                ScenarioStep enterStep{"enter-door", {{"do", "enter-door"}, {"target", goal.entrance->houseName}}};
                std::string enterGap;
                MapId before = engine->_currentLoadedMapId;
                bool entered = execEnterDoor(game, enterStep, &enterGap);
                if (!entered || engine->_currentLoadedMapId == before) {
                    out.stoppedBecause = "stuck";
                    out.reason = fmt::format("at the door '{}' but the way through did not open: {}",
                                             goal.entrance->houseName, entered ? "the map did not change" : enterGap);
                    break;
                }
                out.doorsTaken++;
                out.mapChanged = true;
                if (ascii::noCaseEquals(goal.entrance->houseName, out.target))
                    enteredByTheNamedDoor = engine->_currentLoadedMapId;
                dismissIncidentalScreen();
                noProgress = 0;
                continue;  // the same name is resolved again on the new map ("here", or the next door)
            }
            if (goal.kind == "edge") {
                std::string crossGap;
                MapId destMapId = MAP_INVALID;
                for (MapId id : pMapTable->pInfos.indices()) {
                    if (ascii::noCaseEquals(pMapTable->pInfos[id].name, goal.resolved)) {
                        destMapId = id;
                        break;
                    }
                }
                bool crossed = destMapId != MAP_INVALID &&
                               execCrossFootTravelEdge(game, goal.edgeDirection, destMapId, &crossGap);
                if (!crossed) {
                    out.stoppedBecause = "stuck";
                    out.reason = fmt::format("at the edge toward '{}' but the crossing did not land there: {}",
                                             goal.resolved, crossGap);
                    break;
                }
                out.mapChanged = true;
                dismissIncidentalScreen();
                noProgress = 0;
                continue;  // the same name is resolved again on the new map
            }
            out.stoppedBecause = "arrived";
            out.reason = fmt::format("at {} ({:.0f} units)", goal.resolved, dist);
            break;
        }
        if (startDistToGoal < 0)
            startDistToGoal = dist;

        // A hostile on the party is a fight, not a routing problem (b592900a6). Fought here so a
        // walk never spends its whole budget bumping into the same pirate; a fight the party might
        // not survive is the model's own call, so that one stops the verb instead.
        if (g_walkDeadlineHit || walkDeadlinePassed()) {
            // the tick slice ran out first. A defined non-failure, not a refusal: the card's next step runs, and
            // a later `go-to` to the same target resumes from where the party stands. Not `time_budget` (no game minutes
            // were the limit) and never continued by `execGoToContinuing`.
            if (maxGameTicks && pParty->GetPlayingTime() >= g_walkTickDeadline) {
                out.stoppedBecause = "budget_reached";
                out.reason = fmt::format("{} game ticks spent and still {:.0f} units from {} at ({:.0f},{:.0f},{:.0f}) - go-to again to keep going",
                                         (pParty->GetPlayingTime() - startTime).ticks(), dist, goal.resolved, pParty->pos.x,
                                         pParty->pos.y, pParty->pos.z);
                break;
            }
            out.stoppedBecause = "time_budget";
            out.reason = fmt::format("{} game minutes spent and still {:.0f} units from {} - go-to again to keep going",
                                     maxGameMinutes, dist, goal.resolved);
            // a walk that spent its minutes without leaving the spot is not continued by the same call.
            if (planarDistance(overallStart, pParty->pos) < kStoodStillDistance &&
                (pParty->GetPlayingTime() - startTime) >= Duration::fromMinutes(1))
                out.reason = fmt::format("{} game minutes spent and the party did not move from ({:.0f},{:.0f},{:.0f}), still {:.0f} units from {}: "
                                         "the route has no leg out of where the party stands, so go-to again will not move it - "
                                         "step off with walk-toward (a point on lower ground) and go-to from there",
                                         maxGameMinutes, pParty->pos.x, pParty->pos.y, pParty->pos.z, dist, goal.resolved);
            // the party shuffled about but got no nearer (a point behind a wall, in another room): the same call
            // again closes nothing either, so it does not say "go-to again".
            else if (startDistToGoal >= 0 && startDistToGoal - dist < kStoodStillDistance && out.doorsTaken == 0 &&
                     !out.mapChanged && (pParty->GetPlayingTime() - startTime) >= Duration::fromMinutes(1))
                out.reason = fmt::format("{} game minutes spent walking and the party got no nearer to {} (still {:.0f} units, "
                                         "{:.0f} closed): the walk finds no way there from here, so go-to again will not get "
                                         "nearer - it is behind a wall or in another room; open a door on the way (doors in "
                                         "the situation) or go-to the room it is in first",
                                         maxGameMinutes, goal.resolved, dist, startDistToGoal - dist);
            if (!g_lastFightBudgetStop.empty()) {  // the budget went to ONE fight - name it, not an anonymous time_budget
                out.stoppedBecause = "fight_budget";
                out.reason = fmt::format("{} game minutes spent, {:.0f} units from {}: {}", maxGameMinutes, dist, goal.resolved,
                                         g_lastFightBudgetStop);
            }
            break;
        }
        if (wallMs() > kMaxWallMs) {
            bench::RunRecord::instance().noteWallGuard("go-to wall-clock guard");  // a load-dependent stop
            out.stoppedBecause = "wall_clock";
            out.reason = fmt::format("out of real time for this round, still {:.0f} units from {} - go-to again",
                                     dist, goal.resolved);
            break;
        }

        // Only once a walk has already failed to make progress: a hostile off to one side is not
        // in the way, and the legs' own fight ladder (`runWalkViaLeg`) handles one the party
        // actually bumps into mid-leg.
        // unless the party is ALREADY at the survival floor, in which case the first leg
        // is the one that kills it and there is no second iteration to be careful on. Measured from
        // project data: the previous call broke off a vampire fight at 24/144
        // and reported so; re-issued, this call walked one leg into the same pack still standing 164
        // units away and the party was wiped before `noProgress` had ever been incremented. The
        // branch below already knows what to say about it (`tooWeak`) - it was simply never reached.
        if (!ignoreHostiles && (noProgress > 0 || (partyMaxHp() > 0 && partyBelowHpFloor()))) {
            if (int idx = hostileIndexWithin(kHostileRadius); idx >= 0) {
                Actor *hostile = &pActors[idx];
                std::string hostileName = actorTypeName(*hostile);
                // The party's own HP, summed over its members - `activeCharacter()` is unset for a
                // few ticks after a pad ride or a door (measured: "hp 0/1" right after pad 453).
                // pulled the summation out to `partyHpNow`/`partyMaxHp` so `execAttack`'s
                // own mid-fight floor is measured against exactly the same number as this one.
                int hp = partyHpNow(), maxHp = partyMaxHp();
                bool tooWeak = maxHp > 0 && partyBelowHpFloor();
                if (g_disableAutoFight || tooWeak || out.fights >= kMaxFights) {
                    out.stoppedBecause = "hostile";
                    out.reason = fmt::format("'{}' #{} (hp {}) is {:.0f} units away, in the way to {}; party hp {}/{}{} - "
                                             "attack it, rest, or go somewhere else",
                                             hostileName, idx, hostile->hp, (hostile->pos - pParty->pos).length(),
                                             goal.resolved, hp, maxHp,
                                             out.fights >= kMaxFights ? fmt::format(" ({} fights already this walk)", out.fights) : "");
                    break;
                }
                ScenarioStep attackStep{"attack", {{"do", "attack"}, {"target", std::to_string(idx)}, {"max_ticks", "1500"}}};
                std::string attackGap;
                execAttack(game, attackStep, ctx, &attackGap);
                // the two outcomes that are about the PARTY, not the target. Neither is a
                // swing that missed, so neither may feed `swingsThatMissed` into `ignoreHostiles` -
                // walking on past a live pack at 25% health is how the party got killed in the first
                // place. A death is caught at the top of the next iteration (nothing here is true
                // any more, including `idx`); a break-off ends the walk with the same "attack, rest,
                // or go somewhere else" answer the pre-fight floor above already gives.
                if (g_lastAttack.outcome == "party_died") {
                    continue;
                }
                if (g_lastAttack.outcome == "party_too_weak") {
                    out.stoppedBecause = "hostile";
                    out.reason = fmt::format("'{}' #{} (hp {}) is {:.0f} units away, in the way to {}; the fight brought "
                                             "the party to {}/{} - rest or heal before going on",
                                             hostileName, idx, hostile->hp, (hostile->pos - pParty->pos).length(),
                                             goal.resolved, partyHpNow(), partyMaxHp());
                    break;
                }
                if (g_lastAttack.outcome == "killed" || g_lastAttack.outcome == "hit_other") {
                    out.fights++;
                } else if (++swingsThatMissed >= 2) {
                    // Hovering out of a sword's reach, or dodging every swing: it cannot be fought
                    // from here, and whatever it is it does not block a walk either - walk on and
                    // let the legs' own fight ladder handle anything that actually stands in the way.
                    ignoreHostiles = true;
                }
                MM_INFO("[ScenarioReplay] go-to '{}': hostile '{}' #{} within {:.0f} - attacked ({})",
                             out.target, hostileName, idx, kHostileRadius, g_lastAttack.outcome);
                continue;
            }
        }

        // One stretch: `walk-route` toward this iteration's goal, exactly as the model used to issue
        // it by hand - by name where a name means more to the router than a point (a door's foot
        // point and stair, a pad's plate), by x/y/z otherwise.
        ScenarioStep walkStep{"walk-route", {{"do", "walk-route"}}};
        if (goal.entrance) {
            walkStep.fields["target"] = goal.entrance->houseName;
        } else if (goal.kind == "place" || goal.kind == "actor") {
            walkStep.fields["target"] = out.target;
        } else {
            walkStep.fields["target"] = "xy";
            walkStep.fields["x"] = fmt::format("{:.0f}", goal.point.x);
            walkStep.fields["y"] = fmt::format("{:.0f}", goal.point.y);
            walkStep.fields["z"] = fmt::format("{:.0f}", goal.point.z);
            walkStep.fields["reach"] = fmt::format("{:.0f}", std::min(goal.tolerance, 150.0f));
            if (goal.kind == "edge")
                walkStep.fields["map_edge"] = "1";  // a map's far edge, not a point to stand on (see execWalkRouteOnce)
        }
        if (out.iterations == 1 && goal.kind == "face" && uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
            if (std::string ledge = raisedFloorRefusal(goal); !ledge.empty()) {
                out.stoppedBecause = "no-route";
                out.reason = std::move(ledge);
                break;
            }
        }
        if (playerGoToHandsBackAtContact() && !step.fields.contains("cross_lava") && lavaCountedOn != engine->_currentLoadedMapId) {
            lavaCountedOn = engine->_currentLoadedMapId;
            if (std::string lava = lavaOnTheWayRefusal(goal.point, goal.resolved); !lava.empty()) {
                out.stoppedBecause = "lava";
                out.reason = std::move(lava);
                break;
            }
        }
        Vec3f before = pParty->pos;
        MapId mapBefore = engine->_currentLoadedMapId;
        int padRidesBefore = g_padRides;
        float distBefore = dist;
        std::string walkGap;
        g_tollOfTheWay.clear();
        bool walked = execWalkRouteOnce(game, walkStep, &walkGap, &ctx);
        if (!g_tollOfTheWay.empty()) {
            out.stoppedBecause = g_tollKind;
            out.reason = std::move(g_tollOfTheWay);
            g_tollOfTheWay.clear();
            break;
        }
        if (!g_bodyAheadOfInvisibleParty.empty()) {
            goToArrived(goal, &dist);
            out.stoppedBecause = "event";
            out.eventType = "body-in-the-way";
            out.reason = fmt::format("{} stands in the way, {:.0f} units from {}: a touch ends Invisibility, so the party stopped at ({:.0f},{:.0f},{:.0f}) "
                                     "before it. Wait until it moves off, or draw a way round it with walk-path (clear: 40)",
                                     g_bodyAheadOfInvisibleParty, dist, goal.resolved, pParty->pos.x, pParty->pos.y, pParty->pos.z);
            g_bodyAheadOfInvisibleParty.clear();
            break;
        }
        if (partyDeathCount() != deathsAtStart)
            continue;  // a wipe also changes the map, but it is not a pad ride - named at the loop top.
        if (engine->_currentLoadedMapId != mapBefore) {
            out.mapChanged = true;
            out.padsRidden++;
            noProgress = 0;
            bestRouteLeft = -1.0f;
            bestDist = -1.0f;
            stuckCount = 0;
            stallBest = -1.0f;
            stallCount = 0;
            MM_INFO("[ScenarioReplay] go-to '{}' iteration {}: the map changed under the walk ({} -> {})",
                         out.target, out.iterations, pMapTable->pInfos[mapBefore].name, currentMapDisplayName());
            continue;
        }
        if (!walked) {
            lastWalkGap = walkGap;
            noProgress++;
            MM_INFO("[ScenarioReplay] go-to '{}': walk refused ({}), no-progress {}", out.target, walkGap, noProgress);
            if (noProgress >= 3) {
                out.stoppedBecause = "no-route";
                std::string closed = closedPadsExplanation(goal.point);
                out.reason = closed.empty() ? fmt::format("no way from here to {}: {}", goal.resolved, walkGap)
                                            : fmt::format("no way from here to {}: {}", goal.resolved, closed);
                break;
            }
            continue;
        }
        const WalkRouteOutcome &o = g_lastWalkRoute;
        out.legs += o.legsDone;
        out.replans += o.replans;
        // Reflexes answer fights and hits only. A gained condition (executor only) pauses the plan, and any other event re-plans here.
        // party hp below half pauses the walk under the executor, reflexes or not.
        const bool hpLow = g_executorMode && o.stoppedBecause == "event" && o.eventType == "hp-low";
        const bool hit = g_executorMode && o.stoppedBecause == "event" && o.eventType == "damage-taken";
        const bool hostileNear = o.stoppedBecause == "event" && o.eventType == "actor-hostile-in-range" && !g_goToHostileNear.empty();
        if (hpLow || hit || hostileNear || (g_reflexes.enabled && o.stoppedBecause == "event" &&
            (o.eventType == "actor-hostile-in-range" || o.eventType == "damage-taken" || o.eventType == "condition-gained"))) {
            goToArrived(goal, &dist);
            out.stoppedBecause = "event";
            out.eventType = o.eventType;
            // `stop_within` sets how far ahead the walk looks. A hostile at contact distance the reflexes cannot strike
            // ends every go-to, whatever `stop_within` says.
            std::string unanswered = "the reflexes did not answer it";
            if (const int contact = o.eventType == "actor-hostile-in-range" ? hostileIndexWithin(2 * kHostileInterferenceDist) : -1; contact >= 0)
                unanswered = fmt::format("{} is {:.0f} units away and the reflexes cannot strike it from here. A hostile within {:.0f} units "
                                         "ends every go-to and stop_within does not change that: fight it, shoot it or walk another way",
                                         actorTypeName(pActors[contact]), distance3D(pActors[contact].pos, pParty->pos), kHostileInterferenceDist);
            out.reason = fmt::format("interrupted by '{}' at ({:.0f},{:.0f},{:.0f}), {:.0f} units from {} - {}",
                                     o.eventType, pParty->pos.x, pParty->pos.y, pParty->pos.z, dist, goal.resolved,
                                     !hostileNear ? unanswered
                                                  : g_goToHostileNear + fmt::format(", the party stops before it is in reach (go-to again to walk on. stop_within: 0 walks "
                                                                                    "on until a hostile is within {:.0f} units or the party is hit)", kHostileInterferenceDist));
            // the executor pauses the plan on this event. An encounter is the only hostile in range, else a new one.
            // a condition event (only emitted under the executor) pauses it too.
            if (g_executorMode)
                g_pendingInterrupt = o.eventType == "hp-low" ? "hp_low"
                                     : o.eventType == "damage-taken" ? "damage_spike"
                                     : o.eventType == "condition-gained" ? "condition"
                                     : currentInRangeHostiles().size() == 1 ? "encounter"
                                                                            : "new_hostile";
            break;
        }
        if (g_padRides != padRidesBefore) {
            // A pad fired: somewhere else entirely, on the same map.
            out.padsRidden += g_padRides - padRidesBefore;
            bool landingSeenBefore = false;
            for (const Vec3f &seen : padLandingsSeen)
                if (planarDistance(seen, pParty->pos) <= 200.0f)
                    landingSeenBefore = true;
            if (landingSeenBefore) {
                noProgress++;  // a loop between two pads, not a journey - let the cutoff catch it
            } else {
                padLandingsSeen.push_back(pParty->pos);
                noProgress = 0;
                bestRouteLeft = -1.0f;
                bestDist = -1.0f;
                stuckCount = 0;
                stallBest = -1.0f;
                stallCount = 0;
                lastProgressPos = pParty->pos;
            }
            MM_INFO("[ScenarioReplay] go-to '{}' iteration {}: rode a pad to ({:.0f},{:.0f},{:.0f})", out.target,
                         out.iterations, pParty->pos.x, pParty->pos.y, pParty->pos.z);
            if (step.fields.contains("stop_on_pad")) {  // macro-hunt: the pad's landing is another pack's ground
                out.stoppedBecause = "pad";
                out.reason = "a teleporter pad carried the party off the route";
                break;
            }
            continue;
        }
        // The door's own last stretch: the route stops at the foot point; the stair and the final
        // steps up to the face are walked here, the same way `enter-door` climbs.
        if (goal.entrance) {
            float maxDist = static_cast<float>(engine->config->gameplay.KeyboardInteractionDepth.value());
            float doorDist = planarDistance(goal.entrance->centroid, pParty->pos);
            if (doorDist > maxDist && planarDistance(pParty->pos, goal.entrance->footPoint) <= 400.0f) {
                doorDist = climbEntranceStairIfNeeded(game, *goal.entrance, doorDist, maxDist);
                if (doorDist > maxDist) {
                    bool stalledUnused = false;
                    walkTowards(game, goal.entrance->centroid, maxDist * 0.8f, 6, &stalledUnused);
                }
            }
        }
        goToArrived(goal, &dist);
        float moved = planarDistance(before, pParty->pos);
        // Progress is getting NEARER, not moving: 200 units of back-and-forth among four pirates
        // read as "moved 212" three walks running while the distance never changed (measured).
        // two verdicts. `progressed` (nearer than the previous iteration) keeps driving `noProgress`, which also gates the auto-fight at the top
        // of the loop: feeding it the stricter rule made Castle of Fire start 830-hp elemental fights it used to walk around. `progressedBest` (nearer than
        // the best so far) drives only the stuck cutoff, so an oscillation ends as stuck instead of burning the budget.
        bool progressed = distBefore - dist >= 60.0f;
        bool progressedBest = goToProgressed(bestDist, distBefore, dist);
        // ...or the party has RELOCATED since the last progress mark, even if that took it further
        // from the goal - travelling toward a pad, or around a headland, is progress. The pirate
        // case the straight-line rule was written for stays caught: 200 units of back-and-forth
        // never leaves the anchor behind.
        constexpr float kRelocatedFromAnchor = 500.0f;
        if (planarDistance(pParty->pos, lastProgressPos) >= kRelocatedFromAnchor)
            progressed = progressedBest = true;
        // ...or the planned route got shorter. A walk that must go AWAY from a goal behind a wall (Castle of Fire: out the
        // west riser, round to the east button) shrinks neither the straight line nor, under 45 elementals that interrupt every
        // leg, ever relocates 500 u in one stretch. Compared with the BEST route length so far, so a flapping plan cannot reset the cutoff.
        if (!o.remainingWaypoints.empty()) {
            float routeLeft = 0;
            Vec3f at = pParty->pos;
            for (const Vec3f &w : o.remainingWaypoints) {
                routeLeft += planarDistance(at, w);
                at = w;
            }
            // ponytail: map-scoped (like the Plane of Fire erosion margin): the general form moved m16-regnan-fleet's stand spot (corpus red); upgrade = gate on a detour ratio.
            if (bestRouteLeft >= 0 && routeLeft <= bestRouteLeft - 60.0f && engine->_currentLoadedMapId == MAP_MM8_CASTLE_OF_FIRE)
                progressed = progressedBest = true;
            if (bestRouteLeft < 0 || routeLeft < bestRouteLeft)
                bestRouteLeft = routeLeft;
        }
        if (progressed || progressedBest)
            lastProgressPos = pParty->pos;
        noProgress = progressed ? 0 : noProgress + 1;
        stuckCount = progressedBest ? 0 : stuckCount + 1;
        // A route that keeps wandering without getting nearer (the party relocates, which reads as progress above) ends here: two walks in a
        // row that also ended no-route and gained less than 5% (at least 300 units) on the best distance so far.
        // Outdoor door goals only: xy goals and indoor walks legitimately detour away from the goal.
        {
            const float gainNeeded = std::max(300.0f, 0.05f * stallBest);
            if (stallBest < 0 || dist < stallBest - gainNeeded || o.stoppedBecause != "no-route" || !goal.entrance || uCurrentlyLoadedLevelType != LEVEL_OUTDOOR) {
                stallBest = dist;
                stallCount = 0;
            } else {
                stallBest = std::min(stallBest, dist);
                stallCount++;
            }
            if (stallCount >= 2) {
                out.stoppedBecause = "no-route";
                out.reason = fmt::format("stalled: {} walks in a row did not get nearer to {} - the best distance was {:.0f} units, now {:.0f}, after {} iterations",
                                         stallCount, goal.resolved, stallBest, dist, out.iterations);
                break;
            }
        }
        if (o.eventType == "damage-taken")
            out.damageTakenStops++;
        MM_INFO("[ScenarioReplay] go-to '{}' iteration {}: walk-route {}{} legs {}/{} moved {:.0f} now {:.0f} from {} "
                     "@({:.0f},{:.0f},{:.0f}) at ({:.0f},{:.0f},{:.0f}) (no-progress {}, {:.1f} game min, {:.0f} ms)",
                     out.target, out.iterations, o.stoppedBecause,
                     o.blockedBy.empty() ? (o.eventType.empty() ? "" : " (" + o.eventType + ")") : " (" + o.blockedBy + ")",
                     o.legsDone, o.legsTotal, moved, dist, goal.resolved, goal.point.x, goal.point.y, goal.point.z,
                     pParty->pos.x, pParty->pos.y, pParty->pos.z, noProgress, o.gameMinutes, wallMs());
        if (o.blockedBy == kNoDryRouteReason) {  // another iteration would only drown the party again
            out.stoppedBecause = "stuck";
            out.reason = fmt::format("{} (at ({:.0f},{:.0f},{:.0f}), {:.0f} units from {})", kNoDryRouteReason, pParty->pos.x,
                                     pParty->pos.y, pParty->pos.z, dist, goal.resolved);
            break;
        }
        // a walk that climbs a slope and slides back, or bounces between two spots, ends each time a little way from
        // where the last one ended, which reads as moving. The player's go-to that ends at a spot it has ended at twice before
        // is going nowhere, and says so instead of walking its forty turns.
        if (playerGoToHandsBackAtContact()) {
            constexpr float kSameSpot = 200.0f;
            int endedHereBefore = 0;
            for (size_t k = 0; k + 1 < walksEndedAt.size(); k++)  // the walk before this one ended wherever this one began
                endedHereBefore += planarDistance(walksEndedAt[k], pParty->pos) < kSameSpot;
            walksEndedAt.push_back(pParty->pos);
            if (endedHereBefore >= 2) {
                out.stoppedBecause = "stuck";
                out.reason = fmt::format("the walk keeps coming back to ({:.0f},{:.0f},{:.0f}) and gets no nearer than {:.0f} units to {}: {} walks, the last ended {}{}. "
                                         "The way the route takes cannot be walked from here. Name a point to walk round by (go-to with x and y), fly over it, "
                                         "or look for a door or a lever on the way",
                                         pParty->pos.x, pParty->pos.y, pParty->pos.z, dist, goal.resolved, out.iterations, o.stoppedBecause,
                                         o.blockedBy.empty() ? "" : " (" + o.blockedBy + ")");
                break;
            }
        }
        if (noProgress >= 4 || stuckCount >= 40) {
            out.stoppedBecause = "stuck";
            std::string contact = describeCollision(g_lastNonEmptyCollision);
            FreeDirection free = nearestFreeDirection(pParty->pos);
            out.reason = fmt::format("cannot get closer than {:.0f} units to {} from ({:.0f},{:.0f},{:.0f}) - the last walks "
                                     "ended {}{}{}",
                                     dist, goal.resolved, pParty->pos.x, pParty->pos.y, pParty->pos.z, o.stoppedBecause,
                                     o.blockedBy.empty() ? "" : " (" + o.blockedBy + ")",
                                     contact.empty() ? "" : "; last contact: " + contact);
            if (free.distance > 0)
                out.reason += fmt::format("; free ground {:.0f} units away at bearing {:.0f}", free.distance, free.bearingDeg);
            out.reason += describeGroundAround(game);
            break;
        }
    }

    out.distanceRemaining = dist;
    out.distanceClosed = startDistToGoal >= 0 ? startDistToGoal - dist : 0.0f;
    out.endMap = currentMapDisplayName();
    out.mapChanged = out.mapChanged || engine->_currentLoadedMapId != startMapId;
    out.gameMinutes = static_cast<float>((pParty->GetPlayingTime() - startTime).ticks()) /
                      static_cast<float>(Duration::fromMinutes(1).ticks());
    out.wallMs = wallMs();
    for (int i = 0; i < static_cast<int>(hpAtStart.size()) && i < pParty->activeCharacterCount(); i++) {
        const int now = pParty->pCharacters[i].GetHealth();
        if (now < hpAtStart[i])
            out.hpLost += fmt::format("{}{} -{} ({} left)", out.hpLost.empty() ? "" : ", ", pParty->pCharacters[i].name, hpAtStart[i] - now, now);
    }
    if (!out.hpLost.empty())
        out.reason += fmt::format("; hp lost on the way: {}{}", out.hpLost,
                                  g_lastDamageCause == "drowning"  ? " - the cause is deep water on the route, a swim takes a tenth of every member's hit points at a time"
                                  : g_lastDamageCause == "burning" ? " - the cause is lava on the route"
                                  : g_lastDamageCause.empty() || g_lastDamageCause == "damage" ? "" : " - the cause is " + g_lastDamageCause);
    g_lastGoTo = out;
    g_hitStopPos.reset();
    if (g_executorMode && out.stoppedBecause == "event" && out.eventType == "damage-taken")
        g_hitStopPos = pParty->pos;
    MM_INFO("[ScenarioReplay] go-to '{}' -> {}: {} (kind={} resolved='{}' iterations={} legs={} pads={} doors={} "
                 "fights={} moved={:.0f} game_min={:.1f} wall_ms={:.0f} {} -> {})",
                 out.target, out.stoppedBecause, out.reason, out.kind, out.resolved, out.iterations, out.legs,
                 out.padsRidden, out.doorsTaken, out.fights, planarDistance(overallStart, pParty->pos), out.gameMinutes,
                 out.wallMs, out.startMap, out.endMap);
    *gapReason = fmt::format("go-to '{}': {} - {}", out.target, out.stoppedBecause, out.reason);
    // A refusal (nothing was even attempted) is a gap; everything else executed and says what happened.
    const bool stoppedAtAToll = out.stoppedBecause == "deep-water" || out.stoppedBecause == "drop";
    return out.stoppedBecause != "unresolved" && out.stoppedBecause != "screen" && out.stoppedBecause != "lava" &&
           !(stoppedAtAToll && planarDistance(overallStart, pParty->pos) < kStoodStillDistance);  // "turn_based" refuses above, before any walk
}

bool execGoToContinuing(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason,
                        float minProgress, int maxContinuations) {
    // A harness budget (`max_game_minutes`, the 90 s real-time round) is not a retail rule: a player still
    // walking keeps walking, which is what the stop's own words ("go-to again to keep going") tell the model
    // lane. Only a stop that has ALREADY happened is continued, so a `go-to` that arrives today is untouched
    // (the property the refused fight-time refund lacked, ). Progress = the attempt closed at least
    // `minProgress` units (150: a few walk bursts; below it the stop is the walk's own, not the budget's).
    bool ok = execGoTo(game, step, ctx, gapReason);
    float totalMinutes = g_lastGoTo.gameMinutes;
    int k = 0, fightContinuations = 0;
    // a `fight_budget` stop is a fight that is still being won (the actor's hp fell), not a stalled walk - it
    // closes no distance by construction, so it continues without the `minProgress` test, on its own larger allowance.
    // Before the fix such a fight simply ran on inside one call (unbounded game time); the cards' fixed call counts
    // were sized to that. Every continuation re-arms a fresh budget, so no single call exceeds it.
    constexpr int kMaxFightContinuations = 40;
    while (!g_lastGoTo.mapChanged && !(playerGoToHandsBackAtContact() && goToHasCallerBound(step))) {
        // On real hp a fight on the way is contact, so the player decides whether it goes on.
        bool fightStop = g_lastGoTo.stoppedBecause == "fight_budget" && fightContinuations < kMaxFightContinuations && !playerGoToHandsBackAtContact();
        bool travelStop = k < maxContinuations && (g_lastGoTo.stoppedBecause == "time_budget" || g_lastGoTo.stoppedBecause == "wall_clock") &&
                          g_lastGoTo.distanceClosed >= minProgress;
        if (!fightStop && !travelStop)
            break;
        float before = g_lastGoTo.distanceRemaining;
        ok = execGoTo(game, step, ctx, gapReason);
        (fightStop ? fightContinuations : k)++;
        totalMinutes += g_lastGoTo.gameMinutes;
        MM_INFO("[ScenarioReplay] go-to continue {}+{}/{} dist {:.0f}->{:.0f} game_min={:.1f} ({})", k, fightContinuations,
                     maxContinuations, before, g_lastGoTo.distanceRemaining, totalMinutes, g_lastGoTo.stoppedBecause);
    }
    g_lastGoTo.continuations = k + fightContinuations;
    return ok;
}

// (D1): what a `go-to` to a house on this map would cost, priced WITHOUT moving. Pure read: the
// navmesh query and the pad-component labelling `execGoTo` itself starts from (`forgetRouteRefusals`
// resets both per go-to, and this never writes the refused-cell memory), the actor list, floor-level
// lookups - no tick, no RNG, no party write. Estimates, not promises: the walk adds fights/detours.
GoToCost estimateGoToCost(const std::string &houseName, bool reuseComponents) {
    GoToCost cost;
    cost.target = houseName;
    if (!pOutdoor || uCurrentlyLoadedLevelType != LEVEL_OUTDOOR)
        return cost;
    // Resolve the way `execGoTo` does (a map NAME goes by the door that leads there: "Abandoned Temple" walks to
    // Backdoor of Abandoned Temple), then the way the walk it issues picks the door: nearest foot point among the name's rows.
    GoToGoal g;
    std::string why;
    ScenarioStep goStep{"go-to", {{"do", "go-to"}, {"target", houseName}}};
    if (!resolveGoToGoal(goStep, &g, &why) || !g.entrance)
        return cost;
    const EntranceInfo *best = nullptr;
    float bestScore = 1e30f;
    for (const EntranceInfo &e : entranceTableForCurrentMap(nullptr)) {
        if (g.entrance->houseName.find(e.houseName) == std::string::npos)
            continue;
        float score = planarDistance(e.footPoint, pParty->pos);
        if (score < bestScore) {
            bestScore = score;
            best = &e;
        }
    }
    if (!best)
        return cost;
    const Vec3f goal = best->footPoint;

    std::vector<int> padChain;
    // Island labels the way `execGoTo` starts every call (`forgetRouteRefusals`): from HERE. A stale labelling from
    // wherever the party stood earlier read the temple as pad-less from Hiss' Hut where the real walk rides a pad.
    // Only the component cache is dropped - never the navmesh refused-cell memory.
    if (!reuseComponents)
        g_componentMapId = MAP_INVALID;
    padChain = planPadRoute(pParty->pos, goal);  // unconditional, exactly as `execWalkRouteOnce` calls it
    cost.reachable = best->reachableOnFoot || !padChain.empty();
    // Not survivable on foot: still price the navmesh's own route (reachable stays false) so the card shows
    // WHY - a swim-only crossing is water cells on the route, the drowning the planner is being warned about.
    cost.pads = static_cast<int>(padChain.size());
    // A pad lands on this same map (`padLinks` only lists same-file pads), so the walk itself changes
    // no map: entering a door is a separate `enter-door`/map-name `go-to`.
    // A map NAME (e.g. "Abandoned Temple" is both a house and a map) makes `go-to` go through the door: 1 change.
    cost.mapChanges = g.enter ? 1 : 0;

    std::vector<std::pair<Vec3f, Vec3f>> legs;  // each leg a dry walk; a pad ride between legs is free
    Vec3f cur = pParty->pos;
    if (!padChain.empty()) {
        std::vector<PadLink> links = padLinks();
        for (int id : padChain)
            for (const PadLink &l : links)
                if (l.eventId == id) {
                    legs.push_back({cur, l.plate});
                    cur = l.landing;
                    break;
                }
    }
    legs.push_back({cur, goal});

    std::set<int> hostiles;
    for (const auto &[from, to] : legs) {
        EngineRoute r = navEngineRoute(from, to);
        std::vector<Vec3f> poly{from};
        if (r.found)
            poly.insert(poly.end(), r.waypoints.begin(), r.waypoints.end());
        else
            poly.push_back(to);
        cost.routeUnits += r.found ? r.lengthUnits : planarDistance(from, to);
        for (size_t i = 0; i + 1 < poly.size(); i++) {
            Vec3f a = poly[i], b = poly[i + 1];
            Vec3f d = b - a;
            d.z = 0.0f;
            float len = d.length();
            int steps = std::max(1, static_cast<int>(len / kRouteCellSize));
            for (int k = 0; k <= steps; k++) {
                Vec3f p = a + (b - a) * (static_cast<float>(k) / static_cast<float>(steps));
                bool onWater = false;
                int faceId = -1;
                floorLevelDispatch(p, &onWater, &faceId);
                if (onWater)
                    cost.waterCellsOnRoute++;
            }
            for (Actor &actor : pActors) {
                if (actor.IsNotAlive() || actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY)
                    continue;
                float t = len > 1.0f ? std::clamp(dot(actor.pos - a, d) / (len * len), 0.0f, 1.0f) : 0.0f;
                Vec3f nearest = a + d * t;
                Vec3f off = actor.pos - nearest;
                off.z = 0.0f;
                if (off.length() <= kCorridorHalfWidth)
                    hostiles.insert(actor.id);
            }
        }
    }
    cost.hostilesNearRoute = static_cast<int>(hostiles.size());
    cost.waterCellsOnRoute = std::max(cost.waterCellsOnRoute, static_cast<int>(best->swimUnits / kRouteCellSize));
    cost.estGameMinutes = cost.routeUnits / kEstWalkUnitsPerGameMinute;
    return cost;
}

}  // namespace mm8replay
