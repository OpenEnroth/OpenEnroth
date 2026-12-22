#include <array>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Gui.h"

#include "Io/KeyboardActionMapping.h"

static bool pressKey(Gui &gui, InputAction action) {
    return gui.keyPress(keyboardActionMapping->keyFor(action));
}

UNIT_TEST(Panel, UpAndDown) {
    // Up and down should move the focus between the children that take it, in the order they were added, around the
    // ends.
    Gui gui;
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel);
    Button first, skipped, second, third;
    for (Button *button : {&first, &skipped, &second, &third})
        panel.addChild(button, {0, 0});
    for (Button *button : {&first, &second, &third})
        button->setFocusPolicy(FOCUS_KEYS);
    first.setFocus();

    std::vector<const Button *> focus;
    for (InputAction action : {INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP}) {
        EXPECT_TRUE(pressKey(gui, action));
        focus.push_back(static_cast<const Button *>(gui.focusWidget()));
    }
    EXPECT_EQ(focus, std::vector<const Button *>({&second, &third, &first, &third}));
}

UNIT_TEST(Panel, LeftAndRight) {
    // Left and right should move the focus by the panel's step, and leave it where it is when the step would go past
    // an end. The panel should tell which arrow keys took a step.
    Gui gui;
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel);
    std::array<Button, 5> buttons;
    for (Button &button : buttons) {
        panel.addChild(&button, {0, 0});
        button.setFocusPolicy(FOCUS_KEYS);
    }
    panel.setFocusStep(2);
    std::vector<bool> steps;
    panel.focusNavigated().connect(&gui, [&](bool stepped) { steps.push_back(stepped); });
    buttons[0].setFocus();

    std::vector<const Widget *> focus;
    for (InputAction action : {INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_LEFT,
                               INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_DOWN}) {
        EXPECT_TRUE(pressKey(gui, action));
        focus.push_back(gui.focusWidget());
    }
    EXPECT_EQ(focus, std::vector<const Widget *>({&buttons[2], &buttons[4], &buttons[4], &buttons[2], &buttons[0], &buttons[0], &buttons[1]}));
    EXPECT_EQ(steps, std::vector<bool>({true, true, false, true, true, false, false}));
}

UNIT_TEST(Panel, OtherKeys) {
    // Keys other than the arrows should go past the panel, and so should the arrows while the focus is deeper in it
    // than its children.
    Gui gui;
    CanvasPanel panel;
    CanvasPanel inner;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel);
    Button button, nested;
    panel.addChild(&button, {0, 0});
    panel.addChild(&inner, {0, 0});
    inner.addChild(&nested, {0, 0});
    button.setFocusPolicy(FOCUS_KEYS);
    button.setFocus();

    EXPECT_FALSE(gui.keyPress(PlatformKey::KEY_A));
    EXPECT_TRUE(button.hasFocus());
    nested.setFocus();
    EXPECT_FALSE(pressKey(gui, INPUT_ACTION_DIALOG_DOWN));
    EXPECT_TRUE(nested.hasFocus());
}
