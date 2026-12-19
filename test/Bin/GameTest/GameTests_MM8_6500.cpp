#include <cstdlib>
#include <string>
#include <vector>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Party.h"
#include "Engine/Tables/RosterTable.h"
#include "GUI/GUIEnums.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/GUIWindow.h"
#include "GUI/UI/UIBranchlessDialogue.h"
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

// Opening one of Escaton's riddles inside a house crashed the engine: closing the question cleared the house's
// dialogue window, and the next draw of the NPC options read it.
GAME_TEST(MM8, Issue12549) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(10);

    std::vector<EventTrigger> riddles = engine->_globalEventMap.enumerateTriggers(EVENT_InputString);
    ASSERT_FALSE(riddles.empty());

    bool entered = false;
    game.runGameRoutine([&] {
        entered = enterHouse(HouseId(185));
        if (entered)
            createHouseUI(HouseId(185));
    });
    ASSERT_TRUE(entered);
    game.tick(8);
    ASSERT_TRUE(window_SpeakInHouse);
    ASSERT_EQ(current_screen_type, SCREEN_HOUSE);

    auto screenTape = tapes.screen();
    auto questionTape = tapes.custom([] { return pGUIWindow_BranchlessDialogue != nullptr; });
    auto dialogueWindowTape = tapes.custom([] { return pDialogueWindow != nullptr; });
    test.startTaping();
    game.runGameRoutine([&] { runEvent(EvtContext(EVT_SOURCE_GLOBAL, riddles[0].eventId), riddles[0].eventStep); });
    game.tick();
    game.pressAndReleaseKey(PlatformKey::KEY_ESCAPE);
    game.tick(2);
    EXPECT_EQ(screenTape, tape(SCREEN_BRANCHLESS_NPC_DIALOG, SCREEN_HOUSE));
    EXPECT_EQ(questionTape, tape(true, false));
    EXPECT_EQ(dialogueWindowTape, tape(true));
    EXPECT_TRUE(window_SpeakInHouse);
}
