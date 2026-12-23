#include <algorithm>
#include <array>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/GUIWindow.h"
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

    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override {
        return wantsKeys;
    }

    bool takesKeys = false;
    bool wantsKeys = false;
    std::vector<PlatformKey> keys;
};

class PanelKeyRecorder : public CanvasPanel {
 public:
    virtual bool keyPressEvent(const WidgetKeyEvent &event) override {
        keys.push_back(event.key);
        return takesKeys;
    }

    virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override {
        return wantsKeys;
    }

    bool takesKeys = false;
    bool wantsKeys = false;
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

UNIT_TEST(Gui, ShortcutOverride) {
    // A key that the focus widget or a panel above it wants should go to the focus widget as a key press and not to a
    // shortcut. Without a focus widget, and when neither of them wants it, the shortcut should get it.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    PanelKeyRecorder panel;
    KeyRecorder child;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);
    panel.addChild(&child, {0, 0});
    int activations = 0;
    Shortcut shortcut(&panel);
    shortcut.setActions({INPUT_ACTION_OPEN_QUESTS});
    shortcut.activated().connect(&gui, [&] { activations++; });
    PlatformKey key = keyboardActionMapping->keyFor(INPUT_ACTION_OPEN_QUESTS);

    panel.wantsKeys = true;
    gui.keyPress({.key = key});
    EXPECT_EQ(activations, 1);
    child.setFocus();
    gui.keyPress({.key = key});
    EXPECT_EQ(activations, 1);
    panel.wantsKeys = false;
    gui.keyPress({.key = key});
    EXPECT_EQ(activations, 2);
    child.wantsKeys = true;
    gui.keyPress({.key = key});
    EXPECT_EQ(activations, 2);
    EXPECT_EQ(child.keys, std::vector({key, key}));
}

UNIT_TEST(Gui, KeyOrder) {
    // A key should activate the shortcut of the topmost shown window that has one for it, the window's own or a
    // widget's, down to the first modal window. Two shortcuts of one window for the key should both stay still, and the
    // key should go no further. When one of the two yields to the other, that one should act. A key that the text being
    // typed took or that the top window wants should skip the shortcuts. The top window should get what nothing else
    // takes, and Escape should call its `escape()`, once for a held key.
    class EscapeWindow : public WidgetWindow {
     public:
        using WidgetWindow::setModal;

        virtual void escape() override {
            escapes++;
        }

        virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override {
            return wantsKeys;
        }

        int escapes = 0;
        bool wantsKeys = false;
    };

    Gui gui;
    EscapeWindow bottom, top;
    CanvasPanel bottomPanel, topPanel;
    gui.root().addChild(&bottomPanel.layoutBox(), 0, 0);
    gui.root().addChild(&topPanel.layoutBox(), 0, 0);
    gui.addWindow(&bottom);
    gui.addWindow(&top);
    gui.addWidget(&bottomPanel, &bottom);
    gui.addWidget(&topPanel, &top);
    std::string activated;
    Shortcut bottomQuests(&bottom), bottomRest(&bottomPanel), topRest(&topPanel);
    for (auto [shortcut, action, name] : {std::tuple(&bottomQuests, INPUT_ACTION_OPEN_QUESTS, 'q'), std::tuple(&bottomRest, INPUT_ACTION_REST, 'b'),
                                          std::tuple(&topRest, INPUT_ACTION_REST, 't')}) {
        shortcut->setActions({action});
        shortcut->activated().connect(&gui, [&activated, name] { activated += name; });
    }
    auto press = [&](InputAction action, bool isAutoRepeat = false, bool isTextInput = false) {
        activated.clear();
        bool taken = gui.keyPress({.key = keyboardActionMapping->keyFor(action), .isAutoRepeat = isAutoRepeat, .isTextInput = isTextInput});
        return std::pair(taken, activated);
    };

    EXPECT_EQ(press(INPUT_ACTION_REST), std::pair(true, std::string("t")));
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), std::pair(true, std::string("q")));
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS, false, true), std::pair(false, std::string()));
    bottomRest.setActions({INPUT_ACTION_OPEN_QUESTS});
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), std::pair(true, std::string()));
    bottomRest.setActions({INPUT_ACTION_EXIT_GAME}); // The same key by default.
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), std::pair(true, std::string()));
    bottomRest.yieldTo({INPUT_ACTION_OPEN_QUESTS});
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), std::pair(true, std::string("q")));
    top.wantsKeys = true;
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), std::pair(false, std::string()));
    top.wantsKeys = false;
    top.setModal(true);
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), std::pair(false, std::string()));
    top.setVisible(false);
    EXPECT_EQ(press(INPUT_ACTION_REST), std::pair(false, std::string()));
    top.setVisible(true);

    EXPECT_TRUE(press(INPUT_ACTION_ESCAPE).first);
    EXPECT_FALSE(press(INPUT_ACTION_ESCAPE, true).first);
    EXPECT_EQ(top.escapes, 0); // The calls are deferred.
    deferredCalls().runAll();
    EXPECT_EQ(top.escapes, 1);
    EXPECT_EQ(bottom.escapes, 0);
}

UNIT_TEST(Gui, HeldKey) {
    // A held key should activate a shortcut again only the way the shortcut repeats, with the presses that the system
    // repeats or with the game's. It shouldn't reach a shortcut of a window below that repeats the other way, and the
    // game's repeats should do nothing for a key that the top window wants.
    class KeyWindow : public WidgetWindow {
     public:
        virtual bool shortcutOverrideEvent(const WidgetKeyEvent &event) override { return wantsKeys; }

        bool wantsKeys = false;
    };
    Gui gui;
    WidgetWindow bottom;
    KeyWindow top;
    gui.addWindow(&bottom);
    gui.addWindow(&top);
    std::string activated;
    Shortcut bottomRest(&bottom), topRest(&top);
    for (auto [shortcut, name] : {std::pair(&bottomRest, 'b'), std::pair(&topRest, 't')}) {
        shortcut->setActions({INPUT_ACTION_REST});
        shortcut->activated().connect(&gui, [&activated, name] { activated += name; });
    }
    auto repeats = [&] {
        // Activations by a press that the system repeats, and by one that the game does.
        WidgetKeyEvent event = {.key = keyboardActionMapping->keyFor(INPUT_ACTION_REST), .isAutoRepeat = true};
        gui.keyPress(event);
        std::string system = std::exchange(activated, {});
        gui.repeatHeldKey(event);
        return std::pair(system, std::exchange(activated, {}));
    };

    EXPECT_EQ(repeats(), std::pair(std::string("t"), std::string()));
    bottomRest.setRepeat(SHORTCUT_REPEAT_HELD);
    EXPECT_EQ(repeats(), std::pair(std::string("t"), std::string()));
    topRest.setRepeat(SHORTCUT_REPEAT_NONE);
    EXPECT_EQ(repeats(), std::pair(std::string(), std::string()));
    topRest.setRepeat(SHORTCUT_REPEAT_HELD);
    EXPECT_EQ(repeats(), std::pair(std::string(), std::string("t")));
    top.wantsKeys = true;
    EXPECT_EQ(repeats(), std::pair(std::string(), std::string()));
}

UNIT_TEST(Gui, TakesInput) {
    // The keys, the mouse presses and the turns of the wheel should reach neither the widgets nor the shortcuts nor the
    // window while the top window takes no input. The caller should see them as taken.
    class Recorder : public Widget {
     public:
        explicit Recorder(std::string *log) : _log(log) {
            box().setFixedSize({10, 10});
        }

        virtual bool mousePressEvent(const WidgetMouseEvent &event) override { return record('m'); }
        virtual bool wheelEvent(const WidgetWheelEvent &event) override { return record('w'); }
        virtual bool keyPressEvent(const WidgetKeyEvent &event) override { return record('k'); }

     private:
        bool record(char event) {
            *_log += event;
            return false;
        }

     private:
        std::string *_log;
    };
    class BusyWindow : public WidgetWindow {
     public:
        virtual bool takesInput() const override { return !busy; }
        virtual bool keyPressEvent(const WidgetKeyEvent &event) override {
            log += 'K';
            return false;
        }

        bool busy = false;
        std::string log;
    };
    Gui gui;
    BusyWindow window;
    gui.addWindow(&window);
    Recorder widget(&window.log);
    gui.root().addChild(&widget.box(), 0, 0);
    gui.addWidget(&widget, &window);
    widget.setFocus();
    Shortcut rest(&window);
    rest.setActions({INPUT_ACTION_REST});
    rest.setRepeat(SHORTCUT_REPEAT_HELD);
    rest.activated().connect(&gui, [&] { window.log += 's'; });
    gui.layout({.size = {10, 10}});
    WidgetKeyEvent restKey = {.key = keyboardActionMapping->keyFor(INPUT_ACTION_REST)};
    auto input = [&] {
        // Whether each of the events was taken, and what they did.
        std::vector<bool> taken = {gui.mousePress(BUTTON_LEFT, {5, 5}), gui.wheel({.position = {5, 5}}),
                                   gui.keyPress({.key = PlatformKey::KEY_NONE}), gui.keyPress(restKey)};
        gui.repeatHeldKey(restKey);
        return std::pair(taken, std::exchange(window.log, {}));
    };

    EXPECT_EQ(input(), std::pair(std::vector({false, false, false, true}), std::string("mwkKss")));
    window.busy = true;
    EXPECT_EQ(input(), std::pair(std::vector({true, true, true, true}), std::string()));
}

UNIT_TEST(Gui, FocusLifetime) {
    // The focus should go away with its widget, with a panel above it that leaves the tree, leaves its panel or is
    // destroyed, on `clearFocus()`, and when the widget or a panel above it is hidden or stops taking input. A widget
    // that takes no input shouldn't take the focus.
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
    first.setFocus();
    first.setVisible(false);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    first.setVisible(true);
    EXPECT_EQ(gui.focusWidget(), nullptr);

    CanvasPanel inner;
    KeyRecorder nested;
    panel.addChild(&inner, {0, 0});
    inner.addChild(&nested, {0, 0});
    nested.setFocus();
    inner.setEnabled(false);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    inner.setEnabled(true);
    nested.setFocus();
    inner.setVisible(false);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    inner.setVisible(true);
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

UNIT_TEST(Gui, WindowFocus) {
    // Each window should keep its focus widget, the keys should go to the active window's, and a window that is active
    // again should have its focus widget back. A window's focus widget that leaves the tree should go.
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
}

UNIT_TEST(Gui, ClickFocus) {
    // A press of any button should give the focus to the widget under it if it takes the focus from a click, or else to
    // the first panel above that widget that does, and not to a widget under the one drawn there.
    Gui gui;
    WidgetWindow window;
    gui.addWindow(&window);
    CanvasPanel panel;
    CanvasPanel list;
    panel.setSize({200, 50});
    list.setSize({20, 20});
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel, &window);

    Button first, covered, row, cover;
    for (Button *button : {&first, &covered, &row, &cover})
        button->setSize({20, 20});
    panel.addChild(&first, {0, 0});
    panel.addChild(&covered, {40, 0});
    panel.addChild(&list, {80, 0});
    list.addChild(&row, {0, 0});
    panel.addChild(&cover, {40, 0});
    for (Widget *widget : std::initializer_list<Widget *>{&first, &covered, &list})
        widget->setFocusPolicy(FOCUS_CLICK);
    gui.layout({.size = {640, 480}});
    auto at = [&](int x) { return panel.rect().topLeft() + Pointi(x + 10, 10); };

    std::vector<const Widget *> focus;
    for (auto [button, x] : {std::pair(BUTTON_LEFT, 0), std::pair(BUTTON_LEFT, 40), std::pair(BUTTON_LEFT, 80), std::pair(BUTTON_RIGHT, 0)}) {
        gui.mousePress(button, at(x));
        gui.mouseRelease(button, at(x));
        focus.push_back(gui.focusWidget());
    }
    EXPECT_EQ(focus, std::vector<const Widget *>({&first, &first, &list, &first}));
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
        button->setFocusPolicy(FOCUS_CLICK);
    }
    panel.addChild(&first, {0, 0});
    panel.addChild(&second, {40, 0});
    gui.layout({.size = {640, 480}});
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
    gui.layout({.size = {640, 480}});

    EXPECT_EQ(gui.widgetAt({5, 5}), &over);
    top.setVisible(false);
    EXPECT_EQ(gui.widgetAt({5, 5}), &under);
}

UNIT_TEST(Gui, InputBlockers) {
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
    using Blockers = std::pair<const WidgetWindow *, const WidgetWindow *>;
    auto blockers = [&](const WidgetWindow &window) {
        InputBlockers result = gui.inputBlockers(&window);
        return Blockers(result.mouse, result.shortcuts);
    };

    EXPECT_EQ(blockers(conversation), Blockers(nullptr, nullptr));
    EXPECT_EQ(blockers(house), Blockers(nullptr, nullptr));
    EXPECT_EQ(blockers(screen), Blockers(&house, nullptr));
    menu.setVisible(true);
    EXPECT_EQ(blockers(conversation), Blockers(nullptr, &menu));
    gui.addWidget(&panels[3], &menu);
    EXPECT_EQ(blockers(conversation), Blockers(&menu, &menu));
    EXPECT_EQ(blockers(screen), Blockers(&menu, &menu));
    EXPECT_EQ(blockers(menu), Blockers(nullptr, nullptr));
}

UNIT_TEST(Gui, MouseThroughWindow) {
    // A press should go through a window that keeps the mouse from the windows under it only to the widget and with the
    // button that this window lets through, also when a window that is a part of it is on top.
    class Slot : public CanvasPanel {
     public:
        virtual bool mousePressEvent(const WidgetMouseEvent &event) override {
            presses.push_back(event.button);
            return true;
        }

        std::vector<PlatformMouseButton> presses;
    };
    class Book : public WidgetWindow {
     public:
        virtual bool letsMouseThrough(const Widget *widget, PlatformMouseButton button) const override {
            return widget == slot && button == BUTTON_RIGHT;
        }

        const Widget *slot = nullptr;
    };
    class PartWindow : public WidgetWindow {
     public:
        virtual bool belongsToWindowBelow() const override {
            return true;
        }
    };
    Gui gui;
    WidgetWindow screen;
    Book book;
    PartWindow part;
    CanvasPanel band, page, partPanel;
    Slot slot, otherSlot;
    Button portrait;
    for (WidgetWindow *window : std::initializer_list<WidgetWindow *>{&screen, &book, &part})
        gui.addWindow(window);
    gui.root().addChild(&band.layoutBox(), 0, 0);
    gui.root().addChild(&page.layoutBox(), 1, 0);
    gui.root().addChild(&partPanel.layoutBox(), 2, 0);
    gui.addWidget(&band, &screen);
    gui.addWidget(&page, &book);
    gui.addWidget(&partPanel, &part);
    band.setSize({200, 50});
    for (Slot *child : {&slot, &otherSlot})
        child->setSize({50, 50});
    band.addChild(&slot, {0, 0});
    band.addChild(&otherSlot, {100, 0});
    portrait.setSize({20, 20});
    slot.addChild(&portrait, {0, 0});
    book.slot = &slot;
    gui.layout({.size = {640, 480}});

    EXPECT_EQ(gui.widgetAt(portrait.rect().center(), BUTTON_RIGHT), &slot);
    for (PlatformMouseButton button : {BUTTON_LEFT, BUTTON_RIGHT}) {
        for (Slot *child : {&slot, &otherSlot}) {
            gui.mousePress(button, child->rect().topLeft() + Pointi(5, 5));
            gui.mouseRelease(button, child->rect().topLeft() + Pointi(5, 5));
        }
    }
    EXPECT_EQ(slot.presses, std::vector({BUTTON_RIGHT}));
    EXPECT_TRUE(otherSlot.presses.empty());
}

UNIT_TEST(Gui, NeedsLayout) {
    // A tree should need a layout before its first one, after a window was added, removed, shown or hidden, after a
    // widget changed its size, after another tree was laid out, and for another place of the interface in the window.
    Gui gui, other;
    WidgetWindow window;
    Button button;
    UiTransform transform = {.size = {640, 480}};
    EXPECT_TRUE(gui.needsLayout(transform));
    gui.root().addChild(&button.box(), 0, 0);
    for (std::function<void()> change : std::initializer_list<std::function<void()>>{
             [&] { gui.addWindow(&window); }, [&] { window.setVisible(false); }, [&] { window.setVisible(true); },
             [&] { gui.removeWindow(&window); }, [&] { button.setSize({20, 20}); }, [&] { other.layout(transform); }}) {
        gui.layout(transform);
        EXPECT_FALSE(gui.needsLayout(transform));
        change();
        EXPECT_TRUE(gui.needsLayout(transform));
    }
    gui.layout(transform);
    EXPECT_TRUE(gui.needsLayout({.size = {1280, 720}}));
}

UNIT_TEST(Gui, PaintWindows) {
    // The widgets of the shown windows should be brought up to date and painted from the bottom window up. Hidden
    // widgets shouldn't be painted.
    static std::vector<std::string> calls;
    calls.clear();
    class Recorder : public Widget {
     public:
        explicit Recorder(std::string name) : _name(std::move(name)) {}

        virtual void paint() override {
            calls.push_back("paint " + _name);
        }

     private:
        std::string _name;
    };
    class RecorderWindow : public WidgetWindow {
     public:
        RecorderWindow(Gui *gui, std::string name) : _name(name), _first(name + " first"), _second(name + " second") {
            gui->addWindow(this);
            gui->addWidget(&_first, this);
            gui->addWidget(&_second, this);
        }

        virtual void updateWidgets() override {
            calls.push_back("update " + _name);
        }

        void hideFirst() {
            _first.setVisible(false);
        }

     private:
        std::string _name;
        Recorder _first;
        Recorder _second;
    };
    Gui gui;
    RecorderWindow screen(&gui, "screen"), closed(&gui, "closed"), menu(&gui, "menu");
    closed.setVisible(false);
    menu.hideFirst();

    gui.updateWidgets();
    gui.layout({.size = {640, 480}});
    gui.paint();
    EXPECT_EQ(calls, std::vector<std::string>({"update screen", "update menu", "paint screen first", "paint screen second",
                                               "paint menu second"}));
}

UNIT_TEST(Gui, CloseWindow) {
    // A window that its owner closes should pass the focus to the window under it before its widgets are destroyed.
    class LastWidget : public Widget {
     public:
        explicit LastWidget(std::function<void()> destroyed) : _destroyed(std::move(destroyed)) {}
        virtual ~LastWidget() override {
            _destroyed();
        }

     private:
        std::function<void()> _destroyed;
    };
    class Menu : public GUIWindow {
     public:
        explicit Menu(std::function<void()> destroyed) : GUIWindow(WINDOW_GAME_MENU, {0, 0}, {0, 0}), widget(std::move(destroyed)) {}

        LastWidget widget;
    };
    const Widget *focus = nullptr;
    Gui gui;
    WidgetWindow house;
    Button topic;
    WindowPtr<Menu> menu = std::make_unique<Menu>([&] { focus = gui.focusWidget(); });
    gui.addWindow(&house);
    gui.addWindow(menu.get());
    gui.addWidget(&topic, &house);
    gui.addWidget(&menu->widget, menu.get());
    topic.setFocus();
    menu->widget.setFocus();
    menu.reset();

    EXPECT_EQ(focus, &topic);
}

UNIT_TEST(Button, ClickAfterShown) {
    // A button that clicks after its pressed art should click once, in the frame after the last one that shows the art,
    // also when it's never painted.
    for (int frames : {1, 2}) {
        SCOPED_TRACE(frames);
        int clicks = 0;
        Button button;
        button.setPressMode(BUTTON_PRESS_AFTER_SHOWN);
        button.setPressedFrames(frames);
        button.clicked().connect(&button, [&] { clicks++; });
        button.press();
        for (int i = 0; i < frames; i++) {
            processGuiEvents();
            EXPECT_TRUE(button.isShowingPressed());
            EXPECT_EQ(clicks, 0);
        }
        for (int i = 0; i < 2; i++) {
            processGuiEvents();
            EXPECT_FALSE(button.isShowingPressed());
            EXPECT_EQ(clicks, 1);
        }
    }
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
