#include "UIGameScreen.h"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/TurnBasedOverlay.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/SpellFxRenderer.h"

#include "GUI/GUIButton.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/Widgets/FrameArt.h"

#include "Media/MediaPlayer.h"

static constexpr int COURSE_HEIGHT = 55; // Height of one course of stones in the minimap frame.
static constexpr int MAX_COURSES = 4; // The plaque takes the rest, a taller map would dwarf the column.
static constexpr Sizei VIEW_OPENING_SIZE = {460, 344}; // Opening of the vanilla frame around the 3D view.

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
 * @param panel                         The right column image.
 * @param height                        Height of the gap.
 * @return                              A piece of the carved panel of the right column, with an empty framed tablet
 *                                      when it's tall enough for one.
 */
static RgbaImage panelGap(RgbaImageView panel, int height) {
    RgbaImage result = RgbaImage::solid(Color(), 172, height);
    pasteImage(&result, mirrorTile(cropImage(panel, {8, 309, 156, 7}), {156, height}), {8, 0});
    pasteImage(&result, mirrorTile(cropImage(panel, {0, 245, 8, 60}), {8, height}), {0, 0});
    pasteImage(&result, mirrorTile(cropImage(panel, {164, 245, 8, 60}), {8, height}), {164, 0});

    if (height >= 60) {
        std::shared_ptr<GraphicsImage> frame = assets->getIcon("bardata");
        if (frame && frame->width() >= 88 && frame->height() >= 100)
            pasteImage(&result, nineSlice(cropImage(frame->rgba(), {0, 0, 88, 100}), 12, {156, height - 6}), {8, 3});
    }
    return result;
}

static GUIButton *findButton(GUIWindow *window, std::string_view id) {
    for (GUIButton *button : window->vButtons)
        if (button->id == id)
            return button;
    return nullptr;
}

GameViewport::GameViewport(GUIButton *button) : _button(button) {
    if (_button)
        _legacyButtonRect = _button->rect;
}

void GameViewport::placed() {
    Recti rect = this->rect();
    pViewport = Recti(rect.x, rect.y, rect.w + 1, rect.h + 1); // Vanilla's viewport is one unit larger than the opening.
    if (_button)
        _button->rect = Recti(rect.x - 1, rect.y, rect.w + 1, rect.h);
}

void GameViewport::unplaced() {
    pViewport = LEGACY_VIEWPORT;
    if (_button)
        _button->rect = _legacyButtonRect;
}

GameScreenGui::GameScreenGui(GUIWindow *primaryWindow) :
    _primaryWindow(primaryWindow),
    _viewport(findButton(primaryWindow, "Game_Viewport")) {
    _minimap.setLegacyRect({468, 0, 172, 130});
    _info.setLegacyRect({468, 130, 172, 184});
    _lower.setLegacyRect({468, 314, 172, 166});
    _portraits.setLegacyRect({0, 352, 468, 128});
    _sheet.setLegacyRect({8, 8, 460, 344});
    _paperdoll.setLegacyRect({468, 0, 172, 352});
    _paperdollBottom.setLegacyRect({468, 352, 172, 128});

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
    _viewport.box().setMinSize(VIEW_OPENING_SIZE);

    // The portraits stay centered on the band.
    _bandGrid.addChild(&_band.box(), 0, 0, 1, 3);
    _bandGrid.addChild(&_portraits.box(), 0, 1);
    _bandGrid.setColumn(0, {.stretch = 1});
    _bandGrid.setColumn(2, {.stretch = 1});

    // The minimap at the top, the bookshelf at the bottom, a plaque between the info block and the bookshelf.
    // On the stats page the paperdoll takes the top and the food and gold the bottom, with courses between them.
    _rightGrid.addChild(&_rightColumn.box(), 0, 0, 6, 1);
    _rightGrid.addChild(&_minimap.box(), 0, 0);
    _rightGrid.addChild(&_info.box(), 1, 0);
    _rightGrid.addChild(&_paperdoll.box(), 2, 0);
    _rightGrid.setRow(3, {.stretch = 1});
    _rightGrid.addChild(&_lower.box(), 4, 0);
    _rightGrid.addChild(&_paperdollBottom.box(), 5, 0);

    // The stats page keeps its size and stays in the middle of the 3D view.
    _sheetGrid.addChild(&_sheet.box(), 1, 1);
    _sheetGrid.setRow(0, {.stretch = 1});
    _sheetGrid.setRow(2, {.stretch = 1});
    _sheetGrid.setColumn(0, {.stretch = 1});
    _sheetGrid.setColumn(2, {.stretch = 1});

    root().addChild(&_topStrip.box(), 0, 0, 1, 2);
    root().addChild(&_leftStrip.box(), 1, 0);
    root().addChild(&_viewport.box(), 1, 1);
    root().addChild(&_sheetGrid, 1, 1);
    root().addChild(&_bandGrid, 2, 0, 1, 2);
    root().addChild(&_rightGrid, 0, 2, 3, 1);
    root().setColumn(1, {.stretch = 1});
    root().setRow(1, {.stretch = 1});

    // The right column isn't painted with the others, on the stats page it goes over the paperdoll.
    for (Widget *widget : std::initializer_list<Widget *>{&_topStrip, &_leftStrip, &_band, &_viewport,
                                                         &_minimap, &_info, &_lower, &_portraits, &_sheet, &_paperdoll,
                                                         &_paperdollBottom})
        addWidget(widget);

    for (LegacyBlock *block : {&_sheet, &_paperdoll, &_paperdollBottom})
        block->setVisible(false);
}

GameScreenGui::~GameScreenGui() = default;

void GameScreenGui::prepareLayout(Sizei size) {
    bool statsPage = current_screen_type == SCREEN_CHARACTERS;
    if (statsPage != _statsPage) {
        _statsPage = statsPage;
        _rightColumn.recompose();
        for (LegacyBlock *block : {&_minimap, &_info, &_lower})
            block->setVisible(!statsPage);
        for (LegacyBlock *block : {&_sheet, &_paperdoll, &_paperdollBottom})
            block->setVisible(statsPage);
    }

    float scale = render->uiTransform().scale;
    _courses = std::min(MAX_COURSES, std::max(0, size.h - 480) / COURSE_HEIGHT);

    // The redrawn buff icons are made for a right panel that starts on an even unit, see `BuffIconRedraw.h`. The info
    // block moves down by the courses, so at 1.5x they come in pairs, and the column is kept off odd columns.
    bool redrawnIcons = scale == 1.5f;
    if (redrawnIcons)
        _courses -= _courses % 2;
    int margin = redrawnIcons && size.w % 2 ? 1 : 0;
    root().setColumn(3, {.minSize = margin, .maxSize = margin});

    _minimap.box().setMinSize({172, 130 + COURSE_HEIGHT * _courses});
    _minimap.box().setMaxSize({172, 130 + COURSE_HEIGHT * _courses});
}

void GameScreenGui::finishLayout() {
    std::unordered_map<GUIButton *, PlacedButton> buttons;
    for (GUIWindow *window : lWindowList) {
        if (!isOverGameScreen(window))
            continue;

        for (GUIButton *button : window->vButtons) {
            if (button->rect.w >= VIEW_OPENING_SIZE.w && button->rect.h >= VIEW_OPENING_SIZE.h)
                continue; // Buttons over the whole 3D view are placed by the view, or made to fit it.

            // A button whose rectangle isn't where we put it is new, or was moved by vanilla code.
            PlacedButton placed;
            auto it = _buttons.find(button);
            placed.legacyRect = it != _buttons.end() && it->second.placedRect == button->rect ? it->second.legacyRect : button->rect;

            Pointi offset = blockOffset(placed.legacyRect.center());
            placed.placedRect = Recti(placed.legacyRect.topLeft() + offset, placed.legacyRect.size());
            if (placed.legacyRect.topLeft() == Pointi(484, 15))
                placed.placedRect.h += COURSE_HEIGHT * _courses; // The date and time hover button covers the map.

            button->rect = placed.placedRect;
            buttons.emplace(button, placed);
        }
    }
    _buttons = std::move(buttons);
}

void GameScreenGui::unplace() {
    Gui::unplace();
    for (GUIWindow *window : lWindowList) {
        for (GUIButton *button : window->vButtons) {
            auto it = _buttons.find(button);
            if (it != _buttons.end() && button->rect == it->second.placedRect)
                button->rect = it->second.legacyRect;
        }
    }
    _buttons.clear();
}

std::vector<const LegacyBlock *> GameScreenGui::visibleBlocks() const {
    if (_statsPage)
        return {&_sheet, &_paperdoll, &_paperdollBottom, &_portraits};
    return {&_minimap, &_info, &_lower, &_portraits};
}

Pointi GameScreenGui::blockOffset(Pointi legacyPoint) const {
    for (const LegacyBlock *block : visibleBlocks())
        if (block->legacyRect().contains(legacyPoint))
            return block->offset();
    return Pointi(0, 0);
}

bool GameScreenGui::isOverGameScreen(GUIWindow *window) const {
    return window == _primaryWindow || window->gui() == this;
}

Pointi GameScreenGui::legacyPoint(Pointi point) const {
    if (_minimap.isVisible() && _minimap.rect().contains(point)) {
        Pointi result = minimapPoint(point);
        result.y = std::clamp(result.y, 0, _minimap.legacyRect().h - 1); // The whole tall map is the vanilla map.
        return result;
    }
    for (const LegacyBlock *block : visibleBlocks())
        if (block->rect().contains(point))
            return point - block->offset();
    return Pointi(-1, -1);
}

Pointi GameScreenGui::minimapPoint(Pointi point) const {
    int centerShift = (117 + COURSE_HEIGHT * _courses) / 2 - 117 / 2; // How far the tall map's center moved down.
    return point - _minimap.offset() - Pointi(0, centerShift);
}

void GameScreenGui::draw() {
    if (_skin != GameUI_RightPanelImage()) {
        _skin = GameUI_RightPanelImage();
        _topStrip.recompose();
        _leftStrip.recompose();
        _band.recompose();
        _rightColumn.recompose();
        _minimapFrame.reset();
    }
    if (_minimapFrame && _minimapFrame->height() != 148 + COURSE_HEIGHT * _courses)
        _minimapFrame.reset();
    if (!_minimapFrame)
        _minimapFrame = GraphicsImage::Create(composeMinimapFrame());

    if (!_statsPage)
        _rightColumn.paint();
    paint();

    if (_statsPage) {
        drawStatsPage();
        return;
    }

    Recti viewport = _viewport.rect();
    Pointi viewportGrowth(viewport.w - VIEW_OPENING_SIZE.w, viewport.h - VIEW_OPENING_SIZE.h);

    _lower.withOffset(GameUI_DrawRightPanelItems);
    _portraits.withOffset([] { engine->_statusBar->drawText(); });

    if (!pMovie_Track && uGameState != GAME_STATE_CHANGE_LOCATION) {
        _minimap.withOffset([this] { GameUI_DrawMinimap(Recti(488, 16, 137, 117 + COURSE_HEIGHT * _courses), viewparams->uMinimapZoom); });
        _info.withOffset(GameUI_DrawMinimapCompass);
        _minimap.withOffset([this] { render->DrawQuad2D(_minimapFrame, {468, 0}); });
    }

    _info.withOffset(GameUI_DrawPartyBuffIcons);
    GameUI_DrawFlyIcon();
    render->setUiOffset({viewportGrowth.x, 0});
    GameUI_DrawWaterWalkIcon();
    render->setUiOffset({0, 0});
    _portraits.withOffset(GameUI_DrawCharacterBuffIcons);
    _info.withOffset(GameUI_DrawHiredNPCs);

    _portraits.withOffset([] {
        GameUI_DrawPortraits();
        GameUI_DrawLifeManaBars();
        GameUI_DrawCharacterSelectionFrame();
    });

    if (!pMovie_Track) {
        _portraits.withOffset([] { engine->spell_fx_renedrer->DrawPlayerBuffAnims(); });
        render->setUiOffset({viewportGrowth.x, viewportGrowth.y});
        turnBasedOverlay.draw();
        render->setUiOffset({0, 0});
        _minimap.withOffset(GameUI_DrawTorchlightAndWizardEye);
    }
}

bool GameScreenGui::showsWorldAroundSheet() const {
    return _statsPage && _viewport.rect().size() != VIEW_OPENING_SIZE;
}

void GameScreenGui::drawStatsPage() {
    render->FillRect(_viewport.rect(), Color(0, 0, 0, 166)); // The world behind the page, dimmed.

    _portraits.withOffset([] {
        engine->_statusBar->drawText();
        GameUI_DrawCharacterBuffIcons();
        GameUI_DrawPortraits();
        GameUI_DrawLifeManaBars();
        GameUI_DrawCharacterSelectionFrame();
    });

    if (!pMovie_Track) {
        _portraits.withOffset([] { engine->spell_fx_renedrer->DrawPlayerBuffAnims(); });
        _paperdoll.withOffset(GameUI_DrawTorchlightAndWizardEye);
    }
}

void GameScreenGui::drawFoodAndGold() {
    (_statsPage ? _paperdollBottom : _lower).withOffset(GameUI_DrawFoodAndGold);
}

void GameScreenGui::drawSheet(const LegacyBlock::DrawFunction &draw) const {
    _sheet.withOffset(draw);
}

void GameScreenGui::drawPaperdoll(const LegacyBlock::DrawFunction &draw) {
    _paperdoll.withOffset(draw);
    _rightColumn.paint(); // The paperdoll frame over the paperdoll, its window is transparent.
}

RgbaImage GameScreenGui::composeBand(Sizei size) const {
    RgbaImage base = RgbaImage::copy(game_ui_bottomframe->rgba());
    blendImage(&base, game_ui_statusbar->rgba(), {0, 0});
    if (size.w == base.width())
        return base;

    int dx = _portraits.offset().x;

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
    if (_statsPage) {
        // The paperdoll frame, grown by the plain courses of stones under the paperdoll.
        RgbaImageView frame = game_ui_right_panel_frame->rgba();
        RgbaImage result = RgbaImage::solid(Color(), size);
        pasteImage(&result, cropImage(frame, {0, 0, 172, 352}), {0, 0});
        std::array courses = {cropImage(frame, {0, 352, 172, 21}), cropImage(frame, {0, 402, 172, 21}), cropImage(frame, {0, 423, 172, 21})};
        for (int y = 352, i = 0; y < size.h - 128; y += 21, i++)
            pasteImage(&result, courses[i % courses.size()], {0, y});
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
        pasteImage(&result, panelGap(panel, gap), {0, 314 + COURSE_HEIGHT * _courses});
    pasteImage(&result, cropImage(panel, {0, 314, 172, 166}), {0, size.h - 166});
    return result;
}

RgbaImage GameScreenGui::composeMinimapFrame() const {
    return growMinimapArea(game_ui_minimap_frame->rgba(), _courses);
}

GUIWindow_GameUi::GUIWindow_GameUi() : GUIWindow(WINDOW_GAME_UI, {0, 0}, render->GetRenderDimensions()) {}

GUIWindow_GameUi::~GUIWindow_GameUi() = default;

Gui *GUIWindow_GameUi::gui() {
    return _gui.get();
}

void GUIWindow_GameUi::createGui() {
    _gui = std::make_unique<GameScreenGui>(this);
}

Pointi GameUI_LegacyPoint(Pointi point) {
    if (auto *screen = dynamic_cast<GameScreenGui *>(Gui::active()))
        return screen->legacyPoint(point);
    return point;
}

Pointi GameUI_MinimapPoint(Pointi point) {
    if (auto *screen = dynamic_cast<GameScreenGui *>(Gui::active()))
        return screen->minimapPoint(point);
    return point;
}
