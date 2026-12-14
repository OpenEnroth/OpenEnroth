#include "Testing/Unit/UnitTest.h"

#include "Core/Time/Time.h"

UNIT_TEST(Time, GameStart) {
    // A new game should start at 9am on the first day of 1168.
    CivilTime civil = gameStartingTime.toCivilTime();
    EXPECT_EQ(civil.year, 1168);
    EXPECT_EQ(civil.month, 1);
    EXPECT_EQ(civil.week, 1);
    EXPECT_EQ(civil.day, 1);
    EXPECT_EQ(civil.dayOfWeek, 1);
    EXPECT_EQ(civil.hour, 9);
    EXPECT_EQ(civil.hourAmPm, 9);
    EXPECT_FALSE(civil.isPm);
    EXPECT_EQ(civil.minute, 0);
    EXPECT_EQ(civil.second, 0);
}

UNIT_TEST(Time, AmPm) {
    // Noon should be 12pm, and the afternoon hours should count from 1pm.
    struct Case {
        int hour;
        int hourAmPm;
        bool isPm;
    };
    for (const Case &c : {Case{11, 11, false}, Case{12, 12, true}, Case{13, 1, true}, Case{23, 11, true}}) {
        CivilTime civil = Time::fromHours(c.hour).toCivilTime();
        EXPECT_EQ(civil.hour, c.hour) << c.hour;
        EXPECT_EQ(civil.hourAmPm, c.hourAmPm) << c.hour;
        EXPECT_EQ(civil.isPm, c.isPm) << c.hour;
    }
}

UNIT_TEST(Time, Clock) {
    // A time should show the hour, minute and second of its day.
    CivilTime civil = Time(15, 4, 13).toCivilTime();
    EXPECT_EQ(civil.hour, 13);
    EXPECT_EQ(civil.minute, 4);
    EXPECT_EQ(civil.second, 15);
}

UNIT_TEST(Time, Calendar) {
    // Days should roll into seven-day weeks, four-week months and twelve-month years.
    CivilTime secondWeek = Time::fromDays(7).toCivilTime();
    EXPECT_EQ(secondWeek.week, 2);
    EXPECT_EQ(secondWeek.day, 8);
    EXPECT_EQ(secondWeek.dayOfWeek, 1);

    CivilTime secondMonth = Time::fromDays(28).toCivilTime();
    EXPECT_EQ(secondMonth.month, 2);
    EXPECT_EQ(secondMonth.week, 1);
    EXPECT_EQ(secondMonth.day, 1);

    CivilTime secondYear = Time::fromYears(1).toCivilTime();
    EXPECT_EQ(secondYear.year, 1169);
    EXPECT_EQ(secondYear.month, 1);
    EXPECT_EQ(secondYear.day, 1);
}

UNIT_TEST(Time, Arithmetic) {
    // Adding a duration to a time and subtracting the two times should give the duration back.
    Time later = gameStartingTime + Duration::fromHours(2);
    EXPECT_EQ(later - gameStartingTime, Duration::fromHours(2));
    EXPECT_EQ(later - Duration::fromHours(2), gameStartingTime);
    EXPECT_GT(later, gameStartingTime);

    Time time = gameStartingTime;
    time += Duration::fromDays(3);
    time -= Duration::fromDays(1);
    EXPECT_EQ(time, gameStartingTime + Duration::fromDays(2));
}

UNIT_TEST(Time, GameUnits) {
    // Times and durations should convert game units the same way.
    EXPECT_EQ(Time::fromSeconds(1) - Time(), Duration::fromSeconds(1));
    EXPECT_EQ(Time::fromMinutes(1) - Time(), Duration::fromMinutes(1));
    EXPECT_EQ(Time::fromHours(1) - Time(), Duration::fromHours(1));
    EXPECT_EQ(Time::fromDays(1) - Time(), Duration::fromDays(1));
    EXPECT_EQ(Time::fromMonths(1) - Time(), Duration::fromMonths(1));
    EXPECT_EQ(Time::fromYears(1) - Time(), Duration::fromYears(1));
}

UNIT_TEST(Time, DurationSinceSilence) {
    // A new game should start 1168 years after the Silence, and converting back should give the same time.
    EXPECT_EQ(gameStartingTime.toDurationSinceSilence().years(), 1168);
    EXPECT_EQ(Time::fromDurationSinceSilence(gameStartingTime.toDurationSinceSilence()), gameStartingTime);
}

UNIT_TEST(Time, Validity) {
    // A default-constructed time should be invalid, and any later time valid.
    EXPECT_FALSE(Time());
    EXPECT_TRUE(Time::fromTicks(1));
    EXPECT_TRUE(gameStartingTime);
}
