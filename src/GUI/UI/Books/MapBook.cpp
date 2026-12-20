#include "MapBook.h"

#include <bit>
#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Engine.h"

#include "GUI/UI/UIGame.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/Math/TrigLut.h"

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

    _zoomIn = &addTab({398, 1}, {50, 34}, BOOK_ZOOM_IN, INPUT_ACTION_ZOOM_IN, localization->str(LSTR_ZOOM_IN),
                      ui_book_button1_on, {398, 1}, ui_book_button1_off, {408, 2});
    _zoomOut = &addTab({398, 38}, {50, 34}, BOOK_ZOOM_OUT, INPUT_ACTION_ZOOM_OUT, localization->str(LSTR_ZOOM_OUT),
                       ui_book_button2_on, {398, 38}, ui_book_button2_off, {408, 38});
    _up = &addTab({397, 113}, {50, 34}, BOOK_SCROLL_UP, INPUT_ACTION_DIALOG_UP, localization->str(LSTR_SCROLL_UP),
                  ui_book_button3_on, {398, 113}, ui_book_button3_off, {408, 113});
    _down = &addTab({397, 150}, {50, 34}, BOOK_SCROLL_DOWN, INPUT_ACTION_DIALOG_DOWN, localization->str(LSTR_SCROLL_DOWN),
                    ui_book_button4_on, {399, 150}, ui_book_button4_off, {408, 150});
    _right = &addTab({397, 188}, {50, 34}, BOOK_SCROLL_RIGHT, INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_RIGHT),
                     ui_book_button5_on, {397, 188}, ui_book_button5_off, {408, 188});
    _left = &addTab({397, 226}, {50, 34}, BOOK_SCROLL_LEFT, INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_LEFT),
                    ui_book_button6_on, {397, 226}, ui_book_button6_off, {408, 226});
    _zoomIn->setId("MapBook_ZoomIn");
    _zoomOut->setId("MapBook_ZoomOut");
    _up->setId("MapBook_Up");
    _down->setId("MapBook_Down");
    _right->setId("MapBook_Right");
    _left->setId("MapBook_Left");

    _frame.setImage(ui_book_map_frame);
    view().addChild(&_frame, {67, 14});
    _map.box().setFixedSize(MAP_RECT.size());
    view().addChild(&_map, MAP_RECT.topLeft());

    // The map's name and the party's coordinates are centered on the map.
    _coordinates.setFont(assets->pFontComic.get());
    _coordinates.setAlignment(LABEL_ALIGN_CENTER);
    _coordinates.setFixedWidth(MAP_RECT.w);
    _coordinates.setColor(ui_book_map_coordinates_color);
    view().addChild(&_coordinates, {MAP_RECT.x, 320});
}

void GUIWindow_MapBook::Update() {
    auto [minX, maxX] = viewparams->GetMapViewMinMaxX();
    auto [minY, maxY] = viewparams->GetMapViewMinMaxY();

    std::optional<BookButtonAction> action = takeAction();
    if (action == BOOK_ZOOM_IN && viewparams->uMapBookMapZoom / 128 < 12) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->CenterOnPartyZoomIn();
    } else if (action == BOOK_ZOOM_OUT && viewparams->uMapBookMapZoom / 128 > 3) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->CenterOnPartyZoomOut();
    } else if (action == BOOK_SCROLL_UP && viewparams->sViewCenterY < maxY) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->MapViewUp();
    } else if (action == BOOK_SCROLL_DOWN && viewparams->sViewCenterY > minY) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->MapViewDown();
    } else if (action == BOOK_SCROLL_RIGHT && viewparams->sViewCenterX < maxX) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->MapViewRight();
    } else if (action == BOOK_SCROLL_LEFT && viewparams->sViewCenterX > minX) {
        pAudioPlayer->playUISound(SOUND_StartMainChoice02);
        viewparams->MapViewLeft();
    }

    auto [newMinX, newMaxX] = viewparams->GetMapViewMinMaxX(); // The action can change the range.
    auto [newMinY, newMaxY] = viewparams->GetMapViewMinMaxY();
    _zoomIn->setChecked(!(viewparams->uMapBookMapZoom / 128 < 12));
    _zoomOut->setChecked(!(viewparams->uMapBookMapZoom / 128 > 3));
    _up->setChecked(!(viewparams->sViewCenterY < newMaxY));
    _down->setChecked(!(viewparams->sViewCenterY > newMinY));
    _right->setChecked(!(viewparams->sViewCenterX < newMaxX));
    _left->setChecked(!(viewparams->sViewCenterX > newMinX));

    if (engine->_currentLoadedMapId != MAP_INVALID)
        setTitle(pMapTable->pInfos[engine->_currentLoadedMapId].name, ui_book_map_title_color, Recti(MAP_RECT.x, 12, MAP_RECT.w, 0));
    _coordinates.setText(localization->format(LSTR_X_D_Y_D, static_cast<int>(pParty->pos.x), static_cast<int>(pParty->pos.y)));

    GUIWindow_Book::Update();
}

std::string GUIWindow_MapBook::hintUnderMouse() {
    if (!view().rect().contains(mouse->position()))
        return {};
    return _map.hintAt(mouse->position() - _map.rect().topLeft());
}

