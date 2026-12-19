#include "GameTestCommon.h"

#include "Testing/Game/GameTest.h"

#include "Core/Time/Duration.h"

#include "Engine/GameType.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Objects/CombinedSkillValue.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"

// A Master Merchant with a +4 Glamour buff gets a 41% repair discount in MM8, not 49%: mm8.exe multiplies only the base
// Merchant level by the mastery multiplier and adds the Glamour bonus unmultiplied.
GAME_TEST(MM8, MerchantGlamourBonusIsNotMultipliedByMastery) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);

    Character &player = pParty->pCharacters[0];
    player.pActiveSkills[SKILL_MERCHANT] = CombinedSkillValue(10, MASTERY_MASTER);
    player.pCharacterBuffs[CHARACTER_BUFF_GLAMOUR].Apply(pParty->GetPlayingTime() + Duration::fromHours(1), MASTERY_NOVICE, 4, 0, 0);
    int &reputation = currentLocationInfo().reputation;
    struct RestoreReputation {
        int &reputation;
        int value;
        ~RestoreReputation() { reputation = value; }
    } restoreReputation{reputation, reputation};
    reputation = 0;
    ASSERT_EQ(player.getActualSkillValue(SKILL_MERCHANT).level(), 14);

    // A 600-gold item at multiplier 1.0 is 120 before the Merchant discount.
    EXPECT_EQ(PriceCalculator::itemRepairPriceForPlayer(&player, 600, 1.0f), 70);
}
