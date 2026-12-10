#include "CodeGenOptions.h"

#ifdef _WINDOWS
#   include <fcntl.h>
#   include <io.h>
#endif

#include <cstdio>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <utility>
#include <map>
#include <regex>
#include <string>

#include "Application/Startup/GameStarter.h"

#include "Engine/Data/HouseEnumFunctions.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Components/Random/EngineRandomComponent.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Evt/EvtDecompiler.h"
#include "Engine/Evt/EvtProgram.h"
#include "Engine/Random/Random.h"
#include "Engine/Data/DecorationEnums.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Objects/Monsters.h"
#include "Engine/Tables/MonsterTable.h"
#include "Engine/Objects/MonsterEnumFunctions.h"
#include "Engine/Snapshots/TableSerialization.h"
#include "Engine/Resources/ResourceManager.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/mm7_data.h"

#include "GUI/UI/Houses/TownHall.h"

#include "Library/Lod/LodReader.h"
#include "Library/Platform/Application/PlatformApplication.h"
#include "Library/Serialization/EnumSerialization.h"

#include "Utility/String/Ascii.h"
#include "Utility/String/Format.h"
#include "Utility/Exception.h"
#include "Utility/UnicodeCrt.h"
#include "Utility/String/Transformations.h"
#include "Utility/String/Split.h"

#include "CodeGenEnums.h"
#include "CodeGenMap.h"

int runItemIdCodeGen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    ItemTable itemTable;
    itemTable.Initialize(resourceManager);

    CodeGenMap map;
    map.insert(static_cast<ItemId>(0), "NULL", "");

    for(ItemId i : itemTable.items.indices()) {
        const ItemData &desc = itemTable.items[i];
        std::string icon = desc.iconName;
        std::string name = desc.name;
        std::string description = desc.description;

        if (icon.empty() || icon == "null") {
            map.insert(i, "", "Unused.");
            continue;
        }

        std::string enumName = toUpperCaseEnum(name);

        if (enumName == "EMPTY_MESSAGE_SCROLL" || enumName == "NAME_OF_MESSAGE") {
            map.insert(i, "", "Empty scroll placeholder, unused.");
            continue;
        }

        if (enumName == "NEWNAME_KEY") {
            map.insert(i, "", "Key placeholder, unused.");
            continue;
        }

        if (enumName.contains("PLACEHOLDER") || enumName.contains("SEALED_LETTER")) {
            map.insert(i, "", name + ", unused.");
            continue;
        }

        if (enumName.contains("ORDERS_FROM_SNERGLE")) {
            map.insert(i, "", name + ", unused remnant from MM6.");
            continue;
        }

        if (enumName == "LICH_JAR") {
            if (description.contains("Empty")) {
                enumName += "_EMPTY";
            } else {
                enumName += "_FULL";
            }
        }

        // Both altar pieces have the same name and description. 676 lies in the Temple of the Light, 677 in the Temple
        // of the Dark.
        if (enumName == "ALTAR_PIECE")
            enumName += i == static_cast<ItemId>(676) ? "_LIGHT" : "_DARK";

        if (enumName == "THE_PERFECT_BOW")
            if (!description.contains("off-balance"))
                enumName += "_FIXED";

        // Shorten enum names for letters.
        if (enumName.starts_with("LETTER_FROM") && enumName.contains("_TO_"))
            enumName = enumName.substr(0, enumName.find("_TO_"));

        if (desc.type == ITEM_TYPE_REAGENT) {
            enumName = "REAGENT_" + enumName;
        } else if (desc.type == ITEM_TYPE_POTION) {
            if (!enumName.starts_with("POTION_"))
                enumName = "POTION_" + enumName;
            if (enumName.ends_with("_POTION"))
                enumName = enumName.substr(0, enumName.size() - 7);
        } else if (desc.type == ITEM_TYPE_SPELL_SCROLL) {
            enumName = "SCROLL_" + enumName;
        } else if (desc.type == ITEM_TYPE_BOOK) {
            enumName = "SPELLBOOK_" + enumName;
        } else if (desc.type == ITEM_TYPE_MESSAGE_SCROLL) {
            if (enumName.ends_with("_RECIPE")) {
                enumName = "RECIPE_" + enumName.substr(0, enumName.size() - 7);
            } else if (!enumName.starts_with("MESSAGE_")) {
                enumName = "MESSAGE_" + enumName;
            }
        } else if (desc.type == ITEM_TYPE_GOLD) {
            if (description == "A small pile of gold coins.") {
                enumName = "GOLD_SMALL";
            } else if (description == "A pile of gold coins.") {
                enumName = "GOLD_MEDIUM";
            } else if (description == "A large pile of gold coins.") {
                enumName = "GOLD_LARGE";
            } else {
                throw Exception("Unrecognized gold pile description '{}'", description);
            }
        } else if (desc.type == ITEM_TYPE_GEM) {
            enumName = "GEM_" + enumName;
        }

        if (desc.rarity == RARITY_ARTIFACT) {
            enumName = "ARTIFACT_" + enumName;
        } else if (desc.rarity == RARITY_RELIC) {
            enumName = "RELIC_" + enumName;
        } else if (desc.rarity == RARITY_SPECIAL) {
            enumName = "SPECIAL_" + enumName;
        } else if (description.starts_with("Quest")) {
            enumName = "QUEST_" + enumName;
        }

        map.insert(i, enumName, "");
    }

    map.dump(stdout, "ITEM_");

    return 0;
}

std::string mapIdEnumName(const MapData &mapData) {
    std::string result = toUpperCaseEnum(mapData.name);
    if (result.starts_with("THE_"))
        result = result.substr(4);
    return result;
}

static MapTable loadMapTable(ResourceManager *resourceManager) {
    MonsterTable monsterTable;
    deserialize(resourceManager->eventsData("dmonlist.bin"), &monsterTable);

    MapTable result;
    result.Initialize(resourceManager->eventsText("MapStats.txt"), monsterTable);
    return result;
}

int runMapIdCodeGen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    MapTable mapTable = loadMapTable(resourceManager);

    CodeGenMap map;
    map.insert(static_cast<MapId>(0), "INVALID", "");

    for (MapId i : mapTable.pInfos.indices())
        map.insert(i, mapIdEnumName(mapTable.pInfos[i]), "");

    map.dump(stdout, "MAP_");
    return 0;
}

const MapData &mapInfoByFileName(const MapTable &mapTable, std::string_view fileName) {
    auto pos = std::find_if(mapTable.pInfos.begin(), mapTable.pInfos.end(), [&] (const MapData &mapData) {
        return ascii::noCaseEquals(mapData.fileName, fileName);
    });
    if (pos == mapTable.pInfos.end())
        throw Exception("Unrecognized map '{}'", fileName);
    return *pos;
}

int runBeaconsCodeGen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    MapTable mapTable = loadMapTable(resourceManager);

    LodReader gamesLod(dfs->read("data/games.lod"));
    std::vector<std::string> fileNames = gamesLod.ls();

    for (size_t i = 0; i < fileNames.size(); i++) {
        const std::string &fileName = fileNames[i];
        if (!fileName.ends_with(".odm") && !fileName.ends_with(".blv"))
            continue; // Not a level file.

        fmt::println("    {{MAP_{}, {}}},", mapIdEnumName(mapInfoByFileName(mapTable, fileName)), i);
    }

    return 0;
}

int runHouseIdCodeGen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    MapTable mapTable = loadMapTable(resourceManager);

    initializeHouses(resourceManager->eventsText("2dEvents.txt"));

    std::unordered_map<HouseId, std::set<std::string>> mapNamesByHouseId; // Only arbiter exists on two maps.

    LodReader gamesLod(dfs->read("data/games.lod"));
    for (const std::string &fileName : gamesLod.ls()) {
        if (!fileName.ends_with(".odm") && !fileName.ends_with(".blv"))
            continue; // Not a level file.

        std::string mapName = mapIdEnumName(mapInfoByFileName(mapTable, fileName));
        EvtProgram eventMap = EvtProgram::load(resourceManager->eventsData(fileName.substr(0, fileName.size() - 4) + ".evt"));

        for (const EventTrigger &trigger : eventMap.enumerateTriggers(EVENT_SpeakInHouse)) {
            HouseId houseId = eventMap.instruction(trigger.eventId, trigger.eventStep).data.house_id;
            if (houseId == static_cast<HouseId>(0))
                throw Exception("Invalid house id encountered in house event");
            mapNamesByHouseId[houseId].insert(mapName);
        }

        for (const EventTrigger &trigger : eventMap.enumerateTriggers(EVENT_MoveToMap)) {
            HouseId houseId = eventMap.instruction(trigger.eventId, trigger.eventStep).data.move_map_descr.house_id;
            if (houseId != static_cast<HouseId>(0))
                mapNamesByHouseId[houseId].insert(mapName);
        }
    }

    CodeGenMap map;
    map.insert(static_cast<HouseId>(0), "INVALID", "");

    for (HouseId i : houseTable.indices()) {
        const HouseData &desc = houseTable[i];
        bool hasMap = mapNamesByHouseId.contains(i);
        std::string mapName;
        if (hasMap)
            mapName = fmt::format("{}", fmt::join(mapNamesByHouseId[i], "_"));

        if (i == static_cast<HouseId>(187)) {
            map.insert(i, "JAIL", "");
        } else if (desc.uType == HOUSE_TYPE_INVALID && hasMap) {
            map.insert(i, "", fmt::format("Used in MAP_{} but invalid, hmm...", mapName));
        } else if (desc.uType == HOUSE_TYPE_INVALID) {
            map.insert(i, "", "Unused.");
        } else if (!hasMap && !desc.name.empty()) {
            map.insert(i, "", fmt::format("Unused {} named \"{}\".", toString(desc.uType), desc.name));
        } else if (!hasMap) {
            map.insert(i, "", "Unused.");
        } else if (toUpperCaseEnum(desc.name) == fmt::format("HOUSE_{}", std::to_underlying(i))) {
            map.insert(i, "", fmt::format("Used in MAP_{}, named \"{}\", looks totally like a placeholder...", mapName, desc.name));
        } else if (desc.uType == HOUSE_TYPE_HOUSE || desc.uType == HOUSE_TYPE_MERCENARY_GUILD) {
            std::string houseName = toUpperCaseEnum(desc.name);
            map.insert(i, houseName.empty() ? mapName : fmt::format("{}_{}", mapName, houseName), "");
        } else {
            map.insert(i, fmt::format("{}_{}", toString(desc.uType), mapName), fmt::format("\"{}\".", trim(desc.name)));
        }
    }

    map.dump(stdout, "HOUSE_");
    return 0;
}

MonsterStats loadMonsterStats(ResourceManager *resourceManager) {
    Blob dmon = resourceManager->eventsData("dmonlist.bin");

    pMonsterTable = new MonsterTable;
    deserialize(dmon, pMonsterTable);

    MonsterStats result;
    result.Initialize(resourceManager->eventsText("monsters.txt"));
    return result;
}

std::string cleanupMonsterIdEnumName(std::string enumName) {
    for (const char *prefix : {"ZBLASTERGUY", "ZULTRA_DRAGON", })
        if (enumName.starts_with(prefix))
            enumName = enumName.substr(1);

    for (const char *prefix : {"ZCAT", "ZCHICKEN", "ZDOG", "ZRAT"})
        if (enumName.starts_with(prefix))
            enumName = "UNUSED_" + enumName.substr(1);

    enumName = replaceAll(enumName, "MALEA", "MALE_A");
    enumName = replaceAll(enumName, "MALEB", "MALE_B");
    enumName = replaceAll(enumName, "MALEC", "MALE_C");

    return enumName;
}

int runMonsterIdCodeGen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    MonsterStats monsterStats = loadMonsterStats(resourceManager);

    CodeGenMap map;
    map.insert(static_cast<MonsterId>(0), "INVALID", "");

    for (const MonsterId i : allMonsters()) {
        const MonsterData &data = pMonsterTable->monsters[i];
        const MonsterInfo &info = monsterStats.infos[i];
        std::string enumName = cleanupMonsterIdEnumName(toUpperCaseEnum(data.internalMonsterName));

        std::string comment = info.name;
        if (comment == "peasant")
            comment = "Peasant";
        if (!comment.empty())
            comment = fmt::format("\"{}\".", trim(comment));

        map.insert(i, enumName, comment);
    }

    map.dump(stdout, "MONSTER_");
    return 0;
}

std::string cleanupMonsterTypeEnumName(std::string enumName) {
    enumName = cleanupMonsterIdEnumName(enumName);

    if (enumName.ends_with("_A")) {
        enumName.resize(enumName.size() - 2);
    } else if (!enumName.empty()) {
        throw Exception("Invalid monster id name");
    }

    return enumName;
}

int runMonsterTypeCodeGen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    MonsterStats monsterStats = loadMonsterStats(resourceManager);

    CodeGenMap map;
    map.insert(static_cast<MonsterType>(0), "INVALID", "");

    int counter = 0;
    for (const MonsterId i : allMonsters()) {
        if (++counter % 3 != 1)
            continue;

        const MonsterData &data = pMonsterTable->monsters[i];
        std::string enumName = cleanupMonsterTypeEnumName(toUpperCaseEnum(data.internalMonsterName));

        map.insert(monsterTypeForMonsterId(i), enumName, "");
    }

    map.dump(stdout, "MONSTER_TYPE_");
    return 0;
}

int runBountyHuntCodeGen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    // Fill bounty hunt map.
    application->component<EngineRandomComponent>()->setType(RANDOM_ENGINE_SEQUENTIAL);

    IndexedArray<std::unordered_set<MonsterId>, HOUSE_FIRST_TOWN_HALL, HOUSE_LAST_TOWN_HALL> monstersByTownHall;
    for (const HouseId townHall : allTownhallHouses()) {
        grng->seed(0);
        while(true) {
            MonsterId monsterId = GUIWindow_TownHall::randomMonsterForHunting(townHall);
            if (!monstersByTownHall[townHall].insert(monsterId).second)
                break;
        }
    }

    // Invert the map.
    std::unordered_map<MonsterId, std::unordered_set<HouseId>> townHallsByMonster;
    for (const HouseId townHall : allTownhallHouses())
        for (const MonsterId monsterId : monstersByTownHall[townHall])
            townHallsByMonster[monsterId].insert(townHall);

    // Reduce the map to monster types & check that it's actually reducible.
    std::unordered_map<MonsterType, std::unordered_set<HouseId>> townHallsByMonsterType;
    for (const MonsterId monsterId : allMonsters()) {
        MonsterType monsterType = monsterTypeForMonsterId(monsterId);
        if (townHallsByMonsterType.contains(monsterType) && townHallsByMonsterType[monsterType] != townHallsByMonster[monsterId])
            throw Exception("Invalid bounty hunt record");

        townHallsByMonsterType[monsterType] = townHallsByMonster[monsterId];
    }

    // Prepare output table.
    std::vector<std::array<std::string, 8>> table;
    for (const MonsterType monsterType : allMonsterTypes()) {
        auto &line = table.emplace_back();
        line[0] = fmt::format("{{{}, ", toString(monsterType));
        line[1] = "{";
        for (const HouseId townHall : townHallsByMonsterType[monsterType])
            line[2 + std::to_underlying(townHall) - std::to_underlying(HOUSE_FIRST_TOWN_HALL)] = toString(townHall) + ", ";
        for (size_t i = 6; i >= 2; i--) {
            if (!line[i].empty()) {
                line[i].resize(line[i].size() - 2); // Drop the last ", ".
                break;
            }
        }
        line[7] = "}},";
    }

    // Dump!
    dumpAligned(stdout, "    ", table);
    return 0;
}

int runMusicCodeGen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    MapTable mapTable = loadMapTable(resourceManager);

    std::map<MusicId, std::vector<std::string>> mapNamesByMusicId, mapEnumNamesByMusicId;
    for (const MapData &info : mapTable.pInfos) {
        mapNamesByMusicId[info.musicId].push_back(info.name);
        mapEnumNamesByMusicId[info.musicId].push_back(mapIdEnumName(info));
    }

    CodeGenMap map;
    map.insert(static_cast<MusicId>(0), "INVALID", "");

    for (const auto &[musicId, mapEnumNames] : mapEnumNamesByMusicId) {
        if (mapEnumNames.size() <= 3) {
            map.insert(musicId, fmt::format("{}", fmt::join(mapEnumNames, "_")), "");
        } else if (musicId == static_cast<MusicId>(3)) {
            map.insert(musicId, "DUNGEON", "Most of the game dungeons.");
        } else if (musicId == static_cast<MusicId>(5)) {
            map.insert(musicId, "BARROWS", "Barrows I-XV & Zokarr's Tomb.");
        } else {
            std::string comment = fmt::format("{}.", fmt::join(mapNamesByMusicId[musicId], ", "));

            if (musicId == static_cast<MusicId>(19)) {
                map.insert(musicId, "CASTLE_HARMONDALE", comment);
            } else if (musicId == static_cast<MusicId>(13)) {
                map.insert(musicId, "TEMPLES", comment);
            } else if (musicId == static_cast<MusicId>(16)) {
                map.insert(musicId, "ENDGAME_DUNGEON", comment);
            } else {
                throw Exception("Unhandled music id value.");
            }
        }
    }

    map.dump(stdout, "MUSIC_");
    return 0;
}

int runDecorationsCodegen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    CodeGenMap map;
    std::regex tailRegex("^([A-Za-z ]*)([0-9]+)([a-zA-Z]?)$");

    // Decoration naming & numbering is very weird, and there is no sane approach to naming except just using the
    // id values as a suffix. So this is what we're doing here.

    map.insert(static_cast<DecorationId>(0), "NULL", "");
    for (size_t index = 1; index < pDecorationTable->decorations.size(); index++) {
        DecorationId i = static_cast<DecorationId>(index);
        const DecorationData& dd = pDecorationTable->decorations[index];

        if (dd.internalName.empty()) {
            map.insert(i, "", "Unused.");
            continue;
        }

        std::string enumName;
        if (dd.internalName == "fount1") {
            enumName = "FOUNTAIN";
        } else if (dd.internalName.starts_with("dec")) {
            enumName = dd.hint;
        } else {
            enumName = dd.internalName;
        }
        std::smatch match;
        if (std::regex_search(enumName, match, tailRegex))
            enumName = match[1].str();
        enumName = fmt::format("{}_{}", enumName, index);

        std::string description =  dd.internalName + ", " + dd.hint;
        if (dd.uLightRadius)
            description += fmt::format(", light_r={}", dd.uLightRadius);
        if (dd.uColoredLight.r + dd.uColoredLight.g + dd.uColoredLight.b > 0)
            description += fmt::format(", light_c=#{:02x}{:02x}{:02x}", dd.uColoredLight.r, dd.uColoredLight.g, dd.uColoredLight.b );
        if (dd.uSoundID != SOUND_Invalid)
            description += fmt::format(", snd={}", std::to_underlying(dd.uSoundID));

        map.insert(i, toUpperCaseEnum(enumName), description);
    }
    map.dump(stdout, "DECORATION_");
    return 0;
}

int runSpeechPortraitsCodegen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    std::vector<std::array<std::string, 7>> table;
    for (SpeechId speech : portraitVariants.indices()) {
        auto &line = table.emplace_back();
        line[0] = fmt::format("{{{}, ", toString(speech));
        line[1] = "{";
        for (int i = 2; auto portrait : portraitVariants[speech])
            line[i++] = toString(portrait) + ", ";
        line[6].pop_back();
        line[6].pop_back(); // Drop the last ", ".
        line[6] += "}},";
    }

    // Dump!
    dumpAligned(stdout, "    ", table);
    return 0;
}

int runLstrCodegen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    CodeGenMap map;

    std::string txt = std::string(resourceManager->eventsText("global.txt").str());

    std::vector<std::string_view> chunks;
    for (std::string_view line : split(txt).by("\r\n").drop(1)) {
        if (line.empty())
            continue;

        split(line).by('\t').to(&chunks);
        if (chunks.size() != 2)
            throw Exception("Invalid localization file");

        int id = fromString<int>(chunks[0]);
        std::string text = trimRemoveQuotes(chunks[1]);

        std::string enumName = toUpperCaseEnum(text);
        if (enumName.size() > 40) {
            auto pos = enumName.rfind('_', 40);
            if (pos != std::string_view::npos)
                enumName = enumName.substr(0, pos);
        }

        if (id == 72) {
            enumName = "EMPTY_SAVE";
        } else if (id == 79) {
            enumName = "EXIT_DIALOGUE";
        } else if (id == 99 || id == 101 || id == 103 || id == 106) {
            enumName = "RACE_" + enumName;
        } else if (id == 379 || id == 392 || id == 399 || id == 402 || id == 434) {
            enumName = "REPUTATION_" + enumName;
        } else if (id >= 506 && id <= 509) {
            enumName = "NAME_" + enumName;
        } else if (id >= 578 && id <= 581) {
            enumName = "ARENA_DIFFICULTY_" + enumName;
        } else if (id == 630) {
            enumName = "UNKNOWN_VALUE";
        } else if (id == 675) {
            enumName = "GOOD_ENDING";
        } else if (id == 676) {
            enumName = "EVIL_ENDING";
        } else if (enumName == "DAY" || enumName == "SIR" || enumName == "LADY") {
            enumName += std::isupper(text[0]) ? "_CAPITALIZED" : "_LOWERCASE";
        }

        if (text.size() > 80) {
            auto pos = text.find_last_of(",. ", 80);
            if (pos != std::string_view::npos)
                text = text.substr(0, pos) + "...";
        }

        for (char &c : text)
            if (c < '\0' || c > '\x7f')
                c = ' ';

        map.insert(id, enumName, "\"" + text + "\"");
    }

    map.dump(stdout, "LSTR_");
    return 0;
}

static int runEvtCodegen(const CodeGenOptions &options, ResourceManager *resourceManager) {
    std::string name = ascii::toLower(options.evtName);
    EvtSource source = name == "global" ? EVT_SOURCE_GLOBAL : EVT_SOURCE_MAP;

    std::vector<std::string> strings;
    if (source == EVT_SOURCE_MAP)
        strings = parseLevelStrings(resourceManager->eventsData(name + ".str"));

    std::string script = decompileEvt(EvtProgram::load(resourceManager->eventsData(name + ".evt")), source, strings);

    // The script goes out as bytes. Its texts are in the encoding of the game, and `fmt::print` throws on text that
    // isn't UTF-8 when it writes to a Windows console.
#ifdef _WINDOWS
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (fwrite(script.data(), 1, script.size(), stdout) != script.size())
        throw Exception("Can't write the script to stdout");
    return 0;
}

// TODO(captainurist): run every subcommand in the integration tests and check that it exits with 0.
int platformMain(int argc, char **argv) {
    try {
        UnicodeCrt _(argc, argv);
        CodeGenOptions options = CodeGenOptions::parse(argc, argv);
        if (options.helpPrinted)
            return 1;

        GameStarter starter(options);

        ResourceManager resourceManager;
        resourceManager.open();

        switch (options.subcommand) {
        case CodeGenOptions::SUBCOMMAND_ITEM_ID: return runItemIdCodeGen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_MAP_ID: return runMapIdCodeGen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_BEACON_MAPPING: return runBeaconsCodeGen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_HOUSE_ID: return runHouseIdCodeGen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_MONSTER_ID: return runMonsterIdCodeGen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_MONSTER_TYPE: return runMonsterTypeCodeGen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_BOUNTY_HUNT: return runBountyHuntCodeGen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_MUSIC: return runMusicCodeGen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_DECORATIONS: return runDecorationsCodegen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_SPEECH_PORTRAITS: return runSpeechPortraitsCodegen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_LSTR_ID: return runLstrCodegen(options, &resourceManager);
        case CodeGenOptions::SUBCOMMAND_EVT: return runEvtCodegen(options, &resourceManager);
        default:
            assert(false);
            return 1;
        }
    } catch (const std::exception &e) {
        fmt::print(stderr, "{}\n", e.what());
        return 1;
    }
}
