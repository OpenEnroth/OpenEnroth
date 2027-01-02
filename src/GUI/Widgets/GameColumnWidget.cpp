#include "GameColumnWidget.h"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"

#include "Application/GameConfig.h"

#include "GUI/GUIFont.h"
#include "GUI/Toolkit/FrameArt.h"
#include "GUI/Toolkit/Gui.h"
#include "GUI/Toolkit/WheelNotches.h"

#include "InterfaceArt.h"
#include "PressSound.h"
#include "RightColumnWidget.h"

static constexpr int MINIMAP_AREA_HEIGHT = 148; // Of the minimap's part of the column's art.

/**
 * Makes art for the minimap's row of the right column by repeating courses of stones. Left of x = 140 a course is rows
 * 58 to 113, right of it rows 49 to 104, where the stones of the frame line up.
 *
 * @param image                         Art whose top 148 rows are the minimap area, which reaches 18 rows into the next
 *                                      row of the column.
 * @param size                          Size of the row, see `MINIMAP_ROW`.
 * @return                              The art of the row.
 */
static RgbaImage composeMinimapRow(RgbaImageView image, Sizei size) {
    int courseHeight = static_cast<int>(MINIMAP_ROW.step);
    int courses = (size.h - MINIMAP_ROW.minSize + courseHeight / 2) / courseHeight; // The size can be a pixel off a whole course.
    RgbaImage result = RgbaImage::solid(Color(), GameColumnWidget::WIDTH, MINIMAP_AREA_HEIGHT + courseHeight * courses);
    struct Part {
        int x0;
        int x1;
        int course;
    };
    for (Part part : {Part{0, 140, 58}, Part{140, GameColumnWidget::WIDTH, 49}}) {
        int w = part.x1 - part.x0;
        pasteImage(&result, cropImage(image, {part.x0, 0, w, part.course}), {part.x0, 0});
        int y = part.course;
        for (int i = 0; i <= courses; i++, y += courseHeight)
            pasteImage(&result, cropImage(image, {part.x0, part.course, w, courseHeight}), {part.x0, y});
        int rest = MINIMAP_AREA_HEIGHT - part.course - courseHeight;
        pasteImage(&result, cropImage(image, {part.x0, part.course + courseHeight, w, rest}), {part.x0, y});
    }
    return cropImage(result, {0, 0, result.width(), size.h});
}

/**
 * @param button                        Button to set up.
 * @param id                            Id for tests, or empty.
 * @param action                        Action whose key presses the button, or `INPUT_ACTION_INVALID` for none.
 * @param hint                          Status bar text.
 */
static void setUpButton(Button *button, std::string_view id, InputAction action, std::string_view hint) {
    button->setId(std::string(id));
    button->setActions({action});
    button->setHint(std::string(hint));
}

static std::string dateTimeText() {
    CivilTime time = pParty->GetPlayingTime().toCivilTime();
    return fmt::format(
        "{}:{:02}{} {} {} {} {}",
        time.hourAmPm,
        time.minute,
        localization->amPm(time.isPm),
        localization->dayName(time.dayOfWeek - 1),
        time.day,
        localization->monthName(time.month - 1),
        time.year);
}

static std::string foodText() {
    return localization->format(LSTR_YOU_HAVE_LU_FOOD, pParty->GetFood());
}

static std::string fundsText() {
    return localization->format(LSTR_YOU_HAVE_D_TOTAL_GOLD_D_IN_THE_BANK, pParty->GetGold() + pParty->uNumGoldInBank, pParty->uNumGoldInBank);
}

/**
 * Sets the minimap zoom and stores it in the config entry for the current level type.
 *
 * @param zoom                          New zoom, gets clamped to the limits of the current level type.
 */
static void setMinimapZoom(int zoom) {
    if (uCurrentlyLoadedLevelType == LEVEL_INDOOR) {
        zoom = std::clamp(zoom, 256, 4096);
        engine->config->settings.MinimapZoomIndoor.setValue(zoom);
    } else {
        zoom = std::clamp(zoom, 512, 2048);
        engine->config->settings.MinimapZoomOutdoor.setValue(zoom);
    }
    viewparams->uMinimapZoom = zoom;
}

static void zoomMinimapIn() {
    setMinimapZoom(viewparams->uMinimapZoom * 2);
}

static void zoomMinimapOut() {
    setMinimapZoom(viewparams->uMinimapZoom / 2);
}

GameColumnWidget::GameColumnWidget() {
    _info.setFixedSize({WIDTH, INFO_ROW.minSize});
    _lower.setFixedSize({WIDTH, SHELF_ROW.minSize});
    _minimapArt.setComposer([](Sizei size) { return composeMinimapRow(game_ui_rightframe->rgba(), size); });
    _infoArt.setComposer([](Sizei size) { return cropImage(game_ui_rightframe->rgba(), {0, MINIMAP_ROW.minSize, WIDTH, INFO_ROW.minSize}); });
    _stones.setComposer([](Sizei size) { return flagstones(size.h); });
    _lowerArt.setComposer([](Sizei size) { return cropImage(game_ui_rightframe->rgba(), {0, MINIMAP_ROW.minSize + INFO_ROW.minSize, WIDTH, SHELF_ROW.minSize}); });

    // The minimap under the frame, with torchlight and wizard eye in the frame's top corners.
    _minimapFrame.setComposer([](Sizei size) { return composeMinimapRow(game_ui_minimap_frame->rgba(), size); });
    _minimapFrame.setTransparentForMouseEvents(true);
    _minimap.layout()->setMargins({20, 18, 15, 0});
    _minimap.setHintFunction(dateTimeText);
    _minimapPanel.addChild(&_minimap);
    _minimapPanel.addChild(&_minimapFrame);
    _minimapPanel.addChild(&_minimapIcons);

    // The compass in its opening in the end of the minimap's frame, and the party buff icons, with the zoom buttons and
    // the hirelings.
    _minimapFrameEnd.setComposer([](Sizei size) { return cropImage(game_ui_minimap_frame->rgba(), {0, MINIMAP_ROW.minSize, WIDTH, MINIMAP_AREA_HEIGHT - MINIMAP_ROW.minSize}); });
    _minimapFrameEnd.setFixedSize({WIDTH, MINIMAP_AREA_HEIGHT - MINIMAP_ROW.minSize});
    _minimapFrameEnd.setTransparentForMouseEvents(true);
    _info.addChild(&_compass, {73, 6});
    _info.addChild(&_minimapFrameEnd, {0, 0});
    _buffs.setFixedSize({WIDTH, INFO_ROW.minSize});
    _info.addChild(&_buffs, {0, 0});
    setUpButton(&_zoomIn, "Game_ZoomIn", INPUT_ACTION_INVALID, localization->str(LSTR_ZOOM_IN));
    setUpButton(&_zoomOut, "Game_ZoomOut", INPUT_ACTION_INVALID, localization->str(LSTR_ZOOM_OUT));
    _zoomIn.clicked().connect(this, zoomMinimapIn);
    _zoomOut.clicked().connect(this, zoomMinimapOut);
    _zoomRow.setFixedSize({WIDTH, 19});
    _zoomRow.addChild(&_zoomIn, {51, 6});
    _zoomRow.addChild(&_zoomOut, {106, 6});
    _info.addChild(&_zoomRow, {0, 0});
    _info.addChild(&_hirelings, HIRELINGS_POSITION);

    // Food and gold, the bookshelf and the four buttons.
    _foodAndGold.setFont(assets->pFontSmallnum.get());
    _lower.addChild(&_foodAndGold, {0, 8});
    _foodHint.setMinSize({78, 18});
    _foodHint.setHintFunction(foodText);
    _lower.addChild(&_foodHint, {8, 8});
    _goldHint.setMinSize({78, 18});
    _goldHint.setHintFunction(fundsText);
    _lower.addChild(&_goldHint, {87, 8});

    struct TomeSpec {
        std::string_view id;
        std::shared_ptr<GraphicsImage> image;
        Pointi position;
        Pointi imageOffset; // Of the tome pulled out.
        const bool *flashes;
        BookType book;
        InputAction action;
        LstrId hint;
    };
    std::array<TomeSpec, 5> tomes = {{
        {"Game_QuestBook", game_ui_tome_quests, {23, 39}, {2, 2}, &bFlashQuestBook, BOOK_QUESTS, INPUT_ACTION_OPEN_QUESTS, LSTR_CURRENT_QUESTS},
        {"Game_Autonotes", game_ui_tome_autonotes, {59, 39}, {}, &bFlashAutonotesBook, BOOK_AUTONOTES, INPUT_ACTION_OPEN_AUTONOTES, LSTR_AUTO_NOTES},
        {"Game_MapBook", game_ui_tome_maps, {78, 39}, {}, nullptr, BOOK_MAPS, INPUT_ACTION_OPEN_MAP, LSTR_MAPS},
        {"Game_Calendar", game_ui_tome_calendar, {102, 39}, {0, 1}, nullptr, BOOK_CALENDAR, INPUT_ACTION_OPEN_CALENDAR, LSTR_CALENDAR}, // Its piece of the shelf fits the column's art a pixel lower.
        {"Game_HistoryBook", game_ui_tome_storyline, {132, 47}, {}, &bFlashHistoryBook, BOOK_JOURNAL, INPUT_ACTION_OPEN_HISTORY, LSTR_HISTORY},
    }};
    for (size_t i = 0; i < tomes.size(); i++) {
        Tome &tome = _tomes[i];
        setUpButton(&tome.button, tomes[i].id, tomes[i].action, localization->str(tomes[i].hint));
        tome.button.clicked().connect(this, [this, book = tomes[i].book] { _bookClicked.emit(book); });
        tome.button.setFixedSize(tomes[i].image->size());
        if (tomes[i].flashes != nullptr)
            tome.button.setCheckedImage(tomes[i].image, tomes[i].imageOffset);
        tome.pulledOut.setImage(tomes[i].image);
        tome.pulledOut.setVisible(false);
        tome.flashes = tomes[i].flashes;
        tome.book = tomes[i].book;
        _lower.addChild(&tome.button, tomes[i].position);
    }
    for (size_t i = 0; i < tomes.size(); i++)
        _lower.addChild(&_tomes[i].pulledOut, tomes[i].position + tomes[i].imageOffset);

    setUpButton(&_castSpell, "Game_CastSpell", INPUT_ACTION_OPEN_SPELLBOOK, localization->str(LSTR_CAST_SPELL));
    setUpButton(&_rest, "Game_Rest", INPUT_ACTION_REST, localization->str(LSTR_REST));
    setUpButton(&_quickReference, "Game_QuickReference", INPUT_ACTION_OPEN_QUICK_REFERENCE, localization->str(LSTR_QUICK_REFERENCE));
    setUpButton(&_gameSettings, "Game_GameSettings", INPUT_ACTION_INVALID, localization->str(LSTR_GAME_OPTIONS));
    _lower.addChild(&_castSpell, {8, 136});
    _lower.addChild(&_rest, {50, 136});
    _lower.addChild(&_quickReference, {92, 136});
    _lower.addChild(&_gameSettings, {134, 136});

    for (Button *button : {&_zoomIn, &_zoomOut, &_castSpell, &_rest, &_quickReference, &_gameSettings})
        addPressSound(button);

    for (int row = 0; row < COLUMN_ROWS.size(); row++)
        grid()->setRow(row, COLUMN_ROWS[row]);
    addChild(&_minimapArt, 0, 0);
    addChild(&_infoArt, 1, 0);
    addChild(&_stones, 2, 0);
    addChild(&_lowerArt, 3, 0);
    addChild(&_minimapPanel, 0, 0);
    addChild(&_info, 1, 0);
    addChild(&_lower, 3, 0);
}

GameColumnWidget::~GameColumnWidget() = default;

void GameColumnWidget::applySkin() {
    for (ComposedImageWidget *picture : {&_minimapArt, &_infoArt, &_stones, &_lowerArt, &_minimapFrame, &_minimapFrameEnd})
        picture->recompose();
    _foodAndGold.applySkin();
    _hirelings.applySkin();

    auto setArt = [](Button *button, const std::shared_ptr<GraphicsImage> &pressed) {
        button->setFixedSize(pressed->size());
        button->setPressedImage(pressed);
    };
    setArt(&_zoomIn, game_ui_btn_zoomin);
    setArt(&_zoomOut, game_ui_btn_zoomout);
    setArt(&_castSpell, game_ui_btn_cast);
    setArt(&_rest, game_ui_btn_rest);
    setArt(&_quickReference, game_ui_btn_quickref);
    setArt(&_gameSettings, game_ui_btn_settings);
    _compass.setFixedSize({26, game_ui_minimap_compass->height()});
}

void GameColumnWidget::setOpenBook(BookType book) {
    for (Tome &tome : _tomes)
        tome.pulledOut.setVisible(book == tome.book);
}

void GameColumnWidget::setBooksFlashing(bool flashing) {
    for (Tome &tome : _tomes)
        tome.button.setChecked(flashing && tome.flashes && *tome.flashes);
}

void GameColumnWidget::setMapShown(bool shown) {
    for (Widget *widget : std::initializer_list<Widget *>{&_minimap, &_compass, &_minimapFrame, &_minimapFrameEnd})
        widget->setVisible(shown);
}

bool GameColumnWidget::wheelEvent(const PlatformWheelEvent *event) {
    const Widget *hovered = gui()->hoverWidget();
    if (!hovered || (!hovered->isInside(&_minimapPanel) && !hovered->isInside(&_zoomRow)))
        return false;
    forEachNotch(event, zoomMinimapIn, zoomMinimapOut);
    return true;
}
