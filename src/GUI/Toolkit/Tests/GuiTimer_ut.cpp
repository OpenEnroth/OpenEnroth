#include <memory>
#include <string>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Toolkit/GuiTimer.h"
#include "GUI/Toolkit/Widget.h"

#include "GuiInput.h"

UNIT_TEST(GuiTimer, Timeouts) {
    // A timer should go off once a frame at most, without catching up on a long one, and a single shot only once. It
    // should stop when its widget leaves the tree, and when a timer that goes off before it destroys it.
    TestGui gui;
    Widget page;
    gui.root()->addChild(&page);
    std::string log;
    GuiTimer steady(&page), once(&page), first(gui.root());
    std::unique_ptr<GuiTimer> second = std::make_unique<GuiTimer>(gui.root());
    steady.timeout().connect(&gui, [&] { log += 's'; });
    once.timeout().connect(&gui, [&] { log += 'o'; });
    first.timeout().connect(&gui, [&] { log += '1'; second.reset(); });
    second->timeout().connect(&gui, [&] { log += '2'; });
    auto logAfter = [&](int milliseconds) {
        gui.wait(milliseconds);
        return std::exchange(log, {});
    };

    steady.start(Duration::fromRealtimeMilliseconds(100), Duration::fromRealtimeMilliseconds(50));
    once.startOnce(Duration::fromRealtimeMilliseconds(100));
    EXPECT_EQ(logAfter(50), "");
    EXPECT_EQ(logAfter(500), "so");
    EXPECT_EQ(logAfter(20), "s");
    EXPECT_EQ(logAfter(20), "");
    EXPECT_EQ(logAfter(20), "s");
    EXPECT_TRUE(steady.isActive());
    EXPECT_FALSE(once.isActive());
    gui.root()->removeChild(&page);
    EXPECT_FALSE(steady.isActive());
    first.startOnce(Duration());
    second->startOnce(Duration());
    EXPECT_EQ(logAfter(10), "1");
}

UNIT_TEST(GuiTimer, StartAfterPaint) {
    // The timeout should come after the frame that is painted next, however long the handler that started the timer
    // took.
    TestGui gui;
    int timeouts = 0;
    GuiTimer timer(gui.root());
    timer.timeout().connect(&gui, [&] { timeouts++; });

    timer.startAfterPaint();
    gui.wait(1000);
    EXPECT_EQ(timeouts, 0);
    gui.layoutIfDirty();
    gui.paint(nullptr);
    gui.wait(1);
    EXPECT_EQ(timeouts, 1);
    EXPECT_FALSE(timer.isActive());
}
