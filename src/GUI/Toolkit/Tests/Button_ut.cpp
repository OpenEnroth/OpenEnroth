#include <string>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Toolkit/Button.h"

#include "GuiInput.h"

UNIT_TEST(Button, Actions) {
    // The keys of each of a button's actions should press the button, which should show pressed for a moment then.
    TestGui gui;
    Button button;
    int clicks = 0;
    gui.root()->addChild(&button);
    button.clicked().connect(&gui, [&] { clicks++; });
    button.setActions({PlatformKey::KEY_Q, PlatformKey::KEY_M});

    EXPECT_FALSE(button.isShowingPressed());
    for (PlatformKey key : {PlatformKey::KEY_Q, PlatformKey::KEY_M})
        EXPECT_TRUE(pressKey(&gui, key));
    EXPECT_FALSE(pressKey(&gui, PlatformKey::KEY_N));
    EXPECT_EQ(clicks, 2);
    EXPECT_TRUE(button.isShowingPressed());
    gui.wait(200);
    EXPECT_FALSE(button.isShowingPressed());
    button.setActions({});
    EXPECT_FALSE(pressKey(&gui, PlatformKey::KEY_Q));
}

UNIT_TEST(Button, Pressed) {
    // A press should be signaled once, and before its click. A click without a press should be just a click.
    TestGui gui;
    Button button;
    std::string signals;
    gui.root()->addChild(&button);
    button.pressed().connect(&gui, [&] { signals += 'p'; });
    button.clicked().connect(&gui, [&] { signals += 'c'; });

    button.press();
    EXPECT_EQ(signals, "pc");
    button.click();
    EXPECT_EQ(signals, "pcc");
    button.setShowsPress(false);
    button.press();
    EXPECT_EQ(signals, "pccc");
    button.showPressed();
    EXPECT_EQ(signals, "pcccp");
}
