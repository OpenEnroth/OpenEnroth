#include <algorithm>
#include <array>
#include <initializer_list>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Shortcut.h"
#include "GUI/Widgets/Widget.h"
#include "GUI/Widgets/WidgetWindow.h"

#include "Io/KeyboardActionMapping.h"

#include "Library/Signals/DeferredCalls.h"

class KeyRecorder : public Widget {
 public:
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override {
        keys.push_back(event.key);
        return takesKeys;
    }

    bool takesKeys = false;
    std::vector<PlatformKey> keys;
};

class PanelKeyRecorder : public CanvasPanel {
 public:
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override {
        keys.push_back(event.key);
        return takesKeys;
    }

    bool takesKeys = false;
    std::vector<PlatformKey> keys;
};

UNIT_TEST(Gui, KeyPress) {
    // A key should go to the focus widget and then to the panels above it until one takes it, and nowhere without a
    // focus widget.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    PanelKeyRecorder outer;
    PanelKeyRecorder inner;
    KeyRecorder child;
    gui.root().addChild(&outer.layoutBox(), 0, 0);
    gui.addWidget(&outer, &window);
    outer.addChild(&inner, {0, 0});
    inner.addChild(&child, {0, 0});

    EXPECT_FALSE(gui.keyPress({.key = PlatformKey::KEY_A}));
    EXPECT_TRUE(child.keys.empty());

    child.setFocus();
    EXPECT_FALSE(gui.keyPress({.key = PlatformKey::KEY_B}));
    inner.takesKeys = true;
    EXPECT_TRUE(gui.keyPress({.key = PlatformKey::KEY_C}));

    using Keys = std::vector<PlatformKey>;
    EXPECT_EQ(child.keys, Keys({PlatformKey::KEY_B, PlatformKey::KEY_C}));
    EXPECT_EQ(inner.keys, Keys({PlatformKey::KEY_B, PlatformKey::KEY_C}));
    EXPECT_EQ(outer.keys, Keys({PlatformKey::KEY_B}));
}

UNIT_TEST(Gui, AutoDefault) {
    // The dialog select key should click the focus button, unless the key is held or the button is told not to, and
    // then go past it.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);
    Button button;
    panel.addChild(&button, {0, 0});
    button.setFocus();
    int clicks = 0;
    button.clicked().connect(&gui, [&] { clicks++; });
    PlatformKey select = keyboardActionMapping->keyFor(INPUT_ACTION_DIALOG_PRESS);

    EXPECT_TRUE(gui.keyPress({.key = select}));
    EXPECT_FALSE(gui.keyPress({.key = select, .isAutoRepeat = true}));
    button.setAutoDefault(false);
    EXPECT_FALSE(gui.keyPress({.key = select}));
    deferredCalls().runAll();
    EXPECT_EQ(clicks, 1);
}

UNIT_TEST(Gui, ShortcutOverride) {
    // The focus button should want the dialog select key before the shortcuts see it, unless it doesn't click for it,
    // and its panel should want the arrow keys, unless the focus came by a click to a widget that the arrows don't
    // leave. Other keys, and all of these without a focus widget, should go to the shortcuts.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);
    panel.setFocusStep(1);
    Button first, button, last, clickOnly;
    for (Button *child : {&first, &button, &last, &clickOnly}) {
        child->setFocusPolicy(child == &clickOnly ? FOCUS_CLICK : FOCUS_ARROWS);
        panel.addChild(child, {0, 0});
    }
    std::initializer_list<InputAction> arrows = {INPUT_ACTION_DIALOG_UP, INPUT_ACTION_DIALOG_DOWN, INPUT_ACTION_DIALOG_LEFT, INPUT_ACTION_DIALOG_RIGHT};
    auto wants = [&](InputAction action) { return gui.shortcutOverride({.key = keyboardActionMapping->keyFor(action)}); };

    EXPECT_FALSE(wants(INPUT_ACTION_DIALOG_PRESS));
    EXPECT_TRUE(std::ranges::none_of(arrows, wants));
    button.setFocus();
    EXPECT_TRUE(wants(INPUT_ACTION_DIALOG_PRESS));
    EXPECT_TRUE(std::ranges::all_of(arrows, wants));
    EXPECT_FALSE(wants(INPUT_ACTION_OPEN_QUESTS));
    button.setAutoDefault(false);
    EXPECT_FALSE(wants(INPUT_ACTION_DIALOG_PRESS));
    clickOnly.setFocus();
    EXPECT_TRUE(wants(INPUT_ACTION_DIALOG_PRESS));
    EXPECT_TRUE(std::ranges::none_of(arrows, wants));
}

UNIT_TEST(Gui, FocusLifetime) {
    // The focus should go away with its widget, with a panel above it that leaves the tree, leaves its panel or is
    // destroyed, on `clearFocus()`, and when the widget or a panel above it stops taking input. A widget that takes no
    // input shouldn't take the focus.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);

    {
        KeyRecorder child;
        panel.addChild(&child, {0, 0});
        child.setFocus();
        EXPECT_EQ(gui.focusWidget(), &child);
        EXPECT_TRUE(child.hasFocus());
    }
    EXPECT_EQ(gui.focusWidget(), nullptr);

    KeyRecorder first;
    KeyRecorder second;
    panel.addChild(&first, {0, 0});
    panel.addChild(&second, {0, 0});
    first.setFocus();
    second.clearFocus();
    EXPECT_TRUE(first.hasFocus());
    first.clearFocus();
    EXPECT_EQ(gui.focusWidget(), nullptr);

    first.setFocus();
    first.setEnabled(false);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    first.setFocus();
    EXPECT_EQ(gui.focusWidget(), nullptr);
    first.setEnabled(true);

    CanvasPanel inner;
    KeyRecorder nested;
    panel.addChild(&inner, {0, 0});
    inner.addChild(&nested, {0, 0});
    nested.setFocus();
    inner.setEnabled(false);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    inner.setEnabled(true);
    nested.setFocus();
    panel.removeChild(&inner);
    EXPECT_EQ(gui.focusWidget(), nullptr);

    KeyRecorder orphan;
    {
        CanvasPanel destroyed;
        panel.addChild(&destroyed, {0, 0});
        destroyed.addChild(&orphan, {0, 0});
        orphan.setFocus();
        EXPECT_TRUE(orphan.hasFocus());
    }
    EXPECT_EQ(gui.focusWidget(), nullptr);

    second.setFocus();
    gui.removeWidget(&panel);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    EXPECT_FALSE(second.hasFocus());
}

UNIT_TEST(Gui, FocusScopes) {
    // Each window should keep its focus widget, the keys should go to the active window's, and a window that is active
    // again should have its focus widget back. A window's focus widget that leaves the tree should go. The tree should
    // tell each change of the active window's focus widget, also when another window becomes the active one, and
    // nothing of the windows under it.
    std::vector<std::pair<const Widget *, const Widget *>> changes;
    Gui gui;
    WidgetWindow house;
    WidgetWindow menu;
    CanvasPanel conversation;
    CanvasPanel menuPanel;
    menu.setVisible(false);
    gui.addWindow(&house);
    gui.addWindow(&menu);
    gui.root().addChild(&conversation.layoutBox(), 0, 0);
    gui.root().addChild(&menuPanel.layoutBox(), 0, 0);
    gui.addWidget(&conversation, &house);
    gui.addWidget(&menuPanel, &menu);
    KeyRecorder topic;
    KeyRecorder menuButton;
    topic.takesKeys = true;
    menuButton.takesKeys = true;
    conversation.addChild(&topic, {0, 0});
    menuPanel.addChild(&menuButton, {0, 0});
    gui.focusChanged().connect(&gui, [&](Widget *old, Widget *now) { changes.emplace_back(old, now); });

    topic.setFocus();
    menu.setVisible(true);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    menuButton.setFocus();
    EXPECT_EQ(gui.focusWidget(), &menuButton);
    EXPECT_FALSE(topic.hasFocus());
    EXPECT_TRUE(gui.keyPress({.key = PlatformKey::KEY_A}));
    menu.setVisible(false);
    EXPECT_EQ(gui.focusWidget(), &topic);
    EXPECT_TRUE(gui.keyPress({.key = PlatformKey::KEY_B}));
    menuButton.clearFocus();
    menuButton.setFocus();
    gui.removeWidget(&menuPanel);

    using Keys = std::vector<PlatformKey>;
    EXPECT_EQ(menuButton.keys, Keys({PlatformKey::KEY_A}));
    EXPECT_EQ(topic.keys, Keys({PlatformKey::KEY_B}));
    EXPECT_EQ(menu.focusWidget(), nullptr);
    EXPECT_EQ(gui.focusWidget(), &topic);
    using Changes = std::vector<std::pair<const Widget *, const Widget *>>;
    EXPECT_EQ(changes, Changes({{nullptr, &topic}, {&topic, nullptr}, {nullptr, &menuButton}, {&menuButton, &topic}}));
}

UNIT_TEST(Gui, FocusLeavesTree) {
    // The tree should tell when its focus widget leaves its panel and when it's destroyed.
    std::vector<std::pair<const Widget *, const Widget *>> changes;
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);
    gui.focusChanged().connect(&gui, [&](Widget *old, Widget *now) { changes.emplace_back(old, now); });

    KeyRecorder removed;
    panel.addChild(&removed, {0, 0});
    removed.setFocus();
    panel.removeChild(&removed);
    const Widget *destroyedAddress = nullptr;
    {
        KeyRecorder destroyed;
        gui.addWidget(&destroyed, &window);
        destroyed.setFocus();
        destroyedAddress = &destroyed;
    }

    using Changes = std::vector<std::pair<const Widget *, const Widget *>>;
    EXPECT_EQ(changes, Changes({{nullptr, &removed}, {&removed, nullptr}, {nullptr, destroyedAddress}, {destroyedAddress, nullptr}}));
}

UNIT_TEST(Gui, ClickFocus) {
    // A press should give the focus to the widget under it if it takes the focus from a click, or else to the first
    // panel above that widget that does, and not to a widget under the one drawn there. A press on a widget that takes
    // the focus only from the keys shouldn't move it.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    CanvasPanel list;
    panel.setSize({200, 50});
    list.setSize({20, 20});
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);

    Button first, covered, keysOnly, pressOnly, row, cover;
    for (Button *button : {&first, &covered, &keysOnly, &pressOnly, &row, &cover})
        button->setSize({20, 20});
    panel.addChild(&first, {0, 0});
    panel.addChild(&covered, {40, 0});
    panel.addChild(&keysOnly, {80, 0});
    panel.addChild(&pressOnly, {120, 0});
    panel.addChild(&list, {160, 0});
    list.addChild(&row, {0, 0});
    panel.addChild(&cover, {40, 0});
    for (Widget *widget : std::initializer_list<Widget *>{&first, &covered, &list})
        widget->setFocusPolicy(FOCUS_STRONG);
    keysOnly.setFocusPolicy(FOCUS_ARROWS);
    pressOnly.setFocusPolicy(FOCUS_CLICK);
    gui.layout({640, 480});
    auto at = [&](int x) { return panel.rect().topLeft() + Pointi(x + 10, 10); };

    std::vector<const Widget *> focus;
    for (int x : {0, 40, 80, 120, 160}) {
        gui.mousePress(BUTTON_LEFT, at(x));
        gui.mouseRelease(BUTTON_LEFT, at(x));
        focus.push_back(gui.focusWidget());
    }
    EXPECT_EQ(focus, std::vector<const Widget *>({&first, &first, &first, &pressOnly, &list}));
}

UNIT_TEST(Gui, Hover) {
    // The mouse coming over a button should tell the button once, however long the mouse stays there, and shouldn't
    // move the focus.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    panel.setSize({200, 50});
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);
    Button first, second;
    for (Button *button : {&first, &second}) {
        button->setSize({20, 20});
        button->setFocusPolicy(FOCUS_STRONG);
    }
    panel.addChild(&first, {0, 0});
    panel.addChild(&second, {40, 0});
    gui.layout({640, 480});
    auto at = [&](int x) { return panel.rect().topLeft() + Pointi(x + 10, 10); };
    int firstHovers = 0;
    first.hovered().connect(&gui, [&] { firstHovers++; });
    second.setFocus();

    for (int x : {0, 0, 40, 0, 0})
        gui.mouseMove(at(x), {});

    EXPECT_EQ(firstHovers, 2);
    EXPECT_TRUE(second.hasFocus());
}

UNIT_TEST(Gui, WindowOrder) {
    // The mouse should go to the topmost shown window's widget, also where a window under it put a widget on the tree
    // after the window over it was added.
    Gui gui;
    WidgetWindow bottom;
    WidgetWindow top;
    gui.addWindow(&bottom);
    gui.addWindow(&top);
    Button over, under;
    for (Button *button : {&over, &under}) {
        button->setSize({20, 20});
        gui.root().addChild(&button->box(), 0, 0);
    }
    gui.addWidget(&over, &top);
    gui.addWidget(&under, &bottom);
    gui.layout({640, 480});

    EXPECT_EQ(gui.widgetAt({5, 5}), &over);
    top.setVisible(false);
    EXPECT_EQ(gui.widgetAt({5, 5}), &under);
}

UNIT_TEST(Gui, BlockedInput) {
    // A window should lose the mouse under a shown window with widgets on the tree, unless that window is a part of the
    // window under it, and its shortcuts under a shown modal window. A hidden window takes nothing from the windows
    // under it.
    class PartWindow : public WidgetWindow {
     public:
        virtual bool belongsToWindowBelow() const override {
            return true;
        }
    };
    class ModalWindow : public WidgetWindow {
     public:
        ModalWindow() {
            setModal(true);
        }
    };
    Gui gui;
    WidgetWindow screen;
    WidgetWindow house;
    PartWindow conversation;
    ModalWindow menu;
    std::array<CanvasPanel, 4> panels;
    for (WidgetWindow *window : std::initializer_list<WidgetWindow *>{&screen, &house, &conversation, &menu})
        gui.addWindow(window);
    gui.addWidget(&panels[0], &screen);
    gui.addWidget(&panels[1], &house);
    gui.addWidget(&panels[2], &conversation);
    menu.setVisible(false);
    auto blocked = [&](const WidgetWindow &window) {
        BlockedInput result = gui.blockedInput(&window);
        return std::pair(result.mouse, result.shortcuts);
    };

    EXPECT_EQ(blocked(conversation), std::pair(false, false));
    EXPECT_EQ(blocked(house), std::pair(false, false));
    EXPECT_EQ(blocked(screen), std::pair(true, false));
    menu.setVisible(true);
    EXPECT_EQ(blocked(conversation), std::pair(false, true));
    gui.addWidget(&panels[3], &menu);
    EXPECT_EQ(blocked(conversation), std::pair(true, true));
    EXPECT_EQ(blocked(menu), std::pair(false, false));
}

UNIT_TEST(Shortcut, ButtonActions) {
    // A button's shortcut should match the keys of each of the button's actions, act only while the button is shown and
    // enabled, press the button, and go away with the actions.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);
    Button button;
    panel.addChild(&button, {0, 0});
    button.setActions({INPUT_ACTION_OPEN_QUESTS, INPUT_ACTION_OPEN_MAP});
    ASSERT_EQ(button.shortcuts().size(), 1);
    Shortcut *shortcut = button.shortcuts()[0];

    for (InputAction action : {INPUT_ACTION_OPEN_QUESTS, INPUT_ACTION_OPEN_MAP})
        EXPECT_TRUE(shortcut->matches({.key = keyboardActionMapping->keyFor(action)}));
    EXPECT_FALSE(shortcut->matches({.key = keyboardActionMapping->keyFor(INPUT_ACTION_OPEN_AUTONOTES)}));
    EXPECT_TRUE(shortcut->isEnabled());
    button.setVisible(false);
    EXPECT_FALSE(shortcut->isEnabled());
    button.setVisible(true);
    panel.setEnabled(false);
    EXPECT_FALSE(shortcut->isEnabled());
    panel.setEnabled(true);
    EXPECT_FALSE(button.isShowingPressed());
    shortcut->activate();
    EXPECT_TRUE(button.isShowingPressed());
    button.setAction(INPUT_ACTION_INVALID);
    EXPECT_TRUE(button.shortcuts().empty());
}
