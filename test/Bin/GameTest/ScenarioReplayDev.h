#pragma once

// Dev-only part of the replay API: the GameTests' setup ops, dev verbs and helpers. The player-level API is the engine's
// test/Bin/GameTest/ReplayCore/ScenarioReplay.h, which this header includes.

#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#if __has_include("PrivatePath.h")
#include "PrivatePath.h"
#else
#include <filesystem>

// The harness directory that holds project data and project tooling: MM8_AGENTS_DIR, else the working directory.
inline std::filesystem::path privateRootDir() {
    const char *dir = std::getenv("MM8_AGENTS_DIR");
    return dir ? std::filesystem::path(dir) : std::filesystem::path(".");
}
#endif

#include "ScenarioReplay.h"

#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Tables/MonsterTable.h"

namespace mm8replay {

/**
 * Parses a decimal integer prefix of a scenario field, the way `atoi` does.
 *
 * @param text                           The field text.
 * @return                               The parsed value, or 0 when the text has no number.
 */
inline int parseInt(const char *text) {
    return static_cast<int>(std::strtol(text, nullptr, 10));
}

/**
 * Parses a decimal 64-bit integer prefix of a scenario field.
 *
 * @param text                           The field text.
 * @return                               The parsed value, or 0 when the text has no number.
 */
inline int64_t parseInt64(const char *text) {
    return static_cast<int64_t>(std::strtoll(text, nullptr, 10));
}

/**
 * Parses a floating point prefix of a scenario field.
 *
 * @param text                           The field text.
 * @return                               The parsed value, or 0 when the text has no number.
 */
inline double parseDouble(const char *text) {
    return std::strtod(text, nullptr);
}

// Where a chest sits on the current map: the middle of the faces whose scripts open it, unless they are far apart (a
// chest opened from two places far apart has no position). Upstream's chest trap rework (#3052) dropped
// `Chest::position`, which held this, so the tests compute it where they need it.
inline std::optional<Vec3f> placedChestPosition(int chestId) {
    std::vector<Vec3f> points;
    auto consider = [&](int eventId, const Vec3f &center) {
        if (!engine->_localEventMap.hasEvent(eventId))
            return;
        for (const EvtInstruction &event : engine->_localEventMap.function(eventId))
            if (event.opcode == EVENT_OpenChest && event.data.chest_id == chestId)
                points.push_back(center);
    };
    if (uCurrentlyLoadedLevelType == LEVEL_OUTDOOR) {
        for (const BLVFace &face : pOutdoor->faces)
            if (face.eventId)
                consider(face.eventId, face.boundingBox.center());
    } else {
        for (const BLVFace &face : pIndoor->faces)
            if (face.eventId)
                consider(face.eventId, face.boundingBox.center());
    }
    if (points.empty())
        return std::nullopt;
    Vec3f center;
    for (const Vec3f &point : points)
        center += point;
    center /= static_cast<float>(points.size());
    for (const Vec3f &point : points)
        if ((point - center).lengthSqr() > 256 * 256)
            return std::nullopt;
    return center;
}

bool playModeRejects(std::string_view verb, std::string *gapReason);
bool execHuntSet(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execEncounterEnemy(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execUseDoor(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execTeleportMap(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execRaidClear(const ScenarioStep &step, std::string *gapReason);
bool execOpenChest(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
bool execTriggerDoor(EngineController &game, const ScenarioStep &step, ReplayContext &ctx, std::string *gapReason);
/**
 * Answers OK on a way out with no house that asks "Leave ...", the window mm8.exe opens on it.
 *
 * @param game                           The game whose window is answered.
 * @return                               "" when no such window is open, "ok" once it closed, "stuck" when it is still open.
 */
std::string answerLeaveWindow(EngineController &game);
/**
 * Closes the open screen with Escape, or answers it OK when it is a way out's "Leave ..." window.
 *
 * @param game                           The game whose window is closed.
 */
void pressEscapeOrAnswerLeave(EngineController &game);
bool execSetQbit(const ScenarioStep &step, std::string *gapReason);
bool execSetPartyLevel(const ScenarioStep &step, std::string *gapReason);
bool execGiveItem(const ScenarioStep &step, std::string *gapReason);
bool execGrantGuildMembership(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool execSetupSpawn(EngineController &game, const ScenarioSetupOp &op, ReplayContext &ctx, std::string *gapReason);
bool execSetupGrantXp(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupUseDoor(EngineController &game, const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupGrantGold(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupSetClass(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupLearnSpell(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupGrantSp(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupDamageToHp(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupSurvivableHp(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupSurvivableConditions(const ScenarioSetupOp &op, std::string *gapReason);
bool execSetupApplyCondition(const ScenarioSetupOp &op, std::string *gapReason);
bool execArcomagePlay(EngineController &game, const ScenarioStep &step, std::string *gapReason);
bool enterTheTempleForTest(EngineController &game, std::string *err);

}  // namespace mm8replay
