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

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/Localization.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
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
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIQuickReference.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UISpell.h"
#include "GUI/UI/UISpellbook.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/Widgets/FrameArt.h"
#include "GUI/UiPresentation.h"

#include "Library/Logger/Logger.h"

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
 * @param size                          Size of the right column.
 * @param tablet                        Whether the frame's window reaches down to the column's bottom panel, for a
 *                                      dialogue tablet. Otherwise flagstones fill what vanilla's column doesn't have.
 * @return                              The paperdoll's frame for the column, with a transparent window.
 */
static RgbaImage composeColumnFrame(Sizei size, bool tablet) {
    RgbaImageView frame = game_ui_right_panel_frame->rgba();
    RgbaImage result = RgbaImage::solid(Color(), size);
    int gap = size.h - 480;
    if (tablet && gap > 0) {
        pasteImage(&result, growHeight(cropImage(frame, {0, 0, 172, 352}), 352 + gap, 16), {0, 0});
    } else {
        pasteImage(&result, cropImage(frame, {0, 0, 172, 352}), {0, 0});
        if (gap > 0)
            pasteImage(&result, flagstones(gap), {0, 352});
    }
    pasteImage(&result, cropImage(frame, {0, 352, 172, 128}), {0, size.h - 128});
    return result;
}

/**
 * What the game screen's shortcuts do that the key menu shows. The keys of the other shortcuts yield to these, as the
 * key menu doesn't tell the player when they clash.
 */
static constexpr std::initializer_list<InputAction> KEY_MENU_ACTIONS = {
    INPUT_ACTION_OPEN_QUESTS, INPUT_ACTION_OPEN_AUTONOTES, INPUT_ACTION_OPEN_MAP, INPUT_ACTION_OPEN_CALENDAR,
    INPUT_ACTION_OPEN_SPELLBOOK, INPUT_ACTION_REST, INPUT_ACTION_OPEN_QUICK_REFERENCE, INPUT_ACTION_ZOOM_IN,
    INPUT_ACTION_ZOOM_OUT, INPUT_ACTION_NEXT_CHAR
};

/**
 * @param button                        Button to set up.
 * @param id                            Id for tests, or empty.
 * @param action                        Action whose key presses the button, or `INPUT_ACTION_INVALID` for none.
 * @param hint                          Status bar text.
 */
static void setUpButton(Button *button, std::string_view id, InputAction action, std::string_view hint) {
    button->setId(std::string(id));
    button->setAction(action);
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

static bool isWindowSwitchable() {
    if (current_screen_type == SCREEN_NPC_DIALOGUE || current_screen_type == SCREEN_HOUSE
        || current_screen_type == SCREEN_INPUT_BLV || current_screen_type == SCREEN_CHANGE_LOCATION) {
        return false;
    }
    return true;
}

/**
 * Makes way for the screen of a button that opens a screen, or closes it when it's open. Otherwise it closes the screen
 * shown and clears the status bar, unless the screen shown is a conversation, a house, or a question to enter, leave or
 * travel.
 *
 * @param open                          Whether the button's screen is open, as the current menu.
 * @return                              Whether the button opens its screen now.
 */
static bool makeWayForScreen(bool open) {
    if (open) {
        pGUIWindow_CurrentMenu->escape();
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
    if (makeWayForScreen(current_screen_type == SCREEN_BOOKS && pGUIWindow_CurrentMenu->eWindowType == book))
        pGUIWindow_CurrentMenu = makeWindow();
}

static void cycleActiveCharacter() {
    if (pParty->hasActiveCharacter())
        pParty->setActiveCharacterIndex(cycleCharacter(keyboardInputHandler->IsAdventurerBackcycleToggled()));
}

GameScreen::GameScreen() :
    GUIWindow(WINDOW_GAME_UI, {0, 0}, render->GetRenderDimensions()),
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
    _columnArt.setComposer([this](Sizei size) { return composeRightColumn(size); });
    _columnArt.box().setMinSize({172, 480});
    _columnArt.box().setMaxSize({172, MAX_LAYOUT_SIZE});

    // The minimap and the compass under the frame, which reaches into the info panel, with torchlight and wizard eye
    // in the frame's top corners.
    _minimapFrame.setComposer([](Sizei size) { return growMinimapArea(game_ui_minimap_frame->rgba(), (size.h - 148) / COURSE_HEIGHT); });
    _minimapFrame.setTransparentForMouseEvents(true);
    _minimap.addChild(&_minimapView, {20, 16});
    _minimap.addChild(&_compass, {73, 136}); // The compass's opening in the frame. It moves down with the courses.
    _minimap.addChild(&_minimapFrame, {0, 0});
    _minimap.addChild(&_dateTime, {16, 15});
    _minimap.addChild(&_minimapIcons, {0, 0});

    // The party buff icons, with the zoom buttons and the hirelings.
    _buffIcons.box().setFixedSize(_info.legacyRect().size());
    _info.addChild(&_buffIcons, {0, 0});
    setUpButton(&_zoomIn, "Game_ZoomIn", INPUT_ACTION_ZOOM_IN, localization->str(LSTR_ZOOM_IN));
    setUpButton(&_zoomOut, "Game_ZoomOut", INPUT_ACTION_ZOOM_OUT, localization->str(LSTR_ZOOM_OUT));
    setUpButton(&_npcLeft, "Game_HirelingsLeft", INPUT_ACTION_INVALID, "");
    setUpButton(&_npcRight, "Game_HirelingsRight", INPUT_ACTION_INVALID, "");
    _zoomIn.clicked().connect(this, [this] { zoomIn(); });
    _zoomOut.clicked().connect(this, [this] { zoomOut(); });
    _npcLeft.clicked().connect(this, [this] { scrollHirelingsLeft(); });
    _npcRight.clicked().connect(this, [this] { scrollHirelingsRight(); });
    for (int i = 0; i < _hirelings.size(); i++) {
        _hirelings[i].yieldTo(KEY_MENU_ACTIONS);
        _hirelings[i].clicked().connect(this, [this, i] { hirelingClicked(i); });
    }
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
        setUpButton(&tome.button, tomes[i].id, tomes[i].action, localization->str(tomes[i].hint));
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
    _tomes.back().button.yieldTo(KEY_MENU_ACTIONS); // The history.
    for (size_t i = 0; i < tomes.size(); i++)
        _lower.addChild(&_tomes[i].pulledOut, tomes[i].position + tomes[i].imageOffset);

    setUpButton(&_castSpell, "Game_CastSpell", INPUT_ACTION_OPEN_SPELLBOOK, localization->str(LSTR_CAST_SPELL));
    setUpButton(&_rest, "Game_Rest", INPUT_ACTION_REST, localization->str(LSTR_REST));
    setUpButton(&_quickReference, "Game_QuickReference", INPUT_ACTION_OPEN_QUICK_REFERENCE, localization->str(LSTR_QUICK_REFERENCE));
    setUpButton(&_gameSettings, "Game_GameSettings", INPUT_ACTION_INVALID, localization->str(LSTR_GAME_OPTIONS));
    _castSpell.clicked().connect(this, [this] { toggleSpellbook(); });
    _rest.clicked().connect(this, [this] { openRest(); });
    _quickReference.clicked().connect(this, [this] { toggleQuickReference(); });
    _gameSettings.clicked().connect(this, [this] { openGameMenu(); });
    _lower.addChild(&_castSpell, {8, 136});
    _lower.addChild(&_rest, {50, 136});
    _lower.addChild(&_quickReference, {92, 136});
    _lower.addChild(&_gameSettings, {134, 136});

    for (Button *button : {&_zoomIn, &_zoomOut, &_npcLeft, &_npcRight, &_castSpell, &_rest, &_quickReference, &_gameSettings})
        button->setShowsPress(false); // Their handlers show them pressed when they act.

    // The status bar text and the four characters.
    _status.setAlignment(LABEL_ALIGN_CENTER);
    _status.setFixedWidth(450);
    _bandPanel.addChild(&_status, {11, 5});
    for (int i = 0; i < _characters.size(); i++) {
        _bandPanel.addChild(&_characters[i], {pPlayerPortraitsXCoords_For_PlayerBuffAnimsDrawing[i] - 11, 28});
        _characters[i].portrait().yieldTo(KEY_MENU_ACTIONS);
        _characters[i].portrait().clicked().connect(this, [i] {
            GameUI_OnPlayerPortraitLeftClick(i);
        });
    }
    _openInventory.setActions({INPUT_ACTION_OPEN_INVENTORY});
    _openInventory.activated().connect(this, [] {
        if (!gameTimer->isPaused())
            openInventory();
    });
    _openMenu.setActions({INPUT_ACTION_ESCAPE});
    _openMenu.activated().connect(this, [this] { escape(); });
    _nextCharacter.setActions({INPUT_ACTION_NEXT_CHAR});
    _nextCharacter.setAutoRepeat(true);
    _nextCharacter.activated().connect(this, &cycleActiveCharacter);

    _bandGrid.addChild(&_band, 0, 0, 1, 3);
    _bandGrid.addChild(&_bandPanel, 0, 1);
    _bandGrid.grid().setColumn(0, {.stretch = 1});
    _bandGrid.grid().setColumn(2, {.stretch = 1});

    // The minimap at the top, the bookshelf at the bottom, flagstones between the info panel and the bookshelf. The
    // minimap's frame reaches into the info panel, and is drawn under it.
    _lowerSlot.addPage(&_lower);
    _column.addChild(&_columnArt, 0, 0, 4, 1);
    _column.addChild(&_minimap, 0, 0);
    _column.addChild(&_info, 1, 0);
    _column.addChild(&_lowerSlot, 3, 0);
    _column.grid().setRow(2, {.stretch = 1});
    _columnSlot.addPage(&_column);

    _viewport.clicked().connect(this, [] {
        engine->onGameViewportClick();
    });
    _viewSlot.addPage(&_viewport);
    _viewSlot.addPage(&_viewportIcons);

    page().addChild(&_topStrip, 0, 0, 1, 2);
    page().addChild(&_leftStrip, 1, 0);
    page().addChild(&_viewBorder, 0, 0, 2, 2);
    page().addChild(&_columnSlot, 0, 2, 3, 1); // Under the view, the paperdoll's backdrop is a unit wider than the column.
    page().addChild(&_viewSlot, 1, 1);
    page().addChild(&_bandGrid, 2, 0, 1, 2);
    page().grid().setColumn(1, {.stretch = 1});
    page().grid().setRow(1, {.stretch = 1});

    gui().aboutToLayOut().connect(this, [this](Sizei size) { prepareLayout(size); });
    showAsRootPage();
    setShown(false);
    applySkin();
}

GameScreen::~GameScreen() = default;

void GameScreen::setShown(bool shown) {
    page().setVisible(shown);
    if (!shown)
        pViewport = LEGACY_VIEWPORT;
}

void GameScreen::updateWidgets() {
    _status.setFont(assets->pFontLucida.get()); // The game screen is made before the fonts are loaded.
    _counters.setFont(assets->pFontSmallnum.get());
    if (std::optional<StatusBar::ForcedText> forced = engine->_statusBar->takeForced()) {
        _status.setText(forced->text);
        _status.setColor(forced->color);
    } else {
        _status.setText(engine->_statusBar->get());
        _status.setColor(uGameUIFontMain, uGameUIFontShadow);
    }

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

    bool showsMap = !pMovie_Track && uGameState != GAME_STATE_CHANGE_LOCATION;
    for (Widget *widget : std::initializer_list<Widget *>{&_minimapView, &_compass, &_minimapFrame})
        widget->setVisible(showsMap);
}

void GameScreen::paint() {
    if (_rightPanel != PartyBuffIcons::rightPanelImage()) { // The scale picks the image too.
        _rightPanel = PartyBuffIcons::rightPanelImage();
        _columnArt.recompose();
    }
}

void GameScreen::escape() {
    back_to_game();
    _gameSettings.showPressed();
    gameTimer->setPaused(true);
    pParty->resetCharacterEmotions();
    showGameMenu();
}

void GameScreen::applySkin() {
    for (ComposedPicture *picture : {&_topStrip, &_leftStrip, &_band, &_columnArt, &_minimapFrame})
        picture->recompose();
    _counters.applySkin();

    auto setArt = [](Button *button, const std::shared_ptr<GraphicsImage> &pressed, Pointi offset = {}) {
        button->setSize(pressed->size());
        button->setPressedImage(pressed, offset);
    };
    setArt(&_zoomIn, game_ui_btn_zoomin);
    setArt(&_zoomOut, game_ui_btn_zoomout);
    setArt(&_npcLeft, ui_btn_npc_left, {0, 1}); // The pressed arrows sit lower than the buttons.
    setArt(&_npcRight, ui_btn_npc_right, {0, pParty->alignment == PartyAlignment_Evil ? 3 : 1});
    setArt(&_castSpell, game_ui_btn_cast);
    setArt(&_rest, game_ui_btn_rest);
    setArt(&_quickReference, game_ui_btn_quickref);
    setArt(&_gameSettings, game_ui_btn_settings);
    page().grid().invalidate(); // The minimap's widgets have the sizes of the skin's art.
}

bool GameScreen::isUnderMenu() const {
    return page().isVisible() && !page().isLive() && !page().isCovered();
}

bool GameScreen::isWorldShown() const {
    return page().isVisible() && !page().isCovered() && std::ranges::none_of(overlays(), &GameScreenOverlay::coversWorld);
}

std::vector<Widget *> GameScreen::inactiveWidgets(CharacterInput characters, HirelingInput hirelings) {
    std::vector<Widget *> result = {&_minimap, &_zoomRow, &_lower};
    if (hirelings == HIRELINGS_INACTIVE)
        result.push_back(&_hirelingsRow);
    if (characters == CHARACTERS_INACTIVE)
        for (CharacterSlot &slot : _characters)
            result.push_back(&slot);
    return result;
}

std::optional<int> GameScreen::characterAt(Pointi point) const {
    if (!_bandPanel.isVisible() || !_bandPanel.rect().contains(point))
        return std::nullopt;
    return (point.x - _bandPanel.rect().x) / 118;
}

bool GameScreen::isOverBuffIcons(Pointi point) const {
    return _info.isVisible() && Recti(_info.rect().topLeft() + Pointi(8, 110), Sizei(161, 61)).contains(point);
}

std::optional<int> GameScreen::hirelingAt(Pointi point) const {
    if (!_info.isVisible())
        return std::nullopt;
    for (int i = 0; i < 2; i++)
        if (_hirelings[i].hitRect().contains(point))
            return i;
    return std::nullopt;
}

std::optional<std::string> GameScreen::minimapHintAt(Pointi point) const {
    if (!_minimap.isVisible() || !_minimap.rect().contains(point))
        return std::nullopt;
    return _minimapView.hintAt(point - _minimapView.rect().topLeft());
}

Pointi GameScreen::legacyPoint(Pointi point) const {
    if (page().rect().size() == LEGACY_UI_SIZE)
        return point; // Everything is where vanilla has it.

    for (const LegacyRegion &region : legacyRegions())
        if (region.rect.contains(point))
            return point - region.rect.topLeft() + region.legacyRect.topLeft();
    return Pointi(-1, -1);
}

Pointi GameScreen::popupOffset(PopupAnchor anchor) const {
    std::vector<GameScreenOverlay *> overlays = this->overlays();
    auto pos = std::ranges::find_if(overlays, &GameScreenOverlay::hasView);
    Recti frame = pos != overlays.end() ? (*pos)->viewPanelRect() : _viewport.rect();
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

void GameScreen::scrollHirelingsLeft() {
    _npcLeft.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    if (pParty->hirelingScrollPosition > 0)
        --pParty->hirelingScrollPosition;
}

void GameScreen::scrollHirelingsRight() {
    _npcRight.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    int maxScrollPosition = (!pParty->pHirelings[0].name.empty()) +
                            (!pParty->pHirelings[1].name.empty()) +
                            (uint8_t)pParty->cNonHireFollowers - 2;
    if (pParty->hirelingScrollPosition < maxScrollPosition)
        ++pParty->hirelingScrollPosition;
}

void GameScreen::hirelingClicked(int slot) {
    if (!pGUIWindow_CastTargetedSpell || !pGUIWindow_CastTargetedSpell->hirelingClicked(slot))
        startHirelingDialogue(slot);
}

void GameScreen::prepareLayout(Sizei size) {
    if (!page().isVisible())
        return;

    std::vector<GameScreenOverlay *> overlays = this->overlays();
    for (Tome &tome : _tomes)
        tome.pulledOut.setVisible(std::ranges::contains(overlays, tome.book, &GameScreenOverlay::eWindowType));
    _viewportIcons.setVisible(std::ranges::none_of(overlays, &GameScreenOverlay::hasView));
    auto *overlay = dynamic_cast<GameScreenOverlay *>(activeWindow());
    _status.setVisible(!overlay || overlay->showsStatusText());

    _courses = std::min(MAX_COURSES, std::max(0, size.h - 480) / COURSE_HEIGHT);

    // The redrawn buff icons are made for a right panel that starts on an even unit, see `BuffIconRedraw.h`. The info
    // panel moves down by the courses, so at 1.5x they come in pairs, and the column is kept off odd columns.
    bool redrawnIcons = gui().uiTransform().scale == 1.5f;
    if (redrawnIcons)
        _courses -= _courses % 2;
    int margin = redrawnIcons && size.w % 2 ? 1 : 0;
    page().grid().setColumn(3, {.minSize = margin, .maxSize = margin});

    Recti viewRect(8, 8, size.w - 8 - 172 - margin, size.h - 8 - 128); // What the strips, the right column and the band leave.
    for (GameScreenOverlay *overlay : overlays) {
        overlay->prepareLayout(viewRect, size);
        if (overlay->place() == OVERLAY_ON_VIEW)
            _viewSlot.setPageOpaque(&overlay->page(), overlay->coversWorld());
    }

    int growth = COURSE_HEIGHT * _courses;
    _minimap.setSize({172, 130 + growth});
    _dateTime.setSize({139, 117 + growth});
    _minimapView.box().setFixedSize({137, 117 + growth});
    _compass.box().setFixedSize({26, game_ui_minimap_compass ? game_ui_minimap_compass->height() : 0});
    _minimap.moveChild(&_compass, {73, 136 + growth});
    _minimapFrame.box().setFixedSize({game_ui_minimap_frame ? game_ui_minimap_frame->width() : 0, 148 + growth});
    _minimapIcons.box().setFixedSize({172, 130 + growth});
}

std::vector<GameScreen::LegacyRegion> GameScreen::legacyRegions() const {
    std::vector<LegacyRegion> result;
    for (const HudPanel *panel : {&_minimap, &_info, &_lower, &_bandPanel})
        if (panel->isVisible())
            result.push_back({panel->legacyRect(), Recti(panel->rect().topLeft(), panel->legacyRect().size())});
    for (const GameScreenOverlay *overlay : overlays()) { // The first region that holds a point wins.
        if (overlay->hasView()) {
            Recti rect = overlay->viewPanelRect();
            result.push_back({Recti(LEGACY_VIEWPORT.topLeft(), rect.size()), rect});
        }
        if (const Widget *column = overlay->shownColumn()) {
            Recti rect = column->rect();
            result.push_back({Recti(468, 0, 172, 352), Recti(rect.x, rect.y, 172, 352)});
            result.push_back({Recti(468, 352, 172, 128), Recti(rect.x, rect.y + rect.h - 128, 172, 128)});
        }
    }
    return result;
}

std::vector<GameScreenOverlay *> GameScreen::overlays() const {
    std::vector<GameScreenOverlay *> result;
    for (GUIWindow *window : lWindowList)
        if (auto *overlay = dynamic_cast<GameScreenOverlay *>(window); overlay && overlay->place() != OVERLAY_ALONE && overlay->page().isVisible())
            result.push_back(overlay);
    return result;
}

RgbaImage GameScreen::composeBand(Sizei size) const {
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

RgbaImage GameScreen::composeRightColumn(Sizei size) const {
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

void GameScreen::zoomIn() {
    if (current_screen_type != SCREEN_GAME)
        return;
    _zoomIn.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);

    setMinimapZoom(viewparams->uMinimapZoom * 2);
}

void GameScreen::zoomOut() {
    if (current_screen_type != SCREEN_GAME)
        return;
    _zoomOut.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);

    setMinimapZoom(viewparams->uMinimapZoom / 2);
}

void GameScreen::toggleSpellbook() {
    if (pTurnEngine->turn_stage == TE_MOVEMENT)
        return;
    if (engine->IsUnderwater()) {
        engine->_statusBar->setEvent(LSTR_YOU_CAN_NOT_DO_THAT_WHILE_YOU_ARE);
        pAudioPlayer->playUISound(SOUND_error);
        return;
    }
    if (!pParty->hasActiveCharacter() || pParty->activeCharacter().timeToRecovery || !makeWayForScreen(current_screen_type == SCREEN_SPELL_BOOK))
        return;
    _castSpell.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_Spellbook>();
}

void GameScreen::openRest() {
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

void GameScreen::toggleQuickReference() {
    if (!makeWayForScreen(current_screen_type == SCREEN_QUICK_REFERENCE))
        return;
    _quickReference.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_QuickReference>();
}

void GameScreen::openGameMenu() {
    if (current_screen_type != SCREEN_GAME) {
        pGUIWindow_CurrentMenu = nullptr;
        gameTimer->setPaused(false);
        current_screen_type = SCREEN_GAME;
    }

    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    escape();
}

GameScreenOverlay::GameScreenOverlay(WindowType type, CharacterInput characters, HirelingInput hirelings) :
    GUIWindow(type, {0, 0}, render->GetRenderDimensions()) {
    gameScreen()->viewSlot().addModalPage(&page());
    _mouseBlock.emplace(gameScreen()->inactiveWidgets(characters, hirelings));
    setUpPage();
}

GameScreenOverlay::GameScreenOverlay(WindowType type, OverlayPlace place) :
    GUIWindow(type, {0, 0}, render->GetRenderDimensions()), _place(place) {
    assert(place != OVERLAY_ON_VIEW);
    if (place == OVERLAY_ALONE) {
        showAsRootPage();
        takeEscape();
    } else {
        gui().root().addModalPage(&page());
        setUpPage();
    }
}

GameScreenOverlay::~GameScreenOverlay() = default;

void GameScreenOverlay::setUpPage() {
    takeEscape();
    _world.setBackgroundTransparentForMouseEvents(true);
    _world.grid().setRow(0, {.stretch = 1});
    _world.grid().setColumn(0, {.stretch = 1});
    _viewStack.addPage(&_viewFrame, STACK_FIT_CENTER);
    _viewStack.addPage(&_world);
    page().addChild(&_viewStack, 0, 0);
    page().grid().setRow(0, {.stretch = 1});
    page().grid().setColumn(0, {.stretch = 1});
}

void GameScreenOverlay::paint() {
    if (!hasView())
        return;
    std::vector<GameScreenOverlay *> overlays = gameScreen()->overlays();
    auto below = std::next(std::ranges::find(overlays, this));
    if (std::any_of(below, overlays.end(), [](const GameScreenOverlay *overlay) { return overlay->hasView(); }))
        return;
    if (_view.layoutBox().minSize() == _viewRect.size())
        return; // Nothing shows around the panel.

    if (GraphicsImage *backdrop = viewBackdrop()) {
        Recti pixels = gui().uiTransform().toPixels(_viewRect);
        render->DrawPainting(backdrop, pixels, centeredCrop(backdrop->size(), pixels.size()));
    } else if (_hidesWorld) {
        render->FillRect(_viewRect, Color(0, 0, 0));
        return;
    }
    render->blurRect(_viewRect);
    render->FillRect(_viewRect, VIEW_DIMMING);
}

void GameScreenOverlay::prepareLayout(const Recti &viewRect, Sizei size) {
    _viewRect = viewRect;
    if (_place == OVERLAY_ON_GAME_SCREEN)
        page().grid().setMargins(Marginsi(viewRect.x, viewRect.y, size.w - viewRect.x - viewRect.w, size.h - viewRect.y - viewRect.h));

    if (hasView()) {
        fitView(viewRect.size());
        Sizei panelSize = _view.layoutBox().minSize();
        _viewFrame.fit(_viewFrameStyle, panelSize, viewRect.size());
        _coversWorld = _hidesWorld || (panelSize.w >= viewRect.w && panelSize.h >= viewRect.h);
    } else {
        _viewFrame.fit(VIEW_FRAME_NONE, {}, viewRect.size());
    }

    int columnHeight = size.h - 128; // Above its bottom panel.
    _columnTop.setSize({172, columnHeight});
    _columnWindow.setSize({172, columnHeight});
    _tablet.box().setFixedSize({161, columnHeight + 2}); // Vanilla's tablet is two units taller than the column's window.
    if (_columnBody.parent())
        _columnTop.moveChild(&_columnBody, {0, std::max(0, (columnHeight - 352) / 2)});
}

CanvasPanel &GameScreenOverlay::view() {
    assert(_place != OVERLAY_ALONE);
    if (!_view.parent())
        _viewStack.addPage(&_view, STACK_FIT_CENTER);
    return _view;
}

CanvasPanel &GameScreenOverlay::lower() {
    if (!_lower.parent()) {
        _lower.setBackgroundTransparentForMouseEvents(true);
        gameScreen()->lowerSlot().addPage(&_lower);
    }
    return _lower;
}

CanvasPanel &GameScreenOverlay::columnTop() {
    addColumn();
    return _columnTop;
}

CanvasPanel &GameScreenOverlay::columnBody() {
    addColumn();
    return _columnBody;
}

CanvasPanel &GameScreenOverlay::columnBottom() {
    addColumn();
    return _columnBottom;
}

CanvasPanel &GameScreenOverlay::columnWindow() {
    addColumn();
    return _columnWindow;
}

void GameScreenOverlay::showColumnTablet() {
    _tablet.setComposer([](Sizei size) {
        return growHeight(assets->getIcon(columnTabletNames[pParty->alignment])->rgba(), size.h, 16);
    });
    columnWindow().addChild(&_tablet, {9, 0});
}

void GameScreenOverlay::addColumn() {
    if (_column.parent())
        return;
    for (CanvasPanel *panel : {&_columnWindow, &_columnTop, &_columnBody, &_columnBottom})
        panel->setBackgroundTransparentForMouseEvents(true);
    _columnFrame.setTransparentForMouseEvents(true);
    _columnFrame.setComposer([this](Sizei size) { return composeColumnFrame(size, _tablet.parent()); });
    _columnBody.setSize({172, 352});
    _columnTop.addChild(&_columnBody, {0, 0});
    _counters.setFont(assets->pFontSmallnum.get());
    _columnBottom.setSize({172, 128});
    _columnBottom.addChild(&_counters, {0, 29});

    _column.addChild(&_columnWindow, 0, 0);
    _column.addChild(&_columnFrame, 0, 0, 2, 1);
    _column.addChild(&_minimapIcons, 0, 0);
    _column.addChild(&_columnTop, 0, 0);
    _column.addChild(&_columnBottom, 1, 0);
    _column.grid().setRow(0, {.stretch = 1});
    gameScreen()->columnSlot().addPage(&_column);
}

GameScreen *gameScreen() {
    return static_cast<GameScreen *>(pPrimaryWindow.get());
}

Pointi GameUI_LegacyPoint(Pointi point) {
    if (auto *screen = dynamic_cast<GameScreen *>(baseWindow()))
        return screen->legacyPoint(point);
    return point;
}
