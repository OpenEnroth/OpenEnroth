#include "Testing/Unit/UnitTest.h"

#include "Engine/GameType.h"
#include "Library/Geometry/Vec.h"

// engine-wide runtime MM8 game-version seam.

UNIT_TEST(GameType, DefaultsToMm7) {
    // `gameType()` must default to MM7 so that every existing MM7 code path is unaffected until boot explicitly
    // detects otherwise.
    EXPECT_EQ(gameType(), GAME_TYPE_MM7);
}

UNIT_TEST(GameType, SetGameTypeIsQueryableEngineWide) {
    setGameType(GAME_TYPE_MM8);
    EXPECT_EQ(gameType(), GAME_TYPE_MM8);

    setGameType(GAME_TYPE_MM7); // Restore the default so other tests aren't affected.
    EXPECT_EQ(gameType(), GAME_TYPE_MM7);
}

UNIT_TEST(GameType, GameplayLengthIsTrueLengthOutsideMm8) {
    // Vec3i(300, 400, 0) has a true length of 500 and an octagonal one of 400 + (11 * 300 >> 5) = 503 -
    // MM7 traces are recorded with the true length, so the octagonal approximation must only apply on MM8.
    Vec3i v(300, 400, 0);
    EXPECT_EQ(gameplayLength(v), 500);
    setGameType(GAME_TYPE_MM8);
    EXPECT_EQ(gameplayLength(v), 503);
    setGameType(GAME_TYPE_MM7);
}

UNIT_TEST(GameType, GameplayLengthIsTrueLengthOnMm6) {
    Vec2i v(300, 400);
    setGameType(GAME_TYPE_MM6);
    EXPECT_EQ(gameplayLength(v), 500);
    setGameType(GAME_TYPE_MM7);
}

UNIT_TEST(GameType, GameplayLengthOctagonalOnMm8Vec2) {
    Vec2i v(300, 400);
    setGameType(GAME_TYPE_MM8);
    EXPECT_EQ(gameplayLength(v), 503);
    setGameType(GAME_TYPE_MM7);
}
