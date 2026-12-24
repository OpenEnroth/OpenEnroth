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
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIQuickReference.h"
#include "GUI/UI/UIRest.h"
#include "GUI/UI/UISpellbook.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/Widgets/FrameArt.h"
#include "GUI/UiPresentation.h"

#include "Io/KeyboardInputHandler.h"

#include "Library/Logger/Logger.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

static constexpr int MINIMAP_HEIGHT = 130; // Of the minimap's panel in vanilla's column, without extra courses of stones.
static constexpr int COURSE_HEIGHT = 55; // Height of one course of stones in the minimap frame.
static constexpr int MAX_COURSES = 4; // Flagstones take the rest, a taller map would dwarf the column.

Sizei viewSizeIn(Sizei size) {
    return Sizei(size.w - VIEW_MARGINS.left - VIEW_MARGINS.right, size.h - VIEW_MARGINS.top - VIEW_MARGINS.bottom);
}

static int floorDiv(int a, int b) {
    return a / b - (a % b != 0 && (a < 0) != (b < 0));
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

/**
 * Makes way for the screen of a button that opens a screen, or closes it when it's open. Otherwise it closes the screen
 * shown, if any, and clears the status bar.
 *
 * @param open                          Whether the button's screen is open, as the current menu.
 * @return                              Whether the button opens its screen now.
 */
static bool makeWayForScreen(bool open) {
    if (open) {
        pGUIWindow_CurrentMenu->escape();
        return false;
    }
    back_to_game();
    onEscape();
    engine->_statusBar->clearAll();
    return true;
}

static void startHirelingDialogue(int slot) {
    assert(slot == 0 || slot == 1);

    if (isHirelingsBlockedOnMap(engine->_currentLoadedMapId))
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

static std::unique_ptr<GUIWindow> makeBook(WindowType book) {
    switch (book) {
      case WINDOW_QUEST_BOOK:
        return std::make_unique<GUIWindow_QuestBook>();
      case WINDOW_AUTONOTES_BOOK:
        return std::make_unique<GUIWindow_AutonotesBook>();
      case WINDOW_MAPS_BOOK:
        return std::make_unique<GUIWindow_MapBook>();
      case WINDOW_CALENDAR_BOOK:
        return std::make_unique<GUIWindow_CalendarBook>();
      case WINDOW_JOURNAL_BOOK:
        return std::make_unique<GUIWindow_JournalBook>();
      default:
        assert(false);
        return nullptr;
    }
}

static void cycleActiveCharacter() {
    if (pParty->hasActiveCharacter())
        pParty->setActiveCharacterIndex(cycleCharacter(keyboardInputHandler->IsAdventurerBackcycleToggled()));
}

GameScreen::GameScreen() :
    GUIWindow(WINDOW_GAME_UI),
    _minimap({468, 0, 172, MINIMAP_HEIGHT}),
    _dateTime({139, 117}, dateTimeText),
    _info({468, 130, 172, 184}),
    _lower({468, 314, 172, 166}),
    _foodHint({78, 18}, foodText),
    _goldHint({78, 18}, fundsText),
    _bandPanel({0, 352, 468, 128}) {
    _topStrip.setComposer([](Sizei size) { return mirrorTile(game_ui_topframe->rgba(), size); });
    _topStrip.setMinSize({468, 8});
    _topStrip.setMaxSize({MAX_LAYOUT_SIZE, 8});
    _leftStrip.setComposer([](Sizei size) { return mirrorTile(game_ui_leftframe->rgba(), size); });
    _leftStrip.setMinSize({8, 344});
    _leftStrip.setMaxSize({8, MAX_LAYOUT_SIZE});
    _band.setComposer([this](Sizei size) { return composeBand(size); });
    _band.setMinSize({468, 128});
    _band.setMaxSize({MAX_LAYOUT_SIZE, 128});
    _minimapArt.setComposer([](Sizei size) {
        RgbaImage grown = growMinimapArea(cropImage(game_ui_rightframe->rgba(), {0, 0, 172, 148}), (size.h - MINIMAP_HEIGHT) / COURSE_HEIGHT);
        return cropImage(grown, Recti(Pointi(), size));
    });
    _infoArt.setComposer([](Sizei size) { return cropImage(game_ui_rightframe->rgba(), Recti({0, 130}, size)); });
    _infoArt.setFixedSize({172, 184});
    _stones.setComposer([](Sizei size) { return flagstones(size.h); });
    _stones.setFixedWidth(172);
    _lowerArt.setComposer([](Sizei size) { return cropImage(game_ui_rightframe->rgba(), Recti({0, 314}, size)); });
    _lowerArt.setFixedSize({172, 166});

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
    _buffIcons.setFixedSize(_info.legacyRect().size());
    _info.addChild(&_buffIcons, {0, 0});
    setUpButton(&_zoomIn, "Game_ZoomIn", INPUT_ACTION_INVALID, localization->str(LSTR_ZOOM_IN));
    setUpButton(&_zoomOut, "Game_ZoomOut", INPUT_ACTION_INVALID, localization->str(LSTR_ZOOM_OUT));
    _zoomIn.clicked().connect(this, &GameScreen::zoomIn);
    _zoomOut.clicked().connect(this, &GameScreen::zoomOut);
    for (int i = 0; i < 2; i++)
        _hirelings.portrait(i)->clicked().connect(this, [i] { startHirelingDialogue(i); });
    _zoomRow.setFixedSize({172, 19});
    _zoomRow.addChild(&_zoomIn, {51, 6});
    _zoomRow.addChild(&_zoomOut, {106, 6});
    _info.addChild(&_zoomRow, {0, 0});
    _info.addChild(&_hirelings, HIRELINGS_POSITION);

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
        InputAction action;
        LstrId hint;
    };
    std::array<TomeSpec, 5> tomes = {{
        {"Game_QuestBook", game_ui_tome_quests, {23, 39}, {2, 2}, &bFlashQuestBook, WINDOW_QUEST_BOOK, INPUT_ACTION_OPEN_QUESTS, LSTR_CURRENT_QUESTS},
        {"Game_Autonotes", game_ui_tome_autonotes, {59, 39}, {}, &bFlashAutonotesBook, WINDOW_AUTONOTES_BOOK, INPUT_ACTION_OPEN_AUTONOTES, LSTR_AUTO_NOTES},
        {"Game_MapBook", game_ui_tome_maps, {78, 39}, {}, nullptr, WINDOW_MAPS_BOOK, INPUT_ACTION_OPEN_MAP, LSTR_MAPS},
        {"Game_Calendar", game_ui_tome_calendar, {102, 39}, {0, 1}, nullptr, WINDOW_CALENDAR_BOOK, INPUT_ACTION_OPEN_CALENDAR, LSTR_CALENDAR},
        {"Game_HistoryBook", game_ui_tome_storyline, {132, 47}, {}, &bFlashHistoryBook, WINDOW_JOURNAL_BOOK, INPUT_ACTION_OPEN_HISTORY, LSTR_HISTORY},
    }};
    for (size_t i = 0; i < tomes.size(); i++) {
        Tome &tome = _tomes[i];
        setUpButton(&tome.button, tomes[i].id, tomes[i].action, localization->str(tomes[i].hint));
        tome.button.clicked().connect(this, [this, book = tomes[i].book] { toggleBook(book); });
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
    _castSpell.clicked().connect(this, &GameScreen::toggleSpellbook);
    _rest.clicked().connect(this, &GameScreen::openRest);
    _quickReference.clicked().connect(this, &GameScreen::toggleQuickReference);
    _gameSettings.clicked().connect(this, &GameScreen::openGameMenu);
    _lower.addChild(&_castSpell, {8, 136});
    _lower.addChild(&_rest, {50, 136});
    _lower.addChild(&_quickReference, {92, 136});
    _lower.addChild(&_gameSettings, {134, 136});

    for (Button *button : {&_zoomIn, &_zoomOut, &_castSpell, &_rest, &_quickReference, &_gameSettings})
        button->setShowsPress(false); // Their handlers show them pressed when they act.

    // The status bar text and the four characters.
    _status.setAlignment(LABEL_ALIGN_CENTER);
    _status.setFixedWidth(450);
    _bandPanel.addChild(&_status, {11, 5});
    for (int i = 0; i < _characters.size(); i++) {
        _bandPanel.addChild(&_characters[i], CHARACTER_SLOT_POSITIONS[i]);
        _characters[i].portrait()->clicked().connect(this, [i] {
            GameUI_OnPlayerPortraitLeftClick(i);
        });
    }
    _openInventory.setActions({INPUT_ACTION_OPEN_INVENTORY});
    _openInventory.activated().connect(this, [] {
        if (!gameTimer->isPaused())
            openInventory();
    });
    _quickLoad.setActions({INPUT_ACTION_QUICK_LOAD});
    _quickLoad.activated().connect(this, [] { quickLoadGame(); });
    _openMenu.setActions({INPUT_ACTION_ESCAPE});
    _openMenu.activated().connect(this, &GameScreen::escape);
    _zoomInKey.setActions({INPUT_ACTION_ZOOM_IN});
    _zoomInKey.activated().connect(this, &GameScreen::zoomIn);
    _zoomOutKey.setActions({INPUT_ACTION_ZOOM_OUT});
    _zoomOutKey.activated().connect(this, &GameScreen::zoomOut);
    _nextCharacter.setActions({INPUT_ACTION_NEXT_CHAR});
    _nextCharacter.setRepeat(true);
    _nextCharacter.activated().connect(this, &cycleActiveCharacter);

    _bandSlot.addChild(&_bandPanel);
    _bandGrid.addChild(&_band, 0, 0, 1, 3);
    _bandGrid.addChild(&_bandSlot, 0, 1);
    _bandGrid.grid()->setColumn(2, {.stretch = 1});

    // The minimap at the top, the bookshelf at the bottom, flagstones between the info panel and the bookshelf. The
    // minimap's frame reaches into the info panel, and is drawn under it.
    _column.addChild(&_minimapArt, 0, 0);
    _column.addChild(&_infoArt, 1, 0);
    _column.addChild(&_stones, 2, 0);
    _column.addChild(&_lowerArt, 3, 0);
    _column.addChild(&_minimap, 0, 0);
    _column.addChild(&_info, 1, 0);
    _column.addChild(&_lower, 3, 0);
    _column.grid()->setRow(2, {.stretch = 1});
    _columnSlot.addChild(&_column);

    _viewport.clicked().connect(this, [] {
        engine->onGameViewportClick();
    });
    _viewSlot.addChild(&_viewport);
    _viewSlot.addChild(&_viewportIcons);

    page()->addChild(&_topStrip, 0, 0, 1, 2);
    page()->addChild(&_leftStrip, 1, 0);
    page()->addChild(&_viewBorder, 0, 0, 2, 2);
    page()->addChild(&_viewSlot, 1, 1);
    page()->addChild(&_columnSlot, 0, 2, 3, 1);
    page()->addChild(&_bandGrid, 2, 0, 1, 2);
    page()->grid()->setColumn(1, {.stretch = 1});
    page()->grid()->setRow(1, {.stretch = 1});

    gui()->aboutToLayOut().connect(this, [this](Sizei size) { prepareLayout(size); });
    showAsRootPage();
    setShown(false);
    applySkin();
}

GameScreen::~GameScreen() = default;

void GameScreen::setShown(bool shown) {
    page()->setVisible(shown);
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
    for (Tome &tome : _tomes) {
        tome.button.setChecked(flashing && tome.flashes && *tome.flashes);
        tome.pulledOut.setVisible(pGUIWindow_CurrentMenu && pGUIWindow_CurrentMenu->eWindowType == tome.book);
    }

    bool showsMap = !pMovie_Track && uGameState != GAME_STATE_CHANGE_LOCATION;
    for (Widget *widget : std::initializer_list<Widget *>{&_minimapView, &_compass, &_minimapFrame})
        widget->setVisible(showsMap);
}

void GameScreen::paint(Renderer *renderer) {
    if (_rightPanel != game_ui_rightframe.get()) {
        _rightPanel = game_ui_rightframe.get();
        for (ComposedPicture *picture : {&_minimapArt, &_infoArt, &_lowerArt})
            picture->recompose();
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
    for (ComposedPicture *picture : {&_topStrip, &_leftStrip, &_band, &_minimapArt, &_infoArt, &_stones, &_lowerArt, &_minimapFrame})
        picture->recompose();
    _counters.applySkin();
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
    page()->grid()->invalidate(); // The minimap's widgets have the sizes of the skin's art.
}

bool GameScreen::isWorldShown() const {
    return page()->isVisible() && !gui()->isCovered(&_viewport);
}

std::optional<int> GameScreen::characterAt(Pointi point) const {
    if (!_bandPanel.isPlaced() || !_bandPanel.rect().contains(point))
        return std::nullopt;
    return _bandPanel.art().toArt(point).x / 118;
}

bool GameScreen::isOverBuffIcons(Pointi point) const {
    return _info.isPlaced() && _info.art().rect(Recti(8, 110, 161, 61)).contains(point);
}

std::optional<int> GameScreen::hirelingAt(Pointi point) const {
    if (!_hirelings.isPlaced())
        return std::nullopt;
    for (int i = 0; i < 2; i++)
        if (_hirelings.portrait(i)->rect().contains(point))
            return i;
    return std::nullopt;
}

std::optional<std::string> GameScreen::minimapHintAt(Pointi point) const {
    if (!_minimap.isPlaced() || !_minimap.rect().contains(point))
        return std::nullopt;
    return _minimapView.hintAt(point);
}

Pointi GameScreen::legacyPoint(Pointi point) const {
    if (page()->artSize() == LEGACY_SCREEN_SIZE)
        return page()->art().toArt(point); // Everything is where vanilla has it.

    for (const LegacyRegion &region : legacyRegions())
        if (region.art.rect(Pointi(), region.legacyRect.size()).contains(point))
            return region.art.toArt(point) + region.legacyRect.topLeft();
    return Pointi(-1, -1);
}

Pointi GameScreen::popupOffset(PopupAnchor anchor) const {
    std::vector<GameScreenOverlay *> overlays = this->overlays();
    auto pos = std::ranges::find_if(overlays, [](const GameScreenOverlay *overlay) { return overlay->viewPanel()->hasCenter(); });
    const Widget *frame = pos != overlays.end() ? static_cast<const Widget *>((*pos)->viewPanel()->center()) : &_viewport;
    Recti legacy(LEGACY_VIEWPORT.topLeft(), VIEW_OPENING_SIZE);
    int x = page()->art().toArt(frame->rect().center()).x - legacy.center().x;
    if (anchor == POPUP_ANCHOR_PORTRAITS)
        return Pointi(x, _bandPanel.offset().y);
    if (anchor == POPUP_ANCHOR_PARTY_INFO)
        return Pointi(x, _info.offset().y);
    if (anchor == POPUP_ANCHOR_MINIMAP)
        return Pointi(_minimap.offset().x, _minimap.offset().y + _minimap.artSize().h - _minimap.legacyRect().h);
    return Pointi(x, page()->art().toArt(frame->rect().topLeft()).y - legacy.y);
}

bool GameScreen::wheelEvent(const PlatformWheelEvent *event) {
    const Widget *hovered = gui()->hoverWidget();
    if (hovered->isInside(&_minimap) || hovered->isInside(&_zoomRow)) {
        _wheelNotches.turn(event, [this] { zoomIn(); }, [this] { zoomOut(); });
        return true;
    }
    return false;
}

void GameScreen::prepareLayout(Sizei size) {
    if (!page()->isVisible())
        return;

    int bandOffset = std::max(0, size.w - 172 - 468) / 8 * 4; // A multiple of 4 is a whole number of pixels at any scale.
    _bandGrid.grid()->setColumn(0, {.minSize = bandOffset, .maxSize = bandOffset});
    if (_bandOffset != bandOffset) {
        _bandOffset = bandOffset;
        _band.recompose();
    }

    int courses = std::min(MAX_COURSES, std::max(0, size.h - 480) / COURSE_HEIGHT);
    int growth = COURSE_HEIGHT * courses;
    _minimapHeight = MINIMAP_HEIGHT + growth;
    _minimap.setFixedSize({172, _minimapHeight});
    _minimapArt.setFixedSize({172, _minimapHeight});
    _dateTime.setFixedSize({139, 117 + growth});
    _minimapView.setFixedSize({137, 117 + growth});
    _compass.setFixedSize({26, game_ui_minimap_compass ? game_ui_minimap_compass->height() : 0});
    _minimap.moveChild(&_compass, {73, 136 + growth});
    _minimapFrame.setFixedSize({game_ui_minimap_frame ? game_ui_minimap_frame->width() : 0, 148 + growth});
    _minimapIcons.setFixedSize({172, _minimapHeight});

    bool dimmed = false;
    for (GameScreenOverlay *overlay : std::views::reverse(overlays())) {
        overlay->prepareLayout(viewSizeIn(size), size.h - 128);
        ViewPanel *panel = overlay->viewPanel();
        panel->setDimsWorld(!dimmed);
        dimmed = dimmed || panel->hasCenter();
        _viewSlot.setOpaque(overlay->page(), panel->coversWorld());
    }
}

std::vector<GameScreen::LegacyRegion> GameScreen::legacyRegions() const {
    std::vector<LegacyRegion> result;
    for (const HudPanel *panel : {&_minimap, &_info, &_lower, &_bandPanel})
        if (panel->isPlaced())
            result.push_back({panel->legacyRect(), panel->art()});
    for (const GameScreenOverlay *overlay : overlays()) { // The first region that holds a point wins.
        if (overlay->viewPanel()->hasCenter()) {
            const Widget *center = overlay->viewPanel()->center();
            result.push_back({Recti(LEGACY_VIEWPORT.topLeft(), center->artSize()), center->art()});
        }
        if (const Widget *column = overlay->shownColumn()) {
            result.push_back({Recti(468, 0, 172, 352), column->art()});
            ArtScale bottom = column->art();
            bottom.origin.y = column->rect().bottomRight().y - bottom.edge(128);
            result.push_back({Recti(468, 352, 172, 128), bottom});
        }
    }
    return result;
}

std::vector<GameScreenOverlay *> GameScreen::overlays() const {
    std::vector<GameScreenOverlay *> result;
    for (GUIWindow *window : lWindowList)
        if (auto *overlay = dynamic_cast<GameScreenOverlay *>(window); overlay && overlay->page()->isVisible())
            result.push_back(overlay);
    return result;
}

RgbaImage GameScreen::composeBand(Sizei size) const {
    RgbaImage base = RgbaImage::copy(game_ui_bottomframe->rgba());
    blendImage(&base, game_ui_statusbar->rgba(), {0, 0});
    if (size.w == base.width())
        return base;

    int dx = _bandOffset;

    // Plain slab from the clean columns between the portraits, then bays where more portraits would be on the
    // 115 pixel pitch, then the portraits themselves.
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

void GameScreen::zoomIn() {
    _zoomIn.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);

    setMinimapZoom(viewparams->uMinimapZoom * 2);
}

void GameScreen::zoomOut() {
    _zoomOut.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);

    setMinimapZoom(viewparams->uMinimapZoom / 2);
}

void GameScreen::toggleBook(WindowType book) {
    if (makeWayForScreen(current_screen_type == SCREEN_BOOKS && pGUIWindow_CurrentMenu->eWindowType == book))
        pGUIWindow_CurrentMenu = makeBook(book);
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
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    escape();
}

GameScreenOverlay::GameScreenOverlay(WindowType type) : GUIWindow(type) {
    page()->grid()->setRow(0, {.stretch = 1});
    page()->grid()->setColumn(0, {.stretch = 1});
    page()->addChild(&_viewPanel, 0, 0);
    _columnPage.grid()->setRow(0, {.stretch = 1});
    gameScreen()->viewSlot()->addChild(page());
    gameScreen()->viewSlot()->setModal(page(), true);
    gameScreen()->columnSlot()->addChild(&_columnPage);
    gameScreen()->columnSlot()->setModal(&_columnPage, true);
    takeEscape();
}

GameScreenOverlay::~GameScreenOverlay() = default;

void GameScreenOverlay::close() {
    GUIWindow::close();
    takeOut(&_columnPage);
    takeOut(&_band);
}

void GameScreenOverlay::prepareLayout(Sizei viewSize, int columnHeight) {
    if (_viewPanel.hasCenter())
        fitView(viewSize);
    _viewPanel.fit(viewSize);
    _column.fit(columnHeight);
}

ScreenColumn *GameScreenOverlay::column() {
    if (!_column.parent()) {
        _columnPage.addChild(&_column, 0, 0, 2, 1);
        gameScreen()->columnSlot()->setOpaque(&_columnPage, true);
    }
    return &_column;
}

CanvasPanel *GameScreenOverlay::lower() {
    if (!_lower.parent()) {
        _lower.setFixedSize({172, 166});
        _columnPage.addChild(&_lower, 1, 0);
    }
    return &_lower;
}

CanvasPanel *GameScreenOverlay::band() {
    if (!_band.parent()) {
        _band.setBackgroundTransparentForMouseEvents(true);
        gameScreen()->bandSlot()->addChild(&_band);
    }
    return &_band;
}

GameScreen *gameScreen() {
    return static_cast<GameScreen *>(pPrimaryWindow.get());
}

Pointi GameUI_LegacyPoint(Pointi point) {
    if (auto *screen = dynamic_cast<GameScreen *>(baseWindow()))
        return screen->legacyPoint(point);
    return point;
}
