#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/LeafBox.h"
#include "Library/Layout/LinearLayout.h"

UNIT_TEST(LinearLayout, Horizontal) {
    // Children, spacing and stretches should follow each other from left to right, each in a column of its own.
    LeafBox a, b;
    a.setMinSize({10, 10});
    a.setMaxSize({10, 10});
    b.setMinSize({20, 5});
    LinearLayout layout(LAYOUT_HORIZONTAL);
    layout.setSpacing(2);
    layout.addChild(&a);
    layout.addSpacing(8);
    layout.addStretch();
    layout.addChild(&b, 1);

    EXPECT_EQ(layout.direction(), LAYOUT_HORIZONTAL);
    EXPECT_EQ(layout.columnCount(), 4);
    EXPECT_EQ(layout.rowCount(), 1);
    EXPECT_EQ(layout.minSize(), Sizei(44, 10));

    layout.layout({0, 0, 104, 10});
    EXPECT_EQ(a.geometry(), Recti(0, 0, 10, 10));
    EXPECT_EQ(b.geometry(), Recti(54, 0, 50, 10));
}

UNIT_TEST(LinearLayout, Vertical) {
    // Children should follow each other from top to bottom, each in a row of its own.
    LeafBox a, b;
    a.setMinSize({10, 10});
    b.setMinSize({10, 20});
    LinearLayout layout(LAYOUT_VERTICAL);
    layout.setSpacing(3);
    layout.addChild(&a);
    layout.addChild(&b);

    EXPECT_EQ(layout.rowCount(), 2);
    EXPECT_EQ(layout.minSize(), Sizei(10, 33));

    layout.layout({0, 0, 10, 33});
    EXPECT_EQ(b.geometry(), Recti(0, 13, 10, 20));
}
