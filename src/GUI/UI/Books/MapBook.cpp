#include "MapBook.h"

#include <optional>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Engine.h"

#include "GUI/UI/Popups/TextPopup.h"
#include "GUI/UI/UIGame.h"


#include "Media/Audio/AudioPlayer.h"

static constexpr Recti MAP_RECT(89, 41, 264, 264); // The map on the pages.

GUIWindow_MapBook::GUIWindow_MapBook() :
    GUIWindow_Book(WINDOW_MAPS_BOOK, assets->getIcon("sbmap")) {
    viewparams->sViewCenterX = pParty->pos.x;
    viewparams->sViewCenterY = pParty->pos.y;
    viewparams->ClampMapViewPosition();

    ui_book_button1_on = assets->getIcon("zoom-on");
    ui_book_button2_on = assets->getIcon("zoot-on");
    ui_book_button3_on = assets->getIcon("tabNon");
    ui_book_button4_on = assets->getIcon("tabSon");
    ui_book_button5_on = assets->getIcon("tabEon");
    ui_book_button6_on = assets->getIcon("tabWon");
    ui_book_button1_off = assets->getIcon("zoom-off");
    ui_book_button2_off = assets->getIcon("zoot-off");
    ui_book_button3_off = assets->getIcon("tabNoff");
    ui_book_button4_off = assets->getIcon("tabSoff");
    ui_book_button5_off = assets->getIcon("tabEoff");
    ui_book_button6_off = assets->getIcon("tabWoff");

    _zoomIn = addTab({398, 1}, {50, 34}, [this] { zoomIn(); }, INPUT_ACTION_ZOOM_IN, localization->str(LSTR_ZOOM_IN),
                     ui_book_button1_on, {398, 1}, ui_book_button1_off, {408, 2});
    _zoomOut = addTab({398, 38}, {50, 34}, [this] { zoomOut(); }, INPUT_ACTION_ZOOM_OUT, localization->str(LSTR_ZOOM_OUT),
                      ui_book_button2_on, {398, 38}, ui_book_button2_off, {408, 38});
    _up = addTab({397, 113}, {50, 34}, [this] { scrollUp(); }, INPUT_ACTION_DIALOG_UP, localization->str(LSTR_SCROLL_UP),
                 ui_book_button3_on, {398, 113}, ui_book_button3_off, {408, 113});
    _down = addTab({397, 150}, {50, 34}, [this] { scrollDown(); }, INPUT_ACTION_DIALOG_DOWN, localization->str(LSTR_SCROLL_DOWN),
                   ui_book_button4_on, {399, 150}, ui_book_button4_off, {408, 150});
    _right = addTab({397, 188}, {50, 34}, [this] { scrollRight(); }, INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_RIGHT),
                    ui_book_button5_on, {397, 188}, ui_book_button5_off, {408, 188});
    _left = addTab({397, 226}, {50, 34}, [this] { scrollLeft(); }, INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_LEFT),
                   ui_book_button6_on, {397, 226}, ui_book_button6_off, {408, 226});
    for (Button *tab : {_zoomIn, _zoomOut, _up, _down, _right, _left})
        tab->setRepeat(true);
    _zoomIn->setId("MapBook_ZoomIn");
    _zoomOut->setId("MapBook_ZoomOut");
    _up->setId("MapBook_Up");
    _down->setId("MapBook_Down");
    _right->setId("MapBook_Right");
    _left->setId("MapBook_Left");
    updateTabs();

    _frame.setImage(ui_book_map_frame);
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
        setTitle(pMapTable->pInfos[engine->_currentLoadedMapId].name, ui_book_map_title_color, Recti(MAP_RECT.x, 12, MAP_RECT.w, 0));
}

bool GUIWindow_MapBook::wheelEvent(const PlatformWheelEvent *event) {
    _wheelNotches.turn(event, [this] { _zoomIn->press(); }, [this] { _zoomOut->press(); });
    return true;
}

std::optional<PopupSubject> GUIWindow_MapBook::popupSubjectAt(Pointi point) {
    std::string hint = view()->rect().contains(point) ? _map.hintAt(point) : std::string();
    if (hint.empty())
        return std::nullopt;
    int width = assets->pFontArrus->GetLineWidth(hint) + 32;
    return hintSubject(std::move(hint), width, POPUP_AT_MOUSE);
}

void GUIWindow_MapBook::zoomIn() {
    if (viewparams->uMapBookMapZoom / 128 >= 12)
        return;
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    viewparams->CenterOnPartyZoomIn();
    updateTabs();
}

void GUIWindow_MapBook::zoomOut() {
    if (viewparams->uMapBookMapZoom / 128 <= 3)
        return;
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    viewparams->CenterOnPartyZoomOut();
    updateTabs();
}

void GUIWindow_MapBook::scrollUp() {
    auto [minY, maxY] = viewparams->GetMapViewMinMaxY();
    if (viewparams->sViewCenterY >= maxY)
        return;
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    viewparams->MapViewUp();
    updateTabs();
}

void GUIWindow_MapBook::scrollDown() {
    auto [minY, maxY] = viewparams->GetMapViewMinMaxY();
    if (viewparams->sViewCenterY <= minY)
        return;
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    viewparams->MapViewDown();
    updateTabs();
}

void GUIWindow_MapBook::scrollRight() {
    auto [minX, maxX] = viewparams->GetMapViewMinMaxX();
    if (viewparams->sViewCenterX >= maxX)
        return;
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    viewparams->MapViewRight();
    updateTabs();
}

void GUIWindow_MapBook::scrollLeft() {
    auto [minX, maxX] = viewparams->GetMapViewMinMaxX();
    if (viewparams->sViewCenterX <= minX)
        return;
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    viewparams->MapViewLeft();
    updateTabs();
}

void GUIWindow_MapBook::updateTabs() {
    auto [minX, maxX] = viewparams->GetMapViewMinMaxX();
    auto [minY, maxY] = viewparams->GetMapViewMinMaxY();
    _zoomIn->setChecked(viewparams->uMapBookMapZoom / 128 >= 12);
    _zoomOut->setChecked(viewparams->uMapBookMapZoom / 128 <= 3);
    _up->setChecked(viewparams->sViewCenterY >= maxY);
    _down->setChecked(viewparams->sViewCenterY <= minY);
    _right->setChecked(viewparams->sViewCenterX >= maxX);
    _left->setChecked(viewparams->sViewCenterX <= minX);
}
