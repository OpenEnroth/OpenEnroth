#include "Testing/Unit/UnitTest.h"

#include "Engine/Objects/ItemEnums.h"
#include "GUI/UI/UICharacter.h"

UNIT_TEST(UICharacter, Mm7BootsIndexHasArtifacts) {
    // MM7 draws Seven-League Boots at 5 and Hermes' Sandals at 6, above the common boots.
    const auto &indexByType = paperdoll_boots_indexByType();
    EXPECT_EQ(indexByType.at(ITEM_ARTIFACT_SEVEN_LEAGUE_BOOTS), 5);
    EXPECT_EQ(indexByType.at(ITEM_ARTIFACT_HERMES_SANDALS), 6);
}
