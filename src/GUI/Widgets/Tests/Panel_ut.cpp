#include <array>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Gui.h"

#include "Io/KeyboardActionMapping.h"

static bool pressKey(Gui &gui, InputAction action) {
    return gui.keyPress({.key = keyboardActionMapping->keyFor(action)});
}

UNIT_TEST(Panel, UpAndDown) {
    // Up and down should move the focus between the shown children that take it from the keys and take input, in the
    // order they were added, around the ends.
    Gui gui;
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel);
    Button first, pressOnly, hidden, disabled, second, third;
    for (Button *button : {&first, &pressOnly, &hidden, &disabled, &second, &third})
        panel.addChild(button, {0, 0});
    for (Button *button : {&first, &hidden, &disabled, &second, &third})
        button->setFocusPolicy(FOCUS_ARROWS);
    pressOnly.setFocusPolicy(FOCUS_CLICK);
    hidden.setVisible(false);
    disabled.setEnabled(false);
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
    // an end. The tree should tell each move of the focus, and only the moves.
    std::vector<std::pair<const Widget *, const Widget *>> changes;
    Gui gui;
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel);
    std::array<Button, 5> buttons;
    for (Button &button : buttons) {
        panel.addChild(&button, {0, 0});
        button.setFocusPolicy(FOCUS_ARROWS);
    }
    panel.setFocusStep(2);
    gui.focusChanged().connect(&gui, [&](Widget *old, Widget *now) { changes.emplace_back(old, now); });
    buttons[0].setFocus();

    std::vector<const Widget *> focus;
    for (InputAction action : {INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_LEFT,
                               INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_DOWN}) {
        EXPECT_TRUE(pressKey(gui, action));
        focus.push_back(gui.focusWidget());
    }
    EXPECT_EQ(focus, std::vector<const Widget *>({&buttons[2], &buttons[4], &buttons[4], &buttons[2], &buttons[0], &buttons[0], &buttons[1]}));
    using Changes = std::vector<std::pair<const Widget *, const Widget *>>;
    EXPECT_EQ(changes, Changes({{nullptr, &buttons[0]}, {&buttons[0], &buttons[2]}, {&buttons[2], &buttons[4]}, {&buttons[4], &buttons[2]},
                                {&buttons[2], &buttons[0]}, {&buttons[0], &buttons[1]}}));
}

UNIT_TEST(Panel, OtherKeys) {
    // Keys other than the arrows should go past the panel, and so should a held arrow, and the arrows while the focus
    // is deeper in it than its children.
    Gui gui;
    CanvasPanel panel;
    CanvasPanel inner;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel);
    Button button, nested;
    panel.addChild(&button, {0, 0});
    panel.addChild(&inner, {0, 0});
    inner.addChild(&nested, {0, 0});
    button.setFocusPolicy(FOCUS_ARROWS);
    button.setFocus();

    EXPECT_FALSE(gui.keyPress({.key = PlatformKey::KEY_A}));
    EXPECT_FALSE(gui.keyPress({.key = keyboardActionMapping->keyFor(INPUT_ACTION_DIALOG_DOWN), .isAutoRepeat = true}));
    EXPECT_TRUE(button.hasFocus());
    nested.setFocus();
    EXPECT_FALSE(pressKey(gui, INPUT_ACTION_DIALOG_DOWN));
    EXPECT_TRUE(nested.hasFocus());
}
