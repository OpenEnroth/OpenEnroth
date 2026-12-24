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
    gui.root()->addChild(&outer);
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
    gui.root()->addChild(&screen);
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
    // Of two for the same key the first one should act.
    Gui gui;
    CanvasPanel game, book, menu;
    gui.root()->addChild(&game);
    gui.root()->addChild(&book);
    gui.root()->addChild(&menu);
    gui.root()->setModal(&menu, true);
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
    game.setEnabled(false);
    EXPECT_EQ(press(INPUT_ACTION_REST), "b");
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), "");
    game.setEnabled(true);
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
    Shortcut shortcut(gui.root());
    shortcut.setActions({INPUT_ACTION_REST});
    shortcut.setRepeat(true);
    int activations = 0;
    shortcut.activated().connect(&gui, [&] { activations++; });

    for (bool taken : {true, false}) {
        gui.root()->setEnabled(taken);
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
    gui.root()->addChild(&house);
    gui.root()->addChild(&menu);
    gui.root()->setModal(&menu, true);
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
    gui.root()->addChild(&panel);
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

    gui.root()->removeChild(&panel);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    gui.root()->addChild(&panel);
    EXPECT_EQ(gui.focusWidget(), nullptr);
}

UNIT_TEST(Gui, Hover) {
    // The widget under the mouse should be told as the hovered one once, however long the mouse stays there, and also
    // when a layout brings another widget under a mouse that stands still.
    Gui gui;
    CanvasPanel panel;
    panel.setFixedSize({200, 50});
    gui.root()->addChild(&panel);
    Button first, second;
    for (Button *button : {&first, &second})
        button->setFixedSize({20, 20});
    panel.addChild(&first, {0, 0});
    panel.addChild(&second, {40, 0});
    gui.layoutIfDirty({640, 480});
    std::vector<Widget *> hovered;
    gui.hoverChanged().connect(&gui, [&] { hovered.push_back(gui.hoverWidget()); });

    for (int x : {0, 0, 40, 20, 0, 0})
        sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {x + 10, 10});
    EXPECT_EQ(hovered, std::vector<Widget *>({&first, &second, &panel, &first}));
    panel.moveChild(&first, {0, 30});
    gui.layoutIfDirty({640, 480});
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
    close.setFixedSize({20, 20});
    close.clicked().connect(&gui, [&] { gui.post([&] { screen.reset(); }); });
    gui.root()->addChild(screen.get());
    screen->addChild(&close, {0, 0});
    gui.layoutIfDirty({640, 480});

    EXPECT_FALSE(sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, {100, 100}));
    EXPECT_FALSE(sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, {10, 10}));
    EXPECT_TRUE(sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, {10, 10}));
    EXPECT_EQ(screen, nullptr);
    EXPECT_FALSE(sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_RIGHT, {10, 10}));
    EXPECT_TRUE(sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, {10, 10}));
}

UNIT_TEST(Gui, Post) {
    // A posted call should run once the handler that posted it returns, before the event is done, and so should the calls
    // it posts. A call posted outside a handler should run before the next event or timer.
    Gui gui;
    Shortcut shortcut(gui.root());
    std::string calls;
    shortcut.setActions({INPUT_ACTION_OPEN_QUESTS});
    shortcut.activated().connect(&gui, [&] {
        gui.post([&] {
            calls += 'p';
            gui.post([&] { calls += 'q'; });
        });
        calls += 'h';
    });

    gui.post([&] { calls += 'e'; });
    EXPECT_EQ(calls, "");
    pressKey(&gui, keyboardActionMapping->keyFor(INPUT_ACTION_OPEN_QUESTS));
    EXPECT_EQ(calls, "ehpq");
    gui.post([&] { calls += 't'; });
    gui.runTimers();
    EXPECT_EQ(calls, "ehpqt");
}

UNIT_TEST(Gui, MouseOfPages) {
    // The mouse should go to the topmost page that has a widget there. A modal page should keep it from the pages under
    // it, also beside its own widgets, and a disabled page should give it to nobody.
    Gui gui;
    CanvasPanel game, conversation, menu;
    Button world, topic, resume;
    gui.root()->addChild(&game);
    gui.root()->addChild(&conversation);
    gui.root()->addChild(&menu);
    gui.root()->setModal(&menu, true);
    menu.setVisible(false);
    for (auto [page, button, x] : {std::tuple(&game, &world, 0), std::tuple(&conversation, &topic, 20), std::tuple(&menu, &resume, 40)}) {
        page->setBackgroundTransparentForMouseEvents(true);
        button->setFixedSize({20 + x, 20});
        page->addChild(button, {x, 0});
    }
    world.setFixedSize({60, 20});
    auto taking = [&] {
        // The widgets that take the mouse at three points, the first one only over the world's button.
        gui.layoutIfDirty({640, 480});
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
    gui.root()->addChild(&base);
    base.addChild(&button, {0, 0});
    auto layoutsFor = [&](Sizei window) {
        for (int i = 0; i < 2; i++)
            gui.layoutIfDirty(window);
        return std::exchange(layouts, 0);
    };

    EXPECT_EQ(layoutsFor({640, 480}), 1);
    for (std::function<void()> change : std::initializer_list<std::function<void()>>{
             [&] { over = std::make_unique<CanvasPanel>(); gui.root()->addChild(over.get()); }, [&] { over->setVisible(false); },
             [&] { over->setVisible(true); }, [&] { over.reset(); }, [&] { button.setFixedSize({20, 20}); }}) {
        change();
        EXPECT_EQ(layoutsFor({640, 480}), 1);
    }
    EXPECT_EQ(layoutsFor({1280, 720}), 1);
}

UNIT_TEST(Gui, Scale) {
    // The tree should be scaled by the largest step at which it fits the window, by less than that in a window smaller than
    // vanilla's screen, and a screen that adapts should be told its size in art pixels.
    Gui gui;
    CanvasPanel page;
    std::vector<Sizei> sizes;
    page.setFixedSize({640, 480});
    gui.aboutToLayOut().connect(&gui, [&](Sizei size) { sizes.push_back(size); });
    gui.root()->addChild(&page);
    auto scaleFor = [&](Sizei window) {
        sizes.clear();
        gui.layoutIfDirty(window);
        return gui.scale();
    };

    std::vector<float> scales;
    for (Sizei window : {Sizei(640, 480), Sizei(799, 600), Sizei(800, 600), Sizei(1366, 768), Sizei(1440, 900), Sizei(1920, 1080),
                         Sizei(2560, 1440), Sizei(5120, 2880), Sizei(320, 480), Sizei(0, 0)})
        scales.push_back(scaleFor(window));
    EXPECT_EQ(scales, std::vector({1.0f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 3.0f, 4.0f, 0.5f, 1.0f}));
    page.setFixedSize({800, 480}); // A page wider than vanilla's screen.
    EXPECT_EQ(scaleFor({1366, 768}), 1.5f);
    EXPECT_EQ(sizes, std::vector({Sizei(910, 512)}));
    EXPECT_EQ(scaleFor({1366, 1080}), 1.5f);
    EXPECT_EQ(sizes, std::vector({Sizei(683, 540), Sizei(780, 617), Sizei(910, 720)}));
}

UNIT_TEST(Gui, PlacedWidgets) {
    // The mouse should hit only what the last layout placed: not a widget that was added or shown since. The keys
    // shouldn't wait for a layout.
    Gui gui;
    CanvasPanel screen;
    Button button;
    int clicks = 0;
    button.setFixedSize({20, 20});
    button.setActions({INPUT_ACTION_REST});
    button.clicked().connect(&gui, [&] { clicks++; });
    gui.root()->addChild(&screen);
    auto clicksOf = [&](const std::function<void()> &input) {
        input();
        return std::exchange(clicks, 0);
    };
    auto mouse = [&] { click(&gui, BUTTON_LEFT, {10, 10}); };
    auto key = [&] { pressKey(&gui, keyboardActionMapping->keyFor(INPUT_ACTION_REST)); };

    gui.layoutIfDirty({640, 480});
    screen.addChild(&button, {0, 0});
    EXPECT_EQ(clicksOf(mouse), 0);
    EXPECT_EQ(clicksOf(key), 1);
    gui.layoutIfDirty({640, 480});
    EXPECT_EQ(clicksOf(mouse), 1);
    button.setVisible(false);
    gui.layoutIfDirty({640, 480});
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
        explicit Menu(std::function<void()> destroyed) : GUIWindow(WINDOW_GAME_MENU), widget(std::move(destroyed)) {
            showAsRootPage();
            page()->addChild(&widget, 0, 0);
            widget.setFocus();
        }

        DestructionObserver widget;
    };
    const Widget *focus = nullptr;
    CanvasPanel house;
    Button topic;
    gui()->root()->addChild(&house);
    house.addChild(&topic, {0, 0});
    topic.setFocus();
    WindowPtr<Menu> menu = std::make_unique<Menu>([&] { focus = gui()->focusWidget(); });
    menu.reset();

    EXPECT_EQ(focus, &topic);
}

UNIT_TEST(MouseBlock, Counts) {
    // Widgets should take no mouse while a block is on them, until the last one is gone. Their shortcuts should act.
    Gui gui;
    CanvasPanel band;
    Button portrait;
    band.setFixedSize({100, 100});
    portrait.setFixedSize({20, 20});
    portrait.setActions({INPUT_ACTION_SELECT_CHAR_1});
    gui.root()->addChild(&band);
    band.addChild(&portrait, {0, 0});
    gui.layoutIfDirty({640, 480});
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
    // A button's shortcut should match the keys of each of the button's actions and press the button.
    Gui gui;
    Button button;
    gui.root()->addChild(&button);
    button.setActions({INPUT_ACTION_OPEN_QUESTS, INPUT_ACTION_OPEN_MAP});
    ASSERT_EQ(button.shortcuts().size(), 1);
    Shortcut *shortcut = button.shortcuts()[0];

    for (InputAction action : {INPUT_ACTION_OPEN_QUESTS, INPUT_ACTION_OPEN_MAP})
        EXPECT_TRUE(shortcut->matches(keyboardActionMapping->keyFor(action)));
    EXPECT_FALSE(shortcut->matches(keyboardActionMapping->keyFor(INPUT_ACTION_OPEN_AUTONOTES)));
    EXPECT_FALSE(button.isShowingPressed());
    shortcut->activate();
    EXPECT_TRUE(button.isShowingPressed());
    button.setActions({INPUT_ACTION_INVALID});
    EXPECT_FALSE(shortcut->matches(keyboardActionMapping->keyFor(INPUT_ACTION_OPEN_QUESTS)));
}
