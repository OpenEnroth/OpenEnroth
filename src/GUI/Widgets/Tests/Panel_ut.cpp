#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Layer.h"

UNIT_TEST(Panel, MouseThrough) {
    // The mouse should stop at a panel's background, go through a transparent background to what's under the panel
    // while the panel's children take it, and go through a widget transparent for mouse events and the widgets in it.
    Gui gui;
    Layer layer(&gui);
    Button under;
    CanvasPanel panel;
    Button child;
    under.setSize({100, 100});
    panel.setSize({100, 100});
    child.setSize({20, 20});
    panel.addChild(&child, {0, 0});
    layer.root().addChild(&under.box(), 0, 0);
    layer.root().addChild(&panel.layoutBox(), 0, 0);
    layer.addWidget(&under);
    layer.addWidget(&panel);
    gui.layout({.size = {640, 480}});
    Pointi onChild = child.rect().center();
    Pointi onBackground = panel.rect().topLeft() + Pointi(50, 50);

    EXPECT_EQ(gui.widgetAt(onChild), &child);
    EXPECT_EQ(gui.widgetAt(onBackground), &panel);
    panel.setBackgroundTransparentForMouseEvents(true);
    EXPECT_EQ(gui.widgetAt(onChild), &child);
    EXPECT_EQ(gui.widgetAt(onBackground), &under);
    panel.setTransparentForMouseEvents(true);
    EXPECT_EQ(gui.widgetAt(onChild), &under);
}
