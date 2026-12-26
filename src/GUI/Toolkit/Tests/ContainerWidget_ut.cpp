#include "Testing/Unit/UnitTest.h"

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/CanvasWidget.h"

#include "GuiInput.h"

UNIT_TEST(ContainerWidget, MouseThrough) {
    // The mouse should stop at a container's background, go through a transparent background to what's under the
    // container while the container's children take it, and go through a widget transparent for mouse events and the
    // widgets in it.
    TestGui gui;
    Button under;
    CanvasWidget canvas;
    Button child;
    under.setFixedSize({100, 100});
    canvas.setFixedSize({100, 100});
    child.setFixedSize({20, 20});
    canvas.addChild(&child, {0, 0});
    gui.root()->addChild(&under);
    gui.root()->addChild(&canvas);
    gui.layoutIfDirty();
    Pointi onChild = child.rect().center();
    Pointi onBackground = canvas.rect().topLeft() + Pointi(50, 50);

    EXPECT_EQ(gui.widgetAt(onChild), &child);
    EXPECT_EQ(gui.widgetAt(onBackground), &canvas);
    canvas.setBackgroundTransparentForMouseEvents(true);
    EXPECT_EQ(gui.widgetAt(onChild), &child);
    EXPECT_EQ(gui.widgetAt(onBackground), &under);
    canvas.setTransparentForMouseEvents(true);
    EXPECT_EQ(gui.widgetAt(onChild), &under);
}
