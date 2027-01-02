#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/FloatingLayout.h"
#include "Library/Layout/LeafLayout.h"

UNIT_TEST(FloatingLayout, Placement) {
    // A child should get the size it needs where its function says, and the layout itself should need no space.
    LeafLayout a, b;
    a.setFixedSize({10, 20});
    b.setMinSize({30, -1});
    b.setHeightForWidth([](int width) { return width < 50 ? 40 : 20; });
    FloatingLayout layout;
    layout.addChild(&a, [](Sizei child, Sizei area) { return Pointi(area.w - child.w - 5, 7); });
    layout.addChild(&b, [](Sizei child, Sizei area) { return Pointi(1, child.h); });

    EXPECT_EQ(layout.minSize(), Sizei(0, 0));
    layout.layout({100, 100, 200, 150});
    EXPECT_EQ(a.geometry(), Recti(185, 7, 10, 20));
    EXPECT_EQ(b.geometry(), Recti(1, 40, 30, 40));
}

UNIT_TEST(FloatingLayout, Inside) {
    // A child should stay inside the layout, and one that's larger should be cut to it.
    LeafLayout a, b;
    a.setFixedSize({10, 20});
    b.setFixedSize({500, 20});
    FloatingLayout layout;
    Pointi point;
    layout.addChild(&a, [&](Sizei child, Sizei area) { return point; });
    layout.addChild(&b, [&](Sizei child, Sizei area) { return point; });

    point = {-5, 90};
    layout.layout({0, 0, 100, 100});
    EXPECT_EQ(a.geometry(), Recti(0, 80, 10, 20));
    EXPECT_EQ(b.geometry(), Recti(0, 80, 100, 20));

    point = {95, -3};
    layout.invalidate();
    layout.layout(layout.geometry());
    EXPECT_EQ(a.geometry(), Recti(90, 0, 10, 20));
}

UNIT_TEST(FloatingLayout, Scale) {
    // The functions should work in art pixels at any scale.
    LeafLayout a;
    a.setFixedSize({10, 20});
    FloatingLayout layout;
    Sizei childSize, areaSize;
    layout.addChild(&a, [&](Sizei child, Sizei area) {
        childSize = child;
        areaSize = area;
        return Pointi(30, 40);
    });
    layout.setScale(2);
    layout.layout({0, 0, 200, 150});

    EXPECT_EQ(childSize, Sizei(10, 20));
    EXPECT_EQ(areaSize, Sizei(100, 75));
    EXPECT_EQ(a.geometry(), Recti(60, 80, 20, 40));
}
