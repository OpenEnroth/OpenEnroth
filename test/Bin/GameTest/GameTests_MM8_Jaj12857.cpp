#include <gtest/gtest.h>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/Graphics/Lighting.h"
#include "Engine/Graphics/LightsStack.h"
#include "Engine/Tables/MapTable.h"

// The d09 decoration lights were filed in sector 0 after the upstream #3190 merge, so they were drawn only while the party stood in a sector whose box reached them.
GAME_TEST(MM8, Jaj12857_D09DecorationLightsHaveASector) {
    REQUIRE_MM8();
    game.startNewGame();
    game.teleportTo(pMapTable->GetMapInfo("d09.blv"), Vec3f(), 0);
    ASSERT_GT(pStationaryLightsStack->GetNumLights(), 0u);
    for (unsigned i = 0; i < pStationaryLightsStack->GetNumLights(); ++i) {
        const StationaryLight &light = pStationaryLightsStack->pLights[i];
        EXPECT_NE(light.uSectorID, 0) << "light " << i << " at (" << light.vPosition.x << "," << light.vPosition.y << "," << light.vPosition.z << ")";
    }
}
