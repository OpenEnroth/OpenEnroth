#pragma once

#include <array>
#include <memory>
#include <string>

#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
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
 * A book over the 3D view: the pages in the middle of the view, the exit button over the four buttons of the right
 * column, and the book's tome pulled out on the bookshelf. A book draws its pages over its view panel with the panel's
 * top left corner at `origin()`, where vanilla has (8, 8).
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
     * Adds a button on the pages, which posts `UIMSG_ClickBooksBtn`. The book draws its art.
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
     * @return                          Top left corner of the pages on the screen.
     */
    [[nodiscard]] Pointi origin();

    /**
     * @return                          Rectangle of the 3D view's opening, whose top left corner is the pages', that
     *                                  vanilla code centers titles in.
     */
    [[nodiscard]] Recti viewRect();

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

    static constexpr int BOOK_BUTTON_PRESSED_FRAMES = 10; // How long a clicked book button stays drawn pressed.
    int _bookButtonClicked = 0; // Frames left to draw the pressed button, counts down from BOOK_BUTTON_PRESSED_FRAMES.
    BookButtonAction _bookButtonAction = BOOK_ZOOM_IN;

 private:
    /**
     * @offset 0x411AAA
     */
    void initializeFonts();

 private:
    Picture _exitArt;
    Button _exit;
    Picture _tome;
    std::array<Button, 8> _buttons;
    int _buttonCount = 0;
};
