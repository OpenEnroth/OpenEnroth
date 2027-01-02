#include "Testing/Unit/UnitTest.h"

#include "Library/Layout/CanvasLayout.h"
#include "Library/Layout/LeafLayout.h"

UNIT_TEST(CanvasLayout, Sizes) {
    // A canvas should be exactly its size plus its margins, whatever its children report.
    CanvasLayout canvas({100, 50});
    canvas.setMargins({1, 2, 3, 4});
    LeafLayout child;
    child.setMinSize({500, 500});
    canvas.addChild(&child, {0, 0});

    EXPECT_EQ(canvas.minSize(), Sizei(104, 56));
    EXPECT_EQ(canvas.maxSize(), Sizei(104, 56));
}

UNIT_TEST(CanvasLayout, Placement) {
    // A child should sit at its point inside the margins at its minimum size, and hidden children should keep their
    // points for when they are shown.
    CanvasLayout canvas({200, 100});
    canvas.setMargins({5, 6, 0, 0});
    LeafLayout a;
    a.setMinSize({10, 20});
    LeafLayout b;
    b.setMinSize({30, 5});
    canvas.addChild(&a, {11, 12});
    canvas.addChild(&b, {40, 50});
    b.setVisible(false);

    canvas.layout(Recti(7, 8, 205, 106));
    EXPECT_EQ(a.geometry(), Recti(16, 18, 10, 20));

    b.setVisible(true);
    canvas.moveChild(&a, {0, 0});
    canvas.layout(canvas.geometry());
    EXPECT_EQ(a.geometry(), Recti(5, 6, 10, 20));
    EXPECT_EQ(b.geometry(), Recti(45, 56, 30, 5));
}

UNIT_TEST(CanvasLayout, FractionalScale) {
    // Layouts that touch on the canvas should touch at a scale that rounds their edges too.
    CanvasLayout canvas;
    LeafLayout layouts[3];
    for (int i = 0; i < 3; i++) {
        layouts[i].setFixedSize({17, 10});
        canvas.addChild(&layouts[i], {17 * i, 0});
    }
    canvas.setScale(1.25f);

    canvas.layout(Recti(0, 0, 100, 20));
    EXPECT_EQ(layouts[0].geometry(), Recti(0, 0, 21, 12));
    EXPECT_EQ(layouts[1].geometry(), Recti(21, 0, 21, 12));
    EXPECT_EQ(layouts[2].geometry(), Recti(42, 0, 22, 12));
}

UNIT_TEST(CanvasLayout, Rectangle) {
    // A child added with a rectangle should fill it, and get its minimum size where that's bigger.
    CanvasLayout canvas({200, 100});
    canvas.setMargins({5, 6, 0, 0});
    LeafLayout a;
    a.setMinSize({10, 20});
    LeafLayout b;
    b.setMinSize({30, 5});
    LeafLayout c;
    c.setMinSize({10, 7});
    canvas.addChild(&a, Recti(11, 12, 50, 10));
    canvas.addChild(&b, Pointi(40, 50));
    canvas.addChild(&c, Recti(60, 70, 80, 0));

    canvas.layout(Recti(0, 0, 205, 106));
    EXPECT_EQ(a.geometry(), Recti(16, 18, 50, 20));
    EXPECT_EQ(b.geometry(), Recti(45, 56, 30, 5));
    EXPECT_EQ(c.geometry(), Recti(65, 76, 80, 7));
}

UNIT_TEST(CanvasLayout, RemoveChild) {
    // Removing a child should keep the points of the others.
    CanvasLayout canvas({100, 100});
    LeafLayout a;
    LeafLayout b;
    canvas.addChild(&a, {1, 1});
    canvas.addChild(&b, {2, 2});
    canvas.removeChild(&a);

    canvas.layout(Recti(0, 0, 100, 100));
    EXPECT_EQ(b.geometry().topLeft(), Pointi(2, 2));
}
