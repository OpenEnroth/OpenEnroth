#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/ImageWidget.h"
#include "GUI/Toolkit/Label.h"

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
 * A book over the 3D view, with the pages in the middle of the view and the exit button over the four buttons of the
 * right column.
 */
class BookScreen : public InGameScreen {
 public:
    /**
     * @param type                      Which book it is.
     * @param background                The pages.
     */
    BookScreen(BookType type, std::shared_ptr<GraphicsImage> background);
    virtual ~BookScreen() override;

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
     * @param action                    Action whose key presses the button.
     * @param hint                      Status bar text.
     * @return                          The button.
     */
    Button *addButton(Pointi position, Sizei size, InputAction action, std::string_view hint);

    /**
     * Adds a tab on the side of the pages. It shows `down` while it's pressed or can't act, else `up`.
     *
     * @param position                  Top left corner of the button on the pages.
     * @param size                      Size of the button.
     * @param action                    Action whose key presses the tab.
     * @param hint                      Status bar text.
     * @param up                        Art of the tab sticking out.
     * @param upPosition                Top left corner of that art on the pages.
     * @param down                      Art of the tab pressed in.
     * @param downPosition              Top left corner of that art on the pages.
     * @return                          The button.
     */
    Button *addTab(Pointi position, Sizei size, InputAction action, std::string_view hint, std::shared_ptr<GraphicsImage> up,
                   Pointi upPosition, std::shared_ptr<GraphicsImage> down, Pointi downPosition);

    /**
     * Gives a tab the click of a button. A checked tab is silent, it has nothing to do.
     *
     * @param tab                       Tab to give the sound to.
     */
    void addTabSound(Button *tab);

    /**
     * Adds the tabs for `previousPage()` and `nextPage()`, `_previousPageTab` and `_nextPageTab`, at the top of the
     * side of the pages. The mouse wheel over the book turns the pages as they do, a page for each notch.
     *
     * @param idPrefix                  Start of the tabs' ids, which end in `_Previous` and `_Next`.
     * @param size                      Size of each tab.
     */
    void addPageTabs(std::string_view idPrefix, Sizei size);

    /**
     * @param text                      Title of the pages.
     * @param area                      Part of the pages it's centered in, and the top of the title.
     */
    void setTitle(std::string text, const Recti &area);

    /**
     * Shows the first page of a list of texts. A page takes the entries that fit, at least one, each with a divider
     * under it. The book needs page tabs for this, see `addPageTabs()`.
     *
     * @param entries                   Texts of the entries.
     */
    void setEntries(std::vector<std::string> entries);

    virtual void previousPage();
    virtual void nextPage();

 protected:
    Button *_previousPageTab = nullptr;
    Button *_nextPageTab = nullptr;

 private:
    /**
     * @offset 0x411AAA
     */
    void initializeFonts();

    void showEntries();

 private:
    BookType _type = BOOK_NONE;
    CanvasWidget _lower;
    Button _exit;
    std::array<Button, 8> _buttons;
    int _buttonCount = 0;
    Label _title;
    std::vector<std::string> _entries;
    std::vector<int> _pageStarts; // First entry of each page, up to the page shown.
    std::vector<std::unique_ptr<Label>> _labels; // Of the entries on the page shown.
    std::vector<std::unique_ptr<ImageWidget>> _dividers;
    std::optional<SharedShortcuts> _sharedShortcuts; // None over a shop.
};

/**
 * @return                              The open book, or `BOOK_NONE`.
 */
[[nodiscard]] BookType currentBook();
