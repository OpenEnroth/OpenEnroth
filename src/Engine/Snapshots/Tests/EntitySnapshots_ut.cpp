#include <string_view>
#include <tuple>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Snapshots/EntitySnapshots.h"
#include "Engine/SpawnPoint.h"

static SpawnPoint reconstructSpawnPoint(ObjectType type, int treasureLevelOrMonsterIndex) {
    // Into a fresh spawn point, as the level loaders' vector reconstruct does.
    SpawnPoint_MM7 src = {};
    src.type = std::to_underlying(type);
    src.treasureLevelOrMonsterIndex = treasureLevelOrMonsterIndex;

    SpawnPoint result;
    reconstruct(src, &result, tags::context<std::string_view>("test.blv"));
    return result;
}

UNIT_TEST(EntitySnapshots, SpawnPointMonsterIndex) {
    // An actor spawn point's monster index should decode into an encounter and a tier, and one outside 1 to 12 should
    // be skipped.
    for (auto [monsterIndex, encounterIndex, tier] : {std::tuple(1, 0, MONSTER_TIER_INVALID),
                                                      std::tuple(5, 1, MONSTER_TIER_A),
                                                      std::tuple(12, 2, MONSTER_TIER_C)}) {
        SpawnPoint spawn = reconstructSpawnPoint(OBJECT_Actor, monsterIndex);
        EXPECT_EQ(spawn.type, OBJECT_Actor);
        EXPECT_EQ(spawn.encounterIndex, encounterIndex);
        EXPECT_EQ(spawn.fixedMonsterTier, tier);
    }

    for (int monsterIndex : {0, 13})
        EXPECT_EQ(reconstructSpawnPoint(OBJECT_Actor, monsterIndex).type, OBJECT_None);
}

UNIT_TEST(EntitySnapshots, SpawnPointType) {
    // An item spawn point should be kept, and one that is neither an item nor an actor should be skipped.
    EXPECT_EQ(reconstructSpawnPoint(OBJECT_Sprite, 1).type, OBJECT_Sprite);
    EXPECT_EQ(reconstructSpawnPoint(OBJECT_Decoration, 1).type, OBJECT_None);
}
