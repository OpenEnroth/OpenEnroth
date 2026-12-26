#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Engine/Localization.h"
#include "Engine/LocalizationEnums.h"

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/ImageWidget.h"
#include "GUI/Toolkit/Label.h"
#include "GUI/Toolkit/WheelNotches.h"

#include "Io/InputEnums.h"

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

#include "InGameScreen.h"
#include "SharedShortcuts.h"

class GraphicsImage;

/**
 * Parchment of the books' pages, left of the tabs.
 */
inline constexpr Recti BOOK_PARCHMENT(12, 0, 388, 345);

/**
 * A book over the 3D view: the pages in the middle of the view and the exit button over the four buttons of the right
 * column.
 */
class BookScreen : public InGameScreen {
 public:
    /**
     * @param type                      Which book it is.
     * @param background                The pages.
     */
    BookScreen(BookType type, std::shared_ptr<GraphicsImage> background);
    virtual ~BookScreen() override;

    /**
     * @return                          Which book it is.
     */
    [[nodiscard]] BookType type() const {
        return _type;
    }

    virtual void close() override;

    virtual void escape() override;

    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 protected:
    /**
     * Adds a button on the pages, which stays pressed for a while.
     *
     * @param position                  Top left corner on the pages.
     * @param size                      Size of the button.
     * @param onClick                   What the button does, called with this book as the receiver.
     * @param action                    Action whose key presses the button.
     * @param hint                      Status bar text.
     * @return                          The button.
     */
    Button *addButton(Pointi position, Sizei size, std::function<void()> onClick, InputAction action, std::string_view hint);

    /**
     * Adds a tab on the side of the pages, a button with the tab's art: up while it can act, and down, a bit to the
     * right, while it's pressed or checked. The book checks a tab while it can't act.
     *
     * @param position                  Top left corner of the button on the pages.
     * @param size                      Size of the button.
     * @param onClick                   What the tab does, called with this book as the receiver.
     * @param action                    Action whose key presses the tab.
     * @param hint                      Status bar text.
     * @param up                        Art of the tab sticking out.
     * @param upPosition                Top left corner of that art on the pages.
     * @param down                      Art of the tab pressed in.
     * @param downPosition              Top left corner of that art on the pages.
     * @return                          The button.
     */
    Button *addTab(Pointi position, Sizei size, std::function<void()> onClick, InputAction action, std::string_view hint,
                   std::shared_ptr<GraphicsImage> up, Pointi upPosition, std::shared_ptr<GraphicsImage> down, Pointi downPosition);

    /**
     * Adds the tabs that turn the pages back and forward, `_previousPageTab` and `_nextPageTab`, at the top of the side
     * of the pages. The mouse wheel over the book turns the pages as they do, a page for each notch.
     *
     * @param idPrefix                  Start of the tabs' ids, which end in `_Previous` and `_Next`.
     * @param size                      Size of each tab.
     * @param previousHint              Status bar text of the tab that turns back.
     * @param nextHint                  Status bar text of the tab that turns forward.
     * @param previousPage              What the tab that turns back does, called with this book as the receiver.
     * @param nextPage                  What the tab that turns forward does.
     */
    void addPageTabs(std::string_view idPrefix, Sizei size, LstrId previousHint, LstrId nextHint, std::function<void()> previousPage,
                     std::function<void()> nextPage);

    /**
     * @param text                      Title of the pages.
     * @param color                     Its color.
     * @param area                      Part of the pages it's centered in, and the top of the title.
     */
    void setTitle(std::string text, Color color, const Recti &area);

    /**
     * Shows entries from the first one on until one crosses the end of the page, with a divider under each entry
     * before that one.
     *
     * @param entries                   Texts of the entries.
     * @param color                     Color of their text.
     * @return                          How many entries are shown.
     */
    int showEntries(const std::vector<std::string> &entries, Color color);

 protected:
    std::shared_ptr<GraphicsImage> ui_book_button8_off;
    std::shared_ptr<GraphicsImage> ui_book_button8_on;
    std::shared_ptr<GraphicsImage> ui_book_button7_off;
    std::shared_ptr<GraphicsImage> ui_book_button7_on;
    std::shared_ptr<GraphicsImage> ui_book_button6_off;
    std::shared_ptr<GraphicsImage> ui_book_button6_on;
    std::shared_ptr<GraphicsImage> ui_book_button5_off;
    std::shared_ptr<GraphicsImage> ui_book_button5_on;
    std::shared_ptr<GraphicsImage> ui_book_button4_off;
    std::shared_ptr<GraphicsImage> ui_book_button4_on;
    std::shared_ptr<GraphicsImage> ui_book_button3_off;
    std::shared_ptr<GraphicsImage> ui_book_button3_on;
    std::shared_ptr<GraphicsImage> ui_book_button2_off;
    std::shared_ptr<GraphicsImage> ui_book_button2_on;
    std::shared_ptr<GraphicsImage> ui_book_button1_off;
    std::shared_ptr<GraphicsImage> ui_book_button1_on;
    std::shared_ptr<GraphicsImage> ui_book_map_frame;
    std::shared_ptr<GraphicsImage> ui_book_quest_div_bar;
    Button *_previousPageTab = nullptr;
    Button *_nextPageTab = nullptr;
    WheelNotches _wheelNotches;

 private:
    /**
     * @offset 0x411AAA
     */
    void initializeFonts();

 private:
    BookType _type = BOOK_NONE;
    CanvasWidget _lower;
    Button _exit;
    std::array<Button, 8> _buttons;
    int _buttonCount = 0;
    Label _title;
    std::vector<std::unique_ptr<Label>> _entries;
    std::vector<std::unique_ptr<ImageWidget>> _dividers;
    std::optional<SharedShortcuts> _sharedShortcuts; // None over a shop, as on the character screen.
};

/**
 * @return                              The open book, or `BOOK_NONE`.
 */
[[nodiscard]] BookType currentBook();
