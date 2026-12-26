#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/GridLayout.h"
#include "Library/Layout/LeafLayout.h"

static void setSizes(LeafLayout *layout, Sizei minSize, Sizei maxSize) {
    layout->setMinSize(minSize);
    layout->setMaxSize(maxSize);
}

static int wrappedTextHeight(int width) {
    return width < 50 ? 40 : 20;
}

UNIT_TEST(GridLayout, TrackLimits) {
    // A track should be as large as the largest minimum of its children and at most as large as their smallest maximum.
    LeafLayout a, b;
    setSizes(&a, {10, 5}, {50, 5});
    setSizes(&b, {20, 5}, {30, 5});
    GridLayout grid;
    grid.addChild(&a, 0, 0);
    grid.addChild(&b, 1, 0);

    EXPECT_EQ(grid.rowCount(), 2);
    EXPECT_EQ(grid.columnCount(), 1);
    EXPECT_EQ(grid.minSize(), Sizei(20, 10));
    EXPECT_EQ(grid.maxSize(), Sizei(30, 10));

    grid.layout({0, 0, 100, 100});
    EXPECT_EQ(a.geometry(), Recti(0, 0, 30, 5));
    EXPECT_EQ(b.geometry(), Recti(0, 5, 30, 5));
}

UNIT_TEST(GridLayout, MinimumWins) {
    // When a child needs more than another child in the same track allows, the track should take the minimum, and
    // both children should fill it.
    LeafLayout a, b;
    setSizes(&a, {40, 0}, {40, 10});
    setSizes(&b, {0, 0}, {30, 10});
    GridLayout grid;
    grid.addChild(&a, 0, 0);
    grid.addChild(&b, 1, 0);

    EXPECT_EQ(grid.minSize().w, 40);
    EXPECT_EQ(grid.maxSize().w, 40);

    grid.layout({0, 0, 100, 100});
    EXPECT_EQ(b.geometry(), Recti(0, 10, 40, 10));
}

UNIT_TEST(GridLayout, TrackSettings) {
    // The settings of a track should narrow the limits that come from its children.
    LeafLayout a;
    setSizes(&a, {10, 10}, {100, 100});
    GridLayout grid;
    grid.addChild(&a, 0, 0);
    grid.setColumn(0, {.minSize = 20, .maxSize = 50});
    EXPECT_EQ(grid.column(0).minSize, 20);

    EXPECT_EQ(grid.minSize(), Sizei(20, 10));
    EXPECT_EQ(grid.maxSize(), Sizei(50, 100));
}

UNIT_TEST(GridLayout, Stretch) {
    // The tracks with a stretch should divide the width in proportion to it, up to their maximums, and the others
    // should grow once those are full.
    LeafLayout a, b, c;
    setSizes(&a, {10, 10}, {MAX_LAYOUT_SIZE, 10});
    setSizes(&b, {10, 10}, {50, 10});
    setSizes(&c, {20, 10}, {MAX_LAYOUT_SIZE, 10});
    GridLayout grid;
    grid.addChild(&a, 0, 0);
    grid.addChild(&b, 0, 1);
    grid.addChild(&c, 0, 2);
    grid.setColumn(0, {.stretch = 1});
    grid.setColumn(1, {.stretch = 2});

    grid.layout({0, 0, 200, 10});
    EXPECT_EQ(a.geometry(), Recti(0, 0, 130, 10));
    EXPECT_EQ(b.geometry(), Recti(130, 0, 50, 10));
    EXPECT_EQ(c.geometry(), Recti(180, 0, 20, 10));

    grid.setColumn(0, {.maxSize = 30, .stretch = 1});
    grid.layout(grid.geometry());
    EXPECT_EQ(a.geometry(), Recti(0, 0, 30, 10));
    EXPECT_EQ(b.geometry(), Recti(30, 0, 50, 10));
    EXPECT_EQ(c.geometry(), Recti(80, 0, 120, 10));
}

UNIT_TEST(GridLayout, EmptyTracks) {
    // A track with nothing in it should collapse with no spacing around it, keep its minimum when it has one, and
    // take free space only when it stretches.
    LeafLayout a, b;
    setSizes(&a, {10, 10}, {10, 10});
    setSizes(&b, {10, 10}, {10, 10});
    GridLayout grid;
    grid.setColumnSpacing(5);
    grid.addChild(&a, 0, 0);
    grid.addChild(&b, 0, 2);

    grid.layout({0, 0, 100, 10});
    EXPECT_EQ(grid.minSize().w, 25);
    EXPECT_EQ(b.geometry(), Recti(15, 0, 10, 10));

    grid.setColumn(1, {.minSize = 7});
    grid.layout(grid.geometry());
    EXPECT_EQ(grid.minSize().w, 37);
    EXPECT_EQ(grid.maxSize().w, 37);
    EXPECT_EQ(b.geometry(), Recti(27, 0, 10, 10));

    grid.setColumn(1, {.stretch = 1});
    grid.layout(grid.geometry());
    EXPECT_EQ(grid.maxSize().w, MAX_LAYOUT_SIZE);
    EXPECT_EQ(b.geometry(), Recti(90, 0, 10, 10));
}

UNIT_TEST(GridLayout, CenterMiddleCell) {
    // A child of a fixed size in the middle cell should stay in the middle of the grid at any size, and the grid should
    // stretch before the child is in it.
    LeafLayout a;
    setSizes(&a, {20, 20}, {20, 20});
    GridLayout grid;
    grid.centerMiddleCell();
    EXPECT_EQ(grid.rowCount(), 3);
    EXPECT_EQ(grid.columnCount(), 3);
    EXPECT_EQ(grid.maxSize(), Sizei(MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE));

    grid.addChild(&a, 1, 1);
    grid.layout({0, 0, 100, 60});
    EXPECT_EQ(a.geometry(), Recti(40, 20, 20, 20));
    grid.layout({0, 0, 40, 30});
    EXPECT_EQ(a.geometry(), Recti(10, 5, 20, 20));
}

UNIT_TEST(GridLayout, Span) {
    // A child spanning several tracks should fill them and the spacing between them, and should make them grow when
    // they are too small for it.
    LeafLayout a, b, wide;
    setSizes(&a, {10, 10}, {MAX_LAYOUT_SIZE, 10});
    setSizes(&b, {10, 10}, {MAX_LAYOUT_SIZE, 10});
    setSizes(&wide, {54, 10}, {MAX_LAYOUT_SIZE, 10});
    GridLayout grid;
    grid.setColumnSpacing(4);
    grid.addChild(&a, 0, 0);
    grid.addChild(&b, 0, 1);
    grid.addChild(&wide, 1, 0, 1, 2);

    EXPECT_EQ(grid.minSize(), Sizei(54, 20));

    grid.layout({0, 0, 54, 20});
    EXPECT_EQ(a.geometry(), Recti(0, 0, 25, 10));
    EXPECT_EQ(b.geometry(), Recti(29, 0, 25, 10));
    EXPECT_EQ(wide.geometry(), Recti(0, 10, 54, 10));
}

UNIT_TEST(GridLayout, SpanPastMaximum) {
    // When the tracks under a span can't grow far enough for it, the last of them should grow past its maximum.
    LeafLayout a, b, wide;
    setSizes(&a, {10, 10}, {10, 10});
    setSizes(&b, {10, 10}, {10, 10});
    setSizes(&wide, {50, 10}, {50, 10});
    GridLayout grid;
    grid.addChild(&a, 0, 0);
    grid.addChild(&b, 0, 1);
    grid.addChild(&wide, 1, 0, 1, 2);

    EXPECT_EQ(grid.minSize().w, 50);
    EXPECT_EQ(grid.maxSize().w, 50);

    grid.layout({0, 0, 100, 20});
    EXPECT_EQ(b.geometry(), Recti(10, 0, 40, 10));
}

UNIT_TEST(GridLayout, SharedCell) {
    // Children in the same cell should get the same rectangle.
    LeafLayout a, b;
    setSizes(&a, {10, 10}, {20, 20});
    setSizes(&b, {15, 5}, {30, 30});
    GridLayout grid;
    grid.addChild(&a, 0, 0);
    grid.addChild(&b, 0, 0);

    grid.layout({0, 0, 100, 100});
    EXPECT_EQ(a.geometry(), Recti(0, 0, 20, 20));
    EXPECT_EQ(b.geometry(), Recti(0, 0, 20, 20));
}

UNIT_TEST(GridLayout, HiddenChild) {
    // A hidden child should not count for the size of its track, and its track should collapse when it's alone there.
    LeafLayout a, b;
    setSizes(&a, {10, 10}, {10, 10});
    setSizes(&b, {30, 10}, {30, 10});
    GridLayout grid;
    grid.setColumnSpacing(5);
    grid.addChild(&a, 0, 0);
    grid.addChild(&b, 0, 1);
    EXPECT_EQ(grid.minSize().w, 45);

    b.setVisible(false);
    EXPECT_EQ(grid.minSize().w, 10);
    EXPECT_EQ(grid.maxSize().w, 10);
}

UNIT_TEST(GridLayout, Margins) {
    // The tracks should be laid out inside the margins.
    LeafLayout a, b;
    GridLayout grid;
    grid.setMargins({1, 2, 3, 4});
    grid.setRowSpacing(10);
    grid.addChild(&a, 0, 0);
    grid.addChild(&b, 1, 0);

    grid.layout({100, 100, 54, 66});
    EXPECT_EQ(a.geometry(), Recti(1, 2, 50, 25));
    EXPECT_EQ(b.geometry(), Recti(1, 37, 50, 25));
}

UNIT_TEST(GridLayout, HeightForWidth) {
    // A row should take the height its children need at the width of their columns.
    LeafLayout text, other;
    setSizes(&text, {10, 0}, {MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE});
    text.setHeightForWidth(&wrappedTextHeight);
    setSizes(&other, {30, 10}, {30, MAX_LAYOUT_SIZE});
    GridLayout grid;
    grid.addChild(&text, 0, 0);
    grid.addChild(&other, 1, 0, 1, 2);
    grid.setRow(1, {.stretch = 1});
    grid.setColumn(1, {.minSize = 10, .maxSize = 10});

    EXPECT_TRUE(grid.hasHeightForWidth());
    EXPECT_EQ(grid.heightForWidth(60), 30);
    EXPECT_EQ(grid.heightForWidth(59), 50);

    grid.layout({0, 0, 59, 100});
    EXPECT_EQ(text.geometry(), Recti(0, 0, 49, 40));
    EXPECT_EQ(other.geometry(), Recti(0, 40, 59, 60));

    text.setVisible(false);
    EXPECT_FALSE(grid.hasHeightForWidth());
}

UNIT_TEST(GridLayout, HeightForWidthPastMaximum) {
    // Text beside a picture should make their row as high as the text needs, also when the picture is lower than that.
    LeafLayout picture, text;
    setSizes(&picture, {20, 20}, {20, 20});
    text.setHeightForWidth(&wrappedTextHeight);
    GridLayout grid;
    grid.addChild(&picture, 0, 0);
    grid.addChild(&text, 0, 1);

    EXPECT_EQ(grid.heightForWidth(69), 40);
    grid.layout({0, 0, 69, 40});
    EXPECT_EQ(text.geometry(), Recti(20, 0, 49, 40));
}

UNIT_TEST(GridLayout, Alignment) {
    // An aligned child should get the size it needs at its side of the cell, and its maximum shouldn't limit the cell.
    LeafLayout a;
    a.setFixedSize({10, 20});
    GridLayout grid;
    grid.addChild(&a, 0, 0);
    grid.setRow(0, {.stretch = 1});
    grid.setColumn(0, {.stretch = 1});

    grid.setAlignment(&a, CELL_START, CELL_END);
    EXPECT_EQ(grid.alignment(&a), std::pair(CELL_START, CELL_END));
    grid.layout({0, 0, 100, 50});
    EXPECT_EQ(a.geometry(), Recti(0, 30, 10, 20));

    grid.setAlignment(&a, CELL_END, CELL_CENTER);
    grid.layout(grid.geometry());
    EXPECT_EQ(a.geometry(), Recti(90, 15, 10, 20));

    a.setMaxSize({MAX_LAYOUT_SIZE, MAX_LAYOUT_SIZE});
    grid.setAlignment(&a, CELL_FILL, CELL_START);
    grid.layout(grid.geometry());
    EXPECT_EQ(a.geometry(), Recti(0, 0, 100, 20));
}

UNIT_TEST(GridLayout, AlignedHeightForWidth) {
    // Wrapped text at the top of its cell should have the height for the width it gets, next to a taller child.
    LeafLayout text, picture;
    text.setHeightForWidth(wrappedTextHeight);
    picture.setFixedSize({30, 90});
    GridLayout grid;
    grid.addChild(&picture, 0, 0);
    grid.addChild(&text, 0, 1);
    grid.setColumn(1, {.stretch = 1});
    grid.setAlignment(&text, CELL_FILL, CELL_START);

    EXPECT_EQ(grid.heightForWidth(100), 90);
    grid.layout({0, 0, 100, 90});
    EXPECT_EQ(text.geometry(), Recti(30, 0, 70, 20));
    grid.layout({0, 0, 70, 90});
    EXPECT_EQ(text.geometry(), Recti(30, 0, 40, 40));

    text.setMinSize({45, -1}); // The width of an aligned child is its minimum, however wide its cell is.
    grid.setAlignment(&text, CELL_START, CELL_START);
    grid.layout({0, 0, 200, 90});
    EXPECT_EQ(text.geometry(), Recti(30, 0, 45, 40));
}

UNIT_TEST(GridLayout, FractionalScale) {
    // Rows that fill the grid in art pixels should fill it at a scale that rounds their sizes, with no pixel left for a
    // row that takes what remains.
    LeafLayout layouts[4];
    GridLayout grid;
    for (int row = 0; row < 4; row++)
        grid.addChild(&layouts[row], row, 0);
    grid.setRow(0, {.minSize = 130, .maxSize = 130});
    grid.setRow(1, {.minSize = 184, .maxSize = 184});
    grid.setRow(3, {.minSize = 166, .maxSize = 166});
    grid.setScale(1.25f);

    grid.layout({0, 0, 200, 600});
    std::vector<Recti> rows;
    for (const LeafLayout &layout : layouts)
        rows.push_back(layout.geometry());
    EXPECT_EQ(rows, std::vector({Recti(0, 0, 200, 162), Recti(0, 162, 200, 230), Recti(0, 392, 200, 0), Recti(0, 392, 200, 208)}));
}

UNIT_TEST(GridLayout, RemovedChild) {
    // After a child is removed, the others should stay in their cells.
    LeafLayout b;
    GridLayout grid;
    {
        LeafLayout a;
        grid.addChild(&a, 0, 0);
        grid.addChild(&b, 1, 1);
    }
    grid.setRow(0, {.minSize = 10});
    grid.setColumn(0, {.minSize = 10});

    grid.layout({0, 0, 100, 100});
    EXPECT_EQ(b.geometry(), Recti(10, 10, 90, 90));
}
