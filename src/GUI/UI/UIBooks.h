#pragma once

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "GUI/UI/UIGameScreen.h"
#include "GUI/Widgets/Button.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Picture.h"

class GraphicsImage;

/**
 * Parchment of the books' pages, left of the tabs.
 */
inline constexpr Recti BOOK_PARCHMENT(12, 0, 388, 345);

/**
 * A book over the 3D view: the pages in the middle of the view and the exit button over the four buttons of the right
 * column.
 */
class GUIWindow_Book : public GameScreenOverlay {
 public:
    /**
     * @param type                      Type of the window.
     * @param background                The pages.
     */
    GUIWindow_Book(WindowType type, std::shared_ptr<GraphicsImage> background);
    virtual ~GUIWindow_Book() override;

    [[nodiscard]] virtual bool takesEscape() const override {
        return true;
    }

    /**
     * Closes the book.
     */
    virtual void escape() override;

 protected:
    /**
     * Adds a button on the pages, which stays pressed for a while.
     *
     * @param position                  Top left corner on the pages.
     * @param size                      Size of the button.
     * @param onClick                   What the button does, called with this book as the receiver.
     * @param hotkey                    Action whose key presses the button.
     * @param hint                      Status bar text.
     * @return                          The button.
     */
    Button &addButton(Pointi position, Sizei size, std::function<void()> onClick, InputAction hotkey, std::string_view hint);

    /**
     * Adds a tab on the side of the pages, a button with the tab's art: up while it can act, and down, a bit to the
     * right, while it's pressed or checked. The book checks a tab while it can't act.
     *
     * @param position                  Top left corner of the button on the pages.
     * @param size                      Size of the button.
     * @param onClick                   What the tab does, called with this book as the receiver.
     * @param hotkey                    Action whose key presses the tab.
     * @param hint                      Status bar text.
     * @param up                        Art of the tab sticking out.
     * @param upPosition                Top left corner of that art on the pages.
     * @param down                      Art of the tab pressed in.
     * @param downPosition              Top left corner of that art on the pages.
     * @return                          The button.
     */
    Button &addTab(Pointi position, Sizei size, std::function<void()> onClick, InputAction hotkey, std::string_view hint,
                   std::shared_ptr<GraphicsImage> up, Pointi upPosition, std::shared_ptr<GraphicsImage> down, Pointi downPosition);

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
    Button _exit;
    std::array<Button, 8> _buttons;
    int _buttonCount = 0;
    Label _title;
    std::vector<std::unique_ptr<Label>> _entries;
    std::vector<std::unique_ptr<Picture>> _dividers;
};
