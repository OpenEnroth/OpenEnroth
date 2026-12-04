#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Objects/Actor.h"
#include "Engine/Snapshots/EntitySnapshots.h"

// MM8 stores the monster buff at index 7 as slot 8 (Berserk) and at index 20 as slot 21 (ArmorHalved).
UNIT_TEST(ActorBuffsMM8, ReconstructReadsMm8Slots) {
    Actor_MM8 src = {};
    src.buffs[7].power = 5;
    src.buffs[20].power = 6;
    src.buffs[6].power = 7;

    Actor dst;
    reconstruct(src, &dst);

    EXPECT_EQ(dst.buffs[ACTOR_BUFF_BERSERK].power, 5);
    EXPECT_EQ(dst.buffs[ACTOR_BUFF_HALVED_ARMOR].power, 6);
    EXPECT_EQ(dst.buffs[ACTOR_BUFF_SLOWED].power, 7);
}

// A save from before the MM8 table order keeps engine buff `i + 1` at index `i`.
UNIT_TEST(ActorBuffsMM8, LegacyEngineOrderMovesToMm8Slots) {
    Actor_MM8 actor = {};
    actor.buffs[std::to_underlying(ACTOR_BUFF_BERSERK) - 1].power = 5;
    actor.buffs[std::to_underlying(ACTOR_BUFF_HALVED_ARMOR) - 1].power = 6;
    actor.buffs[std::to_underlying(ACTOR_BUFF_SLOWED) - 1].power = 7;

    migrateLegacyMm8Buffs(&actor);

    EXPECT_EQ(actor.buffs[7].power, 5);
    EXPECT_EQ(actor.buffs[20].power, 6);
    EXPECT_EQ(actor.buffs[6].power, 7);
}
