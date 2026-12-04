#include <string_view>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/MapEnums.h"
#include "Engine/Party.h"
#include "Engine/Tables/MapTable.h"

#include "GUI/UI/ItemGrid.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Objects/CombinedSkillValue.h"
#include "Engine/Objects/Item.h"
#include "Engine/Objects/MonsterEnums.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Utility/Segment.h"

namespace {

// Teleports the party to the map's origin and checks that the map the engine loaded is the one asked for.
void expectMapLoads(EngineController &game, MapId map, std::string_view fileName) {
    game.startNewGame();
    game.teleportTo(map, Vec3f(0, 0, 0), 0);
    game.tick(1);

    ASSERT_EQ(pMapTable->pInfos[map].fileName, fileName);
    EXPECT_EQ(engine->_currentLoadedMapId, map);
    ASSERT_GT(pParty->pCharacters.size(), 0u);
    if (fileName.ends_with(".blv"))
        EXPECT_GT(pIndoor->faces.size(), 0u) << "The indoor geometry of " << fileName << " is not loaded.";
}
}  // namespace

// Tutorial island (out15.odm).
GAME_TEST(MM8, CoverageTutorialMapLoads) {
    REQUIRE_MM8();

    expectMapLoads(game, MAP_MM8_TUTORIAL, "out15.odm");
}

// Old Loeb's Cave, an indoor map (d47.blv).
GAME_TEST(MM8, CoverageOldLoebsCaveMapLoads) {
    REQUIRE_MM8();

    expectMapLoads(game, MAP_MM8_OLD_LOEBS_CAVE, "d47.blv");
}

// NWC, an indoor map (d50.blv).
GAME_TEST(MM8, CoverageNwcMapLoads) {
    REQUIRE_MM8();

    expectMapLoads(game, MAP_MM8_NWC, "d50.blv");
}

// The identify price an armoury quotes goes up as party reputation goes up. Merchant is cleared so that reputation is the only input.
GAME_TEST(MM8, CoverageReputationPrices) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);
    Character &member = pParty->activeCharacter();
    member.setSkillValue(SKILL_MERCHANT, CombinedSkillValue::none());
    const float multiplier = houseTable[HOUSE_ARMOR_SHOP_EMERALD_ISLAND].fPriceMultiplier;
    auto identifyPriceAt = [&](int reputation) {
        currentLocationInfo().reputation = reputation;
        return PriceCalculator::itemIdentificationPriceForPlayer(&member, multiplier);
    };

    const int goodPrice = identifyPriceAt(-20);
    const int badPrice = identifyPriceAt(20);
    EXPECT_LT(goodPrice, badPrice);
}

// A monster's disease attack leaves the matching disease condition on the member it hits. Endurance and Luck are at their floor, so
// the saving throw always fails and the attack always lands.
GAME_TEST(MM8, CoverageDiseaseFromMonster) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(10);
    ASSERT_GE(pParty->pCharacters.size(), 3u);
    for (int i = 0; i < 3; i++) {
        pParty->pCharacters[i]._stats[ATTRIBUTE_ENDURANCE] = 0;
        pParty->pCharacters[i]._stats[ATTRIBUTE_LUCK] = 0;
    }
    Character &weak = pParty->pCharacters[0];
    Character &medium = pParty->pCharacters[1];
    Character &severe = pParty->pCharacters[2];

    ASSERT_EQ(weak.ReceiveSpecialAttackEffect(SPECIAL_ATTACK_DISEASE_WEAK, nullptr), 1);
    EXPECT_TRUE(weak.conditions.has(CONDITION_DISEASE_WEAK));
    ASSERT_EQ(medium.ReceiveSpecialAttackEffect(SPECIAL_ATTACK_DISEASE_MEDIUM, nullptr), 1);
    EXPECT_TRUE(medium.conditions.has(CONDITION_DISEASE_MEDIUM));
    ASSERT_EQ(severe.ReceiveSpecialAttackEffect(SPECIAL_ATTACK_DISEASE_SEVERE, nullptr), 1);
    EXPECT_TRUE(severe.conditions.has(CONDITION_DISEASE_SEVERE));
}
