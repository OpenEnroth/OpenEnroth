// SPDX-License-Identifier: MIT
// Part of the MM8 player program (project notes): the engine in serve mode, player-level commands only.
#include <fmt/format.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <charconv>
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

#include "ScenarioReplay.h"
#include "NavMeshPlanner.h"

namespace mm8replay {

std::vector<std::string> g_extraAffordances;  // interact-face rows the interactables block adds (idol-run 2026-09-09)
// see the extern's own comment in ScenarioReplay.h.
bool g_reconLogSectorRoute = false;
// The map's own dry-walk COMPONENTS, built once per map and cached (idol-run 2026-09-08). Asking "can I walk
// from A to B" per pad per call was both expensive and wrong: the search asked about the EVENT's
// landing coordinates while the party ends up a cell or two away, and when those two cells sit in
// differently-connected spots the plan oscillated (measured: ride pad 453 out, then plan
// "465 > 453" from the landing and ride straight back). A component label answers for the whole
// neighbourhood at once, so "where the party actually is" and "where the script says it lands"
// agree by construction as long as they are the same island.
//
// Seeds are the places that matter - the party plus every pad plate and landing - so the labelling
// costs at most a couple of floods per pad, once, rather than one per edge per call.
std::map<std::pair<int, int>, int> g_componentLabel;
MapId g_componentMapId = MAP_INVALID;
bool g_componentDryOnly = true;
// The pads to ride, in order, to get from `from` to `goal` - empty when the goal is already
// dry-walkable (nothing to ride) or when no chain of open pads reaches it (nothing to say).
// Bounded at four hops: the whole archipelago is three.
// The cells the party has actually landed in on this map, most recent first (idol-run 2026-09-08). A plan
// whose first hop drops it back into one of them is the oscillation this file already measured -
// ride 453 out, then plan "465 > 453" from the landing and ride straight back - and it comes from
// the search trusting the EVENT's own landing coordinates while the party ends up a cell or two
// away with different connectivity. Rather than pretend the two agree, refuse to re-enter a cell
// we have just been in.
std::vector<std::pair<int, int>> g_padLandingHistory;
MapId g_padLandingHistoryMapId = MAP_INVALID;
// Set by `execWalkToward`/`execWalkVia`/`execWalkRoute` to whichever leg's target is currently
// active or was last attempted - `writeSituationJson`'s own `corridor`/`route` keys always project
// onto this, so a fresh reading is available on every dump without a separate agent step to ask
// for one.
Vec3f g_corridorGoal{};
bool g_corridorGoalValid = false;
// Where the corridor in the situation dump is anchored after a `corridor-changed` stop: the start of
// the burst that saw the change, the same corridor the check itself judged (a burst ends AT its
// goal, so a party-to-goal corridor would be empty exactly when the stop needs explaining).
Vec3f g_corridorFrom{};
bool g_corridorFromValid = false;
// hostile-in-range radius R, scenario-overridable via `setup: { hostile_range: N }`
// (mirrors `nearby_n`'s own idiom above). Default picked bigger than a real attack's melee range
// (~300-400 units, own measurement, `execMoveToActor`'s local `kMeleeRange`) so this
// fires as an early warning BEFORE the party is already in melee with it, not at the same instant
// - a round number, not tuned against any one corpus scenario.
float g_situationHostileRangeR = 500.0f;
EventBaseline g_eventBaseline;
// Serialized JSON objects (already-formatted, same idiom as `compactContactJson`'s own caller)
// observed since the last `writeSituationJson` drain.
std::vector<std::string> g_pendingEvents;
std::string g_lastDamageCause;
WalkTowardOutcome g_lastWalkToward;
WalkViaOutcome g_lastWalkVia;
WalkRouteOutcome g_lastWalkRoute;
// (run 3): counts local-field detours actually built by `runWalkViaLeg` - reset at the
// start of `execWalkRoute`/`execWalkVia`, reported in `walk-route`'s own `gapReason` string so the
// closing measurement can cite "field routes built vs legs" without a separate log grep.
int g_localFieldRoutesBuilt = 0;
GoToOutcome g_lastGoTo;
ReflexSettings g_reflexes;
bool g_executorMode = false;
bool g_goToStopsOnHit = false;
bool g_playerGoTo = false;
std::string g_bodyAheadOfInvisibleParty;
DialogueId g_lastChosenTopic = DIALOGUE_NULL;
std::string g_pendingInterrupt;
std::function<void(int turns)> g_retreatTurnHook;
std::string g_lastRetreatOutcome;
std::function<void(int swings)> g_fightTurnHook;
std::function<void()> g_macroMidTurnHook;
std::string g_lastFightOutcome;
MacroHuntOutcome g_lastMacroHunt;
std::string g_lastMacroConsequence;
std::string g_lastMacroName;  // the macro that set g_lastMacroConsequence, as the dump's `last_macro` names it
int g_statusBarSeqAtStepStart = 0;
int g_mapGreeterNpcId = 0;
int g_replayIterationDelayMs = 0;
AttackOutcome g_lastAttack;
HuntSetOutcome g_lastHuntSet;
int g_lastFightSwingsTaken = 0;
int g_lastFightSwingCeiling = 0;
std::string g_lastFightBudgetStop;
bool g_lastPressTargetUndamageable = false;
bool g_forceFineSwingWait = false;
std::set<std::pair<int, int>> g_undamageableActors;
std::map<std::pair<int, int>, float> g_actorFightMinutes;
std::set<std::pair<int, int>> g_cappedActors;
std::set<std::pair<int, int>> g_uncappedActors;
std::vector<MovementLogEntry> g_movementLog;
// True if ANY tick within the most recently completed `walkForward` burst reported a real,
// party-scoped engine collision (`logMovementTick`'s own fresh `engineProbeMove` re-check,
// - never the raw post-tick `collision_state.pid`, which can carry a foreign actor's own
// collision by the time this is read) - not just the burst's LAST tick, which can read clear even
// on a burst that made no real progress (a party sliding along a wall pings between blocked/clear
// tick to tick), and not just OBJECT_Face - a decoration or a live actor stalls progress exactly
// as legitimately as a wall. Reset at the start of each `walkForward` call.
bool g_lastTickBlocked = false;
// The last non-empty collision `logMovementTick`'s own fresh party-scoped probe any
// tick actually reported - can read clear again by the time a stall is diagnosed (a slide against
// a wall pings blocked/clear tick to tick), so the stall report needs the last real collision
// seen, not whatever the most recent tick's own probe happens to hold at the exact moment it's
// read.
Pid g_lastNonEmptyCollision{};
// opt-in per-tick branch attribution, off by default so every other test pays nothing.
bool g_recordTickBranchCounts = false;
TickBranchCounts g_tickBranchCounts{};
void resetTickBranchCounts() { g_tickBranchCounts = TickBranchCounts{}; }
// see the forward declaration's own comment above - `execSetupNearbyN` (alongside the
// other setup ops) is the only writer besides this default.
int g_situationNearbyCount = 6;
bool g_publicView = false;
// MM8_SCENARIO_TRACE_BURSTS=1: one log line per walk burst (where it started, where it ended, what
// stopped it) - for reading a stalled walk off the log without the movement-log artifact.
extern const bool g_traceBursts = [] {
    const char *v = std::getenv("MM8_SCENARIO_TRACE_BURSTS");
    return v && std::string_view(v) == "1";
}();
// MM8_RIDE_TRACE=lo-hi - one `[RideTrace]` row per engine tick while chain steps lo..hi run (rideTraceRow). Unset is {1,0}: an empty range.
extern const std::pair<int, int> g_rideTraceSteps = [] {
    const char *v = std::getenv("MM8_RIDE_TRACE");
    int lo = 0, hi = 0;
    if (v) {
        const std::string_view range(v);
        const size_t dash = range.find('-');
        if (dash != std::string_view::npos && dash > 0) {
            const auto loResult = std::from_chars(range.data(), range.data() + dash, lo);
            const auto hiResult = std::from_chars(range.data() + dash + 1, range.data() + range.size(), hi);
            if (loResult.ec == std::errc() && hiResult.ec == std::errc())
                return std::pair{lo, hi};
        }
    }
    return std::pair{1, 0};
}();
int g_rideTraceStep = 0;  // set by the step loop in ScenarioReplayDriver.cpp
// The whole burst, run dry through the engine's own movement tick before a key is touched. How many
// of `ticks` frames of walking along the party's facing to take:
//  - never past the frame where the party leaves the floor for a fall the engine would charge for,
//    or one it never lands from. The illusory-floor room of the Abandoned Temple is the case: its
//    safe trail is ~128 units wide and turns every ~150, a burst is ~620, and every sampled-floor
//    guard before this one looked at one or two points ahead and then walked eight frames;
//  - and, given a `goal` the burst can reach (its closest frame comes within `goalTolerance`), no
//    further than that frame - a player lets go of the key on arrival. A full burst is ~620 units;
//    walked at a goal 170 units away it overshot by 440, turned round, overshot back, and so on until
//    the tick budget ran out (measured: the sidestep fixture, 200 frames of that, distance closed
//    -49). A goal the burst cannot reach (a wall between) gets the whole burst: the party keeps the
//    key held and slides along the wall, past the goal's projection, the way it rounds a building.
// Returns 0 when not even one frame is safe.
bool g_lastBurstRefused = false;  // `walkForward` refused to take even one frame - see `walkTowards`
float g_lastExpectedTravelPerTick = 0.0f;  // from the burst's own dry run - the yardstick for "blocked"
Pid g_lastDryRunCollision{};               // what that dry run pressed against, if anything
Vec3f g_lastDryRunCollisionAt{};           // ...and where the party was when it did
// Walk to a point with real key presses: turn to face it, walk forward in bursts, judged entirely
// by the engine's own per-tick result. This is deliberately NOT pathfinding - it is what a player
// does with the keyboard for one leg of a plan - so the CALLER (`runWalkViaLeg`/`walk-route`) owns
// routing and replanning; this function only ever executes one straight leg and reports honestly
// whether it stalled doing so.
// (epic P5): retires the blind quarter-turn-and-walk-6-bursts sidestep this
// function used to fire on two consecutive blocked bursts - measured to have
// thrown the party 3507 units off a platform, because it picked a heading with no knowledge of
// what was actually there. "Stuck" now just STOPS this leg (`*stalled = true`) and hands control
// back to the caller, which re-samples P1's field (outdoors) or P4's sector graph (indoors) from
// the party's ACTUAL current position and replans - never a guessed heading.
// (binding rule 3): "stuck" is read straight from `g_lastTickBlocked` - the ENGINE's own
// collision result (`collision_state.pid`) for the tick that just ran - never a planar-distance
// poll re-derived after the fact. That poll (own measured regression) reads a real
// stair/slope climb - forward progress mostly in z - as "no progress"; the engine's own per-tick
// verdict does not have that blind spot. Arrival is 3D for the same reason (AC3): a pose
// on the ground below a raised goal is not "arrived".
// idol-run 2026-09-09: a game-time deadline for the walk verbs. Measured: walk-route averaged 2.4 game HOURS
// per call - a leg with an automatic burst budget slides along a wall for tens of game minutes - and the
// exhaustion rule turned those hours into a dead party. Set by the walk verbs to now + 15 game minutes;
// `walkTowards` stops at the deadline (not "stalled", not "arrived"); callers read `g_walkDeadlineHit`.
Time g_walkDeadline = Time::fromTicks(std::numeric_limits<int64_t>::max() / 4);
bool g_walkDeadlineHit = false;
int g_padRides = 0;  // steward 2026-09-09: pads that fired under a walk, ever - callers diff it across a call
int g_drowningLegStalls = 0;  // callers diff it across a call
bool g_walkDeadlineArmedByCaller = false;  // the dispatcher's keep-trying loop owns ONE budget for all its attempts
// idol-run 2026-09-09: rooms the party has walked through, recorded on every burst - a whole stair of
// sectors crossed inside one walk left the card's `passages` calling the way back "unvisited" (measured).
MapId g_visitedSectorsMap = MAP_INVALID;
std::set<int> g_visitedSectors;
// === Map-wide coarse field (epic P7) ========================================
// `sampleTraversabilityField` above is LOCAL (P1's own ~3200-unit window around the party) - a
// wall/ledge longer than that window is invisible to it, so the long-range leg (`replanOutdoor`
// below) can only ever re-derive the same wall-adjacent dead end forever (own measured
// root cause for the Abandoned Temple route: 3/3 runs stalled ~11k units short against the SAME
// `model#104` faces, 40/40 replans spent). This is the same engine-sourced field/edge-cost oracle,
// just sampled ONCE per map at a coarse stride wide enough to see the whole route in one shot
// instead of resampling forever at its own edge - reusing `sampleTraversabilityField`/
// `planFieldRoute` verbatim (no second passability model) rather than inventing a parallel graph
// type, per this epic's own "one navigation-grid idiom" precedent (`TraversabilityField`'s own
// header comment). Cached by `MapId` - a fresh map recomputes once, not per replan/per call.
MapId g_entranceTableMapId = MAP_INVALID;
std::map<std::pair<int, int>, EntranceGeom> g_entranceGeomCache;  // (modelId, faceId) -> geometry
MapId g_entranceGeomCacheMapId = MAP_INVALID;
std::vector<EntranceInfo> g_entranceTable;
Vec3f g_entranceTablePartyPos{};  // where the party stood when the table above was built (idol-run 2026-09-08)
// (epic C4): scenario-settable via `setup: { disable_auto_fight: true }`,
// default false so nothing existing changes. On, this function's own automatic invocation (from
// the leg walker's fight ladder) is skipped - a stall against a hostile actor aborts the
// walk exactly like hitting the party-HP floor or the fights-per-walk bound already do (an
// EXISTING `FightOutcome::Aborted` branch, not a new one), rather than swinging on the agent's
// behalf. The agent's own `attack` verb is the only thing that fights once this is on.
bool g_disableAutoFight = false;

// every replay global above is process-lifetime, and several are keyed by MapId only - so a GAME_TEST that
// filled them on map X leaked into the next test that visited map X (D19 Hop -> LiftRideTrace/LiftTopStall: the walk
// diverged in "go-to event 27" only when the two ran in the same process). Called once per test from the gtest
// listener below. Deliberately NOT reset: g_traceBursts (const, env-driven) and g_huntActivationApproach
// (a test's own red-control switch, restored by that test).
void resetScenarioReplayState() {
    g_extraAffordances.clear();
    g_reconLogSectorRoute = false;
    g_componentLabel.clear();
    g_componentMapId = MAP_INVALID;
    g_componentDryOnly = true;
    g_padLandingHistory.clear();
    g_padLandingHistoryMapId = MAP_INVALID;
    g_corridorGoal = Vec3f{};
    g_corridorGoalValid = false;
    g_corridorFrom = Vec3f{};
    g_corridorFromValid = false;
    g_situationHostileRangeR = 500.0f;
    g_reflexes = ReflexSettings{};
    g_eventBaseline = EventBaseline{};
    g_pendingEvents.clear();
    g_lastDamageCause.clear();
    g_lastWalkToward = WalkTowardOutcome{};
    g_lastWalkVia = WalkViaOutcome{};
    g_lastWalkRoute = WalkRouteOutcome{};
    g_localFieldRoutesBuilt = 0;
    g_lastGoTo = GoToOutcome{};
    g_lastAttack = AttackOutcome{};
    g_lastHuntSet = HuntSetOutcome{};
    g_lastFightSwingsTaken = 0;
    g_lastFightSwingCeiling = 0;
    g_lastFightBudgetStop.clear();
    g_lastPressTargetUndamageable = false;
    g_undamageableActors.clear();
    g_actorFightMinutes.clear();
    g_cappedActors.clear();
    g_uncappedActors.clear();
    g_movementLog.clear();
    g_lastTickBlocked = false;
    g_lastNonEmptyCollision = Pid{};
    g_recordTickBranchCounts = false;
    g_tickBranchCounts = TickBranchCounts{};
    g_situationNearbyCount = 6;
    g_lastBurstRefused = false;
    g_lastExpectedTravelPerTick = 0.0f;
    g_lastDryRunCollision = Pid{};
    g_lastDryRunCollisionAt = Vec3f{};
    g_walkDeadline = Time::fromTicks(std::numeric_limits<int64_t>::max() / 4);
    g_walkDeadlineHit = false;
    g_padRides = 0;
    g_walkDeadlineArmedByCaller = false;
    g_visitedSectorsMap = MAP_INVALID;
    g_visitedSectors.clear();
    g_entranceTableMapId = MAP_INVALID;
    g_entranceGeomCache.clear();
    g_entranceGeomCacheMapId = MAP_INVALID;
    g_entranceTable.clear();
    g_entranceTablePartyPos = Vec3f{};
    g_disableAutoFight = false;
    navmesh::invalidate();
    navmesh::forgetRefusals();
    g_navForceJump = false;
}

namespace {
struct ResetReplayStateListener : testing::EmptyTestEventListener {
    void OnTestStart(const testing::TestInfo &) override { resetScenarioReplayState(); }
};

// The listener list takes ownership.
[[maybe_unused]] const bool resetListenerRegistered = (testing::UnitTest::GetInstance()->listeners().Append(new ResetReplayStateListener), true);
}  // namespace

}  // namespace mm8replay
