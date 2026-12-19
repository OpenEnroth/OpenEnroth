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

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/TurnBasedOverlay.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/SpellFxRenderer.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIFont.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/Widgets/FrameArt.h"

#include "Media/MediaPlayer.h"

#include "Utility/IndexedArray.h"

static constexpr int COURSE_HEIGHT = 55; // Height of one course of stones in the minimap frame.
static constexpr int MAX_COURSES = 4; // Flagstones take the rest, a taller map would dwarf the column.
static constexpr int STONE_FRAME_WIDTH = 7; // Width of the popup border, see `PopupBorder`.
static constexpr int CHAIN_FRAME_WIDTH = 10; // Width of the chain around Town Portal's map.
static constexpr Color VIEW_DIMMING(0, 0, 0, 166); // Darkens what the 3D view shows behind a window.

static const IndexedArray<std::string, PartyAlignment_Good, PartyAlignment_Evil> columnTabletNames = {
    {PartyAlignment_Good, "evt02-b"},
    {PartyAlignment_Neutral, "evt02"},
    {PartyAlignment_Evil, "evt02-c"}
};

static int viewFrameWidth(ViewFrameStyle style) {
    return style == VIEW_FRAME_CHAIN ? CHAIN_FRAME_WIDTH : STONE_FRAME_WIDTH;
}

bool viewFrameFits(ViewFrameStyle style, Sizei panelSize, Sizei viewSize) {
    return style != VIEW_FRAME_NONE && panelSize.w + 2 * viewFrameWidth(style) <= viewSize.w;
}

/**
 * @param size                          Size of the border's outside.
 * @param edges                         Which of its edges to make.
 * @return                              The gold chain around Town Portal's map grown to the size: its corners as they
 *                                      are, and its edges cut between them and mirrored to length. The inside is
 *                                      transparent.
 */
static RgbaImage composeChainFrame(Sizei size, PopupBorderEdges edges) {
    RgbaImageView art = assets->getIcon("townport")->rgba();
    int b = CHAIN_FRAME_WIDTH;
    int w = art.width();
    int h = art.height();
    RgbaImage result = RgbaImage::solid(Color(0, 0, 0, 0), size);
    int top = edges == POPUP_BORDER_ALL ? b : 0;
    pasteImage(&result, mirrorTile(cropImage(art, Recti(0, b, b, h - 2 * b)), Sizei(b, size.h - 2 * top)), Pointi(0, top));
    pasteImage(&result, mirrorTile(cropImage(art, Recti(w - b, b, b, h - 2 * b)), Sizei(b, size.h - 2 * top)), Pointi(size.w - b, top));
    if (edges == POPUP_BORDER_SIDES)
        return result;
    pasteImage(&result, mirrorTile(cropImage(art, Recti(b, 0, w - 2 * b, b)), Sizei(size.w - 2 * b, b)), Pointi(b, 0));
    pasteImage(&result, mirrorTile(cropImage(art, Recti(b, h - b, w - 2 * b, b)), Sizei(size.w - 2 * b, b)), Pointi(b, size.h - b));
    pasteImage(&result, cropImage(art, Recti(0, 0, b, b)), Pointi(0, 0));
    pasteImage(&result, cropImage(art, Recti(w - b, 0, b, b)), Pointi(size.w - b, 0));
    pasteImage(&result, cropImage(art, Recti(0, h - b, b, b)), Pointi(0, size.h - b));
    pasteImage(&result, cropImage(art, Recti(w - b, h - b, b, b)), Pointi(size.w - b, size.h - b));
    return result;
}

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

HudPanel::HudPanel(const Recti &legacyRect) : _legacyRect(legacyRect) {
    setSize(legacyRect.size());
}

Pointi HudPanel::offset() const {
    return rect().topLeft() - _legacyRect.topLeft();
}

HintArea::HintArea(Sizei size, std::function<std::string()> hintFunction) {
    setSize(size);
    setHintFunction(std::move(hintFunction));
}

static void setFixedSize(Widget *widget, Sizei size) {
    widget->box().setMinSize(size);
    widget->box().setMaxSize(size);
}

void HintArea::setSize(Sizei size) {
    setFixedSize(this, size);
}

Widget *OvalButton::widgetAt(Pointi point) {
    if (!Button::widgetAt(point))
        return nullptr;

    Recti area = hitRect();
    Pointi center = area.center();
    int dx = point.x - center.x;
    int dy = point.y - center.y;
    int semiW = area.w / 2;
    int semiH = area.h / 2;
    return 1.0 * dx * dx / (semiW * semiW) + 1.0 * dy * dy / (semiH * semiH) < 1.0 ? this : nullptr;
}

CharacterSlot::CharacterSlot(int index) :
    _index(index),
    _health({6, 50}, [index] { return GameUI_HealthManaText(index); }),
    _mana({6, 50}, [index] { return GameUI_HealthManaText(index); }) {
    static constexpr std::array<InputAction, 4> actions = {
        INPUT_ACTION_SELECT_CHAR_1, INPUT_ACTION_SELECT_CHAR_2, INPUT_ACTION_SELECT_CHAR_3, INPUT_ACTION_SELECT_CHAR_4
    };

    setSize({96, 85});
    _portrait.setId(fmt::format("Game_Character{}", index + 1));
    _portrait.setMessage(UIMSG_SelectCharacter, index);
    _portrait.setAction(actions[index]);
    _portrait.setSize({63, 81});
    _portrait.setHintFunction([index] { return GameUI_CharacterStatusText(index); });
    addChild(&_portrait, {6, 3});
    addChild(&_health, {0, 22});
    addChild(&_mana, {79, 22});
}

void CharacterSlot::paintBackground() {
    Pointi origin = rect().topLeft();
    GameUI_DrawCharacterSlot(_index, origin);
    if (!pMovie_Track)
        engine->spell_fx_renedrer->drawCharacterBuffAnim(_index, origin + Pointi(11, 5));
}

HirelingButton::HirelingButton(int slot) : _slot(slot) {
    setId(fmt::format("Game_Hireling{}", slot + 1));
    setMessage(slot == 0 ? UIMSG_StartHireling1Dialogue : UIMSG_StartHireling2Dialogue);
    setAction(slot == 0 ? INPUT_ACTION_SELECT_NPC_1 : INPUT_ACTION_SELECT_NPC_2);
    setSize({64, 74});
}

void HirelingButton::paint() {
    GameUI_DrawHireling(_slot, rect().topLeft() + Pointi(-2, 3)); // The portraits sit a little off their buttons.
    Button::paint();
}

GameViewport::GameViewport() {
    setId("Game_Viewport");
    setMessage(UIMSG_MouseLeftClickInGame);
    box().setMinSize(VIEW_OPENING_SIZE);
}

Recti GameViewport::hitRect() const {
    Recti result = rect();
    return Recti(result.x - 1, result.y, result.w + 1, result.h); // Vanilla's click area starts a unit left of the opening.
}

void GameViewport::placed() {
    Recti rect = this->rect();
    pViewport = Recti(rect.x, rect.y, rect.w + 1, rect.h + 1); // Vanilla's viewport is one unit larger than the opening.
}

void GameViewport::unplaced() {
    pViewport = LEGACY_VIEWPORT;
}

ViewportIcons::ViewportIcons() {
    setMouseTransparent(true);
}

void ViewportIcons::paint() {
    Recti view = rect();
    GameUI_DrawFlyIcon(view.topLeft());
    GameUI_DrawWaterWalkIcon(Pointi(view.x + view.w - 72, view.y));
    if (!pMovie_Track)
        turnBasedOverlay.draw(Pointi(view.x + view.w - 74, view.y + view.h - 64));
}

MinimapView::MinimapView() {
    setMouseTransparent(true);
}

std::string MinimapView::hintAt(Pointi point) const {
    return GameUI_GetMinimapHintText(point - Pointi(rect().w / 2, rect().h / 2)); // The map is drawn around the middle.
}

void MinimapView::paint() {
    GameUI_DrawMinimap(rect(), viewparams->uMinimapZoom);
}

MinimapCompass::MinimapCompass() {
    setMouseTransparent(true);
}

void MinimapCompass::paint() {
    Recti rect = this->rect();
    render->SetUIClipRect(rect);
    Recti strip(Pointi(rect.x - 256, rect.y), game_ui_minimap_compass->size());
    Pointi slide(std::lround(pParty->_viewYaw * 0.1171875 * render->uiTransform().scale), 0); // In pixels, so that it slides smoothly at any scale.
    render->DrawQuad2D(game_ui_minimap_compass, Recti(Pointi(0, 0), strip.size()), strip, colorTable.White, slide);
    render->ResetUIClipRect();
}

MinimapIcons::MinimapIcons() {
    setMouseTransparent(true);
}

void MinimapIcons::paint() {
    GameUI_DrawTorchlightAndWizardEye(rect().topLeft());
}

PartyBuffIcons::PartyBuffIcons() {
    setMouseTransparent(true);
}

void PartyBuffIcons::paint() {
    GameUI_DrawPartyBuffIcons(rect().topLeft());
}

/**
 * @param button                        Button to set up.
 * @param id                            Id for tests, or empty.
 * @param message                       Message the button posts.
 * @param action                        Hotkey action.
 * @param hint                          Status bar text.
 * @param pressedImage                  Image shown after a press. The button takes its size.
 */
static void setUpButton(Button *button, std::string_view id, UIMessageType message, InputAction action, std::string_view hint,
                        std::shared_ptr<GraphicsImage> pressedImage) {
    button->setId(std::string(id));
    button->setMessage(message);
    button->setAction(action);
    button->setHint(std::string(hint));
    button->setPressedImage(std::move(pressedImage));
}

FoodAndGoldCounters::FoodAndGoldCounters() {
    setMouseTransparent(true);
    for (Label *label : {&_food, &_gold}) {
        label->setColor(uGameUIFontMain, uGameUIFontShadow);
        label->setAlignment(LABEL_ALIGN_RIGHT);
    }
    // Each counter ends 5 units before the right end of its box, which for the gold is where the coins start.
    _food.setFixedWidth(77);
    _gold.setFixedWidth(46);
    addChild(&_food, {0, 0});
    addChild(&_gold, {87, 0});
}

FoodAndGoldCounters::~FoodAndGoldCounters() = default;

void FoodAndGoldCounters::setFont(GUIFont *font) {
    _food.setFont(font);
    _gold.setFont(font);
    setSize({144, font->GetHeight()});
}

void FoodAndGoldCounters::paint() {
    _food.setText(toCompactString(pParty->GetFood()));
    _gold.setText(toCompactString(pParty->GetGold()));
    CanvasPanel::paint();
}

GameScreenGui::GameScreenGui(GUIWindow *primaryWindow) :
    _primaryWindow(primaryWindow),
    _minimap({468, 0, 172, 130}),
    _dateTime({139, 117}, GameUI_DateTimeText),
    _info({468, 130, 172, 184}),
    _lower({468, 314, 172, 166}),
    _foodHint({78, 18}, GameUI_FoodText),
    _goldHint({78, 18}, GameUI_FundsText),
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
    _stoneFrame.setVisible(false);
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
    setFixedSize(&_buffIcons, _info.legacyRect().size());
    _info.addChild(&_buffIcons, {0, 0});
    setUpButton(&_zoomIn, "Game_ZoomIn", UIMSG_ClickZoomInBtn, INPUT_ACTION_ZOOM_IN, localization->str(LSTR_ZOOM_IN), game_ui_btn_zoomin);
    setUpButton(&_zoomOut, "Game_ZoomOut", UIMSG_ClickZoomOutBtn, INPUT_ACTION_ZOOM_OUT, localization->str(LSTR_ZOOM_OUT), game_ui_btn_zoomout);
    setUpButton(&_npcLeft, "Game_HirelingsLeft", UIMSG_ScrollNPCPanel, INPUT_ACTION_INVALID, "", ui_btn_npc_left);
    setUpButton(&_npcRight, "Game_HirelingsRight", UIMSG_ScrollNPCPanel, INPUT_ACTION_INVALID, "", ui_btn_npc_right);
    _npcLeft.setPressedImage(ui_btn_npc_left, {0, 1}); // The pressed arrows sit lower than the buttons.
    _npcRight.setMessage(UIMSG_ScrollNPCPanel, 1);
    _info.addChild(&_zoomIn, {51, 6});
    _info.addChild(&_zoomOut, {106, 6});
    _info.addChild(&_hirelings[0], {23, 19});
    _info.addChild(&_hirelings[1], {93, 19});
    _info.addChild(&_npcLeft, {1, 48});
    _info.addChild(&_npcRight, {158, 48});

    // Food and gold, the bookshelf and the four buttons.
    _lower.addChild(&_counters, {0, 8});
    _lower.addChild(&_foodHint, {8, 8});
    _lower.addChild(&_goldHint, {87, 8});

    struct TomeSpec {
        std::string_view id;
        std::shared_ptr<GraphicsImage> image;
        Pointi position;
        Pointi imageOffset;
        const bool *flashes; // Whether the tome flashes, or null for one that never does.
        UIMessageType message;
        InputAction action;
        LstrId hint;
    };
    std::array<TomeSpec, 5> tomes = {{
        {"Game_QuestBook", game_ui_tome_quests, {23, 39}, {2, 2}, &bFlashQuestBook, UIMSG_OpenQuestBook, INPUT_ACTION_OPEN_QUESTS, LSTR_CURRENT_QUESTS},
        {"Game_Autonotes", game_ui_tome_autonotes, {59, 39}, {}, &bFlashAutonotesBook, UIMSG_OpenAutonotes, INPUT_ACTION_OPEN_AUTONOTES, LSTR_AUTO_NOTES},
        {"Game_MapBook", game_ui_tome_maps, {78, 39}, {}, nullptr, UIMSG_OpenMapBook, INPUT_ACTION_OPEN_MAP, LSTR_MAPS},
        {"Game_Calendar", game_ui_tome_calendar, {102, 39}, {}, nullptr, UIMSG_OpenCalendar, INPUT_ACTION_OPEN_CALENDAR, LSTR_CALENDAR},
        {"Game_HistoryBook", game_ui_tome_storyline, {132, 47}, {}, &bFlashHistoryBook, UIMSG_OpenHistoryBook, INPUT_ACTION_OPEN_HISTORY, LSTR_HISTORY},
    }};
    for (size_t i = 0; i < tomes.size(); i++) {
        setUpButton(&_tomes[i], tomes[i].id, tomes[i].message, tomes[i].action, localization->str(tomes[i].hint), nullptr);
        _tomes[i].setSize(tomes[i].image->size());
        _tomes[i].setCheckedImage(tomes[i].image, tomes[i].imageOffset); // Shown while the tome flashes.
        _tomeFlashes[i] = tomes[i].flashes;
        _lower.addChild(&_tomes[i], tomes[i].position);
    }

    setUpButton(&_castSpell, "Game_CastSpell", UIMSG_SpellBookWindow, INPUT_ACTION_OPEN_SPELLBOOK, localization->str(LSTR_CAST_SPELL), game_ui_btn_cast);
    setUpButton(&_rest, "Game_Rest", UIMSG_RestWindow, INPUT_ACTION_REST, localization->str(LSTR_REST), game_ui_btn_rest);
    setUpButton(&_quickReference, "Game_QuickReference", UIMSG_QuickReference, INPUT_ACTION_OPEN_QUICK_REFERENCE,
                localization->str(LSTR_QUICK_REFERENCE), game_ui_btn_quickref);
    setUpButton(&_gameSettings, "Game_GameSettings", UIMSG_GameMenuButton, INPUT_ACTION_INVALID, localization->str(LSTR_GAME_OPTIONS),
                game_ui_btn_settings);
    _lower.addChild(&_castSpell, {8, 136});
    _lower.addChild(&_rest, {50, 136});
    _lower.addChild(&_quickReference, {92, 136});
    _lower.addChild(&_gameSettings, {134, 136});

    for (Button *button : {&_zoomIn, &_zoomOut, &_npcLeft, &_npcRight, &_castSpell, &_rest, &_quickReference, &_gameSettings})
        button->setPressMode(BUTTON_PRESS_IF_ACCEPTED); // Their messages' handlers show them pressed when they act.

    // The status bar text and the four characters.
    _status.setAlignment(LABEL_ALIGN_CENTER);
    _status.setFixedWidth(450);
    _bandPanel.addChild(&_status, {11, 5});
    for (int i = 0; i < _characters.size(); i++)
        _bandPanel.addChild(&_characters[i], {pPlayerPortraitsXCoords_For_PlayerBuffAnimsDrawing[i] - 11, 28});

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
    for (GridLayout *grid : {&_viewGrid, &_viewFrameGrid}) {
        grid->setRow(0, {.stretch = 1});
        grid->setRow(2, {.stretch = 1});
        grid->setColumn(0, {.stretch = 1});
        grid->setColumn(2, {.stretch = 1});
    }
    _viewFrameGrid.addChild(&_stoneFrame.box(), 1, 1);
    _chainFrame.setVisible(false);
    _chainFrame.setComposer([this](Sizei size) { return composeChainFrame(size, _chainEdges); });
    _viewFrameGrid.addChild(&_chainFrame.box(), 1, 1);

    root().addChild(&_topStrip.box(), 0, 0, 1, 2);
    root().addChild(&_leftStrip.box(), 1, 0);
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
    if (_skin != GameUI_RightPanelImage()) {
        _skin = GameUI_RightPanelImage();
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

    if (_bookFlashTime > pParty->GetPlayingTime()) // The party loaded an earlier game.
        _bookFlashTime = {};
    if (pParty->GetPlayingTime() - _bookFlashTime > 128_ticks) {
        _bookFlashTime = pParty->GetPlayingTime();
        _bookFlashOn = !_bookFlashOn;
    }
    bool flashing = _bookFlashOn && current_screen_type != SCREEN_REST;
    for (size_t i = 0; i < _tomes.size(); i++)
        _tomes[i].setChecked(flashing && _tomeFlashes[i] && *_tomeFlashes[i]);

    if (!_columnCovered)
        _rightColumn.paint();
    paint();

    if (hidesWorld()) {
        if (GraphicsImage *backdrop = viewIsLarger() ? pMediaPlayer->houseMovieBackdrop() : nullptr) { // The panels cover vanilla's 3D view.
            Recti pixels = render->uiTransform().toPixels(_viewport.rect());
            render->DrawPainting(backdrop, pixels, centeredCrop(backdrop->size(), pixels.size()));
            render->FillRect(_viewport.rect(), VIEW_DIMMING);
        } else {
            render->FillRect(_viewport.rect(), Color(0, 0, 0));
        }
    } else if (coversView()) {
        if (viewIsLarger()) // The panels cover vanilla's 3D view.
            render->blurRect(_viewport.rect());
        render->FillRect(_viewport.rect(), VIEW_DIMMING);
    }
    if (_stoneFrame.isVisible())
        _stoneFrame.paint();
    if (_chainFrame.isVisible())
        _chainFrame.paint();

    if (_columnCovered && !pMovie_Track)
        GameUI_DrawTorchlightAndWizardEye(partAt(GAME_SCREEN_COLUMN_TOP)->rect().topLeft());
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
    }
    addOverlay(panel);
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

std::vector<Button *> GameScreenGui::buttons() {
    std::vector<Button *> result = {&_viewport, &_zoomIn, &_zoomOut, &_hirelings[0], &_hirelings[1], &_npcLeft, &_npcRight,
                                    &_castSpell, &_rest, &_quickReference, &_gameSettings};
    for (Button &tome : _tomes)
        result.push_back(&tome);
    for (CharacterSlot &character : _characters)
        result.push_back(&character.portrait());
    return result;
}

void GameScreenGui::unplace() {
    Gui::unplace();
    for (const Part &part : _parts)
        part.window->frameRect = Recti(Pointi(0, 0), LEGACY_UI_SIZE);
}

void GameScreenGui::prepareLayout(Sizei size) {
    GameScreenOverlay *overlay = topOverlay();
    for (Widget *widget : std::initializer_list<Widget *>{&_viewport, &_minimap, &_info, &_lower})
        widget->setEnabled(!overlay);

    // Like under vanilla's windows, which cover the whole screen, windows under the topmost one don't take the mouse.
    bool takesMouse = true;
    for (GUIWindow *window : lWindowList) {
        auto part = std::ranges::find(_parts, window, &Part::window);
        if (part == _parts.end())
            continue;
        for (const Part &windowPart : _parts)
            if (windowPart.window == window)
                windowPart.panel->setEnabled(takesMouse);
        takesMouse = takesMouse && part->window->belongsToWindowBelow();
    }
    _bandPanel.setEnabled(!overlay || overlay->characterInput() == CHARACTERS_ACTIVE);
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
    auto framed = std::ranges::find_if(_parts, [](const Part &part) {
        return part.place == GAME_SCREEN_VIEW && part.window->viewFrame() != VIEW_FRAME_NONE;
    });
    ViewFrameStyle style = VIEW_FRAME_NONE;
    Sizei frameSize;
    if (framed != _parts.end() && viewFrameFits(framed->window->viewFrame(), framed->panel->layoutBox().minSize(), viewSize)) {
        style = framed->window->viewFrame();
        int width = viewFrameWidth(style);
        Sizei panelSize = framed->panel->layoutBox().minSize();
        frameSize = Sizei(panelSize.w + 2 * width, panelSize.h + 2 * width);
    }
    PopupBorderEdges edges = frameSize.h <= viewSize.h ? POPUP_BORDER_ALL : POPUP_BORDER_SIDES;
    frameSize.h = std::min(frameSize.h, viewSize.h);
    _stoneFrame.setVisible(style == VIEW_FRAME_STONE);
    _stoneFrame.setEdges(edges);
    _chainFrame.setVisible(style == VIEW_FRAME_CHAIN);
    if (_chainEdges != edges) {
        _chainEdges = edges;
        _chainFrame.recompose();
    }
    Widget &frame = style == VIEW_FRAME_CHAIN ? static_cast<Widget &>(_chainFrame) : static_cast<Widget &>(_stoneFrame);
    if (style != VIEW_FRAME_NONE) {
        frame.box().setMinSize(frameSize);
        frame.box().setMaxSize(frameSize);
    }

    int growth = COURSE_HEIGHT * _courses;
    _minimap.setSize({172, 130 + growth});
    _dateTime.setSize({139, 117 + growth});
    bool showsMap = !pMovie_Track && uGameState != GAME_STATE_CHANGE_LOCATION;
    for (Widget *widget : std::initializer_list<Widget *>{&_minimapView, &_compass, &_minimapFrame})
        widget->setVisible(showsMap);
    _minimapIcons.setVisible(!pMovie_Track);
    setFixedSize(&_minimapView, {137, 117 + growth});
    setFixedSize(&_compass, {26, game_ui_minimap_compass ? game_ui_minimap_compass->height() : 0});
    _minimap.moveChild(&_compass, {73, 136 + growth});
    setFixedSize(&_minimapFrame, {game_ui_minimap_frame ? game_ui_minimap_frame->width() : 0, 148 + growth});
    setFixedSize(&_minimapIcons, {172, 130 + growth});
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

    RgbaImageView panel = GameUI_RightPanelImage()->rgba();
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

GameScreenOverlay::GameScreenOverlay(WindowType type, CharacterInput characters) :
    GUIWindow(type, {0, 0}, render->GetRenderDimensions()),
    _characters(characters) {}

GameScreenOverlay::~GameScreenOverlay() {
    if (GameScreenGui *screen = gameScreen())
        screen->removeParts(this);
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
    _tablet.box().setMinSize({161, height + 2}); // Vanilla's tablet is two units taller than the column's window.
    _tablet.box().setMaxSize({161, height + 2});
    if (_columnBody.parent())
        _columnTop.moveChild(&_columnBody, {0, std::max(0, (height - 352) / 2)});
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

GUIWindow_GameUi::GUIWindow_GameUi() : GUIWindow(WINDOW_GAME_UI, {0, 0}, render->GetRenderDimensions()) {}

GUIWindow_GameUi::~GUIWindow_GameUi() = default;

Gui *GUIWindow_GameUi::gui() {
    return _gui.get();
}

void GUIWindow_GameUi::createGui() {
    _gui = std::make_unique<GameScreenGui>(this);
    for (Button *button : _gui->buttons())
        addWidgetButton(button);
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
