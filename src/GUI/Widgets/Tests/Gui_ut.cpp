#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Widget.h"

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
    PanelKeyRecorder outer;
    PanelKeyRecorder inner;
    KeyRecorder child;
    gui.root().addChild(&outer.layoutBox(), 0, 0);
    gui.addWidget(&outer);
    outer.addChild(&inner, {0, 0});
    inner.addChild(&child, {0, 0});

    EXPECT_FALSE(gui.keyPress(PlatformKey::KEY_A));
    EXPECT_TRUE(child.keys.empty());

    child.setFocus();
    EXPECT_FALSE(gui.keyPress(PlatformKey::KEY_B));
    inner.takesKeys = true;
    EXPECT_TRUE(gui.keyPress(PlatformKey::KEY_C));

    using Keys = std::vector<PlatformKey>;
    EXPECT_EQ(child.keys, Keys({PlatformKey::KEY_B, PlatformKey::KEY_C}));
    EXPECT_EQ(inner.keys, Keys({PlatformKey::KEY_B, PlatformKey::KEY_C}));
    EXPECT_EQ(outer.keys, Keys({PlatformKey::KEY_B}));
}

UNIT_TEST(Gui, FocusLifetime) {
    // The focus should go away with its widget, with a panel above it that leaves the tree, and on `clearFocus()`.
    Gui gui;
    CanvasPanel panel;
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.addWidget(&panel);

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

    second.setFocus();
    gui.removeWidget(&panel);
    EXPECT_EQ(gui.focusWidget(), nullptr);
    EXPECT_FALSE(second.hasFocus());
}

UNIT_TEST(Gui, FocusUnderMouse) {
    // The mouse should move the focus to a shown sibling of the focus widget that takes it from the mouse that way,
    // where the sibling's hit rect holds the mouse, also under a widget drawn over it.
    Gui gui;
    CanvasPanel panel;
    CanvasPanel otherPanel;
    panel.setSize({200, 50});
    otherPanel.setSize({200, 50});
    gui.root().addChild(&panel.layoutBox(), 0, 0);
    gui.root().addChild(&otherPanel.layoutBox(), 1, 0);
    gui.addWidget(&panel);
    gui.addWidget(&otherPanel);

    Button first, covered, hidden, keysOnly, pressed, cover, elsewhere;
    for (Button *button : {&first, &covered, &hidden, &keysOnly, &pressed, &cover, &elsewhere})
        button->setSize({20, 20});
    panel.addChild(&first, {0, 0});
    panel.addChild(&covered, {40, 0});
    panel.addChild(&hidden, {80, 0});
    panel.addChild(&keysOnly, {120, 0});
    panel.addChild(&pressed, {160, 0});
    panel.addChild(&cover, {40, 0});
    otherPanel.addChild(&elsewhere, {0, 0});
    for (Button *button : {&first, &covered, &hidden, &elsewhere})
        button->setFocusPolicy(FOCUS_HOVER);
    keysOnly.setFocusPolicy(FOCUS_KEYS);
    pressed.setFocusPolicy(FOCUS_PRESS);
    hidden.setVisible(false);
    gui.layout({640, 480});
    first.setFocus();
    auto at = [](const CanvasPanel &panel, int x) { return panel.rect().topLeft() + Pointi(x + 10, 10); };

    gui.updateHover(at(panel, 40));
    EXPECT_TRUE(covered.hasFocus());
    for (Pointi point : {at(panel, 80), at(panel, 120), at(panel, 160), at(otherPanel, 0), Pointi(600, 400)}) {
        gui.updateHover(point);
        EXPECT_TRUE(covered.hasFocus());
    }

    gui.focusUnderMouse(at(panel, 0), FOCUS_PRESS);
    EXPECT_TRUE(covered.hasFocus());
    gui.focusUnderMouse(at(panel, 160), FOCUS_PRESS);
    EXPECT_TRUE(pressed.hasFocus());
}
