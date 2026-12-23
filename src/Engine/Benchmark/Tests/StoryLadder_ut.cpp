#include <set>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Benchmark/StoryLadder.h"

// the benchmark scores story rungs read off the state alone, so the same state always holds the same rungs.

UNIT_TEST(BenchmarkStoryLadder, HasTwentyEightRungsEndingInVictory) {
    EXPECT_EQ(bench::storyLadder().size(), 28);
    EXPECT_EQ(bench::storyLadder().back().id, "victory");
    std::set<std::string_view> ids;
    for (const bench::StoryRung &rung : bench::storyLadder())
        EXPECT_TRUE(ids.insert(rung.id).second) << rung.id;
    EXPECT_EQ(bench::rungIndex("m01-letter"), 0);
    EXPECT_EQ(bench::rungIndex("nope"), -1);
}

UNIT_TEST(BenchmarkStoryLadder, ForkRungTakesEitherSide) {
    const bench::StoryRung &rung = bench::storyLadder()[bench::rungIndex("m12-m13-garrote")];
    auto noItem = [](int) { return false; };
    EXPECT_FALSE(bench::isRungHeld(rung, [](int) { return false; }, noItem));
    EXPECT_TRUE(bench::isRungHeld(rung, [](int bit) { return bit == 21; }, noItem));
    EXPECT_TRUE(bench::isRungHeld(rung, [](int bit) { return bit == 22; }, noItem));
}

UNIT_TEST(BenchmarkStoryLadder, HeartRungIsHeldByTheItemOrAfterTheTurnIn) {
    const bench::StoryRung &rung = bench::storyLadder()[bench::rungIndex("m17-heart-fire")];
    auto noBit = [](int) { return false; };
    EXPECT_FALSE(bench::isRungHeld(rung, noBit, [](int) { return false; }));
    EXPECT_TRUE(bench::isRungHeld(rung, noBit, [](int item) { return item == 606; }));
    EXPECT_TRUE(bench::isRungHeld(rung, [](int bit) { return bit == 45; }, [](int) { return false; }));
}

UNIT_TEST(BenchmarkStoryLadder, WonGameHoldsEveryRung) {
    // The quest bits of the 2026-12-05 won game (project data, mm8-agents a262ed9).
    const std::set<int> won = {1, 2, 4, 6, 8, 10, 12, 19, 21, 23, 24, 34, 35, 37, 38, 40, 45, 47, 49, 51, 53, 55, 56,
                               59, 60, 62, 63, 68, 73, 89, 90, 92, 93, 94, 95, 97, 98, 110, 112, 116, 117, 124, 128, 134,
                               185, 209, 210, 214, 223, 226, 227, 228, 230, 231, 232, 235, 241, 242, 243, 244, 282, 286};
    auto held = bench::heldRungs([&](int bit) { return won.contains(bit); }, [](int) { return false; });
    EXPECT_EQ(held.size(), 28);
}
