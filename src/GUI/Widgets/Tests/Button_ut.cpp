#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"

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
