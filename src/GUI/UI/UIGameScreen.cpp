#include "UIGameScreen.h"

#include <optional>
#include <algorithm>
#include <cassert>
#include <array>
#include <initializer_list>
#include <memory>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Application/Game.h"
#include "Application/GameConfig.h"
#include "Application/GameMenu.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Localization.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/SaveLoad.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/mm7_data.h"

#include "GUI/GUIWindow.h"
#include "GUI/GUIFont.h"
#include "GUI/UI/Books/AutonotesBook.h"
#include "GUI/UI/Books/CalendarBook.h"
#include "GUI/UI/Books/JournalBook.h"
#include "GUI/UI/Books/MapBook.h"
#include "GUI/UI/Books/QuestBook.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIQuickReference.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UISpell.h"
#include "GUI/UI/UISpellbook.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/Widgets/FrameArt.h"

#include "Io/Mouse.h"

#include "Library/Logger/Logger.h"
#include "Library/Signals/DeferredCalls.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Utility/IndexedArray.h"

static constexpr int COURSE_HEIGHT = 55; // Height of one course of stones in the minimap frame.
static constexpr int MAX_COURSES = 4; // Flagstones take the rest, a taller map would dwarf the column.
static constexpr Color VIEW_DIMMING(0, 0, 0, 166); // Darkens what the 3D view shows behind a window.

static const IndexedArray<std::string, PartyAlignment_Good, PartyAlignment_Evil> columnTabletNames = {
    {PartyAlignment_Good, "evt02-b"},
    {PartyAlignment_Neutral, "evt02"},
    {PartyAlignment_Evil, "evt02-c"}
};

static int floorDiv(int a, int b) {
    return a / b - (a % b != 0 && (a < 0) != (b < 0));
}

/**
 * @param size                          Size of an image.
 * @param aspect                        Size with the aspect ratio wanted.
 * @return                              Largest part of the image in its middle with that aspect ratio.
 */
static Recti centeredCrop(Sizei size, Sizei aspect) {
    Sizei crop = size;
    if (size.w * aspect.h > size.h * aspect.w) {
        crop.w = size.h * aspect.w / aspect.h;
    } else {
        crop.h = size.w * aspect.h / aspect.w;
    }
    return Recti(Pointi((size.w - crop.w) / 2, (size.h - crop.h) / 2), crop);
}

/**
 * Grows the top of the right column, or the minimap frame over it, by courses of stones. Left of x = 140 a course is
 * rows 58 to 113, right of it rows 49 to 104, where the stones of the frame line up.
 *
 * @param image                         Image whose top 148 rows are the minimap area.
 * @param courses                       Courses to add.
 * @return                              The top 148 rows grown by `courses` courses.
 */
static RgbaImage growMinimapArea(RgbaImageView image, int courses) {
    RgbaImage result = RgbaImage::solid(Color(), image.width(), 148 + COURSE_HEIGHT * courses);
    struct Part {
        int x0;
        int x1;
        int course;
    };
    for (Part part : {Part{0, 140, 58}, Part{140, image.width(), 49}}) {
        int w = part.x1 - part.x0;
        pasteImage(&result, cropImage(image, {part.x0, 0, w, part.course}), {part.x0, 0});
        int y = part.course;
        for (int i = 0; i <= courses; i++, y += COURSE_HEIGHT)
            pasteImage(&result, cropImage(image, {part.x0, part.course, w, COURSE_HEIGHT}), {part.x0, y});
        int rest = 148 - part.course - COURSE_HEIGHT;
        pasteImage(&result, cropImage(image, {part.x0, part.course + COURSE_HEIGHT, w, rest}), {part.x0, y});
    }
    return result;
}

/**
 * @param height                        Height of the gap.
 * @return                              Flagstones of the right column's frame, grown to fill a gap in the column.
 */
static RgbaImage flagstones(int height) {
    return growHeight(cropImage(game_ui_right_panel_frame->rgba(), {0, 418, 172, 60}), height, 8);
}

/**
 * @param button                        Button to set up.
 * @param id                            Id for tests, or empty.
 * @param action                        Hotkey action.
 * @param hint                          Status bar text.
 * @param pressedImage                  Image shown after a press. The button takes its size.
 */
static void setUpButton(Button *button, std::string_view id, InputAction action, std::string_view hint, std::shared_ptr<GraphicsImage> pressedImage) {
    button->setId(std::string(id));
    button->setAction(action);
    button->setHint(std::string(hint));
    button->setPressedImage(std::move(pressedImage));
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

static bool isWindowSwitchable() {
    if (current_screen_type == SCREEN_NPC_DIALOGUE || current_screen_type == SCREEN_HOUSE
        || current_screen_type == SCREEN_INPUT_BLV || current_screen_type == SCREEN_CHANGE_LOCATION) {
        return false;
    }
    return true;
}

/**
 * Makes way for the screen of a button that opens a screen, or closes it when it's open. When that screen is open, it
 * defers the screen's Escape, which closes it. Otherwise it closes the screen shown and clears the status bar, unless
 * the screen shown is a conversation, a house, or a question to enter, leave or travel.
 *
 * @param open                          Whether the button's screen is open, as the current menu.
 * @return                              Whether the button opens its screen now.
 */
static bool makeWayForScreen(bool open) {
    if (open) {
        GUIWindow *screen = pGUIWindow_CurrentMenu.get();
        screen->defer([screen] { screen->escape(); }, DEFERRED_CALL_INPUT);
        return false;
    }
    if (!isWindowSwitchable())
        return false;
    back_to_game();
    onEscape();
    engine->_statusBar->clearAll();
    return true;
}

static void startHirelingDialogue(int slot) {
    assert(slot == 0 || slot == 1);

    if (isHirelingsBlockedOnMap(engine->_currentLoadedMapId) || current_screen_type != SCREEN_GAME)
        return;

    deferredCalls().clearInput();

    FlatHirelings buf;
    buf.Prepare();

    int index = slot + pParty->hirelingScrollPosition;
    if (index < buf.Size()) {
        if (buf.GetSacrificeStatus(index) && buf.GetSacrificeStatus(index)->inProgress)
            return; // Hireling is being dark sacrificed.

        initializeNPCDialogue(-1 - pParty->hirelingScrollPosition - slot, true);
    }
}

template<class Book>
static std::unique_ptr<GUIWindow> makeBook() {
    return std::make_unique<Book>();
}

/**
 * Opens a book of the bookshelf, or closes it when it's open.
 *
 * @param book                          Type of the book's window.
 * @param makeWindow                    Makes the book's window.
 */
static void toggleBook(WindowType book, std::unique_ptr<GUIWindow> (*makeWindow)()) {
    deferredCalls().clearInput();
    if (makeWayForScreen(current_screen_type == SCREEN_BOOKS && pGUIWindow_CurrentMenu->eWindowType == book))
        pGUIWindow_CurrentMenu = makeWindow();
}

GameScreenGui::GameScreenGui(GUIWindow *primaryWindow) :
    _primaryWindow(primaryWindow),
    _minimap({468, 0, 172, 130}),
    _dateTime({139, 117}, dateTimeText),
    _info({468, 130, 172, 184}),
    _lower({468, 314, 172, 166}),
    _foodHint({78, 18}, foodText),
    _goldHint({78, 18}, fundsText),
    _bandPanel({0, 352, 468, 128}) {
    _topStrip.setComposer([](Sizei size) { return mirrorTile(game_ui_topframe->rgba(), size); });
    _topStrip.box().setMinSize({468, 8});
    _topStrip.box().setMaxSize({MAX_LAYOUT_SIZE, 8});
    _leftStrip.setComposer([](Sizei size) { return mirrorTile(game_ui_leftframe->rgba(), size); });
    _leftStrip.box().setMinSize({8, 344});
    _leftStrip.box().setMaxSize({8, MAX_LAYOUT_SIZE});
    _band.setComposer([this](Sizei size) { return composeBand(size); });
    _band.box().setMinSize({468, 128});
    _band.box().setMaxSize({MAX_LAYOUT_SIZE, 128});
    _rightColumn.setComposer([this](Sizei size) { return composeRightColumn(size); });
    _rightColumn.box().setMinSize({172, 480});
    _rightColumn.box().setMaxSize({172, MAX_LAYOUT_SIZE});

    // The minimap and the compass under the frame, which reaches into the info panel, with torchlight and wizard eye
    // in the frame's top corners.
    _minimapFrame.setComposer([](Sizei size) { return growMinimapArea(game_ui_minimap_frame->rgba(), (size.h - 148) / COURSE_HEIGHT); });
    _minimapFrame.setMouseTransparent(true);
    _minimap.addChild(&_minimapView, {20, 16});
    _minimap.addChild(&_compass, {73, 136}); // The compass's opening in the frame. It moves down with the courses.
    _minimap.addChild(&_minimapFrame, {0, 0});
    _minimap.addChild(&_dateTime, {16, 15});
    _minimap.addChild(&_minimapIcons, {0, 0});

    // The party buff icons, with the zoom buttons and the hirelings.
    _buffIcons.box().setFixedSize(_info.legacyRect().size());
    _info.addChild(&_buffIcons, {0, 0});
    setUpButton(&_zoomIn, "Game_ZoomIn", INPUT_ACTION_ZOOM_IN, localization->str(LSTR_ZOOM_IN), game_ui_btn_zoomin);
    setUpButton(&_zoomOut, "Game_ZoomOut", INPUT_ACTION_ZOOM_OUT, localization->str(LSTR_ZOOM_OUT), game_ui_btn_zoomout);
    setUpButton(&_npcLeft, "Game_HirelingsLeft", INPUT_ACTION_INVALID, "", ui_btn_npc_left);
    setUpButton(&_npcRight, "Game_HirelingsRight", INPUT_ACTION_INVALID, "", ui_btn_npc_right);
    _npcLeft.setPressedImage(ui_btn_npc_left, {0, 1}); // The pressed arrows sit lower than the buttons.
    _zoomIn.clicked().connect(this, [this] { zoomIn(); });
    _zoomOut.clicked().connect(this, [this] { zoomOut(); });
    _npcLeft.clicked().connect(this, [this] { scrollHirelingsLeft(); });
    _npcRight.clicked().connect(this, [this] { scrollHirelingsRight(); });
    for (int i = 0; i < _hirelings.size(); i++)
        _hirelings[i].clicked().connect(this, [i] { startHirelingDialogue(i); });
    _zoomRow.setSize({172, 19});
    _zoomRow.addChild(&_zoomIn, {51, 6});
    _zoomRow.addChild(&_zoomOut, {106, 6});
    _info.addChild(&_zoomRow, {0, 0});
    _hirelingsRow.setSize({172, 75}); // The portraits take the mouse a row below them, as buttons do.
    _hirelingsRow.addChild(&_hirelings[0], {23, 0});
    _hirelingsRow.addChild(&_hirelings[1], {93, 0});
    _hirelingsRow.addChild(&_npcLeft, {1, 29});
    _hirelingsRow.addChild(&_npcRight, {158, 29});
    _info.addChild(&_hirelingsRow, {0, 19});
    for (Panel *panel : std::initializer_list<Panel *>{&_minimap, &_zoomRow})
        panel->setWheelActions([this] { zoomIn(); }, [this] { zoomOut(); });
    _hirelingsRow.setWheelActions([this] { scrollHirelingsLeft(); }, [this] { scrollHirelingsRight(); });

    // Food and gold, the bookshelf and the four buttons.
    _lower.addChild(&_counters, {0, 8});
    _lower.addChild(&_foodHint, {8, 8});
    _lower.addChild(&_goldHint, {87, 8});

    struct TomeSpec {
        std::string_view id;
        std::shared_ptr<GraphicsImage> image;
        Pointi position;
        Pointi imageOffset; // Of the tome pulled out.
        const bool *flashes;
        WindowType book;
        std::unique_ptr<GUIWindow> (*makeWindow)();
        InputAction action;
        LstrId hint;
    };
    std::array<TomeSpec, 5> tomes = {{
        {"Game_QuestBook", game_ui_tome_quests, {23, 39}, {2, 2}, &bFlashQuestBook, WINDOW_QUEST_BOOK, &makeBook<GUIWindow_QuestBook>, INPUT_ACTION_OPEN_QUESTS, LSTR_CURRENT_QUESTS},
        {"Game_Autonotes", game_ui_tome_autonotes, {59, 39}, {}, &bFlashAutonotesBook, WINDOW_AUTONOTES_BOOK, &makeBook<GUIWindow_AutonotesBook>, INPUT_ACTION_OPEN_AUTONOTES, LSTR_AUTO_NOTES},
        {"Game_MapBook", game_ui_tome_maps, {78, 39}, {}, nullptr, WINDOW_MAPS_BOOK, &makeBook<GUIWindow_MapBook>, INPUT_ACTION_OPEN_MAP, LSTR_MAPS},
        {"Game_Calendar", game_ui_tome_calendar, {102, 39}, {0, 1}, nullptr, WINDOW_CALENDAR_BOOK, &makeBook<GUIWindow_CalendarBook>, INPUT_ACTION_OPEN_CALENDAR, LSTR_CALENDAR},
        {"Game_HistoryBook", game_ui_tome_storyline, {132, 47}, {}, &bFlashHistoryBook, WINDOW_JOURNAL_BOOK, &makeBook<GUIWindow_JournalBook>, INPUT_ACTION_OPEN_HISTORY, LSTR_HISTORY},
    }};
    for (size_t i = 0; i < tomes.size(); i++) {
        Tome &tome = _tomes[i];
        setUpButton(&tome.button, tomes[i].id, tomes[i].action, localization->str(tomes[i].hint), nullptr);
        tome.button.clicked().connect(this, [book = tomes[i].book, makeWindow = tomes[i].makeWindow] { toggleBook(book, makeWindow); });
        tome.button.setSize(tomes[i].image->size());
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

    setUpButton(&_castSpell, "Game_CastSpell", INPUT_ACTION_OPEN_SPELLBOOK, localization->str(LSTR_CAST_SPELL), game_ui_btn_cast);
    setUpButton(&_rest, "Game_Rest", INPUT_ACTION_REST, localization->str(LSTR_REST), game_ui_btn_rest);
    setUpButton(&_quickReference, "Game_QuickReference", INPUT_ACTION_OPEN_QUICK_REFERENCE, localization->str(LSTR_QUICK_REFERENCE), game_ui_btn_quickref);
    setUpButton(&_gameSettings, "Game_GameSettings", INPUT_ACTION_INVALID, localization->str(LSTR_GAME_OPTIONS), game_ui_btn_settings);
    _castSpell.clicked().connect(this, [this] { toggleSpellbook(); });
    _rest.clicked().connect(this, [this] { openRest(); });
    _quickReference.clicked().connect(this, [this] { toggleQuickReference(); });
    _gameSettings.clicked().connect(this, [this] { openGameMenu(); });
    _lower.addChild(&_castSpell, {8, 136});
    _lower.addChild(&_rest, {50, 136});
    _lower.addChild(&_quickReference, {92, 136});
    _lower.addChild(&_gameSettings, {134, 136});

    for (Button *button : {&_zoomIn, &_zoomOut, &_npcLeft, &_npcRight, &_castSpell, &_rest, &_quickReference, &_gameSettings})
        button->setPressMode(BUTTON_PRESS_IF_ACCEPTED); // Their handlers show them pressed when they act.

    // The status bar text and the four characters.
    _status.setAlignment(LABEL_ALIGN_CENTER);
    _status.setFixedWidth(450);
    _bandPanel.addChild(&_status, {11, 5});
    for (int i = 0; i < _characters.size(); i++) {
        _bandPanel.addChild(&_characters[i], {pPlayerPortraitsXCoords_For_PlayerBuffAnimsDrawing[i] - 11, 28});
        _characters[i].portrait().clicked().connect(this, [i] {
            deferredCalls().clearInput();
            GameUI_OnPlayerPortraitLeftClick(i);
        });
    }

    // The portraits stay centered on the band.
    _bandGrid.addChild(&_band.box(), 0, 0, 1, 3);
    _bandGrid.addChild(&_bandPanel.layoutBox(), 0, 1);
    _bandGrid.setColumn(0, {.stretch = 1});
    _bandGrid.setColumn(2, {.stretch = 1});

    // The minimap at the top, the bookshelf at the bottom, flagstones between the info panel and the bookshelf. Windows
    // that cover the column put their panels in rows 2 and 5, with courses between them.
    _rightGrid.addChild(&_rightColumn.box(), 0, 0, 6, 1);
    _rightGrid.addChild(&_minimap.layoutBox(), 0, 0);
    _rightGrid.addChild(&_info.layoutBox(), 1, 0);
    _rightGrid.setRow(3, {.stretch = 1});
    _rightGrid.addChild(&_lower.layoutBox(), 4, 0);

    // Windows' panels keep their size and stay in the middle of the 3D view, and so does the border around them.
    _viewGrid.centerMiddleCell();
    _viewFrameGrid.centerMiddleCell();
    _viewFrameGrid.addChild(&_viewFrame.box(), 1, 1);

    root().addChild(&_topStrip.box(), 0, 0, 1, 2);
    root().addChild(&_leftStrip.box(), 1, 0);
    _viewport.clicked().connect(this, [] {
        deferredCalls().clearInput();
        engine->onGameViewportClick();
    });
    root().addChild(&_viewport.box(), 1, 1);
    root().addChild(&_viewportIcons.box(), 1, 1);
    root().addChild(&_viewFrameGrid, 1, 1);
    root().addChild(&_viewGrid, 1, 1);
    root().addChild(&_bandGrid, 2, 0, 1, 2);
    root().addChild(&_rightGrid, 0, 2, 3, 1);
    root().setColumn(1, {.stretch = 1});
    root().setRow(1, {.stretch = 1});

    // The right column isn't painted with the others, a window can show through it.
    for (Widget *widget : std::initializer_list<Widget *>{&_topStrip, &_leftStrip, &_band, &_viewport, &_viewportIcons,
                                                         &_minimap, &_info, &_lower, &_bandPanel})
        addWidget(widget);
}

GameScreenGui::~GameScreenGui() = default;

void GameScreenGui::draw() {
    if (_skin != PartyBuffIcons::rightPanelImage()) {
        _skin = PartyBuffIcons::rightPanelImage();
        _topStrip.recompose();
        _leftStrip.recompose();
        _band.recompose();
        _rightColumn.recompose();
        _minimapFrame.recompose();
    }

    pParty->updateDelayedReaction();
    _status.setFont(assets->pFontLucida.get()); // The game screen is made before the fonts are loaded.
    _counters.setFont(assets->pFontSmallnum.get());
    if (std::optional<StatusBar::ForcedText> forced = engine->_statusBar->takeForced()) {
        _status.setText(forced->text);
        _status.setColor(forced->color);
    } else {
        _status.setText(engine->_statusBar->get());
        _status.setColor(uGameUIFontMain, uGameUIFontShadow);
    }
    _npcRight.setPressedImage(ui_btn_npc_right, {0, pParty->alignment == PartyAlignment_Evil ? 3 : 1});

    if (_bookFlashTime > pParty->GetPlayingTime()) { // The party started a new game or loaded an earlier one.
        _bookFlashTime = {};
        _bookFlashOn = false;
    }
    if (pParty->GetPlayingTime() - _bookFlashTime > 128_ticks) {
        _bookFlashTime = pParty->GetPlayingTime();
        _bookFlashOn = !_bookFlashOn;
    }
    bool flashing = _bookFlashOn && current_screen_type != SCREEN_REST;
    for (Tome &tome : _tomes)
        tome.button.setChecked(flashing && tome.flashes && *tome.flashes);

    if (!_columnCovered)
        _rightColumn.paint();
    paint();

    GraphicsImage *backdrop = viewIsLarger() ? viewBackdrop() : nullptr; // The panels cover vanilla's 3D view.
    if (backdrop) {
        Recti pixels = render->uiTransform().toPixels(_viewport.rect());
        render->DrawPainting(backdrop, pixels, centeredCrop(backdrop->size(), pixels.size()));
        render->blurRect(_viewport.rect());
        render->FillRect(_viewport.rect(), VIEW_DIMMING);
    } else if (hidesWorld()) {
        render->FillRect(_viewport.rect(), Color(0, 0, 0));
    } else if (coversView()) {
        if (viewIsLarger()) // The panels cover vanilla's 3D view.
            render->blurRect(_viewport.rect());
        render->FillRect(_viewport.rect(), VIEW_DIMMING);
    }
    if (_viewFrame.isVisible())
        _viewFrame.paint();

    if (const Panel *columnTop = partAt(GAME_SCREEN_COLUMN_TOP); _columnCovered && columnTop && !pMovie_Track)
        MinimapIcons::paintAt(columnTop->rect().topLeft());
}

bool GameScreenGui::viewIsLarger() const {
    return _viewport.rect().size() != VIEW_OPENING_SIZE;
}

bool GameScreenGui::showsWorldAroundView() const {
    return coversView() && !hidesWorld() && viewIsLarger();
}

void GameScreenGui::addPart(GameScreenOverlay *window, Panel *panel, GameScreenPlace place) {
    switch (place) {
    case GAME_SCREEN_VIEW:
        _viewGrid.addChild(&panel->layoutBox(), 1, 1);
        break;
    case GAME_SCREEN_LOWER:
        static_cast<CanvasPanel *>(panel)->setSize(_lower.legacyRect().size());
        _lower.canvas().addChild(&panel->layoutBox(), {0, 0});
        break;
    case GAME_SCREEN_BAND:
        static_cast<CanvasPanel *>(panel)->setSize(_bandPanel.legacyRect().size());
        _bandPanel.canvas().addChild(&panel->layoutBox(), {0, 0});
        break;
    case GAME_SCREEN_INFO:
        static_cast<CanvasPanel *>(panel)->setSize(_info.legacyRect().size());
        _info.canvas().addChild(&panel->layoutBox(), {0, 0});
        break;
    case GAME_SCREEN_COLUMN_TOP:
    case GAME_SCREEN_COLUMN_WINDOW:
        _rightGrid.addChild(&panel->layoutBox(), 2, 0, 2, 1);
        break;
    case GAME_SCREEN_COLUMN_BOTTOM:
        static_cast<CanvasPanel *>(panel)->setSize({172, 128});
        _rightGrid.addChild(&panel->layoutBox(), 5, 0);
        break;
    case GAME_SCREEN_VIEW_AREA:
        root().addChild(&panel->layoutBox(), 0, 0, 2, 2);
        break;
    case GAME_SCREEN_WORLD:
        root().addChild(&panel->layoutBox(), 1, 1);
        break;
    case GAME_SCREEN_WHOLE_SCREEN:
        root().addChild(&panel->layoutBox(), 0, 0, 3, 4);
        break;
    }
    addOverlay(panel, &window->focusScope());
    _parts.push_back({window, panel, place});
}

void GameScreenGui::paintColumnFrame() {
    _rightColumn.paint();
}

std::optional<int> GameScreenGui::characterAt(Pointi point) const {
    if (!_bandPanel.isVisible() || !_bandPanel.rect().contains(point))
        return std::nullopt;
    return (point.x - _bandPanel.rect().x) / 118;
}

bool GameScreenGui::isOverBuffIcons(Pointi point) const {
    return _info.isVisible() && Recti(_info.rect().topLeft() + Pointi(8, 110), Sizei(161, 61)).contains(point);
}

std::optional<int> GameScreenGui::hirelingAt(Pointi point) const {
    if (!_info.isVisible())
        return std::nullopt;
    for (int i = 0; i < 2; i++)
        if (_hirelings[i].hitRect().contains(point))
            return i;
    return std::nullopt;
}

std::optional<std::string> GameScreenGui::minimapHintAt(Pointi point) const {
    if (!_minimap.isVisible() || !_minimap.rect().contains(point))
        return std::nullopt;
    return _minimapView.hintAt(point - _minimapView.rect().topLeft());
}

Pointi GameScreenGui::legacyPoint(Pointi point) const {
    if (root().geometry().size() == LEGACY_UI_SIZE)
        return point; // Everything is where vanilla has it.

    for (const LegacyRegion &region : legacyRegions())
        if (region.rect.contains(point))
            return point - region.rect.topLeft() + region.legacyRect.topLeft();
    return Pointi(-1, -1);
}

Pointi GameScreenGui::popupOffset(PopupAnchor anchor) const {
    const Panel *view = partAt(GAME_SCREEN_VIEW);
    Recti frame = view && view->isVisible() ? view->rect() : _viewport.rect();
    Recti legacy(LEGACY_VIEWPORT.topLeft(), VIEW_OPENING_SIZE);
    int x = frame.center().x - legacy.center().x;
    if (anchor == POPUP_ANCHOR_PORTRAITS)
        return Pointi(x, _bandPanel.offset().y);
    if (anchor == POPUP_ANCHOR_PARTY_INFO)
        return Pointi(x, _info.offset().y);
    if (anchor == POPUP_ANCHOR_MINIMAP)
        return Pointi(_minimap.offset().x, _minimap.offset().y + _minimap.rect().h - _minimap.legacyRect().h);
    return Pointi(x, frame.y - legacy.y);
}

void GameScreenGui::scrollHirelingsLeft() {
    _npcLeft.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    if (pParty->hirelingScrollPosition > 0)
        --pParty->hirelingScrollPosition;
}

void GameScreenGui::scrollHirelingsRight() {
    _npcRight.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    int maxScrollPosition = (!pParty->pHirelings[0].name.empty()) +
                            (!pParty->pHirelings[1].name.empty()) +
                            (uint8_t)pParty->cNonHireFollowers - 2;
    if (pParty->hirelingScrollPosition < maxScrollPosition)
        ++pParty->hirelingScrollPosition;
}

void GameScreenGui::unplace() {
    Gui::unplace();
    for (const Part &part : _parts)
        part.window->frameRect = Recti(Pointi(0, 0), LEGACY_UI_SIZE);
}

const FocusScope *GameScreenGui::activeFocusScope() const {
    if (auto *overlay = dynamic_cast<GameScreenOverlay *>(activeWindow(this)))
        return &overlay->focusScope();
    return Gui::activeFocusScope();
}

void GameScreenGui::prepareLayout(Sizei size) {
    GameScreenOverlay *overlay = topOverlay();
    for (Widget *widget : std::initializer_list<Widget *>{&_viewport, &_minimap, &_lower, &_buffIcons, &_zoomRow, &_hirelings[0], &_hirelings[1]})
        widget->setTransparentForMouseEvents(overlay != nullptr);
    _info.setTransparentForMouseEvents(overlay && overlay->hirelingInput() != HIRELINGS_SCROLLABLE);
    for (Tome &tome : _tomes)
        tome.pulledOut.setVisible(std::ranges::any_of(_parts, [&](const Part &part) { return part.window->eWindowType == tome.book; }));
    _viewportIcons.setVisible(!coversView());

    // Like under vanilla's windows, which cover the whole screen, windows under the topmost one don't take the mouse.
    bool takesMouse = true;
    for (GUIWindow *window : lWindowList) {
        auto part = std::ranges::find(_parts, window, &Part::window);
        if (part == _parts.end())
            continue;
        for (const Part &windowPart : _parts)
            if (windowPart.window == window)
                windowPart.panel->setTransparentForMouseEvents(!takesMouse);
        takesMouse = takesMouse && part->window->belongsToWindowBelow();
    }
    _bandPanel.setTransparentForMouseEvents(overlay && overlay->characterInput() != CHARACTERS_ACTIVE);
    _status.setVisible(!overlay || overlay->showsStatusText());

    bool columnCovered = coversColumn();
    bool columnTablet = false; // Whether the topmost window in the column, a house's conversations aside, has a tablet.
    for (GUIWindow *window : lWindowList) {
        auto columnPart = std::ranges::find_if(_parts, [window](const Part &part) {
            return part.window == window && (part.place == GAME_SCREEN_COLUMN_TOP || part.place == GAME_SCREEN_COLUMN_WINDOW);
        });
        if (columnPart == _parts.end() || columnPart->window->belongsToWindowBelow())
            continue;
        columnTablet = columnPart->window->hasColumnTablet();
        break;
    }
    if (columnCovered != _columnCovered || columnTablet != _columnTablet) {
        _columnCovered = columnCovered;
        _columnTablet = columnTablet;
        _rightColumn.recompose();
        for (Widget *panel : std::initializer_list<Widget *>{&_minimap, &_info, &_lower})
            panel->setVisible(!columnCovered);
    }
    for (const Part &part : _parts) {
        part.window->setColumnHeight(size.h - 128);
    }

    float scale = render->uiTransform().scale;
    _courses = std::min(MAX_COURSES, std::max(0, size.h - 480) / COURSE_HEIGHT);

    // The redrawn buff icons are made for a right panel that starts on an even unit, see `BuffIconRedraw.h`. The info
    // panel moves down by the courses, so at 1.5x they come in pairs, and the column is kept off odd columns.
    bool redrawnIcons = scale == 1.5f;
    if (redrawnIcons)
        _courses -= _courses % 2;
    int margin = redrawnIcons && size.w % 2 ? 1 : 0;
    root().setColumn(3, {.minSize = margin, .maxSize = margin});

    Sizei viewSize(size.w - 8 - 172 - margin, size.h - 8 - 128); // What the strips, the right column and the band leave.
    for (const Part &part : _parts)
        if (part.place == GAME_SCREEN_VIEW)
            part.window->fitView(viewSize);
    auto topDown = std::views::reverse(_parts);
    auto top = std::ranges::find(topDown, GAME_SCREEN_VIEW, &Part::place);
    if (top != topDown.end()) {
        _viewFrame.fit(top->window->viewFrameStyle(), top->panel->layoutBox().minSize(), viewSize);
    } else {
        _viewFrame.fit(VIEW_FRAME_NONE, {}, viewSize);
    }

    int growth = COURSE_HEIGHT * _courses;
    _minimap.setSize({172, 130 + growth});
    _dateTime.setSize({139, 117 + growth});
    bool showsMap = !pMovie_Track && uGameState != GAME_STATE_CHANGE_LOCATION;
    for (Widget *widget : std::initializer_list<Widget *>{&_minimapView, &_compass, &_minimapFrame})
        widget->setVisible(showsMap);
    _minimapIcons.setVisible(!pMovie_Track);
    _minimapView.box().setFixedSize({137, 117 + growth});
    _compass.box().setFixedSize({26, game_ui_minimap_compass ? game_ui_minimap_compass->height() : 0});
    _minimap.moveChild(&_compass, {73, 136 + growth});
    _minimapFrame.box().setFixedSize({game_ui_minimap_frame ? game_ui_minimap_frame->width() : 0, 148 + growth});
    _minimapIcons.box().setFixedSize({172, 130 + growth});
}

void GameScreenGui::finishLayout() {
    for (const Part &part : _parts)
        if (part.place == GAME_SCREEN_VIEW)
            part.window->frameRect = Recti(part.panel->rect().topLeft() - LEGACY_VIEWPORT.topLeft(), LEGACY_UI_SIZE);
}

std::vector<GameScreenGui::LegacyRegion> GameScreenGui::legacyRegions() const {
    std::vector<LegacyRegion> result;
    auto region = [](const Recti &legacyRect, const Widget *widget) {
        return LegacyRegion{legacyRect, Recti(widget->rect().topLeft(), legacyRect.size())};
    };
    for (const HudPanel *panel : {&_minimap, &_info, &_lower, &_bandPanel})
        if (panel->isVisible())
            result.push_back(region(panel->legacyRect(), panel));
    for (const Part &part : std::views::reverse(_parts)) { // Topmost first, the first region that holds a point wins.
        if (!part.panel->isVisible())
            continue;
        if (part.place == GAME_SCREEN_VIEW)
            result.push_back(region(Recti(LEGACY_VIEWPORT.topLeft(), part.panel->rect().size()), part.panel));
        if (part.place == GAME_SCREEN_COLUMN_TOP || part.place == GAME_SCREEN_COLUMN_WINDOW)
            result.push_back(region(Recti(468, 0, 172, 352), part.panel));
        if (part.place == GAME_SCREEN_COLUMN_BOTTOM)
            result.push_back(region(Recti(468, 352, 172, 128), part.panel));
    }
    return result;
}

void GameScreenGui::removeParts(GameScreenOverlay *window) {
    for (const Part &part : _parts) {
        if (part.window != window)
            continue;
        part.panel->unplaced();
        part.panel->layoutBox().parent()->removeChild(&part.panel->layoutBox());
        removeOverlay(part.panel);
    }
    std::erase_if(_parts, [window](const Part &part) { return part.window == window; });
}

GameScreenOverlay *GameScreenGui::topOverlay() const {
    for (GUIWindow *window : lWindowList)
        for (const Part &part : _parts)
            if (part.window == window)
                return part.window;
    return nullptr;
}

bool GameScreenGui::coversView() const {
    return std::ranges::any_of(_parts, [](const Part &part) { return part.place == GAME_SCREEN_VIEW; });
}

bool GameScreenGui::coversColumn() const {
    return std::ranges::any_of(_parts, [](const Part &part) {
        return part.place == GAME_SCREEN_COLUMN_TOP || part.place == GAME_SCREEN_COLUMN_BOTTOM ||
               part.place == GAME_SCREEN_COLUMN_WINDOW;
    });
}

bool GameScreenGui::hidesWorld() const {
    return std::ranges::any_of(_parts, [](const Part &part) { return part.window->hidesWorld(); });
}

GraphicsImage *GameScreenGui::viewBackdrop() const {
    for (const Part &part : std::views::reverse(_parts)) {
        GraphicsImage *backdrop = part.window->viewBackdrop();
        assert(!backdrop || part.window->hidesWorld());
        if (backdrop)
            return backdrop;
    }
    return nullptr;
}

const Panel *GameScreenGui::partAt(GameScreenPlace place) const {
    for (const Part &part : std::views::reverse(_parts))
        if (part.place == place)
            return part.panel;
    return nullptr;
}

RgbaImage GameScreenGui::composeBand(Sizei size) const {
    RgbaImage base = RgbaImage::copy(game_ui_bottomframe->rgba());
    blendImage(&base, game_ui_statusbar->rgba(), {0, 0});
    if (size.w == base.width())
        return base;

    int dx = _bandPanel.offset().x;

    // Plain slab from the clean columns between the portraits, then bays where more portraits would be on the
    // 115 unit pitch, then the portraits themselves.
    std::array plain = {cropImage(base, {108, 0, 28, 128}), cropImage(base, {223, 0, 26, 128}), cropImage(base, {337, 0, 26, 128})};
    std::array<RgbaImageView, 3> plainViews = {plain[0], plain[1], plain[2]};
    RgbaImage result = crossfadeTile(plainViews, size.w, 8);

    std::array bays = {cropImage(base, {99, 0, 44, 128}), cropImage(base, {214, 0, 44, 128}), cropImage(base, {329, 0, 44, 128})};
    for (int k = floorDiv(-(dx + 99), 115) - 1; dx + 99 + 115 * k < size.w; k++)
        if (k < 0 || k > 2)
            featherPaste(&result, bays[((k % 3) + 3) % 3], {dx + 99 + 115 * k, 0}, 4);

    featherPaste(&result, cropImage(base, {12, 0, 440, 128}), {12 + dx, 0}, 8);
    pasteImage(&result, cropImage(base, {0, 0, 12, 128}), {0, 0});
    pasteImage(&result, cropImage(base, {452, 0, 16, 128}), {size.w - 16, 0});

    // The status bar ledge stays where the portraits are and is mirrored outwards from both of its ends.
    RgbaImage ledge = cropImage(base, {10, 0, 448, 23});
    RgbaImage mirrored = mirrorLeftRight(ledge);
    int x0 = dx + 10;
    for (int x = x0, i = 0; x < size.w; x += ledge.width(), i++)
        pasteImage(&result, i % 2 ? mirrored : ledge, {x, 0});
    for (int x = x0 - ledge.width(), i = 1; x + ledge.width() > 0; x -= ledge.width(), i++)
        pasteImage(&result, i % 2 ? mirrored : ledge, {x, 0});
    pasteImage(&result, cropImage(base, {0, 0, 10, 23}), {0, 0});
    pasteImage(&result, cropImage(base, {458, 0, 10, 23}), {size.w - 10, 0});
    return result;
}

RgbaImage GameScreenGui::composeRightColumn(Sizei size) const {
    if (_columnCovered) {
        // The paperdoll frame. Its window grows down to its bottom for a tablet, its flagstones fill the gap otherwise.
        RgbaImageView frame = game_ui_right_panel_frame->rgba();
        RgbaImage result = RgbaImage::solid(Color(), size);
        int gap = size.h - 480;
        if (_columnTablet && gap > 0) {
            pasteImage(&result, growHeight(cropImage(frame, {0, 0, 172, 352}), 352 + gap, 16), {0, 0});
        } else {
            pasteImage(&result, cropImage(frame, {0, 0, 172, 352}), {0, 0});
            if (gap > 0)
                pasteImage(&result, flagstones(gap), {0, 352});
        }
        pasteImage(&result, cropImage(frame, {0, 352, 172, 128}), {0, size.h - 128});
        return result;
    }

    RgbaImageView panel = PartyBuffIcons::rightPanelImage()->rgba();
    int gap = size.h - 480 - COURSE_HEIGHT * _courses;
    if (_courses == 0 && gap == 0)
        return RgbaImage::copy(panel.pixels().data(), panel.size());

    RgbaImage result = RgbaImage::solid(Color(), size);
    pasteImage(&result, growMinimapArea(cropImage(panel, {0, 0, 172, 148}), _courses), {0, 0});
    pasteImage(&result, cropImage(panel, {0, 148, 172, 166}), {0, 148 + COURSE_HEIGHT * _courses});
    if (gap > 0)
        pasteImage(&result, flagstones(gap), {0, 314 + COURSE_HEIGHT * _courses});
    pasteImage(&result, cropImage(panel, {0, 314, 172, 166}), {0, size.h - 166});
    return result;
}

void GameScreenGui::zoomIn() {
    if (current_screen_type != SCREEN_GAME)
        return;
    _zoomIn.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);

    setMinimapZoom(viewparams->uMinimapZoom * 2);
}

void GameScreenGui::zoomOut() {
    if (current_screen_type != SCREEN_GAME)
        return;
    _zoomOut.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);

    setMinimapZoom(viewparams->uMinimapZoom / 2);
}

void GameScreenGui::toggleSpellbook() {
    if (pTurnEngine->turn_stage == TE_MOVEMENT)
        return;
    if (engine->IsUnderwater()) {
        engine->_statusBar->setEvent(LSTR_YOU_CAN_NOT_DO_THAT_WHILE_YOU_ARE);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    deferredCalls().clearInput();
    if (!pParty->hasActiveCharacter() || pParty->activeCharacter().timeToRecovery || !makeWayForScreen(current_screen_type == SCREEN_SPELL_BOOK))
        return;
    _castSpell.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_Spellbook>();
}

void GameScreenGui::openRest() {
    deferredCalls().clearInput();
    if (current_screen_type != SCREEN_GAME)
        return;
    closeTargetedSpellWindow();

    if (CheckActors_proximity()) {
        if (pParty->bTurnBasedModeOn) {
            engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_IN_TURN_BASED_MODE);
            return;
        }

        if (pParty->uFlags & (PARTY_FLAG_AIRBORNE | PARTY_FLAG_STANDING_ON_WATER)) {
            engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_HERE);
        } else {
            engine->_statusBar->setEvent(LSTR_THERE_ARE_HOSTILE_ENEMIES_NEAR);
        }

        if (!pParty->hasActiveCharacter())
            return;
        pParty->activeCharacter().playReaction(SPEECH_CANT_REST_HERE);
        return;
    }
    if (pParty->bTurnBasedModeOn) {
        engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_IN_TURN_BASED_MODE);
        return;
    }

    if (!(pParty->uFlags & (PARTY_FLAG_AIRBORNE | PARTY_FLAG_STANDING_ON_WATER))) {
        pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_Rest>();
        return;
    } else {
        if (pParty->uFlags & PARTY_FLAG_AIRBORNE)
            MM_TRACE("Party is airborne");
        if (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER)
            MM_TRACE("Party on water");
    }

    if (pParty->bTurnBasedModeOn) {
        engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_IN_TURN_BASED_MODE);
        return;
    }

    if (pParty->uFlags & (PARTY_FLAG_AIRBORNE | PARTY_FLAG_STANDING_ON_WATER)) {
        engine->_statusBar->setEvent(LSTR_YOU_CANT_REST_HERE);
    } else {
        engine->_statusBar->setEvent(LSTR_THERE_ARE_HOSTILE_ENEMIES_NEAR);
    }

    if (!pParty->hasActiveCharacter())
        return;
    pParty->activeCharacter().playReaction(SPEECH_CANT_REST_HERE);
}

void GameScreenGui::toggleQuickReference() {
    deferredCalls().clearInput();
    if (!makeWayForScreen(current_screen_type == SCREEN_QUICK_REFERENCE))
        return;
    _quickReference.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_QuickReference>();
}

void GameScreenGui::openGameMenu() {
    if (current_screen_type != SCREEN_GAME) {
        pGUIWindow_CurrentMenu = nullptr;
        gameTimer->setPaused(false);
        current_screen_type = SCREEN_GAME;
    }

    gamma_preview_image = GraphicsImage::Create(render->MakeViewportScreenshot(155, 117));

    _gameSettings.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    defer([this] { _primaryWindow->escape(); }, DEFERRED_CALL_INPUT);
}

GameScreenOverlay::GameScreenOverlay(WindowType type, CharacterInput characters, HirelingInput hirelings) :
    GUIWindow(type, {0, 0}, render->GetRenderDimensions()),
    _characters(characters),
    _hirelings(hirelings) {
    if (GameScreenGui *screen = gameScreen())
        screen->activeFocusScopeChanged(); // The new window is the screen's active one.
}

GameScreenOverlay::~GameScreenOverlay() {
    if (GameScreenGui *screen = gameScreen()) {
        setVisible(false); // The window under it becomes the active one before this one's parts leave the screen.
        screen->removeParts(this);
    }
}

Gui *GameScreenOverlay::gui() {
    return gameScreen();
}

void GameScreenOverlay::Update() {
    gameScreen()->relayout(); // For the widgets the window changed in its Update().
    if (std::ranges::contains(_parts, &_columnWindow) && _columnWindow.isVisible()) {
        _columnWindow.paint();
        gameScreen()->paintColumnFrame();
    }
    for (Panel *part : _parts)
        if (part != &_columnWindow && part->isVisible())
            part->paint();
}

void GameScreenOverlay::setColumnHeight(int height) {
    _columnTop.setSize({172, height});
    _columnWindow.setSize({172, height});
    _tablet.box().setFixedSize({161, height + 2}); // Vanilla's tablet is two units taller than the column's window.
    if (_columnBody.parent())
        _columnTop.moveChild(&_columnBody, {0, std::max(0, (height - 352) / 2)});
}

std::vector<Widget *> GameScreenOverlay::topLevelWidgets() {
    if (gui() != gameScreen())
        return GUIWindow::topLevelWidgets();
    return std::vector<Widget *>(_parts.begin(), _parts.end());
}

CanvasPanel &GameScreenOverlay::view() {
    _view.setAbsorbsInput(true);
    addPart(&_view, GAME_SCREEN_VIEW);
    return _view;
}

CanvasPanel &GameScreenOverlay::lower() {
    _lower.setMouseTransparent(true);
    addPart(&_lower, GAME_SCREEN_LOWER);
    return _lower;
}

CanvasPanel &GameScreenOverlay::band() {
    _band.setMouseTransparent(true);
    addPart(&_band, GAME_SCREEN_BAND);
    return _band;
}

CanvasPanel &GameScreenOverlay::info() {
    _info.setMouseTransparent(true);
    addPart(&_info, GAME_SCREEN_INFO);
    return _info;
}

CanvasPanel &GameScreenOverlay::columnTop() {
    _columnTop.setMouseTransparent(true);
    addPart(&_columnTop, GAME_SCREEN_COLUMN_TOP);
    return _columnTop;
}

CanvasPanel &GameScreenOverlay::columnBody() {
    if (!_columnBody.parent()) {
        _columnBody.setMouseTransparent(true);
        _columnBody.setSize({172, 352});
        columnTop().addChild(&_columnBody, {0, 0});
    }
    return _columnBody;
}

CanvasPanel &GameScreenOverlay::columnBottom() {
    _columnBottom.setMouseTransparent(true);
    if (!_counters.parent()) {
        _counters.setFont(assets->pFontSmallnum.get());
        _columnBottom.addChild(&_counters, {0, 29});
    }
    addPart(&_columnBottom, GAME_SCREEN_COLUMN_BOTTOM);
    return _columnBottom;
}

GridPanel &GameScreenOverlay::viewArea() {
    assert(!std::ranges::contains(_parts, &_view));
    _viewArea.setMouseTransparent(true);
    _viewArea.grid().setRow(0, {.stretch = 1});
    _viewArea.grid().setColumn(0, {.stretch = 1});
    addPart(&_viewArea, GAME_SCREEN_VIEW_AREA);
    return _viewArea;
}

GridPanel &GameScreenOverlay::world() {
    _world.setMouseTransparent(true);
    _world.grid().setRow(0, {.stretch = 1});
    _world.grid().setColumn(0, {.stretch = 1});
    addPart(&_world, GAME_SCREEN_WORLD);
    return _world;
}

GridPanel &GameScreenOverlay::wholeScreen() {
    _wholeScreen.setMouseTransparent(true);
    _wholeScreen.grid().setRow(0, {.stretch = 1});
    _wholeScreen.grid().setColumn(0, {.stretch = 1});
    addPart(&_wholeScreen, GAME_SCREEN_WHOLE_SCREEN);
    return _wholeScreen;
}

CanvasPanel &GameScreenOverlay::columnWindow() {
    _columnWindow.setMouseTransparent(true);
    addPart(&_columnWindow, GAME_SCREEN_COLUMN_WINDOW);
    return _columnWindow;
}

void GameScreenOverlay::showColumnTablet() {
    _tablet.setComposer([](Sizei size) {
        return growHeight(assets->getIcon(columnTabletNames[pParty->alignment])->rgba(), size.h, 16);
    });
    columnWindow().addChild(&_tablet, {9, 0});
}

void GameScreenOverlay::addPart(Panel *panel, GameScreenPlace place) {
    if (!std::ranges::contains(_parts, panel)) {
        gameScreen()->addPart(this, panel, place);
        _parts.push_back(panel);
    }
}

/**
 * What the quick save key does: saves the game, except in the Arena. Outside the game, as in the main menu, it does
 * nothing.
 */
static void quickSave() {
    if (GetCurrentMenuID() != MENU_NONE)
        return;

    if (engine->_currentLoadedMapId == MAP_ARENA) {
        engine->_statusBar->setEvent(LSTR_NO_SAVING_IN_THE_ARENA);
        pAudioPlayer->playUISound(SOUND_error);
    } else {
        quickSaveGame();
    }
}

/**
 * What the quick load key does in the game: loads the quick save. Outside the game it does nothing, the main menu and
 * its load screen have shortcuts of their own.
 */
static void quickLoad() {
    if (GetCurrentMenuID() != MENU_NONE)
        return;

    quickLoadGame();
}

GUIWindow_GameUi::GUIWindow_GameUi() : GUIWindow(WINDOW_GAME_UI, {0, 0}, render->GetRenderDimensions()) {
    _quickSave.setActions({INPUT_ACTION_QUICK_SAVE});
    _quickSave.setAutoRepeat(false);
    _quickSave.activated().connect(this, [this] {
        if (current_screen_type == SCREEN_GAME)
            defer(quickSave, DEFERRED_CALL_INPUT);
    });
    addShortcut(&_quickSave);
    _quickLoad.setActions({INPUT_ACTION_QUICK_LOAD});
    _quickLoad.setContext(SHORTCUT_APPLICATION);
    _quickLoad.setAutoRepeat(false);
    _quickLoad.activated().connect(this, [this] { defer(quickLoad, DEFERRED_CALL_INPUT); });
    addShortcut(&_quickLoad);
}

GUIWindow_GameUi::~GUIWindow_GameUi() = default;

Gui *GUIWindow_GameUi::gui() {
    return _gui.get();
}

bool GUIWindow_GameUi::escape() {
    back_to_game();
    deferredCalls().clearInput();
    if (!pGUIWindow_CastTargetedSpell) {
        _gui->gameSettingsButton().showPressed();

        deferredCalls().clearInput();
        runGameMenu();
    } else {
        pGUIWindow_CastTargetedSpell = nullptr;
        mouse->SetCursorImage("MICON1");
        engine->_statusBar->clearEvent();
        IsEnchantingInProgress = false;
        back_to_game();
    }
    return true;
}

void GUIWindow_GameUi::createGui() {
    _gui = std::make_unique<GameScreenGui>(this);
}

GameScreenGui *gameScreen() {
    auto *window = dynamic_cast<GUIWindow_GameUi *>(pPrimaryWindow.get());
    return window ? window->gameScreen() : nullptr;
}

Pointi GameUI_LegacyPoint(Pointi point) {
    if (auto *screen = dynamic_cast<GameScreenGui *>(Gui::active()))
        return screen->legacyPoint(point);
    return point;
}
