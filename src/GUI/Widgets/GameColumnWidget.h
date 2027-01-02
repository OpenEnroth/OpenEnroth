#pragma once

#include <array>

#include "GUI/GUIEnums.h"
#include "GUI/Toolkit/Button.h"
#include "GUI/Toolkit/CanvasWidget.h"
#include "GUI/Toolkit/ComposedImageWidget.h"
#include "GUI/Toolkit/GridWidget.h"
#include "GUI/Toolkit/ImageWidget.h"
#include "GUI/Toolkit/StackWidget.h"

#include "Library/Layout/LayoutTrack.h"
#include "Library/Signals/Signal.h"

#include "FoodAndGoldWidget.h"
#include "HirelingsWidget.h"
#include "MinimapCompassWidget.h"
#include "MinimapIconsWidget.h"
#include "MinimapWidget.h"
#include "PartyBuffsWidget.h"

/**
 * The right column of the game screen, with the minimap, the party's buffs, the hirelings, food and gold, the bookshelf
 * and the four buttons. It zooms the minimap by itself. Its other buttons do nothing by themselves.
 */
class GameColumnWidget : public GridWidget {
 public:
    static constexpr int WIDTH = 172;

    GameColumnWidget();
    virtual ~GameColumnWidget() override;

    /**
     * Takes the art and the colors of the current skin, see `SetUserInterface()`.
     */
    void applySkin();

    /**
     * @param book                      Book whose tome shows pulled out of the shelf, or `BOOK_NONE`.
     */
    void setOpenBook(BookType book);

    /**
     * @param flashing                  Whether the tomes of the books with something new show pulled out.
     */
    void setBooksFlashing(bool flashing);

    /**
     * @param shown                     Whether the minimap and the compass show.
     */
    void setMapShown(bool shown);

    /**
     * @return                          Signal of a click on a tome of the bookshelf.
     */
    [[nodiscard]] Signal<BookType> &bookClicked() {
        return _bookClicked;
    }

    [[nodiscard]] HirelingsWidget *hirelings() {
        return &_hirelings;
    }

    [[nodiscard]] Button *zoomIn() {
        return &_zoomIn;
    }

    [[nodiscard]] Button *zoomOut() {
        return &_zoomOut;
    }

    [[nodiscard]] Button *castSpell() {
        return &_castSpell;
    }

    [[nodiscard]] Button *rest() {
        return &_rest;
    }

    [[nodiscard]] Button *quickReference() {
        return &_quickReference;
    }

    [[nodiscard]] Button *gameSettings() {
        return &_gameSettings;
    }

 protected:
    virtual bool wheelEvent(const PlatformWheelEvent *event) override;

 private:
    ComposedImageWidget _minimapArt; // The column's art, a picture for each row.
    ComposedImageWidget _infoArt;
    ComposedImageWidget _stones;
    ComposedImageWidget _lowerArt;

    StackWidget _minimapPanel; // The map under its frame, torchlight and wizard eye.
    MinimapWidget _minimap;
    ComposedImageWidget _minimapFrame;
    MinimapIconsWidget _minimapIcons;

    CanvasWidget _info; // The compass under the end of the minimap's frame, party buff icons, zoom buttons, hirelings.
    MinimapCompassWidget _compass;
    ComposedImageWidget _minimapFrameEnd;
    PartyBuffsWidget _buffs;
    CanvasWidget _zoomRow; // The zoom buttons, where the wheel zooms the minimap.
    Button _zoomIn;
    Button _zoomOut;
    HirelingsWidget _hirelings;

    CanvasWidget _lower; // Food and gold, the bookshelf, the four buttons.
    FoodAndGoldWidget _foodAndGold;
    Widget _foodHint; // Where the numbers are, for their hints.
    Widget _goldHint;
    struct Tome {
        Button button; // Shows the tome pulled out while it flashes.
        ImageWidget pulledOut; // The tome pulled out while its book is open, over the other tomes.
        const bool *flashes = nullptr; // Whether the tome flashes, or null for one that never does.
        BookType book = BOOK_NONE;
    };
    std::array<Tome, 5> _tomes;
    Button _castSpell;
    Button _rest;
    Button _quickReference;
    Button _gameSettings;
    Signal<BookType> _bookClicked;
};

inline constexpr LayoutTrack MINIMAP_ROW = {.minSize = 130, .maxSize = 130 + 4 * 55, .stretch = 1, .step = 55}; // With more courses it would dwarf the column.
inline constexpr LayoutTrack INFO_ROW = {.minSize = 184, .maxSize = 184};
inline constexpr LayoutTrack SHELF_ROW = {.minSize = 166, .maxSize = 166};

/**
 * Rows of the default right column. They are the minimap, which grows by courses of the stones around it, the panel
 * with the party's spells and the hirelings, flagstones for what's left, and the panel with the bookshelf.
 */
inline constexpr std::array<LayoutTrack, 4> COLUMN_ROWS = {{MINIMAP_ROW, INFO_ROW, {}, SHELF_ROW}};
