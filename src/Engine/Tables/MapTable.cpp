#include "MapTable.h"

#include <algorithm>
#include <cassert>
#include <array>
#include <map>
#include <string>

#include "Engine/Tables/MonsterTable.h"

#include "Library/Logger/Logger.h"
#include "Library/Serialization/Serialization.h"

#include "Utility/MapAccess.h"
#include "Utility/Memory/Blob.h"
#include "Utility/String/Ascii.h"
#include "Utility/String/Split.h"
#include "Utility/String/Transformations.h"

MapTable *pMapTable;

void MapTable::Initialize(const Blob &mapStats, const MonsterTable &monsterTable) {
    // mapstats.txt table structure: map id | name (localized) | file name | ... |
    //                               map designer (set only in mm6, not used) | dev notes | parent map (not used).
    static const std::map<std::string, uint8_t, ascii::NoCaseLess> eaxEnvMap = {
        {"GENERIC", 0},
        {"PADDEDCELL", 1},
        {"ROOM", 2},
        {"BATHROOM", 3},
        {"LIVINGROOM", 4},
        {"STONEROOM", 5},
        {"AUDITORIUM", 6},
        {"CONCERTHALL", 7},
        {"CAVE", 8},
        {"ARENA", 9},
        {"HANGAR", 10},
        {"CARPETEDHALLWAY", 11},
        {"HALLWAY", 12},
        {"STONECORRIDOR", 13},
        {"ALLEY", 14},
        {"FOREST", 15},
        {"CITY", 16},
        {"MOUNTAIN", 17},
        {"QUARRY", 18},
        {"PLAINS", 19},
        {"PARKINGLOT", 20},
        {"SEWERPIPE", 21},
        {"UNDERWATER", 22},
        {"DRUGGED", 23},
        {"DIZZY", 24},
        {"PSYCHOTIC", 25},
    };

    auto parseRange = [](std::string_view s, int *minOut, int *maxOut) {
        // Range cells can have leading whitespace (e.g. " 2-5"), so trim before each fromString.
        auto dash = s.find('-');
        if (dash == std::string_view::npos) {
            *minOut = fromString<int>(trim(s));
            *maxOut = *minOut;
        } else {
            *minOut = fromString<int>(trim(s.substr(0, dash)));
            *maxOut = fromString<int>(trim(s.substr(dash + 1)));
        }
    };

    auto parseEncounter = [&](std::string_view mapFileName, std::string_view chance, std::string_view monsterName,
                              std::string_view difficulty, std::string_view countRange) {
        MapEncounter result;
        std::string name = unquote(monsterName);
        if (name != "0") // mapstats.txt writes "0" for a missing encounter.
            result.monsterType = monsterTable.monsterTypeByName(name); // TODO(captainurist): Logs errors for the monsters that MM8's mapless rows 62 to 76 and MM6's Hive name but these games lack.
        result.chance = fromString<int>(chance);
        result.difficulty = fromString<int>(difficulty);
        if (result.monsterType != MONSTER_TYPE_INVALID && (result.difficulty < 1 || result.difficulty > 5)) {
            int clamped = std::clamp(result.difficulty, 1, 5);
            MM_WARNING("Encounter '{}' on map '{}' has difficulty {}, expected 1 to 5, using {}", name, mapFileName,
                       result.difficulty, clamped);
            result.difficulty = clamped;
        }
        parseRange(countRange, &result.minCount, &result.maxCount); // TODO(captainurist): A max below the min asserts when a spawn point rolls its count.
        int minCount = std::clamp(result.minCount, 0, 255);
        int maxCount = std::clamp(result.maxCount, 0, 255);
        if (minCount != result.minCount || maxCount != result.maxCount) {
            MM_WARNING("Encounter '{}' on map '{}' has count range {}-{}, expected 0 to 255, using {}-{}", name,
                       mapFileName, result.minCount, result.maxCount, minCount, maxCount);
            result.minCount = minCount;
            result.maxCount = maxCount;
        }
        return result;
    };

    for (std::string_view line : split(mapStats.str()).by("\r\n").drop(3).skip("")) {
        std::array<std::string_view, 30> tokens = split(line).by('\t');
        MapId mapId = static_cast<MapId>(fromString<int>(tokens[0]));
        MapData &info = pInfos[mapId];
        info.name = unquote(tokens[1]);
        info.fileName = ascii::toLower(unquote(tokens[2]));
        info.numResets = fromString<int>(tokens[3]);
        info.firstVisitedAt = fromString<int>(tokens[4]);
        info.perceptionDifficulty = fromString<int>(tokens[5]);
        info.respawnIntervalDays = fromString<int>(tokens[6]);
        info.alertDays = fromString<int>(tokens[7]);
        info.baseStealingFine = fromString<int>(tokens[8]);
        info.disarmDifficulty = fromString<int>(tokens[9]);
        info.trapDamageD20DiceCount = fromString<int>(tokens[10]);
        info.mapTreasureLevel = static_cast<MapTreasureLevel>(fromString<int>(tokens[11]));
        info.encounterChance = fromString<int>(tokens[12]);
        info.encounters[0] = parseEncounter(info.fileName, tokens[13], tokens[16], tokens[18], tokens[19]);
        info.encounters[1] = parseEncounter(info.fileName, tokens[14], tokens[20], tokens[22], tokens[23]);
        info.encounters[2] = parseEncounter(info.fileName, tokens[15], tokens[24], tokens[26], tokens[27]);
        info.musicId = static_cast<MusicId>(fromString<int>(tokens[28]));
        info.uEAXEnv = valueOr(eaxEnvMap, std::string(tokens[29]), 26);
    }
}

MapId MapTable::GetMapInfo(std::string_view fileName) {
    std::string mapName = ascii::toLower(fileName);

    for (MapId i : pInfos.indices())
        if (pInfos[i].fileName == mapName)
            return i;

    assert(false); // TODO(captainurist): GUIWindow_IndoorEntryExit checks the result against MAP_INVALID, so this assert or that check is wrong.
    return MAP_INVALID;
}
