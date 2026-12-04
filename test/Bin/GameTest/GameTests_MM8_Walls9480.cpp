#include <fmt/format.h>
#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Party.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/Monsters.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Library/Logger/Logger.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UIHouses.h"

// MM8's combined guilds stocked every spell of every school they sell, and the Self guilds Light and Dark books too: the
// Cures and Curses on Dagger Wound showed Inferno and Lloyd's Beacon, the Self Guild in Ravenshore Day of Protection and Dragon Breath.
// MM8 sells Light and Dark only in their own two guilds, and its combined guilds are tiered by the highest spell they sell (4, 7, 11).
// A new game's first look at the shelf of the Novice elemental guild and of the Grandmaster self guild.
GAME_TEST(MM8, Walls9480_CombinedGuildsStockTheirTierAndSchools) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);
    if (current_screen_type == SCREEN_NPC_DIALOGUE) {
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(2);
    }
    struct Guild {
        HouseId house;
        int spellsPerSchool;
    };
    for (const Guild guild : {Guild{HouseId(139), 4}, Guild{HouseId(148), 11}}) {
        bool entered = false;
        game.runGameRoutine([&] {
            entered = enterHouse(guild.house);
            if (entered)
                createHouseUI(guild.house);
        });
        ASSERT_TRUE(entered);
        game.tick(5);
        selectProprietorDialogueOption(DIALOGUE_GUILD_BUY_BOOKS);
        game.tick(5);
        std::string shelf;
        int books = 0, pastTier = 0, lightOrDark = 0;
        for (const Item &item : pParty->spellBooksInGuilds[guild.house]) {
            if (item.itemId == ITEM_NULL)
                continue;
            const int index = std::to_underlying(item.itemId) - std::to_underlying(ITEM_FIRST_SPELLBOOK);
            const int school = index / 11;
            books++;
            pastTier += index % 11 >= guild.spellsPerSchool;
            lightOrDark += school == std::to_underlying(MAGIC_SCHOOL_LIGHT) || school == std::to_underlying(MAGIC_SCHOOL_DARK);
            shelf += fmt::format(" {}", pItemTable->items[item.itemId].name);
        }
        MM_INFO("[WALLS9480] {} shelf:{}", houseTable[guild.house].name, shelf);
        EXPECT_GT(books, 0);
        EXPECT_EQ(pastTier, 0) << houseTable[guild.house].name << " sells no spell past the " << guild.spellsPerSchool << "th of a school:" << shelf;
        EXPECT_EQ(lightOrDark, 0) << houseTable[guild.house].name << ":" << shelf;
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(5);
        game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
        game.tick(5);
    }
}

// Summon Wisp asked MM8's monster list for MM7's "Elemental Light A/B/C", which it does not have, and summoned monster
// id 0. A Light Master casts it on Dagger Wound at the start of a new game: a Wisp stands beside the party, on the party's side.
GAME_TEST(MM8, Walls9480_SummonWispCallsAWisp) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    Character &caster = pParty->pCharacters[0];
    caster.pActiveSkills[SKILL_LIGHT] = CombinedSkillValue(10, MASTERY_MASTER);
    caster.bHaveSpell[SPELL_LIGHT_SUMMON_ELEMENTAL] = true;
    caster.mana = 1000;
    const int manaBefore = caster.mana;

    game.castSpell(1, SPELL_LIGHT_SUMMON_ELEMENTAL, nullptr, ITEM_NULL, 0);
    game.tick(5);

    std::string summoned;
    for (const Actor &actor : pActors)
        if (actor.summonerId == Pid(OBJECT_Character, 0) && actor.aiState != Removed)
            summoned += fmt::format(" '{}' ({}, hostility {})", pMonsterStats->infos[actor.monsterId].name, std::to_underlying(actor.monsterId),
                                    std::to_underlying(actor.monsterInfo.hostilityType));
    MM_INFO("[WALLS9480] Summon Wisp at Master: mana {} -> {}, summoned:{}", manaBefore, caster.mana, summoned);
    EXPECT_LT(caster.mana, manaBefore);
    EXPECT_EQ(summoned, " 'Wisp ' (98, hostility 0)") << "MM8 names its Master wisp 'Wisp ' with the trailing space";
}
