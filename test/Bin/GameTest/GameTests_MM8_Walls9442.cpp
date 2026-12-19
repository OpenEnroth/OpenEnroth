#include <fmt/format.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Party.h"
#include "Engine/Tables/RosterTable.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Library/Logger/Logger.h"
#include "GUI/UI/Houses/MagicGuild.h"

#include "Library/Json/Json.h"

// MM8's Guild of Dark (Shadowspire) took its range from a Novice row of MM7's guild table and stocked four books
// (Reanimate, Toxic Cloud, Vampiric Weapon, Shrinking Ray) on two visits 48 days apart; a Lich with Dark Grandmaster had nowhere
// to buy his school. MM8 has one guild of Light and one of Dark: each stocks its whole school.
GAME_TEST(MM8, Walls9442_TheGuildOfDarkStocksItsWholeSchool) {
    REQUIRE_MM8();
    int found = 0;
    for (HouseId house : houseTable.indices()) {
        const HouseType type = houseTable[house].uType;
        if (type != HOUSE_TYPE_LIGHT_GUILD && type != HOUSE_TYPE_DARK_GUILD)
            continue;
        if (houseTable[house].name != "Guild of Dark" && houseTable[house].name != "Guild of Light")
            continue;
        found++;
        const Mastery mastery = magicGuildMaxMastery(house, type);
        MM_INFO("[WALLS9442] {} (house {}): stocks up to mastery {}", houseTable[house].name, std::to_underlying(house), std::to_underlying(mastery));
        EXPECT_EQ(mastery, MASTERY_GRANDMASTER) << houseTable[house].name;
    }
    EXPECT_EQ(found, 2) << "Murmurwoods' Guild of Light and Shadowspire's Guild of Dark";
}
