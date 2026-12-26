#include "GameScreen.h"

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

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Localization.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/mm7_data.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/SaveLoad.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "Application/GameConfig.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIWindow.h"
#include "GUI/Toolkit/FrameArt.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/InterfaceArt.h"
#include "GUI/Widgets/ItemGrid.h"
#include "GUI/Widgets/StatusBar.h"
#include "GUI/Widgets/TextPopup.h"

#include "Io/KeyboardInputHandler.h"
#include "Io/Mouse.h"

#include "Library/Logger/Logger.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "AutonotesBookScreen.h"
#include "CalendarBookScreen.h"
#include "CharacterScreen.h"
#include "ChestScreen.h"
#include "DialogueScreen.h"
#include "GameMenuScreen.h"
#include "HouseScreen.h"
#include "JournalBookScreen.h"
#include "MapBookScreen.h"
#include "QuestBookScreen.h"
#include "QuickReferenceScreen.h"
#include "RestScreen.h"
#include "SpellbookScreen.h"

bool bFlashHistoryBook;
bool bFlashAutonotesBook;
bool bFlashQuestBook;

static constexpr int COLUMN_WIDTH = VIEW_MARGINS.right;
static constexpr int BAND_HEIGHT = VIEW_MARGINS.bottom;
static constexpr int BAND_WIDTH = 468; // Of the panel with the portraits, and of vanilla's band.
static constexpr int MINIMAP_AREA_HEIGHT = 148; // Of the minimap's part of the column's art.
static constexpr int BAND_LEFT_END = 12; // Width of the rim at the band's left end.
static constexpr int BAND_RIGHT_END = 16;

static int floorDiv(int a, int b) {
    return a / b - (a % b != 0 && (a < 0) != (b < 0));
}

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
    RgbaImage result = RgbaImage::solid(Color(), COLUMN_WIDTH, MINIMAP_AREA_HEIGHT + courseHeight * courses);
    struct Part {
        int x0;
        int x1;
        int course;
    };
    for (Part part : {Part{0, 140, 58}, Part{140, COLUMN_WIDTH, 49}}) {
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
 * Makes a part of a band without ends that has vanilla's portrait panel in it.
 *
 * @param left                          Left edge of the part, from the left edge of the portrait panel.
 * @param width                         Width of the part.
 * @return                              The part of the band.
 */
static RgbaImage composeBand(int left, int width) {
    RgbaImage base = RgbaImage::copy(game_ui_bottomframe->rgba());
    blendImage(&base, game_ui_statusbar->rgba(), {0, 0});

    // Plain slab from the clean columns between the portraits. The slices repeat after 112 pixels, so a start at a
    // multiple of that puts the same slab under every part.
    int dx = 112 * (std::max(0, -left) / 112 + 1);
    int end = dx + left + width;
    std::array plain = {cropImage(base, {108, 0, 28, 128}), cropImage(base, {223, 0, 26, 128}), cropImage(base, {337, 0, 26, 128})};
    std::array<RgbaImageView, 3> plainViews = {plain[0], plain[1], plain[2]};
    RgbaImage result = crossfadeTile(plainViews, end, 8);

    // Bays where more portraits would be on the 115 pixel pitch, then the portraits themselves.
    std::array bays = {cropImage(base, {99, 0, 44, 128}), cropImage(base, {214, 0, 44, 128}), cropImage(base, {329, 0, 44, 128})};
    for (int k = floorDiv(-(dx + 99), 115) - 1; dx + 99 + 115 * k < end; k++)
        if (k < 0 || k > 2)
            featherPaste(&result, bays[((k % 3) + 3) % 3], {dx + 99 + 115 * k, 0}, 4);
    featherPaste(&result, cropImage(base, {12, 0, 440, 128}), {12 + dx, 0}, 8);

    // The status bar ledge stays where the portraits are and is mirrored outwards from both of its ends.
    RgbaImage ledge = cropImage(base, {10, 0, 448, 23});
    RgbaImage mirrored = mirrorLeftRight(ledge);
    int x0 = dx + 10;
    for (int x = x0, i = 0; x < end; x += ledge.width(), i++)
        pasteImage(&result, i % 2 ? mirrored : ledge, {x, 0});
    for (int x = x0 - ledge.width(), i = 1; x + ledge.width() > 0; x -= ledge.width(), i++)
        pasteImage(&result, i % 2 ? mirrored : ledge, {x, 0});
    return cropImage(result, {dx + left, 0, width, BAND_HEIGHT});
}

/**
 * @param rect                          Part of vanilla's band with its end.
 * @return                              The end of the band.
 */
static RgbaImage composeBandEnd(const Recti &rect) {
    RgbaImage base = RgbaImage::copy(game_ui_bottomframe->rgba());
    blendImage(&base, game_ui_statusbar->rgba(), {0, 0});
    return cropImage(base, rect);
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
 * Closes the screen of a pressed button when it's open. When it isn't, makes way for it: closes the screen shown, if
 * any, and clears the status bar.
 *
 * @param open                          Whether the button's screen is open, as the current menu.
 * @return                              Whether the button opens its screen now.
 */
static bool makeWayForScreen(bool open) {
    if (open) {
        pGUIWindow_CurrentMenu->escape();
        return false;
    }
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

static std::unique_ptr<Screen> makeBook(BookType book) {
    switch (book) {
      case BOOK_QUESTS:
        return std::make_unique<QuestBookScreen>();
      case BOOK_AUTONOTES:
        return std::make_unique<AutonotesBookScreen>();
      case BOOK_MAPS:
        return std::make_unique<MapBookScreen>();
      case BOOK_CALENDAR:
        return std::make_unique<CalendarBookScreen>();
      case BOOK_JOURNAL:
        return std::make_unique<JournalBookScreen>();
      default:
        assert(false);
        return nullptr;
    }
}

static void cycleActiveCharacter() {
    if (pParty->hasActiveCharacter())
        pParty->setActiveCharacterIndex(cycleCharacter(keyboardInputHandler->IsAdventurerBackcycleToggled()));
}

static void characterClicked(int uPlayerID) {
    Character *player = &pParty->pCharacters[uPlayerID];
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        if (std::optional<Pointi> pos = player->inventory.findSpace(pParty->pPickedItem)) {
            player->inventory.add(*pos, pParty->takeHoldingItem());
            return;
        }

        engine->_statusBar->setEvent(LSTR_PACK_IS_FULL);
        if (player->CanAct()) {
            player->playReaction(SPEECH_NO_ROOM);
        } else {
            pAudioPlayer->playUISound(SOUND_error);
        }
    }

    bool isActive = pParty->hasActiveCharacter() && pParty->activeCharacterIndex() == uPlayerID;
    if (currentScreenType() == SCREEN_GAME) {
        if (pParty->hasActiveCharacter()) {
            if (!isActive) {
                if (player->timeToRecovery || !player->CanAct())
                    return;

                pParty->setActiveCharacterIndex(uPlayerID);
                return;
            }
            pGUIWindow_CurrentMenu = std::make_unique<CharacterScreen>(SCREEN_CHARACTERS);
            return;
        }
        return;
    }

    if (currentScreenType() == SCREEN_SPELL_BOOK)
        return;

    if (currentScreenType() == SCREEN_CHEST) {
        if (isActive) {
            setCharacterScreenPage(CHARACTER_PAGE_INVENTORY);
            pGUIWindow_CurrentChest->showInventory();
            return;
        }
        if (player->timeToRecovery)
            return;
        pParty->setActiveCharacterIndex(uPlayerID);
        return;
    }
    if (currentScreenType() != SCREEN_HOUSE) {
        pParty->setActiveCharacterIndex(uPlayerID);
        return;
    }
    if (window_SpeakInHouse->isAskingAmount())
        return;

    if (!isActive) {
        pParty->setActiveCharacterIndex(uPlayerID);
        return;
    }

    if (window_SpeakInHouse->currentDialogue() == DIALOGUE_SHOP_BUY_STANDARD ||
        window_SpeakInHouse->currentDialogue() == DIALOGUE_SHOP_BUY_SPECIAL) {
        pGUIWindow_CurrentMenu = std::make_unique<CharacterScreen>(SCREEN_SHOP_INVENTORY, CHARACTER_PAGE_INVENTORY);
        return;
    }
}

GameScreen::GameScreen() {
    setScreenType(SCREEN_GAME);
    _info.setFixedSize({COLUMN_WIDTH, INFO_ROW.minSize});
    _lower.setFixedSize({COLUMN_WIDTH, SHELF_ROW.minSize});
    _bandPanel.setFixedSize({BAND_WIDTH, BAND_HEIGHT});
    _topStrip.setComposer([](Sizei size) { return mirrorTile(game_ui_topframe->rgba(), size); });
    _topStrip.setFixedHeight(VIEW_MARGINS.top);
    _leftStrip.setComposer([](Sizei size) { return mirrorTile(game_ui_leftframe->rgba(), size); });
    _leftStrip.setFixedWidth(VIEW_MARGINS.left);
    _minimapArt.setComposer([](Sizei size) { return composeMinimapRow(game_ui_rightframe->rgba(), size); });
    _infoArt.setComposer([](Sizei size) { return cropImage(game_ui_rightframe->rgba(), {0, MINIMAP_ROW.minSize, COLUMN_WIDTH, INFO_ROW.minSize}); });
    _stones.setComposer([](Sizei size) { return flagstones(size.h); });
    _lowerArt.setComposer([](Sizei size) { return cropImage(game_ui_rightframe->rgba(), {0, MINIMAP_ROW.minSize + INFO_ROW.minSize, COLUMN_WIDTH, SHELF_ROW.minSize}); });

    // The minimap under the frame, with torchlight and wizard eye in the frame's top corners.
    _minimapFrame.setComposer([](Sizei size) { return composeMinimapRow(game_ui_minimap_frame->rgba(), size); });
    _minimapFrame.setTransparentForMouseEvents(true);
    _minimapPanel.grid()->setColumn(0, {.minSize = 20});
    _minimapPanel.grid()->setColumn(1, {.stretch = 1});
    _minimapPanel.grid()->setColumn(2, {.minSize = 15});
    _minimapPanel.grid()->setRow(0, {.minSize = 18});
    _minimapPanel.grid()->setRow(1, {.stretch = 1});
    _minimapPanel.addChild(&_minimap, 1, 1);
    _minimapPanel.addChild(&_minimapFrame, 0, 0, 2, 3);
    _dateTime.setMinSize({137, 112});
    _dateTime.setHintFunction(dateTimeText);
    _minimapPanel.addChild(&_dateTime, 1, 1);
    _minimapPanel.addChild(&_minimapIcons, 0, 0, 2, 3);

    // The compass in its opening in the end of the minimap's frame, and the party buff icons, with the zoom buttons and
    // the hirelings.
    _minimapFrameEnd.setComposer([](Sizei size) { return cropImage(game_ui_minimap_frame->rgba(), {0, MINIMAP_ROW.minSize, COLUMN_WIDTH, MINIMAP_AREA_HEIGHT - MINIMAP_ROW.minSize}); });
    _minimapFrameEnd.setFixedSize({COLUMN_WIDTH, MINIMAP_AREA_HEIGHT - MINIMAP_ROW.minSize});
    _minimapFrameEnd.setTransparentForMouseEvents(true);
    _info.addChild(&_compass, {73, 6});
    _info.addChild(&_minimapFrameEnd, {0, 0});
    _buffs.setFixedSize({COLUMN_WIDTH, INFO_ROW.minSize});
    _info.addChild(&_buffs, {0, 0});
    setUpButton(&_zoomIn, "Game_ZoomIn", INPUT_ACTION_INVALID, localization->str(LSTR_ZOOM_IN));
    setUpButton(&_zoomOut, "Game_ZoomOut", INPUT_ACTION_INVALID, localization->str(LSTR_ZOOM_OUT));
    _zoomIn.clicked().connect(this, &GameScreen::zoomIn);
    _zoomOut.clicked().connect(this, &GameScreen::zoomOut);
    for (int i = 0; i < 2; i++)
        _hirelings.button(i)->clicked().connect(this, [i] { startHirelingDialogue(i); });
    _zoomRow.setFixedSize({172, 19});
    _zoomRow.addChild(&_zoomIn, {51, 6});
    _zoomRow.addChild(&_zoomOut, {106, 6});
    _info.addChild(&_zoomRow, {0, 0});
    _info.addChild(&_hirelings, HIRELINGS_POSITION);

    // Food and gold, the bookshelf and the four buttons.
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
        {"Game_Calendar", game_ui_tome_calendar, {102, 39}, {0, 1}, nullptr, BOOK_CALENDAR, INPUT_ACTION_OPEN_CALENDAR, LSTR_CALENDAR},
        {"Game_HistoryBook", game_ui_tome_storyline, {132, 47}, {}, &bFlashHistoryBook, BOOK_JOURNAL, INPUT_ACTION_OPEN_HISTORY, LSTR_HISTORY},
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
        _bandPanel.addChild(&_characters[i], CHARACTER_POSITIONS[i]);
        _characters[i].button()->clicked().connect(this, [i] {
            characterClicked(i);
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
    _bandLeft.setComposer([](Sizei size) { return composeBand(-size.w, size.w); });
    _bandCenter.setComposer([](Sizei size) { return composeBand(0, size.w); });
    _bandRight.setComposer([](Sizei size) { return composeBand(BAND_WIDTH, size.w); });
    _bandLeftEnd.setComposer([](Sizei size) { return composeBandEnd({0, 0, BAND_LEFT_END, BAND_HEIGHT}); });
    _bandLeftEnd.setFixedSize({BAND_LEFT_END, BAND_HEIGHT});
    _bandRightEnd.setComposer([](Sizei size) { return composeBandEnd({BAND_WIDTH - BAND_RIGHT_END, 0, BAND_RIGHT_END, BAND_HEIGHT}); });
    _bandRightEnd.setFixedSize({BAND_RIGHT_END, BAND_HEIGHT});
    _band.addChild(&_bandLeft, 0, 0);
    _band.addChild(&_bandCenter, 0, 1);
    _band.addChild(&_bandRight, 0, 2);
    _band.addChild(&_bandLeftEnd, 0, 0, 1, 3);
    _band.addChild(&_bandRightEnd, 0, 0, 1, 3);
    _band.addChild(&_bandSlot, 0, 1);
    _band.setAlignment(&_bandLeftEnd, CELL_START, CELL_FILL);
    _band.setAlignment(&_bandRightEnd, CELL_END, CELL_FILL);
    for (int column : {0, 2})
        _band.grid()->setColumn(column, {.stretch = 1});

    for (int row = 0; row < COLUMN_ROWS.size(); row++)
        _column.grid()->setRow(row, COLUMN_ROWS[row]);
    _column.addChild(&_minimapArt, 0, 0);
    _column.addChild(&_infoArt, 1, 0);
    _column.addChild(&_stones, 2, 0);
    _column.addChild(&_lowerArt, 3, 0);
    _column.addChild(&_minimapPanel, 0, 0);
    _column.addChild(&_info, 1, 0);
    _column.addChild(&_lower, 3, 0);
    _columnSlot.addChild(&_column);

    _viewportClicks.setId("Game_Viewport");
    _viewportClicks.clicked().connect(this, [] {
        engine->onGameViewportClick();
    });
    _viewSlot.addChild(&_viewport);
    _viewSlot.addChild(&_viewportClicks);
    _viewSlot.addChild(&_viewportIcons);

    page()->addChild(&_topStrip, 0, 0, 1, 2);
    page()->addChild(&_leftStrip, 1, 0);
    page()->addChild(&_viewBorder, 0, 0, 2, 2);
    page()->addChild(&_viewSlot, 1, 1);
    page()->addChild(&_columnSlot, 0, 2, 3, 1);
    page()->addChild(&_band, 2, 0, 1, 2);
    page()->grid()->setColumn(1, {.stretch = 1});
    page()->grid()->setRow(1, {.stretch = 1});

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
    _foodAndGold.setFont(assets->pFontSmallnum.get());
    if (std::optional<std::string> prompt = activeScreen()->statusPrompt()) {
        _status.setText(*prompt);
        _status.setColor(colorTable.White);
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
    ScreenType type = currentScreenType();
    bool flashing = _bookFlashOn && type != SCREEN_REST;
    for (Tome &tome : _tomes) {
        tome.button.setChecked(flashing && tome.flashes && *tome.flashes);
        tome.pulledOut.setVisible(currentBook() == tome.book);
    }

    bool showsMap = !pMovie_Track && uGameState != GAME_STATE_CHANGE_LOCATION;
    for (Widget *widget : std::initializer_list<Widget *>{&_minimap, &_compass, &_minimapFrame, &_minimapFrameEnd})
        widget->setVisible(showsMap);

    _viewportIcons.setShowsMovementSpells(type == SCREEN_GAME || type == SCREEN_NPC_DIALOGUE);
    updateViewPages();
}

void GameScreen::updateViewPages() {
    bool dimmed = false;
    for (InGameScreen *screen : std::views::reverse(inGameScreens())) {
        ViewPanelWidget *panel = screen->viewPanel();
        panel->setDimsWorld(!dimmed);
        dimmed = dimmed || panel->hasCenter();
        _viewSlot.setOpaque(screen->page(), panel->coversWorld(_viewSlot.rect().size()));
    }
}

void GameScreen::escape() {
    _gameSettings.showPressed();
    gameTimer->setPaused(true);
    animTimer->setPaused(true); // Or drawing the world behind the menu would add particles.
    pParty->resetCharacterEmotions();
    showGameMenu();
}

void GameScreen::applySkin() {
    for (ComposedImageWidget *picture : {&_topStrip, &_leftStrip, &_bandLeft, &_bandCenter, &_bandRight, &_bandLeftEnd, &_bandRightEnd, &_minimapArt, &_infoArt, &_stones, &_lowerArt,
                                     &_minimapFrame, &_minimapFrameEnd})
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

bool GameScreen::isWorldShown() const {
    return page()->isVisible() && !gui()->isCovered(&_viewport);
}

const Widget *GameScreen::viewCenter() const {
    for (const InGameScreen *screen : inGameScreens())
        if (screen->viewPanel()->hasCenter())
            return screen->viewPanel()->center();
    return &_viewport;
}

std::optional<PopupSubject> GameScreen::popupSubjectAt(Pointi point) {
    std::string hint = gui()->hoverWidget()->isInside(&_minimapPanel) ? _minimap.hintAt(point) : std::string();
    return !hint.empty() ? std::optional(hintSubject(std::move(hint), 256, POPUP_OVER_VIEW)) : std::nullopt;
}

bool GameScreen::wheelEvent(const PlatformWheelEvent *event) {
    const Widget *hovered = gui()->hoverWidget();
    if (hovered->isInside(&_minimapPanel) || hovered->isInside(&_zoomRow)) {
        _wheelNotches.turn(event, [this] { zoomIn(); }, [this] { zoomOut(); });
        return true;
    }
    return false;
}

std::vector<Screen *> GameScreen::innerScreens() const {
    std::vector<InGameScreen *> screens = inGameScreens();
    return std::vector<Screen *>(screens.begin(), screens.end());
}

std::vector<InGameScreen *> GameScreen::inGameScreens() const {
    std::vector<InGameScreen *> result;
    for (Widget *page : _viewSlot.children() | std::views::reverse)
        if (Screen *screen = Screen::forPage(page))
            result.push_back(static_cast<InGameScreen *>(screen)); // No other screen goes into the slot.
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

void GameScreen::toggleBook(BookType book) {
    if (makeWayForScreen(currentBook() == book))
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
    if (!pParty->hasActiveCharacter() || pParty->activeCharacter().timeToRecovery || !makeWayForScreen(currentScreenType() == SCREEN_SPELL_BOOK))
        return;
    if (!pParty->hasActiveCharacter()) // The turn can pass on when a screen closes, and nobody else may be ready.
        return;
    _castSpell.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    pGUIWindow_CurrentMenu = std::make_unique<SpellbookScreen>();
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
        pGUIWindow_CurrentMenu = std::make_unique<RestScreen>();
        return;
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
    if (!makeWayForScreen(currentScreenType() == SCREEN_QUICK_REFERENCE))
        return;
    _quickReference.showPressed();
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    pGUIWindow_CurrentMenu = std::make_unique<QuickReferenceScreen>();
}

void GameScreen::openGameMenu() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    escape();
}

GameScreen *gameScreen() {
    return static_cast<GameScreen *>(pPrimaryWindow.get());
}

void GameUI_WritePointedObjectStatusString() {
    int invmatrixindex;                // eax@41
    // int v16;                           // ecx@46
    Vis_PIDAndDepth pickedObject;        // eax@55
    signed int pickedObjectID = 0;     // ecx@63
    BLVFace *pFace;                    // eax@69
    int pX;                   // [sp+D4h] [bp-Ch]@1
    int pY;                   // [sp+D8h] [bp-8h]@1

    // int testing;

    Pointi mousePos = mouse->position();
    pX = mousePos.x;
    pY = mousePos.y;
    if (!gui()->root()->rect().contains(mousePos))
        return;

    if (std::string hint = gui()->hint(); !hint.empty()) {
        engine->_statusBar->setPermanent(hint);
        uLastPointedObjectID = Pid::dummy();
        return;
    }

    if (currentScreenType() == SCREEN_GAME) {
        if (pX <= pViewport.x + pViewport.w - 2 && pY <= pViewport.y + pViewport.h - 3) {
            if (!pViewport.contains(Pointi(pX, pY))) {
                if (uLastPointedObjectID)
                    engine->_statusBar->clearPermanent();
                uLastPointedObjectID = Pid();
                return;
            }

            Vis_PIDAndDepth pickedObject = engine->PickMouseForInfo();
            pickedObjectID = (signed)pickedObject.pid.id();
            if (pickedObject.pid.type() == OBJECT_Sprite) {
                if (pObjectTable->pObjects[pSpriteObjects[pickedObjectID].uObjectDescID].uFlags & OBJECT_DESC_UNPICKABLE) {
                    engine->_statusBar->clearPermanent();
                    uLastPointedObjectID = Pid();
                    return;
                }
                if (pickedObject.depth >= engine->config->gameplay.MouseInteractionDepth.value() || pParty->pPickedItem.itemId != ITEM_NULL) {
                    engine->_statusBar->setPermanent(pSpriteObjects[pickedObjectID].containing_item.GetDisplayName());
                } else {
                    engine->_statusBar->setPermanent(LSTR_GET_S, pSpriteObjects[pickedObjectID].containing_item.GetDisplayName());
                }  // intentional fallthrough
            } else if (pickedObject.pid.type() == OBJECT_Decoration) {
                if (!pLevelDecorations[pickedObjectID].uEventID) {
                    std::string pText;                 // ecx@79
                    if (pLevelDecorations[pickedObjectID].IsInteractive()) {
                        pText = pNPCTopics[engine->_persistentVariables.decorVars[pLevelDecorations[pickedObjectID].eventVarId] + 380].pTopic; // 380 is the MM7 dispatch base, see EVENT_ChangeEvent.
                    } else {
                        pText = pDecorationTable->decoration(pLevelDecorations[pickedObjectID].uDecorationDescID)->hint;
                    }
                    engine->_statusBar->setPermanent(pText);
                } else {
                    std::string hintString = getEventHintString(pLevelDecorations[pickedObjectID].uEventID);
                    if (!hintString.empty())
                        engine->_statusBar->setPermanent(hintString);
                }  // intentional fallthrough
            } else if (pickedObject.pid.type() == OBJECT_Face) {
                if (pickedObject.depth < engine->config->gameplay.MouseInteractionDepth.value()) {
                    std::string newString;
                    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR) {
                        const BLVFace &face = pOutdoor->faces[pickedObject.pid.id()];
                        short triggeredId = face.eventId;
                        if (triggeredId != 0)
                            newString = getEventHintString(face.eventId);
                    } else {
                        pFace = &pIndoor->faces[pickedObjectID];
                        if (pFace->attributes & FACE_INDICATE) {
                            unsigned short eventId = pFace->eventId;
                            if (eventId != 0)
                                newString = getEventHintString(eventId);
                        }
                    }
                    if (!newString.empty()) {
                        engine->_statusBar->setPermanent(newString);
                        uLastPointedObjectID = pickedObject.pid;
                        return;
                    }
                }
                engine->_statusBar->clearPermanent();
                uLastPointedObjectID = Pid();
                return;
            } else if (pickedObject.pid.type() == OBJECT_Actor) {
                engine->_statusBar->setPermanent(pActors[pickedObjectID].GetDisplayName());
            }
            if (!pickedObject.pid && uLastPointedObjectID)
                engine->_statusBar->clearPermanent();
            uLastPointedObjectID = pickedObject.pid;
            return;
        }
    }

    if (uLastPointedObjectID)
        engine->_statusBar->clearPermanent();
    uLastPointedObjectID = Pid();
}
