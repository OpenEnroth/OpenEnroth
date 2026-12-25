#include <initializer_list>

#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/ArtScale.h"

static constexpr std::initializer_list<float> FACTORS = {260 / 480.0f, 0.8f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 3.0f, 4.0f};

UNIT_TEST(ArtScale, Rect) {
    // Rectangles should be placed relative to the origin, and their edges should be rounded to pixels.
    ArtScale art{{100, 200}, 1.5f};
    EXPECT_EQ(art.rect({0, 0, 10, 20}), Recti(100, 200, 15, 30));
    EXPECT_EQ(art.rect({1, 1, 1, 2}), Recti(101, 201, 2, 3));
    EXPECT_EQ(art.rect({-2, 0, 2, 1}), Recti(97, 200, 3, 1));
    EXPECT_EQ(art.rect({3, 1}, {1, 2}), Recti(104, 201, 2, 3));
    EXPECT_EQ(art.point({3, 1}), Pointi(104, 201));
}

UNIT_TEST(ArtScale, Translated) {
    // Translated art should start on the pixel its corner goes to, and count its own edges from there. So its pictures
    // can be a pixel off the ones that are placed without the translation.
    ArtScale art{{100, 200}, 1.5f};
    EXPECT_EQ(art.translated({1, 3}).point({0, 0}), art.point({1, 3}));
    EXPECT_EQ(art.rect({2, 0, 1, 1}), Recti(103, 200, 1, 1));
    EXPECT_EQ(art.translated({1, 0}).rect({1, 0, 1, 1}), Recti(102, 200, 2, 1));
}

UNIT_TEST(ArtScale, NeighborsTouch) {
    // Rectangles that touch in the art should touch on the screen at any factor.
    for (float factor : FACTORS) {
        ArtScale art{{7, 0}, factor};
        for (int x = -10; x < 100; x++) {
            Recti left = art.rect({x, 0, 1, 1});
            EXPECT_EQ(left.x + left.w, art.rect({x + 1, 0, 5, 1}).x);
        }
    }
}

UNIT_TEST(ArtScale, ToArt) {
    // Every pixel of a rectangle should lead back to it.
    for (float factor : FACTORS) {
        ArtScale art{{7, 3}, factor};
        for (int x = -10; x < 100; x++) {
            Recti rect = art.rect({x, x, 1, 1});
            for (int pixel = 0; pixel < rect.w; pixel++)
                EXPECT_EQ(art.toArt(rect.topLeft() + Pointi(pixel, pixel)), Pointi(x, x));
        }
    }
}

UNIT_TEST(ArtScale, CoveringSize) {
    // The covering size should be the smallest one that takes up at least the given size on the screen.
    for (float factor : FACTORS) {
        ArtScale art{{0, 0}, factor};
        for (int size = 1; size < 200; size++) {
            Sizei covering = art.coveringSize({size, 2 * size});
            EXPECT_GE(art.edge(covering.w), size);
            EXPECT_LT(art.edge(covering.w - 1), size);
            EXPECT_GE(art.edge(covering.h), 2 * size);
            EXPECT_LT(art.edge(covering.h - 1), 2 * size);
        }
    }
}
