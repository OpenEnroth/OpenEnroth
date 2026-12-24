#include <initializer_list>
#include <string>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/LineEdit.h"
#include "GUI/Widgets/Shortcut.h"

#include "Io/KeyboardActionMapping.h"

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
    // The field should type letters, digits and spaces up to its length, and Backspace should delete the last character.
    LineEdit edit;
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
    Gui gui;
    LineEdit edit;
    gui.root()->addChild(&edit);
    edit.setDigitsOnly(true);
    edit.setFocus();
    Shortcut shortcut(gui.root());
    shortcut.setActions({INPUT_ACTION_QUICK_LOAD});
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
    EXPECT_FALSE(sendKey(&edit, EVENT_KEY_PRESS, PlatformKey::KEY_DOWN));
    EXPECT_TRUE(pressKey(&gui, keyboardActionMapping->keyFor(INPUT_ACTION_QUICK_LOAD)));
    EXPECT_EQ(log, "acs");
}
