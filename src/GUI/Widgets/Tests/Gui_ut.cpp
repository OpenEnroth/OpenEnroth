#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/GUIWindow.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/MouseBlock.h"
#include "GUI/Widgets/Shortcut.h"
#include "GUI/Widgets/Widget.h"

#include "Io/KeyboardActionMapping.h"

#include "GuiInput.h"

/**
 * Records the keys it gets, and takes them when told to.
 */
template<class Base>
class KeyRecorder : public Base {
 public:
    virtual bool keyPressEvent(const PlatformKeyEvent *event) override {
        keys.push_back(event->key);
        return takesKeys;
    }

    bool takesKeys = false;
    std::vector<PlatformKey> keys;
};

using Keys = std::vector<PlatformKey>;

UNIT_TEST(Gui, KeyPress) {
    // A key should go to the focus widget and then to the panels above it until one takes it, and nowhere without a
    // focus widget.
    Gui gui;
    KeyRecorder<CanvasPanel> outer, inner;
    KeyRecorder<Widget> child;
    gui.root().addPage(&outer);
    outer.addChild(&inner, {0, 0});
    inner.addChild(&child, {0, 0});

    EXPECT_FALSE(pressKey(&gui, PlatformKey::KEY_A));
    EXPECT_TRUE(child.keys.empty());

    child.setFocus();
    EXPECT_FALSE(pressKey(&gui, PlatformKey::KEY_B));
    inner.takesKeys = true;
    EXPECT_TRUE(pressKey(&gui, PlatformKey::KEY_C));

    EXPECT_EQ(child.keys, Keys({PlatformKey::KEY_B, PlatformKey::KEY_C}));
    EXPECT_EQ(inner.keys, Keys({PlatformKey::KEY_B, PlatformKey::KEY_C}));
    EXPECT_EQ(outer.keys, Keys({PlatformKey::KEY_B}));
}

UNIT_TEST(Gui, ShortcutAfterFocus) {
    // A key should activate a shortcut wherever the focus is, unless the focus widget or a panel above it uses the key.
    Gui gui;
    CanvasPanel screen;
    KeyRecorder<CanvasPanel> panel;
    KeyRecorder<Widget> child;
    gui.root().addPage(&screen);
    screen.addChild(&panel, {0, 0});
    panel.addChild(&child, {0, 0});
    int activations = 0;
    Shortcut shortcut(&screen);
    shortcut.setActions({INPUT_ACTION_OPEN_QUESTS});
    shortcut.activated().connect(&gui, [&] { activations++; });
    auto press = [&] {
        EXPECT_TRUE(pressKey(&gui, keyboardActionMapping->keyFor(INPUT_ACTION_OPEN_QUESTS)));
        return std::exchange(activations, 0);
    };

    panel.takesKeys = true;
    EXPECT_EQ(press(), 1);
    child.setFocus();
    EXPECT_EQ(press(), 0);
    panel.takesKeys = false;
    EXPECT_EQ(press(), 1);
    child.takesKeys = true;
    EXPECT_EQ(press(), 0);
}

UNIT_TEST(Gui, ShortcutsOfPages) {
    // A shortcut should act while its widget is live, so not under a modal page and not on a hidden or a disabled one.
    // Of two for the same key the first one should act, unless it yields to the other.
    Gui gui;
    CanvasPanel game, book, menu;
    gui.root().addPage(&game);
    gui.root().addPage(&book);
    gui.root().addModalPage(&menu);
    menu.setVisible(false);
    std::string activated;
    Shortcut quests(&game), gameRest(&game), bookRest(&book), menuSave(&menu);
    for (auto [shortcut, action, name] : {std::tuple(&quests, INPUT_ACTION_OPEN_QUESTS, 'q'), std::tuple(&gameRest, INPUT_ACTION_REST, 'g'),
                                          std::tuple(&bookRest, INPUT_ACTION_REST, 'b'), std::tuple(&menuSave, INPUT_ACTION_QUICK_SAVE, 's')}) {
        shortcut->setActions({action});
        shortcut->activated().connect(&gui, [&activated, name] { activated += name; });
    }
    auto press = [&](InputAction action) {
        bool taken = pressKey(&gui, keyboardActionMapping->keyFor(action));
        EXPECT_EQ(taken, !activated.empty());
        return std::exchange(activated, {});
    };

    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), "q");
    EXPECT_EQ(press(INPUT_ACTION_REST), "g");
    gameRest.setActions({INPUT_ACTION_EXIT_GAME}); // The same key as for the quests by default.
    EXPECT_EQ(press(INPUT_ACTION_REST), "b");
    gameRest.setActions({INPUT_ACTION_REST});
    gameRest.yieldTo({INPUT_ACTION_REST});
    EXPECT_EQ(press(INPUT_ACTION_REST), "b");
    book.setEnabled(false);
    EXPECT_EQ(press(INPUT_ACTION_REST), "");
    book.setEnabled(true);
    EXPECT_EQ(press(INPUT_ACTION_QUICK_SAVE), "");
    menu.setVisible(true);
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), "");
    EXPECT_EQ(press(INPUT_ACTION_REST), "");
    EXPECT_EQ(press(INPUT_ACTION_QUICK_SAVE), "s");
}

UNIT_TEST(Gui, KeyRelease) {
    // A release should be taken when its press was, and so should the presses that the system repeats in between, which
    // shouldn't activate anything.
    Gui gui;
    Shortcut shortcut(&gui.root());
    shortcut.setActions({INPUT_ACTION_REST});
    shortcut.setAutoRepeat(true);
    int activations = 0;
    shortcut.activated().connect(&gui, [&] { activations++; });

    for (bool taken : {true, false}) {
        gui.root().setEnabled(taken);
        PlatformKey key = keyboardActionMapping->keyFor(INPUT_ACTION_REST);
        EXPECT_EQ(sendKey(&gui, EVENT_KEY_PRESS, key), taken);
        EXPECT_EQ(sendKey(&gui, EVENT_KEY_PRESS, key, true), taken);
        EXPECT_EQ(sendKey(&gui, EVENT_KEY_RELEASE, key), taken);
        EXPECT_FALSE(sendKey(&gui, EVENT_KEY_RELEASE, key));
        EXPECT_EQ(std::exchange(activations, 0), taken ? 1 : 0);
    }
}

UNIT_TEST(Gui, FocusHistory) {
    // The focus should be with the live widget that asked for it last, so that it comes back by itself when a page over
    // that widget closes, or when the widget is shown or enabled again.
    Gui gui;
    CanvasPanel house, menu;
    gui.root().addPage(&house);
    gui.root().addModalPage(&menu);
    menu.setVisible(false);
    Widget exit, topic, menuButton;
    house.addChild(&exit, {0, 0});
    house.addChild(&topic, {0, 0});
    menu.addChild(&menuButton, {0, 0});

    EXPECT_EQ(gui.focusWidget(), nullptr);
    exit.setFocus();
    topic.setFocus();
    menuButton.setFocus();
    EXPECT_EQ(gui.focusWidget(), &topic);
    menu.setVisible(true);
    EXPECT_EQ(gui.focusWidget(), &menuButton);
    menuButton.setEnabled(false);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    menu.setVisible(false);
    EXPECT_EQ(gui.focusWidget(), &topic);
    topic.setVisible(false);
    EXPECT_EQ(gui.focusWidget(), &exit);
    topic.setVisible(true);
    EXPECT_EQ(gui.focusWidget(), &topic);
    exit.setFocus();
    EXPECT_EQ(gui.focusWidget(), &exit);
}

UNIT_TEST(Gui, FocusLifetime) {
    // The focus should leave a widget that is destroyed, and one whose panel leaves the tree or is destroyed.
    Gui gui;
    CanvasPanel panel;
    gui.root().addPage(&panel);
    Widget last;
    panel.addChild(&last, {0, 0});
    last.setFocus();

    {
        Widget child;
        panel.addChild(&child, {0, 0});
        child.setFocus();
        EXPECT_EQ(gui.focusWidget(), &child);
    }
    EXPECT_EQ(gui.focusWidget(), &last);

    Widget nested;
    {
        CanvasPanel inner;
        panel.addChild(&inner, {0, 0});
        inner.addChild(&nested, {0, 0});
        nested.setFocus();
        EXPECT_EQ(gui.focusWidget(), &nested);
    }
    EXPECT_EQ(gui.focusWidget(), &last);

    gui.root().removeChild(&panel);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    gui.root().addPage(&panel);
    EXPECT_EQ(gui.focusWidget(), nullptr);
}

UNIT_TEST(Gui, Hover) {
    // The widget under the mouse should be told as the hovered one once, however long the mouse stays there, and also
    // when a layout brings another widget under a mouse that stands still.
    Gui gui;
    CanvasPanel panel;
    panel.setSize({200, 50});
    gui.root().addPage(&panel);
    Button first, second;
    for (Button *button : {&first, &second})
        button->setSize({20, 20});
    panel.addChild(&first, {0, 0});
    panel.addChild(&second, {40, 0});
    gui.layoutIfDirty({.size = {640, 480}});
    std::vector<Widget *> hovered;
    gui.hoverChanged().connect(&gui, [&](Widget *old, Widget *current) {
        EXPECT_EQ(old, hovered.empty() ? nullptr : hovered.back());
        hovered.push_back(current);
    });

    for (int x : {0, 0, 40, 20, 0, 0})
        sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {x + 10, 10});
    EXPECT_EQ(hovered, std::vector<Widget *>({&first, &second, &panel, &first}));
    panel.moveChild(&first, {0, 30});
    gui.layoutIfDirty({.size = {640, 480}});
    EXPECT_EQ(hovered.back(), &panel);
    EXPECT_EQ(gui.hoverWidget(), &panel);
}

UNIT_TEST(Gui, Release) {
    // A release should be taken when its press was, also when the press closed the screen of its widget, and left to the
    // next handler otherwise.
    Gui gui;
    auto screen = std::make_unique<CanvasPanel>();
    Button close;
    screen->setBackgroundTransparentForMouseEvents(true);
    close.setSize({20, 20});
    close.clicked().connect(&gui, [&] { gui.post([&] { screen.reset(); }); });
    gui.root().addPage(screen.get());
    screen->addChild(&close, {0, 0});
    gui.layoutIfDirty({.size = {640, 480}});

    EXPECT_FALSE(sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, {100, 100}));
    EXPECT_FALSE(sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, {10, 10}));
    EXPECT_TRUE(sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, {10, 10}));
    EXPECT_EQ(screen, nullptr);
    EXPECT_FALSE(sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_RIGHT, {10, 10}));
    EXPECT_TRUE(sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, {10, 10}));
}

UNIT_TEST(Gui, Post) {
    // A posted call should run once the handler that posted it returns, before the event is done, and so should the calls
    // it posts. A call posted outside a handler should wait for the timers. An event loop inside a handler should run its
    // own handlers' calls and leave the ones of the handler that runs it.
    Gui gui;
    Shortcut outer(&gui.root()), inner(&gui.root());
    std::string calls;
    outer.setActions({INPUT_ACTION_OPEN_QUESTS});
    inner.setActions({INPUT_ACTION_OPEN_MAP});
    outer.activated().connect(&gui, [&] {
        gui.post([&] {
            calls += 'p';
            gui.post([&] { calls += 'q'; });
        });
        pressKey(&gui, keyboardActionMapping->keyFor(INPUT_ACTION_OPEN_MAP));
        gui.runTimers();
        calls += 'o';
    });
    inner.activated().connect(&gui, [&] {
        gui.post([&] { calls += 'j'; });
        calls += 'i';
    });

    gui.post([&] { calls += 'w'; });
    pressKey(&gui, keyboardActionMapping->keyFor(INPUT_ACTION_OPEN_QUESTS));
    EXPECT_EQ(calls, "ijopq");
    gui.runTimers();
    EXPECT_EQ(calls, "ijopqw");
}

UNIT_TEST(Gui, MouseOfPages) {
    // The mouse should go to the topmost page that has a widget there. A modal page should keep it from the pages under
    // it, also beside its own widgets, and a disabled page should give it to nobody.
    Gui gui;
    CanvasPanel game, conversation, menu;
    Button world, topic, resume;
    gui.root().addPage(&game);
    gui.root().addPage(&conversation);
    gui.root().addModalPage(&menu);
    menu.setVisible(false);
    for (auto [page, button, x] : {std::tuple(&game, &world, 0), std::tuple(&conversation, &topic, 20), std::tuple(&menu, &resume, 40)}) {
        page->setBackgroundTransparentForMouseEvents(true);
        button->setSize({20 + x, 20});
        page->addChild(button, {x, 0});
    }
    world.setSize({60, 20});
    auto taking = [&] {
        // The widgets that take the mouse at three points, the first one only over the world's button.
        gui.layoutIfDirty({.size = {640, 480}});
        return std::tuple(gui.widgetAt({10, 10}), gui.widgetAt({30, 10}), gui.widgetAt({50, 10}));
    };
    using Widgets = std::tuple<Widget *, Widget *, Widget *>;

    EXPECT_EQ(taking(), Widgets(&world, &topic, &topic));
    menu.setVisible(true);
    EXPECT_EQ(taking(), Widgets(nullptr, nullptr, &resume));
    menu.setEnabled(false);
    EXPECT_EQ(taking(), Widgets(nullptr, nullptr, nullptr));
    menu.setVisible(false);
    EXPECT_EQ(taking(), Widgets(&world, &topic, &topic));
}

UNIT_TEST(Gui, LayoutIfDirty) {
    // The tree should be laid out the first time, after a page was added, removed, shown or hidden, after a widget changed
    // its size, and for another place of the interface in the window, and not otherwise.
    Gui gui;
    CanvasPanel base;
    std::unique_ptr<CanvasPanel> over;
    Button button;
    int layouts = 0;
    gui.aboutToLayOut().connect(&gui, [&] { layouts++; });
    gui.root().addPage(&base);
    base.addChild(&button, {0, 0});
    auto layoutsFor = [&](UiTransform transform) {
        for (int i = 0; i < 2; i++)
            gui.layoutIfDirty(transform);
        return std::exchange(layouts, 0);
    };

    EXPECT_EQ(layoutsFor({.size = {640, 480}}), 1);
    for (std::function<void()> change : std::initializer_list<std::function<void()>>{
             [&] { over = std::make_unique<CanvasPanel>(); gui.root().addPage(over.get()); }, [&] { over->setVisible(false); },
             [&] { over->setVisible(true); }, [&] { over.reset(); }, [&] { button.setSize({20, 20}); }}) {
        change();
        EXPECT_EQ(layoutsFor({.size = {640, 480}}), 1);
    }
    EXPECT_EQ(layoutsFor({.size = {1280, 720}}), 1);
}

UNIT_TEST(Gui, PlacedWidgets) {
    // The mouse should hit only what the last layout placed: not a widget that was added or shown since. The keys
    // shouldn't wait for a layout.
    Gui gui;
    CanvasPanel screen;
    Button button;
    int clicks = 0;
    button.setSize({20, 20});
    button.setAction(INPUT_ACTION_REST);
    button.clicked().connect(&gui, [&] { clicks++; });
    gui.root().addPage(&screen);
    auto clicksOf = [&](const std::function<void()> &input) {
        input();
        return std::exchange(clicks, 0);
    };
    auto mouse = [&] { click(&gui, BUTTON_LEFT, {10, 10}); };
    auto key = [&] { pressKey(&gui, keyboardActionMapping->keyFor(INPUT_ACTION_REST)); };

    gui.layoutIfDirty({.size = {640, 480}});
    screen.addChild(&button, {0, 0});
    EXPECT_EQ(clicksOf(mouse), 0);
    EXPECT_EQ(clicksOf(key), 1);
    gui.layoutIfDirty({.size = {640, 480}});
    EXPECT_EQ(clicksOf(mouse), 1);
    button.setVisible(false);
    gui.layoutIfDirty({.size = {640, 480}});
    button.setVisible(true);
    EXPECT_EQ(clicksOf(mouse), 0);
}

UNIT_TEST(Gui, CloseWindow) {
    // A window that its owner closes should pass the focus to the window under it before its widgets are destroyed.
    class DestructionObserver : public Widget {
     public:
        explicit DestructionObserver(std::function<void()> destroyed) : _destroyed(std::move(destroyed)) {}
        virtual ~DestructionObserver() override {
            _destroyed();
        }

     private:
        std::function<void()> _destroyed;
    };
    class Menu : public GUIWindow {
     public:
        explicit Menu(std::function<void()> destroyed) : GUIWindow(WINDOW_GAME_MENU, {0, 0}, {0, 0}), widget(std::move(destroyed)) {
            showAsRootPage();
            page().addChild(&widget, 0, 0);
            widget.setFocus();
        }

        DestructionObserver widget;
    };
    const Widget *focus = nullptr;
    CanvasPanel house;
    Button topic;
    gui().root().addPage(&house);
    house.addChild(&topic, {0, 0});
    topic.setFocus();
    WindowPtr<Menu> menu = std::make_unique<Menu>([&] { focus = gui().focusWidget(); });
    menu.reset();

    EXPECT_EQ(focus, &topic);
}

UNIT_TEST(MouseBlock, Counts) {
    // Widgets should take no mouse while a block is on them, until the last one is gone. Their shortcuts should act.
    Gui gui;
    CanvasPanel band;
    Button portrait;
    band.setSize({100, 100});
    portrait.setSize({20, 20});
    portrait.setAction(INPUT_ACTION_SELECT_CHAR_1);
    gui.root().addPage(&band);
    band.addChild(&portrait, {0, 0});
    gui.layoutIfDirty({.size = {640, 480}});
    int clicks = 0;
    portrait.clicked().connect(&gui, [&] { clicks++; });

    auto book = std::make_unique<MouseBlock>(std::vector<Widget *>{&portrait});
    auto spell = std::make_unique<MouseBlock>(std::vector<Widget *>{&portrait});
    EXPECT_EQ(gui.widgetAt({10, 10}), &band);
    EXPECT_TRUE(pressKey(&gui, keyboardActionMapping->keyFor(INPUT_ACTION_SELECT_CHAR_1)));
    EXPECT_EQ(clicks, 1);
    book.reset();
    EXPECT_EQ(gui.widgetAt({10, 10}), &band);
    spell.reset();
    EXPECT_EQ(gui.widgetAt({10, 10}), &portrait);
}

UNIT_TEST(Shortcut, ButtonActions) {
    // A button's shortcut should match the keys of each of the button's actions, press the button, and go away with the
    // actions.
    Gui gui;
    Button button;
    gui.root().addPage(&button);
    button.setActions({INPUT_ACTION_OPEN_QUESTS, INPUT_ACTION_OPEN_MAP});
    ASSERT_EQ(button.shortcuts().size(), 1);
    Shortcut *shortcut = button.shortcuts()[0];

    for (InputAction action : {INPUT_ACTION_OPEN_QUESTS, INPUT_ACTION_OPEN_MAP})
        EXPECT_TRUE(shortcut->matches(keyboardActionMapping->keyFor(action)));
    EXPECT_FALSE(shortcut->matches(keyboardActionMapping->keyFor(INPUT_ACTION_OPEN_AUTONOTES)));
    EXPECT_FALSE(button.isShowingPressed());
    shortcut->activate();
    EXPECT_TRUE(button.isShowingPressed());
    button.setAction(INPUT_ACTION_INVALID);
    EXPECT_TRUE(button.shortcuts().empty());
}
