#include <array>
#include <initializer_list>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/ListPanel.h"
#include "GUI/Widgets/Shortcut.h"
#include "GUI/Widgets/WidgetWindow.h"

#include "Io/KeyboardActionMapping.h"

#include "Library/Signals/DeferredCalls.h"

class ListGui : public Gui {
 public:
    explicit ListGui(int count) {
        // A list with the focus as the only widget.
        addWindow(&window);
        root().addChild(&list.layoutBox(), 0, 0);
        addWidget(&list, &window);
        list.setSize({200, 200});
        list.setCount(count);
        list.setFocus();
        list.currentMovedByKey().connect(this, [this](InputAction arrow) { moves.push_back(arrow); });
        list.activated().connect(this, [this](int index) { activated.push_back(index); });
    }

    bool press(InputAction action, bool isAutoRepeat = false) {
        return keyPress({.key = keyboardActionMapping->keyFor(action), .isAutoRepeat = isAutoRepeat});
    }

    std::vector<int> indicesAfter(std::initializer_list<InputAction> actions) {
        // Current item after each key.
        std::vector<int> result;
        for (InputAction action : actions) {
            press(action);
            result.push_back(list.currentIndex());
        }
        return result;
    }

    WidgetWindow window;
    ListPanel list;
    std::vector<InputAction> moves;
    std::vector<int> activated;
};

UNIT_TEST(ListPanel, UpAndDown) {
    // Up and down should move the current item past the disabled ones and around the ends, and tell each move. A held
    // key should move it once and go on, unless the list lets the arrows repeat. The only item should take the keys
    // without a move.
    ListGui gui(5);
    gui.list.setItemEnabled(1, false);
    gui.list.setItemEnabled(4, false);

    EXPECT_EQ(gui.list.currentIndex(), 0);
    EXPECT_EQ(gui.indicesAfter({INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP}),
              std::vector({2, 3, 0, 3}));
    EXPECT_EQ(gui.moves, std::vector({INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP}));
    EXPECT_FALSE(gui.press(INPUT_ACTION_DIALOG_UP, true));
    EXPECT_EQ(gui.list.currentIndex(), 3);
    gui.list.setArrowsRepeat(true);
    EXPECT_TRUE(gui.press(INPUT_ACTION_DIALOG_UP, true));
    EXPECT_EQ(gui.list.currentIndex(), 2);
    gui.moves.clear();
    gui.list.setCount(1);
    EXPECT_TRUE(gui.press(INPUT_ACTION_DIALOG_DOWN));
    EXPECT_EQ(gui.list.currentIndex(), 0);
    EXPECT_TRUE(gui.moves.empty());
}

UNIT_TEST(ListPanel, WrapAround) {
    // In a list that doesn't wrap around, up on the first enabled item and down on the last one should take the key and
    // leave the current item, without a move.
    ListGui gui(5);
    gui.list.setItemEnabled(0, false);
    gui.list.setItemEnabled(4, false);
    gui.list.setCurrentIndex(2);
    gui.list.setWrapAround(false);

    EXPECT_EQ(gui.indicesAfter({INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_UP}),
              std::vector({3, 3, 2, 1, 1}));
    EXPECT_EQ(gui.moves, std::vector({INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_UP}));
    EXPECT_TRUE(gui.press(INPUT_ACTION_DIALOG_UP));
}

UNIT_TEST(ListPanel, LeftAndRight) {
    // Left and right should go to the same row of the columns beside, past a disabled item there, and go on where there's
    // no such item. Without columns they should go on.
    ListGui gui(8);
    EXPECT_FALSE(gui.press(INPUT_ACTION_DIALOG_RIGHT));
    gui.list.setColumnRows(3);
    std::vector<std::pair<bool, int>> steps;
    for (InputAction action : {INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_LEFT}) {
        bool taken = gui.press(action);
        steps.emplace_back(taken, gui.list.currentIndex());
    }
    EXPECT_EQ(steps, (std::vector<std::pair<bool, int>>({{false, 0}, {true, 3}, {true, 6}, {false, 6}, {true, 3}})));
    gui.list.setItemEnabled(4, false);
    gui.list.setCurrentIndex(1);
    EXPECT_EQ(gui.indicesAfter({INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_LEFT}), std::vector({7, 1}));
}

UNIT_TEST(ListPanel, DisabledCurrent) {
    // A list should have no current item while its current item is disabled, and the select key should do nothing then.
    // The item should be the current one again once it's enabled, unless the arrows, which start from it, picked another
    // one. Replaced items should all be enabled, with the first one current.
    ListGui gui(3);
    gui.list.setCurrentIndex(1);
    gui.list.setItemEnabled(1, false);
    EXPECT_EQ(gui.list.currentIndex(), -1);
    EXPECT_TRUE(gui.press(INPUT_ACTION_DIALOG_PRESS));
    EXPECT_TRUE(gui.activated.empty());
    gui.list.setItemEnabled(1, true);
    EXPECT_EQ(gui.list.currentIndex(), 1);

    for (auto [arrow, index] : {std::pair(INPUT_ACTION_DIALOG_UP, 0), std::pair(INPUT_ACTION_DIALOG_DOWN, 2)}) {
        gui.list.setCurrentIndex(1);
        gui.list.setItemEnabled(1, false);
        EXPECT_TRUE(gui.press(arrow));
        gui.list.setItemEnabled(1, true);
        EXPECT_EQ(gui.list.currentIndex(), index);
    }

    gui.list.setItemEnabled(0, false);
    gui.list.setCount(2);
    EXPECT_EQ(gui.list.currentIndex(), 0);
    gui.list.setCount(0);
    EXPECT_EQ(gui.list.currentIndex(), -1);
}

UNIT_TEST(ListPanel, Activate) {
    // The select key should activate the current item once, however long it's held and also when the arrows repeat, and
    // go on in a list that it doesn't activate in. In a list whose arrows activate, each of the four should activate the
    // item they leave current, also when it stays.
    ListGui gui(2);
    gui.list.setArrowsRepeat(true);
    gui.list.setCurrentIndex(1);
    EXPECT_TRUE(gui.press(INPUT_ACTION_DIALOG_PRESS));
    EXPECT_FALSE(gui.press(INPUT_ACTION_DIALOG_PRESS, true));
    gui.press(INPUT_ACTION_DIALOG_DOWN);
    EXPECT_EQ(std::exchange(gui.activated, {}), std::vector({1}));
    gui.list.setEnterActivates(false);
    EXPECT_FALSE(gui.press(INPUT_ACTION_DIALOG_PRESS));
    EXPECT_TRUE(gui.activated.empty());

    gui.list.setArrowsActivate(true);
    gui.moves.clear();
    for (InputAction arrow : {INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_LEFT})
        EXPECT_TRUE(gui.press(arrow));
    EXPECT_EQ(gui.activated, std::vector({1, 1, 0, 0}));
    EXPECT_EQ(gui.moves, std::vector({INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP}));
}

UNIT_TEST(ListPanel, Mouse) {
    // A left press on an item's button should make the item the current one, unless the list says otherwise. A right
    // press and the button's shortcut shouldn't. The mouse coming over a button should do it only in a list whose current
    // item follows the mouse. The mouse shouldn't pick a disabled item. None of it should count as a move or an activation
    // by the keys.
    ListGui gui(3);
    std::array<Button, 3> buttons;
    for (int i = 0; i < 3; i++) {
        buttons[i].setSize({20, 20});
        gui.list.addChild(&buttons[i], {0, 40 * i});
        gui.list.setItemButton(i, &buttons[i]);
    }
    gui.layout({.size = {640, 480}});

    buttons[2].setActions({INPUT_ACTION_OPEN_QUESTS});

    std::vector<int> indices;
    for (auto [button, i] : {std::pair(BUTTON_LEFT, 1), std::pair(BUTTON_RIGHT, 2)}) {
        gui.mousePress(button, buttons[i].rect().center());
        gui.mouseRelease(button, buttons[i].rect().center());
        indices.push_back(gui.list.currentIndex());
    }
    EXPECT_TRUE(gui.press(INPUT_ACTION_OPEN_QUESTS));
    indices.push_back(gui.list.currentIndex());
    gui.mouseMove(buttons[2].rect().center(), {});
    indices.push_back(gui.list.currentIndex());
    gui.list.setCurrentFollowsPress(false);
    gui.mousePress(BUTTON_LEFT, buttons[2].rect().center());
    gui.mouseRelease(BUTTON_LEFT, buttons[2].rect().center());
    indices.push_back(gui.list.currentIndex());
    gui.list.setCurrentFollowsMouse(true);
    gui.mouseMove(buttons[0].rect().center(), {});
    indices.push_back(gui.list.currentIndex());
    gui.list.setCurrentFollowsPress(true);
    gui.list.setItemEnabled(1, false);
    gui.mouseMove(buttons[1].rect().center(), {});
    gui.mousePress(BUTTON_LEFT, buttons[1].rect().center());
    gui.mouseRelease(BUTTON_LEFT, buttons[1].rect().center());
    indices.push_back(gui.list.currentIndex());

    EXPECT_EQ(indices, std::vector({1, 1, 1, 1, 1, 0, 0}));
    EXPECT_TRUE(gui.moves.empty());
    EXPECT_TRUE(gui.activated.empty());
}

UNIT_TEST(ListPanel, ItemButtons) {
    // A key that activates an item should click the item's button. The item at a point should be the one whose button is
    // on top there. A button should stand for no item once the items are replaced, and for its new item once it has one.
    ListGui gui(3);
    std::array<Button, 3> buttons;
    std::vector<int> clicks;
    for (int i = 0; i < 3; i++) {
        buttons[i].setSize({20, 20});
        buttons[i].clicked().connect(&gui, [&clicks, i] { clicks.push_back(i); });
        gui.list.addChild(&buttons[i], {0, 10 * i});
        gui.list.setItemButton(i, &buttons[i]);
    }
    gui.layout({.size = {640, 480}});
    auto indicesAt = [&] {
        std::vector<int> result;
        for (int y : {5, 15, 25, 35, 45})
            result.push_back(gui.list.indexAt(gui.list.rect().topLeft() + Pointi(10, y)));
        return result;
    };

    gui.list.setCurrentIndex(1);
    gui.press(INPUT_ACTION_DIALOG_PRESS);
    deferredCalls().runAll();
    EXPECT_EQ(clicks, std::vector({1}));
    EXPECT_EQ(indicesAt(), std::vector({0, 1, 2, 2, -1}));

    gui.list.setCount(2);
    gui.list.setItemButton(0, &buttons[2]);
    gui.press(INPUT_ACTION_DIALOG_PRESS);
    deferredCalls().runAll();
    EXPECT_EQ(clicks, std::vector({1, 2}));
    EXPECT_EQ(indicesAt(), std::vector({-1, -1, 0, 0, -1}));
    gui.list.setCurrentIndex(1);
    gui.press(INPUT_ACTION_DIALOG_PRESS);
    deferredCalls().runAll();
    EXPECT_EQ(clicks, std::vector({1, 2}));
    for (auto [y, index] : {std::pair(5, 1), std::pair(35, 0)}) { // On the first button, which has no item, and on the last one.
        gui.mousePress(BUTTON_LEFT, gui.list.rect().topLeft() + Pointi(10, y));
        gui.mouseRelease(BUTTON_LEFT, gui.list.rect().topLeft() + Pointi(10, y));
        EXPECT_EQ(gui.list.currentIndex(), index);
    }
}

UNIT_TEST(ListPanel, ShortcutOverride) {
    // A key that the list has a use for should go to the list and not to a shortcut of the window. Up and down are always
    // the list's, left and right only where there's a column to go to or where they activate, and the select key only
    // where it activates. A list without items or without the focus should leave all of them to the shortcuts.
    ListGui gui(4);
    Shortcut shortcut(&gui.window);
    int activations = 0;
    shortcut.activated().connect(&gui, [&] { activations++; });
    auto wanted = [&] {
        std::vector<InputAction> result;
        for (InputAction action : {INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_PRESS, INPUT_ACTION_OPEN_QUESTS}) {
            shortcut.setActions({action});
            activations = 0;
            gui.press(action, true); // Held, so that the list stays as it is.
            if (activations == 0)
                result.push_back(action);
        }
        return result;
    };

    EXPECT_EQ(wanted(), std::vector({INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_PRESS}));
    gui.list.setColumnRows(2);
    gui.list.setEnterActivates(false);
    EXPECT_EQ(wanted(), std::vector({INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_RIGHT}));
    gui.list.setArrowsActivate(true);
    EXPECT_EQ(wanted(), std::vector({INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_RIGHT}));
    gui.list.setEnterActivates(true);
    gui.list.setCount(0);
    EXPECT_EQ(wanted(), std::vector<InputAction>());
    gui.list.setCount(4);
    gui.list.setVisible(false); // Gives up the focus.
    gui.list.setVisible(true);
    EXPECT_EQ(wanted(), std::vector<InputAction>());
}
