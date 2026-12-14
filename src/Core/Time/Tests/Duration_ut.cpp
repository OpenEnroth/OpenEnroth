#include <set>

#include "Testing/Unit/UnitTest.h"

#include "Core/Time/Duration.h"

#include "Library/Random/SequentialRandomEngine.h"

UNIT_TEST(Duration, GameUnits) {
    // Game time should run 30 times faster than real time, with four-week months and twelve-month years.
    EXPECT_EQ(Duration::fromSeconds(30), Duration::fromRealtimeSeconds(1));
    EXPECT_EQ(Duration::fromMinutes(1), 256_ticks);
    EXPECT_EQ(Duration::fromHours(1), Duration::fromMinutes(60));
    EXPECT_EQ(Duration::fromDays(1), Duration::fromHours(24));
    EXPECT_EQ(Duration(0, 0, 0, 0, 1, 0, 0), Duration::fromDays(7));
    EXPECT_EQ(Duration::fromMonths(1), Duration::fromDays(28));
    EXPECT_EQ(Duration::fromYears(1), Duration::fromMonths(12));
}

UNIT_TEST(Duration, Accessors) {
    // Accessors should return whole units, dropping the remainder.
    Duration duration(15, 4, 3, 2, 0, 0, 0);
    EXPECT_EQ(duration.days(), 2);
    EXPECT_EQ(duration.hours(), 2 * 24 + 3);
    EXPECT_EQ(duration.minutes(), (2 * 24 + 3) * 60 + 4);
    EXPECT_EQ(duration.seconds(), ((2 * 24 + 3) * 60 + 4) * 60 + 15);

    Duration almostHour = Duration::fromHours(1) - 1_ticks;
    EXPECT_EQ(almostHour.hours(), 0);
    EXPECT_EQ(almostHour.minutes(), 59);

    Duration longDuration = Duration::fromYears(2) + Duration::fromMonths(3);
    EXPECT_EQ(longDuration.years(), 2);
    EXPECT_EQ(longDuration.months(), 2 * 12 + 3);
    EXPECT_EQ(longDuration.weeks(), (2 * 12 + 3) * 4);
}

UNIT_TEST(Duration, CivilDuration) {
    // Civil durations should split a duration into calendar units, and only long ones should count months and years.
    CivilDuration civil = Duration(15, 4, 3, 30, 0, 0, 0).toCivilDuration();
    EXPECT_EQ(civil.days, 30);
    EXPECT_EQ(civil.hours, 3);
    EXPECT_EQ(civil.minutes, 4);
    EXPECT_EQ(civil.seconds, 15);

    LongCivilDuration longCivil = Duration(15, 4, 3, 2, 1, 5, 1).toLongCivilDuration();
    EXPECT_EQ(longCivil.years, 1);
    EXPECT_EQ(longCivil.months, 5);
    EXPECT_EQ(longCivil.days, 9);
    EXPECT_EQ(longCivil.hours, 3);
    EXPECT_EQ(longCivil.minutes, 4);
    EXPECT_EQ(longCivil.seconds, 15);

    LongCivilDuration monthAndTwoDays = Duration::fromDays(30).toLongCivilDuration();
    EXPECT_EQ(monthAndTwoDays.months, 1);
    EXPECT_EQ(monthAndTwoDays.days, 2);
}

UNIT_TEST(Duration, Rounding) {
    // Rounding should snap to a multiple of the period, and leave multiples alone.
    Duration hour = Duration::fromHours(1);
    EXPECT_EQ(Duration::fromMinutes(61).roundedUp(hour), Duration::fromHours(2));
    EXPECT_EQ(Duration::fromMinutes(61).roundedDown(hour), hour);
    EXPECT_EQ(Duration::fromHours(2).roundedUp(hour), Duration::fromHours(2));
    EXPECT_EQ(Duration::fromHours(2).roundedDown(hour), Duration::fromHours(2));
    EXPECT_EQ(Duration().roundedUp(hour), Duration());
}

UNIT_TEST(Duration, Arithmetic) {
    // Durations should add, subtract and scale like numbers, and dividing two durations should give a whole count.
    EXPECT_EQ(3_ticks + 4_ticks, 7_ticks);
    EXPECT_EQ(3_ticks - 4_ticks, Duration::fromTicks(-1));
    EXPECT_EQ(3_ticks * 2, 6_ticks);
    EXPECT_EQ(2 * 3_ticks, 6_ticks);
    EXPECT_EQ(8_ticks * 0.5f, 4_ticks);
    EXPECT_EQ(8_ticks / 2, 4_ticks);
    EXPECT_EQ(7_ticks / 2_ticks, 3);
    EXPECT_EQ(7_ticks % 2_ticks, 1_ticks);

    Duration duration = 3_ticks;
    duration += 5_ticks;
    EXPECT_EQ(duration, 8_ticks);
    duration -= 2_ticks;
    EXPECT_EQ(duration, 6_ticks);
    duration *= 3;
    EXPECT_EQ(duration, 18_ticks);
    duration /= 2;
    EXPECT_EQ(duration, 9_ticks);

    EXPECT_LT(3_ticks, 4_ticks);
    EXPECT_FALSE(Duration());
    EXPECT_TRUE(1_ticks);
}

UNIT_TEST(Duration, Realtime) {
    // Realtime conversions should run at 128 ticks a second, and the integer accessors should drop the remainder.
    EXPECT_EQ(Duration::fromRealtimeSeconds(1), 128_ticks);
    EXPECT_EQ(Duration::fromRealtimeMilliseconds(125), 16_ticks);
    EXPECT_EQ((16_ticks).realtimeMilliseconds(), 125);
    EXPECT_EQ((1_ticks).realtimeMilliseconds(), 7);
    EXPECT_EQ((255_ticks).realtimeSeconds(), 1);
    EXPECT_EQ((64_ticks).realtimeSecondsFloat(), 0.5f);
}

UNIT_TEST(Duration, BetweenTicks) {
    // Conversions and arithmetic that land between two ticks should drop the fraction of a tick.
    EXPECT_EQ(Duration::fromRealtimeMilliseconds(100).ticks(), 12);
    EXPECT_EQ(Duration::fromSeconds(2).ticks(), 8);
    EXPECT_EQ((7_ticks / 2).ticks(), 3);
    EXPECT_EQ((3_ticks * 0.5f).ticks(), 1);

    SequentialRandomEngine rng;
    std::set<Duration> draws;
    for (int i = 0; i < 12; i++)
        draws.insert(Duration::randomRealtimeMilliseconds(&rng, 100));
    EXPECT_EQ(draws.size(), 12);
    EXPECT_EQ(*draws.rbegin(), 11_ticks);
}

UNIT_TEST(Duration, Random) {
    // Random durations should hit every whole tick in [lo, hi).
    SequentialRandomEngine rng;

    std::set<Duration> secondDraws;
    for (int i = 0; i < 128; i++)
        secondDraws.insert(Duration::randomRealtimeSeconds(&rng, 1, 2));
    EXPECT_EQ(secondDraws.size(), 128);
    EXPECT_EQ(*secondDraws.begin(), Duration::fromRealtimeSeconds(1));
    EXPECT_EQ(*secondDraws.rbegin(), Duration::fromRealtimeSeconds(2) - 1_ticks);

    std::set<Duration> millisecondDraws;
    for (int i = 0; i < 64; i++)
        millisecondDraws.insert(Duration::randomRealtimeMilliseconds(&rng, 500));
    EXPECT_EQ(millisecondDraws.size(), 64);
    EXPECT_EQ(*millisecondDraws.begin(), Duration());
    EXPECT_EQ(*millisecondDraws.rbegin(), Duration::fromRealtimeMilliseconds(500) - 1_ticks);
}
