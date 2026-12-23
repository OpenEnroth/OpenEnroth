// SPDX-License-Identifier: MIT
// Part of the MM8 player program (project notes): the engine in serve mode, player-level commands only.
#pragma once

// steward 2026-09-11: the scenario-replay harness, split out of one 20k-line file. Types, constants,
// globals and every function it shares live here; implementation by concern in ScenarioReplay*.cpp;
// GAME_TESTs in GameTests_ScenarioReplay.cpp (coverage) and GameTests_MM8Recon.cpp (recon: measure, no asserts).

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
#include <utility>
#include <vector>

#include <cctype>
#include <magic_enum.hpp>

#include "GameTestCommon.h"

#include "Testing/Extensions/FrameAssertions.h"
#include "Testing/Game/GameTest.h"

#include "ScenarioYaml.h"
#include "NavMeshPlanner.h"

#include "Library/Json/Json.h"
#include "Utility/String/Split.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Data/AwardEnums.h"
#include "Engine/Data/HouseEnumFunctions.h"
#include "Engine/Data/HouseEnums.h"
#include "Engine/Evt/EvtEnums.h"
#include "Engine/Evt/EvtProgram.h"
#include "Engine/Evt/Processor.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/Collisions.h"
#include "Engine/PartyStep.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/BSPModel.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/Renderer/NullRenderer.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Tables/TileTable.h"
#include "Io/Mouse.h"
#include "Engine/Objects/ActorEnums.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/CombinedSkillValue.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Data/DecorationEnums.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Objects/ItemEnumFunctions.h"
#include "Engine/Objects/Monsters.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Snapshots/EntitySnapshots.h"
#include "Library/Snapshots/CommonSnapshots.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/Pid.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Random/Random.h"
#include "Engine/Resources/ResourceManager.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Spells/SpellEnums.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Tables/HostilityTable.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/TransportTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "Library/Platform/Interface/PlatformEnums.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIDialogues.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/ItemGrid.h"
#include "GUI/UI/NPCTopics.h"
#include "GUI/UI/UIChest.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIBranchlessDialogue.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UIPartyCreation.h"
#include "GUI/UI/UISpellbook.h"
#include "GUI/UI/Houses/Shops.h"

#include "Library/Image/Png.h"
#include "Library/Logger/Logger.h"

#include "Utility/Memory/Blob.h"
#include "Utility/Math/TrigLut.h"
#include "Utility/Segment.h"
#include "Utility/String/Ascii.h"
#include "Utility/String/Join.h"

// (Game Explorer epic verifier pipeline phase 4). Generalizes
// hardcoded single-scenario test into a data-driven runner: given a scenario id, it finds and
// parses that scenario's YAML (ScenarioYaml.h), replays its `steps` through `EngineController`
// via a verb dispatch table, and dumps a fork screenshot + facts.json at each `checkpoint`. The
// actual parity comparison against canon (`verify_scenarios.py`) is the next ticket's job - this
// one only has to produce the fork-side half honestly, including saying so when it can't.
//
// Carried forward from (do not delete - these are still exactly the mappings in use,
// just moved into per-verb functions below instead of being inlined in one test body):
// `click-world` would map to a full 3D-world mouse click per game-explorer-scenario-format.md's
// `do`-verb table, but `EngineController` has no world-to-screen projection yet - general 3D
// picking/pathing is the explorer agent's scope (epic phase 3), not this ticket's. Since
// a door's destination is usually unambiguous (exactly one house matches its name), this resolves
// it by name in `houseTable` and calls `enterHouse()` directly - the same top-level function a
// real door's event program (`EVENT_SpeakInHouse`) resolves to - instead of simulating click
// geometry. Likewise `walk-to` drives real forward movement (the same primitive
// `MM8.OutdoorMovement` already proves) rather than replaying the original's recorded route, per
// that doc's "programmatic pathing" alternative for `walk-to`.
//
// New in this ticket: `click-ui` presses the real GUI button by its internal id (or, for buttons
// with no id string, the same `extern GUIButton*` global `GameTests_UIHitboxExport.cpp` already
// uses) rather than clicking raw coordinates. `dialog-choice` calls `selectProprietorDialogueOption()`
// directly - the exact function `UIMSG_SelectProprietorDialogueOption` dispatches to when a real
// dialogue-option button is clicked (those buttons have no id or fixed hitbox at all, since the
// option list is dynamic per house/topic - see game-explorer-hitboxes.md) - driven by
// `GUIWindow_House::listDialogueOptions()[index]`, so it always selects whatever option is
// actually being offered rather than assuming a hardcoded row position.
//
// (combat rung): `press-key` sends the same real hotkeys a player would (RETURN toggles
// turn-based mode, A attacks the closest actor in view - project notes),
// no combat-specific engine hook needed. `encounter-enemy` is the fork's spawn shortcut for "a
// monster is here" (the original's own live encounter needs no equivalent step, see the do-verb
// table in game-explorer-scenario-format.md) - same spawn recipe `GAME_TEST(MM8, Combat)` already
// proved reliable (_viewYaw-aligned, melee range, ac=0 removes to-hit RNG so the fight is decided
// by damage rolls, not miss chance).

// (D20)/(D21): defined further below (outside this file's own anonymous
// namespace, alongside its own explanatory comment) with EXTERNAL linkage - forward declared here,
// also outside the anonymous namespace that follows, so `writeSituationJson`'s `teleporters` block
// (D21, itself inside that namespace) can share the identical same-map-vs-cross-map decision the
// D18/D20 recon tests use without creating a second, ambiguous internal-linkage overload.


namespace mm8replay {

// (visual-coverage registry v1, epic ): how much of this frame each world surface
// actually contributes, measured by differential attribution
// (project notes §2, variant a2) - render the same frame again with a
// surface's own draw call suppressed; the pixels that differ ARE that surface's visible pixels,
// post-occlusion and post-HUD.
struct SurfaceAttribution {
    int totalPx = 0;
    int terrainPx = 0;
    int spritePx = 0;
    int noisePx = 0; // Same-run control: the two consecutive UNsuppressed captures (see `attributeSurfaces`).
};

// --- invariant snapshot ------------------------------------------------------------
// Game-agnostic state a mutation-fuzzer oracle can check for nonsense (negative HP, HP above max,
// NaN/out-of-bounds coords, ...) without any per-scenario knowledge of what the scenario itself
// declared. This is the single place that reads the raw values off `pParty` - `failTraceFacts`
// (human-triage string formatting, e.g. "13/13") and `writeInvariantsJson` below (JSON-numeric
// formatting an oracle can consume without parsing a string) both format the same captured state
// rather than each reading `pParty` a second time.
struct InvariantCharacterState {
    std::string name;
    int hp = 0;
    int maxHp = 0;
    int sp = 0;
    int maxSp = 0;
};

struct InvariantState {
    int gold = 0;
    Vec3f position;
    std::string location;
    bool turnBased = false;
    std::vector<InvariantCharacterState> characters; // active characters only.
};

/**
 * Sets an environment variable of this process, as `setenv` does on POSIX.
 * @param name                      The variable's name.
 * @param value                     The value to store.
 */
inline void replaySetEnv(const char *name, const char *value) {
#ifdef _WINDOWS
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}

/**
 * Removes an environment variable of this process, as `unsetenv` does on POSIX.
 * @param name                      The variable's name.
 */
inline void replayUnsetEnv(const char *name) {
#ifdef _WINDOWS
    _putenv_s(name, "");
#else
    unsetenv(name);
#endif
}

// a test that needs play mode must restore whatever this env var held BEFORE it ran,
// not blindly `unsetenv` it - GAME_TEST execution is one process running many tests in sequence,
// so a bare unsetenv() at teardown silently disables play mode for every LATER test in the same
// process even when the *caller* had set MM8_SCENARIO_PLAY_MODE=1 out-of-process for the whole
// run. Measured live: this exact clobbering (via `ScenarioReplay_PlayModeBanGate`'s and
// `ScenarioReplay_PlayModePreconditionRejectsUnprovenancedSave`'s own bare `unsetenv`) is why
// `ScenarioReplay_QuestIdol`'s door-approach GAP - real and deterministic when the test runs in
// isolation - silently vanished into a trivial "arrived" when run after either of those two in
// the full `MM8.*` corpus: `execWalkTo`'s play-mode walking branch never re-entered at all, so
// the scenario took the legacy non-play-mode fallback (a few blind forward key bursts, no
// distance check, no GAP) instead of actually failing to reach the door. This was mistaken by
// two prior rounds for a shared-`grng`-stream nondeterminism (class) - it is not: the
// corpus "success" was never a real arrival, in either scenario.
class ScopedPlayMode {
 public:
    ScopedPlayMode() : hadPrevious_(std::getenv("MM8_SCENARIO_PLAY_MODE") != nullptr) {
        if (hadPrevious_)
            previous_ = std::getenv("MM8_SCENARIO_PLAY_MODE");
        replaySetEnv("MM8_SCENARIO_PLAY_MODE", "1");
    }
    ~ScopedPlayMode() {
        if (hadPrevious_)
            replaySetEnv("MM8_SCENARIO_PLAY_MODE", previous_.c_str());
        else
            replayUnsetEnv("MM8_SCENARIO_PLAY_MODE");
    }
    ScopedPlayMode(const ScopedPlayMode &) = delete;
    ScopedPlayMode &operator=(const ScopedPlayMode &) = delete;

 private:
    bool hadPrevious_;
    std::string previous_;
};

// same save/restore idiom as `ScopedPlayMode` above, for `MM8_SCENARIO_HONEST_DOORS` -
// lets one GAME_TEST require real player-side door-opening (lever/button faces, not the driver's
// own fiat `switchDoorAnimation`) without leaking that requirement into every later test sharing
// this process (`openIndoorDoorIfClosed` reads the env var fresh each call, not memoized, so this
// scoping actually takes effect - see its own comment).
class ScopedHonestDoors {
 public:
    ScopedHonestDoors() : hadPrevious_(std::getenv("MM8_SCENARIO_HONEST_DOORS") != nullptr) {
        if (hadPrevious_)
            previous_ = std::getenv("MM8_SCENARIO_HONEST_DOORS");
        replaySetEnv("MM8_SCENARIO_HONEST_DOORS", "1");
    }
    ~ScopedHonestDoors() {
        if (hadPrevious_)
            replaySetEnv("MM8_SCENARIO_HONEST_DOORS", previous_.c_str());
        else
            replayUnsetEnv("MM8_SCENARIO_HONEST_DOORS");
    }
    ScopedHonestDoors(const ScopedHonestDoors &) = delete;
    ScopedHonestDoors &operator=(const ScopedHonestDoors &) = delete;

 private:
    bool hadPrevious_;
    std::string previous_;
};

constexpr float kClickWorldReachOfTheCards = 1200.0f;

// The point of a door's own face nearest `from` - its corners, falling back to its centroid for a
// row with no vertex data. See `EntranceInfo::faceVertices` for why the centroid is not enough.
struct EntranceInfo;

// (epic P3): one entrance FACE's own real geometry - the engine's own event/face/
// vertex/plane data, never a hand-placed waypoint. `stairRun`/`footPoint` answer "is there a
// connected walkable run from this face down to the ground, and if so where does it end" -
// left `reachable_on_foot` checked against the DOOR's own (possibly raised) z, which is
// why it could read false right next to a route that got within 185-189 units: this struct checks
// reachability against the GROUND-level foot point instead, and always carries the numeric
// `distanceToReachableSet` alongside the boolean so the two can never silently disagree again.
struct EntranceInfo {
    int modelId = -1;
    int faceId = -1;
    std::string houseName;
    int eventId = 0;
    Vec3f centroid{};
    Vec3f normal{};   // `BLVFace::facePlane.normal` - unit, points away from the model (the approach side)
    float z = 0;
    // steward 2026-09-10: the face's OWN corners. A door face is metres across and often steeply
    // inclined, so its centroid can be nowhere near its nearest reachable part - measured on
    // Ravenshore's Smuggler's Cove, whose centroid sits at (-22527,-11243,447) on a cliff, 532 units
    // from the closest walkable ground, while the same face reaches down to (-22527,-10736,1) on the
    // beach, 39 units away. Every distance and foot-point decision uses the nearest corner instead.
    std::vector<Vec3f> faceVertices;

    // (N5): `stairRunFound`/`stairRun` are retired - the navmesh's own route to
    // `footPoint` already climbs any stairs/ramp needed (multi-waypoint, elevation-aware A*), so
    // there is no separate "foot of the stairs vs the door itself" distinction left to record.
    // Kept as always-false/empty rather than removed outright: `climbEntranceStairIfNeeded`
    // (ScenarioReplayWalker.cpp) still reads them and short-circuits cleanly on `false`.
    bool stairRunFound = false;
    std::vector<Vec3f> stairRun;
    Vec3f footPoint{};  // nearest walkable navmesh point in front of the door face; == centroid for a boat
    bool footPointBodyFits = false;  // true whenever `footPoint` came from a real navmesh snap (the mesh is
                                      // already built to the party's own radius/height, `NavMeshPlanner.h::Params`)

    bool reachableOnFoot = false;
    float distanceToReachableSet = 0;  // 0 when reachableOnFoot; else the real gap, never fudged to agree
    // False on an indoor exit row: there is no outdoor navmesh reachability query for this row, so
    // `reachableOnFoot`/`distanceToReachableSet` were never computed and must not be read as
    // "unreachable" - a dump reports the difference instead of printing a false verdict.
    bool reachabilityComputed = true;
    float swimUnits = 0;  // (D22): >0 when the navmesh's own path to this entrance crossed water
    float unprotectedSwimUnits = 0;  // >0 when the only route crosses this much water and the party has no protection from it
};

// (epic P4 - indoor sector/portal graph export): the engine ALREADY holds a
// navigation graph indoors (`IndoorLocation::pSectors`, `Indoor.h`) - `buildIndoorGraph` (defined
// below, alongside the engine walk probe `engineProbeMove` it's built from) reads it, it
// does not rebuild it. A sector's `portalIds` are the edges (the sector on the far side of a
// portal face, `BLVFace::sectorId`/`backSectorId` - whichever isn't this sector); a door's own
// `pFaceIDs`/`pSectorIDs` say which faces/sectors it joins, and `state` is read straight off
// `BLVDoor::state` (`DoorState`, `FaceEnums.h`) - never a harness-guessed open/closed
// interpretation, since that enum's own comment warns its names are non-intuitive ("most closed
// doors are DOOR_OPEN..."). Same schema FAMILY as P1/P3's outdoor structs (see this ticket's own
// Linear comment for the field-sharing statement), but not identical: outdoors has no notion of a
// sector or a portal, and indoors has no `reachable_on_foot`-style long-range field yet (P5's job).
struct IndoorPortalEdge {
    int faceId = -1;
    int toSectorId = -1;
};

struct IndoorSectorInfo {
    int sectorId = -1;
    std::vector<int> floorFaceIds;
    float floorZMin = 0;
    float floorZMax = 0;
    std::vector<IndoorPortalEdge> portals;
    Vec3f walkablePoint{};
    bool walkablePointBodyFits = false;  // engine-checked (`engineProbeMove`), not assumed from geometry alone
};

struct IndoorDoorInfo {
    uint32_t doorId = 0;
    Vec3f position{};  // centroid of the door mesh's own vertices (`BLVDoor::pVertexIDs`)
    std::vector<int> faceIds;
    std::vector<int> sectorIds;
    std::string state;  // `magic_enum::enum_name(BLVDoor::state)`, verbatim
};

struct IndoorGraph {
    std::string mapName;
    std::vector<IndoorSectorInfo> sectors;
    std::vector<IndoorDoorInfo> doors;
};

extern std::vector<std::string> g_extraAffordances;  // defined in ScenarioReplayState.cpp
// One tick of `walkForward` moves the party about this far on open ground - measured off
// `movement-log.ndjson`, which `walkForward` writes one row per tick: consecutive rows on the
// temple's own floor sit 77-78 units apart, and the same outdoors on the pyramid ramp. Only a
// budget here (how many frames a probe may hold the key for a given distance) - never a rule.
constexpr float kUnitsPerWalkTick = 78.0f;

// The engine's own answer to "what happens if the party walks from here that way".
// `simulatePartySteps` (src/Engine/PartyStep.h) runs the real movement tick - the same
// `ODM_ProcessPartyActions`/`BLV_ProcessPartyActions` a held key runs every frame: floor, slope,
// water, collision, gravity, the lot - from `from`, facing `toward`, with the key held until the
// party has covered `maxDistance` or stops making ground, then released and followed by the frames
// a real release gets, so a fall lands before the verdict is read. The party's real pose is
// untouched and nothing the walk would have triggered fires. Every "can the party get there"
// question in this file goes through this one call - the flood edge, the local field, the free-
// direction scan, the ledge guard, the body-fit check - so nothing here re-derives a movement rule.
struct EngineMoveProbe {
    Vec3f position{};       // where the engine's own movement tick leaves the party
    float traveled = 0.0f;  // planar distance actually covered
    bool onWater = false;   // the engine's floor query at `position`
    bool blocked = false;   // covered less than half of `maxDistance` (a wall, a slope it slides on, a shore),
                            // or the walk ran into the edge of the map
    bool airborne = false;  // still falling when the frames ran out - a drop with no floor in reach
    int fallDamage = 0;     // the fall the engine would have charged for (its own rule, not a threshold here)
    int faceEvent = 0;      // a pressure plate / trigger face the walk would have stepped on
    int floorFaceId = -1;   // floor face under `position` (outdoors -1 = plain terrain)
    bool noFloor = false;   // `from` is outside the level's floor geometry - nothing was simulated
    Pid collidedWith{};     // what stopped the walk (falsy if nothing pressed back)
    Vec3f collidedAt{};     // where the party was when it first pressed against `collidedWith`
    float expectedTravelPerTick = 0.0f;  // one held-key frame on open ground, by the engine's own speed formula

    // A step the party can take and stand on afterwards: not stopped, not left falling, not hurt.
    bool passable() const { return !noFloor && !blocked && !airborne && fallDamage == 0; }
};

constexpr int kProbeSettleTicks = 30;  // frames allowed for a fall to land after the keys go up

struct EdgeVerdict {
    bool blocked = true;
    float height = 0.0f;    // floor height at the destination cell (its placement when blocked)
    bool onWater = false;   // ...and whether that floor is water
    int floorFaceId = -1;
    EngineMoveProbe probe;  // the walk itself, for a caller that wants to know what stopped it
};

// (AC6), REPURPOSED by (P3): floods outward from the party's own position using
// the exact same frontier-following height rule `walkRoute`/`walkFinalApproach` use (AC2): a
// cell's height is only known once the search reaches it, queried at "the cell we're standing on,
// plus one step". The flood is not aimed at any one house - it is the same shared reachable set
// for every entrance's own foot point (`entranceTableForCurrentMap` calls this exactly
// once per map, not once per house).
//
// OWN prior use of this grid is retired: it compared a cell's flooded height against a
// house's raw, possibly-RAISED door z, which is exactly why the same run could report "the best
// reachable cell is 185-189 units from the Abandoned Temple door" (measured by a DIFFERENT, later,
// party-local grid, at a DIFFERENT point in the walk) alongside `reachable_on_foot: false` (this
// grid, checked against the door's own elevated z, at the party's ORIGINAL position) - two
// genuinely different fields, at two different times, checked against two different points, never
// checked against each other. checks this SAME grid against each entrance's GROUND-level
// foot point instead (see `computeStairRun` below), once, and always emits `distance_to_reachable_set`
// alongside the boolean so the two can never again read as contradictory without a number to show it.
// This is the map-scale ("can the party reach this named place AT ALL") member of the frontier-
// following grid family; `sampleTraversabilityField` below is the LOCAL, fine-grained
// member (~1600-3200 units around one point) - deliberately too small on its own to answer a
// question about an entrance that can be tens of thousands of units away, which is why P3 still
// uses this grid for reachability and only calls `sampleTraversabilityField` for the narrower
// "does the party's own body fit AT the foot point" corroboration (see `footPointBodyFits`).
struct ReachabilityGrid {
    Vec3f mid{};
    int span = 0;
    float cell = 0;
    std::vector<float> height;
    std::vector<char> seen;
    std::vector<char> onWater;     // (D22): true when this cell is a TILE_WATER swim cell
    std::vector<float> swimUnits;  // cumulative distance swum along the BFS path that first reached this cell

    int index(float worldX, float worldY) const {
        int n = 2 * span + 1;
        int i = std::clamp(static_cast<int>(std::lround((worldX - mid.x) / cell)) + span, 0, n - 1);
        int j = std::clamp(static_cast<int>(std::lround((worldY - mid.y) / cell)) + span, 0, n - 1);
        return i * n + j;
    }
};

// `outParent` (idol-run 2026-09-08): the BFS tree this flood already builds, kept instead of thrown away -
// cell -> the cell it was first reached from, -1 at the seed. That is a complete path back to the
// seed from anywhere the flood reached.
// One teleporter pad's own XY footprint - see `teleporterPadBoxes`.
struct PadBox { float x0, x1, y0, y1;     int eventId = 0;  // which pad this footprint belongs to (idol-run 2026-09-08)
};

// off by default (zero behavior/log-volume change for every other test). A recon test
// flips this on for the scope of its own `execGoTo` call to make the indoor walker print a
// `[SECTORTRACE]` line naming the start/goal sector of every leg it takes - kept behind a flag
// this time so it doesn't need to be re-added and re-deleted by hand for the next recon that
// needs it.
extern bool g_reconLogSectorRoute;  // defined in ScenarioReplayState.cpp
// === The pad graph (idol-run 2026-09-08) =====================================================
// Dagger Wound Island is not one walkable surface with some water on it - it is a handful of dry
// components joined by teleporter pads, and MM8 means it that way: swimming drains 10% of max HP
// every 128 ticks, so the pads ARE the roads. A flood over the map cannot express that, which is
// why a plan that walked toward a goal on another island either found no dry route or wandered
// onto a pad mid-leg and was thrown somewhere else entirely (measured: the idol plan rode a pad
// backwards and landed 22359 units from the door it was walking to).
//
// So the graph is explicit: nodes are "wherever the party can dry-walk from here", edges are pads
// (plate -> landing) that are open right now, and the search is a bounded BFS over them. Both the
// pad list and the gate state come from the same places `situation.json`'s own `teleporters` block
// reads - the map's own pressure-plate faces and `Character::CompareVariable` on the event's first
// `EVENT_Compare` - so the graph can never disagree with the card about which pads are usable.
struct PadLink {
    int eventId = 0;
    Vec3f plate{};    // the averaged plate position; `resolveTeleporterPadByName` picks the real aim point
    Vec3f landing{};
    bool open = false;
    std::string gate;  // the guard instruction's own text ("If(QBits[227])"), empty when there is none
    std::vector<Vec3f> faces;  // every face of this pad - a pad is a plate plus its ramp(s), and the
                               // ramp is what a party standing below it can actually step onto
};

extern std::map<std::pair<int, int>, int> g_componentLabel;  // defined in ScenarioReplayState.cpp
extern MapId g_componentMapId;  // defined in ScenarioReplayState.cpp
extern bool g_componentDryOnly;  // defined in ScenarioReplayState.cpp
extern std::vector<std::pair<int, int>> g_padLandingHistory;  // defined in ScenarioReplayState.cpp
extern MapId g_padLandingHistoryMapId;  // defined in ScenarioReplayState.cpp
// === Local traversability field (epic S1a6) ================================
// `computeReachabilityGrid` above is GLOBAL and COARSE (500-unit cells over +-45000 units) - meant
// to answer "can the party reach this NAMED place at all", not "what does the ground right here
// look like". A doorway, a stair tread or the gap around a decoration are all sub-cell at 500
// units - the party's own collision radius is far smaller than one cell. This is the fine-grained
// counterpart: a small grid (default 64x64 cells of 50 units, ~3200x3200 units) around the
// party's CURRENT position. Same flood-fill shape and frontier-following height rule as
// `computeReachabilityGrid` (deliberately - one navigation-grid idiom in this file, just
// parameterized finer, not a second independently-invented passability model), extended with the
// per-cell/per-edge detail a local planner needs: `body_fits` and all 8 outgoing edges per cell,
// not just the one edge the flood happened to expand through.
//
// Per this ticket's own binding rule, every value below is engine-sourced:
//  - floorZ/onWater: `ODM_GetFloorLevel` queried at "the cell we came from, plus one step" - same
//    frontier-following rule as `computeReachabilityGrid`, so a stair tread a fixed-z sample would
//    hide is still visible here.
//  - bodyFits: `engineProbeMove(cell, cell, 0.0f)` - `maxDistance=0` makes the derived velocity
//    zero too (see `engineProbeMove`'s own dt-cancelling comment), so this is a pure STATIONARY
//    collision resolution, not a movement attempt: "would the party's own body be pushed out of
//    this position" - exactly the "engine's own stationary check" this ticket's spec names as the
//    alternative to a moving probe.
//  - steppable[dir]: `probeFloodEdge(from, neighbour, cellSize, floorZ).blocked`, for each of the 8
//    neighbours, from the cell's own position - probed regardless of whether the flood already
//    reached that neighbour some other way, so a cell explored from the north still reports
//    whether its west edge is blocked too. A step the engine lets the party take and stand on:
//    a wall, a slope it slides on, a drop it would fall from, and a ceiling its body does not fit
//    under (the collision pass checks the head sphere) all read as blocked here.
struct TraversabilityCell {
    bool seen = false;
    float floorZ = 0.0f;
    bool onWater = false;
    float swimUnits = 0.0f;  // (D23): cumulative distance swum along the flood's own path
                              // that first reached this cell - mirrors ReachabilityGrid::swimUnits
                              // (computeReachabilityGrid, D22), same idiom, same file.
    bool bodyFits = false;
    std::array<bool, 8> steppable{};        // index = direction, see kTraversalDi/kTraversalDj
    std::array<Pid, 8> steppableBlocker{};  // collision_state.pid for a blocked direction (falsy if steppable)
};

struct TraversabilityField {
    Vec3f center{};
    int halfSpan = 0;  // grid is n() x n() cells, n() = 2*halfSpan
    float cell = 0.0f;
    std::string map;
    double sampleMs = 0.0;
    std::vector<TraversabilityCell> cells;  // row-major, size n()*n()

    int n() const { return 2 * halfSpan; }
    int index(int i, int j) const { return i * n() + j; }
};

// Same 8-neighbour enumeration `computeReachabilityGrid`'s own (di, dj) loop uses, flattened into
// an indexable order so a cell's edges can be named consistently in the emitted artifact.
constexpr int kTraversalDi[8] = {-1, -1, -1, 0, 0, 1, 1, 1};

constexpr int kTraversalDj[8] = {-1, 0, 1, -1, 1, -1, 0, 1};

constexpr int kTraversabilityHalfSpanCells = 32;  // 64x64 grid

constexpr float kTraversabilityCellSize = 50.0f;  // ~3200x3200 units around the party

// === Contact geometry (epic P2) =============================================
// gave "stuck" a bare id (`face#24 of model#104`); a human does not see an id, they see a
// wall - its length, which way it runs, where it ends. `ContactGeometry` is the decoded, described
// form of a `collision_state.pid`, built once (`buildContactGeometry` below, defined alongside
// `describeCollision` since it decodes the exact same Pid) and shared by three renderings: the
// one-line form (`describeCollision`'s existing callers), the full form with the face's own
// polygon (`movement-log.ndjson`), and the compact words/numbers-only form the situation brief
// gets (`compactContactJson` below) - the brief never sees a raw vertex array, per the epic's
// standing "machine plans, model chooses" rule.
struct ContactGeometry {
    std::string kind = "none";  // "none" | "face" | "decoration" | "actor" | "object"

    // kind == "face": geometry straight from the engine's own BLVFace/BSPModel, never re-derived.
    int modelId = -1;
    int faceId = -1;
    std::string houseName;
    std::vector<Vec3f> vertices;
    Vec3f normal{};
    float extentXY = 0.0f;  // longest side of the face's own bounding box in the XY plane
    float extentZ = 0.0f;   // the face's own bounding box Z extent
    std::string polygonType;
    int sectorId = -1;  // kind == "face" indoors only (`BLVFace::sectorId`) - -1 outdoors
    int doorId = -1;    // kind == "face" indoors only, when the face belongs to a door's own mesh

    // kind == "decoration": the engine's own collision cylinder (`CollideOutdoorWithDecorations`'s
    // own `desc->uRadius`/`desc->uDecorationHeight`), not a harness guess at the sprite's footprint.
    std::string decorationName;
    float decorationRadius = 0.0f;
    float decorationHeight = 0.0f;

    // kind == "actor": `Actor::GetActorsRelation` (the same hostility check
    // `fightBlockingActorIfHostile` already uses) and `pActors[i].hp`/`MonsterInfo::hp`, not a
    // harness name list.
    std::string actorName;
    std::string hostility;
    int actorHp = 0;
    int actorMaxHp = 0;
    // (epic C10): the raw `pActors` slot id, same value `nearby[].index` already
    // reports - own diagnosis found MANY distinct actors sharing one display name
    // ("Lizardmen Warrior A" x6 in one round), indistinguishable to the model without this. Folded
    // into `oneLine` below so every existing consumer (`blocked_by`, the stall diagnostic, this
    // struct's own `contact.description`) gets the fact for free, no separate field to thread through.
    int actorIndex = -1;

    std::string oneLine = "none";  // `describeCollision`'s existing rendering
};

// (AC2): "which way do I go around" - the nearest direction the ENGINE's own collision
// pass (`engineProbeMove`, the same primitive traversability field samples per cell/edge)
// says the party can actually move, evaluated live at the contact position (never a cached field
// snapshot - see `nearestFreeDirection`'s own comment for why a stale sample cannot be trusted
// here).
struct FreeDirection {
    bool found = false;
    float bearingDeg = 0.0f;  // world-space compass bearing, `yawToward`'s own atan2 convention: 0 = +X axis, 90 = +Y axis
    float distance = 0.0f;    // how far the engine lets the party move that way before it counts as blocked again
    // (epic C8): the absolute endpoint `engineProbeMove` itself reached choosing
    // this direction (`probe.position`) - carried alongside `bearingDeg`/`distance` so a consumer
    // can hand it straight to `walk-toward` as an x/y waypoint instead of re-deriving a point from
    // the bearing with its own trig (which `nearestFreeDirection`'s ring-doubling and per-direction
    // "farthest achieved wins" logic below cannot be reproduced by a bearing+distance alone).
    float x = 0.0f;
    float y = 0.0f;
};

// --- corridor: actors on the way to the model's current destination (epic C11)
// Founder's own framing: "the model should SEE, ahead of time, a friendly creature on
// its path and route around it in advance - but those creatures also move, so the route must be
// re-checked". `computeCorridor` is the read-only engine accessor this needs: live actor positions
// and (own new read - `Actor::velocity`, never queried by this file before) motion,
// projected onto the straight line from `from` to `to`. No pathfinding, no prediction - every
// field is the engine's OWN state at the moment of the call, same "not predicted, just reported"
// rule `nearest_free_direction` above already follows.
//
// The destination is whichever `walk-toward`/`walk-via` leg is ACTIVE or was last run
// (`g_corridorGoal`/`g_corridorGoalValid`, set by both `execWalkToward` and `execWalkVia` below) -
// this ticket's own scope reduction from the card's broader "current destination" language (a
// named `reachable`/`houses` entry with no walk-toward/via run yet has no engine-resolved position
// to project onto without a second lookup this ticket doesn't add): `corridor` is `null` until the
// first `walk-toward`/`walk-via` of the replay, same "present but null beats absent" convention
// `contact`/`walk_toward` already use.
struct CorridorActor {
    int index = -1;
    std::string name;        // display name + engine index, same "#N" idiom `WalkTowardDetour::around` uses
    bool hostile = false;
    float distAlong = 0.0f;  // units along the from->to line, 0 at `from`
    std::string side;        // "left" | "right" of the from->to direction of travel
    float offset = 0.0f;     // perpendicular distance from the line, always >= 0
    bool moving = false;
    std::string headingRelPath;  // "toward" | "away" | "along" - see below
    // The engine's own absolute position, same "hand the model a real point, not just a bearing"
    // reasoning `nearest_free_direction`'s own x/y already established - a `walk-via`
    // waypoint needs an actual coordinate to route around, not just a relative dist_along/offset.
    float x = 0.0f;
    float y = 0.0f;
};

// Half-width of the corridor tunnel actors must fall within to count as "on the path", and also
// the "within N units" radius `execWalkVia`'s own corridor-changed check reuses (one knob, not
// two) - a round number bigger than a real actor's own collision radius plus the party's, smaller
// than the events channel's 500-unit hostile-range default so a corridor actor is a narrower,
// more specific fact than "is merely somewhere nearby".
constexpr float kCorridorHalfWidth = 300.0f;

// How many of the nearest (by dist_along) corridor actors this reports - same byte-budget
// discipline own `detours`-count trim already established for this card.
constexpr int kCorridorCap = 8;

// Below this speed an actor counts as not moving - `Actor::velocity` is exactly 0 for a genuinely
// idle actor (no separate "is this actor animating" flag needed); a small positive floor guards
// against float noise, not against any measured non-zero idle speed.
constexpr float kCorridorMovingThreshold = 5.0f;

extern Vec3f g_corridorGoal;  // defined in ScenarioReplayState.cpp
extern bool g_corridorGoalValid;  // defined in ScenarioReplayState.cpp
extern Vec3f g_corridorFrom;  // defined in ScenarioReplayState.cpp
extern bool g_corridorFromValid;  // defined in ScenarioReplayState.cpp
// --- route: an engine-computed waypoint list toward the model's current destination (
// epic C12). Founder's own widening of the epic's "no mechanism of our own" rule: route
// computation is a strict PRIMITIVE of a recurring situation (getting from A to B through a
// populated world), not a decision mechanism - the model still decides WHICH destination, whether
// to follow the route at all, and when to fight/flee/talk/enter instead. The navmesh planner
// (`NavMeshPlanner.h`) is the sole producer of this route today - one navmesh query from wherever
// the party stands, translated into this same shape so the rest of the walk verb stays planner-
// agnostic.
// No persistent world map beyond one call - a caller wanting a longer route replans from
// wherever the party ends up.
struct EngineRoute {
    bool found = false;
    std::vector<bool> waypointNeedsJump;  // navmesh research 2026-09-27
    bool navFirstIsApproach = false;      // navmesh research 2026-09-27
    // Real waypoints only (turns), EXCLUDING the start point - collapsed from the field's own
    // one-cell-per-hop chain (50-unit grid cells) via a collinearity filter, so a real route reports
    // a handful of navigational decision points, not dozens of near-identical grid hops.
    std::vector<Vec3f> waypoints;
    float lengthUnits = 0.0f;
    // True when the navmesh's own A* search fell back to its best-frontier result (the goal
    // itself was off-mesh/unreachable) - the route makes real progress but doesn't reach `goal`
    // outright; a caller executing it should expect to replan again once it runs out.
    bool truncated = false;
    // no dry route exists; this is the bounded wet one, crossed in a committed leg (see `kMaxWadeUnits`).
    bool wade = false;
    // the goal has no navmesh polygon of its own (a wall button, a ledge point, a chest above the floor).
    // The planner snaps it to the nearest ground; the walker finishes with an engine-probed straight approach.
    bool goalOffMesh = false;
    std::vector<int> plannedAround;  // non-hostile actor indices this route runs near (
                                      // own `computeCorridor`, reused verbatim - see definition below)
    double planMs = 0.0;
    int probes = 0;
    // Doors on the path this route crosses that read DOOR_CLOSED at plan time, straight from the
    // navmesh planner's own `Path::doorsOnPath`.
    std::vector<uint32_t> closedDoorIdsAlongRoute;
    std::vector<Vec3f> closedDoorCrossings;  // parallel to the above - where the route first enters each door's slab
    std::vector<bool> closedDoorFaceOnly;    // parallel - the planner saw this door only through its slab faces (see Path::doorFaceOnly)
    int behindClosedDoor = -1;  // set by the plan-time door check when the only route runs through this door and it cannot be opened honestly
    // Parallel to `waypoints` - true for a waypoint that is a drop link the navmesh planner's own
    // `Path::legIsDrop` flagged (a real vertical drop is the route, not a wall to slide along).
    std::vector<bool> waypointIsRouteDrop;
};

extern float g_situationHostileRangeR;  // defined in ScenarioReplayState.cpp
// a hostile close enough to actually interfere with a walk (see
// `firstInterferingEvent`'s own comment) - smaller than, and tracked SEPARATELY from,
// `g_situationHostileRangeR`'s wider "known about" bubble. Tracking this as its own
// edge-triggered set (below), rather than reading `dist` off the (possibly much older)
// `g_situationHostileRangeR`-crossing event, is what makes the interference check accurate: a
// hostile first seen at ~500 units and never re-reported doesn't silently stay "too far" forever
// as the party closes in (measured: MM8.WalkTowardStepUntilEvent fell through to a real physical
// `blocked` collision against the exact actor its own event never qualified).
constexpr float kHostileInterferenceDist = 250.0f;

struct EventBaseline {
    bool seeded = false;
    std::string mapName;
    std::string screenName;
    std::vector<int> memberHp;
    std::set<std::pair<int, int>> heldConditions;  // (party member, Condition) pairs held at the last look
    std::set<int> setQBits;
    bool partyLow = false;  // party hp was below half at the last look, so the hp-low event fires once per crossing
    // Actor ids currently within range and hostile - deliberately NOT part of the snapshot/resume
    // ctx sidecar below: actor ids/pointers aren't stable across a save/load round-trip (
    // episode 6 precedent, the same reasoning `ReplayContext::combatEnemy` above is exempt for) -
    // reseeded fresh from live state at the resume moment instead, never rehydrated by id.
    std::set<int> inRangeHostiles;
    // the SAME idea, one tier closer - which of `inRangeHostiles` have ALSO crossed the
    // narrower `kHostileInterferenceDist`. Diffed separately in `observeEvents` so an actor that
    // entered the wide bubble long ago still gets its own fresh, accurate event the moment it
    // later crosses the interference distance too.
    std::set<int> interferingHostiles;
};

extern EventBaseline g_eventBaseline;  // defined in ScenarioReplayState.cpp
extern std::vector<std::string> g_pendingEvents;  // defined in ScenarioReplayState.cpp
// the engine-read cause of the most recent hp loss ("drowning" / "burning" / a monster's
// internal name / "damage"), kept because the engine revives a wiped party within the same tick and
// erases the evidence - `observeEvents` records it at the moment of loss for the death report.
extern std::string g_lastDamageCause;  // defined in ScenarioReplayState.cpp
// (epic C10): one bounded sidestep `execWalkToward` performed on its OWN behalf,
// around a non-hostile actor - reported so the card can tell the model what already happened
// (never told to re-do a sidestep the primitive already did), not to explain the mechanism.
struct WalkTowardDetour {
    std::string around;  // display name + engine index, e.g. "Lizardmen Warrior A #138"
    std::string side;    // "left" | "right", relative to the party's facing at the moment of the step
};

// --- walk-toward's own result (epic C3) - reported alongside `events`, not a
// gameplay-affecting global: the last `walk-toward` step this replay ran, machine-readable both
// here (`situation.json`) and via `execWalkToward`'s own `*gapReason` summary line.
struct WalkTowardOutcome {
    bool ran = false;
    std::string target;
    std::string stoppedBecause;  // "event" / "tick_limit" / "arrived" / "blocked"
    std::string eventType;       // set when stoppedBecause == "event"
    std::string blockedBy;       // set when stoppedBecause == "blocked" - same `describeCollision`
                                  // naming `stall_cause=` already uses (face/model/actor)
    float distanceClosed = 0.0f;
    float distanceRemaining = 0.0f;
    int ticksElapsed = 0;
    int maxTicks = 0;
    // (C4): 0 unless the driver gave `execWalkToward` a ReplayContext - it then fights via
    // `fightBlockingActorIfHostile` (`runWalkViaLeg` only fights when given a context), so a
    // hostile blocking a `walk-toward` leg is fought only then (and never with `disable_auto_fight`).
    int fightsFought = 0;
    // (epic C10): every bounded sidestep this leg performed around a non-hostile
    // actor, in order - always present (possibly empty), same "present, never omitted" convention
    // `events`/`contact` already use. A hostile actor never appears here - see `execWalkToward`.
    std::vector<WalkTowardDetour> detours;
};

extern WalkTowardOutcome g_lastWalkToward;  // defined in ScenarioReplayState.cpp
// (epic C11): result of the last `walk-via` this replay ran, alongside
// `walk_toward`/`attack` - same "present but null beats absent" convention. `detours` is trimmed to
// a bare count for the same byte-budget reason own `walk_toward.detours` was ([[]]
// measured the full per-sidestep list over `BYTE_BUDGET`); the refreshed corridor itself is never
// duplicated here either - it's already the top-level `corridor` key (`g_corridorGoal` tracks
// whichever leg is current/was last attempted), so the model reads it from there, once.
struct WalkViaOutcome {
    bool ran = false;
    int legsDone = 0;
    int legsTotal = 0;
    std::string stoppedBecause;  // "arrived" | "event" | "tick_limit" | "blocked" | "corridor-changed"
    std::string eventType;
    std::string blockedBy;
    std::vector<WalkTowardDetour> detours;
    float distanceClosed = 0.0f;
    float distanceRemaining = 0.0f;
    std::vector<Vec3f> remainingWaypoints;  // not-yet-reached waypoints, INCLUDING the interrupted one
};

extern WalkViaOutcome g_lastWalkVia;  // defined in ScenarioReplayState.cpp
// `walk-route`'s own result (C12) - alongside `walk_toward`/`walk_via`, same "present but
// null beats absent" convention. `replanned`/`replans` are this verb's own new signal: a route is a
// proposal against a snapshot of the world, so a live actor entering the CURRENT leg's corridor
// (C11's own `corridor-changed` check, reused verbatim per-leg) triggers a bounded re-plan from
// wherever the party actually is, rather than failing the whole call.
struct WalkRouteOutcome {
    bool ran = false;
    int legsDone = 0;
    int legsTotal = 0;
    std::string stoppedBecause;  // "arrived" | "event" | "tick_limit" | "blocked" | "replan_failed" |
                                 // "no-route" (zero legs planned, goal still far)
    std::string eventType;
    std::string blockedBy;
    std::vector<WalkTowardDetour> detours;
    float distanceClosed = 0.0f;
    float distanceRemaining = 0.0f;
    std::vector<Vec3f> remainingWaypoints;
    bool replanned = false;
    int replans = 0;
    double planMs = 0.0;
    int probes = 0;
    float gameMinutes = 0.0f;  // idol-run 2026-09-09: the game time this call cost - the exhaustion clock's own unit
    // (PM tick 5): the LAST plan's own verdict - false when the navmesh planner could not
    // reach the true goal and the call's own `arrived` is really "arrived at the planner's
    // best-effort partial route", not the requested destination. See `execWalkRouteOnce`'s own
    // `routeReachesGoal` comment.
    bool routeReachesGoal = true;
};

extern WalkRouteOutcome g_lastWalkRoute;  // defined in ScenarioReplayState.cpp
extern int g_localFieldRoutesBuilt;  // defined in ScenarioReplayState.cpp
// --- `go-to` (steward 2026-09-09): the travel verb that owns the whole journey -------------------
// The legs/head split (founder word, 2026-09-09): the model names a PLACE, and the engine does
// every part of getting there - the route, the teleporter pads between islands, the door between
// maps, the stair up to a raised door, the replans, a blocker standing in the way - and comes back
// with ONE worded reason when it cannot. Measured before this verb existed: a model spent 85% of
// its rounds re-issuing walks, oscillated 270 units from a pad for forty rounds, and walked at a
// pad's own coordinates instead of naming the place beyond it. None of those are decisions a
// player makes; a player thinks "go to Backdoor of Abandoned Temple" and arrives, or learns why not.
struct GoToOutcome {
    bool ran = false;
    std::string target;          // the name as given
    std::string resolved;        // what it resolved to, on the map it was resolved on
    std::string kind;            // "door" | "map" | "chest" | "pad" | "face" | "point" | "actor" | "place"
    std::string stoppedBecause;  // "arrived" | "time_budget" | "wall_clock" | "stuck" | "hostile" |
                                 // "no-route" | "screen" | "unresolved" | "died" (the
                                 // party was killed on the way and the engine revived it elsewhere) |
                                 // "budget_reached" (the `max_game_ticks` slice ran out; not a refusal)
    std::string reason;          // one worded sentence the model can act on
    std::string eventType;       // the engine event that stopped the walk when stoppedBecause is "event"
    float distanceRemaining = 0.0f;
    float distanceClosed = 0.0f;
    int iterations = 0;
    int legs = 0;
    int replans = 0;
    int fights = 0;
    int damageTakenStops = 0;  // iterations whose walk leg ended on a `damage-taken` event (0 above the hp floor)
    int padsRidden = 0;
    int doorsTaken = 0;
    bool mapChanged = false;
    std::string startMap;
    std::string endMap;
    float gameMinutes = 0.0f;
    double wallMs = 0.0;
    std::string hpLost;  // per member, empty when nobody lost hp
    std::string drownLost;  // per member, hp the drowning ticks took on this walk, empty when none
    std::string lavaLost;   // per member, hp the lava ticks took on this walk, empty when none
    int continuations = 0;  // card-lane re-issues after a progressing time_budget/wall_clock stop
};

extern GoToOutcome g_lastGoTo;  // defined in ScenarioReplayState.cpp

// (H0): the engine's own per-tick reflexes, switched on per replay by `setup: reflexes`. Off by default, so
// no card that does not ask for them changes outcome. `potionBelowHpPct` 0 means no potion reflex.
struct ReflexSettings {
    bool enabled = false;
    bool attackInReach = false;
    int potionBelowHpPct = 0;
    bool turnBasedOnEncounter = false;  // a walk stopped by a hostile also enters turn-based mode
    int actions = 0;  // drinks and swings `reflexTick` made since these settings were last set
    int turnBasedEncounterActor = -1;  // pActors index of the hostile whose encounter already tried turn-based
    int h1DrankMember = -1;  // party index of the member an H1 drink treated, which the potion reflex leaves to the next pause
};
extern ReflexSettings g_reflexes;  // defined in ScenarioReplayState.cpp
// (executor, `MM8_SCENARIO_EXECUTOR=1`, off by default): a fight event the H0 reflexes did not answer pauses the
// plan, as `STOPPED reason=interrupt`, instead of ending the walk. `g_pendingInterrupt` is the event kind until the driver takes it.
extern bool g_executorMode;  // defined in ScenarioReplayState.cpp
extern bool g_goToStopsOnHit;  // `execGoTo` sets it under the executor or for the player's go-to on real hp so `firstInterferingEvent` stops a leg on the first hit
extern bool g_playerGoTo;  // the step running is the player's own `go-to` verb, not the walk inside a macro
// the living body the player's go-to refused to press an invisible party against (a touch ends Invisibility), empty when none.
extern std::string g_bodyAheadOfInvisibleParty;
extern DialogueId g_lastChosenTopic;  // the NPC topic the last `dialog-choice` selected
extern std::string g_pendingInterrupt;  // defined in ScenarioReplayState.cpp
// test-only: `execMacroRetreat` calls this after each party turn with the turn count. Null in production.
extern std::function<void(int turns)> g_retreatTurnHook;  // defined in ScenarioReplayState.cpp
// The consequence `execMacroRetreat` logged last, without its `MACRO consequence=retreat: ` prefix.
extern std::string g_lastRetreatOutcome;  // defined in ScenarioReplayState.cpp
// test-only: `execMacroFight` calls this at the top of each iteration with the swing count so far. Null in production.
extern std::function<void(int swings)> g_fightTurnHook;  // defined in ScenarioReplayState.cpp
// Test-only: `macroFight` and `macroShoot` call this after the wait for the party's turn, while they hold the target. Null in production.
extern std::function<void()> g_macroMidTurnHook;  // defined in ScenarioReplayState.cpp
// The status bar's line counter when the step now running began. A line set since then is the game's answer to this step.
extern int g_statusBarSeqAtStepStart;  // defined in ScenarioReplayState.cpp
// The consequence `execMacroFight` logged last, without its `MACRO consequence=fight: target <name> ` prefix.
extern std::string g_lastFightOutcome;  // defined in ScenarioReplayState.cpp
// test-only: real milliseconds `execGoTo` sleeps per iteration, simulating a loaded host.
extern int g_replayIterationDelayMs;  // defined in ScenarioReplayState.cpp
// (D1): the priced `go-to` - one row per house on the card, computed without moving the party.
// `estGameMinutes` is an ESTIMATE (route length / `kEstWalkUnitsPerGameMinute`); the real walk adds fights,
// detours and replans, so it reads low. Only meaningful when `reachable`.
// Calibrated on Hiss' Hut from the fresh spawn: 11276 units closed in 8.6 game-minutes (~1300/min).
constexpr float kEstWalkUnitsPerGameMinute = 1300.0f;
struct GoToCost {
    std::string target;
    bool reachable = false;
    int mapChanges = 0;
    float estGameMinutes = 0.0f;
    int hostilesNearRoute = 0;
    int waterCellsOnRoute = 0;
    float routeUnits = 0.0f;
    int pads = 0;
};
// --- `attack`'s own result (epic C4) - reported alongside `walk_toward`, same
// "present, never omitted once one has run" convention. A primitive executes, it does not choose
// (binding epic constraint): `attack` swings at the actor the agent named until the ENGINE reports
// it dead, unreachable, or the scenario's own `max_ticks` elapses - it never picks a target and
// never decides to disengage; the agent is the only thing deciding whether/when to swing.
// narrowed the original "never manages party HP" clause: it still never HEALS, rests or
// retreats, but it does stop swinging when the party is dead or has fallen to the same
// `kPartyHpFloorFraction` floor its callers already apply - a fight whose swings can no longer be
// taken is over in the same sense a dead target's is, and letting the budget run past a wipe let
// the engine's own `GAME_STATE_PARTY_DIED` resurrection move the party to another map mid-call.
struct AttackOutcome {
    bool ran = false;
    std::string target;
    std::string outcome;  // "killed" / "out_of_reach" / "tick_limit" / "target_gone" / "no_hit" /
                          // "hit_other" / "party_died" / "party_too_weak"
    int damageDealt = 0;
    int partyHpBefore = 0;
    int partyHpAfter = 0;
    int ticksElapsed = 0;
    int maxTicks = 0;
};

extern AttackOutcome g_lastAttack;  // defined in ScenarioReplayState.cpp
// Per-scenario state a verb handler can leave behind for a later fact computation to read.
// `buildingInView` is the only member: it's not a live engine concept (the fork has no
// world-in-view/frustum query), just the last building name a `walk-to` step's target text
// resolved to - see `factValueJson`'s "building_in_view" case for why an unresolvable target
// clears it instead of guessing.
struct ReplayContext {
    std::string buildingInView;

    // (combat rung): the enemy `encounter-enemy` spawned, and the party's XP/gold/HP at
    // scenario start - baselines a boolean fact computation compares against instead of ever
    // asserting a raw RNG-dependent number (see scenario-format.md's "Combat facts" section).
    Actor *combatEnemy = nullptr;
    uint64_t baselineExperience = 0;
    int baselineGold = 0;
    int baselineHp = 0;

    // (level-up/train rung): same derived-delta convention as the combat baselines above,
    // for the level/train facts (see scenario-format.md's "Combat facts" section - this rung
    // reuses the same "assert a delta, not a raw RNG/roll-dependent number" rationale).
    int baselineLevel = 0;
    int baselineMaxHp = 0;
    int baselineMaxSp = 0;

    // (indoor interactables rung): outcome of the most recent `open-chest`/`trigger-door`
    // step - transient, like `combatEnemy` above, so deliberately not part of the snapshot/resume
    // sidecar (no corpus scenario here needs mid-run resume).
    bool lastChestOpened = false;
    bool lastChestLooted = false;
    bool lastDoorTriggered = false;

    // outcome of the most recent `loot-actor` step - same transient convention as
    // `lastChestLooted` above.
    bool lastActorLooted = false;

    // (economy rung 1): the item id `buy-item` most recently bought - lets the
    // `shop_sell_price` fact (and a following `sell-item` round-trip) know which item's real
    // `PriceCalculator::itemSellingPriceForPlayer` price to report/act on without re-parsing a
    // display name at fact-computation time.
    ItemId lastBoughtItemId = ITEM_NULL;
    // what the last `buy-item` cost - restocks it waited through (`restock-until`) and the gold it spent.
    int lastBuyRestocks = 0;
    int lastBuyGoldSpent = 0;

    // (economy rung 3, bank deposit/withdraw across a save): the blob a `save-game` step
    // produced, consumed by a later `load-game` step in the same replay - the first do-verb pair
    // to drive a real mid-scenario `saveGame()`->`loadGame()` round-trip from inside a single
    // continuous run (every prior save/load coverage re-runs the same GAME_TEST filter across a
    // process boundary instead, see save-load-roundtrip.yaml's own header comment).
    Blob savedGame;

    // (dialogue rung, epic D13): the NPC id (`speakingNpcId`, UIDialogue.cpp) of
    // an NPC dialogue the most recently executed step's own action opened - 0 if no dialogue is
    // open, or if one is open but NOT because that step opened it (a genuinely incidental
    // dialogue). A generic, screen-transition-derived fact (`execStep`'s wrapper below sets it),
    // not a per-verb or per-NPC special case: it just records WHICH npc id, whatever it happens
    // to be.
    //
    // MEASURED LIVE (this ticket's own GAME_TEST): `EngineController::loadGame()` routes through a
    // real `goToMainMenu()` -> load -> skip-loading-screen round-trip, which tears down every GUI
    // window - a resumed process's `current_screen_type` reads back `SCREEN_GAME`, never
    // `SCREEN_NPC_DIALOGUE`, regardless of whether anything dismisses it. So "don't dismiss a
    // restored dialogue" (this ticket's own original framing) is not the fix - there is nothing
    // left to not-dismiss. The actual fix is to REOPEN it, via this npc id, with the exact same
    // `initializeNPCDialogue` primitive `execSpeakNpc` already uses (see
    // `restoreDialogueOnResume` below).
    int dialogueNpcIdToReopen = 0;
    // steward 2026-09-11: the house whose window the previous round ended inside (a ship, an inn, a
    // shop), as an int HouseId, 0 = none. `loadGame` tears the window down, so a served `dialog-choice`
    // in a ship's cabin found "no active house window" every round (measured: anointed-potion, the
    // model bought no passage in 16 tries). The resume re-enters it.
    int houseToReopen = 0;
    // the active member (0-based party slot) the previous round ended with, -1 = none. `loadGame` ends in
    // `setActiveToFirstCanAct()` and the save format does not hold the slot, so a resumed round would act as the
    // engine's pick unless the slot is carried here.
    int activeCharacterIndex = -1;
    // The house NPC (index into `houseNpcs`) whose topics the previous round ended with, -1 = none.
    int houseNpcToReopen = -1;
    // The scripted topic (a `DIALOGUE_SCRIPTED_LINE_*`) whose offer was open when the previous round ended, 0 = none: a
    // teacher's "Become Expert in Sword for 2000 gold" or a guild's join. The offer is a sub-screen of the NPC's topics,
    // `loadGame` tears it down, and the click that accepts it is the next round's.
    int offerTopicToReopen = 0;
    // the proprietor row a round ended in (Learn Skills, the buy shelves, the equipment row, a guild's books). The next
    // round re-enters the house at its main menu; without this a row picked in one step was gone before the next step's pick.
    int houseRowToReopen = 0;
    // The levels each seat trained in the training hall visit a round ended in, comma separated, "" outside a hall. The hall
    // charges the week of training once per level step of a visit, and re-entering the hall starts a new visit.
    std::string hallTrainedLevels;
    // The Town Portal (1) or Lloyd's Beacon (2) window the previous round ended at, 0 = none, with the packed caster and the cast
    // flags it was opened with. A save does not hold the window, and the next round's `dialog-choice` picks a row of it.
    int destinationWindowToReopen = 0;
    int destinationCasterToReopen = 0;
    int destinationFlagsToReopen = 0;
    // The previous round ended in turn-based mode. A save does not hold the mode.
    bool turnBasedToReopen = false;
    // The turn engine's stage and queue when the previous round ended in turn-based mode, as `turnQueueLine` writes them, "" for
    // none. A save does not hold them, and turning the mode on again builds a fresh queue with the monsters' initiative rolled anew.
    std::string turnQueueToRestore;
};

struct ResumeSpec {
    std::filesystem::path snapshotPath;
    int step = 0;  // 0 = no resume requested.
};

// per-frame movement log - position, floor height, floor face, water flag - written beside
// the checkpoint artifacts (`writeMovementLog`). A record of where the party went, not a second
// collision detector: what stopped a burst is the burst's own dry-run verdict in `walkForward`.
struct MovementLogEntry {
    Vec3f pos{};
    float floorZ = 0;
    int floorFaceId = -1;
    bool onWater = false;
    unsigned long long frame = 0;  // g_watch.frame when the row was logged - the on-screen `frame N` of watch mode
    std::string map;  // navmesh research 2026-09-27
};

extern std::vector<MovementLogEntry> g_movementLog;  // defined in ScenarioReplayState.cpp
extern bool g_lastTickBlocked;  // defined in ScenarioReplayState.cpp
extern Pid g_lastNonEmptyCollision;  // defined in ScenarioReplayState.cpp
extern int g_situationNearbyCount;  // defined in ScenarioReplayState.cpp
// the situation shows only what a player perceives (a benchmark run sets it). Off, the dump keeps the full engine view
// for the private tooling.
extern bool g_publicView;  // defined in ScenarioReplayState.cpp
// an id-addressed verb of a benchmark run acts only on what the observation could show. The same refusal text
// answers an unseen id whether or not it exists, so a probe learns nothing.
inline constexpr const char *kUnseenTargetRefusal = "no such target in view";
bool faceInPublicView(const BLVFace &face);  // always true off the public view
bool eventInPublicView(int eventId);         // always true off the public view
bool doorInPublicView(const BLVDoor &door);  // always true off the public view

// per-tick attribution of which branch of `BLV_ProcessPartyActions`
// (Indoor.cpp ~1542) a movement tick took, reproduced from the test side - `GetIndoorFloorZ` /
// `GetApproximateIndoorFloorZ` are the exact calls the engine itself makes, at the same
// `pos + (0,0,radius)` probe point and the same live `pBLVRenderParams->uPartySectorID` hint.
// Opt-in (`g_recordTickBranchCounts`, off by default) and additive-only (read-only probes, no
// state mutation) so it costs every other test nothing.
struct TickBranchCounts {
    int ticks = 0;
    int primaryFailed = 0;         // (i) primary GetIndoorFloorZ failed this tick
    int fallbackFailed = 0;        // (ii) fallback ALSO failed -> the engine's own early return fires
    int reachedCollisionLoop = 0;  // (iii) NOT (ii) - nothing else gates the collision loop
    int movedNonZero = 0;          // (iv) position delta this tick > the noise floor
    float firstFloorZ = 0.0f;
    int firstFaceId = -1;
    int firstSectorHint = 0;
    bool haveFirst = false;
};
extern bool g_recordTickBranchCounts;     // defined in ScenarioReplayState.cpp, off by default
extern TickBranchCounts g_tickBranchCounts;  // defined in ScenarioReplayState.cpp
void resetTickBranchCounts();
// puts every replay global (and the navmesh cache/refusals) back to its default; one call per GAME_TEST.
void resetScenarioReplayState();
// ticks one game frame at a time (rather than the previous single `game.tick(ticks)`
// burst) so the movement log is genuinely PER-TICK, and so `g_lastTickBlocked` reflects the
// engine's own collision result across the whole burst that just ran, not a stale value from a
// single tick.
// (D22, epic ): the ONE input a real player needs to cross open water - the
// engine only lets the party move freely onto a `TILE_WATER` cell while airborne or already off
// land (Outdoor.cpp ~L1409-1436, `waterMoveX`/`waterMoveY`, gated on `partyCloseToGround`/
// `!partyCurrentOnLand`, not on `onWater` as a refusal) - so the jump key only needs to be held for
// the one burst that actually LEAVES land; once the party's own previous-tick cell already reads
// as water, `!partyCurrentOnLand` alone keeps the crossing free, and walking back OUT onto land is
// unconditionally allowed the same way. `pParty->_viewYaw`/forward-probe convention below is the
// same one `PARTY_WalkForward`/`logMovementTick`'s own contact re-probe already use - never a
// harness-authored waypoint.
constexpr int kWalkBurstTicks = 8;

extern const bool g_traceBursts;  // defined in ScenarioReplayState.cpp
extern const std::pair<int, int> g_rideTraceSteps;  // defined in ScenarioReplayState.cpp (MM8_RIDE_TRACE=lo-hi)
extern int g_rideTraceStep;  // defined in ScenarioReplayState.cpp
void rideTraceRow(const char *driver);  // defined in ScenarioReplayWalker.cpp
extern bool g_lastBurstRefused;  // defined in ScenarioReplayState.cpp
extern float g_lastExpectedTravelPerTick;  // defined in ScenarioReplayState.cpp
extern Pid g_lastDryRunCollision;  // defined in ScenarioReplayState.cpp
extern Vec3f g_lastDryRunCollisionAt;  // defined in ScenarioReplayState.cpp
extern Time g_walkDeadline;  // defined in ScenarioReplayState.cpp
extern bool g_walkDeadlineHit;  // defined in ScenarioReplayState.cpp
extern int g_padRides;  // defined in ScenarioReplayState.cpp
extern int g_drowningLegStalls;  // LEG-STALLs whose cause was a drowning step-back, ever (defined in ScenarioReplayState.cpp)
extern bool g_walkDeadlineArmedByCaller;  // defined in ScenarioReplayState.cpp
extern MapId g_visitedSectorsMap;  // defined in ScenarioReplayState.cpp
extern std::set<int> g_visitedSectors;  // defined in ScenarioReplayState.cpp
// steward 2026-09-09: the deadline used to STAY in the past after the walk that armed it, so every
// later `walkTowards` - the next verb's walk, `enter-door`'s own stair climb, a `walk-to` - quit on
// its first burst as "deadline hit" (measured: `walk-toward` reporting tick_limit after 0 ms and
// 0 units, the temple door's climb never taken). One budget, owned by the verb that arms it, put
// back to "none" on the way out. An outer verb that already owns a budget (`go-to`) keeps it.
constexpr int64_t kWalkGameMinutesPerCall = 15;

struct WalkDeadlineScope {
    bool owned = false;
    explicit WalkDeadlineScope(int64_t gameMinutes) {
        if (g_walkDeadlineArmedByCaller)
            return;
        owned = true;
        g_walkDeadline = pParty->GetPlayingTime() + Duration::fromMinutes(gameMinutes);
        g_walkDeadlineHit = false;
        g_walkDeadlineArmedByCaller = true;
    }
    ~WalkDeadlineScope() {
        if (!owned)
            return;
        g_walkDeadline = Time::fromTicks(std::numeric_limits<int64_t>::max() / 4);
        g_walkDeadlineHit = false;
        g_walkDeadlineArmedByCaller = false;
    }
};

// (P3): every entrance FACE on the current map, once - not one lookup per house name.
// Chain is the same `BLVFace.eventId -> EVENT_SpeakInHouse/EVENT_MoveToMap -> houseTable` used
// throughout this file (`houseNameForModel`/`resolveHouseFaceByName`/the situation brief's own
// houses list), read again here rather than shared, since this is the one place that needs every
// matching FACE (not just the nearest one to the party, which is all `resolveHouseFaceByName`
// keeps) - a real door is often several faces (frame + threshold) sharing one event id, and this
// picks the single LARGEST one (by real polygon area, not vertex count or face order) as the
// representative "door face" per (model, event id) pair, on the theory that the frame/threshold
// faces are structurally smaller than the door opening itself.
struct EntranceFaceCandidate {
    int modelId;
    int faceId;
    std::string houseName;
    HouseId houseId;
    int eventId;
    Vec3f centroid;
    Vec3f normal;
    float area;
    std::vector<Vec3f> vertices;  // see `EntranceInfo::faceVertices`
};

extern MapId g_entranceTableMapId;  // defined in ScenarioReplayState.cpp
// The half of an entrance row that is pure map geometry: the foot point in front of the door, and
// whether it came from a real navmesh snap. None of it depends on where the party stands - only
// `reachable_on_foot`/`distanceToReachableSet`/`swimUnits` do - so it is cached per (model, face)
// the same way the pre-navmesh stair-run/ground-fallback geometry was (idol-run
// 2026-09-08's own per-round-process-vs-serve-session cost argument still applies: a navmesh snap
// query is cheap but not free, and this table can be rebuilt often in a live serve session).
struct EntranceGeom {
    Vec3f footPoint{};
    bool footPointBodyFits = false;
};

extern std::map<std::pair<int, int>, EntranceGeom> g_entranceGeomCache;  // defined in ScenarioReplayState.cpp
extern MapId g_entranceGeomCacheMapId;  // defined in ScenarioReplayState.cpp
extern std::vector<EntranceInfo> g_entranceTable;  // defined in ScenarioReplayState.cpp
extern Vec3f g_entranceTablePartyPos;  // defined in ScenarioReplayState.cpp
// (epic S1a6): when the engine-driven walk stalls against a live actor the
// ENGINE ITSELF reports hostile (`Actor::GetActorsRelation`, the same check `neutralizeAmbientHostiles`
// already uses elsewhere in this file - no harness name list), fight it for real using S4's own
// proven combat verb (`press-key A`/`RETURN`, `play-mode-prepared-party-melee.yaml`)
// instead of treating the stall as an unreachable obstruction. Bounded two ways, both reported as
// a GAP with the engine's own numbers rather than a silent teleport/raid-clear: `kMaxFightsPerWalk`
// fights total across one `execWalkTo` call, and a party-HP floor checked both before engaging and
// after every swing.
enum class FightOutcome { NoHostile, Resumed, Aborted };

constexpr int kMaxFightsPerWalk = 3;

constexpr float kPartyHpFloorFraction = 0.25f;

// the party's own survival, read off the engine rather than guessed at.
//
// `partyHpNow`/`partyMaxHp` sum EVERY character that has a max health at all, which is the same
// summation `execGoTo`'s own hostile branch already does before it decides to swing - not
// `pParty->activeCharacter()`'s health. In turn-based combat the active character rotates between
// swings, so a floor derived from one member's max and compared against another member's current
// health is not a party-survival test at all; measured live on project data,
// a four-member party (Viaas 17/45, Roderick -4/22, Serena 32/32, Alexis 55/55) was reported as
// "party hp 55/55" by the active-character reading while it was in fact one member down and at
// 104/154 overall.
//
// `partyIsDead` reads `Party::uNumDeaths`, the engine's own party-death counter (`GameTests_1000`
// uses the same signal). It is bumped exactly once by the `GAME_STATE_PARTY_DIED` branch of the
// real game loop (`src/Application/Game.cpp`), which then RESURRECTS the party on
// `gameplay.StartingMap` at the hardcoded MM7 respawn point, adds seven days, and zeroes the gold -
// so by the time any harness code looks again the party is alive, on a different map, and nothing
// about `pParty` alone says what happened. The counter is the only durable trace, and comparing it
// against a value latched when a verb started is what makes "the party was killed during this call"
// answerable at all.
int partyHpNow();
int partyMaxHp();
// "the party is too weak to fight on". Default (retail-hp) lane: summed health at or under
// `kPartyHpFloorFraction` of summed max. Survivable lane (`survivableHp > 0`, 100M max hp per member,
// run-ending conditions blocked): a fraction of that sum is meaningless - dead slots at -11.5M can
// never be rested back over it - so the party is only "too weak" once no member can act at all.
bool partyBelowHpFloor();
// the party's hp sum below half of its max sum, the crossing the hp-low event reports.
bool partyBelowHalfHp();
inline int partyDeathCount() { return pParty->uNumDeaths; }
// The lowest active member's health in percent of max, and that member's name.
std::pair<int, std::string> lowestMemberPercent();
// The party plays on retail hit points, not a harness lane (survivable, or no_damage): a hit is real, and contact is the
// player's call.
inline bool partyHasRealHp() { return pParty->survivableHp == 0 && !engine->config->debug.NoDamage.value(); }
// A player's own party, on real hit points with the reflexes on, as the steward's serve session runs. Quest cards and the harness's
// own tests run without one of the two.
inline bool playersParty() { return g_reflexes.enabled && partyHasRealHp(); }
// The player's own go-to on real hp: a hit or a fight on the way hands control back.
inline bool playerGoToHandsBackAtContact() { return g_playerGoTo && partyHasRealHp(); }
/**
 * how far `click-world` reaches, shared by the gate and the situation dump's `affordances` row.
 * ponytail: the quest cards were proven with 1200 units and some click from past a click's reach (the Mad Necromancer's Lab
 * from 557). Upgrade = walk those cards to their doors and drop `kClickWorldReachOfTheCards`.
 *
 * @return                              For the player's party the game's own reach for a mouse click on a face
 *                                      (`mouse_interaction_depth`), for every other party the reach the cards were proven with.
 */
inline float clickWorldReach() {
    return playersParty() ? static_cast<float>(engine->config->gameplay.MouseInteractionDepth.value()) : kClickWorldReachOfTheCards;
}
// The caller set `max_game_minutes` or `max_game_ticks`. The player's own go-to on real hp is never continued past that bound.
inline bool goToHasCallerBound(const ScenarioStep &step) {
    return step.fields.contains("max_game_minutes") || step.fields.contains("max_game_ticks");
}
/**
 * Every member's hit points as "Name hp/max", with the member's conditions after it in the game's words, "(Dead, Diseased)".
 */
std::string membersHpLine();

// a single guessed constant (tuned on own "Lizardmen Warrior A" from Dagger
// Wound Island) has no relation to a different fixture/actor's real kill time - a level-1
// fixture's damage output can never fell a level-appropriate Garrote Gorge naga inside a guessed
// swing count, walling the whole leg off (measured: still standing after 40 swings, party
// physically boxed in by the bodies still up). Replaced by a progress predicate: keep swinging
// while the actor's hp has measurably dropped within the last `kSwingProgressWindow` swings, abort
// the moment it hasn't - that IS the "unkillable to this fixture" case a cap exists to catch, read
// off the engine's own hp rather than assumed up front. `kMinSwingsPerFight` is the floor a fight
// is never cut shorter than (equal to the old fixed cap, so nothing that already resolved within it
// gets slower); `kAbsoluteSwingCeiling` is a hard backstop regardless of the measured rate, for the
// case where hp technically drops every window but too slowly to matter.
constexpr int kSwingProgressWindow = 8;
constexpr int kMinSwingsPerFight = 40;
constexpr int kAbsoluteSwingCeiling = 400;
// on the survivable lane a fight whose OBSERVED kill rate says it needs more than this many swings is weather, not a
// stall to clear: Plane of Water's 880-hp elementals (~9 dmg/swing, ~100 swings, ~1.8 game-min each) spent the whole 180-minute
// go-to budget in fights while 193 hostiles kept re-interrupting. The walker walks on instead of finishing that fight.
constexpr int kSurvivableWeatherSwings = 40;

// Test-observability only (mirrors `g_lastAttack`'s own diagnostic idiom): the swing count and
// derived ceiling the swing ladder inside `fightBlockingActorIfHostile` actually reached on its
// most recent call - set wherever that ladder concludes (resolved, no-progress abort, or ceiling
// reached), NOT on the function's other, unrelated abort paths (party-hp floor / no active
// character) - so a GAME_TEST can assert a fight genuinely ran past the old fixed cap instead of
// trusting outcome alone.
extern int g_lastFightSwingsTaken;      // defined in ScenarioReplayState.cpp
extern int g_lastFightSwingCeiling;     // defined in ScenarioReplayState.cpp
// non-empty when the last fight was cut off because the walk's game-minute budget ran out INSIDE it (the
// worded reason, naming the actor); `execGoTo` reads it to stop with `fight_budget` instead of an anonymous `time_budget`.
extern std::string g_lastFightBudgetStop;  // defined in ScenarioReplayState.cpp
// a press that has spent this many game-min and never lowered the target's hp has met a target the party cannot
// damage (immune / unhittable): the retail player stops hitting it, and so does the walker - instead of retrying 100 x tick(10)
// (measured ~45 game-min per press). Unit = game-min, not swings: the fresh-save party (might=0 acc=0 melee 1-1) misses most
// swings (run 3: 24 straight misses on an AC 50-60 Ether Knight it CAN hurt). Source of 15: those miss streaks
// measured under tick(1) (3 game-s/frame) are < 24 swings ~ a few game-min; 15 sits several times above that.
constexpr float kUndamagedWindowMinutes = 15.0f;
// Set by `execPressKey` when its last KEY_A press gave up for that reason; read by `fightBlockingActorIfHostile` right after.
extern bool g_lastPressTargetUndamageable;  // defined in ScenarioReplayState.cpp
// (map, actor index) of actors a fight has proven undamageable - not re-engaged by later fights/go-to re-issues on that map.
extern std::set<std::pair<int, int>> g_undamageableActors;  // defined in ScenarioReplayState.cpp
// game-minutes the walker has spent fighting each (map, actor index), summed over every engagement and every
// `fight_budget` re-issue of a `go-to` (each re-issue re-arms a fresh 180-min budget, so a 1000+ hp actor losing hp slowly
// ate up to 40 x 180 min). An actor that has eaten `kActorFightMinuteCap` joins `g_undamageableActors` (walked past, not
// re-engaged): a retail player crossing the plane walks past a Crystal Walker, he does not trade blows for hours.
// Cap = 90: the longest kill a plan needs is Ether Knight B (510 hp, M19 steps 10-11), measured 53.5 game-min at 18 hp left
// (~60 to kill); 90 sits ~1.5x above it so those fights still finish.
constexpr float kActorFightMinuteCap = 90.0f;
extern std::map<std::pair<int, int>, float> g_actorFightMinutes;  // defined in ScenarioReplayState.cpp
// Cap-disengaged actors (walked on, re-admittable) and the ones re-admitted with no cap because the walk stalled on them again.
extern std::set<std::pair<int, int>> g_cappedActors;    // defined in ScenarioReplayState.cpp
extern std::set<std::pair<int, int>> g_uncappedActors;  // defined in ScenarioReplayState.cpp

// Pulled out of the swing ladder as free functions (defined in ScenarioReplayWalker.cpp) so a
// GAME_TEST can pin the progress predicate and the derived-ceiling formula exactly, without having
// to force a genuinely-unkillable live combat encounter - measured live, this engine's own melee
// damage output kills even an `int16_t`-max-hp (32767) dummy well inside `kAbsoluteSwingCeiling`,
// so there is no real fixture/actor pair left to exercise the backstop end-to-end.
bool swingWindowStalled(int hpAtWindowStart, int hpNow);
int deriveSwingCeiling(int hpRemaining, int swingsSoFar, int hpDealtSoFar, int minCeiling, int maxCeiling);

extern bool g_disableAutoFight;  // defined in ScenarioReplayState.cpp

// A teleporter pad only fires when the party's own movement tick actually crosses its face - and
// the walk verbs' ordinary 150-unit "arrived" tolerance stops the party a step short of doing
// that. Measured live on the Idol run: `walk-toward "teleporter pad 472"` reported
// `arrived, moved=0` for forty straight rounds while the pad never fired and the rung never
// completed. A pad target therefore gets its own, much tighter tolerance - close enough that
// "arrived" means "standing on it".
constexpr float kPadArriveTolerance = 30.0f;

// One leg's result - the shape every walk verb reports through (`walk-toward` is one leg,
// `walk-via` a few, `walk-route` a planned chain).
struct WalkViaLegResult {
    std::string stoppedBecause;  // "arrived" | "event" | "tick_limit" | "blocked" | "corridor-changed" | "teleported"
    int bursts = 0;              // bursts this leg spent (`walk-toward` reports them as ticks)
    std::string eventType;
    std::string blockedBy;
    std::vector<WalkTowardDetour> detours;
    // mirrors the `allowSurvivableDrop` the caller passed in (the navmesh's own drop-link
    // flag) - `runWalkViaLeg` no longer reclassifies a leg mid-run, so this is a plain passthrough,
    // kept so the caller's end-of-call bookkeeping (`lastLegAllowedDrop`, gating the unwedge
    // shuffle) has one place to read it from regardless of source.
    bool allowedSurvivableDrop = false;
    int neutralWaits = 0;  // `NEUTRAL-WAIT` back-off-and-wait rounds this leg spent
};

// === route: engine A* over field, reusing own `planFieldRoute` verbatim
// (epic C12) - defined here, after `planFieldRoute`, matching the forward
// declaration near `g_corridorGoal` above.
constexpr int kRouteHalfSpanCells = kTraversabilityHalfSpanCells;  // same 64x64/50-unit field as P1

constexpr float kRouteCellSize = kTraversabilityCellSize;

// Above this cosine (~11 degrees off dead straight) two consecutive hops count as "the same leg" -
// collapses a 50-unit-cell chain into real turn points. Picked loose enough that a route along a
// gently curving field edge still collapses to a handful of waypoints, tight enough that a genuine
// corner (a wall, a building edge) is never merged away.
constexpr float kRouteCollinearCosine = 0.98f;

// (epic D5): finds the real FACE that fires `EVENT_OpenChest` for `chestId` on
// the current map, nearest to the party - the same chain `UpdateChestPositions` (Chest.cpp) itself
// walks to resolve `vChests[chestId].position` in the first place (BSPModel/indoor faces -> the
// face's own `eventId` -> an `EVENT_OpenChest` instruction naming this chest), never a second,
// independently-maintained chest/geometry table. Returns the face's own real `eventId` (what an
// honest verb fires) alongside the position (what the proximity gate measures against) - the exact
// same "resolve the real interactable, then gate/fire off IT" shape `resolveDoorEntranceEntry`
// already uses for a door.
struct ChestFaceEntry {
    int eventId = 0;
    Vec3f position;
    BBoxf box;
};

struct GoToGoal {
    Vec3f point{};
    std::string resolved;
    std::string kind;
    float tolerance = 150.0f;
    // door goals: arrival is the engine's own interaction range. a COPY of the row, never a
    // pointer into `entranceTableForCurrentMap`'s cache - that table is rebuilt (old storage freed) once
    // the party walks past `kEntranceTableRebuildDist`, which is exactly what a go-to does.
    std::shared_ptr<const EntranceInfo> entrance;
    bool enter = false;                      // the target is a MAP: go THROUGH the door, not just up to it
    int chestId = -1;
    int faceEventId = 0;
    bool isPad = false;
    bool zGiven = false;  // a bare x/y/z point - standing on the floor below a raised goal is not arriving
    // (E4): the target is reached by walking off the current outdoor map's edge, not
    // through a door - 0=north/1=south/2=east/3=west (`OutdoorLocation::footTravelEdgeDirectionTo`'s
    // own convention). -1 for every other `kind`.
    int edgeDirection = -1;
};


// ---- functions
std::filesystem::path repoScenariosDir();
std::filesystem::path repoRootDir();
std::filesystem::path findScenarioFile(const std::filesystem::path &scenariosDir, std::string_view id);
std::filesystem::path scenarioReplayOutDir(std::string_view scenarioId);
std::string jsonQuote(std::string_view s);
void writeFactsJson(const std::filesystem::path &path, const std::vector<std::pair<std::string, std::string>> &facts);
int countDifferingPixels(const RgbaImage &l, const RgbaImage &r);
int countAttributedPixels(const RgbaImage &stored, const RgbaImage &baseline, const RgbaImage &suppressed);
SurfaceAttribution attributeSurfaces(const RgbaImage &storedFrame);
void writeSurfacesJson(const std::filesystem::path &path, const SurfaceAttribution &attribution);
InvariantState captureInvariantState();
bool envDumpInvariants();
void writeInvariantsJson(const std::filesystem::path &path, const InvariantState &state);
bool envPlayMode();
bool envNoDamage();
bool envDumpSituation();
std::string situationScreenName();
std::string houseNameForEventId(uint16_t eventId);
std::string moveToMapDestNameForEventId(uint16_t eventId);
std::string houseNameForModel(const BSPModel &model);
EngineMoveProbe engineProbeMove(const Vec3f &from, const Vec3f &toward, float maxDistance, bool jump = false,
                                bool ignoreActors = false);
float floorUnderPoint(const Vec3f &p);
EdgeVerdict probeFloodEdge(const Vec3f &from, const Vec3f &to, float cellSize, float refHeight,
                           bool travelIsTowardSeed = false, bool ignoreActors = false);
bool floodEdgeBlocked(const Vec3f &from, const Vec3f &to, float cellSize, float refHeight, float *outHeight,
                      bool blockWater = true, bool *outOnWater = nullptr, int *outFloorFaceId = nullptr,
                      bool travelIsTowardSeed = false);
ReachabilityGrid computeReachabilityGrid(const Vec3f &start, std::vector<int> *outParent = nullptr,
                                          bool avoidPads = false, bool blockWater = false,
                                          bool travelIsTowardSeed = false);
const std::vector<PadBox> &teleporterPadBoxes();
std::pair<int, int> routeCellKey(const Vec3f &p);
void forgetRouteRefusals();
bool partyIsDrowning();
bool partyCanSurviveWater();
// each active member's running total of `field` (`Character::_drownDamage` or `_lavaDamage`), read before and after an action.
std::vector<int64_t> damageTotals(int64_t Character::*field);
// "Name -N, ..." for each active member whose total grew since `before`, empty when none did.
std::string damageSince(const std::vector<int64_t> &before, int64_t Character::*field);
bool padScriptOpens(int eventId, std::string_view ownFileName);
std::vector<PadLink> padLinks();
void buildMapComponents();
int componentAt(const Vec3f &p);
void noteLandedAt(const Vec3f &pos);
std::vector<int> planPadRoute(const Vec3f &from, const Vec3f &goal);
float floorLevelDispatch(const Vec3f &posRaw, bool *onWater, int *faceId);
TraversabilityField sampleTraversabilityField(const Vec3f &center, int halfSpanCells, float cellSize,
                                              bool ignoreHostileActors = false, int *probeCountOut = nullptr);
std::string polygonTypeName(PolygonType type);
std::string compactContactJson(const ContactGeometry &g, const FreeDirection &freeDir);
std::vector<CorridorActor> computeCorridor(const Vec3f &from, const Vec3f &to);
std::string corridorJson(const std::vector<CorridorActor> &corridor, const Vec3f &to);
std::string routeJson(const EngineRoute &r, const Vec3f &to);
std::set<int> currentInRangeHostiles();
std::set<int> currentInterferingHostiles();
std::vector<int> currentMemberHp();
std::set<int> currentSetQBits();
void seedEventBaseline();
void observeEvents();
void noteThreatCause();  // sample `g_lastDamageCause` BEFORE a tick that may kill (no event side effects)
std::string walkTowardJson(const WalkTowardOutcome &o);
std::string walkViaJson(const WalkViaOutcome &o);
std::string walkRouteJson(const WalkRouteOutcome &o);
std::string goToJson(const GoToOutcome &o);
std::string attackJson(const AttackOutcome &o);
Vec3f standingSpotNear(const Vec3f &pos, const Vec3f *facing = nullptr);
void writeSituationJson(EngineController &game, const std::filesystem::path &path);
void dumpCheckpoint(EngineController &game, const std::filesystem::path &dir, std::string_view checkpointId,
                     const std::vector<std::pair<std::string, std::string>> &facts);
void emitGap(EngineController &game, const std::filesystem::path &dir, std::string_view scenarioId, std::string_view checkpointId, std::string_view reason, bool dumpSituation = true);
HouseId resolveHouseByNameInText(std::string_view text);
bool houseInPublicView(HouseId house);  // always true off the public view
int resolveNpcIdByName(std::string_view name);
ItemId resolveItemIdByName(std::string_view name);
bool envSnapshotWanted(int stepNum);  // MM8_SCENARIO_SNAPSHOT_AT = N | N,M,.. | all
bool envExecutorMode();  // MM8_SCENARIO_EXECUTOR = 1
ResumeSpec envResumeSpec();
std::filesystem::path snapshotCtxPathFor(const std::filesystem::path &dodPath);
void writeSnapshot(EngineController &game, const std::filesystem::path &dir, int stepNum, const ReplayContext &ctx);
void writeSnapshotFile(EngineController &game, const std::filesystem::path &dodPath, const ReplayContext &ctx);
// the plan's pause on a pending executor interrupt. Turn-based goes on first, then a resumable snapshot is written beside the run's own.
void pauseForInterrupt(EngineController &game, const std::filesystem::path &outDir, int stepNum, const ReplayContext &ctx);
void readSnapshotCtx(const std::filesystem::path &ctxPath, ReplayContext *ctx);
void readEventBaselineCtx(const std::filesystem::path &ctxPath, EventBaseline *baseline);
float yawToward(const Vec3f &from, const Vec3f &to);
int yawToGame(float radians);
int angleDelta(int target, int current);
void turnTowardsYaw(EngineController &game, int wantYaw, bool instant = true);
ContactGeometry buildContactGeometry(Pid pid);
std::string describeCollision(Pid pid);
// map-placed actors carry the real type only in `monsterInfo.id` (outer `monsterId` is
// MONSTER_INVALID) - name through whichever is set, "?" only when neither is.
std::string actorTypeName(const Actor &actor);
// The nearest live actor whose actorTypeName is `name`, by 3D distance to the party, or null when none.
Actor *nearestLiveActorNamed(const std::string &name);
/**
 * the status bar names a monster as the game shows it (Ogre Brawler), the situation by its table row (Ogre Warrior A).
 * @param typed                         A monster name as a player typed it.
 * @return                              The table-row name of the nearest live monster shown as `typed`, or `typed` itself when a live
 *                                      monster carries it as its table-row name or none is shown under it.
 */
std::string monsterNameForVerbs(const std::string &typed);
// by-name target match (`attack`/`loot-actor`/`go-to`): case-insensitive prefix of the internal type name
// ('Ogre Warrior C') OR of the name the game shows ('Ogre Warleader', `infos[monsterInfo.id].name`).
bool actorNameMatches(const Actor &actor, const std::string &target);
inline constexpr int kMouseLookPitch = 320;  // the pitch clamp of mouse look (Mouse.cpp)
inline constexpr float kReflexMeleeReach = 407.2f;  // the engine's melee reach, the same one `attack` refuses beyond
// The pitch a look from the party's eye at the actor's middle needs, in the engine's angle units.
int lookPitchTo(const Actor &actor);
// The actor is inside the party's forward half-plane and the party's eye has line of sight to it (the threat card's `in_view`).
bool actorInView(const Actor &actor);
/**
 * whether the party's light shows an actor. By day outdoors and in a lit room every actor is lit. In the dark (night
 * outdoors, a dark room) the party sees an actor only inside melee reach or inside its Torch Light radius.
 *
 * @param actor                         The actor to test.
 * @return                              True when the party's light shows the actor.
 */
bool actorLit(const Actor &actor);
/// How far `at` lies in front of the party's eye, in the camera's own units. The camera is rebuilt from the party first,
/// because the engine only does that when a frame draws and a freshly loaded state has not drawn one yet.
float viewDepth(const Vec3f &at);
/// The party sees the actor: inside its view (`actorInView`) and lit (`actorLit`).
bool actorSeen(const Actor &actor);
/// The party sees the loose item: in front of it, inside the camera's far clip and in line of sight.
bool groundItemSeen(SpriteObject &object);
/**
 * The hostile as a refusal names it: its kind and index while the party sees it, otherwise a hostile out of view with no name.
 * @param actor                         The hostile.
 * @param index                         Its actor index, as the refusal quotes it.
 * @return                              The name a refusal may give the hostile.
 */
std::string hostileRef(const Actor &actor, int index);
/**
 * whether a cast or a shot can be aimed at an actor from where the party stands. Every aiming verb turns the party to its
 * target first, so a monster off the screen counts when a look at it would put it under the pointer.
 * @param actor                         The actor to aim at.
 * @return                              For an actor on the screen, what `pointerReaches` says. For one off it, whether it stands inside
 *                                      the pointer's depth and mouse look's tilt with a line of sight from the party's eye.
 */
bool aimableAfterALook(const Actor &actor);
std::string aimBlocker(EngineController &game, int actorId);
// The pointer can be put on the actor in the frame last drawn (the threat card's `aimable`), the pick `pointMouseAtActor` makes.
bool pointerReaches(const Actor &actor);
// The longest hop the walk's off-mesh approach takes to a goal beside the navmesh.
constexpr float kOffMeshApproachMaxStep = 80.0f;
void logMovementTick();
void writeMovementLog(const std::filesystem::path &dir);
bool aboutToLeaveLandForWater(const Vec3f &pos, int viewYaw);
extern bool g_shuffleRefusesOneWayDrops;  // set while a route's wedged-call shuffle walks
int safeWalkTicksAhead(int ticks, bool jump, const Vec3f *goal, float goalTolerance,
                       bool allowSurvivableDrop = false);
void walkForward(EngineController &game, int ticks, const Vec3f *goal = nullptr, float goalTolerance = 0.0f,
                 bool leaveScreensOpen = false, bool allowSurvivableDrop = false);
float planarDistance(const Vec3f &a, const Vec3f &b);
float distance3D(const Vec3f &a, const Vec3f &b);
// `excludeMask` = bit per 45-degree compass bucket (`bearingBucket`) the probe must not pick; `firstRing` skips the
// nearest rings (ring 0 = 200 units, each ring doubles).
FreeDirection nearestFreeDirection(const Vec3f &from, unsigned excludeMask = 0, int firstRing = 0);
int bearingBucket(float bearingDeg);  // 0..7, 45-degree steps from +X

// the unwedge shuffle's memory across go-to calls. A "chain" is consecutive unwedge firings toward one goal on one map
// without real progress; a firing that finds the party back at (within kUnwedgeSameCell of) a cell it already tried from means the
// earlier try failed. The ladder then changes tactic instead of repeating the same shuffle.
struct UnwedgeAttempt {
    float x = 0, y = 0;
    int bearing = 0;  // bearingBucket of the direction tried from (x,y)
    int level = 0;    // ladder level the try was made at
};
struct UnwedgeChain {
    int mapId = -1;
    Vec3f goal;
    Vec3f anchor;  // where the chain's first firing happened
    std::vector<UnwedgeAttempt> attempts;
};
struct UnwedgePlan {
    int level = 0;           // 0 first-tries (the old plain shuffle), 1 exclude-bearing, 2 wide-probe, 3 replan, 4 stall
    int attemptsHere = 0;    // failed tries already made from this cell
    unsigned excludeMask = 0;
    int firstRing = 0;
    float shuffle = 300.0f;  // compass-sweep step length
    const char *tactic() const;
};
constexpr float kUnwedgeSameCell = 30.0f;    // planar units: "the same cell"
constexpr float kUnwedgeProgress = 700.0f;   // planar units from the chain anchor that count as real progress
inline constexpr int kUnwedgeLevelAfter[4] = {24, 32, 40, 160};  // failed tries from one cell before level 1..4 (one firing records 1-9 tries)
extern UnwedgeChain g_unwedgeChain;
UnwedgePlan unwedgePlan(UnwedgeChain &chain, int mapId, const Vec3f &goal, const Vec3f &pos);  // resets the chain on map/goal/progress change
void unwedgeRecord(UnwedgeChain &chain, const Vec3f &pos, int bearing, int level);
// go-to progress is getting nearer than the NEAREST this call has been (bestDist, -1 = none yet), not than the previous iteration:
// an oscillating shuffle (380 u out, 380 u back) reads as progress every other iteration against the previous one and never trips noProgress>=4.
inline bool goToProgressed(float &bestDist, float distBefore, float distNow) {
    const float refDist = bestDist < 0 ? distBefore : std::min(bestDist, distBefore);
    bestDist = std::min(refDist, distNow);
    return refDist - distNow >= 60.0f;
}
void noteVisitedSector();
bool walkDeadlinePassed();
bool ledgeAheadRefused(const Vec3f &dir2, float len, float maxLook);
bool walkTowards(EngineController &game, const Vec3f &goal, float tolerance, int maxBursts, bool *stalled = nullptr,
                 bool allowSurvivableDrop = false, const std::function<bool()> &interrupted = {});
std::string diagnoseStall(const Vec3f &pos, const Vec3f &goal);
bool eventFaceCenter(const BSPModel &model, int eventId, Vec3f *out);
bool resolveHouseCenterByName(std::string_view name, Vec3f *out, std::string *resolvedName);
bool houseDistanceForClickWorld(const std::string &houseName, float *outDist);
HouseId houseIdAtNearestDoorNamed(const std::string &resolvedName);
bool resolveHouseFaceByName(std::string_view name, Vec3f *out, std::string *resolvedName);
std::vector<EntranceFaceCandidate> collectEntranceFaceCandidates();
Vec3f nearestPointOnEntranceFace(const EntranceInfo &entrance, const Vec3f &from);
/**
 * @param entrance                      A door.
 * @return                              The distance from the party's body, feet to head, to the nearest point of the
 *                                      door's face. A door a floor above or below is as far as its height says.
 */
float reachToEntranceFace(const EntranceInfo &entrance);
float doorFaceReach(const EntranceInfo &entrance);
std::vector<EntranceInfo> indoorExitRows();
const std::vector<EntranceInfo> &entranceTableForCurrentMap(double *outComputeMs);
void writeEntrancesJson(const std::filesystem::path &path, const std::vector<EntranceInfo> &table, double computeMs);
IndoorGraph buildIndoorGraph();
FightOutcome fightBlockingActorIfHostile(EngineController &game, ReplayContext &ctx, int *fightsFought, std::string *gapReason);
bool openIndoorDoorIfClosed(EngineController &game, uint32_t doorId, std::string *gapReason, bool walkToOpener = true);
// (PM tick 5): the live centroid of an indoor door's own portal face on the CURRENT map -
// looked up by door id at call time, never a coordinate copied out of a log - for a caller that
// needs to check "did the route truncate AT this door" without hard-coding a face centroid.
bool doorPortalFaceCentroid(uint32_t doorId, Vec3f *out);
bool execWalkTo(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool resolveTeleporterPadByName(const std::string &name, Vec3f *out);
bool targetIsTeleporterPad(const std::string &resolvedName);
std::optional<std::string> firstInterferingEvent(size_t firstNew, int *hostileIndex);
void leaveTurnBasedIfNeeded(EngineController &game);
bool resolveWalkTowardTarget(const ScenarioStep &step, Vec3f *out, std::string *resolvedName, std::string *gapReason);
bool resolveWalkViaWaypoints(const ScenarioStep &step, std::vector<Vec3f> *out, std::string *gapReason);
WalkViaLegResult runWalkViaLeg(EngineController &game, const Vec3f &legGoal, float tolerance,
                                int maxBurstsPerLeg, int maxDetoursPerLeg,
                                const std::set<int> &preseededBaseline = {},
                                ReplayContext *ctx = nullptr, int *fightsFought = nullptr,
                                bool allowSurvivableDrop = false,
                                const std::vector<Vec3f> &corridorCheckpoints = {});
// a non-null `ctx` hands a live hostile contact blocker to the fight ladder (the driver
// passes it); a null one keeps the pure "execute, never fight" behaviour the unit fixtures use.
bool execWalkToward(EngineController &game, const ScenarioStep &step, std::string *gapReason,
                    ReplayContext *ctx = nullptr);
bool execWalkVia(EngineController &game, const ScenarioStep &step, std::string *gapReason,
                 ReplayContext *ctx = nullptr);
EngineRoute navEngineRoute(const Vec3f &from, const Vec3f &goal, const std::vector<navmesh::HazardDisc> &hazards = {});
float wetUnitsAlong(Vec3f a, const std::vector<Vec3f> &pts);
bool execWalkRouteOnce(EngineController &game, const ScenarioStep &step, std::string *gapReason,
                       ReplayContext *ctx = nullptr);
bool swingAtActor(EngineController &game, int actorIndex);
// aims the view pitch at a bow target past melee reach, for the party's bow shot.
void aimBowPitchAt(const Actor &actor);
// the hunt-set arrow line check (60u over the outdoor floor); exposed for the G2F fly probe.
bool arrowLineClear(const Vec3f &from, const Vec3f &to);
int actorIndexOf(const Actor *actor);
/**
 * the actor the engine would make fight `member` first (its own target pick), shared by macro-hunt and the situation dump.
 *
 * @param member                        The hunted monster.
 * @return                              That rival actor, or nullptr when no other actor would fight the member.
 */
Actor *contestingRival(Actor &member);
bool resolveAttackTarget(const ScenarioStep &step, Actor **out, std::string *resolvedName, std::string *gapReason);
bool resolveLootTarget(const ScenarioStep &step, Actor **out, std::string *resolvedName, std::string *gapReason);
bool execAttack(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// `hunt-set` - kill every live actor whose monster id is in `ids` on the CURRENT map, by
// the party walking to each (`go-to` x/y) and swinging (`attack`). Fields: `ids` (comma list, e.g.
// "189,190,191"), `max_ticks` (budget: attack ticks + 60 per walk iteration; default 600000).
// the player's own party (`playersParty()`) fights each target through macro-fight instead, with `casts` passed on, and
// the verb stops with "party_hurt" (false, gap set) once a member is under `hp_floor` percent (default 35).
struct HuntSetOutcome {
    bool ran = false;
    std::string outcome;  // "done" / "tick_limit" / "unreachable" / "party_died" / "party_too_weak" / "map_changed" / "party_hurt"
    std::string detail;   // names the actor for "unreachable"
    int initialAlive = 0;
    int remaining = 0;
    int kills = 0;
    int ticksUsed = 0;
    int firstTarget = -1;  // actor index of the first engaged target
};
extern HuntSetOutcome g_lastHuntSet;  // defined in ScenarioReplayState.cpp
// off-island actors get the retail "stand inside the 5632 activation radius" approach (test seam: set false to see the pre-fix behaviour).
extern bool g_huntActivationApproach;
/**
 * @param game                          The engine the entry runs on.
 * @param house                         The house to enter.
 * @return                              True when the house opened and its screen was built.
 */
bool enterHouseWithUI(EngineController &game, HouseId house);
/**
 * Walks into a house and picks one of the proprietor's shelves.
 * @param game                          The engine the entry runs on.
 * @param house                         The house whose proprietor is spoken to.
 * @param shelf                         The proprietor's dialogue option to select.
 * @return                              True when that shelf's dialogue is open.
 */
bool openShopShelf(EngineController &game, HouseId house, DialogueId shelf);
bool execClickWorld(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execClickUi(EngineController &game, const ScenarioStep &step, std::string *gapReason);
std::vector<DialogueId> listActiveNpcDialogueOptions();
std::vector<DialogueId> houseWindowDialogueOptions();
/**
 * A row of the Town Portal or Lloyd's Beacon window, the way a player reads and clicks it.
 */
struct DestinationRow {
    std::string name;                   // the row's kind, TOWN_PORTAL, SET_BEACON or RECALL_BEACON
    std::string text;                   // what the window shows for it
    std::function<void()> choose;       // the clicks that pick it
};
/**
 * @return                              True while the Town Portal or Lloyd's Beacon window is open.
 */
bool destinationWindowOpen();
/**
 * Records into `ctx` which destination window is open, so the next round's resume can open it again.
 *
 * @param ctx                           Replay context that receives the window.
 */
void noteDestinationWindow(ReplayContext &ctx);
/**
 * @return                              The rows of the open Town Portal or Lloyd's Beacon window, empty when neither is open.
 */
std::vector<DestinationRow> destinationWindowRows();
// The NPCs whose topic slot holds roster `rosterId`'s join topic, with the line that slot plays.
std::vector<std::pair<int, DialogueId>> joinTopicHolders(int rosterId);
/**
 * `speak-npc`'s play-mode presence rule.
 *
 * @param npcId                         NPC table index.
 * @param why                           Receives the reason when the NPC is not in reach.
 * @param atDoorOnly                    If not null, set to whether only the party standing at the NPC's own house door
 *                                      put the NPC in reach.
 * @return                              Whether the party can talk to the NPC from where it stands.
 */
bool npcInReach(int npcId, std::string *why, bool *atDoorOnly = nullptr);
bool daggerWoundInnOpen();
bool daggerWoundInnOnThisMap();
bool execPressButton(EngineController &game, const ScenarioStep &step, std::string *gapReason);
int dialogueOptionFingerprintId(DialogueId option, NPCData *npcData);
std::string dialogueFingerprint();
bool execHouseNpc(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execDialogChoice(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execDialogInput(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool resolvePlatformKey(std::string_view keyName, PlatformKey *outKey);
bool execPressKey(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execTurnBased(EngineController &game, const ScenarioStep &step, std::string *gapReason);
// `macro-fight` (the brain's `fight:<target>`): party turns until the target is dead, out of reach, or a new hostile.
bool execMacroFight(EngineController &game, const ScenarioStep &step, std::string *gapReason);
// `macro-retreat` (the brain's `retreat`): party turns walking toward the nearest map exit, until it is reached, no
// hostile is in reach, the way is blocked, or a new event interrupts it.
bool execMacroRetreat(EngineController &game, const ScenarioStep &step, std::string *gapReason);
/**
 * `pass-turn`: in turn-based mode the members on turn pass, the way the pass key does, and the monsters take their turns.
 * With `until` set to a member's name the passing stops when that member is on turn, and without it when the party's
 * turn comes up again after the monsters have acted.
 *
 * @param game                          The engine controller.
 * @param step                          The `pass-turn` step, with its optional `until` field.
 * @param[out] gapReason                Set when the step cannot run.
 * @return                             False with `gapReason` set outside turn-based mode or for an unknown `until`.
 */
bool execPassTurn(EngineController &game, const ScenarioStep &step, std::string *gapReason);
/**
 * @param slot                          A paperdoll slot.
 * @return                              The name `macro-equip` takes for the slot, "ring2" to "ring6" for the rings past the first.
 */
std::string wornSlotName(ItemSlot slot);
// `macro-shoot` (the brain's `shoot:<target>`): party turns where each member with a bow shoots the target and the
// others pass, until the target is dead, a new event interrupts, or it comes into melee reach and the fight macro takes over.
bool execMacroShoot(EngineController &game, const ScenarioStep &step, std::string *gapReason);
// `macro-keep-distance` (the brain's `keep_distance:<target>`): one party turn that turns away from the target and walks back.
bool execMacroKeepDistance(EngineController &game, const ScenarioStep &step, std::string *gapReason);
// `macro-equip`, `macro-buy`, `macro-sell`, `macro-loot` (the brain's equip, buy, sell, loot). Each runs one existing
// verb and sets `g_lastMacroConsequence` to the line it logs; a refusal is an outcome, not a gap. `shop` on buy/sell walks the
// party into that house first; buy with no `item` takes the cheapest potion on the open row.
bool execMacroEquip(const ScenarioStep &step, std::string *gapReason);
/**
 * `macro-unequip`, a worn item comes off into the member's pack, as a player takes it off the paperdoll and drops it
 * into the backpack. Sets `g_lastMacroConsequence` like the other macros.
 * @param step                          `member` and `slot` (a name `party.members[].worn` lists, ring2 to ring6 included).
 * @param gapReason                     Set when a field is missing or names no slot.
 * @return                              False only with `gapReason` set. A bare slot or a full pack is a refusal outcome.
 */
bool execMacroUnequip(const ScenarioStep &step, std::string *gapReason);
bool execMacroBuy(EngineController &game, const ScenarioStep &step, ReplayContext &ctx);
bool execMacroSell(EngineController &game, const ScenarioStep &step);
bool execMacroRepair(EngineController &game, const ScenarioStep &step);
// `macro-drink` (fields `member`, `potion`) drinks a carried potion through `use-item`. `macro-mix` (fields `bottle`,
// `reagent`) combines a carried reagent into a carried Potion Bottle with the engine's right-click combine. Both set
// `g_lastMacroConsequence` like the other macros.
bool execMacroDrink(EngineController &game, const ScenarioStep &step);
bool execMacroMix(EngineController &game, const ScenarioStep &step);
bool execMacroLoot(EngineController &game, const ScenarioStep &step, ReplayContext &ctx);
// `macro-hunt` (the brain's hunt): fields `group` (a monster id or name), `hp_floor` (percent), `max_kills`. Fights
// the group's members on the current map one engagement at a time, loots their bodies, and reports the result in g_lastMacroHunt.
struct MacroHuntOutcome {
    bool ran = false;
    std::string stop;  // "max kills" / "no target left" / "hp floor ..." / "party died" / "engagement limit"
    int kills = 0;        // deaths the party's own engagements paid XP for
    int othersKilled = 0; // group deaths in an engagement that paid no XP, not looted
    uint64_t xpGained = 0;
    int goldGained = 0;
    int itemsLooted = 0;
    int hpAfter = 0;
    float walkUnits = 0;      // each walk's start-to-end distance, so a walk that bends counts as its straight line
    bool walkedTurnBased = false;  // a walk ran with turn-based on, because the Enter toggle could not leave it
    std::string turnBasedRefusal;  // the Enter toggle's refusal to leave turn-based before the last walk that was refused
    std::vector<int> swings;  // the swings each engagement took, in order
};
extern MacroHuntOutcome g_lastMacroHunt;  // defined in ScenarioReplayState.cpp
bool execMacroHunt(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// `macro-buff` and `macro-detect` (the brain's buff and detect). Each casts the named `spell` as the caster `cast-spell`
// picks, and sets `g_lastMacroConsequence` to the SP and buffs (or the hostiles the minimap draws under Wizard Eye) around it.
bool execMacroBuff(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execMacroDetect(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// `macro-heal` (the brain's heal, fields `spell` as the enum name and `member`). The first party member who knows the spell
// and has its SP casts it on `member`. `g_lastMacroConsequence` reports the SP and HP around the cast.
bool execMacroHeal(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// `macro-cast` (the brain's cast, fields `member`, `spell` as the enum name and `target` as the monster's name). The named
// member casts a monster-targeted spell at a monster in view, on its turn in a turn-based fight.
bool execMacroCast(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// whether `castSpell` aims the spell at a monster in view (CastSpellInfo's ON_CAST_TargetedActor damage group).
bool spellTargetsMonster(SpellId spell);
bool spellAimsAtMonster(SpellId spell);  // spellTargetsMonster plus Berserk, Enslave, Paralyze, Control Undead, Telepathy
bool spellAimsAtBody(SpellId spell);  // spellAimsAtMonster plus Dark Reanimate, Spirit Fate and Body First Aid
// `macro-route-around` (the brain's route_around). Walks to x/y/z around the known hostiles, or reports why it did not.
bool execMacroRouteAround(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// `macro-recruit` (the brain's recruit): speaks to the roster row's NPC and picks its 601-649 join topic.
// A bench hero is hired from the Dagger Wound inn, walking the party into it first when it is elsewhere on that map.
bool execMacroRecruit(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// `macro-dismiss` (the brain's dismiss): benches the named hired member at the Dagger Wound inn, pressing its two-click
// Dismiss button twice inside the one step.
bool execMacroDismiss(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// `macro-train` (the brain's train): walks the party into the member's training hall, waits for it to open, trains him
// with `train-level` and leaves the hall. A refusal is an outcome, reported like the other macros.
bool execMacroTrain(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// `macro-learn` (the brain's learn): picks the named skill off the teacher's Learn Skills row for the named member, in
// one step. A refusal is an outcome, reported like the other macros.
bool execMacroLearn(EngineController &game, const ScenarioStep &step, std::string *gapReason);
extern std::string g_lastMacroConsequence;  // defined in ScenarioReplayState.cpp
extern std::string g_lastMacroName;  // defined in ScenarioReplayState.cpp
// The NPC whose dialogue this map opened by itself when the last resume loaded it, 0 = none. The resume closes that dialogue so the
// verbs of the world keep working, and `speak-npc` reaches this NPC as one who stands before the party. Defined in ScenarioReplayState.cpp.
extern int g_mapGreeterNpcId;
bool execJump(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execWalkPath(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execFlyToward(EngineController &game, const ScenarioStep &step, std::string *gapReason);
void neutralizeAmbientHostiles();
bool execMoveToActor(EngineController &game, ReplayContext &ctx, std::string *gapReason);
bool teleportThroughDoor(EngineController &game, const std::string &destName, std::string *gapReason);
bool teleportToMapByNameAt(EngineController &game, const std::string &destName, Vec3f pos, std::string *gapReason);
bool teleportToMapByName(EngineController &game, const std::string &destName, std::string *gapReason);
std::optional<ChestFaceEntry> resolveChestFaceEntry(int chestId);
bool chestEntranceDistance(int chestId, float *outDist);
/**
 * @param zLow                          Bottom of a vertical span, a face's lowest point.
 * @param zHigh                         Top of that span.
 * @return                              How far the span is above the party's head or below its feet, 0 when the party's body
 *                                      overlaps it.
 */
float partyHeightGap(float zLow, float zHigh);
bool execInteractChest(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// the model-free sweep of one map (see the verb's comment in ScenarioReplayVerbs.cpp).
bool execSweepMap(EngineController &game, const ScenarioStep &step, std::string *gapReason);
std::string sweepUnlistedEventsJson();
bool execPickUpItem(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execLootActor(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execInteractFace(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);

// (epic field A0): the ONE honest press predicate - real engine pick
// (`engine->PickKeyboard` + `vis_decoration_noevent_filter`/`vis_door_filter`) +
// `DoInteractionWithTopmostZObject`, never a direct `eventProcessor` call - the idiom the D5 recons
// proved honest. `execPressFace` and the situation card's `press-face`
// affordance rows both call this SAME function, so a row can never say `allowed:true` for a press
// the verb would then refuse (A1's "one predicate, card never lies" rule, ).
struct HonestPressCheck {
    bool allowed = false;
    std::string reason;
    int resolvedFaceId = -1;   // what the honest pick actually resolved to, -1 if nothing.
    int resolvedEventId = -1;
    bool turnNeeded = false;   // true if the current view isn't already close enough to the target.
    int turnYaw = 0;           // the game-yaw the party would need to face the target face.
};
HonestPressCheck probePressFaceHonest(EngineController &game, int faceId, bool activate);
bool execPressFace(EngineController &game, const ScenarioStep &step, std::string *gapReason);
// honest pick of a LEVEL DECORATION (outdoor + indoor), addressed by {decoration: id} or {event: id}.
bool execPressDecoration(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execUseObject(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execWaitTicks(EngineController &game, const ScenarioStep &step, std::string *gapReason);
// `ride-door` - board a door car, stand still until it settles, walk to a fixed step-off point (see the definition).
bool execRideDoor(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// the car deck's centroid (face 1509 of door 71), for the step-off check in the test.
bool rideDoorDeckCentroid(Vec3f *out);
// a ride-door leg is reached within this radius. Half a walking step: a walking frame is 36-39 u (measured on the Castle of Fire
// deck, PM ruling #5), so a 16 u stop cannot always be hit. Pairwise exit spread is then at most 2x this (40 u).
constexpr float kRideArrivalRadius = 20.0f;

bool execRest(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execRentRoom(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execHealAt(EngineController &game, const ScenarioStep &step, std::string *gapReason);

// (A1): affordances BEFORE the action. Each verb's refusal branches live in ONE predicate returning
// the verb's own refusal text ("" = allowed); the verb and the situation card's `affordances` rows both call
// it, so the card cannot say `allowed` for a step the verb then refuses (GAME_TEST MM8.AffordancesAgreeWithVerbs
// executes every row and compares). A row is what a planner would submit: `steps` run in order (a
// `select-character` first for a non-active member), the row is refused iff any step is.
std::string restRefusal();
bool isRecruitedParty();
std::string selectCharacterRefusal(int slot, const std::string &characterArg);
std::string castSpellRefusal(SpellId spell, int memberOverride);
std::string useItemRefusal(std::string_view itemName, InventoryEntry *outEntry);
std::string sellItemRefusal(std::string_view itemName, InventoryEntry *outEntry);
std::string clickWorldRefusal(const std::string &mark, HouseId *house);
struct VerbAffordance {
    std::string verb;
    std::string argsJson;  // the row's own args, already `"key": value, ...` (no braces), empty for none
    std::vector<ScenarioStep> steps;
    bool allowed = true;
    std::string reason;  // the verb's own refusal text, "" when allowed
    std::string toJson() const;
};
// Row caps PER GROUP (; the shared `kMaxAffordanceRows` = 3 door/chest/press-face counter is untouched).
constexpr size_t kMaxCastRows = 8;
constexpr size_t kMaxCastRowsPerMember = 2;
constexpr size_t kMaxUseItemRows = 3;
constexpr size_t kMaxSellItemRows = 3;
constexpr size_t kMaxEquipRows = 3;
constexpr size_t kMaxClickWorldRows = 4;
std::vector<VerbAffordance> collectVerbAffordances();  // rest, cast-spell, use/sell/equip-item (not house rows)
VerbAffordance clickWorldAffordance(const std::string &houseName);
std::string buyItemRefusal(int index, const Item **outItem, int *outPrice);
std::string trainSkillRefusal(const std::string &skillName, Character &character, Skill *outSkill);
int fireGuildPriceFor(const Character &character);
std::string rentRoomRefusal(const std::string &innName);
std::string enterDoorPreRefusal(const std::string &target, const EntranceInfo **outEntrance);
std::string enterDoorRangeRefusal(const std::string &target, float dist, float maxDist);
constexpr size_t kMaxBuyRows = 3;
constexpr size_t kMaxEnterDoorRows = 3;
// A door's row, or nothing when the verb's outcome cannot be predicted (the party stands at the stair's foot,
// where `enter-door` climbs before it measures).
std::optional<VerbAffordance> enterDoorAffordance(const std::string &doorName);
bool eventIsMoveToMap(int eventId, EvtInstruction *outIns);
bool eventIsSameMapTeleport(int eventId);  // first action is a same-map MoveToMap (a teleport-back trap floor)
const EntranceInfo *resolveDoorEntranceEntry(const std::string &doorName);
bool doorEntranceDistance(const std::string &doorName, float *outDist);
bool execWalkRoute(EngineController &game, const ScenarioStep &step, std::string *gapReason,
                   ReplayContext *ctx = nullptr);
float climbEntranceStairIfNeeded(EngineController &game, const EntranceInfo &entrance, float dist, float maxDist);
bool execEnterDoor(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execCrossFootTravelEdge(EngineController &game, int edgeDirection, MapId expectedDestination, std::string *gapReason);
std::string currentMapDisplayName();
// ponytail: the one-frame swing wait (retail recovery, 0.05 game-min floor) is scoped to the Plane Between Planes + the
// four Prison of the Lord maps (M19). Map-wide it moved other cards' kill order/body positions and turned
// garrote-whistlebone-deftclaw red (step 10 loot-actor, 751 u from the body). Upgrade = prove a general rule per card family.
bool fineSwingWait();
extern bool g_forceFineSwingWait;  // test-only: GAME_TESTs on Dagger Wound force the scope on; defined in ScenarioReplayState.cpp
// The 15-game-min undamageable window and the 90-min per-actor cap share this scope (unscoped they dropped garrote's dragons).
bool isMapDisplayName(const std::string &name);
int parseChestTarget(const ScenarioStep &step, const std::string &target);
int parseFaceEventTarget(const ScenarioStep &step, const std::string &target);
bool faceCentroidForEventId(int eventId, Vec3f *out, Vec3f *normal = nullptr);
std::vector<int> listedEventsNamed(const std::string &label);
/**
 * @param decoration                    A level decoration that carries an event.
 * @return                              Its name in the `interactables` list: the event's hint, else the decoration's own hint.
 */
std::string decorationLabel(const LevelDecoration &decoration);
/**
 * @return                              Indices into pLevelDecorations of the drawn decorations carrying an event that the
 *                                      `interactables` list shows, nearest first.
 */
std::vector<int> listedDecorations();
bool passageSpotNamed(const std::string &target, Vec3f *out);
bool groundItemSpotNamed(const std::string &target, Vec3f *out);
bool resolveGoToGoal(const ScenarioStep &step, GoToGoal *g, std::string *why);

/**
 * The refusal of a go-to whose target names nothing the walk could head for, asked before the walk leaves a house, ends
 * turn-based mode or takes a step.
 * @param step                      The go-to step.
 * @return                          The refusal, or "" when the target resolves here or is a place of another map.
 */
std::string goToUnresolvedRefusal(const ScenarioStep &step);
bool goToArrived(const GoToGoal &g, float *dist);
int hostileIndexWithin(float radius);
std::string closedPadsExplanation(const Vec3f &goal);
std::string describeGroundAround(EngineController &game);
/// @param houseName                    house or map name to price a `go-to` to
/// @param reuseComponents              keep the island labelling an earlier call from the same spot and world state made
///                                     (a situation dump prices several houses from one position) instead of reflooding
GoToCost estimateGoToCost(const std::string &houseName, bool reuseComponents = false);
ScenarioStep goToPointStep(const Vec3f &at, std::optional<float> reach);
bool execGoTo(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
// What the serve loop answers for a step in which the whole party fell: the death, the map and the gold, then what the verb said.
std::string partyFellAnswer(const std::string &verb, MapId mapBefore, int goldBefore, const std::string &said);
// `execGoTo` resumed while a hostile halts it, false with a gap when the resume gains no ground outside the executor.
bool resumeHaltedGoTo(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
/**
 * Ticks until a map change a step has scheduled is loaded and the party stands at its arrival point, so the step's
 * snapshot is not written with the new map and the old position. Ticks nothing when no map change is in flight.
 *
 * @param game                          The engine controller.
 */
void landPendingMapChange(EngineController &game);
/**
 * Serve mode's step boundary: loads the snapshot just written after a step, so the next step starts from the state a
 * fresh per-round process would resume into, and puts back the status line the action itself left.
 *
 * @param game                          The engine controller.
 * @param justSaved                    the `.dod` written for the step that just ran, `.ctx` sidecar next to it
 * @param ctx                           replay context, re-read from the sidecar
 */
void reloadAtStepBoundary(EngineController &game, const std::filesystem::path &justSaved, ReplayContext &ctx);
// Clears the outcomes that describe the last action (walk, attack, go-to, events) before serve mode runs the next one.
void resetLastActionOutcomes();
// (E5-G): the card lane's `go-to` - `execGoTo`, re-issued (bounded) while it ends `time_budget` /
// `wall_clock` having closed at least `minProgress` units. `g_lastGoTo.continuations` counts the re-issues.
bool execGoToContinuing(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason,
                        float minProgress = 150.0f, int maxContinuations = 4);
bool execSpeakNpc(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execSelectCharacter(const ScenarioStep &step, std::string *gapReason);
bool execPassItem(const ScenarioStep &step, std::string *gapReason);
bool execDropItem(const ScenarioStep &step, std::string *gapReason);
bool execArrangeInventory(const ScenarioStep &step, std::string *gapReason);
bool execEquipItem(const ScenarioStep &step, std::string *gapReason);
bool execUseItem(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool reflexTick(EngineController &game);
bool reflexCanStrikeActor(int actorId);
void reflexTurnBasedOnEncounter(EngineController &game, int actorIndex);
bool execClickDoll(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execBuySpellbook(const ScenarioStep &step, std::string *gapReason);
// `buy-spellbook` as the driver runs it - from the open guild's shelf with the guild's own buy click; with no guild open
// the player's party is refused, and only setup-style cards (no live party) keep the conjuring `execBuySpellbook`.
bool execBuySpellbookFromGuild(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execLearnSpell(const ScenarioStep &step, std::string *gapReason);
bool execTrainSkill(const ScenarioStep &step, std::string *gapReason);
bool execTrainLevel(EngineController &game, const ScenarioStep &step, std::string *gapReason);
HouseId trainingHallOnThisMap();  // the hall the party stands in, else the nearest on this map, HOUSE_INVALID when the map has none
bool houseIsOpenNow(HouseId house);
bool execSpendSkillPoints(const ScenarioStep &step, std::string *gapReason);
bool execBuyItem(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execSellItem(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execDepositBankGold(const ScenarioStep &step, std::string *gapReason);
bool execWithdrawBankGold(const ScenarioStep &step, std::string *gapReason);
bool execSaveGame(EngineController &game, ReplayContext &ctx, std::string *gapReason);
bool execLoadGame(EngineController &game, ReplayContext &ctx, std::string *gapReason);
bool execSetupSeedRng(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupNearbyN(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupHostileRange(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupReflexes(const ScenarioSetupOp &op, std::string *gapReason);
bool parseOffset(std::string_view raw, Vec3f *out);
bool execSetupSurvivableDamage(const ScenarioSetupOp &op, std::string *gapReason);
bool conditionByName(std::string_view name, Condition *condition);
bool execSetupDisableAutoFight(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetup(EngineController &game, const std::vector<ScenarioSetupOp> &setup, ReplayContext &ctx, std::string *gapReason);
bool execCastSpell(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execAdvanceTime(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool magicSchoolByName(std::string_view name, MagicSchool *school);
bool execOpenSpellbook(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool uiMessageTypeByName(std::string_view name, UIMessageType *outMsg);
bool execUiMsg(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execStepImpl(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execStep(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
GUIWindow *findWindow(WindowType type);
std::vector<int> buttonIndices(GUIWindow *window, std::string_view prefix);
std::string intArrayJson(const std::vector<int> &values);
std::string dialogueName(DialogueId dialogue);
std::string skillsTaughtJsonArray();
bool isLiveActor(const Actor *actor);
std::string factValueJson(std::string_view key, const ReplayContext &ctx);
std::vector<std::pair<std::string, std::string>> computeFacts(const ScenarioCheckpoint &checkpoint, const ReplayContext &ctx);
std::filesystem::path failTraceDir(const std::filesystem::path &repoRoot, std::string_view scenarioId, int stepNum);
std::string hostilityName(MonsterHostility hostility);
std::vector<std::pair<std::string, std::string>> failTraceFacts(const Scenario &scenario, const ReplayContext &ctx);
bool writeFailTraceScreenshot(EngineController &game, const std::filesystem::path &dir, std::string *unavailableReason);
void writeFailTraceManifest(const std::filesystem::path &dir, std::string_view scenarioId, int stepNum, std::string_view verb,
                             std::string_view gapReason, bool screenshotWritten, std::string_view screenshotUnavailableReason);
void writeFailTrace(EngineController &game, const Scenario &scenario, int stepNum, std::string_view verb,
                     std::string_view gapReason, const ReplayContext &ctx);
void trackNearestHostileIfAny(ReplayContext &ctx);
bool applyPrecondition(EngineController &game, const std::map<std::string, std::string> &precondition, ReplayContext &ctx, bool dismissIntroDialogue, std::string *gapReason);
void restoreDialogueOnResume(EngineController &game, const ReplayContext &ctx);
void restoreActiveMemberOnResume(const ReplayContext &ctx);
bool resumeFromSnapshot(EngineController &game, const std::filesystem::path &snapshotPath,
                        ReplayContext &ctx, std::string *gapReason);
bool envServeMode();
int envServeIdleSeconds();
void writeFileAtomically(const std::filesystem::path &path, const std::string &text);
ScenarioStep stepFromRequest(const Json &request);
void serveLoop(EngineController &game, const Scenario &scenario, ReplayContext &ctx,
               const std::filesystem::path &outDir);
void replayScenario(EngineController &game, const Scenario &scenario);
void replayScenarioById(EngineController &game, std::string_view scenarioId);
bool isSameMapMoveToMapDest(std::string_view destFile, std::string_view ownFileName);

}  // namespace mm8replay
