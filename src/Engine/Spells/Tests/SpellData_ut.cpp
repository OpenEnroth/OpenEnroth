#include "Testing/Unit/UnitTest.h"

#include "Engine/Spells/Spells.h"

// Sacrifice recovered in 120 ticks at every mastery under MM7, because MM8's Dark Grasp value was written into the shared table.
UNIT_TEST(SpellData, SacrificeRecovery) {
    const SpellData &data = pSpellDatas[SPELL_DARK_SACRIFICE];

    EXPECT_EQ(data.recovery_per_skill[MASTERY_NOVICE], 200_ticks);
    EXPECT_EQ(data.recovery_per_skill[MASTERY_EXPERT], 200_ticks);
    EXPECT_EQ(data.recovery_per_skill[MASTERY_MASTER], 200_ticks);
    EXPECT_EQ(data.recovery_per_skill[MASTERY_GRANDMASTER], 150_ticks);
}
