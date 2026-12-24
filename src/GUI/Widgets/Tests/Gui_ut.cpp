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
#include "GUI/Widgets/Layer.h"
#include "GUI/Widgets/Shortcut.h"
#include "GUI/Widgets/Widget.h"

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
    Layer layer(&gui);
    PanelKeyRecorder outer;
    PanelKeyRecorder inner;
    KeyRecorder child;
    layer.root().addChild(&outer.layoutBox(), 0, 0);
    layer.addWidget(&outer);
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
    Layer layer(&gui);
    PanelKeyRecorder panel;
    KeyRecorder child;
    layer.root().addChild(&panel.layoutBox(), 0, 0);
    layer.addWidget(&panel);
    panel.addChild(&child, {0, 0});
    int activations = 0;
    Shortcut shortcut(&panel);
    shortcut.setActions({INPUT_ACTION_OPEN_QUESTS});
    shortcut.activated().connect(&layer, [&] { activations++; });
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
    // A key should activate the shortcut of the topmost shown layer that has one for it, the layer's own or a widget's,
    // down to the first modal layer. Two shortcuts of one layer for the key should both stay still, and the key should
    // go no further. When one of the two yields to the other, that one should act. A key that the text being typed took
    // or that the top layer wants should skip the shortcuts. The top layer should get what nothing else takes, and
    // Escape should press Escape there, once for a held key.
    Gui gui;
    Layer bottom(&gui), top(&bottom);
    CanvasPanel bottomPanel, topPanel;
    bottom.root().addChild(&bottomPanel.layoutBox(), 0, 0);
    bottom.root().addChild(&topPanel.layoutBox(), 0, 0);
    bottom.addWidget(&bottomPanel);
    top.addWidget(&topPanel);
    std::string activated;
    Shortcut bottomQuests(&bottom), bottomRest(&bottomPanel), topRest(&topPanel);
    for (auto [shortcut, action, name] : {std::tuple(&bottomQuests, INPUT_ACTION_OPEN_QUESTS, 'q'), std::tuple(&bottomRest, INPUT_ACTION_REST, 'b'),
                                          std::tuple(&topRest, INPUT_ACTION_REST, 't')}) {
        shortcut->setActions({action});
        shortcut->activated().connect(&bottom, [&activated, name] { activated += name; });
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
    top.setShortcutOverride([](const WidgetKeyEvent &event) { return true; });
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), std::pair(false, std::string()));
    top.setShortcutOverride({});
    top.setModal(true);
    EXPECT_EQ(press(INPUT_ACTION_OPEN_QUESTS), std::pair(false, std::string()));
    top.setVisible(false);
    EXPECT_EQ(press(INPUT_ACTION_REST), std::pair(false, std::string()));
    top.setVisible(true);

    std::string escaped;
    bottom.escapePressed().connect(&bottom, [&] { escaped += 'b'; });
    top.escapePressed().connect(&top, [&] { escaped += 't'; });
    EXPECT_TRUE(press(INPUT_ACTION_ESCAPE).first);
    EXPECT_FALSE(press(INPUT_ACTION_ESCAPE, true).first);
    EXPECT_EQ(escaped, ""); // The signal is deferred.
    deferredCalls().runAll();
    EXPECT_EQ(escaped, "t");
}

UNIT_TEST(Gui, HeldKey) {
    // A held key should activate a shortcut again only the way the shortcut repeats, with the presses that the system
    // repeats or with the game's. It shouldn't reach a shortcut of a layer below that repeats the other way, and the
    // game's repeats should do nothing for a key that the top layer wants.
    Gui gui;
    Layer bottom(&gui), top(&bottom);
    std::string activated;
    Shortcut bottomRest(&bottom), topRest(&top);
    for (auto [shortcut, name] : {std::pair(&bottomRest, 'b'), std::pair(&topRest, 't')}) {
        shortcut->setActions({INPUT_ACTION_REST});
        shortcut->activated().connect(&bottom, [&activated, name] { activated += name; });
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
    top.setShortcutOverride([](const WidgetKeyEvent &event) { return true; });
    EXPECT_EQ(repeats(), std::pair(std::string(), std::string()));
}

UNIT_TEST(Gui, TakesInput) {
    // The keys, the mouse presses and the turns of the wheel should reach neither the widgets nor the shortcuts nor the
    // top layer while that takes no input. The caller should see them as taken.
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
    Gui gui;
    Layer layer(&gui);
    bool busy = false;
    std::string log;
    layer.setTakesInput([&] { return !busy; });
    layer.setKeyHandler([&](const WidgetKeyEvent &event) {
        log += 'K';
        return false;
    });
    Recorder widget(&log);
    layer.root().addChild(&widget.box(), 0, 0);
    layer.addWidget(&widget);
    widget.setFocus();
    Shortcut rest(&layer);
    rest.setActions({INPUT_ACTION_REST});
    rest.setRepeat(SHORTCUT_REPEAT_HELD);
    rest.activated().connect(&layer, [&] { log += 's'; });
    gui.layout({.size = {10, 10}});
    WidgetKeyEvent restKey = {.key = keyboardActionMapping->keyFor(INPUT_ACTION_REST)};
    auto input = [&] {
        // Whether each of the events was taken, and what they did.
        std::vector<bool> taken = {gui.mousePress(BUTTON_LEFT, {5, 5}), gui.wheel({.position = {5, 5}}),
                                   gui.keyPress({.key = PlatformKey::KEY_NONE}), gui.keyPress(restKey)};
        gui.repeatHeldKey(restKey);
        return std::pair(taken, std::exchange(log, {}));
    };

    EXPECT_EQ(input(), std::pair(std::vector({false, false, false, true}), std::string("mwkKss")));
    busy = true;
    EXPECT_EQ(input(), std::pair(std::vector({true, true, true, true}), std::string()));
}

UNIT_TEST(Gui, FocusLifetime) {
    // The focus should go away with its widget, with a panel above it that leaves the layer, leaves its panel or is
    // destroyed, and when the widget or a panel above it is hidden or stops taking input. A widget that takes no input
    // shouldn't take the focus.
    Gui gui;
    Layer layer(&gui);
    CanvasPanel panel;
    layer.root().addChild(&panel.layoutBox(), 0, 0);
    layer.addWidget(&panel);

    {
        KeyRecorder child;
        panel.addChild(&child, {0, 0});
        child.setFocus();
        EXPECT_EQ(gui.focusWidget(), &child);
    }
    EXPECT_EQ(gui.focusWidget(), nullptr);

    KeyRecorder first;
    panel.addChild(&first, {0, 0});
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
        EXPECT_EQ(gui.focusWidget(), &orphan);
    }
    EXPECT_EQ(gui.focusWidget(), nullptr);

    first.setFocus();
    layer.removeWidget(&panel);
    EXPECT_EQ(gui.focusWidget(), nullptr);
}

UNIT_TEST(Gui, LayerFocus) {
    // Each layer should keep its focus widget, the keys should go to the top layer's, and a layer that is the top one
    // again should have its focus widget back. A focus widget that leaves its layer should go.
    Gui gui;
    Layer house(&gui), menu(&house);
    CanvasPanel conversation;
    CanvasPanel menuPanel;
    menu.setVisible(false);
    house.root().addChild(&conversation.layoutBox(), 0, 0);
    house.root().addChild(&menuPanel.layoutBox(), 0, 0);
    house.addWidget(&conversation);
    menu.addWidget(&menuPanel);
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
    EXPECT_TRUE(gui.keyPress({.key = PlatformKey::KEY_A}));
    menu.setVisible(false);
    EXPECT_EQ(gui.focusWidget(), &topic);
    EXPECT_TRUE(gui.keyPress({.key = PlatformKey::KEY_B}));
    menu.removeWidget(&menuPanel);

    using Keys = std::vector<PlatformKey>;
    EXPECT_EQ(menuButton.keys, Keys({PlatformKey::KEY_A}));
    EXPECT_EQ(topic.keys, Keys({PlatformKey::KEY_B}));
    EXPECT_EQ(menu.focusWidget(), nullptr);
    EXPECT_EQ(gui.focusWidget(), &topic);
}

UNIT_TEST(Gui, Hover) {
    // The mouse coming over a button should tell the button once, however long the mouse stays there.
    Gui gui;
    Layer layer(&gui);
    CanvasPanel panel;
    panel.setSize({200, 50});
    layer.root().addChild(&panel.layoutBox(), 0, 0);
    layer.addWidget(&panel);
    Button first, second;
    for (Button *button : {&first, &second})
        button->setSize({20, 20});
    panel.addChild(&first, {0, 0});
    panel.addChild(&second, {40, 0});
    gui.layout({.size = {640, 480}});
    auto at = [&](int x) { return panel.rect().topLeft() + Pointi(x + 10, 10); };
    int firstHovers = 0;
    first.hovered().connect(&layer, [&] { firstHovers++; });

    for (int x : {0, 0, 40, 0, 0})
        gui.mouseMove(at(x), {});

    EXPECT_EQ(firstHovers, 2);
}

UNIT_TEST(Gui, LayerOrder) {
    // The mouse should go to the topmost shown layer's widget, also where a layer under it got a widget after the layer
    // over it did.
    Gui gui;
    Layer bottom(&gui), top(&bottom);
    Button over, under;
    for (Button *button : {&over, &under}) {
        button->setSize({20, 20});
        bottom.root().addChild(&button->box(), 0, 0);
    }
    top.addWidget(&over);
    bottom.addWidget(&under);
    gui.layout({.size = {640, 480}});

    EXPECT_EQ(gui.widgetAt({5, 5}), &over);
    top.setVisible(false);
    EXPECT_EQ(gui.widgetAt({5, 5}), &under);
}

UNIT_TEST(Gui, MouseBlockers) {
    // A shown layer with widgets should keep the mouse from the layers under it, also beside its widgets, unless it's a
    // part of the layer under it. A hidden layer and one without widgets should take nothing from the others.
    Gui gui;
    Layer screen(&gui), house(&screen), conversation(&screen), menu(&screen);
    conversation.setPartOfLayerBelow(true);
    menu.setVisible(false);
    std::array<Button, 4> buttons;
    for (int i = 0; i < 4; i++) {
        buttons[i].setSize({20, 20});
        screen.root().addChild(&buttons[i].box(), 0, i);
    }
    screen.addWidget(&buttons[0]);
    house.addWidget(&buttons[1]);
    conversation.addWidget(&buttons[2]);
    auto taking = [&] {
        // Indices of the buttons that take the mouse.
        gui.layout({.size = {640, 480}});
        std::vector<int> result;
        for (int i = 0; i < 4; i++)
            if (gui.widgetAt(buttons[i].rect().center()) == &buttons[i])
                result.push_back(i);
        return result;
    };

    EXPECT_EQ(taking(), std::vector({1, 2}));
    menu.addWidget(&buttons[3]);
    EXPECT_EQ(taking(), std::vector({1, 2}));
    menu.setVisible(true);
    EXPECT_EQ(taking(), std::vector({3}));
    menu.removeWidget(&buttons[3]);
    EXPECT_EQ(taking(), std::vector({1, 2}));
}

UNIT_TEST(Gui, MouseThroughLayer) {
    // A press should go through a layer that keeps the mouse from the layers under it only to the widget that this layer
    // lets through, also when a layer that is a part of it is on top.
    class Slot : public CanvasPanel {
     public:
        virtual bool mousePressEvent(const WidgetMouseEvent &event) override {
            presses.push_back(event.button);
            return true;
        }

        std::vector<PlatformMouseButton> presses;
    };
    Gui gui;
    Layer screen(&gui), book(&screen), part(&screen);
    CanvasPanel band, page, partPanel;
    Slot slot, otherSlot;
    Button portrait;
    book.setMouseThrough([&](const Widget *widget) { return widget == &slot; });
    part.setPartOfLayerBelow(true);
    screen.root().addChild(&band.layoutBox(), 0, 0);
    screen.root().addChild(&page.layoutBox(), 1, 0);
    screen.root().addChild(&partPanel.layoutBox(), 2, 0);
    screen.addWidget(&band);
    book.addWidget(&page);
    part.addWidget(&partPanel);
    band.setSize({200, 50});
    for (Slot *child : {&slot, &otherSlot})
        child->setSize({50, 50});
    band.addChild(&slot, {0, 0});
    band.addChild(&otherSlot, {100, 0});
    portrait.setSize({20, 20});
    slot.addChild(&portrait, {0, 0});
    gui.layout({.size = {640, 480}});

    EXPECT_EQ(gui.widgetAt(portrait.rect().center()), &slot);
    for (Slot *child : {&slot, &otherSlot}) {
        gui.mousePress(BUTTON_LEFT, child->rect().topLeft() + Pointi(5, 5));
        gui.mouseRelease(BUTTON_LEFT, child->rect().topLeft() + Pointi(5, 5));
    }
    EXPECT_EQ(slot.presses, std::vector({BUTTON_LEFT}));
    EXPECT_TRUE(otherSlot.presses.empty());
}

UNIT_TEST(Gui, NeedsLayout) {
    // The layers on screen should need a layout before the first one, after a layer was added, removed, shown or hidden,
    // after a widget changed its size, after another base layer was laid out, and for another place of the interface in
    // the window.
    Gui gui;
    Layer base(&gui);
    std::unique_ptr<Layer> over;
    Button button;
    UiTransform transform = {.size = {640, 480}};
    EXPECT_TRUE(gui.needsLayout(transform));
    base.root().addChild(&button.box(), 0, 0);
    for (std::function<void()> change : std::initializer_list<std::function<void()>>{
             [&] { over = std::make_unique<Layer>(&base); }, [&] { over->setVisible(false); }, [&] { over->setVisible(true); },
             [&] { over.reset(); }, [&] { button.setSize({20, 20}); },
             [&] {
                 Layer other(&gui);
                 EXPECT_TRUE(gui.needsLayout(transform));
                 gui.layout(transform);
             }}) {
        gui.layout(transform);
        EXPECT_FALSE(gui.needsLayout(transform));
        change();
        EXPECT_TRUE(gui.needsLayout(transform));
    }
    gui.layout(transform);
    EXPECT_TRUE(gui.needsLayout({.size = {1280, 720}}));
}

UNIT_TEST(Gui, BaseLayers) {
    // Only the layers of the top layer's base layer should be on screen: be updated and painted, take the mouse and act
    // on keys. A widget should be told when its layers come on screen and leave it, and a base layer should come back on
    // screen with the layers over it, also when it's hidden itself.
    class PlacedWidget : public Button {
     public:
        virtual void paint() override { paints++; }
        virtual void placed() override { isPlaced = true; }
        virtual void unplaced() override { isPlaced = false; }

        int paints = 0;
        bool isPlaced = false;
    };
    Gui gui;
    Layer game(&gui), book(&game), arcomage(&gui);
    PlacedWidget page, board;
    Shortcut rest(&book);
    rest.setActions({INPUT_ACTION_REST});
    std::string log;
    rest.activated().connect(&book, [&] { log += 'r'; });
    book.updating().connect(&book, [&] { log += 'b'; });
    arcomage.updating().connect(&arcomage, [&] { log += 'a'; });
    for (auto [layer, widget] : {std::pair(&book, &page), std::pair(&arcomage, &board)}) {
        widget->setSize({20, 20});
        layer->root().addChild(&widget->box(), 0, 0);
        layer->addWidget(widget);
    }
    auto frame = [&] {
        // What the frame's update and the rest key did, and the widget that takes the mouse.
        log.clear();
        gui.updateWidgets();
        gui.layout({.size = {640, 480}});
        gui.paint();
        gui.keyPress({.key = keyboardActionMapping->keyFor(INPUT_ACTION_REST)});
        return std::pair(log, gui.widgetAt({5, 5}));
    };

    EXPECT_EQ(frame(), std::pair(std::string("a"), static_cast<Widget *>(&board)));
    EXPECT_EQ(gui.baseLayer(), &arcomage);
    EXPECT_FALSE(page.isPlaced);
    game.setVisible(false);
    arcomage.setVisible(false);
    EXPECT_EQ(frame(), std::pair(std::string("br"), static_cast<Widget *>(&page)));
    EXPECT_EQ(gui.baseLayer(), &game);
    EXPECT_EQ(gui.laidOutLayer(), &game);
    EXPECT_TRUE(page.isPlaced);
    EXPECT_FALSE(board.isPlaced);
    EXPECT_EQ(std::pair(page.paints, board.paints), std::pair(1, 1));
}

UNIT_TEST(Gui, PaintLayers) {
    // The widgets of the shown layers should be brought up to date and painted from the bottom layer up. Hidden widgets
    // shouldn't be painted. A layer with a painter should be painted by that.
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
    Gui gui;
    Layer screen(&gui), closed(&screen), menu(&screen);
    Recorder screenFirst("screen first"), screenSecond("screen second"), closedWidget("closed"), menuFirst("menu first"), menuSecond("menu second");
    for (auto [layer, widget] : {std::pair(&screen, &screenFirst), std::pair(&screen, &screenSecond), std::pair(&closed, &closedWidget),
                                 std::pair(&menu, &menuFirst), std::pair(&menu, &menuSecond)})
        layer->addWidget(widget);
    for (auto [layer, name] : {std::pair(&screen, "screen"), std::pair(&closed, "closed"), std::pair(&menu, "menu")})
        layer->updating().connect(layer, [name] { calls.push_back(std::string("update ") + name); });
    screen.setPainter([&] {
        calls.push_back("paint background");
        screen.paintWidgets();
    });
    closed.setVisible(false);
    menuFirst.setVisible(false);

    gui.updateWidgets();
    gui.layout({.size = {640, 480}});
    gui.paint();
    EXPECT_EQ(calls, std::vector<std::string>({"update screen", "update menu", "paint background", "paint screen first",
                                               "paint screen second", "paint menu second"}));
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
        Menu(std::unique_ptr<Layer> layer, std::function<void()> destroyed) :
            GUIWindow(WINDOW_GAME_MENU, {0, 0}, {0, 0}, std::move(layer)), widget(std::move(destroyed)) {}

        DestructionObserver widget;
    };
    const Widget *focus = nullptr;
    Gui gui;
    Layer house(&gui);
    Button topic;
    WindowPtr<Menu> menu = std::make_unique<Menu>(std::make_unique<Layer>(&house), [&] { focus = gui.focusWidget(); });
    house.addWidget(&topic);
    menu->layer()->addWidget(&menu->widget);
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
    Layer layer(&gui);
    CanvasPanel panel;
    layer.root().addChild(&panel.layoutBox(), 0, 0);
    layer.addWidget(&panel);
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
