#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/ScrollArea.h"
#include "GUI/Toolkit/StackWidget.h"

#include "GuiInput.h"

/**
 * A scroll area of 100 by 200 pixels at 10, 20, with its scroll bar right of it. It shows a content 500 pixels tall,
 * with an entry of 50 pixels at the top and one at the end.
 */
struct TestArea {
    explicit TestArea(TestGui *gui) {
        gui->root()->addChild(&canvas);
        canvas.setFixedSize({640, 480});
        canvas.addChild(&area, {10, 20, 100, 200});
        canvas.addChild(area.scrollBar(), {120, 20});
        area.scrollBar()->setTrack({0, 0, 10, 200});
        area.setLineStep(28, 2);
        area.setWidget(&content);
        content.setFixedHeight(500);
        content.addChild(&first, {0, 0, 100, 50});
        content.addChild(&last, {0, 450, 100, 50});
        gui->layoutIfDirty();
    }

    CanvasWidget canvas;
    ScrollArea area;
    CanvasWidget content;
    Widget first;
    Widget last;
};

UNIT_TEST(ScrollArea, Scroll) {
    // The scroll bar should move the widget by pixels, from its top to where its end is at the end of the area. A step
    // should be a line, and a page the height of the area without one.
    TestGui gui;
    TestArea test(&gui);
    ScrollBar *bar = test.area.scrollBar();
    EXPECT_EQ(bar->maximum(), 300 * SCROLL_UNITS_PER_PIXEL);
    EXPECT_EQ(bar->singleStep(), 30 * SCROLL_UNITS_PER_PIXEL);
    EXPECT_EQ(bar->pageStep(), 172 * SCROLL_UNITS_PER_PIXEL);
    EXPECT_EQ(test.first.rect(), Recti(10, 20, 100, 50));

    bar->setValue(7 * SCROLL_UNITS_PER_PIXEL);
    gui.layoutIfDirty();
    EXPECT_EQ(test.first.rect(), Recti(10, 13, 100, 50));
    bar->setValue(bar->maximum());
    gui.layoutIfDirty();
    EXPECT_EQ(test.last.rect(), Recti(10, 170, 100, 50));
}

UNIT_TEST(ScrollArea, Mouse) {
    // The mouse should reach what the area shows of the widget, and nothing that's scrolled out of it.
    TestGui gui;
    TestArea test(&gui);
    EXPECT_EQ(gui.widgetAt({50, 25}), &test.first);

    test.area.scrollBar()->setValue(20 * SCROLL_UNITS_PER_PIXEL);
    gui.layoutIfDirty();
    EXPECT_EQ(gui.widgetAt({50, 15}), &test.canvas); // The first entry goes from 0 to 50 now, and the area starts at 20.
    EXPECT_EQ(gui.widgetAt({50, 25}), &test.first);
    EXPECT_EQ(gui.widgetAt({50, 55}), &test.content);
}

UNIT_TEST(ScrollArea, Wheel) {
    // The wheel should scroll the area under the mouse, also over the widgets in it.
    TestGui gui;
    TestArea test(&gui);
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {50, 25});

    EXPECT_TRUE(turnWheel(&gui, -1));
    EXPECT_EQ(test.area.scrollBar()->targetValue(), 30 * SCROLL_UNITS_PER_PIXEL);
    gui.wait(200);
    gui.layoutIfDirty();
    EXPECT_EQ(test.first.rect(), Recti(10, -10, 100, 50));
}

UNIT_TEST(ScrollArea, Touchpad) {
    // The widget should move as far as the fingers on a touchpad do, in pixels of the window, at any scale.
    TestGui gui;
    TestArea test(&gui);

    for (float scale : {1.0f, 1.5f, 2.0f}) {
        SCOPED_TRACE(scale);
        gui.root()->layout()->setScale(scale);
        gui.layoutIfDirty();
        sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, test.area.rect().center());
        int top = test.first.rect().y;
        for (int i = 1; i <= 20; i++) {
            swipe(&gui, -1, i == 1);
            gui.wait(1000);
            gui.layoutIfDirty();
            EXPECT_NEAR(test.first.rect().y, top - i, 1); // The scroll bar's units are rounded.
        }
    }
}

UNIT_TEST(ScrollArea, Content) {
    // When the widget gets shorter, the area should show its end, and all of it once it fits.
    TestGui gui;
    TestArea test(&gui);
    ScrollBar *bar = test.area.scrollBar();
    bar->setValue(bar->maximum());
    gui.layoutIfDirty();

    test.content.setFixedHeight(350);
    gui.layoutIfDirty();
    EXPECT_EQ(bar->maximum(), 150 * SCROLL_UNITS_PER_PIXEL);
    EXPECT_EQ(bar->value(), 150 * SCROLL_UNITS_PER_PIXEL);
    EXPECT_EQ(test.first.rect(), Recti(10, -130, 100, 50));
    test.content.setFixedHeight(60);
    gui.layoutIfDirty();
    EXPECT_EQ(bar->maximum(), 0);
    EXPECT_EQ(test.first.rect(), Recti(10, 20, 100, 50));
}

UNIT_TEST(ScrollArea, Scale) {
    // At another scale the area should show the same part of the widget, to the pixel, and its end should still go to
    // the end of the area.
    TestGui gui;
    TestArea test(&gui);
    ScrollBar *bar = test.area.scrollBar();

    for (auto [scale, scrolled] : {std::pair(2.0f, 20), std::pair(1.5f, 15), std::pair(1.25f, 13), std::pair(1.0f, 10)}) {
        SCOPED_TRACE(scale);
        bar->setValue(10 * SCROLL_UNITS_PER_PIXEL);
        gui.root()->layout()->setScale(scale);
        gui.layoutIfDirty();
        EXPECT_EQ(test.first.rect().y, test.area.rect().y - scrolled);
        bar->setValue(bar->maximum());
        gui.layoutIfDirty();
        EXPECT_EQ(test.last.rect().bottomRight().y, test.area.rect().bottomRight().y);
    }
}

UNIT_TEST(ScrollArea, EnsureVisible) {
    // The area should scroll just as far as it takes to show all of a part, and not at all when it's shown. It should
    // glide there or jump.
    TestGui gui;
    TestArea test(&gui);
    auto valueAfter = [&](int top, int height) {
        test.area.ensureVisible(top, height, SCROLL_GLIDE);
        gui.layoutIfDirty();
        gui.wait(200);
        return test.area.scrollBar()->value();
    };

    EXPECT_EQ(valueAfter(150, 50), 0);
    EXPECT_EQ(valueAfter(160, 50), 10 * SCROLL_UNITS_PER_PIXEL);
    EXPECT_EQ(valueAfter(450, 50), 300 * SCROLL_UNITS_PER_PIXEL);
    EXPECT_EQ(valueAfter(290, 50), 290 * SCROLL_UNITS_PER_PIXEL);

    test.area.ensureVisible(150, 50, SCROLL_JUMP);
    gui.layoutIfDirty();
    EXPECT_EQ(test.area.scrollBar()->value(), 150 * SCROLL_UNITS_PER_PIXEL);
}
