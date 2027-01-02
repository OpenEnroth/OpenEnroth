#include "MapBookScreen.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Tables/MapTable.h"

#include "GUI/Toolkit/WheelNotches.h"

#include "Library/Color/ColorTable.h"

static constexpr Color ui_book_map_coordinates_color = colorTable.White;

static constexpr Recti MAP_RECT(89, 41, 264, 264); // The map on the pages.

MapBookScreen::MapBookScreen() :
    BookScreen(BOOK_MAPS, assets->getIcon("sbmap")) {
    viewparams->sViewCenterX = pParty->pos.x;
    viewparams->sViewCenterY = pParty->pos.y;
    viewparams->ClampMapViewPosition();

    _zoomIn = addTab({398, 1}, {50, 34}, INPUT_ACTION_ZOOM_IN, localization->str(LSTR_ZOOM_IN),
                     assets->getIcon("zoom-on"), {398, 1}, assets->getIcon("zoom-off"), {408, 2});
    _zoomOut = addTab({398, 38}, {50, 34}, INPUT_ACTION_ZOOM_OUT, localization->str(LSTR_ZOOM_OUT),
                      assets->getIcon("zoot-on"), {398, 38}, assets->getIcon("zoot-off"), {408, 38});
    _up = addTab({397, 113}, {50, 34}, INPUT_ACTION_DIALOG_UP, localization->str(LSTR_SCROLL_UP),
                 assets->getIcon("tabNon"), {398, 113}, assets->getIcon("tabNoff"), {408, 113});
    _down = addTab({397, 150}, {50, 34}, INPUT_ACTION_DIALOG_DOWN, localization->str(LSTR_SCROLL_DOWN),
                   assets->getIcon("tabSon"), {399, 150}, assets->getIcon("tabSoff"), {408, 150});
    _right = addTab({397, 188}, {50, 34}, INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_RIGHT),
                    assets->getIcon("tabEon"), {397, 188}, assets->getIcon("tabEoff"), {408, 188});
    _left = addTab({397, 226}, {50, 34}, INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_LEFT),
                   assets->getIcon("tabWon"), {397, 226}, assets->getIcon("tabWoff"), {408, 226});
    for (Button *tab : {_zoomIn, _zoomOut, _up, _down, _right, _left}) {
        tab->setRepeat(true);
        addTabSound(tab);
    }
    _zoomIn->clicked().connect(this, &MapBookScreen::zoomIn);
    _zoomOut->clicked().connect(this, &MapBookScreen::zoomOut);
    _up->clicked().connect(this, &MapBookScreen::scrollUp);
    _down->clicked().connect(this, &MapBookScreen::scrollDown);
    _right->clicked().connect(this, &MapBookScreen::scrollRight);
    _left->clicked().connect(this, &MapBookScreen::scrollLeft);
    _zoomIn->setId("MapBook_ZoomIn");
    _zoomOut->setId("MapBook_ZoomOut");
    _up->setId("MapBook_Up");
    _down->setId("MapBook_Down");
    _right->setId("MapBook_Right");
    _left->setId("MapBook_Left");
    updateTabs();

    _frame.setImage(assets->getIcon("mapbordr"));
    view()->addChild(&_frame, {67, 14});
    _map.setFixedSize(MAP_RECT.size());
    view()->addChild(&_map, MAP_RECT.topLeft());

    // The map's name and the party's coordinates are centered on the map.
    _coordinates.setFont(assets->pFontComic.get());
    _coordinates.setAlignment(LABEL_ALIGN_CENTER);
    _coordinates.setFixedWidth(MAP_RECT.w);
    _coordinates.setColor(ui_book_map_coordinates_color);
    _coordinates.setText(localization->format(LSTR_X_D_Y_D, static_cast<int>(pParty->pos.x), static_cast<int>(pParty->pos.y)));
    view()->addChild(&_coordinates, {MAP_RECT.x, 320});
    if (engine->_currentLoadedMapId != MAP_INVALID)
        setTitle(pMapTable->pInfos[engine->_currentLoadedMapId].name, Recti(MAP_RECT.x, 12, MAP_RECT.w, 0));
}

bool MapBookScreen::wheelEvent(const PlatformWheelEvent *event) {
    forEachNotch(event, [this] { zoomIn(); }, [this] { zoomOut(); });
    return true;
}

void MapBookScreen::zoomIn() {
    if (viewparams->uMapBookMapZoom / 128 >= 12)
        return;
    viewparams->CenterOnPartyZoomIn();
    updateTabs();
}

void MapBookScreen::zoomOut() {
    if (viewparams->uMapBookMapZoom / 128 <= 3)
        return;
    viewparams->CenterOnPartyZoomOut();
    updateTabs();
}

void MapBookScreen::scrollUp() {
    auto [minY, maxY] = viewparams->GetMapViewMinMaxY();
    if (viewparams->sViewCenterY >= maxY)
        return;
    viewparams->MapViewUp();
    updateTabs();
}

void MapBookScreen::scrollDown() {
    auto [minY, maxY] = viewparams->GetMapViewMinMaxY();
    if (viewparams->sViewCenterY <= minY)
        return;
    viewparams->MapViewDown();
    updateTabs();
}

void MapBookScreen::scrollRight() {
    auto [minX, maxX] = viewparams->GetMapViewMinMaxX();
    if (viewparams->sViewCenterX >= maxX)
        return;
    viewparams->MapViewRight();
    updateTabs();
}

void MapBookScreen::scrollLeft() {
    auto [minX, maxX] = viewparams->GetMapViewMinMaxX();
    if (viewparams->sViewCenterX <= minX)
        return;
    viewparams->MapViewLeft();
    updateTabs();
}

void MapBookScreen::updateTabs() {
    auto [minX, maxX] = viewparams->GetMapViewMinMaxX();
    auto [minY, maxY] = viewparams->GetMapViewMinMaxY();
    _zoomIn->setChecked(viewparams->uMapBookMapZoom / 128 >= 12);
    _zoomOut->setChecked(viewparams->uMapBookMapZoom / 128 <= 3);
    _up->setChecked(viewparams->sViewCenterY >= maxY);
    _down->setChecked(viewparams->sViewCenterY <= minY);
    _right->setChecked(viewparams->sViewCenterX >= maxX);
    _left->setChecked(viewparams->sViewCenterX <= minX);
}
