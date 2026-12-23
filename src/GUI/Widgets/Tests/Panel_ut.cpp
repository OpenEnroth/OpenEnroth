#include <array>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/WidgetWindow.h"

#include "Io/KeyboardActionMapping.h"

static bool pressKey(Gui &gui, InputAction action) {
    return gui.keyPress({.key = keyboardActionMapping->keyFor(action)});
}

UNIT_TEST(Panel, UpAndDown) {
    // Up and down should move the focus between the shown children that take it from the keys and take input, in the
    // order they were added, around the ends. A held one should move it once.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);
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
    EXPECT_FALSE(gui.keyPress({.key = keyboardActionMapping->keyFor(INPUT_ACTION_DIALOG_DOWN), .isAutoRepeat = true}));
    EXPECT_TRUE(third.hasFocus());
}

UNIT_TEST(Panel, LeftAndRight) {
    // Left and right should move the focus by the panel's step, and go past the panel when the step would go past an
    // end. The tree should tell each move of the focus, and only the moves.
    std::vector<std::pair<const Widget *, const Widget *>> changes;
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);
    std::array<Button, 5> buttons;
    for (Button &button : buttons) {
        panel.addChild(&button, {0, 0});
        button.setFocusPolicy(FOCUS_ARROWS);
    }
    panel.setFocusStep(2);
    gui.focusChanged().connect(&gui, [&](Widget *old, Widget *now) { changes.emplace_back(old, now); });
    buttons[0].setFocus();

    std::vector<const Widget *> focus;
    for (auto [action, moves] : {std::pair(INPUT_ACTION_DIALOG_RIGHT, true), std::pair(INPUT_ACTION_DIALOG_RIGHT, true),
                                 std::pair(INPUT_ACTION_DIALOG_RIGHT, false), std::pair(INPUT_ACTION_DIALOG_LEFT, true),
                                 std::pair(INPUT_ACTION_DIALOG_LEFT, true), std::pair(INPUT_ACTION_DIALOG_LEFT, false),
                                 std::pair(INPUT_ACTION_DIALOG_DOWN, true)}) {
        EXPECT_EQ(gui.shortcutOverride({.key = keyboardActionMapping->keyFor(action)}), moves);
        EXPECT_EQ(pressKey(gui, action), moves);
        focus.push_back(gui.focusWidget());
    }
    EXPECT_EQ(focus, std::vector<const Widget *>({&buttons[2], &buttons[4], &buttons[4], &buttons[2], &buttons[0], &buttons[0], &buttons[1]}));
    using Changes = std::vector<std::pair<const Widget *, const Widget *>>;
    EXPECT_EQ(changes, Changes({{nullptr, &buttons[0]}, {&buttons[0], &buttons[2]}, {&buttons[2], &buttons[4]}, {&buttons[4], &buttons[2]},
                                {&buttons[2], &buttons[0]}, {&buttons[0], &buttons[1]}}));
}

UNIT_TEST(Panel, OtherKeys) {
    // Keys other than the arrows should go past the panel, and so should the arrows while the focus is its only child
    // that takes it, or is deeper in the panel than its children.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    CanvasPanel inner;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);
    Button button, nested;
    panel.addChild(&button, {0, 0});
    panel.addChild(&inner, {0, 0});
    inner.addChild(&nested, {0, 0});
    button.setFocusPolicy(FOCUS_ARROWS);
    button.setFocus();

    EXPECT_FALSE(gui.keyPress({.key = PlatformKey::KEY_A}));
    EXPECT_FALSE(pressKey(gui, INPUT_ACTION_DIALOG_DOWN));
    EXPECT_FALSE(gui.shortcutOverride({.key = keyboardActionMapping->keyFor(INPUT_ACTION_DIALOG_DOWN)}));
    EXPECT_TRUE(button.hasFocus());
    nested.setFocus();
    EXPECT_FALSE(pressKey(gui, INPUT_ACTION_DIALOG_DOWN));
    EXPECT_TRUE(nested.hasFocus());
}

UNIT_TEST(Panel, MouseThrough) {
    // The mouse should stop at a panel's background, go through a transparent background to what's under the panel
    // while the panel's children take it, and go through a widget transparent for mouse events and the widgets in it.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    Button under;
    CanvasPanel panel;
    Button child;
    under.setSize({100, 100});
    panel.setSize({100, 100});
    child.setSize({20, 20});
    panel.addChild(&child, {0, 0});
    gui.root().addChild(&under.box(), 0, 0);
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&under, &window);
    gui.addWidget(&panel, &window);
    gui.layout({640, 480});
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
