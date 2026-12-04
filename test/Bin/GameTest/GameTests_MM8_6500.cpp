#include <cstdlib>
#include <string>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/Party.h"
#include "Engine/Tables/RosterTable.h"
#include "GUI/GUIEnums.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIHouses.h"

// a new MM8 game leaves Devlin Arcanus (roster 1) and Elsbeth Lamentia (roster 7) on the Adventurer's
// Inn bench, and the Inn screen adds Devlin to the active party when his bench portrait is clicked.
GAME_TEST(Issues, Issue6808) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);

    ASSERT_EQ(pParty->mm8Roster.innCount(), 2);
    ASSERT_TRUE(pParty->mm8Roster.isInInn(1));
    ASSERT_TRUE(pParty->mm8Roster.isInInn(7));

    bool entered = false;
    game.runGameRoutine([&] {
        entered = enterHouse(HouseId(185));
        if (entered)
            createHouseUI(HouseId(185));
    });
    ASSERT_TRUE(entered);
    game.tick(8);
    ASSERT_TRUE(window_SpeakInHouse);

    engine->_messageQueue->addMessageCurrentFrame(UIMSG_InnClickBenchPortrait, 1, 0);
    game.tick(2);
    EXPECT_TRUE(pParty->isRosterInParty(1));
    EXPECT_FALSE(pParty->mm8Roster.isInInn(1));
    EXPECT_TRUE(pParty->mm8Roster.isInInn(7));
    EXPECT_EQ(pParty->pCharacters[1].name, rosterMm8[1].name);
}
