#include <string>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Benchmark/MapView.h"

static std::string joined(const std::vector<std::string> &rows) {
    std::string out;
    for (const std::string &row : rows)
        out += row + "\n";
    return out;
}

static bench::IndoorMapInput hallWithSeenAndUnseenWall() {
    bench::IndoorMapInput in;
    in.segments.push_back({-2048, 1024, 2048, 1024, true, false});   // the north wall of the hall, seen
    in.segments.push_back({-2048, 4096, 2048, 4096, false, false});  // a wall of the next room, never seen
    return in;
}

UNIT_TEST(BenchmarkMapView, AnUnseenWallNeverAppears) {
    std::vector<std::string> rows = bench::renderIndoorMap(hallWithSeenAndUnseenWall());
    ASSERT_EQ(rows.size(), 15u); // the arrow row is the center, the seen wall two rows above it, the unseen wall's row is not drawn
    EXPECT_NE(rows[12].find('#'), std::string::npos);
    for (size_t i = 0; i < rows.size(); i++)
        if (i != 12)
            EXPECT_EQ(rows[i].find('#'), std::string::npos) << "row " << i;
}

UNIT_TEST(BenchmarkMapView, ASeenWallAppearsOnceTheRoomIsSeen) {
    bench::IndoorMapInput in = hallWithSeenAndUnseenWall();
    in.segments[1].seenByParty = true;
    std::vector<std::string> rows = bench::renderIndoorMap(in);
    EXPECT_NE(rows[6].find('#'), std::string::npos);
}

UNIT_TEST(BenchmarkMapView, WizardEyeMarksFollowTheBuffAndTheMastery) {
    bench::IndoorMapInput in = hallWithSeenAndUnseenWall();
    in.segments[0].pointOfInterest = true;
    in.marks = {{bench::MapMarkKind::Hostile, 512, 0}, {bench::MapMarkKind::Item, -512, 0}};

    std::string off = joined(bench::renderIndoorMap(in));
    EXPECT_EQ(off.find('M'), std::string::npos);
    EXPECT_EQ(off.find('$'), std::string::npos);
    EXPECT_EQ(off.find('*'), std::string::npos);

    in.wizardEyeActive = true;
    in.wizardEyeMastery = MASTERY_NOVICE;
    std::string novice = joined(bench::renderIndoorMap(in));
    EXPECT_NE(novice.find('M'), std::string::npos);
    EXPECT_EQ(novice.find('$'), std::string::npos);
    EXPECT_EQ(novice.find('*'), std::string::npos);

    in.wizardEyeMastery = MASTERY_EXPERT;
    std::string expert = joined(bench::renderIndoorMap(in));
    EXPECT_NE(expert.find('$'), std::string::npos);
    EXPECT_EQ(expert.find('*'), std::string::npos);

    in.wizardEyeMastery = MASTERY_MASTER;
    EXPECT_NE(joined(bench::renderIndoorMap(in)).find('*'), std::string::npos);
}

UNIT_TEST(BenchmarkMapView, ThePartyArrowFollowsTheFacing) {
    EXPECT_EQ(bench::partyArrow(0), '>');
    EXPECT_EQ(bench::partyArrow(512), '^');
    EXPECT_EQ(bench::partyArrow(1024), '<');
    EXPECT_EQ(bench::partyArrow(1536), 'v');
}

UNIT_TEST(BenchmarkMapView, ATypicalIndoorViewIsSmall) {
    bench::IndoorMapInput in;
    for (int iy = 0; -9000 + 200 * iy < 9000; ++iy)
        for (int ix = 0; -9000 + 200 * ix < 9000; ++ix) {
            float x = -9000.0f + 200.0f * ix;
            float y = -9000.0f + 200.0f * iy;
            in.segments.push_back({x, y, x + 200, y, true, false});
            in.segments.push_back({x, y, x, y + 200, true, false});
        }
    std::vector<std::string> rows = bench::renderIndoorMap(in); // every cell of the window is a wall, the largest possible view
    EXPECT_EQ(rows.size(), 28u);
    for (const std::string &row : rows)
        EXPECT_EQ(row.size(), 60u);
    EXPECT_LE(joined(rows).size(), 3000u);
}

UNIT_TEST(BenchmarkMapView, OutdoorFogShowsOnlyWhatWasRevealed) {
    std::vector<std::vector<int>> cells(88, std::vector<int>(88, 0));
    cells[44][44] = 2;
    cells[44][45] = 1;
    std::vector<std::string> rows = bench::renderOutdoorMap(cells, 512.0f * 44 - 22528.0f + 256, 22528.0f - 512.0f * 44 - 256, 0);
    ASSERT_GT(rows.size(), 20u);
    EXPECT_EQ(rows[20][20], '>');
    EXPECT_EQ(rows[20][21], '.');
}
