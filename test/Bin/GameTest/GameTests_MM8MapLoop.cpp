#include "GameTestCommon.h"

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/Evt/EvtContext.h"
#include "Engine/Evt/Processor.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/MapEnums.h"
#include "GUI/GUIButton.h"
#include "GUI/GUIWindow.h"

GAME_TEST(MM8, OutdoorMapChangeLoopKeepsTheMinimap) {
    // A map id outside MM8's own ranges has no map file, so the loader skipped it and the HUD then
    // dereferenced the null minimap of an "outdoor" level. Two real MM8 outdoor maps load every time.
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    for (int i = 0; i < 15; i++) {
        game.teleportTo(MAP_MM8_RAVENSHORE, Vec3f(0, 0, 0), 0);
        ASSERT_EQ(engine->_currentLoadedMapId, MAP_MM8_RAVENSHORE);
        ASSERT_NE(viewparams->location_minimap, nullptr);
        game.teleportTo(MAP_MM8_DAGGER_WOUND_ISLAND, Vec3f(0, 0, 0), 0);
        ASSERT_EQ(engine->_currentLoadedMapId, MAP_MM8_DAGGER_WOUND_ISLAND);
        ASSERT_NE(viewparams->location_minimap, nullptr);
    }
}

GAME_TEST(MM8, SaveLoadKeepsNecromancersGuildLeverState) {
    // The skeleton transformer lever ladder reset itself after every save load, because the map's reload event
    // zeroes the lever counter and reopens its doors.
    REQUIRE_MM8();
    auto doorTape = tapes.doorState(11);
    engine->config->debug.NoActors.setValue(true);
    game.startNewGame();
    game.tick(5);
    game.teleportTo(MAP_MM8_NECROMANCERS_GUILD, Vec3f(8, 4864, 520), 0);
    ASSERT_EQ(engine->_currentLoadedMapId, MAP_MM8_NECROMANCERS_GUILD);
    switchDoorAnimation(11, DOOR_ACTION_CLOSE); // The reload event leaves door 11 open.
    game.tick(60);
    engine->_persistentVariables.mapVars[21] = 3;

    game.loadGame(game.saveGame());
    test.startTaping();
    game.tick(2);
    EXPECT_EQ(engine->_persistentVariables.mapVars[21], 3);
    EXPECT_EQ(doorTape, tape(DOOR_CLOSED));
}

// an outdoor door press whose event changes the map aborted the engine, because the next routine drew the
// world while the map load was still building it.
GAME_TEST(MM8, Jaj12351_AnOutdoorDoorThatChangesTheMapDoesNotAbortTheEngine) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    game.teleportTo(MAP_MM8_MURMURWOODS, Vec3f(0, 0, 0), 0);
    game.tick(5);
    ASSERT_EQ(engine->_currentLoadedMapId, MAP_MM8_MURMURWOODS);

    // Murmurwoods event 504 is the door to the Ancient Troll Home: `MoveToMap('D43.blv')`, which asks for confirmation
    // first. The map changes only when Yes is clicked, and the load is then built on a later frame.
    game.runGameRoutine([&] { runEvent(EvtContext(EVT_SOURCE_MAP, 504)); });
    game.tick(2);
    ASSERT_EQ(current_screen_type, SCREEN_INPUT_BLV);
    ASSERT_NE(pBtn_YES, nullptr);
    Pointi yes = pBtn_YES->rect.center();
    game.pressAndReleaseButton(BUTTON_LEFT, yes.x, yes.y);
    game.tick(1);
    game.runGameRoutine([&] { engine->drawWorld(); });
    EXPECT_EQ(engine->_currentLoadedMapId, MAP_MM8_ANCIENT_TROLL_HOME);
}
