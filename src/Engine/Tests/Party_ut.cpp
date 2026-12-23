#include <iterator>
#include <type_traits>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Engine/GameType.h"
#include "Engine/Party.h"
#include "Engine/SpellFxRenderer.h"

#include "Utility/ScopeGuard.h"

// MM7 code saw MM8's 5th party slot, and an MM7 party could never be left with no active character.

UNIT_TEST(Party, SlotContainersFollowGameType) {
    MM_AT_SCOPE_EXIT(setGameType(GAME_TYPE_MM7));
    Party party;
    PartySlots<PlayerBuffAnim> anims;

    for (auto [type, count] : {std::pair(GAME_TYPE_MM6, 4), std::pair(GAME_TYPE_MM7, 4), std::pair(GAME_TYPE_MM8, 5)}) {
        setGameType(type); // After construction, as at boot.
        EXPECT_EQ(std::ssize(party.pCharacters), count);
        EXPECT_EQ(std::distance(party.pCharacters.begin(), party.pCharacters.end()), count);
        EXPECT_EQ(std::ssize(anims), count);
        EXPECT_EQ(std::distance(anims.begin(), anims.end()), count);
    }

    static_assert(std::is_same_v<decltype(SpellFxRenderer::pCharacterBuffs), PartySlots<PlayerBuffAnim>>);
}

UNIT_TEST(Party, NobodyCanActClearsActiveCharacterOutsideMm8) {
    Party *oldParty = pParty;
    MM_AT_SCOPE_EXIT({
        pParty = oldParty;
        setGameType(GAME_TYPE_MM7);
    });

    for (GameType type : {GAME_TYPE_MM7, GAME_TYPE_MM8}) {
        setGameType(type);
        Party party;
        pParty = &party; // switchToNextActiveCharacter() reads turn-based state through the global.
        for (Character &character : party.pCharacters)
            character.conditions.set(CONDITION_SLEEP, gameStartingTime);
        ASSERT_EQ(party.canActCount(), 0);
        party.setActiveCharacterIndex(0);

        party.switchToNextActiveCharacter();

        EXPECT_EQ(party.hasActiveCharacter(), type == GAME_TYPE_MM8);
    }
}
