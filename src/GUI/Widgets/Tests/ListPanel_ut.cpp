#include <array>
#include <initializer_list>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Layer.h"
#include "GUI/Widgets/ListPanel.h"
#include "GUI/Widgets/Shortcut.h"

#include "Io/KeyboardActionMapping.h"

#include "Library/Signals/DeferredCalls.h"

class ListGui : public SignalEndpoint {
 public:
    explicit ListGui(int count) {
        // A list with the focus as the only widget.
        layer.root().addChild(&list.layoutBox(), 0, 0);
        layer.addWidget(&list);
        list.setSize({200, 200});
        list.setCount(count);
        list.setFocus();
        list.currentMovedByKey().connect(this, [this](InputAction arrow) { moves.push_back(arrow); });
        list.activated().connect(this, [this](int index) { activated.push_back(index); });
    }

    bool press(InputAction action, bool isAutoRepeat = false) {
        return gui.keyPress({.key = keyboardActionMapping->keyFor(action), .isAutoRepeat = isAutoRepeat});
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

    Gui gui;
    Layer layer{&gui};
    ListPanel list;
    std::vector<InputAction> moves;
    std::vector<int> activated;
};

UNIT_TEST(ListPanel, UpAndDown) {
    // Up and down should move the current item past the disabled ones and around the ends, and tell each move. A held
    // key should move it once and go on, unless the list lets the arrows repeat. The only item should take the keys
    // without a move.
    ListGui screen(5);
    screen.list.setItemEnabled(1, false);
    screen.list.setItemEnabled(4, false);

    EXPECT_EQ(screen.list.currentIndex(), 0);
    EXPECT_EQ(screen.indicesAfter({INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP}),
              std::vector({2, 3, 0, 3}));
    EXPECT_EQ(screen.moves, std::vector({INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP}));
    EXPECT_FALSE(screen.press(INPUT_ACTION_DIALOG_UP, true));
    EXPECT_EQ(screen.list.currentIndex(), 3);
    screen.list.setArrowsRepeat(true);
    EXPECT_TRUE(screen.press(INPUT_ACTION_DIALOG_UP, true));
    EXPECT_EQ(screen.list.currentIndex(), 2);
    screen.moves.clear();
    screen.list.setCount(1);
    EXPECT_TRUE(screen.press(INPUT_ACTION_DIALOG_DOWN));
    EXPECT_EQ(screen.list.currentIndex(), 0);
    EXPECT_TRUE(screen.moves.empty());
}

UNIT_TEST(ListPanel, WrapAround) {
    // In a list that doesn't wrap around, up on the first enabled item and down on the last one should take the key and
    // leave the current item, without a move.
    ListGui screen(5);
    screen.list.setItemEnabled(0, false);
    screen.list.setItemEnabled(4, false);
    screen.list.setCurrentIndex(2);
    screen.list.setWrapAround(false);

    EXPECT_EQ(screen.indicesAfter({INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_UP}),
              std::vector({3, 3, 2, 1, 1}));
    EXPECT_EQ(screen.moves, std::vector({INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_UP}));
    EXPECT_TRUE(screen.press(INPUT_ACTION_DIALOG_UP));
}

UNIT_TEST(ListPanel, LeftAndRight) {
    // Left and right should go to the same row of the columns beside, past a disabled item there, and go on where there's
    // no such item. Without columns they should go on.
    ListGui screen(8);
    EXPECT_FALSE(screen.press(INPUT_ACTION_DIALOG_RIGHT));
    screen.list.setColumnRows(3);
    std::vector<std::pair<bool, int>> steps;
    for (InputAction action : {INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_LEFT}) {
        bool taken = screen.press(action);
        steps.emplace_back(taken, screen.list.currentIndex());
    }
    EXPECT_EQ(steps, (std::vector<std::pair<bool, int>>({{false, 0}, {true, 3}, {true, 6}, {false, 6}, {true, 3}})));
    screen.list.setItemEnabled(4, false);
    screen.list.setCurrentIndex(1);
    EXPECT_EQ(screen.indicesAfter({INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_LEFT}), std::vector({7, 1}));
}

UNIT_TEST(ListPanel, DisabledCurrent) {
    // A list should have no current item while its current item is disabled, and the select key should do nothing then.
    // The item should be the current one again once it's enabled, unless the arrows, which start from it, picked another
    // one. Replaced items should all be enabled, with the first one current.
    ListGui screen(3);
    screen.list.setCurrentIndex(1);
    screen.list.setItemEnabled(1, false);
    EXPECT_EQ(screen.list.currentIndex(), -1);
    EXPECT_TRUE(screen.press(INPUT_ACTION_DIALOG_PRESS));
    EXPECT_TRUE(screen.activated.empty());
    screen.list.setItemEnabled(1, true);
    EXPECT_EQ(screen.list.currentIndex(), 1);

    for (auto [arrow, index] : {std::pair(INPUT_ACTION_DIALOG_UP, 0), std::pair(INPUT_ACTION_DIALOG_DOWN, 2)}) {
        screen.list.setCurrentIndex(1);
        screen.list.setItemEnabled(1, false);
        EXPECT_TRUE(screen.press(arrow));
        screen.list.setItemEnabled(1, true);
        EXPECT_EQ(screen.list.currentIndex(), index);
    }

    screen.list.setItemEnabled(0, false);
    screen.list.setCount(2);
    EXPECT_EQ(screen.list.currentIndex(), 0);
    screen.list.setCount(0);
    EXPECT_EQ(screen.list.currentIndex(), -1);
}

UNIT_TEST(ListPanel, Activate) {
    // The select key should activate the current item once, however long it's held and also when the arrows repeat, and
    // go on in a list that it doesn't activate in. In a list whose arrows activate, each of the four should activate the
    // item they leave current, also when it stays.
    ListGui screen(2);
    screen.list.setArrowsRepeat(true);
    screen.list.setCurrentIndex(1);
    EXPECT_TRUE(screen.press(INPUT_ACTION_DIALOG_PRESS));
    EXPECT_FALSE(screen.press(INPUT_ACTION_DIALOG_PRESS, true));
    screen.press(INPUT_ACTION_DIALOG_DOWN);
    EXPECT_EQ(std::exchange(screen.activated, {}), std::vector({1}));
    screen.list.setEnterActivates(false);
    EXPECT_FALSE(screen.press(INPUT_ACTION_DIALOG_PRESS));
    EXPECT_TRUE(screen.activated.empty());

    screen.list.setArrowsActivate(true);
    screen.moves.clear();
    for (InputAction arrow : {INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_LEFT})
        EXPECT_TRUE(screen.press(arrow));
    EXPECT_EQ(screen.activated, std::vector({1, 1, 0, 0}));
    EXPECT_EQ(screen.moves, std::vector({INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_UP}));
}

UNIT_TEST(ListPanel, Mouse) {
    // A left press on an item's button should make the item the current one, unless the list says otherwise. A right
    // press and the button's shortcut shouldn't. The mouse coming over a button should do it only in a list whose current
    // item follows the mouse. The mouse shouldn't pick a disabled item. None of it should count as a move or an activation
    // by the keys.
    ListGui screen(3);
    std::array<Button, 3> buttons;
    for (int i = 0; i < 3; i++) {
        buttons[i].setSize({20, 20});
        screen.list.addChild(&buttons[i], {0, 40 * i});
        screen.list.setItemButton(i, &buttons[i]);
    }
    screen.gui.layout({.size = {640, 480}});

    buttons[2].setActions({INPUT_ACTION_OPEN_QUESTS});

    std::vector<int> indices;
    for (auto [button, i] : {std::pair(BUTTON_LEFT, 1), std::pair(BUTTON_RIGHT, 2)}) {
        screen.gui.mousePress(button, buttons[i].rect().center());
        screen.gui.mouseRelease(button, buttons[i].rect().center());
        indices.push_back(screen.list.currentIndex());
    }
    EXPECT_TRUE(screen.press(INPUT_ACTION_OPEN_QUESTS));
    indices.push_back(screen.list.currentIndex());
    screen.gui.mouseMove(buttons[2].rect().center(), {});
    indices.push_back(screen.list.currentIndex());
    screen.list.setCurrentFollowsPress(false);
    screen.gui.mousePress(BUTTON_LEFT, buttons[2].rect().center());
    screen.gui.mouseRelease(BUTTON_LEFT, buttons[2].rect().center());
    indices.push_back(screen.list.currentIndex());
    screen.list.setCurrentFollowsMouse(true);
    screen.gui.mouseMove(buttons[0].rect().center(), {});
    indices.push_back(screen.list.currentIndex());
    screen.list.setCurrentFollowsPress(true);
    screen.list.setItemEnabled(1, false);
    screen.gui.mouseMove(buttons[1].rect().center(), {});
    screen.gui.mousePress(BUTTON_LEFT, buttons[1].rect().center());
    screen.gui.mouseRelease(BUTTON_LEFT, buttons[1].rect().center());
    indices.push_back(screen.list.currentIndex());

    EXPECT_EQ(indices, std::vector({1, 1, 1, 1, 1, 0, 0}));
    EXPECT_TRUE(screen.moves.empty());
    EXPECT_TRUE(screen.activated.empty());
}

UNIT_TEST(ListPanel, ItemButtons) {
    // A key that activates an item should click the item's button. The item at a point should be the one whose button is
    // on top there. A button should stand for no item once the items are replaced, and for its new item once it has one.
    ListGui screen(3);
    std::array<Button, 3> buttons;
    std::vector<int> clicks;
    for (int i = 0; i < 3; i++) {
        buttons[i].setSize({20, 20});
        buttons[i].clicked().connect(&screen, [&clicks, i] { clicks.push_back(i); });
        screen.list.addChild(&buttons[i], {0, 10 * i});
        screen.list.setItemButton(i, &buttons[i]);
    }
    screen.gui.layout({.size = {640, 480}});
    auto indicesAt = [&] {
        std::vector<int> result;
        for (int y : {5, 15, 25, 35, 45})
            result.push_back(screen.list.indexAt(screen.list.rect().topLeft() + Pointi(10, y)));
        return result;
    };

    screen.list.setCurrentIndex(1);
    screen.press(INPUT_ACTION_DIALOG_PRESS);
    deferredCalls().runAll();
    EXPECT_EQ(clicks, std::vector({1}));
    EXPECT_EQ(indicesAt(), std::vector({0, 1, 2, 2, -1}));

    screen.list.setCount(2);
    screen.list.setItemButton(0, &buttons[2]);
    screen.press(INPUT_ACTION_DIALOG_PRESS);
    deferredCalls().runAll();
    EXPECT_EQ(clicks, std::vector({1, 2}));
    EXPECT_EQ(indicesAt(), std::vector({-1, -1, 0, 0, -1}));
    screen.list.setCurrentIndex(1);
    screen.press(INPUT_ACTION_DIALOG_PRESS);
    deferredCalls().runAll();
    EXPECT_EQ(clicks, std::vector({1, 2}));
    for (auto [y, index] : {std::pair(5, 1), std::pair(35, 0)}) { // On the first button, which has no item, and on the last one.
        screen.gui.mousePress(BUTTON_LEFT, screen.list.rect().topLeft() + Pointi(10, y));
        screen.gui.mouseRelease(BUTTON_LEFT, screen.list.rect().topLeft() + Pointi(10, y));
        EXPECT_EQ(screen.list.currentIndex(), index);
    }
}

UNIT_TEST(ListPanel, ShortcutOverride) {
    // A key that the list has a use for should go to the list and not to a shortcut of the layer. Up and down are always
    // the list's, left and right only where there's a column to go to or where they activate, and the select key only
    // where it activates. A list without items or without the focus should leave all of them to the shortcuts.
    ListGui screen(4);
    Shortcut shortcut(&screen.layer);
    int activations = 0;
    shortcut.activated().connect(&screen, [&] { activations++; });
    auto wanted = [&] {
        std::vector<InputAction> result;
        for (InputAction action : {INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_RIGHT, INPUT_ACTION_DIALOG_PRESS, INPUT_ACTION_OPEN_QUESTS}) {
            shortcut.setActions({action});
            activations = 0;
            screen.press(action, true); // Held, so that the list stays as it is.
            if (activations == 0)
                result.push_back(action);
        }
        return result;
    };

    EXPECT_EQ(wanted(), std::vector({INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_PRESS}));
    screen.list.setColumnRows(2);
    screen.list.setEnterActivates(false);
    EXPECT_EQ(wanted(), std::vector({INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_RIGHT}));
    screen.list.setArrowsActivate(true);
    EXPECT_EQ(wanted(), std::vector({INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_RIGHT}));
    screen.list.setEnterActivates(true);
    screen.list.setCount(0);
    EXPECT_EQ(wanted(), std::vector<InputAction>());
    screen.list.setCount(4);
    screen.list.setVisible(false); // Gives up the focus.
    screen.list.setVisible(true);
    EXPECT_EQ(wanted(), std::vector<InputAction>());
}
