#include <array>
#include <initializer_list>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/CanvasWidget.h"
#include "GUI/Widgets/ListEntryButton.h"
#include "GUI/Widgets/ListWidget.h"
#include "GUI/Widgets/Shortcut.h"

#include "GuiInput.h"

class ListGui : public SignalEndpoint {
 public:
    explicit ListGui(int count) {
        // A list with the focus as the only widget.
        gui.root()->addChild(&list);
        list.setFixedSize({200, 200});
        list.setCount(count);
        list.setFocus();
        list.currentIndexChanged().connect(this, [this] { changes.push_back(list.currentIndex()); });
        list.activated().connect(this, [this](int index) { activated.push_back(index); });
    }

    bool press(PlatformKey key) {
        return pressKey(&gui, key);
    }

    bool repeat(PlatformKey key) {
        // What the interface does while the key is held.
        return sendKey(&list, EVENT_KEY_PRESS, key, true);
    }

    std::vector<int> indicesAfter(std::initializer_list<PlatformKey> keys) {
        // Current entry after each key.
        std::vector<int> result;
        for (PlatformKey key : keys) {
            press(key);
            result.push_back(list.currentIndex());
        }
        return result;
    }

    TestGui gui;
    ListWidget list;
    std::vector<int> changes;
    std::vector<int> activated;
};

UNIT_TEST(ListWidget, UpAndDown) {
    // Up and down should move the current entry past the disabled ones and around the ends, and tell each change. A
    // held key should move it once, unless the list lets the arrows repeat. The only entry should take the keys without
    // a change.
    ListGui screen(5);
    screen.list.setEntryEnabled(1, false);
    screen.list.setEntryEnabled(4, false);

    EXPECT_EQ(screen.list.currentIndex(), 0);
    EXPECT_EQ(screen.indicesAfter({PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_UP}),
              std::vector({2, 3, 0, 3}));
    EXPECT_EQ(screen.changes, std::vector({2, 3, 0, 3}));
    EXPECT_TRUE(screen.repeat(PlatformKey::KEY_UP));
    EXPECT_EQ(screen.changes.size(), 4);
    EXPECT_EQ(screen.list.currentIndex(), 3);
    screen.list.setArrowsRepeat(true);
    EXPECT_TRUE(screen.repeat(PlatformKey::KEY_UP));
    EXPECT_EQ(screen.list.currentIndex(), 2);
    screen.list.setCount(1);
    screen.changes.clear();
    EXPECT_TRUE(screen.press(PlatformKey::KEY_DOWN));
    EXPECT_EQ(screen.list.currentIndex(), 0);
    EXPECT_TRUE(screen.changes.empty());
}

UNIT_TEST(ListWidget, WrapAround) {
    // In a list that doesn't wrap around, up on the first enabled entry and down on the last one should take the key
    // and leave the current entry, without a change.
    ListGui screen(5);
    screen.list.setEntryEnabled(0, false);
    screen.list.setEntryEnabled(4, false);
    screen.list.setCurrentIndex(2);
    screen.list.setWrapAround(false);
    screen.changes.clear();

    EXPECT_EQ(screen.indicesAfter({PlatformKey::KEY_DOWN, PlatformKey::KEY_DOWN, PlatformKey::KEY_UP, PlatformKey::KEY_UP, PlatformKey::KEY_UP}),
              std::vector({3, 3, 2, 1, 1}));
    EXPECT_EQ(screen.changes, std::vector({3, 2, 1}));
    EXPECT_TRUE(screen.press(PlatformKey::KEY_UP));
}

UNIT_TEST(ListWidget, LeftAndRight) {
    // Left and right should go to the same row of the columns beside, past a disabled entry there, and go on where
    // there's no such entry. Without columns they should go on.
    ListGui screen(8);
    EXPECT_FALSE(screen.press(PlatformKey::KEY_RIGHT));
    screen.list.setColumnRows(3);
    std::vector<std::pair<bool, int>> steps;
    for (PlatformKey key : {PlatformKey::KEY_LEFT, PlatformKey::KEY_RIGHT, PlatformKey::KEY_RIGHT, PlatformKey::KEY_RIGHT, PlatformKey::KEY_LEFT}) {
        bool taken = screen.press(key);
        steps.emplace_back(taken, screen.list.currentIndex());
    }
    EXPECT_EQ(steps, (std::vector<std::pair<bool, int>>({{false, 0}, {true, 3}, {true, 6}, {false, 6}, {true, 3}})));
    screen.list.setEntryEnabled(4, false);
    screen.list.setCurrentIndex(1);
    EXPECT_EQ(screen.indicesAfter({PlatformKey::KEY_RIGHT, PlatformKey::KEY_LEFT}), std::vector({7, 1}));
}

UNIT_TEST(ListWidget, DisabledCurrent) {
    // A list should have no current entry while its current entry is disabled, and the select key should do nothing
    // then. The entry should be the current one again once it's enabled, unless the arrows, which start from it, picked
    // another one. Replaced entries should all be enabled, with the first one current. All of that should be told.
    ListGui screen(3);
    screen.list.setCurrentIndex(1);
    screen.list.setEntryEnabled(1, false);
    EXPECT_EQ(screen.list.currentIndex(), -1);
    EXPECT_TRUE(screen.press(PlatformKey::KEY_RETURN));
    EXPECT_TRUE(screen.activated.empty());
    screen.list.setEntryEnabled(1, true);
    EXPECT_EQ(screen.list.currentIndex(), 1);
    EXPECT_EQ(screen.changes, std::vector({1, -1, 1}));

    for (auto [arrow, index] : {std::pair(PlatformKey::KEY_UP, 0), std::pair(PlatformKey::KEY_DOWN, 2)}) {
        screen.list.setCurrentIndex(1);
        screen.list.setEntryEnabled(1, false);
        EXPECT_TRUE(screen.press(arrow));
        screen.list.setEntryEnabled(1, true);
        EXPECT_EQ(screen.list.currentIndex(), index);
    }

    screen.list.setEntryEnabled(0, false);
    screen.changes.clear();
    screen.list.setCount(2);
    screen.list.setCount(0);
    EXPECT_EQ(screen.changes, std::vector({0, -1}));
}

UNIT_TEST(ListWidget, Activate) {
    // The select key should activate the current entry once, however long it's held and also when the arrows repeat,
    // and not be used by a list that it doesn't activate in.
    ListGui screen(2);
    screen.list.setArrowsRepeat(true);
    screen.list.setCurrentIndex(1);
    EXPECT_TRUE(screen.press(PlatformKey::KEY_RETURN));
    EXPECT_TRUE(screen.repeat(PlatformKey::KEY_RETURN));
    screen.press(PlatformKey::KEY_DOWN);
    EXPECT_EQ(std::exchange(screen.activated, {}), std::vector({1}));
    screen.list.setEnterActivates(false);
    EXPECT_FALSE(screen.press(PlatformKey::KEY_RETURN));
    EXPECT_TRUE(screen.activated.empty());
}

UNIT_TEST(ListWidget, NoCurrentEntry) {
    // A list without a current entry should activate nothing, and an arrow should bring it to its first or last enabled
    // entry.
    ListGui screen(4);
    screen.list.setEntryEnabled(0, false);
    screen.list.setColumnRows(2);
    std::vector<int> indices;
    for (PlatformKey arrow : {PlatformKey::KEY_DOWN, PlatformKey::KEY_UP, PlatformKey::KEY_RIGHT, PlatformKey::KEY_LEFT}) {
        screen.list.setCurrentIndex(-1);
        indices.push_back(screen.list.currentIndex());
        EXPECT_TRUE(screen.press(PlatformKey::KEY_RETURN));
        EXPECT_TRUE(screen.press(arrow));
        indices.push_back(screen.list.currentIndex());
    }

    EXPECT_EQ(indices, std::vector({-1, 1, -1, 3, -1, 1, -1, 3}));
    EXPECT_TRUE(screen.activated.empty());
}

UNIT_TEST(ListWidget, Mouse) {
    // A left press on an entry's button should make the entry the current one, unless the list follows the mouse, which
    // does it when it comes over the button, or nothing. A right press and the button's shortcut shouldn't. The mouse
    // shouldn't pick a disabled entry, and none of it should count as an activation by the keys.
    ListGui screen(3);
    std::array<ListEntryButton, 3> buttons;
    for (int i = 0; i < 3; i++) {
        buttons[i].setFixedSize({20, 20});
        screen.list.addChild(&buttons[i], i, 0);
        screen.list.setEntryButton(i, &buttons[i]);
    }
    screen.gui.layoutIfDirty();

    buttons[2].setActions({PlatformKey::KEY_Q});

    std::vector<int> indices;
    for (auto [button, i] : {std::pair(BUTTON_LEFT, 1), std::pair(BUTTON_RIGHT, 2)}) {
        click(&screen.gui, button, buttons[i].rect().center());
        indices.push_back(screen.list.currentIndex());
    }
    EXPECT_TRUE(screen.press(PlatformKey::KEY_Q));
    indices.push_back(screen.list.currentIndex());
    sendMouse(&screen.gui, EVENT_MOUSE_MOVE, BUTTON_NONE, buttons[2].rect().center());
    indices.push_back(screen.list.currentIndex());
    screen.list.setFollowMode(LIST_FOLLOWS_NOTHING);
    click(&screen.gui, BUTTON_LEFT, buttons[2].rect().center());
    indices.push_back(screen.list.currentIndex());
    screen.list.setFollowMode(LIST_FOLLOWS_MOUSE);
    sendMouse(&screen.gui, EVENT_MOUSE_MOVE, BUTTON_NONE, buttons[0].rect().center());
    indices.push_back(screen.list.currentIndex());
    screen.list.setEntryEnabled(1, false);
    sendMouse(&screen.gui, EVENT_MOUSE_MOVE, BUTTON_NONE, buttons[1].rect().center());
    indices.push_back(screen.list.currentIndex());
    screen.list.setFollowMode(LIST_FOLLOWS_PRESS);
    click(&screen.gui, BUTTON_LEFT, buttons[1].rect().center());
    sendMouse(&screen.gui, EVENT_MOUSE_MOVE, BUTTON_NONE, buttons[2].rect().center());
    indices.push_back(screen.list.currentIndex());

    EXPECT_EQ(indices, std::vector({1, 1, 1, 1, 1, 0, 0, 0}));
    EXPECT_TRUE(screen.activated.empty());
}

UNIT_TEST(ListWidget, MouseOutOfTree) {
    // A list that follows the mouse should keep its entry when it's taken out of the interface under the mouse.
    ListGui screen(2);
    std::array<ListEntryButton, 2> buttons;
    for (int i = 0; i < 2; i++) {
        buttons[i].setFixedSize({20, 20});
        screen.list.addChild(&buttons[i], i, 0);
        screen.list.setEntryButton(i, &buttons[i]);
    }
    screen.list.setFollowMode(LIST_FOLLOWS_MOUSE);
    screen.gui.layoutIfDirty();

    sendMouse(&screen.gui, EVENT_MOUSE_MOVE, BUTTON_NONE, buttons[1].rect().center());
    screen.gui.root()->removeChild(&screen.list);
    EXPECT_EQ(screen.list.currentIndex(), 1);
}

UNIT_TEST(ListWidget, EntryButtons) {
    // A key that activates an entry should click the entry's button. The entry at a point should be the one whose
    // button is on top there. A button should stand for no entry once the entries are replaced, and for its new entry
    // once it has one.
    ListGui screen(3);
    CanvasWidget canvas;
    canvas.setFixedSize({20, 40});
    screen.list.addChild(&canvas, 0, 0);
    std::array<ListEntryButton, 3> buttons;
    std::vector<int> clicks;
    for (int i = 0; i < 3; i++) {
        buttons[i].setFixedSize({20, 20});
        buttons[i].clicked().connect(&screen, [&clicks, i] { clicks.push_back(i); });
        canvas.addChild(&buttons[i], {0, 10 * i});
        screen.list.setEntryButton(i, &buttons[i]);
    }
    screen.gui.layoutIfDirty();
    auto indicesAt = [&] {
        std::vector<int> result;
        for (int y : {5, 15, 25, 35, 45})
            result.push_back(screen.list.indexAt(screen.list.rect().topLeft() + Pointi(10, y)));
        return result;
    };

    screen.list.setCurrentIndex(1);
    screen.press(PlatformKey::KEY_RETURN);
    EXPECT_EQ(clicks, std::vector({1}));
    EXPECT_EQ(indicesAt(), std::vector({0, 1, 2, 2, -1}));

    screen.list.setCount(2);
    screen.list.setEntryButton(0, &buttons[2]);
    screen.press(PlatformKey::KEY_RETURN);
    EXPECT_EQ(clicks, std::vector({1, 2}));
    EXPECT_EQ(indicesAt(), std::vector({-1, -1, 0, 0, -1}));
    screen.list.setCurrentIndex(1);
    screen.press(PlatformKey::KEY_RETURN);
    EXPECT_EQ(clicks, std::vector({1, 2}));
    for (auto [y, index] : {std::pair(5, 1), std::pair(35, 0)}) { // On the first button, which has no entry, and on the last one.
        click(&screen.gui, BUTTON_LEFT, screen.list.rect().topLeft() + Pointi(10, y));
        EXPECT_EQ(screen.list.currentIndex(), index);
    }
}

UNIT_TEST(ListWidget, UsedKeys) {
    // A key that the list has a use for should go to the list and not to a shortcut. Up and down are always the list's,
    // left and right only where there's a column to go to or where they activate, and the select key only where it
    // activates. A list without entries or without the focus should leave all of them to the shortcuts.
    ListGui screen(4);
    Shortcut shortcut(screen.gui.root());
    int activations = 0;
    shortcut.activated().connect(&screen, [&] { activations++; });
    auto wanted = [&] {
        std::vector<PlatformKey> result;
        for (PlatformKey key : {PlatformKey::KEY_UP, PlatformKey::KEY_DOWN, PlatformKey::KEY_LEFT, PlatformKey::KEY_RIGHT, PlatformKey::KEY_RETURN, PlatformKey::KEY_Q}) {
            shortcut.setActions({key});
            activations = 0;
            if (screen.list.count() > 0)
                screen.list.setCurrentIndex(0);
            screen.press(key);
            if (activations == 0)
                result.push_back(key);
        }
        return result;
    };

    EXPECT_EQ(wanted(), std::vector({PlatformKey::KEY_UP, PlatformKey::KEY_DOWN, PlatformKey::KEY_RETURN}));
    screen.list.setColumnRows(2);
    screen.list.setEnterActivates(false);
    EXPECT_EQ(wanted(), std::vector({PlatformKey::KEY_UP, PlatformKey::KEY_DOWN, PlatformKey::KEY_RIGHT}));
    screen.list.setEnterActivates(true);
    screen.list.setCount(0);
    EXPECT_EQ(wanted(), std::vector<PlatformKey>());
    screen.list.setCount(4);
    Widget other;
    screen.gui.root()->addChild(&other);
    other.setFocus();
    EXPECT_EQ(wanted(), std::vector<PlatformKey>());
}
