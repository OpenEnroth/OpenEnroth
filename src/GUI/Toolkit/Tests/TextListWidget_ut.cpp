#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/LineEdit.h"
#include "GUI/Toolkit/TextListWidget.h"

#include "GuiInput.h"
#include "TestImage.h"

static void showList(TestGui *gui, CanvasWidget *canvas, TextListWidget *list, int count) {
    // Shows a list for rows of 100 by 18 pixels with 2 between them, with the numbers from 0 on as its entries.
    gui->root()->addChild(canvas);
    canvas->setFixedSize({640, 480});
    canvas->addChild(list, {0, 0});
    std::vector<std::string> texts;
    for (int i = 0; i < count; i++)
        texts.push_back(std::to_string(i));
    list->setTexts(std::move(texts));
    list->setFocus();
    gui->layoutIfDirty();
}

static std::vector<std::pair<std::string, int>> shownTexts(Widget *widget) {
    // The texts in the widget from top to bottom, with where the row of each starts.
    std::vector<std::pair<std::string, int>> result;
    if (const auto *label = dynamic_cast<const Label *>(widget); label && label->isPlaced() && !label->text().empty())
        result.emplace_back(label->text(), label->rect().y);
    for (Widget *child : widget->children())
        for (std::pair<std::string, int> &text : shownTexts(child))
            result.push_back(std::move(text));
    std::ranges::sort(result, {}, &std::pair<std::string, int>::second);
    return result;
}

static void waitForGlide(TestGui *gui) {
    gui->layoutIfDirty(); // The list starts to glide to the current entry with the layout.
    gui->wait(200);
    gui->layoutIfDirty();
}

using Texts = std::vector<std::pair<std::string, int>>;

UNIT_TEST(TextListWidget, Scroll) {
    // The list should show the entries from the scroll position on, also when there are many and when it stops between
    // two rows.
    TestGui gui;
    CanvasWidget canvas;
    TextListWidget list("Row", 3, {100, 18}, 2);
    showList(&gui, &canvas, &list, 100'000);
    ScrollBar *bar = list.scrollBar();

    EXPECT_EQ(bar->maximum(), 99'997 * 20 * SCROLL_UNITS_PER_PIXEL);
    EXPECT_EQ(shownTexts(&list), Texts({{"0", 0}, {"1", 20}, {"2", 40}}));
    bar->setValue(25 * SCROLL_UNITS_PER_PIXEL);
    gui.layoutIfDirty();
    EXPECT_EQ(shownTexts(&list), Texts({{"1", -5}, {"2", 15}, {"3", 35}, {"4", 55}}));
    bar->setValue(bar->maximum());
    gui.layoutIfDirty();
    EXPECT_EQ(shownTexts(&list), Texts({{"99997", 0}, {"99998", 20}, {"99999", 40}}));
}

UNIT_TEST(TextListWidget, Click) {
    // A click should select the entry that is under the mouse, and nothing on a row without an entry and on an entry
    // that's disabled.
    TestGui gui;
    CanvasWidget canvas;
    TextListWidget list("Row", 3, {100, 18}, 2);
    showList(&gui, &canvas, &list, 10);
    auto currentAfterClick = [&](int y) {
        click(&gui, BUTTON_LEFT, {50, y});
        gui.layoutIfDirty();
        return list.currentIndex();
    };

    list.scrollBar()->setValue(20 * SCROLL_UNITS_PER_PIXEL);
    gui.layoutIfDirty();
    EXPECT_EQ(list.indexAt({50, 30}), 2);
    EXPECT_EQ(currentAfterClick(30), 2);
    list.setEntryEnabled(3, false);
    EXPECT_EQ(currentAfterClick(50), 2);

    list.setTexts({"a", "b"});
    gui.layoutIfDirty();
    EXPECT_EQ(currentAfterClick(30), 1);
    EXPECT_EQ(list.indexAt({50, 50}), -1);
    EXPECT_EQ(currentAfterClick(50), 1);
}

UNIT_TEST(TextListWidget, DoubleClick) {
    // Two clicks on an entry should be a double click, also when the list glides in between to show all of it. They
    // shouldn't be one when the list scrolled another entry under the mouse.
    TestGui gui;
    CanvasWidget canvas;
    TextListWidget list("Row", 3, {100, 18}, 2);
    int doubleClicks = 0;
    list.entryDoubleClicked().connect(&gui, [&] { doubleClicks++; });
    showList(&gui, &canvas, &list, 20);
    auto doubleClicksAfter = [&](int scrolled) {
        list.scrollBar()->setValue(10 * SCROLL_UNITS_PER_PIXEL);
        gui.layoutIfDirty();
        click(&gui, BUTTON_LEFT, {50, 52}); // On the upper half of entry 3.
        waitForGlide(&gui);
        EXPECT_EQ(list.currentIndex(), 3);
        EXPECT_EQ(list.scrollBar()->value(), 20 * SCROLL_UNITS_PER_PIXEL);
        list.scrollBar()->setValue((20 + scrolled) * SCROLL_UNITS_PER_PIXEL);
        gui.layoutIfDirty();
        click(&gui, BUTTON_LEFT, {50, 52}, true);
        waitForGlide(&gui);
        return doubleClicks;
    };

    EXPECT_EQ(doubleClicksAfter(0), 1);
    EXPECT_EQ(doubleClicksAfter(0), 2); // Entry 3 was the current one already.
    EXPECT_EQ(doubleClicksAfter(20), 2);
    EXPECT_EQ(doubleClicksAfter(80), 2); // Entry 7 is on the same button as entry 3.
}

UNIT_TEST(TextListWidget, DoubleClickOnNewTexts) {
    // A click on an entry and one on the entry that replaced it shouldn't be a double click.
    TestGui gui;
    CanvasWidget canvas;
    TextListWidget list("Row", 3, {100, 18}, 2);
    int doubleClicks = 0;
    list.entryDoubleClicked().connect(&gui, [&] { doubleClicks++; });
    showList(&gui, &canvas, &list, 3);
    click(&gui, BUTTON_LEFT, {50, 10});
    list.setTexts({"a", "b", "c"});
    gui.layoutIfDirty();
    click(&gui, BUTTON_LEFT, {50, 10}, true);

    EXPECT_EQ(doubleClicks, 0);
}

UNIT_TEST(TextListWidget, Keys) {
    // The arrow keys should glide just as far as the current entry needs to be all in the list, also when it was
    // scrolled out of it, and stop at the last entry.
    TestGui gui;
    CanvasWidget canvas;
    TextListWidget list("Row", 3, {100, 18}, 2);
    showList(&gui, &canvas, &list, 10);
    auto pressAndGlide = [&](PlatformKey key) {
        pressKey(&gui, key);
        waitForGlide(&gui);
        return std::pair(list.currentIndex(), list.scrollBar()->value() / SCROLL_UNITS_PER_PIXEL);
    };

    EXPECT_EQ(pressAndGlide(PlatformKey::KEY_DOWN), std::pair(1, 0));
    EXPECT_EQ(pressAndGlide(PlatformKey::KEY_DOWN), std::pair(2, 0));
    EXPECT_EQ(pressAndGlide(PlatformKey::KEY_DOWN), std::pair(3, 20));
    list.scrollBar()->setValue(140 * SCROLL_UNITS_PER_PIXEL);
    EXPECT_EQ(pressAndGlide(PlatformKey::KEY_UP), std::pair(2, 40));
    list.setCurrentIndex(9);
    EXPECT_EQ(pressAndGlide(PlatformKey::KEY_DOWN), std::pair(9, 140));
}

UNIT_TEST(TextListWidget, ShowAtTop) {
    // An entry should go to the top at once, and the last ones as far as the list goes, also right after the entries
    // are replaced. New entries alone should start at the top.
    TestGui gui;
    CanvasWidget canvas;
    TextListWidget list("Row", 3, {100, 18}, 2);
    showList(&gui, &canvas, &list, 2);

    list.setTexts({"a", "b", "c", "d", "e", "f", "g"});
    list.setCurrentIndex(3);
    list.showAtTop(3);
    gui.layoutIfDirty();
    EXPECT_EQ(shownTexts(&list), Texts({{"d", 0}, {"e", 20}, {"f", 40}}));
    list.showAtTop(6);
    gui.layoutIfDirty();
    EXPECT_EQ(shownTexts(&list), Texts({{"e", 0}, {"f", 20}, {"g", 40}}));
    list.setTexts({"h", "i", "j", "k", "l", "m", "n"});
    gui.layoutIfDirty();
    EXPECT_EQ(shownTexts(&list), Texts({{"h", 0}, {"i", 20}, {"j", 40}}));
}

UNIT_TEST(TextListWidget, HoverDuringScroll) {
    // A list that scrolls shouldn't announce another widget under the mouse when the mouse is elsewhere.
    TestGui gui;
    CanvasWidget canvas;
    TextListWidget list("Row", 3, {100, 18}, 2);
    Widget other;
    other.setFixedSize({50, 50});
    showList(&gui, &canvas, &list, 20);
    canvas.addChild(&other, {200, 0});
    gui.layoutIfDirty();
    sendMouse(&gui, EVENT_MOUSE_MOVE, BUTTON_NONE, {210, 10});
    ASSERT_EQ(gui.hoverWidget(), &other);
    int changes = 0;
    gui.hoverChanged().connect(&gui, [&] { changes++; });
    list.showAtTop(10);
    gui.layoutIfDirty();

    EXPECT_EQ(shownTexts(&list)[0].first, "10");
    EXPECT_EQ(changes, 0);
}

UNIT_TEST(TextListWidget, Editor) {
    // The editor should take the place of the current entry's text and scroll with it. While it has the focus, the
    // arrow keys should do nothing, and while its row is out of the list, they should move the current entry. That and
    // a click on a row should end the editing.
    TestGui gui;
    CanvasWidget canvas;
    TextListWidget list("Row", 3, {100, 18}, 2);
    LineEdit editor;
    list.setEditor(&editor);
    showList(&gui, &canvas, &list, 10);
    EXPECT_FALSE(editor.isVisible());

    list.setCurrentIndex(1);
    list.setEditing(true);
    editor.startEdit("edited");
    gui.layoutIfDirty();
    EXPECT_EQ(shownTexts(&list), Texts({{"0", 0}, {"edited", 20}, {"2", 40}}));
    list.scrollBar()->setValue(15 * SCROLL_UNITS_PER_PIXEL);
    gui.layoutIfDirty();
    EXPECT_EQ(shownTexts(&list), Texts({{"0", -15}, {"edited", 5}, {"2", 25}, {"3", 45}}));
    pressKey(&gui, PlatformKey::KEY_DOWN);
    EXPECT_EQ(list.currentIndex(), 1);

    list.scrollBar()->setValue(40 * SCROLL_UNITS_PER_PIXEL);
    gui.layoutIfDirty();
    EXPECT_EQ(shownTexts(&list), Texts({{"2", 0}, {"3", 20}, {"4", 40}}));
    pressKey(&gui, PlatformKey::KEY_DOWN);
    EXPECT_EQ(list.currentIndex(), 2);
    EXPECT_FALSE(list.isEditing());

    list.setEditing(true);
    click(&gui, BUTTON_LEFT, {50, 10}); // On entry 2, the current one.
    EXPECT_FALSE(list.isEditing());
}

UNIT_TEST(TextListWidget, RowsImage) {
    // The image of the rows should scroll with them, and cover the list wherever it stops.
    TestGui gui;
    CanvasWidget canvas;
    TextListWidget list("Row", 3, {100, 18}, 2);
    list.setRowsImage(makeTestImage({100, 40}), Recti(0, 0, 100, 40));
    showList(&gui, &canvas, &list, 10);
    auto *area = dynamic_cast<ScrollArea *>(list.children()[0]);
    ASSERT_TRUE(area);
    auto image = std::ranges::find_if(area->children()[0]->children(), [](Widget *widget) { return dynamic_cast<TiledImageWidget *>(widget); });

    for (auto [scrolled, top] : {std::pair(0, 0), std::pair(25, -25), std::pair(70, -30), std::pair(139, -19)}) {
        SCOPED_TRACE(scrolled);
        list.scrollBar()->setValue(scrolled * SCROLL_UNITS_PER_PIXEL);
        gui.layoutIfDirty();
        EXPECT_EQ((*image)->rect().y, top);
        EXPECT_GE((*image)->rect().bottomRight().y, 58);
    }
}
