#include "GameTestCommon.h"

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/Viewport.h"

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
