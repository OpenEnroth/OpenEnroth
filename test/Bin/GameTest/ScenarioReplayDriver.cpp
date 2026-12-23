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

#include "Engine/Benchmark/RunRecord.h"
#include "Utility/ScopeGuard.h"
#include "Engine/Components/Control/WatchControl.h"
#include "Engine/Components/Deterministic/EngineDeterministicComponent.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Timer.h"
#include "GUI/UI/Houses/Training.h"
#include "GUI/UI/UITransition.h"
#include "Library/Platform/Application/PlatformApplication.h"

#include "ScenarioReplayDev.h"
#include "Utility/System/Fs.h"

namespace mm8replay {

std::filesystem::path repoScenariosDir() {
    if (const char *overrideDir = std::getenv("MM8_SCENARIOS_DIR"))
        return std::filesystem::path(overrideDir);
#if defined(MM8_REPO_ROOT_DIR) && __has_include("PrivatePath.h")
    return privatePath("scenarios");
#elif defined(MM8_REPO_ROOT_DIR)
    return std::filesystem::path(MM8_REPO_ROOT_DIR) / "scenarios";
#else
    throw std::runtime_error("MM8_REPO_ROOT_DIR not compiled in and MM8_SCENARIOS_DIR not set - can't find scenarios/.");
#endif
}

// a scenario's `precondition: { save: project data<name>.dod }` names a path relative to the
// repo root (same convention as `checkpoints[].screenshot` under `canon/`, see verify_scenarios.py) -
// not relative to `scenarios/`, so this resolves against the repo root directly rather than
// reusing repoScenariosDir()'s parent.
std::filesystem::path repoRootDir() {
#ifdef MM8_REPO_ROOT_DIR
    return std::filesystem::path(MM8_REPO_ROOT_DIR);
#else
    throw std::runtime_error("MM8_REPO_ROOT_DIR not compiled in - can't resolve a save path.");
#endif
}

std::filesystem::path findScenarioFile(const std::filesystem::path &scenariosDir, std::string_view id) {
    for (const std::filesystem::directory_entry &entry : std::filesystem::recursive_directory_iterator(scenariosDir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".yaml")
            continue;
        if (entry.path().parent_path().filename() == "example")
            continue;
        if (entry.path().stem() == id)
            return entry.path();
    }
    throw std::runtime_error(fmt::format("No scenario file found for id '{}' under '{}'.", id, scenariosDir.string()));
}

std::filesystem::path scenarioReplayOutDir(std::string_view scenarioId) {
    const char *overrideDir = std::getenv("MM8_SCENARIO_REPLAY_OUT_DIR");
    std::filesystem::path base = overrideDir ? std::filesystem::path(overrideDir)
                                              : std::filesystem::temp_directory_path() / "mm8-scenario-replay";
    std::filesystem::path dir = base / scenarioId;
    std::filesystem::create_directories(dir);
    return dir;
}

// Default-off: the batch mutation-fuzzer runner (this epic's next rung) is the intended
// consumer and arms this explicitly - `run-scenario-regression.sh` and the 40+ `ScenarioReplay_*`
// tests must stay bit-for-bit unaffected with the var unset.
bool envDumpInvariants() {
    const char *value = std::getenv("MM8_SCENARIO_DUMP_INVARIANTS");
    return value && std::string_view(value) == "1";
}

// === Situation brief (2026-09-04) ===================================================
// facts answer "what IS true", invariants answer "is anything broken". This answers the only
// question a PLANNER has: WHERE AM I AND WHAT CAN I ACTUALLY DO RIGHT NOW.
//
// Two halves, both read straight out of the running engine - nothing is invented here:
//   * what the UI offers  - the live button ids of every open window (`lWindowList` ->
//     `vButtons` -> `GUIButton::id`, which exists precisely "so that buttons can be referenced
//     from tests"). Earlier planning runs fed the model names from the hitbox atlas, a
//     vocabulary the engine does not use, so it could not hit anything in principle.
//   * what the MAP allows - the current map's event bytecode. Every `EVENT_Compare` is a gate;
//     whether it is open right now is answered by the engine's OWN predicate
//     (`Character::CompareVariable`, the exact call `EvtInterpreter` makes), not by a
//     re-implementation here.
// Together: the bytecode says what the map permits, the button list says what the screen
// offers. Everything the planner then does still goes through real verbs, so every rule of the
// game still applies.
//
// Default-off, same contract as `envDumpInvariants` above: a separate sibling file, so
// `<id>.facts.json` never gains keys the scenario didn't declare.
// Play mode (2026-09-04). Four verbs do not PLAY the game, they substitute for it:
// `raid-clear` calls Actor::Die directly, `teleport-map`/`use-door` jump by map name with no road
// and no doors, `open-chest` teleports the party to the chest, `encounter-enemy` spawns a monster
// next to the party. They are legitimate for constructing a vantage in a targeted regression, and
// ruinous in a scenario meant to prove the game can actually be PLAYED - a run using them can go
// green having tested nothing (measured: a quest scenario that used three of the four).
// So the ban is a gate, not a line in a prompt: with MM8_SCENARIO_PLAY_MODE=1 they refuse.
bool envPlayMode() {
    const char *value = std::getenv("MM8_SCENARIO_PLAY_MODE");
    return value && std::string_view(value) == "1";
}

// (epic D5, scope amendment §4 - founder binding, 2026-09-06 ~16:10Z): "every
// measurement in this epic now runs the party INVULNERABLE". Same opt-in-env-var idiom as
// `envPlayMode` above - a constructed test condition for the harness's OWN closing measurements,
// never a play-mode default; nothing about this ships. Applied via the engine's own real
// `debug.no_damage` config value (`GameConfig.h`), not a hand-rolled HP-floor hack.
bool envNoDamage() {
    const char *value = std::getenv("MM8_SCENARIO_NO_DAMAGE");
    return value && std::string_view(value) == "1";
}

// off unless the attempt runner's `--executor` sets it, so a plan without it never pauses.
bool envExecutorMode() {
    const char *value = std::getenv("MM8_SCENARIO_EXECUTOR");
    return value && std::string_view(value) == "1";
}

bool playModeRejects(std::string_view verb, std::string *gapReason) {
    // (epic D3): `trigger-door` is the SAME class of substitution as the other
    // five (a direct `switchDoorAnimation` call instead of the real UI path) and was simply
    // missing from this list - verified live against origin/master @ 905ba3dd2 before this ticket
    // touched anything. `enter-door` (this ticket's own new verb) is deliberately NOT here: it
    // goes through the real `eventProcessor`/`GUIWindow_IndoorEntryExit` transition path, the
    // honest primitive this ban exists to require instead of `use-door`/`teleport-map`.
    static constexpr std::string_view kSubstitutingVerbs[] = {
        "raid-clear", "teleport-map", "use-door", "open-chest", "encounter-enemy", "trigger-door"};
    for (std::string_view banned : kSubstitutingVerbs) {
        if (verb == banned) {
            *gapReason = fmt::format("play mode: '{}' substitutes for playing the game (see envPlayMode) - "
                                     "walk there, open the door, fight the monster.", verb);
            return true;
        }
    }
    return false;
}

// MM8_SCENARIO_SNAPSHOT_AT is a single 1-based step ("7"), a comma list ("3,9,40") or "all"
// (a snapshot before every step). The snapshot of step N is the state step N is about to run from,
// so MM8_SCENARIO_RESUME_STEP=N resumes exactly there.
bool envSnapshotWanted(int stepNum) {
    const char *value = std::getenv("MM8_SCENARIO_SNAPSHOT_AT");
    if (!value || !*value)
        return false;  // disabled
    std::string spec = value;
    if (spec == "all")
        return true;
    std::stringstream stream(spec);
    std::string token;
    while (std::getline(stream, token, ','))
        if (parseInt(token.c_str()) == stepNum)
            return true;
    return false;
}

ResumeSpec envResumeSpec() {
    const char *snapshotPath = std::getenv("MM8_SCENARIO_RESUME_SNAPSHOT");
    const char *step = std::getenv("MM8_SCENARIO_RESUME_STEP");
    if (!snapshotPath && !step)
        return {};
    if (!snapshotPath || !step)
        throw std::runtime_error("MM8_SCENARIO_RESUME_SNAPSHOT and MM8_SCENARIO_RESUME_STEP must both be set to resume a replay.");
    int stepNum = parseInt(step);
    // A malformed (non-numeric) or non-positive step would otherwise silently parse to 0 and fall
    // through every `resume.step > 0` check as "no resume requested" even though both env vars
    // were explicitly set - loud failure beats a request that's silently ignored.
    if (stepNum <= 0)
        throw std::runtime_error(fmt::format("MM8_SCENARIO_RESUME_STEP='{}' must be a positive 1-based step index.", step));
    return {std::filesystem::path(snapshotPath), stepNum};
}

std::filesystem::path snapshotCtxPathFor(const std::filesystem::path &dodPath) {
    return std::filesystem::path(dodPath).replace_extension(".ctx");
}

void writeSnapshot(EngineController &game, const std::filesystem::path &dir, int stepNum, const ReplayContext &ctx) {
    writeSnapshotFile(game, dir / fmt::format("snapshot-step{}.dod", stepNum), ctx);
}

// The turn engine's state as one line: "stage,initiative,action points,turns,ai timer,flag 1,player turn,flag 8" and then one
// ";type,id,initiative,action length,ai action" per queue entry. "" outside turn-based mode.
static std::string turnQueueLine() {
    if (!pParty->bTurnBasedModeOn)
        return {};
    const stru262_TurnBased &te = *pTurnEngine;
    std::string line = fmt::format("{},{},{},{},{},{},{},{}", std::to_underlying(te.turn_stage), te.turn_initiative, te.uActionPointsLeft, te.turns_count,
                                   te.ai_turn_timer.ticks(), (te.flags & TE_FLAG_1) ? 1 : 0, (te.flags & TE_PLAYER_TURN) ? 1 : 0,
                                   (te.flags & TE_FLAG_8_finished) ? 1 : 0);
    for (const TurnBased_QueueElem &entry : te.pQueue)
        line += fmt::format(";{},{},{},{},{}", std::to_underlying(entry.uPackedID.type()), entry.uPackedID.id(), entry.actor_initiative,
                            entry.uActionLength.ticks(), std::to_underlying(entry.AI_action_type));
    return line;
}

// Puts back the stage and the queue `turnQueueLine` wrote, over the fresh queue the mode's start has just built. A line that
// names a member or a monster that cannot act now is left alone, the fresh queue stands.
static void restoreTurnQueue(const std::string &line) {
    std::vector<std::vector<int64_t>> rows;
    std::stringstream entries(line);
    for (std::string entry; std::getline(entries, entry, ';');) {
        std::vector<int64_t> &row = rows.emplace_back();
        std::stringstream fields(entry);
        for (std::string field; std::getline(fields, field, ',');)
            row.push_back(parseInt64(field.c_str()));
    }
    if (rows.size() < 2 || rows[0].size() != 8)
        return;
    std::vector<TurnBased_QueueElem> queue;
    for (size_t i = 1; i < rows.size(); i++) {
        const std::vector<int64_t> &row = rows[i];
        if (row.size() != 5)
            return;
        const ObjectType type = static_cast<ObjectType>(row[0]);
        const int id = static_cast<int>(row[1]);
        const bool member = type == OBJECT_Character && id >= 0 && id < pParty->activeCharacterCount() && pParty->pCharacters[id].CanAct();
        const bool monster = type == OBJECT_Actor && id >= 0 && id < std::ssize(pActors) && pActors[id].CanAct();
        if (!member && !monster)
            return;
        TurnBased_QueueElem &entry = queue.emplace_back();
        entry.uPackedID = Pid(type, id);
        entry.actor_initiative = static_cast<int>(row[2]);
        entry.uActionLength = Duration::fromTicks(row[3]);
        entry.AI_action_type = static_cast<TurnEngineAiAction>(row[4]);
    }
    stru262_TurnBased &te = *pTurnEngine;
    te.turn_stage = static_cast<TurnEngineStep>(rows[0][0]);
    te.turn_initiative = static_cast<int>(rows[0][1]);
    te.uActionPointsLeft = static_cast<int>(rows[0][2]);
    te.turns_count = static_cast<int>(rows[0][3]);
    te.ai_turn_timer = Duration::fromTicks(rows[0][4]);
    te.flags = TurnEngineFlags();
    if (rows[0][5])
        te.flags |= TE_FLAG_1;
    if (rows[0][6])
        te.flags |= TE_PLAYER_TURN;
    if (rows[0][7])
        te.flags |= TE_FLAG_8_finished;
    for (const TurnBased_QueueElem &entry : queue)
        if (entry.uPackedID.type() == OBJECT_Actor)
            pActors[entry.uPackedID.id()].attributes |= ACTOR_STAND_IN_QUEUE;
    te.pQueue = std::move(queue);
}

void writeSnapshotFile(EngineController &game, const std::filesystem::path &dodPath, const ReplayContext &ctx) {
    Blob saved = game.saveGame();
    std::ofstream dodFile(dodPath, std::ios::binary);
    dodFile.write(reinterpret_cast<const char *>(saved.data()), static_cast<std::streamsize>(saved.size()));
    dodFile.close();

    // (epic C2): make sure the event baseline reflects state as of THIS instant
    // (a tick between the last dump/movement-tick and this snapshot could otherwise go unobserved)
    // before it's persisted below - same "flush before serialize" reasoning as the combat
    // baselines above.
    observeEvents();

    std::ofstream ctxFile(snapshotCtxPathFor(dodPath), std::ios::binary);
    ctxFile << "buildingInView=" << ctx.buildingInView << "\n";
    ctxFile << "baselineExperience=" << ctx.baselineExperience << "\n";
    ctxFile << "baselineGold=" << ctx.baselineGold << "\n";
    ctxFile << "baselineHp=" << ctx.baselineHp << "\n";
    ctxFile << "baselineLevel=" << ctx.baselineLevel << "\n";
    ctxFile << "baselineMaxHp=" << ctx.baselineMaxHp << "\n";
    ctxFile << "baselineMaxSp=" << ctx.baselineMaxSp << "\n";
    // see `ReplayContext::dialogueNpcIdToReopen`'s own comment for what this carries.
    ctxFile << "dialogueNpcIdToReopen=" << ctx.dialogueNpcIdToReopen << "\n";
    ctxFile << "houseToReopen=" << ctx.houseToReopen << "\n";
    ctxFile << "activeCharacterIndex=" << (pParty->hasActiveCharacter() ? pParty->activeCharacterIndex() : -1) << "\n";
    ctxFile << "houseNpcToReopen=" << ctx.houseNpcToReopen << "\n";
    ctxFile << "offerTopicToReopen=" << ctx.offerTopicToReopen << "\n";
    ctxFile << "houseRowToReopen=" << ctx.houseRowToReopen << "\n";
    ctxFile << "destinationWindowToReopen=" << ctx.destinationWindowToReopen << "\n";
    ctxFile << "destinationCasterToReopen=" << ctx.destinationCasterToReopen << "\n";
    ctxFile << "destinationFlagsToReopen=" << ctx.destinationFlagsToReopen << "\n";
    ctxFile << "hallTrainedLevels=";
    if (auto *hall = dynamic_cast<GUIWindow_Training *>(window_SpeakInHouse.get()))
        for (int levels : hall->trainedLevelsThisVisit())
            ctxFile << levels << ",";
    ctxFile << "\n";
    ctxFile << "turnBasedToReopen=" << (pParty->bTurnBasedModeOn ? 1 : 0) << "\n";
    ctxFile << "turnQueueToRestore=" << turnQueueLine() << "\n";
    // The events channel's OWN baseline - see `EventBaseline::inRangeHostiles`'s own
    // comment for why the in-range actor-id set is deliberately NOT one of these fields.
    ctxFile << "eventMap=" << g_eventBaseline.mapName << "\n";
    ctxFile << "eventScreen=" << g_eventBaseline.screenName << "\n";
    ctxFile << "eventHp=";
    for (size_t i = 0; i < g_eventBaseline.memberHp.size(); i++) {
        if (i > 0)
            ctxFile << ",";
        ctxFile << g_eventBaseline.memberHp[i];
    }
    ctxFile << "\n";
    ctxFile << "eventQBits=";
    {
        bool first = true;
        for (int bit : g_eventBaseline.setQBits) {
            if (!first)
                ctxFile << ",";
            first = false;
            ctxFile << bit;
        }
    }
    ctxFile << "\n";

    MM_INFO("[ScenarioReplay] snapshot written: {} (+ctx {})", dodPath.string(), snapshotCtxPathFor(dodPath).string());
}

void readSnapshotCtx(const std::filesystem::path &ctxPath, ReplayContext *ctx) {
    std::ifstream ctxFile(ctxPath);
    std::string line;
    ctx->hallTrainedLevels.clear();  // a snapshot written before the key existed holds no visit
    while (std::getline(ctxFile, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        std::string key = line.substr(0, eq);
        std::string value = line.substr(eq + 1);
        if (key == "buildingInView")
            ctx->buildingInView = value;
        else if (key == "baselineExperience")
            ctx->baselineExperience = std::strtoull(value.c_str(), nullptr, 10);
        else if (key == "baselineGold")
            ctx->baselineGold = parseInt(value.c_str());
        else if (key == "baselineHp")
            ctx->baselineHp = parseInt(value.c_str());
        else if (key == "baselineLevel")
            ctx->baselineLevel = parseInt(value.c_str());
        else if (key == "baselineMaxHp")
            ctx->baselineMaxHp = parseInt(value.c_str());
        else if (key == "baselineMaxSp")
            ctx->baselineMaxSp = parseInt(value.c_str());
        else if (key == "dialogueNpcIdToReopen")
            ctx->dialogueNpcIdToReopen = parseInt(value.c_str());
        else if (key == "houseToReopen")
            ctx->houseToReopen = parseInt(value.c_str());
        else if (key == "activeCharacterIndex")
            ctx->activeCharacterIndex = parseInt(value.c_str());
        else if (key == "houseNpcToReopen")
            ctx->houseNpcToReopen = parseInt(value.c_str());
        else if (key == "offerTopicToReopen")
            ctx->offerTopicToReopen = parseInt(value.c_str());
        else if (key == "houseRowToReopen")
            ctx->houseRowToReopen = parseInt(value.c_str());
        else if (key == "destinationWindowToReopen")
            ctx->destinationWindowToReopen = parseInt(value.c_str());
        else if (key == "destinationCasterToReopen")
            ctx->destinationCasterToReopen = parseInt(value.c_str());
        else if (key == "destinationFlagsToReopen")
            ctx->destinationFlagsToReopen = parseInt(value.c_str());
        else if (key == "hallTrainedLevels")
            ctx->hallTrainedLevels = value;
        else if (key == "turnBasedToReopen")
            ctx->turnBasedToReopen = value == "1";
        else if (key == "turnQueueToRestore")
            ctx->turnQueueToRestore = value;
    }
}

bool execSetupSeedRng(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    if (it == op.fields.end()) {
        *gapReason = "setup 'seed_rng' entry has no value.";
        return false;
    }
    // Seeds `grng` only (gameplay RNG) - `vrng` (particles/flavor lines) never affects a
    // checkpoint's own facts/invariants, so leaving it alone matches the "narrowest change that
    // makes the outcome reproducible" bar.
    grng->seed(parseInt(it->second.c_str()));
    return true;
}

// (epic C1): overrides `g_situationNearbyCount` (default 6) - the situation
// dump's own `nearby` block size, not a gameplay-affecting op like its siblings here.
bool execSetupNearbyN(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    if (it == op.fields.end()) {
        *gapReason = "setup 'nearby_n' entry has no value.";
        return false;
    }
    g_situationNearbyCount = parseInt(it->second.c_str());
    return true;
}

// (epic C2): overrides `g_situationHostileRangeR` (default 500) - the events
// channel's own `actor-hostile-in-range` crossing radius, same "situation-dump knob, not a
// gameplay-affecting op" reasoning as `nearby_n` above.
bool execSetupHostileRange(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    if (it == op.fields.end()) {
        *gapReason = "setup 'hostile_range' entry has no value.";
        return false;
    }
    g_situationHostileRangeR = static_cast<float>(parseDouble(it->second.c_str()));
    return true;
}

// (H0): `setup: {reflexes: {attack_in_reach: true, potion_below_hp_pct: 35, turn_based_on_encounter: true}}`.
// Every field is optional.
bool execSetupReflexes(const ScenarioSetupOp &op, std::string *gapReason) {
    g_reflexes.enabled = true;
    if (auto it = op.fields.find("attack_in_reach"); it != op.fields.end())
        g_reflexes.attackInReach = it->second == "true";
    if (auto it = op.fields.find("turn_based_on_encounter"); it != op.fields.end())
        g_reflexes.turnBasedOnEncounter = it->second == "true";
    if (auto it = op.fields.find("potion_below_hp_pct"); it != op.fields.end()) {
        char *end = nullptr;
        long pct = std::strtol(it->second.c_str(), &end, 10);
        if (end == it->second.c_str() || *end != '\0' || pct < 0 || pct > 100) {
            *gapReason = fmt::format("setup 'reflexes' potion_below_hp_pct '{}' must be a whole percentage, 0-100.", it->second);
            return false;
        }
        g_reflexes.potionBelowHpPct = static_cast<int>(pct);
    }
    return true;
}

bool execSetupSpawn(EngineController &game, const ScenarioSetupOp &op, ReplayContext &ctx, std::string *gapReason) {
    auto monsterIt = op.fields.find("monster");
    std::string monsterName = monsterIt != op.fields.end() ? monsterIt->second : "";
    MonsterId monsterId = pMonsterTable->GetMonsterIDByName(monsterName);
    if (monsterId == MONSTER_INVALID) {
        *gapReason = fmt::format("setup 'spawn' monster '{}' doesn't resolve to a known MonsterId.", monsterName);
        return false;
    }

    // Default matches `encounter-enemy`/`GAME_TEST(MM8, Combat)`'s own recipe: straight down the
    // party's +X view axis, in melee range, so `press-key: A`'s frustum-culled closest-actor pick
    // (project notes) reliably finds it.
    Vec3f offset(200, 0, 0);
    auto offsetIt = op.fields.find("offset");
    if (offsetIt != op.fields.end() && !parseOffset(offsetIt->second, &offset)) {
        *gapReason = fmt::format("setup 'spawn' offset '{}' isn't a valid [dx, dy, dz] list.", offsetIt->second);
        return false;
    }

    int count = 1;
    auto countIt = op.fields.find("count");
    if (countIt != op.fields.end())
        count = parseInt(countIt->second.c_str());

    bool hasLevel = op.fields.count("level") != 0;
    int level = hasLevel ? parseInt(op.fields.at("level").c_str()) : 0;

    neutralizeAmbientHostiles();
    pParty->_viewYaw = 0;  // face +X, same convention `offset`'s default is defined against.
    for (int i = 0; i < count; i++) {
        // Spread extra spawns along Y so a `count > 1` scenario doesn't stack actors on top of
        // each other; only the first is tracked in `ctx` (see its own comment) - no corpus
        // scenario needs multi-enemy facts yet.
        Actor *monster = game.spawnMonster(pParty->pos + offset + Vec3f(0, i * 100.0f, 0), monsterId);
        monster->moveSpeed = 1;  // stay in melee range, same as encounter-enemy/GAME_TEST(MM8, Combat)
        monster->monsterInfo.ac = 0;  // remove to-hit RNG - the fight is decided by damage rolls
        monster->monsterInfo.goldDiceRolls = 0;  // no loot or XP from a test spawn
        monster->monsterInfo.treasureType = RANDOM_ITEM_ANY;
        monster->monsterInfo.exp = 0;
        if (hasLevel)
            monster->monsterInfo.level = static_cast<uint8_t>(level);
        if (i == 0)
            ctx.combatEnemy = monster;
    }
    game.tick(2);
    return true;
}

// (level-up/train rung, Class 1 fork-only deterministic setup): the training-hall
// dialogue's own gate (`Character::experience >= expForNextLevel`, ~1000 XP for a level-1->2
// character) can't be reached by the live original without grinding real combat XP - forbidden
// by this rung's own "no waiting out real time to accumulate XP" rule, and not safely reachable
// anyway (Dagger Wound Island's only known hostiles are a lethal boat-only encounter, see
// project notes). Same shortcut idiom as `spawn` above -
// no original-side counterpart, applied once before any step runs.
bool execSetupGrantXp(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    if (it == op.fields.end()) {
        *gapReason = "setup 'grant_xp' entry has no value.";
        return false;
    }
    pParty->activeCharacter().experience += std::strtoull(it->second.c_str(), nullptr, 10);
    return true;
}

// (indoor combat rung, epic ): puts the party inside a real indoor `.blv`
// dungeon BEFORE `setup: spawn` runs, so the spawned hostile lands inside the dungeon instead of
// on the outdoor `new-game-default-char` starting map - see `teleportThroughDoor`'s own comment
// for why this can't just be a `use-door` step instead.
bool execSetupUseDoor(EngineController &game, const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("to");
    std::string destName = it != op.fields.end() ? it->second : "";
    return teleportThroughDoor(game, destName, gapReason);
}

// (economy rung 1, shop buy/sell): same Class 1 fork-only shortcut idiom as
// `grant_xp` above - funds the party to a "can afford this shop's seeded item" vantage BEFORE
// any step runs, via the real `Party::AddGold` production API (the same one a treasure/quest
// reward uses), so the actual thing under test - the buy transaction's own
// `PriceCalculator`/gold-check/inventory code - still runs for real. `new-game-default-char`'s
// starting 200 gold is canon (project notes's own truemettle checkpoints
// assert it) and not itself under test here, so topping it up before the shop even opens is not
// the "pParty->SetGold shortcut for the transaction itself" the ticket's AC rules out - that
// phrase is about not short-circuiting the buy/sell handlers, which this doesn't.
bool execSetupGrantGold(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    if (it == op.fields.end()) {
        *gapReason = "setup 'grant_gold' entry has no value.";
        return false;
    }
    pParty->AddGold(parseInt(it->second.c_str()));
    return true;
}

// (magic epic rung 1 - learn a spell at a guild): same Class 1 fork-only
// shortcut idiom as `grant_xp`/`grant_gold` above - directly overwrites `classType` post-char-
// creation, without re-running `SetInitialStats()`, so the character keeps whatever starting
// skills `new-game-default-char` already granted her (none of them magic) and only her class's
// *mastery cap* changes. Needed because `new-game-default-char`'s real default is a Knight
//, and `skillMaxMasteryPerClass[CLASS_KNIGHT]` caps EVERY magic school at
// MASTERY_NONE - no amount of in-scenario skill training could ever make her eligible to learn a
// spell, which would leave this rung unable to prove the success half of the prerequisite gate.
// Necromancer is the only MM8 class with both a real live char-creation path (party-
// creation button 0) and a magic mastery cap above NONE (Fire/Air/Water/Earth/Dark all MASTER).
bool execSetupSetClass(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    std::string className = it != op.fields.end() ? it->second : "";
    if (ascii::noCaseEquals(className, "necromancer")) {
        pParty->activeCharacter().classType = CLASS_MM8_NECROMANCER;
        return true;
    }
    if (ascii::noCaseEquals(className, "dragon")) {
        pParty->activeCharacter().classType = CLASS_MM8_DRAGON;
        return true;
    }
    *gapReason = fmt::format("setup 'set_class' value '{}' isn't a known class name (extend execSetupSetClass when a future scenario needs another).", className);
    return false;
}

// (magic epic rung 2 - cast a damage spell): same Class 1 fork-only shortcut
// idiom as `set_class`/`grant_xp` above - directly grants the caster a known spell AND trains the
// magic skill it needs straight to that spell's own minimum casting mastery
// (`SpellData::skillMastery`), skipping the real buy-spellbook/learn-spell/train-skill mechanic
// this epic's rung 1 already proved. This rung's own concern is casting+damage, not
// re-proving how a spell is learned - the ticket's own AC text sanctions exactly this ("reuse
// bHaveSpell / a start spell, or a setup: grant").
//
// bare-scalar form (`learn_spell: N`) keeps its original skill level 1 (every existing
// scenario using this op relies on that). An optional nested-map form (`learn_spell: { spell: N,
// level: L }`) lets a scenario raise the skill level instead - `CalcSpellDamage`'s default formula
// is `baseDamage + randomDice(level, bonusSkillDamage)`, so a level high enough makes the die's
// own guaranteed WORST-case roll (all 1s) still exceed a fixed target's hp - deterministically
// removing a damage-roll's sensitivity to grng-stream-position drift instead of re-seeding around
// it (see cast-damage-spell.yaml's own history of exactly that fragility, then ).
bool execSetupLearnSpell(const ScenarioSetupOp &op, std::string *gapReason) {
    std::string spellStr;
    int level = 1;
    auto valueIt = op.fields.find("value");
    if (valueIt != op.fields.end()) {
        spellStr = valueIt->second;
    } else {
        auto spellIt = op.fields.find("spell");
        if (spellIt == op.fields.end()) {
            *gapReason = "setup 'learn_spell' entry has no value.";
            return false;
        }
        spellStr = spellIt->second;
        auto levelIt = op.fields.find("level");
        if (levelIt != op.fields.end())
            level = parseInt(levelIt->second.c_str());
    }
    SpellId spell = static_cast<SpellId>(parseInt(spellStr.c_str()));
    Skill skill = skillForSpell(spell);
    Character &character = pParty->activeCharacter();
    character.bHaveSpell[spell] = true;
    character.pActiveSkills[skill] = CombinedSkillValue(level, pSpellDatas[spell].skillMastery);
    return true;
}

// (magic rung 2): founder-predicted analogue of `grant_xp` above (see this ticket's own
// Linear description) - directly tops up `Character::mana` so the caster starts above whatever
// mana the chosen damage spell requires, without waiting out a real rest/regen. A freshly-created
// non-caster-class character's starting `mana` is 0 (`SetInitialStats()`), and `set_class`
// switching class post-creation doesn't touch it either - same "construct the vantage offline"
// idiom already established for XP.
bool execSetupGrantSp(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    if (it == op.fields.end()) {
        *gapReason = "setup 'grant_sp' entry has no value.";
        return false;
    }
    pParty->activeCharacter().mana += parseInt(it->second.c_str());
    return true;
}

// (magic epic rung 4 - heal/cure on a party member): same Class-1 fork-only
// shortcut idiom as `grant_xp`/`grant_sp` above - directly sets the active character's HP to a
// stated value, so a `cast-spell` step's own heal path (`SPELL_BODY_FIRST_AID`) has a real damaged
// vantage to heal from without a live combat encounter (own "no rest/idle-wait, no
// live grind" discipline).
bool execSetupDamageToHp(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    if (it == op.fields.end()) {
        *gapReason = "setup 'damage_to_hp' entry has no value.";
        return false;
    }
    pParty->activeCharacter().health = parseInt(it->second.c_str());
    return true;
}

// (epic S1, founder 2026-10-01 "100 million health"): raises EVERY member's MAX hp
// so damage is really dealt (unlike `no_damage`) yet cannot end the run, and survives regen/heal
// clamping to `GetMaxHealth()` (unlike `damage_to_hp: <huge>`, ). `Character::uFullHealthBonus`
// is a save-persisted `char`, so it can't carry this; the lever is the harness-only int
// `Character::_survivableHealthBonus`, summed in `GetMaxHealth()`. Set so max == N exactly.
// Bound: kSurvivableHpMax = 100,000,000 (checked, project notes). 2^31/100 = 21.4M is the first `100 * hp` int overflow
// (`UI_GetHealthManaAndOtherQualitiesStringColor`, UIGame.cpp), a cosmetic text-colour-only site; no
// gameplay site overflows at 100M except the proportional ones in project notes
// Not snapshotted: a save->load drops it, so re-issue after `load_game`.
constexpr int kSurvivableHpDefault = 100000000;
constexpr int kSurvivableHpMax = 100000000;
bool execSetupSurvivableHp(const ScenarioSetupOp &op, std::string *gapReason) {
    int target = kSurvivableHpDefault;
    auto it = op.fields.find("value");
    if (it != op.fields.end() && !it->second.empty())
        target = parseInt(it->second.c_str());
    if (target < 1 || target > kSurvivableHpMax) {
        *gapReason = fmt::format("setup 'survivable_hp' value '{}' out of range 1..{}.", target, kSurvivableHpMax);
        return false;
    }
    pParty->survivableHp = target;  // members who join later (recruitRoster) are armed to the same N
    for (Character &character : pParty->pCharacters) {
        character._survivableHealthBonus = 0;
        character._survivableHealthBonus = target - character.GetMaxHealth();
        character.health = character.GetMaxHealth();
        character._ledgerHealth = character.health;  // arming the dial is a setup, not a heal
    }
    return true;
}

// (epic S2): `survivable_conditions: true|false` arms the `Character::SetCondition`
// guard on EVERY member (list in `Character::isSurvivableBlocked`, project notes).
// Counters are reset on arming. Not snapshotted: re-issue after `load_game`.
bool execSetupSurvivableConditions(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    std::string value = it != op.fields.end() ? it->second : "true";
    bool on = value == "true" || value == "1";
    pParty->survivableConditions = on;  // joiners armed too
    for (Character &character : pParty->pCharacters) {
        character._survivableConditions = on;
        std::ranges::fill(character._blockedConditionCounts, 0);
        character._wouldHaveEnded = 0;
        character._lastWouldHaveEndedHealth = 0;
        character._hpLost = 0;
        character._burnTicks = 0;
        character._lavaDamage = 0;
        character._drownDamage = 0;
        character._lavaHp = character.GetRetailMaxHealth();  // the ledger starts at the retail max
        character._ledgerRetail = character.GetRetailMaxHealth();  // armed at this max; a later change re-arms it
        character._ledgerHealth = character.health;
    }
    return true;
}

// `survivable_damage: <N>` (default 10,000,000, max 100,000,000) - the party's damage twin of
// `survivable_hp`. Every party hit on an actor (melee, bow, spell) always hits and deals exactly N,
// applied AFTER `CalcMagicalDamageToActor`, so resistance >= 200 (immune) and the stoned zeroing cannot
// cancel it. Bound: `DamageMonsterFromParty` computes `20 * damage / monster hp` (knockback) - 20 * 1e8 =
// 2e9 < 2^31, so 1e8 is the largest N that does not overflow there. Not snapshotted: re-issue after `load_game`.
constexpr int kSurvivableDamageDefault = 10000000;
constexpr int kSurvivableDamageMax = 100000000;
bool execSetupSurvivableDamage(const ScenarioSetupOp &op, std::string *gapReason) {
    int target = kSurvivableDamageDefault;
    auto it = op.fields.find("value");
    if (it != op.fields.end() && !it->second.empty())
        target = parseInt(it->second.c_str());
    if (target < 1 || target > kSurvivableDamageMax) {
        *gapReason = fmt::format("setup 'survivable_damage' value '{}' out of range 1..{}.", target, kSurvivableDamageMax);
        return false;
    }
    pParty->survivableDamage = target;
    return true;
}

// The one per-run summary line: what an unprotected run would have lost.
void logSurvivableSummary() {
    for (int i = 0; i < pParty->activeCharacterCount(); i++) {
        const Character &c = pParty->pCharacters[i];
        if (!c._survivableConditions)
            continue;
        std::string blocked;
        for (int cond = 0; cond <= static_cast<int>(CONDITION_LAST); cond++)
            if (c._blockedConditionCounts[cond] > 0)
                blocked += fmt::format("{}{}={}", blocked.empty() ? "" : ",", magic_enum::enum_name(static_cast<Condition>(cond)),
                                       c._blockedConditionCounts[cond]);
        // lava_hp is the lava ledger (see `Character::_lavaHp`); monster_damage is recorded, not gated.
        MM_INFO("[ScenarioReplay] SURVIVABLE member={} hp_lost={} would_have_ended={} blocked_conditions={} lava_hp={} monster_damage={}",
                     c.name, c._hpLost, c._wouldHaveEnded, blocked.empty() ? "none" : blocked, c._lavaHp,
                     c._hpLost - c._lavaDamage - c._drownDamage);
    }
}

// same Class-1 fork-only shortcut idiom as `damage_to_hp` above - applies a named
// condition to the active character via the REAL `Character::SetCondition` (the same production
// function a poison trap/disease-carrying hit calls), not a raw `conditions` bitset poke, so the
// cure spell's own `DiscardConditionIfLastsLongerThan` check reads a genuinely-set condition
// timestamp. `blockable=0` bypasses `blockCondition`'s own resistance-roll RNG - deterministic by
// construction, matching every other setup op's "construct the vantage offline" idiom.
bool execSetupApplyCondition(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    std::string conditionName = it != op.fields.end() ? it->second : "";
    Condition condition;
    if (!conditionByName(conditionName, &condition)) {
        *gapReason = fmt::format("setup 'apply_condition' value '{}' isn't a known condition name (extend conditionByName when a future scenario needs another).", conditionName);
        return false;
    }
    pParty->activeCharacter().SetCondition(condition, 0);
    return true;
}

// (epic C4): overrides `g_disableAutoFight` (default false) - scalar op, same
// shape as `set_class`/`apply_condition` above (the whole value is a bool-ish string).
bool execSetupDisableAutoFight(const ScenarioSetupOp &op, std::string *gapReason) {
    auto it = op.fields.find("value");
    std::string value = it != op.fields.end() ? it->second : "";
    g_disableAutoFight = value == "true" || value == "1";
    return true;
}

bool execSetup(EngineController &game, const std::vector<ScenarioSetupOp> &setup, ReplayContext &ctx, std::string *gapReason) {
    for (const ScenarioSetupOp &op : setup) {
        if (op.kind == "seed_rng") {
            if (!execSetupSeedRng(op, gapReason))
                return false;
        } else if (op.kind == "nearby_n") {
            if (!execSetupNearbyN(op, gapReason))
                return false;
        } else if (op.kind == "hostile_range") {
            if (!execSetupHostileRange(op, gapReason))
                return false;
        } else if (op.kind == "reflexes") {
            if (!execSetupReflexes(op, gapReason))
                return false;
        } else if (op.kind == "spawn") {
            if (!execSetupSpawn(game, op, ctx, gapReason))
                return false;
        } else if (op.kind == "grant_xp") {
            if (!execSetupGrantXp(op, gapReason))
                return false;
        } else if (op.kind == "grant_food") {
            // idol-run 2026-09-09: rations to rest on - the exhaustion rule makes rest a hard need inside a
            // long dungeon and the game charges food for it (measured: 7 rations gone, 22 refused rests).
            auto it = op.fields.find("value");
            int amount = it != op.fields.end() ? parseInt(it->second.c_str()) : 0;
            pParty->GiveFood(amount);
        } else if (op.kind == "grant_gold") {
            if (!execSetupGrantGold(op, gapReason))
                return false;
        } else if (op.kind == "set_qbit") {
            // A bit the card's story sets in an event the card does not play, so the replay sets it directly.
            auto it = op.fields.find("value");
            if (it == op.fields.end()) {
                *gapReason = "set_qbit needs a value";
                return false;
            }
            pParty->_questBits.set(static_cast<QuestBit>(parseInt(it->second.c_str())));
        } else if (op.kind == "use_door") {
            if (!execSetupUseDoor(game, op, gapReason))
                return false;
        } else if (op.kind == "set_class") {
            if (!execSetupSetClass(op, gapReason))
                return false;
        } else if (op.kind == "learn_spell") {
            if (!execSetupLearnSpell(op, gapReason))
                return false;
        } else if (op.kind == "grant_sp") {
            if (!execSetupGrantSp(op, gapReason))
                return false;
        } else if (op.kind == "damage_to_hp") {
            if (!execSetupDamageToHp(op, gapReason))
                return false;
        } else if (op.kind == "survivable_hp") {
            if (!execSetupSurvivableHp(op, gapReason))
                return false;
        } else if (op.kind == "survivable_damage") {
            if (!execSetupSurvivableDamage(op, gapReason))
                return false;
        } else if (op.kind == "survivable_conditions") {
            if (!execSetupSurvivableConditions(op, gapReason))
                return false;
        } else if (op.kind == "apply_condition") {
            if (!execSetupApplyCondition(op, gapReason))
                return false;
        } else if (op.kind == "no_damage") {
            // The engine's OWN `debug.no_damage` flag (GameConfig.h), set directly because
            // GameTest hardcodes `ramFsUserData` so no openenroth.ini can carry it. Unlike the
            // `damage_to_hp: <huge>` stand-in, this survives a heal/regen tick, which
            // clamps health back to the character's real max - measured live: one fight, and the
            // "invulnerable" party was back to 22/45 hp.
            auto it = op.fields.find("value");
            std::string value = it != op.fields.end() ? it->second : "";
            engine->config->debug.NoDamage.setValue(value == "true" || value == "1");
        } else if (op.kind == "disable_auto_fight") {
            if (!execSetupDisableAutoFight(op, gapReason))
                return false;
        } else {
            *gapReason = fmt::format("unknown setup op '{}'.", op.kind);
            return false;
        }
    }
    return true;
}

bool execStepImpl(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    if (envPlayMode() && playModeRejects(step.verb, gapReason))
        return false;
    if (step.verb == "walk-to")
        return execWalkTo(game, step, ctx, gapReason);
    if (step.verb == "walk-toward")
        return execWalkToward(game, step, gapReason, &ctx);
    if (step.verb == "walk-via")
        return execWalkVia(game, step, gapReason, &ctx);
    if (step.verb == "walk-route") {
        // "Go there" owns its own failures (idol-run 2026-09-08). One call now keeps trying - replanning
        // each time, which routes around whatever the last attempt learned was unwalkable, and
        // unwedging itself - until it arrives, or until something the AGENT must decide about
        // happens (a hostile in range, a screen or map change, a teleporter). Before this, every
        // one of those retries cost a full round: a model call, a process start, a card. Measured
        // live, walking was 85% of all rounds in a run.
        // A hostile standing on the party is the AGENT's problem (fight it, or walk a different
        // way) - not something this primitive should keep re-walking into. It shows up as
        // `tick_limit` rather than an event when the hostile was already in range when the walk
        // started, which is exactly the case that used to burn every retry.
        auto hostileOnTop = [&]() {
            for (Actor &actor : pActors) {
                if (actor.IsNotAlive() || actor.monsterId == MONSTER_INVALID)
                    continue;
                if (actor.GetActorsRelation(nullptr) == HOSTILITY_FRIENDLY)
                    continue;
                if ((actor.pos - pParty->pos).length() <= 250.0f)
                    return true;
            }
            return false;
        };
        constexpr int kMaxAttempts = 6;
        // was 6 s, which made the round's end load-dependent (fewer attempts fit under host load).
        // `kMaxAttempts` and the game-minute budget are the deterministic bounds; this is a hang guard only.
        // a watched (slow / paused) run must end where a headless one does, so no real-time guard there.
        const double kMaxWallMs = g_watch.enabled ? 1e300 : 600000.0;
        auto started = std::chrono::steady_clock::now();
        // idol-run 2026-09-09: ONE game-time budget for the whole keep-trying loop. Measured: six attempts each
        // with its own 15 minutes cost ~100 game minutes per round - 6 game days in 80 rounds, and the
        // exhaustion rule killed the party.
        WalkDeadlineScope deadline(kWalkGameMinutesPerCall);
        for (int attempt = 0; attempt < kMaxAttempts; attempt++) {
            if (!execWalkRoute(game, step, gapReason, &ctx))
                return false;
            const WalkRouteOutcome &o = g_lastWalkRoute;
            if (g_walkDeadlineHit || walkDeadlinePassed())
                return true;  // the round's 15 game minutes are spent
            if (o.distanceRemaining <= 150.0f)
                return true;  // arrived
            if (o.stoppedBecause == "event" || o.stoppedBecause == "corridor-changed" ||
                o.stoppedBecause == "teleported" || hostileOnTop())
                return true;  // the agent's own call, not this primitive's
            if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count()
                    > kMaxWallMs) {
                bench::RunRecord::instance().noteWallGuard("walk-route wall-clock guard");
                return true;  // out of budget for this round - report what happened, honestly
            }
        }
        return true;
    }
    if (step.verb == "go-to") {
        struct PlayerGoToScope {
            PlayerGoToScope() { g_playerGoTo = true; }
            ~PlayerGoToScope() { g_playerGoTo = false; }
        } playerGoTo;
        if (std::string refusal = goToUnresolvedRefusal(step); !refusal.empty()) {
            *gapReason = std::move(refusal);
            return false;
        }
        return execGoToContinuing(game, step, ctx, gapReason);
    }
    if (step.verb == "attack")
        return execAttack(game, step, ctx, gapReason);
    if (step.verb == "hunt-set")
        return execHuntSet(game, step, ctx, gapReason);
    if (step.verb == "click-world")
        return execClickWorld(game, step, gapReason);
    if (step.verb == "click-ui")
        return execClickUi(game, step, gapReason);
    if (step.verb == "dialog-input")
        return execDialogInput(game, step, gapReason);
    if (step.verb == "dialog-choice")
        return execDialogChoice(game, step, gapReason);
    if (step.verb == "press-key")
        return execPressKey(game, step, ctx, gapReason);
    if (step.verb == "turn-based")
        return execTurnBased(game, step, gapReason);
    if (step.verb == "macro-fight")
        return execMacroFight(game, step, gapReason);
    if (step.verb == "pass-turn")
        return execPassTurn(game, step, gapReason);
    if (step.verb == "macro-retreat")
        return execMacroRetreat(game, step, gapReason);
    if (step.verb == "macro-shoot")
        return execMacroShoot(game, step, gapReason);
    if (step.verb == "macro-keep-distance")
        return execMacroKeepDistance(game, step, gapReason);
    if (step.verb == "macro-equip")
        return execMacroEquip(step, gapReason);
    if (step.verb == "macro-unequip")
        return execMacroUnequip(step, gapReason);
    if (step.verb == "macro-buy")
        return execMacroBuy(game, step, ctx);
    if (step.verb == "macro-sell")
        return execMacroSell(game, step);
    if (step.verb == "macro-repair")
        return execMacroRepair(game, step);
    if (step.verb == "macro-drink")
        return execMacroDrink(game, step);
    if (step.verb == "macro-mix")
        return execMacroMix(game, step);
    if (step.verb == "macro-loot")
        return execMacroLoot(game, step, ctx);
    if (step.verb == "macro-hunt")
        return execMacroHunt(game, step, ctx, gapReason);
    if (step.verb == "macro-buff")
        return execMacroBuff(game, step, ctx, gapReason);
    if (step.verb == "macro-detect")
        return execMacroDetect(game, step, ctx, gapReason);
    if (step.verb == "macro-heal")
        return execMacroHeal(game, step, ctx, gapReason);
    if (step.verb == "macro-cast")
        return execMacroCast(game, step, ctx, gapReason);
    if (step.verb == "macro-route-around")
        return execMacroRouteAround(game, step, ctx, gapReason);
    if (step.verb == "macro-recruit")
        return execMacroRecruit(game, step, ctx, gapReason);
    if (step.verb == "macro-dismiss")
        return execMacroDismiss(game, step, ctx, gapReason);
    if (step.verb == "macro-train")
        return execMacroTrain(game, step, ctx, gapReason);
    if (step.verb == "macro-learn")
        return execMacroLearn(game, step, gapReason);
    if (step.verb == "fly-toward")
        return execFlyToward(game, step, gapReason);
    if (step.verb == "jump")
        return execJump(game, step, gapReason);
    if (step.verb == "walk-path")
        return execWalkPath(game, step, gapReason);
    if (step.verb == "encounter-enemy")
        return execEncounterEnemy(game, step, ctx, gapReason);
    if (step.verb == "move-to-actor")
        return execMoveToActor(game, ctx, gapReason);
    if (step.verb == "use-door")
        return execUseDoor(game, step, gapReason);
    if (step.verb == "teleport-map")
        return execTeleportMap(game, step, gapReason);
    if (step.verb == "raid-clear")
        return execRaidClear(step, gapReason);
    if (step.verb == "open-chest")
        return execOpenChest(game, step, ctx, gapReason);
    if (step.verb == "interact-chest")
        return execInteractChest(game, step, ctx, gapReason);
    if (step.verb == "rest")
        return execRest(game, step, gapReason);
    if (step.verb == "rent-room")
        return execRentRoom(game, step, gapReason);
    if (step.verb == "heal-at")
        return execHealAt(game, step, gapReason);
    if (step.verb == "interact-face")
        return execInteractFace(game, step, ctx, gapReason);
    if (step.verb == "press-face")
        return execPressFace(game, step, gapReason);
    if (step.verb == "press-decoration")
        return execPressDecoration(game, step, gapReason);
    if (step.verb == "use-object")
        return execUseObject(game, step, ctx, gapReason);
    if (step.verb == "wait-ticks")
        return execWaitTicks(game, step, gapReason);
    if (step.verb == "ride-door")
        return execRideDoor(game, step, ctx, gapReason);
    if (step.verb == "pick-up-item")
        return execPickUpItem(game, step, gapReason);
    if (step.verb == "loot-actor")
        return execLootActor(game, step, ctx, gapReason);
    if (step.verb == "trigger-door")
        return execTriggerDoor(game, step, ctx, gapReason);
    if (step.verb == "enter-door")
        return execEnterDoor(game, step, gapReason);
    if (step.verb == "speak-npc")
        return execSpeakNpc(game, step, gapReason);
    if (step.verb == "house-npc")
        return execHouseNpc(game, step, gapReason);
    if (step.verb == "press-button")
        return execPressButton(game, step, gapReason);
    if (step.verb == "set-qbit")
        return execSetQbit(step, gapReason);
    if (step.verb == "set-party-level")
        return execSetPartyLevel(step, gapReason);
    if (step.verb == "give-item")
        return execGiveItem(step, gapReason);
    if (step.verb == "select-character")
        return execSelectCharacter(step, gapReason);
    if (step.verb == "pass-item")
        return execPassItem(step, gapReason);
    if (step.verb == "drop-item")
        return execDropItem(step, gapReason);
    if (step.verb == "arrange-inventory")
        return execArrangeInventory(step, gapReason);
    if (step.verb == "use-item")
        return execUseItem(game, step, gapReason);
    if (step.verb == "equip-item")
        return execEquipItem(step, gapReason);
    if (step.verb == "click-doll")
        return execClickDoll(game, step, gapReason);
    if (step.verb == "grant-guild-membership")
        return execGrantGuildMembership(game, step, gapReason);
    if (step.verb == "buy-item")
        return execBuyItem(game, step, ctx, gapReason);
    if (step.verb == "sell-item")
        return execSellItem(game, step, gapReason);
    if (step.verb == "deposit-bank-gold")
        return execDepositBankGold(step, gapReason);
    if (step.verb == "withdraw-bank-gold")
        return execWithdrawBankGold(step, gapReason);
    if (step.verb == "save-game")
        return execSaveGame(game, ctx, gapReason);
    if (step.verb == "load-game")
        return execLoadGame(game, ctx, gapReason);
    if (step.verb == "buy-spellbook")
        return execBuySpellbookFromGuild(game, step, ctx, gapReason);
    if (step.verb == "learn-spell")
        return execLearnSpell(step, gapReason);
    if (step.verb == "train-skill")
        return execTrainSkill(step, gapReason);
    if (step.verb == "train-level")
        return execTrainLevel(game, step, gapReason);
    if (step.verb == "spend-skill-points")
        return execSpendSkillPoints(step, gapReason);
    if (step.verb == "cast-spell")
        return execCastSpell(game, step, ctx, gapReason);
    if (step.verb == "advance-time")
        return execAdvanceTime(game, step, gapReason);
    if (step.verb == "open-spellbook")
        return execOpenSpellbook(game, step, gapReason);
    if (step.verb == "ui-msg")
        return execUiMsg(game, step, gapReason);
    if (step.verb == "arcomage-play")
        return execArcomagePlay(game, step, gapReason);

    *gapReason = fmt::format("unknown verb '{}'.", step.verb);
    return false;
}

// (dialogue rung, epic D13): thin wrapper around `execStepImpl` deriving
// `ctx.dialogueNpcIdToReopen` from the real screen-type transition the step just produced -
// generic across every verb, since it only looks at `current_screen_type`/`speakingNpcId` before/
// after, never at `step.verb` itself. Sticky while the dialogue stays continuously open across
// several successive steps (so a step that runs without touching the dialogue - e.g. a
// `set-qbit` fired between two dialogue steps - doesn't wrongly reset "who to reopen" back to
// none), and reset the instant the dialogue actually closes.
bool execStep(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    bool dialogueOpenBefore = current_screen_type == SCREEN_NPC_DIALOGUE;
    bool ok = false;
    // A macro answers with its own line. The player's own party gets a refused macro as a refused step, with that line as the reason.
    // The cards and the executor read the line themselves.
    const bool refusalIsAGap = playersParty() && !g_executorMode && (step.verb.starts_with("macro-") || step.verb == "pass-turn");
    if (refusalIsAGap) {
        g_lastMacroName.clear();
        g_lastMacroConsequence.clear();
    }
    try {
        static constexpr std::string_view kMonsterVerbs[] = {"macro-fight", "macro-cast", "macro-shoot", "cast-spell"};
        ScenarioStep named = step;
        if (auto target = named.fields.find("target"); target != named.fields.end() && std::ranges::find(kMonsterVerbs, step.verb) != std::end(kMonsterVerbs))
            target->second = monsterNameForVerbs(target->second);
        ok = execStepImpl(game, named, ctx, gapReason);
    } catch (const std::exception &e) {
        // The engine throws when a step's input can't land (aim, activate). That refuses this step only.
        *gapReason = e.what();
    }
    if (ok && refusalIsAGap && g_lastMacroConsequence.starts_with("refused")) {
        *gapReason = fmt::format("{} {}", step.verb, g_lastMacroConsequence);
        ok = false;
    }
    {  // a refused step can leave a house or a dialogue too, and the next round resumes into what is open now
        bool dialogueOpenAfter = current_screen_type == SCREEN_NPC_DIALOGUE;
        if (dialogueOpenAfter && !dialogueOpenBefore)
            ctx.dialogueNpcIdToReopen = speakingNpcId;
        else if (!dialogueOpenAfter)
            ctx.dialogueNpcIdToReopen = 0;
        // else: dialogue was already open and this step left it open - preserve the prior value.
        // steward 2026-09-11: same for a house window (see `ReplayContext::houseToReopen`).
        ctx.houseToReopen = window_SpeakInHouse ? std::to_underlying(window_SpeakInHouse->houseId()) : 0;
        ctx.houseNpcToReopen = window_SpeakInHouse ? currentHouseNpc : -1;
        noteDestinationWindow(ctx);
        {  // only rows that are a place to stand, never one that acts when picked (heal, donate, rest, train, travel)
            const DialogueId row = window_SpeakInHouse ? window_SpeakInHouse->currentDialogue() : DIALOGUE_NULL;
            const bool standingRow = row == DIALOGUE_LEARN_SKILLS || row == DIALOGUE_SHOP_BUY_STANDARD || row == DIALOGUE_SHOP_BUY_SPECIAL ||
                                     row == DIALOGUE_SHOP_DISPLAY_EQUIPMENT || row == DIALOGUE_GUILD_BUY_BOOKS;
            ctx.houseRowToReopen = standingRow ? std::to_underlying(row) : 0;
        }
        std::vector<DialogueId> options = pDialogueWindow ? listActiveNpcDialogueOptions() : std::vector<DialogueId>();
        bool offerOpen = options.size() == 1 && (options[0] == DIALOGUE_MASTERY_TEACHER_LEARN || options[0] == DIALOGUE_MAGIC_GUILD_JOIN);
        if (!offerOpen)
            ctx.offerTopicToReopen = 0;
        else if (step.verb == "dialog-choice" && g_lastChosenTopic >= DIALOGUE_SCRIPTED_LINE_1 && g_lastChosenTopic <= DIALOGUE_SCRIPTED_LINE_6)
            ctx.offerTopicToReopen = std::to_underlying(g_lastChosenTopic);
        // else: the offer stayed open through this step (a member was selected, or a refused LEARN click), it is still the one to reopen.
    }
    return ok;
}

std::filesystem::path failTraceDir(const std::filesystem::path &repoRoot, std::string_view scenarioId, int stepNum) {
    std::filesystem::path dir = repoRoot / "test" / "output" / "failtrace" / std::string(scenarioId) / fmt::format("step-{}", stepNum);
    std::filesystem::create_directories(dir);
    return dir;
}

bool applyPrecondition(EngineController &game, const std::map<std::string, std::string> &precondition, ReplayContext &ctx, bool dismissIntroDialogue, std::string *gapReason) {
    if (precondition.count("new-game-default-char")) {
        game.startNewGame();
        game.tick(10);
        // originally found the starting map's intro NPC dialogue (S'ton) could
        // auto-trigger this early - a real engine bug where a never-visited map's daily
        // timer fired immediately instead of waiting for its own scripted time of day, out01.evt:500
        // fires at 10am and the game starts at 9am, so this never actually fires this soon anymore.
        // This dismiss is now a harmless backstop for a scenario with no `walk-to` step (e.g.
        // check-character-record) in case the timer ever legitimately fires this early again -
        // it would otherwise sit in that dialogue for its first `click-ui`/etc step.
        // (dialogue rung): a scenario whose own first step is `dialog-choice` deliberately
        // wants to interact with THIS auto-opened dialogue instead - `dismissIntroDialogue` (set by
        // the caller from that first step's verb) skips the dismiss for exactly that case.
        if (dismissIntroDialogue && current_screen_type == SCREEN_NPC_DIALOGUE) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(2);
        }
        // `pParty->pCharacters` is a fixed-size std::array (always 4, ) - `activeCharacterCount()`
        // is the real "does this game have anyone in it yet" signal.
        if (pParty->activeCharacterCount() == 0) {
            *gapReason = "new-game-default-char: new game didn't produce an active character.";
            return false;
        }
        return true;
    }
    if (precondition.count("save")) {
        // the save path is relative to the repo root (e.g. "project data"), same
        // convention as checkpoints[].screenshot under canon/ - not relative to scenarios/.
        std::filesystem::path savePath = privateRootDir() / precondition.at("save");
        if (!std::filesystem::exists(savePath)) {
            *gapReason = fmt::format("precondition 'save: {}' - file doesn't exist at '{}'.", precondition.at("save"), savePath.string());
            return false;
        }

        // under play mode a precondition save stands in for "a legitimately obtained
        // party" (PM decision on epic gap 5) - that claim is only as good as its paper
        // trail, so the ban on power-from-outside-the-game extends to an UNPROVENANCED save: a
        // hand-crafted or otherwise unaccountable .dod could just as easily smuggle in the same
        // "knows/has more than a player legitimately could" violation the verb ban already
        // covers. Reuses the existing `<name>.dod.json` sidecar convention (project notes,
        // ) rather than inventing a new file shape; not enforced outside play mode
        // so pre-fixtures (e.g. founder-daggerwound-combat.dod) stay usable by the
        // parity/regression scenarios that already reference them.
        if (envPlayMode()) {
            std::filesystem::path provenancePath = savePath;
            provenancePath += ".json";
            if (!std::filesystem::exists(provenancePath)) {
                *gapReason = fmt::format("play mode: precondition 'save: {}' has no provenance sidecar at '{}' - "
                                         "a save with no recorded provenance is rejected (project notes).",
                                         precondition.at("save"), provenancePath.string());
                return false;
            }
            Json provenance;
            try {
                provenance = Json::parse(fs::read(Path(provenancePath.string())).str());
            } catch (const std::exception &e) {
                *gapReason = fmt::format("play mode: precondition 'save: {}' provenance sidecar '{}' isn't valid JSON: {}",
                                         precondition.at("save"), provenancePath.string(), e.what());
                return false;
            }
            // The three facts that make a provenance record checkable rather than prose: WHICH
            // scenario produced this exact save, at WHICH commit, and HOW (the real play sequence)
            // - matches this ticket's own AC2 wording verbatim.
            for (const char *field : {"producing_scenario", "commit", "how_reached"}) {
                if (!provenance.contains(field) || !provenance.at(field).is_string() || provenance.at(field).get<std::string>().empty()) {
                    *gapReason = fmt::format("play mode: precondition 'save: {}' provenance sidecar '{}' is missing required field '{}'.",
                                             precondition.at("save"), provenancePath.string(), field);
                    return false;
                }
            }
        }

        game.loadGame(fs::read(Path(savePath.string())));
        game.tick(2);
        if (dismissIntroDialogue && current_screen_type == SCREEN_NPC_DIALOGUE) {
            game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
            game.tick(2);
        }
        if (pParty->activeCharacterCount() == 0) {
            *gapReason = fmt::format("precondition 'save: {}' loaded but produced no active character.", precondition.at("save"));
            return false;
        }
        trackNearestHostileIfAny(ctx);
        return true;
    }
    *gapReason = "scenario has no recognized precondition.";
    return false;
}

// Load a snapshot and put every piece of harness state that hangs off it back where the snapshot
// found it - the dialogue the snapshot was taken in, the combat baselines, the events channel's
// own baseline. Extracted (idol-run 2026-09-08) because serve mode needs the IDENTICAL semantics between
// two served actions that a per-round process got for free by being a new process: one resume,
// one action, one dump. Two copies of this would drift, and the difference would show up as the
// card lying about what just happened.
bool resumeFromSnapshot(EngineController &game, const std::filesystem::path &snapshotPath,
                        ReplayContext &ctx, std::string *gapReason) {
    // The world comes up paused and stays so until the resume is done, a step boundary is not a moment of the game.
    game.loadGame(fs::read(Path(snapshotPath.string())), true);
    game.tick(2);
    // The turn engine queues the monsters of the AI list, and only a frame of the running world rebuilds that list for this map.
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR)
        Actor::MakeActorAIList_ODM();
    else
        Actor::MakeActorAIList_BLV();
    // read the sidecar BEFORE reopening a deliberately-opened dialogue - see
    // `restoreDialogueOnResume`'s own comment for why `loadGame` above already left nothing to
    // conditionally dismiss, and `ctx.dialogueNpcIdToReopen` is what actually restores it.
    ctx.activeCharacterIndex = -1;  // sidecars written before the field existed carry none
    ctx.houseNpcToReopen = -1;
    ctx.offerTopicToReopen = 0;
    ctx.destinationWindowToReopen = 0;
    ctx.turnBasedToReopen = false;
    ctx.turnQueueToRestore.clear();
    readSnapshotCtx(snapshotCtxPathFor(snapshotPath), &ctx);
    restoreDialogueOnResume(game, ctx);
    if (current_screen_type == SCREEN_GAME)
        gameTimer->setPaused(false);  // a house or a dialogue keeps the timer paused and resumes it when it closes
    if (ctx.turnBasedToReopen && !pParty->bTurnBasedModeOn) {
        ScenarioStep on{"turn-based", {{"do", "turn-based"}, {"mode", "on"}}};
        std::string tbGap;
        if (!execTurnBased(game, on, &tbGap))
            MM_WARNING("[ScenarioReplay] resume: turn-based the previous round ended in was refused: {}", tbGap);
        else
            restoreTurnQueue(ctx.turnQueueToRestore);
    }
    restoreActiveMemberOnResume(ctx);
    if (pParty->activeCharacterCount() == 0) {
        if (gapReason)
            *gapReason = fmt::format("resume snapshot '{}' loaded but produced no active character.",
                                     snapshotPath.string());
        return false;
    }
    trackNearestHostileIfAny(ctx);

    // (AC2): the events channel's own baseline, restored from the same ctx sidecar - so
    // events reported after resume are relative to the snapshot's own moment, not to this
    // process's start. Both actor-id sets are reseeded fresh from live state (actor ids don't
    // survive the `loadGame` round-trip above, ) rather than restored, as `seedEventBaseline` does.
    readEventBaselineCtx(snapshotCtxPathFor(snapshotPath), &g_eventBaseline);
    g_eventBaseline.inRangeHostiles = currentInRangeHostiles();
    g_eventBaseline.interferingHostiles = currentInterferingHostiles();
    g_eventBaseline.partyLow = partyBelowHalfHp();  // a resume at a low-hp pause does not report the crossing again
    g_eventBaseline.seeded = true;
    return true;
}

// === Serve mode (idol-run 2026-09-08, speed) =================================================
// A quest round used to be a whole PROCESS: start the binary, load MM8's data, rebuild the
// entrance table (0.71 s), execute the model's one action (0.1-0.3 s), dump artifacts, exit.
// Measured on the idol run: 1.6 s of engine per round, of which ~0.2 s was the game. Serve mode
// pays that once - the process stays up and executes one action per request, keeping the loaded
// map, the entrance table, the coarse field and the event baseline exactly as a real session
// would.
//
// The wire is a request/response FILE pair with atomic renames, not stdin/stdout: the engine logs
// to stdout continuously, so a marker-in-the-log protocol would mean parsing the log for control
// flow. `req-<n>.json` in, `resp-<n>.json` out, `<n>` counting from 1 in the order the caller
// sends them. Each served action writes the SAME `step<n>.situation.json` / `step<n>.gap.json`
// artifacts a per-round process wrote, so a caller reads its result exactly as before - but NOT
// `dumpCheckpoint`'s screenshot/surfaces/field bundle, which costs ~0.3 s per round and no quest
// loop reads.
//
// A snapshot is still written after every served action: a serve session that dies (engine crash,
// host reboot) is recovered by starting a new one from the last snapshot, which is the same
// resume path this file already had.
bool envServeMode() {
    const char *v = std::getenv("MM8_SCENARIO_SERVE");
    return v && std::string_view(v) == "1";
}

int envServeIdleSeconds() {
    const char *v = std::getenv("MM8_SCENARIO_SERVE_IDLE_SECONDS");
    int seconds = v ? parseInt(v) : 0;
    return seconds > 0 ? seconds : 300;
}

void writeFileAtomically(const std::filesystem::path &path, const std::string &text) {
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary);
        out << text;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
}

void pauseForInterrupt(EngineController &game, const std::filesystem::path &outDir, int stepNum, const ReplayContext &ctx);

void resetLastActionOutcomes() {
    g_lastWalkToward = WalkTowardOutcome{};
    g_lastAttack = AttackOutcome{};
    g_lastWalkVia = WalkViaOutcome{};
    g_lastWalkRoute = WalkRouteOutcome{};
    g_lastGoTo = GoToOutcome{};
    g_lastTickBlocked = false;
    g_lastNonEmptyCollision = Pid();
    g_corridorGoal = Vec3f{};
    g_corridorGoalValid = false;
    g_corridorFromValid = false;
    g_pendingEvents.clear();
    g_movementLog.clear();
    g_statusBarSeqAtStepStart = engine->_statusBar->lastEventSeq();
}

void landPendingMapChange(EngineController &game) {
    // A caravan or ship seat only schedules the map change, and the game loop loads the map and places the party on a later frame.
    for (int spun = 0; spun < 400 && (engine->_pendingTransition || uGameState == GAME_STATE_CHANGE_LOCATION); spun++)
        game.tick(1);
}

std::string answerLeaveWindow(EngineController &game) {
    if (current_screen_type != SCREEN_INPUT_BLV || !pDialogueWindow || pDialogueWindow->eWindowType != WINDOW_INDOOR_ENTRY_EXIT)
        return "";
    if (static_cast<GUIWindow_IndoorEntryExit *>(pDialogueWindow.get())->house() != HOUSE_INVALID)
        return "";
    game.pressGuiButton("Transition_Yes");
    // The click is a queued input, so the window closes on a later frame, before any map change starts.
    for (int spun = 0; spun < 20 && pDialogueWindow && pDialogueWindow->eWindowType == WINDOW_INDOOR_ENTRY_EXIT; spun++)
        game.tick(1);
    landPendingMapChange(game);
    return pDialogueWindow && pDialogueWindow->eWindowType == WINDOW_INDOOR_ENTRY_EXIT ? "stuck" : "ok";
}

void pressEscapeOrAnswerLeave(EngineController &game) {
    // Escape is Cancel on a way out's window, which keeps the party where it is. The old engine moved it at once.
    if (current_screen_type == SCREEN_GAMEOVER_WINDOW)
        return;  // the certificate ends the game, a press here closes it
    if (answerLeaveWindow(game).empty())
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
}

void reloadAtStepBoundary(EngineController &game, const std::filesystem::path &justSaved, ReplayContext &ctx) {
    std::string reloadGap;
    // STEWARD 2026-09-09: this reload goes through `EngineController::loadGame`'s own game-menu round trip,
    // whose Quit click sets "Are you sure?  Click again to quit" on the status bar - it showed up as the
    // game's fresh answer on 116 of 120 cards of one run (traced by backtrace from the enqueue). The line
    // belongs to the harness, not the game: put back what the action itself left there.
    const std::string statusTextBefore = engine->_statusBar->lastEvent();
    const int statusSeqBefore = engine->_statusBar->lastEventSeq();
    if (std::filesystem::exists(justSaved) && !resumeFromSnapshot(game, justSaved, ctx, &reloadGap))
        MM_WARNING("[ScenarioReplay] serve: reload from {} failed: {}", justSaved.string(), reloadGap);
    engine->_statusBar->restoreLastEvent(statusTextBefore, statusSeqBefore);
}

// Same `ScenarioStep` the YAML parser produces - every key of the request object becomes a
// field, `do` included (ScenarioYaml.h's own convention), numbers rendered the way the
// YAML path renders them so `execStep`'s own atoi/atof reads are identical.
ScenarioStep stepFromRequest(const Json &request) {
    ScenarioStep step;
    step.verb = request.value("do", std::string());
    for (auto it = request.begin(); it != request.end(); ++it)
        step.fields[it.key()] = it.value().is_string() ? it.value().get<std::string>() : it.value().dump();
    return step;
}

// (benchmark S1): `MM8_BENCH_RUN_DIR` turns a serve session into a benchmark run. The engine keeps the run
// record and the trace (Engine/Benchmark/RunRecord.h), admits only player-level commands, and ends the run at its
// target rung, at the no-deaths category's first wipe, or at a cap. Unset: the serve loop behaves exactly as before.
std::string envOr(const char *name, std::string_view fallback) {
    const char *v = std::getenv(name);
    return v && *v ? std::string(v) : std::string(fallback);
}

bool beginBenchmarkRun(EngineController &game, const ReplayContext &ctx, const std::filesystem::path &outDir) {
    std::string runDir = envOr("MM8_BENCH_RUN_DIR", "");
    if (runDir.empty())
        return false;
    bench::RunConfig config;
    config.outDir = runDir;
    config.category = envOr("MM8_BENCH_CATEGORY", "deaths-allowed");
    config.chapter = envOr("MM8_BENCH_CHAPTER", "new-game");
    config.startSave = envOr("MM8_SCENARIO_RESUME_SNAPSHOT", "");
    config.targetRung = envOr("MM8_BENCH_TARGET_RUNG", "");
    config.maxActions = parseInt(envOr("MM8_BENCH_MAX_ACTIONS", "0").c_str());
    config.maxGameHours = parseInt(envOr("MM8_BENCH_MAX_GAME_HOURS", "0").c_str());
    config.setup = fmt::format("reflexes(enabled={} attack_in_reach={} potion_below_hp_pct={}) disable_auto_fight={} real_hp={}",
                               g_reflexes.enabled, g_reflexes.attackInReach, g_reflexes.potionBelowHpPct, g_disableAutoFight,
                               partyHasRealHp());
    bench::RunRecord::instance().begin(config);
    g_publicView = true;
    // Step 0 is the start state: `reload` to step 0 goes back here. A chapter's start save is copied as it is - writing
    // a fresh save of the loaded state would change it (measured: the 292-step Fire-prison finale then wiped at step 271
    // instead of winning). A new game has no file yet, so it gets one.
    if (!config.startSave.empty()) {
        std::error_code ec;
        std::filesystem::copy_file(config.startSave, outDir / "snapshot-step0.dod", std::filesystem::copy_options::overwrite_existing, ec);
        std::filesystem::path startCtx = std::filesystem::path(config.startSave).replace_extension(".ctx");
        if (std::filesystem::exists(startCtx))
            std::filesystem::copy_file(startCtx, outDir / "snapshot-step0.ctx", std::filesystem::copy_options::overwrite_existing, ec);
    } else {
        writeSnapshot(game, outDir, 0, ctx);
        writeSituationJson(game, outDir / "step0.situation.json");  // a resumed save already wrote its resume.situation.json
    }
    return true;
}

void serveLoop(EngineController &game, const Scenario &scenario, ReplayContext &ctx,
               const std::filesystem::path &outDir) {
    const auto idleLimit = std::chrono::seconds(envServeIdleSeconds());
    MM_INFO("[ScenarioReplay] serve: ready in {} (idle limit {}s)", outDir.string(), idleLimit.count());
    bench::RunRecord &bench = bench::RunRecord::instance();
    const bool benchRun = beginBenchmarkRun(game, ctx, outDir);
    const ScopeGuard publicViewOff([] { g_publicView = false; });  // GameTests run many serve sessions in one process
    writeFileAtomically(outDir / "serve-ready", "1");

    for (int seq = 1;; seq++) {
        MM_INFO("[ScenarioReplay] GAMETIME serve-iteration={} start_min={}", seq, pParty->GetPlayingTime().toMinutes());
        std::filesystem::path reqPath = outDir / fmt::format("req-{}.json", seq);
        auto waitStart = std::chrono::steady_clock::now();
        while (!std::filesystem::exists(reqPath)) {
            if (std::chrono::steady_clock::now() - waitStart > idleLimit) {
                MM_INFO("[ScenarioReplay] serve: idle for {}s with no request {} - exiting.",
                             idleLimit.count(), reqPath.filename().string());
                bench.finish("idle");
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        Json cmd;
        {
            std::ifstream in(reqPath, std::ios::binary);
            in >> cmd;
        }
        std::string verb = cmd.value("do", std::string());
        if (verb == "quit") {
            bench.finish("quit");
            writeFileAtomically(outDir / fmt::format("resp-{}.json", seq), "{\"ok\":true,\"quit\":true}\n");
            MM_INFO("[ScenarioReplay] serve: quit requested after {} action(s).", seq - 1);
            return;
        }

        if (benchRun && verb == "report-usage") {
            // the harness's self-reported model usage (budget category). Recorded and traced, never a game step.
            const std::string refusal = bench.onUsage(seq, cmd);
            Json resp;
            resp["ok"] = refusal.empty();
            if (!refusal.empty())
                resp["gap"] = refusal;
            resp["run"] = bench.toJson();
            writeFileAtomically(outDir / fmt::format("resp-{}.json", seq), resp.dump() + "\n");
            continue;
        }
        if (benchRun) {
            if (std::string refusal = bench.admissionRefusal(verb); !refusal.empty()) {
                bench.onRefused(seq, cmd, refusal);
                Json resp;
                resp["ok"] = false;
                resp["gap"] = refusal;
                resp["refused_by"] = "benchmark";
                resp["run"] = bench.toJson();
                writeFileAtomically(outDir / fmt::format("resp-{}.json", seq), resp.dump() + "\n");
                continue;
            }
            bench.onAction(seq, cmd);
        }

        const ScenarioStep step = stepFromRequest(cmd);

        // Everything below describes THE LAST ACTION, and a per-round process reset it by simply
        // being a new process (replayScenario's own prologue). A serve session has to do it by
        // hand, or the card keeps reporting an outcome from many rounds ago: measured on the first
        // serve run, `last_move`/`hint` stayed frozen on "BLOCKED by 'Wimpy Pirate Warrior Male A'
        // #86, moved -279" for 60 rounds while the party walked kilometres away, and the model -
        // correctly, per the card it was shown - kept fleeing a pirate that was long dead.
        // NOT reset: the event baseline (it tracks which hostiles are already known), the navmesh
        // planner's own refused-polygon memory (per run by design, see `navmesh::markBlockedAhead`)
        // and the map-keyed geometry caches.
        resetLastActionOutcomes();

        std::string checkpointId = fmt::format("step{}", seq);
        std::string gapReason;
        auto stepStart = std::chrono::steady_clock::now();
        const double gtBeforeMin = pParty->GetPlayingTime().toMinutes();
        // `snapshot` dumps and snapshots the state the next step starts from, `resume` loads a snapshot in place. Any
        // other request is a step, run the way the scenario loop runs one (a halted go-to is resumed, an interrupt is noticed).
        g_pendingInterrupt.clear();
        const int deathsBefore = partyDeathCount(), goldBefore = pParty->GetGold();
        const MapId mapBefore = engine->_currentLoadedMapId;
        bool ok = true;
        if (verb == "reload") {
            // a benchmark run goes back only to one of its own earlier steps (0 = the start), never to a file.
            const int toStep = cmd.contains("step") && cmd["step"].is_number_integer() ? cmd["step"].get<int>() : -1;
            const std::filesystem::path snapshot = outDir / fmt::format("snapshot-step{}.dod", toStep);
            if (toStep < 0 || toStep >= seq || !std::filesystem::exists(snapshot)) {
                ok = false;
                gapReason = fmt::format("reload: no step {} in this run (0 is the start, the last is {}).", toStep, seq - 1);
            } else {
                ok = resumeFromSnapshot(game, snapshot, ctx, &gapReason);
                if (ok)
                    bench.onReload(toStep);
            }
            g_statusBarSeqAtStepStart = engine->_statusBar->lastEventSeq();
        } else if (verb == "resume") {
            ok = resumeFromSnapshot(game, std::filesystem::path(cmd.value("snapshot", std::string())), ctx, &gapReason);
            g_statusBarSeqAtStepStart = engine->_statusBar->lastEventSeq();  // the load's own "Click again to quit" is no answer of the game
        } else if (verb != "snapshot") {
            ok = resumeHaltedGoTo(game, step, ctx, &gapReason);
        }
        landPendingMapChange(game);
        const bool partyDead = verb != "resume" && verb != "reload" && partyDeathCount() != deathsBefore;  // a resumed save has its own count
        const std::string interruptKind = g_pendingInterrupt;
        if (ok && !interruptKind.empty())
            pauseForInterrupt(game, outDir, seq, ctx);
        // idol-run 2026-09-09: game minutes spent INSIDE the verb vs between verbs (the exhaustion clock runs on
        // game time; measured 3-9 game hours between consecutive cards while the walk itself reported 1-8 min).
        MM_INFO("[ScenarioReplay] GAMETIME serve-step={} verb={} inside_verb_min={:.1f} now_min={}", seq, verb,
                     static_cast<double>(pParty->GetPlayingTime().toMinutes()) - gtBeforeMin, pParty->GetPlayingTime().toMinutes());
        double stepMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - stepStart).count();
        MM_INFO("[ScenarioReplay] TIMING serve-step={} verb={} ms={:.0f}{}", seq, verb, stepMs,
                     ok ? "" : " (gap)");

        std::string situationPath;
        if (!ok)
            emitGap(game, outDir, scenario.id, checkpointId, gapReason);
        if (envDumpSituation()) {  // a refused step changed the world too (a walk that stopped on a hit), the player reads where it left the party
            std::filesystem::path sit = outDir / fmt::format("{}.situation.json", checkpointId);
            writeSituationJson(game, sit);
            situationPath = sit.string();
        }
        writeSnapshot(game, outDir, seq, ctx);
        // Reload what was just saved, so the NEXT action starts from exactly the state a fresh
        // per-round process would have resumed into. This is not belt-and-braces: measured on the
        // first two serve runs, a session that just kept playing forward diverged hard from the
        // per-round loop (0/17 and 1/17 rungs against 17/17) - real-time combat with wandering
        // pirates never resolved, and the party spent 79 rounds fleeing across the island. The
        // save/load round trip is what the per-round loop was silently doing between every pair of
        // actions, and the quest ladder was proven under it. Serve mode's win is dropping the
        // PROCESS (data load, entrance table, artifact bundle), not the reload.
        reloadAtStepBoundary(game, outDir / fmt::format("snapshot-step{}.dod", seq), ctx);

        Json resp;
        resp["ok"] = ok;
        resp["gap"] = partyDead ? Json(partyFellAnswer(verb, mapBefore, goldBefore, gapReason)) : ok ? Json() : Json(gapReason);
        resp["situation"] = situationPath;
        resp["snapshot"] = (outDir / fmt::format("snapshot-step{}.dod", seq)).string();
        resp["step_ms"] = stepMs;
        if (benchRun) {
            const std::string ended = bench.afterAction(ok, partyHasRealHp());
            resp["run"] = bench.toJson();
            if (!ended.empty())
                resp["run_ended"] = ended;
        }
        if (partyDead)
            resp["party_dead"] = g_lastDamageCause.empty() ? std::string("unknown") : g_lastDamageCause;
        if (!interruptKind.empty()) {
            resp["interrupt"] = interruptKind;
            resp["interrupt_situation"] = (outDir / fmt::format("interrupt-step{}.situation.json", seq)).string();
            resp["interrupt_snapshot"] = (outDir / fmt::format("interrupt-step{}.dod", seq)).string();
        }
        writeFileAtomically(outDir / fmt::format("resp-{}.json", seq), resp.dump() + "\n");
    }
}

// the world freezes in turn-based while the brain decides, and the pause's own snapshot is what the next run
// resumes from. A refused turn-based toggle is logged and the pause still stands, the snapshot holds the state as it is.
void pauseForInterrupt(EngineController &game, const std::filesystem::path &outDir, int stepNum, const ReplayContext &ctx) {
    std::string kind = std::exchange(g_pendingInterrupt, std::string());
    ScenarioStep on{"turn-based", {{"do", "turn-based"}, {"mode", "on"}}};
    std::string gap;
    if (!execTurnBased(game, on, &gap))
        MM_INFO("[ScenarioReplay] interrupt step={} turn-based refused: {}", stepNum, gap);
    writeSnapshotFile(game, outDir / fmt::format("interrupt-step{}.dod", stepNum), ctx);
    writeSituationJson(game, outDir / fmt::format("interrupt-step{}.situation.json", stepNum));
    g_reflexes.h1DrankMember = -1;  // the brain decides afresh, so the potion reflex takes its turn again
    MM_INFO("[ScenarioReplay] STOPPED reason=interrupt step={} event={}", stepNum, kind);
}

// under the H0 reflexes a go-to that stops short of its target (a hostile in its way, a hit, or the fight
// ladder refusing a fight at the party's hp floor) has not arrived, so the plan does not advance past it. The walk resumes
// toward its target (the H0 follow-route default under `--brain none`; the executor pauses on the encounter before this
// runs). A resume that gains no ground is a counted stop with its reason, never an arrival.
bool haltedShortOfGoal(const ScenarioStep &step) {
    if (!g_reflexes.enabled || step.verb != "go-to" || !g_pendingInterrupt.empty())
        return false;
    const std::string &stopped = g_lastGoTo.stoppedBecause;
    if (stopped == "hostile")
        return true;
    return stopped == "event" && (g_lastGoTo.eventType == "actor-hostile-in-range" || g_lastGoTo.eventType == "damage-taken");
}

std::string partyFellAnswer(const std::string &verb, MapId mapBefore, int goldBefore, const std::string &said) {
    return fmt::format("{}: the whole party fell and the game brought it back to life; map {} -> {}; gold {} -> {}{}{}", verb, pMapTable->pInfos[mapBefore].name,
                       pMapTable->pInfos[engine->_currentLoadedMapId].name, goldBefore, pParty->GetGold(), said.empty() ? "" : ". ", said);
}

bool resumeHaltedGoTo(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason) {
    constexpr int kMaxResumes = 20;
    bool ok = execStep(game, step, ctx, gapReason);
    float bestLeft = -1.0f;
    int resumes = 0;
    while (ok && haltedShortOfGoal(step)) {
        const float left = g_lastGoTo.distanceRemaining;
        // A player on real hp sees the hostile and stops.
        const bool handBack = partyHasRealHp();
        if (handBack || resumes >= kMaxResumes || (bestLeft >= 0.0f && left >= bestLeft)) {
            // under the executor a hostile that stops the walk is an interrupt for the brain, as the other encounters are.
            if (g_executorMode && g_lastGoTo.stoppedBecause == "hostile") {
                g_pendingInterrupt = "blocked";
                MM_INFO("[ScenarioReplay] BLOCKED target='{}' {}", g_lastGoTo.target, g_lastGoTo.reason);
                return ok;
            }
            if (handBack)
                *gapReason = fmt::format("go-to '{}' stopped ({}{}) {:.0f} units from {} and hands control back - {}; members: {}",
                                         g_lastGoTo.target, g_lastGoTo.stoppedBecause,
                                         g_lastGoTo.eventType.empty() ? "" : ": " + g_lastGoTo.eventType, left, g_lastGoTo.resolved,
                                         g_lastGoTo.reason, membersHpLine());
            else
                *gapReason = fmt::format("go-to '{}' stopped ({}) {:.0f} units from {} and resuming gained no ground - {}",
                                         g_lastGoTo.target, g_lastGoTo.stoppedBecause, left, g_lastGoTo.resolved, g_lastGoTo.reason);
            return false;
        }
        bestLeft = left;
        resumes++;
        MM_INFO("[ScenarioReplay] go-to '{}' stopped ({}) {:.0f} units from {} - the plan holds, the walk resumes ({})",
                     g_lastGoTo.target, g_lastGoTo.stoppedBecause, left, g_lastGoTo.resolved, resumes);
        ok = execStep(game, step, ctx, gapReason);
    }
    return ok;
}

void replayScenario(EngineController &game, const Scenario &scenario) {
    // taps the logger for the entire replay (precondition/setup through the last step),
    // the same `LogHygieneScope` `MM8.LogHygiene` (GameTests_MM8.cpp) uses for the boot window -
    // this is the gameplay half the founder was reporting on (remark 2), previously
    // unwatched. Checked once at the end (see below), not per-step, since a gap/broken-scenario
    // early return already gets its own signal via `emitGap`/`writeFailTrace`.
    LogHygieneScope logHygiene;

    watchInit();  // MM8_SCENARIO_WATCH=1 -> speed keys, pause, overlay; off = byte-identical headless path.
    std::filesystem::path outDir = scenarioReplayOutDir(scenario.id);
    g_movementLog.clear();  // one movement-log.ndjson per scenario replay, not accumulated
    g_lastNonEmptyCollision = Pid();
    g_lastTickBlocked = false;
    g_situationNearbyCount = 6;  // default unless this replay's own `setup: nearby_n` overrides it
    g_situationHostileRangeR = 500.0f;  // default unless this replay's own `setup: hostile_range` overrides it
    g_reflexes = ReflexSettings{};  // reflexes are off unless this replay's own `setup: reflexes` turns them on
    g_executorMode = envExecutorMode();
    g_pendingInterrupt.clear();
    g_eventBaseline = EventBaseline{};  // re-seeded below (fresh run) or restored from ctx (resume)
    g_pendingEvents.clear();
    g_lastWalkToward = WalkTowardOutcome{};  // one walk-toward result per scenario replay
    g_lastAttack = AttackOutcome{};  // one attack result per scenario replay
    g_disableAutoFight = false;  // default unless this replay's own `setup: disable_auto_fight` overrides it
    // (C12): `g_lastWalkVia`/`g_corridorGoal`/`g_corridorGoalValid` were never reset here
    // despite (C11) introducing them - a real pre-existing test-isolation gap (globals
    // otherwise leak into whichever `MM8.*` TEST runs next in the same binary), fixed here alongside
    // this ticket's own new `g_lastWalkRoute` reset rather than filed separately, since it's a
    // one-line drive-by directly relevant to this ticket's own new route/corridor tests.
    g_lastWalkVia = WalkViaOutcome{};
    g_lastWalkRoute = WalkRouteOutcome{};
    g_lastGoTo = GoToOutcome{};
    g_corridorGoal = Vec3f{};
    g_corridorGoalValid = false;
    g_corridorFromValid = false;
    // (epic D5, scope amendment §4): opt-in only via `MM8_SCENARIO_NO_DAMAGE=1` -
    // see `envNoDamage`'s own comment above for why.
    if (envNoDamage())
        engine->config->debug.NoDamage.setValue(true);

    if (EngineDeterministicComponent *clock = application->component<EngineDeterministicComponent>(); clock->isActive())
        clock->restart(engine->config->debug.TraceFrameTimeMs.value(), engine->config->debug.TraceRandomEngine.value());

    ReplayContext ctx;
    std::string gapReason;

    ResumeSpec resume = envResumeSpec();
    if (resume.step > 0) {
        // skip precondition/setup entirely - the snapshot's own `.dod` already IS the
        // state they would have produced (steps 1..resume.step-1 already ran when it was taken).
        if (!std::filesystem::exists(resume.snapshotPath)) {
            gapReason = fmt::format("resume snapshot '{}' doesn't exist.", resume.snapshotPath.string());
            for (const ScenarioCheckpoint &checkpoint : scenario.checkpoints)
                if (checkpoint.atStep >= resume.step)
                    emitGap(game, outDir, scenario.id, fmt::format("step{}", checkpoint.atStep), gapReason);
            return;
        }
        if (!resumeFromSnapshot(game, resume.snapshotPath, ctx, &gapReason)) {
            for (const ScenarioCheckpoint &checkpoint : scenario.checkpoints)
                if (checkpoint.atStep >= resume.step)
                    emitGap(game, outDir, scenario.id, fmt::format("step{}", checkpoint.atStep), gapReason);
            return;
        }
        // harness-only state (survivable hp/conditions) is not snapshotted - a save->load drops it
        // - so a chain resume re-issues the scenario's own setup ops, as a fresh run does after its load.
        // Opt-in: other resumers (quest_loop) carry setup ops that must NOT run twice (spawn, seed_rng).
        if (std::getenv("MM8_SCENARIO_RESUME_REAPPLY_SETUP") && !scenario.setup.empty() &&
            !execSetup(game, scenario.setup, ctx, &gapReason)) {
            for (const ScenarioCheckpoint &checkpoint : scenario.checkpoints)
                if (checkpoint.atStep >= resume.step)
                    emitGap(game, outDir, scenario.id, fmt::format("step{}", checkpoint.atStep), gapReason);
            return;
        }
    } else {
        // the new-game/save preconditions both auto-dismiss the S'ton intro dialogue by
        // default - the same "is this walk actually headed for a house" test
        // `execWalkTo` uses to decide whether an incidental dialogue is dismissable, applied one
        // step earlier: a scenario whose first step is `dialog-choice` (nothing to walk to first)
        // or a non-house-targeted `walk-to` (the NPC itself, not a house, is the destination) is
        // deliberately targeting this same auto-opened dialogue - keep it open for that.
        bool dismissIntroDialogue = true;
        if (!scenario.steps.empty()) {
            const ScenarioStep &firstStep = scenario.steps[0];
            if (firstStep.verb == "dialog-choice") {
                dismissIntroDialogue = false;
            } else if (firstStep.verb == "walk-to") {
                auto targetIt = firstStep.fields.find("target");
                std::string target = targetIt != firstStep.fields.end() ? targetIt->second : "";
                if (resolveHouseByNameInText(target) == HOUSE_INVALID)
                    dismissIntroDialogue = false;
            }
        }
        if (!applyPrecondition(game, scenario.precondition, ctx, dismissIntroDialogue, &gapReason)) {
            for (const ScenarioCheckpoint &checkpoint : scenario.checkpoints)
                emitGap(game, outDir, scenario.id, fmt::format("step{}", checkpoint.atStep), gapReason);
            return;
        }

        // fork-only deterministic setup (seed_rng/spawn), applied once before any step
        // runs and before the combat baselines below - see ScenarioYaml.h's `Scenario::setup` doc.
        if (!scenario.setup.empty() && !execSetup(game, scenario.setup, ctx, &gapReason)) {
            for (const ScenarioCheckpoint &checkpoint : scenario.checkpoints)
                emitGap(game, outDir, scenario.id, fmt::format("step{}", checkpoint.atStep), gapReason);
            return;
        }

        // capture combat baselines right after the precondition/setup (before any
        // scenario step runs) so xp_delta_positive/gold_delta_positive/party_hp_decreased always
        // compare against "at scenario start", not whatever ran before this scenario's own steps.
        // A resumed run restores these from the snapshot's own `.ctx` sidecar instead (see the
        // comment block above) rather than recomputing them here.
        ctx.baselineExperience = pParty->activeCharacter().experience;
        ctx.baselineGold = pParty->GetGold();
        ctx.baselineHp = pParty->activeCharacter().GetHealth();
        ctx.baselineLevel = pParty->activeCharacter().GetActualLevel();
        ctx.baselineMaxHp = pParty->activeCharacter().GetMaxHealth();
        ctx.baselineMaxSp = pParty->activeCharacter().GetMaxMana();

        // seed the events channel's own baseline the same place/reasoning as the combat
        // baselines just above - right after precondition/setup, before any scenario step runs.
        seedEventBaseline();
    }

    // 2026-09-04: a snapshot does NOT carry the open GUI windows - restoring it lands the
    // party back on the world screen even if the snapshot was taken with a menu or a shop window
    // open. So the situation brief a planner saw at the checkpoint BEFORE the snapshot can be
    // stale by exactly those windows, and it aims at buttons that are no longer there (measured
    // live: two rounds lost to 'GameMenu_Resume': no button with that id). Dump the brief of the
    // state the resumed run ACTUALLY starts from, so the planner reads reality.
    if (resume.step > 0 && envDumpSituation()) {
        writeSituationJson(game, outDir / "resume.situation.json");
        MM_INFO("[ScenarioReplay]   resume situation={}", (outDir / "resume.situation.json").string());
    }

    bool broken = false;
    std::string brokenReason;
    bool gapSituationDumped = false;
    // a snapshot taken right after a map transition can hang on load, so it is
    // skipped, loudly - the chain runner falls back to the nearest earlier snapshot.
    bool lastStepChangedMap = false;
    // the engine revives a wiped party (1 hp, no gold, on the starting map) inside the very
    // step that killed it, so the only durable trace is `Party::uNumDeaths` moving. A death ends the
    // replay at that step - nothing after it is played by a corpse.
    const int deathsAtStart = partyDeathCount();
    g_lastDamageCause.clear();

    for (size_t i = (resume.step > 0 ? static_cast<size_t>(resume.step - 1) : 0); i < scenario.steps.size(); i++) {
        int stepNum = static_cast<int>(i) + 1;
        g_rideTraceStep = stepNum;

        if (!broken && envSnapshotWanted(stepNum)) {
            // The scenario's LAST step is the END snapshot (the next segment's start), always written.
            if (lastStepChangedMap && i + 1 < scenario.steps.size())
                MM_INFO("[ScenarioReplay] snapshot skipped step={} reason=post-map-transition", stepNum);
            else
                writeSnapshot(game, outDir, stepNum, ctx);
        }

        // Per-step wall clock, always, on one line (idol-run 2026-09-08). Without it "the run is slow" is
        // unattributable guesswork: a replay is dozens of steps and only one or two of them are
        // ever the expensive ones. `dumpCheckpoint`'s own artifact writing is timed separately
        // below, because it is a harness cost, not the game's.
        auto stepStart = std::chrono::steady_clock::now();
        const std::string mapBeforeStep = currentMapDisplayName();
        {  // step start -> frame index (headless too), so "frames A-B" maps to a step from the log alone.
            auto stepTarget = scenario.steps[i].fields.find("target");
            MM_INFO("[ScenarioReplay] STEPFRAME step={}/{} frame={} verb={} target={}", stepNum, scenario.steps.size(),
                         g_watch.frame, scenario.steps[i].verb,
                         stepTarget != scenario.steps[i].fields.end() ? stepTarget->second : std::string("-"));
        }
        if (g_watch.enabled) {
            auto targetIt = scenario.steps[i].fields.find("target");
            watchSetStep(scenario.id, stepNum, static_cast<int>(scenario.steps.size()), scenario.steps[i].verb,
                         targetIt != scenario.steps[i].fields.end() ? targetIt->second : std::string());
            MM_INFO("[ScenarioReplay] WATCH step={}/{} verb={} frame={}", stepNum, scenario.steps.size(), scenario.steps[i].verb,
                         g_watch.frame);
        }
        if (!broken) {
            g_pendingInterrupt.clear();
            if (!resumeHaltedGoTo(game, scenario.steps[i], ctx, &gapReason)) {
                broken = true;
                brokenReason = gapReason;
                writeFailTrace(game, scenario, stepNum, scenario.steps[i].verb, brokenReason, ctx);
                MM_INFO("[ScenarioReplay] REFUSED step={} verb={} reason={}", stepNum, scenario.steps[i].verb, brokenReason);
            } else if (partyDeathCount() != deathsAtStart) {
                MM_INFO("[ScenarioReplay] EXECUTED step={} verb={}", stepNum, scenario.steps[i].verb);
                broken = true;
                brokenReason = "party_dead";
                MM_INFO("[ScenarioReplay] STOPPED reason=party_dead step={} map={} cause={}", stepNum, mapBeforeStep,
                             g_lastDamageCause.empty() ? "unknown" : g_lastDamageCause);
            } else if (!g_pendingInterrupt.empty()) {
                broken = true;
                brokenReason = "interrupt";
                pauseForInterrupt(game, outDir, stepNum, ctx);
            } else {
                MM_INFO("[ScenarioReplay] EXECUTED step={} verb={}", stepNum, scenario.steps[i].verb);
            }
        }
        // A test scope's map whose actors are not the point of the pin (geometry, rides): its actors are marked Removed on arrival.
        if (const char *quietMap = std::getenv("MM8_SCENARIO_REMOVE_ACTORS_ON_MAP");
            quietMap && ascii::noCaseEquals(pMapTable->pInfos[engine->_currentLoadedMapId].name, quietMap))
            for (Actor &actor : pActors)
                actor.aiState = AIState::Removed;
        // A walk, a face press or an event trigger can open the "Leave ..." window of a way out. The step's own outcome is
        // logged first, so the window is answered whichever verb opened it.
        if (!broken) {
            const std::string leave = answerLeaveWindow(game);
            if (!leave.empty())
                MM_INFO("[ScenarioReplay] LEAVE-WINDOW step={} verb={} answered={}", stepNum, scenario.steps[i].verb, leave);
        }
        lastStepChangedMap = currentMapDisplayName() != mapBeforeStep;
        double stepMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - stepStart).count();
        MM_INFO("[ScenarioReplay] TIMING step={} verb={} ms={:.0f}{}",
                     stepNum, scenario.steps[i].verb, stepMs, broken ? " (gap)" : "");

        for (const ScenarioCheckpoint &checkpoint : scenario.checkpoints) {
            if (checkpoint.atStep != stepNum)
                continue;
            std::string checkpointId = fmt::format("step{}", checkpoint.atStep);
            auto dumpStart = std::chrono::steady_clock::now();
            if (broken) {
                // Later dumps would only re-freeze the state of the break (~2.5 s each), the GAP line stays.
                emitGap(game, outDir, scenario.id, checkpointId, brokenReason, !gapSituationDumped);
                gapSituationDumped = true;
            } else {
                dumpCheckpoint(game, outDir, checkpointId, computeFacts(checkpoint, ctx));
            }
            MM_INFO("[ScenarioReplay] TIMING checkpoint={} ms={:.0f}", checkpointId,
                         std::chrono::duration<double, std::milli>(
                             std::chrono::steady_clock::now() - dumpStart).count());
        }
        // No `break` on `partyDead`: like any sticky `broken`, the loop keeps emitting a GAP for every
        // remaining checkpoint (the canon-verify gate reads them; a missing one is `crash:missing-output`),
        // while `!broken` above guarantees no later step executes.
    }

    // idol-run 2026-09-08 (speed): with `MM8_SCENARIO_SERVE=1` this process does NOT exit after its
    // own steps - it keeps the loaded game and serves one action per request from here on. The
    // scenario's own steps still run first, so a serve session starts from exactly the state a
    // per-round process would have started from (a resumed snapshot, or a bootstrap scenario).
    if (envServeMode() && !broken)
        serveLoop(game, scenario, ctx, outDir);

    // (epic AC2): the per-tick engine movement log accumulated by every real
    // `walkForward` tick during this replay, beside the checkpoint artifacts.
    writeMovementLog(outDir);
    logSurvivableSummary();

    // same forbidden-pattern/allowlist check `MM8.LogHygiene` runs at boot, now run over
    // everything this scenario's precondition/setup/steps logged - whether or not a step broke
    // partway through (the logs up to the break point still matter).
    std::vector<std::string> violations = logHygiene.violations();
    EXPECT_TRUE(violations.empty())
        << "Forbidden log warnings/errors outside the allowlist during scenario '" << scenario.id << "':\n"
        << join(violations, '\n');
}

void replayScenarioById(EngineController &game, std::string_view scenarioId) {
    std::filesystem::path scenarioFile = findScenarioFile(repoScenariosDir(), scenarioId);
    Scenario scenario = parseScenarioYaml(scenarioFile);
    replayScenario(game, scenario);
}

}  // namespace mm8replay
