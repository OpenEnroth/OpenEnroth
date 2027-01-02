#include <functional>
#include <initializer_list>
#include <memory>
#include <string>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Toolkit/Gui.h"
#include "GUI/Toolkit/LineEdit.h"
#include "GUI/Toolkit/Shortcut.h"

#include "GuiInput.h"

static std::string typedText(LineEdit *edit, std::initializer_list<PlatformKey> keys, PlatformModifiers mods = {}) {
    // What the field holds after the keys.
    edit->setText("");
    for (PlatformKey key : keys) {
        PlatformKeyEvent event;
        event.type = EVENT_KEY_PRESS;
        event.key = key;
        event.mods = mods;
        edit->event(&event);
    }
    return edit->text();
}

UNIT_TEST(LineEdit, Typing) {
    // The field should type letters, digits and spaces up to its length, and Backspace should delete the last
    // character.
    TestGui gui;
    LineEdit edit;
    gui.root()->addChild(&edit);
    edit.setMaxLength(4);

    EXPECT_EQ(typedText(&edit, {PlatformKey::KEY_A, PlatformKey::KEY_SPACE, PlatformKey::KEY_DIGIT_1}), "a 1");
    EXPECT_EQ(typedText(&edit, {PlatformKey::KEY_A, PlatformKey::KEY_DIGIT_1}, MOD_SHIFT), "A1");
    EXPECT_EQ(typedText(&edit, {PlatformKey::KEY_NUMPAD_7}), "");
    EXPECT_EQ(typedText(&edit, {PlatformKey::KEY_NUMPAD_7}, MOD_NUM), "7");
    EXPECT_EQ(typedText(&edit, {PlatformKey::KEY_A, PlatformKey::KEY_B, PlatformKey::KEY_C, PlatformKey::KEY_D, PlatformKey::KEY_E}), "abcd");
    EXPECT_EQ(typedText(&edit, {PlatformKey::KEY_BACKSPACE, PlatformKey::KEY_A, PlatformKey::KEY_B, PlatformKey::KEY_BACKSPACE}), "a");
    edit.setDigitsOnly(true);
    EXPECT_EQ(typedText(&edit, {PlatformKey::KEY_A, PlatformKey::KEY_DIGIT_5, PlatformKey::KEY_SPACE, PlatformKey::KEY_DIGIT_0}), "50");
}

UNIT_TEST(LineEdit, UsedKeys) {
    // The field should take the keys of characters, also of those it can't hold, Backspace, Enter and Escape, and leave
    // the others to the shortcuts. Enter and Escape should end the edit once, however long they're held.
    TestGui gui;
    LineEdit edit;
    gui.root()->addChild(&edit);
    edit.setDigitsOnly(true);
    edit.setFocus();
    Shortcut shortcut(gui.root());
    shortcut.setActions({PlatformKey::KEY_F11, PlatformKey::KEY_ADD, PlatformKey::KEY_TILDE});
    std::string log;
    edit.accepted().connect(&gui, [&] { log += 'a'; });
    edit.cancelled().connect(&gui, [&] { log += 'c'; });
    shortcut.activated().connect(&gui, [&] { log += 's'; });

    for (PlatformKey key : {PlatformKey::KEY_X, PlatformKey::KEY_DIGIT_1, PlatformKey::KEY_BACKSPACE, PlatformKey::KEY_RETURN, PlatformKey::KEY_ESCAPE})
        EXPECT_TRUE(sendKey(&edit, EVENT_KEY_PRESS, key));
    EXPECT_EQ(log, "ac");
    for (PlatformKey key : {PlatformKey::KEY_RETURN, PlatformKey::KEY_ESCAPE})
        EXPECT_TRUE(sendKey(&edit, EVENT_KEY_PRESS, key, true));
    EXPECT_EQ(log, "ac");
    for (PlatformKey key : {PlatformKey::KEY_ADD, PlatformKey::KEY_SUBTRACT, PlatformKey::KEY_PERIOD, PlatformKey::KEY_TILDE})
        EXPECT_TRUE(pressKey(&gui, key));
    EXPECT_EQ(edit.text(), "");
    EXPECT_EQ(log, "ac");
    EXPECT_FALSE(sendKey(&edit, EVENT_KEY_PRESS, PlatformKey::KEY_DOWN));
    EXPECT_TRUE(pressKey(&gui, PlatformKey::KEY_F11));
    EXPECT_EQ(log, "acs");
}

UNIT_TEST(LineEdit, NavigationKeys) {
    // A key that selects or cancels should end the edit, once, unless it types a character.
    TestGui gui;
    LineEdit edit;
    Widget list;
    gui.root()->addChild(&edit);
    gui.root()->addChild(&list);
    std::string log;
    edit.accepted().connect(&gui, [&] { log += 'a'; });
    edit.cancelled().connect(&gui, [&] { log += 'c'; list.setFocus(); });
    edit.startEdit("a");

    for (PlatformKey key : {PlatformKey::KEY_C, PlatformKey::KEY_S})
        EXPECT_TRUE(pressKey(&gui, key));
    EXPECT_EQ(edit.text(), "acs");
    EXPECT_EQ(log, "");
    EXPECT_TRUE(pressKey(&gui, PlatformKey::KEY_GAMEPAD_A));
    EXPECT_EQ(log, "a");
    EXPECT_TRUE(pressKey(&gui, PlatformKey::KEY_GAMEPAD_B));
    EXPECT_EQ(log, "ac");
}

UNIT_TEST(LineEdit, FocusLoss) {
    // An edit should be cancelled once when the focus goes elsewhere while the field is shown, by another widget that
    // takes it or a page over the field, but not when the field is hidden.
    TestGui gui;
    LineEdit edit;
    Widget list, page;
    gui.root()->addChild(&edit);
    gui.root()->addChild(&list);
    gui.root()->addChild(&page);
    page.setVisible(false);
    gui.root()->setModal(&page, true);
    int cancels = 0;
    edit.cancelled().connect(&gui, [&] { cancels++; });
    auto cancelsAfter = [&](const std::function<void()> &call) {
        cancels = 0;
        edit.startEdit("");
        call();
        return cancels;
    };

    EXPECT_EQ(cancelsAfter([&] { list.setFocus(); page.setVisible(true); }), 1);
    page.setVisible(false);
    EXPECT_EQ(cancelsAfter([&] { page.setVisible(true); }), 1);
    page.setVisible(false);
    EXPECT_EQ(cancelsAfter([&] { edit.setVisible(false); }), 0);
    EXPECT_EQ(cancelsAfter([&] { gui.root()->removeChild(&edit); }), 0);
}

UNIT_TEST(LineEdit, StartAfterFocusLoss) {
    // An edit that starts right after the widget with the focus is gone should go on, also in a field that was hidden.
    TestGui gui;
    LineEdit edit;
    gui.root()->addChild(&edit);
    edit.setVisible(false);
    std::unique_ptr<Widget> list = std::make_unique<Widget>();
    gui.root()->addChild(list.get());
    list->setFocus();
    int cancels = 0;
    edit.cancelled().connect(&gui, [&] { cancels++; });

    list.reset();
    edit.startEdit("");
    EXPECT_EQ(cancels, 0);
    EXPECT_TRUE(edit.isFocused());
}
