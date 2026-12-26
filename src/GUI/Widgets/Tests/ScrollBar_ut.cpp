#include <memory>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/ImageLoader.h"

#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/ScrollBar.h"

#include "GuiInput.h"

namespace {
class ThumbLoader : public ImageLoader {
 public:
    ThumbLoader() : ImageLoader(nullptr, "thumb") {}

    virtual RgbaImage loadRgba() override {
        return RgbaImage::solid(Color(), loadSize());
    }

    virtual Sizei loadSize() override {
        return {10, 20};
    }
};
} // namespace

static void showScrollBar(TestGui *gui, CanvasWidget *canvas, ScrollBar *bar) {
    // Shows a bar for 9 positions, 100 pixels tall with a thumb of 20 pixels that goes 10 pixels down for each.
    gui->root()->addChild(canvas);
    canvas->addChild(bar, {0, 0});
    bar->setTrack({0, 0, 10, 100});
    bar->setThumb(GraphicsImage::Create(std::make_unique<ThumbLoader>()), {0, 0}, 80);
    bar->setMaximum(8);
    bar->setPageStep(3);
    gui->layoutIfDirty();
}

UNIT_TEST(ScrollBar, Drag) {
    // The thumb should follow the mouse from where the player grabbed it until the button is let go, and stop at the
    // ends of its way.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    auto valueAfter = [&](PlatformEventType type, PlatformMouseButton button, int y) {
        sendMouse(&gui, type, button, {5, y});
        return bar.value();
    };

    EXPECT_EQ(valueAfter(EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, 15), 0);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 18), 0);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 35), 2);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 300), 8);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, -50), 0);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_LEFT, 45), 3);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, 45), 3);
    EXPECT_EQ(valueAfter(EVENT_MOUSE_MOVE, BUTTON_NONE, 65), 3);
}

UNIT_TEST(ScrollBar, Track) {
    // A click on the track should go a page towards the mouse from the thumb, and one on the thumb should go nowhere.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    auto valueAfterClick = [&](int y) {
        click(&gui, BUTTON_LEFT, {5, y});
        return bar.value();
    };

    EXPECT_EQ(valueAfterClick(95), 3);
    EXPECT_EQ(valueAfterClick(40), 3); // The thumb is from 30 to 50 now.
    EXPECT_EQ(valueAfterClick(55), 6);
    EXPECT_EQ(valueAfterClick(95), 8);
    EXPECT_EQ(valueAfterClick(5), 5);
}

UNIT_TEST(ScrollBar, Wheel) {
    // A notch of the wheel towards the player should go a row down, and one away from the player a row up.
    TestGui gui;
    CanvasWidget canvas;
    ScrollBar bar;
    showScrollBar(&gui, &canvas, &bar);
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {5, 50});

    EXPECT_TRUE(turnWheel(&gui, -2));
    EXPECT_EQ(bar.value(), 2);
    EXPECT_TRUE(turnWheel(&gui, 1));
    EXPECT_EQ(bar.value(), 1);
}
