#include "Testing/Unit/UnitTest.h"

#include "Engine/Graphics/Renderer/UiTransform.h"

UNIT_TEST(UiTransform, ScaleForWindow) {
    // The scale should be the largest step that leaves at least 640x480 units, and fit 640x480 into a smaller window.
    EXPECT_EQ(uiScaleForWindow({640, 480}), 1.0f);
    EXPECT_EQ(uiScaleForWindow({1366, 768}), 1.5f);
    EXPECT_EQ(uiScaleForWindow({1600, 900}), 1.5f);
    EXPECT_EQ(uiScaleForWindow({1920, 1080}), 2.0f);
    EXPECT_EQ(uiScaleForWindow({2560, 1440}), 3.0f);
    EXPECT_EQ(uiScaleForWindow({3840, 2160}), 4.0f);
    EXPECT_EQ(uiScaleForWindow({7680, 4320}), 4.0f);
    EXPECT_EQ(uiScaleForWindow({320, 240}), 0.5f);
    EXPECT_EQ(uiScaleForWindow({0, 0}), 1.0f);
}

UNIT_TEST(UiTransform, Legacy) {
    // The vanilla interface should be 640x480 units centered in the window.
    UiTransform transform = legacyUiTransform({1600, 900});
    EXPECT_EQ(transform.scale, 1.5f);
    EXPECT_EQ(transform.size, Sizei(640, 480));
    EXPECT_EQ(transform.origin, Pointi(320, 90));

    EXPECT_EQ(legacyUiTransform({640, 480}).origin, Pointi(0, 0));
}

UNIT_TEST(UiTransform, Integer) {
    // A screen scaled by whole steps should take the whole window at 1x where the full interface takes 1.5x, and match
    // it at whole steps and below 1x.
    UiTransform transform = integerUiTransform({1600, 900});
    EXPECT_EQ(transform.scale, 1.0f);
    EXPECT_EQ(transform.size, Sizei(1600, 900));
    EXPECT_EQ(transform.origin, Pointi(0, 0));

    for (Sizei window : {Sizei(1920, 1080), Sizei(640, 480), Sizei(320, 240)})
        EXPECT_EQ(integerUiTransform(window), fullUiTransform(window));
}

UNIT_TEST(UiTransform, Translated) {
    // A translated transform should put its origin on the pixel where the offset starts, and keep the rest.
    UiTransform transform = legacyUiTransform({1600, 900});
    UiTransform translated = transform.translated({10, 20});
    EXPECT_EQ(translated.origin, transform.toPixels(Recti(10, 20, 5, 5)).topLeft());
    EXPECT_EQ(translated.origin, Pointi(335, 120));
    EXPECT_EQ(translated.scale, transform.scale);
    EXPECT_EQ(translated.size, transform.size);
}

UNIT_TEST(UiTransform, Full) {
    // The full interface should take as many whole units as fit into the window.
    UiTransform transform = fullUiTransform({1600, 900});
    EXPECT_EQ(transform.scale, 1.5f);
    EXPECT_EQ(transform.size, Sizei(1066, 600));
    EXPECT_EQ(transform.origin, Pointi(0, 0));

    EXPECT_EQ(fullUiTransform({404, 303}).size, Sizei(640, 480));
}

UNIT_TEST(UiTransform, ExtendedLegacy) {
    // The vanilla layout's units should fall on the pixels of the legacy transform, with the extra units before them
    // half of all, rounded down, and the units should cover the window but for less than a unit at each edge.
    for (int w = 640; w < 2700; w += 7) {
        for (int h : {480, 481, 600, 601, 720, 768, 960, 1000, 1001, 1080, 1440, 1441}) {
            Sizei window(w, h);
            UiTransform legacy = legacyUiTransform(window);
            UiTransform extended = extendedLegacyUiTransform(window);
            Pointi board((extended.size.w - LEGACY_UI_SIZE.w) / 2, (extended.size.h - LEGACY_UI_SIZE.h) / 2);
            EXPECT_EQ(extended.scale, legacy.scale);
            EXPECT_EQ(extended.translated(board).origin, legacy.origin);
            Recti covered = extended.toPixels(Recti(Pointi(0, 0), extended.size));
            Recti grown = extended.toPixels(Recti(-1, -1, extended.size.w + 2, extended.size.h + 2));
            EXPECT_GE(covered.x, 0);
            EXPECT_GE(covered.y, 0);
            EXPECT_LE(covered.x + covered.w, w);
            EXPECT_LE(covered.y + covered.h, h);
            EXPECT_LE(grown.x, 0);
            EXPECT_LE(grown.y, 0);
            EXPECT_GE(grown.x + grown.w, w);
            EXPECT_GE(grown.y + grown.h, h);
        }
    }

    EXPECT_EQ(extendedLegacyUiTransform({1366, 768}).origin, Pointi(1, 0));
    EXPECT_EQ(extendedLegacyUiTransform({1366, 768}).size, Sizei(910, 512));
}

UNIT_TEST(UiTransform, Mapping) {
    // A pixel should map to the unit drawn on it, and the pixel picked for a unit should map back to that unit.
    UiTransform transform = legacyUiTransform({1600, 900});
    EXPECT_EQ(transform.toPixels(Recti(0, 0, 640, 480)), Recti(320, 90, 960, 720));
    EXPECT_EQ(transform.toPixels(Recti(1, 1, 1, 1)), Recti(321, 91, 2, 2));
    EXPECT_EQ(transform.toUnits({320, 90}), Pointi(0, 0));
    EXPECT_EQ(transform.toUnits({321, 91}), Pointi(1, 1));
    EXPECT_EQ(transform.toUnits({319, 89}), Pointi(-1, -1));

    for (int unit = -3; unit < 700; unit++) {
        EXPECT_EQ(transform.toUnits(transform.toPixel({unit, unit})), Pointi(unit, unit));
        Recti pixels = transform.toPixels(Recti(unit, unit, 1, 1));
        for (int x = pixels.x; x < pixels.x + pixels.w; x++)
            for (int y = pixels.y; y < pixels.y + pixels.h; y++)
                EXPECT_EQ(transform.toUnits({x, y}), Pointi(unit, unit));
    }
}
