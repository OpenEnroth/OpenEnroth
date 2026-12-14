#include <string_view>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Snapshots/EntitySnapshots.h"
#include "Engine/SpawnPoint.h"

UNIT_TEST(EntitySnapshots, SpawnPointMonsterIndex) {
    // An actor spawn point's monster index should decode into an encounter and a tier, and one outside 1 to 12 should
    // be skipped.
    SpawnPoint_MM7 src = {};
    src.type = std::to_underlying(OBJECT_Actor);
    SpawnPoint dst;

    src.treasureLevelOrMonsterIndex = 8;
    reconstruct(src, &dst, tags::context<std::string_view>("d05.blv"));
    EXPECT_EQ(dst.type, OBJECT_Actor);
    EXPECT_EQ(dst.encounterIndex, 1);
    EXPECT_EQ(dst.fixedMonsterTier, MONSTER_TIER_B);

    for (int monsterIndex : {0, 13}) {
        src.treasureLevelOrMonsterIndex = monsterIndex;
        reconstruct(src, &dst, tags::context<std::string_view>("d05.blv"));
        EXPECT_EQ(dst.type, OBJECT_None);
    }
}

UNIT_TEST(EntitySnapshots, SpawnPointType) {
    // A spawn point that is neither an item nor an actor should be skipped.
    SpawnPoint_MM7 src = {};
    src.type = std::to_underlying(OBJECT_Decoration);
    src.treasureLevelOrMonsterIndex = 1;

    SpawnPoint dst;
    reconstruct(src, &dst, tags::context<std::string_view>("d05.blv"));
    EXPECT_EQ(dst.type, OBJECT_None);
}
