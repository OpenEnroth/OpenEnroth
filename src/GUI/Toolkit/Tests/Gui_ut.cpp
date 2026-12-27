#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/Gui.h"
#include "GUI/Toolkit/Shortcut.h"
#include "GUI/Toolkit/Widget.h"

#include "Library/Logger/Logger.h"
#include "Library/Logger/LogSink.h"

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

/**
 * Records how far the touchpad scrolls over it.
 */
class SwipeRecorder : public Widget {
 public:
    virtual bool wheelEvent(const PlatformWheelEvent *event) override {
        distances.push_back(event->pixelDelta.y);
        return true;
    }

    std::vector<float> distances;
};

class RecordingSink : public LogSink {
 public:
    virtual void write(const LogCategory &category, LogLevel level, std::string_view message) override {
        messages.emplace_back(level, message);
    }

    std::vector<std::pair<LogLevel, std::string>> messages;
};

UNIT_TEST(Gui, KeyPress) {
    // A key should go to the focus widget and then to the containers above it until one takes it, and nowhere without a
    // focus widget.
    TestGui gui;
    KeyRecorder<CanvasWidget> outer, inner;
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
    // A key should activate a shortcut wherever the focus is, unless the focus widget or a container above it uses the
    // key.
    TestGui gui;
    CanvasWidget screen;
    KeyRecorder<CanvasWidget> canvas;
    KeyRecorder<Widget> child;
    gui.root()->addChild(&screen);
    screen.addChild(&canvas, {0, 0});
    canvas.addChild(&child, {0, 0});
    int activations = 0;
    Shortcut shortcut(&screen);
    shortcut.setActions({PlatformKey::KEY_Q});
    shortcut.activated().connect(&gui, [&] { activations++; });
    auto press = [&] {
        activations = 0;
        EXPECT_TRUE(pressKey(&gui, PlatformKey::KEY_Q));
        return activations;
    };

    canvas.takesKeys = true;
    EXPECT_EQ(press(), 1);
    child.setFocus();
    EXPECT_EQ(press(), 0);
    canvas.takesKeys = false;
    EXPECT_EQ(press(), 1);
    child.takesKeys = true;
    EXPECT_EQ(press(), 0);
}

UNIT_TEST(Gui, ShortcutsOfPages) {
    // A shortcut should act while its widget is live, so not under a modal page and not on a hidden or a disabled one.
    // Of two for the same key the first one should act.
    TestGui gui;
    CanvasWidget game, book, menu;
    gui.root()->addChild(&game);
    gui.root()->addChild(&book);
    gui.root()->addChild(&menu);
    gui.root()->setModal(&menu, true);
    menu.setVisible(false);
    std::string activated;
    Shortcut quests(&game), gameRest(&game), bookRest(&book), menuSave(&menu);
    for (auto [shortcut, key, name] : {std::tuple(&quests, PlatformKey::KEY_Q, 'q'), std::tuple(&gameRest, PlatformKey::KEY_R, 'g'),
                                          std::tuple(&bookRest, PlatformKey::KEY_R, 'b'), std::tuple(&menuSave, PlatformKey::KEY_S, 's')}) {
        shortcut->setActions({key});
        shortcut->activated().connect(&gui, [&activated, name] { activated += name; });
    }
    auto press = [&](PlatformKey key) {
        activated.clear();
        bool taken = pressKey(&gui, key);
        EXPECT_EQ(taken, !activated.empty());
        return activated;
    };

    EXPECT_EQ(press(PlatformKey::KEY_Q), "q");
    EXPECT_EQ(press(PlatformKey::KEY_R), "g");
    game.setEnabled(false);
    EXPECT_EQ(press(PlatformKey::KEY_R), "b");
    EXPECT_EQ(press(PlatformKey::KEY_Q), "");
    game.setEnabled(true);
    EXPECT_EQ(press(PlatformKey::KEY_S), "");
    menu.setVisible(true);
    EXPECT_EQ(press(PlatformKey::KEY_Q), "");
    EXPECT_EQ(press(PlatformKey::KEY_R), "");
    EXPECT_EQ(press(PlatformKey::KEY_S), "s");
}

UNIT_TEST(Gui, SharedKey) {
    // A key that two live shortcuts share should activate the first one, and its first press should log a warning that
    // names the widgets of both.
    RecordingSink sink;
    Logger logger(LOG_WARNING, &sink);
    TestGui gui;
    CanvasWidget game, book;
    game.setId("Game");
    book.setId("Book");
    gui.root()->addChild(&game);
    gui.root()->addChild(&book);
    std::string activated;
    Shortcut gameRest(&game), bookRest(&book);
    for (auto [shortcut, name] : {std::pair(&gameRest, 'g'), std::pair(&bookRest, 'b')}) {
        shortcut->setActions({PlatformKey::KEY_R});
        shortcut->activated().connect(&gui, [&activated, name] { activated += name; });
    }

    pressKey(&gui, PlatformKey::KEY_R);
    pressKey(&gui, PlatformKey::KEY_R);
    EXPECT_EQ(activated, "gg");
    ASSERT_EQ(sink.messages.size(), 1);
    EXPECT_EQ(sink.messages[0].first, LOG_WARNING);
    for (std::string_view word : {"'R'", "'Game'", "'Book'"})
        EXPECT_TRUE(sink.messages[0].second.contains(word)) << sink.messages[0].second;

    game.setEnabled(false);
    pressKey(&gui, PlatformKey::KEY_R);
    EXPECT_EQ(activated, "ggb");
    EXPECT_EQ(sink.messages.size(), 1);
}

UNIT_TEST(Gui, FallbackShortcut) {
    // A fallback that comes first in the tree should leave its key to a shortcut that isn't one, without a logged
    // clash. Two fallbacks should still clash.
    RecordingSink sink;
    Logger logger(LOG_WARNING, &sink);
    TestGui gui;
    CanvasWidget column, page;
    gui.root()->addChild(&column);
    gui.root()->addChild(&page);
    std::string activated;
    Shortcut spellbook(&column), calendar(&column), stats(&page);
    for (auto [shortcut, name] : {std::pair(&spellbook, 'b'), std::pair(&calendar, 'c'), std::pair(&stats, 's')}) {
        shortcut->setActions({PlatformKey::KEY_C});
        shortcut->activated().connect(&gui, [&activated, name] { activated += name; });
    }
    spellbook.setFallback(true);
    calendar.setFallback(true);

    pressKey(&gui, PlatformKey::KEY_C);
    EXPECT_EQ(activated, "s");
    EXPECT_TRUE(sink.messages.empty());

    page.setEnabled(false);
    pressKey(&gui, PlatformKey::KEY_C);
    EXPECT_EQ(activated, "sb");
    EXPECT_EQ(sink.messages.size(), 1);
}

UNIT_TEST(Gui, KeyRelease) {
    // A release should be taken when its press was, and so should the presses that the system repeats in between, which
    // shouldn't activate anything.
    TestGui gui;
    Shortcut shortcut(gui.root());
    shortcut.setActions({PlatformKey::KEY_R});
    shortcut.setRepeat(true);
    int activations = 0;
    shortcut.activated().connect(&gui, [&] { activations++; });

    for (bool taken : {true, false}) {
        gui.root()->setEnabled(taken);
        PlatformKey key = PlatformKey::KEY_R;
        EXPECT_EQ(sendKey(&gui, EVENT_KEY_PRESS, key), taken);
        EXPECT_EQ(sendKey(&gui, EVENT_KEY_PRESS, key, true), taken);
        EXPECT_EQ(sendKey(&gui, EVENT_KEY_RELEASE, key), taken);
        EXPECT_FALSE(sendKey(&gui, EVENT_KEY_RELEASE, key));
        EXPECT_EQ(activations, 1); // By the first press, while the shortcut was enabled.
    }
}

UNIT_TEST(Gui, FocusHistory) {
    // The focus should be with the live widget that asked for it last, so that it comes back by itself when a page over
    // that widget closes, or when the widget is shown or enabled again. Each change should be told before the call that
    // made it returns, and nothing else should be.
    TestGui gui;
    CanvasWidget house, menu;
    gui.root()->addChild(&house);
    gui.root()->addChild(&menu);
    menu.setVisible(false);
    Widget exit, topic, menuButton;
    house.addChild(&exit, {0, 0});
    house.addChild(&topic, {0, 0});
    menu.addChild(&menuButton, {0, 0});
    std::vector<Widget *> focused;
    gui.focusChanged().connect(&gui, [&] { focused.push_back(gui.focusWidget()); });
    auto focusAfter = [&](const std::function<void()> &call) {
        focused.clear();
        call();
        return focused;
    };
    using Widgets = std::vector<Widget *>;

    EXPECT_EQ(gui.focusWidget(), nullptr);
    EXPECT_EQ(focusAfter([&] { exit.setFocus(); }), Widgets({&exit}));
    EXPECT_EQ(focusAfter([&] { topic.setFocus(); }), Widgets({&topic}));
    EXPECT_EQ(focusAfter([&] { topic.setFocus(); }), Widgets());
    EXPECT_EQ(focusAfter([&] { menuButton.setFocus(); }), Widgets());
    EXPECT_EQ(focusAfter([&] { menu.setVisible(true); }), Widgets({&menuButton}));
    EXPECT_EQ(focusAfter([&] { menuButton.setEnabled(false); }), Widgets({&topic}));
    EXPECT_EQ(focusAfter([&] { gui.root()->setModal(&menu, true); }), Widgets({nullptr}));
    EXPECT_EQ(focusAfter([&] { menu.setVisible(false); }), Widgets({&topic}));
    EXPECT_EQ(focusAfter([&] { topic.setVisible(false); }), Widgets({&exit}));
    EXPECT_EQ(focusAfter([&] { topic.setVisible(true); }), Widgets({&topic}));
    EXPECT_EQ(focusAfter([&] { exit.setFocus(); }), Widgets({&exit}));
}

UNIT_TEST(Gui, FocusLifetime) {
    // The focus should leave a widget that is destroyed, and one whose container leaves the tree or is destroyed. A
    // destructor should tell nothing, the change should be told with the next layout then.
    TestGui gui;
    CanvasWidget canvas;
    gui.root()->addChild(&canvas);
    Widget last;
    canvas.addChild(&last, {0, 0});
    last.setFocus();
    std::vector<Widget *> focused;
    gui.focusChanged().connect(&gui, [&] { focused.push_back(gui.focusWidget()); });

    {
        Widget child;
        canvas.addChild(&child, {0, 0});
        child.setFocus();
        EXPECT_EQ(gui.focusWidget(), &child);
        focused.clear();
    }
    EXPECT_EQ(gui.focusWidget(), &last);
    EXPECT_TRUE(focused.empty());
    gui.layoutIfDirty();
    EXPECT_EQ(focused, std::vector<Widget *>({&last}));

    Widget nested;
    {
        CanvasWidget inner;
        canvas.addChild(&inner, {0, 0});
        inner.addChild(&nested, {0, 0});
        nested.setFocus();
        EXPECT_EQ(gui.focusWidget(), &nested);
    }
    EXPECT_EQ(gui.focusWidget(), &last);
    gui.layoutIfDirty();

    focused.clear();
    gui.root()->removeChild(&canvas);
    EXPECT_EQ(focused, std::vector<Widget *>({nullptr}));
    gui.root()->addChild(&canvas);
    EXPECT_EQ(gui.focusWidget(), nullptr);
}

UNIT_TEST(Gui, Hover) {
    // The widget under the mouse should be told as the hovered one once, however long the mouse stays there. When the
    // mouse stands still, it should be told once a layout brings another widget under it, and at once when the hovered
    // one is hidden or taken out of its container.
    TestGui gui;
    CanvasWidget canvas;
    canvas.setFixedSize({200, 50});
    gui.root()->addChild(&canvas);
    Button first, second;
    for (Button *button : {&first, &second})
        button->setFixedSize({20, 20});
    canvas.addChild(&first, {0, 0});
    canvas.addChild(&second, {40, 0});
    gui.layoutIfDirty();
    std::vector<Widget *> hovered;
    gui.hoverChanged().connect(&gui, [&] { hovered.push_back(gui.hoverWidget()); });

    for (int x : {0, 0, 40, 20, 0, 0})
        sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {x + 10, 10});
    EXPECT_EQ(hovered, std::vector<Widget *>({&first, &second, &canvas, &first}));
    canvas.moveChild(&first, {0, 30});
    gui.layoutIfDirty();
    EXPECT_EQ(hovered.back(), &canvas);
    EXPECT_EQ(gui.hoverWidget(), &canvas);

    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {50, 10});
    hovered.clear();
    second.setVisible(false);
    EXPECT_EQ(hovered, std::vector<Widget *>({&canvas}));
    second.setVisible(true);
    gui.layoutIfDirty();
    EXPECT_EQ(hovered, std::vector<Widget *>({&canvas, &second}));
    canvas.removeChild(&second);
    EXPECT_EQ(hovered, std::vector<Widget *>({&canvas, &second, &canvas}));
}

UNIT_TEST(Gui, Release) {
    // A release should be taken when its press was, also when the press closed the screen of its widget, and left to
    // the next handler otherwise.
    TestGui gui;
    auto screen = std::make_unique<CanvasWidget>();
    Button close;
    screen->setBackgroundTransparentForMouseEvents(true);
    close.setFixedSize({20, 20});
    close.clicked().connect(&gui, [&] { screen.reset(); });
    gui.root()->addChild(screen.get());
    screen->addChild(&close, {0, 0});
    gui.layoutIfDirty();

    EXPECT_FALSE(sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, {100, 100}));
    EXPECT_FALSE(sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, {10, 10}));
    EXPECT_TRUE(sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, {10, 10}));
    EXPECT_EQ(screen, nullptr);
    EXPECT_FALSE(sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_RIGHT, {10, 10}));
    EXPECT_TRUE(sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, {10, 10}));
}

UNIT_TEST(Gui, Swipe) {
    // A swipe should go on in the widget that it started in when the mouse leaves it. When that widget is gone, no
    // other one should get the rest of the swipe.
    TestGui gui;
    CanvasWidget canvas;
    SwipeRecorder left, right;
    gui.root()->addChild(&canvas);
    canvas.addChild(&left, {0, 0, 100, 100});
    canvas.addChild(&right, {100, 0, 100, 100});
    gui.layoutIfDirty();

    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {50, 50});
    EXPECT_TRUE(swipe(&gui, 1, true));
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {150, 50});
    EXPECT_TRUE(swipe(&gui, 2, false));
    canvas.removeChild(&left);
    EXPECT_TRUE(swipe(&gui, 3, false));
    EXPECT_TRUE(swipe(&gui, 4, true));

    EXPECT_EQ(left.distances, std::vector<float>({1, 2}));
    EXPECT_EQ(right.distances, std::vector<float>({4}));
}

UNIT_TEST(Gui, GrabWhileNotLive) {
    // A press should go to the modal page that opened while a button under it was held, also with another button still
    // down.
    TestGui gui;
    CanvasWidget game, movie;
    Button topic, skip;
    std::string clicks;
    for (auto [page, button, name] : {std::tuple(&game, &topic, 't'), std::tuple(&movie, &skip, 's')}) {
        button->setFixedSize({20, 20});
        button->clicked().connect(&gui, [&clicks, name] { clicks += name; });
        gui.root()->addChild(page);
        page->addChild(button, {0, 0});
    }
    gui.root()->setModal(&movie, true);
    movie.setVisible(false);
    topic.clicked().connect(&gui, [&] { movie.setVisible(true); });
    gui.layoutIfDirty();

    sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, {10, 10});
    sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_RIGHT, {10, 10});
    gui.layoutIfDirty();
    sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, {10, 10});
    sendMouse(&gui, EVENT_MOUSE_BUTTON_PRESS, BUTTON_LEFT, {10, 10});

    EXPECT_EQ(clicks, "ts");
}

UNIT_TEST(Gui, DoubleClick) {
    // The second press of a double click should count as one only on the widget of the first press, and not on its
    // neighbor or on a page that the first one opened. The third press in a row should start over.
    TestGui gui;
    CanvasWidget menu, list;
    Button load, slot, otherSlot;
    std::string clicks;
    for (auto [page, button, x, name] : {std::tuple(&menu, &load, 0, 'm'), std::tuple(&list, &slot, 0, 's'), std::tuple(&list, &otherSlot, 20, 'o')}) {
        button->setFixedSize({20, 20});
        button->clicked().connect(&gui, [&clicks, name] { clicks += name; });
        button->doubleClicked().connect(&gui, [&clicks] { clicks += '2'; });
        page->addChild(button, {x, 0});
    }
    gui.root()->addChild(&menu);
    gui.root()->addChild(&list);
    list.setVisible(false);
    load.clicked().connect(&gui, [&] { list.setVisible(true); });
    gui.layoutIfDirty();

    for (int press = 0; press < 6; press++) {
        PlatformMouseEvent event;
        event.type = EVENT_MOUSE_BUTTON_PRESS;
        event.button = BUTTON_LEFT;
        event.buttons = BUTTON_LEFT;
        event.pos = Pointi(press >= 4 ? 30 : 10, 10);
        event.isDoubleClick = press > 0;
        gui.event(&event);
        sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, event.pos);
        gui.layoutIfDirty();
    }

    EXPECT_EQ(clicks, "mss2soo2");
}

UNIT_TEST(Gui, DoubleClickOnGoneButton) {
    // A button that the second click of a double click destroys or hides should emit no double click.
    for (bool isDestroyed : {false, true}) {
        TestGui gui;
        auto button = std::make_unique<Button>();
        int clicks = 0;
        bool isDoubleClicked = false;
        button->setFixedSize({20, 20});
        button->doubleClicked().connect(&gui, [&] { isDoubleClicked = true; });
        button->clicked().connect(&gui, [&] {
            if (++clicks < 2)
                return;
            if (isDestroyed) {
                button.reset();
            } else {
                button->setVisible(false);
            }
        });
        gui.root()->addChild(button.get());
        gui.layoutIfDirty();

        for (bool isDoubleClick : {false, true}) {
            PlatformMouseEvent event;
            event.type = EVENT_MOUSE_BUTTON_PRESS;
            event.button = BUTTON_LEFT;
            event.buttons = BUTTON_LEFT;
            event.pos = Pointi(10, 10);
            event.isDoubleClick = isDoubleClick;
            gui.event(&event);
            sendMouse(&gui, EVENT_MOUSE_BUTTON_RELEASE, BUTTON_LEFT, event.pos);
        }

        EXPECT_EQ(clicks, 2);
        EXPECT_FALSE(isDoubleClicked);
    }
}

UNIT_TEST(Gui, MouseOfPages) {
    // The mouse should go to the topmost page that has a widget there. A modal page should keep it from the pages under
    // it, also beside its own widgets, and a disabled page should give it to nobody.
    TestGui gui;
    CanvasWidget game, conversation, menu;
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
        gui.layoutIfDirty();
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

class LayoutCounter : public Widget {
 public:
    explicit LayoutCounter(int *count) : _count(count) {}

    virtual void placed() override {
        ++*_count;
    }

 private:
    int *_count = nullptr;
};

UNIT_TEST(Gui, LayoutIfDirty) {
    // The tree should be laid out the first time, after a page was added, removed, shown or hidden, after a widget
    // changed its size, and when the window has another size, and not otherwise.
    TestGui gui;
    CanvasWidget base;
    std::unique_ptr<CanvasWidget> over;
    Button button;
    int layouts = 0;
    LayoutCounter counter(&layouts);
    gui.root()->addChild(&counter);
    gui.root()->addChild(&base);
    base.addChild(&button, {0, 0});
    auto layoutsAfter = [&](const std::function<void()> &change) {
        layouts = 0;
        change();
        for (int i = 0; i < 2; i++)
            gui.layoutIfDirty();
        return layouts;
    };

    EXPECT_EQ(layoutsAfter([] {}), 1);
    EXPECT_EQ(layoutsAfter([] {}), 0);
    EXPECT_EQ(layoutsAfter([&] { over = std::make_unique<CanvasWidget>(); gui.root()->addChild(over.get()); }), 1);
    EXPECT_EQ(layoutsAfter([&] { over->setVisible(false); }), 1);
    EXPECT_EQ(layoutsAfter([&] { over->setVisible(true); }), 1);
    EXPECT_EQ(layoutsAfter([&] { over.reset(); }), 1);
    EXPECT_EQ(layoutsAfter([&] { button.setFixedSize({20, 20}); }), 1);
    EXPECT_EQ(layoutsAfter([&] { gui.resize({1280, 720}); }), 1);
    EXPECT_EQ(gui.root()->rect(), Recti(0, 0, 1280, 720));
}

UNIT_TEST(Gui, Scale) {
    // The tree should be scaled by the largest step at which the given widget fits the window, and by less than the
    // smallest one in a window that's too small for it. An empty window should change nothing.
    TestGui gui;
    CanvasWidget page;
    page.setFixedSize({640, 480});
    gui.root()->addChild(&page);
    gui.setScale(std::vector({1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 3.0f, 4.0f}), &page);
    auto scaleFor = [&](Sizei window) {
        gui.resize(window);
        gui.layoutIfDirty();
        return gui.scaleFactor();
    };

    std::vector<float> scales;
    for (Sizei window : {Sizei(640, 480), Sizei(799, 600), Sizei(800, 600), Sizei(1366, 768), Sizei(1440, 900), Sizei(1920, 1080),
                         Sizei(2560, 1440), Sizei(5120, 2880), Sizei(320, 480), Sizei(320, 0)})
        scales.push_back(scaleFor(window));
    EXPECT_EQ(scales, std::vector({1.0f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 3.0f, 4.0f, 0.5f, 0.5f}));
    EXPECT_EQ(scaleFor({1366, 768}), 1.5f);
    page.setFixedSize({1000, 480});
    EXPECT_EQ(scaleFor({1366, 768}), 1.25f);
}

UNIT_TEST(Gui, ScaleOfPages) {
    // The scale should be the last one set for a page that's shown, wherever the page is in the stack. Once that page
    // is hidden or destroyed the one set before it should count again. A page without a scale should have no say.
    TestGui gui;
    CanvasWidget game, popup;
    std::unique_ptr<CanvasWidget> arcomage = std::make_unique<CanvasWidget>();
    game.setFixedSize({640, 480});
    popup.setFixedSize({900, 900});
    arcomage->setFixedSize({640, 480});
    for (Widget *page : std::initializer_list<Widget *>{arcomage.get(), &game, &popup})
        gui.root()->addChild(page);
    gui.setScale(std::vector({1.0f, 1.5f, 2.0f}), &game);
    gui.setScale(std::vector({1.0f, 2.0f}), arcomage.get());
    gui.resize({1000, 750});
    auto scaleAfter = [&](const std::function<void()> &change) {
        change();
        gui.layoutIfDirty();
        return gui.scaleFactor();
    };

    EXPECT_EQ(scaleAfter([] {}), 1.0f);
    EXPECT_EQ(scaleAfter([&] { arcomage->setVisible(false); }), 1.5f);
    EXPECT_EQ(scaleAfter([&] { arcomage->setVisible(true); }), 1.0f);
    EXPECT_EQ(scaleAfter([&] { arcomage.reset(); }), 1.5f);
}

UNIT_TEST(Gui, PlacedWidgets) {
    // The mouse should hit only what the last frame drew, and not a widget that was added or shown since, or whose
    // cover is gone since. The keys shouldn't wait for a frame.
    TestGui gui;
    CanvasWidget screen;
    Button button;
    int clicks = 0;
    button.setFixedSize({20, 20});
    button.setActions({PlatformKey::KEY_R});
    button.clicked().connect(&gui, [&] { clicks++; });
    gui.root()->addChild(&screen);
    auto clicksOf = [&](const std::function<void()> &input) {
        clicks = 0;
        input();
        return clicks;
    };
    auto mouse = [&] { click(&gui, BUTTON_LEFT, {10, 10}); };
    auto key = [&] { pressKey(&gui, PlatformKey::KEY_R); };

    gui.layoutIfDirty();
    screen.addChild(&button, {0, 0});
    EXPECT_EQ(clicksOf(mouse), 0);
    EXPECT_EQ(clicksOf(key), 1);
    gui.layoutIfDirty();
    EXPECT_EQ(clicksOf(mouse), 1);
    button.setVisible(false);
    gui.layoutIfDirty();
    button.setVisible(true);
    EXPECT_EQ(clicksOf(mouse), 0);

    Widget cover;
    cover.setTransparentForMouseEvents(true);
    gui.root()->addChild(&cover);
    gui.root()->setOpaque(&cover, true);
    gui.layoutIfDirty();
    EXPECT_EQ(clicksOf(mouse), 0);
    gui.root()->setOpaque(&cover, false);
    EXPECT_EQ(clicksOf(mouse), 0);
    EXPECT_EQ(clicksOf(key), 1);
    gui.layoutIfDirty();
    EXPECT_EQ(clicksOf(mouse), 1);
}

UNIT_TEST(Gui, DeleteLater) {
    // An object given away in a handler should be alive until the handler is done, also when the handler sends an event
    // itself, and one given away outside a handler until the next event, timer or update.
    class Screen : public SignalEndpoint {
     public:
        explicit Screen(std::string *log) : _log(log) {}
        virtual ~Screen() override {
            *_log += 'd';
        }

     private:
        std::string *_log;
    };
    TestGui gui;
    Shortcut shortcut(gui.root());
    std::string log;
    shortcut.setActions({PlatformKey::KEY_Q});
    shortcut.activated().connect(&gui, [&] {
        gui.deleteLater(std::make_unique<Screen>(&log));
        pressKey(&gui, PlatformKey::KEY_A);
        log += 'h';
    });

    pressKey(&gui, PlatformKey::KEY_Q);
    EXPECT_EQ(log, "hd");
    gui.deleteLater(std::make_unique<Screen>(&log));
    EXPECT_EQ(log, "hd");
    gui.update();
    EXPECT_EQ(log, "hdd");
}

UNIT_TEST(Gui, HeldKey) {
    // A held key should activate a shortcut that repeats again after a delay and then at a steady rate, until it's
    // released or the window loses the focus.
    TestGui gui;
    Shortcut shortcut(gui.root());
    int activations = 0;
    shortcut.setActions({PlatformKey::KEY_Q});
    shortcut.setRepeat(true);
    shortcut.activated().connect(&gui, [&] { activations++; });
    auto activationsAfter = [&](std::initializer_list<int> waits) {
        for (int milliseconds : waits)
            gui.wait(milliseconds);
        return activations;
    };
    PlatformWindowEvent deactivate;
    deactivate.type = EVENT_WINDOW_DEACTIVATE;

    pressKey(&gui, PlatformKey::KEY_Q);
    EXPECT_EQ(activationsAfter({450}), 1);
    EXPECT_EQ(activationsAfter({100}), 2);
    EXPECT_EQ(activationsAfter({10}), 2); // The next one isn't due yet.
    EXPECT_EQ(activationsAfter({90, 100}), 4);
    sendKey(&gui, EVENT_KEY_RELEASE, PlatformKey::KEY_Q);
    EXPECT_EQ(activationsAfter({1000}), 4);
    pressKey(&gui, PlatformKey::KEY_Q);
    gui.event(&deactivate);
    EXPECT_EQ(activationsAfter({1000}), 5); // By the press alone.
}
