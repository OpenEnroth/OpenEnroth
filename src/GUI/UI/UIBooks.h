#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Picture.h"

class GraphicsImage;

enum class BookButtonAction {
    BOOK_ZOOM_IN = 0,
    BOOK_ZOOM_OUT = 1,
    BOOK_SCROLL_UP = 2,
    BOOK_SCROLL_DOWN = 3,
    BOOK_SCROLL_RIGHT = 4,
    BOOK_SCROLL_LEFT = 5,
    BOOK_NOTES_POTION = 6,
    BOOK_NOTES_FOUNTAIN = 7,
    BOOK_NOTES_OBELISK = 8,
    BOOK_NOTES_SEER = 9,
    BOOK_NOTES_MISC = 10,
    BOOK_NOTES_INSTRUCTORS = 11,
    BOOK_NEXT_PAGE = 12,
    BOOK_PREV_PAGE = 13,

    BOOK_BUTTON_FIRST = BOOK_ZOOM_IN,
    BOOK_BUTTON_LAST = BOOK_PREV_PAGE
};
using enum BookButtonAction;

/**
 * Parchment of the books' pages, left of the tabs.
 */
inline constexpr Recti BOOK_PARCHMENT(12, 0, 388, 345);

/**
 * A book over the 3D view: the pages in the middle of the view, the exit button over the four buttons of the right
 * column, and the book's tome pulled out on the bookshelf.
 */
class GUIWindow_Book : public GameScreenOverlay {
 public:
    /**
     * @param type                      Type of the window.
     * @param background                The pages.
     * @param tome                      Image of the book's tome on the shelf, or null for a spell's book.
     * @param tomePosition              Where the tome goes, in vanilla coordinates.
     */
    GUIWindow_Book(WindowType type, std::shared_ptr<GraphicsImage> background, std::shared_ptr<GraphicsImage> tome = nullptr,
                   Pointi tomePosition = {});
    virtual ~GUIWindow_Book() override;

    void bookButtonClicked(BookButtonAction action);

 protected:
    /**
     * Adds a button on the pages, which posts `UIMSG_ClickBooksBtn` and stays pressed for a while.
     *
     * @param position                  Top left corner on the pages.
     * @param size                      Size of the button.
     * @param action                    What the button does.
     * @param hotkey                    Action whose key presses the button.
     * @param hint                      Status bar text.
     * @return                          The button.
     */
    Button &addButton(Pointi position, Sizei size, BookButtonAction action, InputAction hotkey, std::string_view hint);

    /**
     * Adds a tab on the side of the pages, a button with the tab's art: up while it can act, and down, a bit to the
     * right, while it's pressed or checked. The book checks a tab while it can't act, which keeps its hint.
     *
     * @param position                  Top left corner of the button on the pages.
     * @param size                      Size of the button.
     * @param action                    What the tab does.
     * @param hotkey                    Action whose key presses the tab.
     * @param hint                      Status bar text.
     * @param up                        Art of the tab sticking out.
     * @param upPosition                Top left corner of that art on the pages.
     * @param down                      Art of the tab pressed in.
     * @param downPosition              Top left corner of that art on the pages.
     * @return                          The button.
     */
    Button &addTab(Pointi position, Sizei size, BookButtonAction action, InputAction hotkey, std::string_view hint,
                   std::shared_ptr<GraphicsImage> up, Pointi upPosition, std::shared_ptr<GraphicsImage> down, Pointi downPosition);

    /**
     * @return                          What the last clicked button asked for, once. Empty when nothing was clicked
     *                                  since the last call.
     */
    [[nodiscard]] std::optional<BookButtonAction> takeAction() {
        return std::exchange(_pendingAction, std::nullopt);
    }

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

    /**
     * @return                          Top left corner of the pages on the screen.
     */
    [[nodiscard]] Pointi origin();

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

 private:
    /**
     * @offset 0x411AAA
     */
    void initializeFonts();

 private:
    std::optional<BookButtonAction> _pendingAction;
    Button _exit;
    Picture _tome;
    std::array<Button, 8> _buttons;
    int _buttonCount = 0;
    Label _title;
    std::vector<std::unique_ptr<Label>> _entries;
    std::vector<std::unique_ptr<Picture>> _dividers;
};
