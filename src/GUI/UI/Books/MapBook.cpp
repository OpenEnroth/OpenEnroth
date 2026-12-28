#include "MapBook.h"

#include <memory>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Engine.h"

#include "GUI/GUIButton.h"
#include "GUI/Widgets/MapBookWidget.h"

#include "Media/Audio/AudioPlayer.h"

std::shared_ptr<GraphicsImage> ui_book_map_background;

GUIWindow_MapBook::GUIWindow_MapBook() {
    this->eWindowType = WINDOW_MAPS_BOOK;
    viewparams->sViewCenterX = pParty->pos.x;
    viewparams->sViewCenterY = pParty->pos.y;
    viewparams->ClampMapViewPosition();
    pChildBooksOverlay = std::make_unique<GUIWindow_BooksButtonOverlay>(Pointi{546, 353}, Sizei{0, 0}, pBtn_Maps);

    ui_book_map_background = assets->getIcon("sbmap");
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

    pBtn_Book_1 = CreateButton("MapBook_ZoomIn", pViewport.topLeft() + Pointi(398, 1), {50, 34}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickBooksBtn,
         std::to_underlying(BOOK_ZOOM_IN), INPUT_ACTION_ZOOM_IN, localization->str(LSTR_ZOOM_IN), {ui_book_button1_on});
    pBtn_Book_2 = CreateButton("MapBook_ZoomOut", pViewport.topLeft() + Pointi(398, 38), {50, 34}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickBooksBtn,
         std::to_underlying(BOOK_ZOOM_OUT), INPUT_ACTION_ZOOM_OUT, localization->str(LSTR_ZOOM_OUT), {ui_book_button2_on});
    pBtn_Book_3 = CreateButton("MapBook_Up", pViewport.topLeft() + Pointi(397, 113), {50, 34}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickBooksBtn,
         std::to_underlying(BOOK_SCROLL_UP), INPUT_ACTION_DIALOG_UP, localization->str(LSTR_SCROLL_UP), {ui_book_button3_on});
    pBtn_Book_4 = CreateButton("MapBook_Down", pViewport.topLeft() + Pointi(397, 150), {50, 34}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickBooksBtn,
         std::to_underlying(BOOK_SCROLL_DOWN), INPUT_ACTION_DIALOG_DOWN, localization->str(LSTR_SCROLL_DOWN), {ui_book_button4_on});
    pBtn_Book_5 = CreateButton("MapBook_Right", pViewport.topLeft() + Pointi(397, 188), {50, 34}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickBooksBtn,
         std::to_underlying(BOOK_SCROLL_RIGHT), INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_RIGHT), {ui_book_button5_on});
    pBtn_Book_6 = CreateButton("MapBook_Left", pViewport.topLeft() + Pointi(397, 226), {50, 34}, BUTTON_TYPE_NORMAL, 0, UIMSG_ClickBooksBtn,
         std::to_underlying(BOOK_SCROLL_LEFT), INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_LEFT), {ui_book_button6_on});
}

void GUIWindow_MapBook::Update() {
    render->DrawQuad2D(ui_exit_cancel_button_background, {471, 445});
    render->DrawQuad2D(ui_book_map_background, pViewport.topLeft());

    auto [minX, maxX] = viewparams->GetMapViewMinMaxX();
    auto [minY, maxY] = viewparams->GetMapViewMinMaxY();

    if ((_bookButtonClicked && _bookButtonAction == BOOK_ZOOM_IN) || viewparams->uMapBookMapZoom / 128 >= 12) {
        render->DrawQuad2D(ui_book_button1_off, pViewport.topLeft() + Pointi(408, 2));
    } else {
        render->DrawQuad2D(ui_book_button1_on, pViewport.topLeft() + Pointi(398, 1));
    }

    if ((_bookButtonClicked && _bookButtonAction == BOOK_ZOOM_OUT) || viewparams->uMapBookMapZoom / 128 <= 3) {
        render->DrawQuad2D(ui_book_button2_off, pViewport.topLeft() + Pointi(408, 38));
    } else {
        render->DrawQuad2D(ui_book_button2_on, pViewport.topLeft() + Pointi(398, 38));
    }

    if (_bookButtonClicked && _bookButtonAction == BOOK_SCROLL_UP || viewparams->sViewCenterY >= maxY) {
        render->DrawQuad2D(ui_book_button3_off, pViewport.topLeft() + Pointi(408, 113));
    } else {
        render->DrawQuad2D(ui_book_button3_on, pViewport.topLeft() + Pointi(398, 113));
    }

    if (_bookButtonClicked && _bookButtonAction == BOOK_SCROLL_DOWN || viewparams->sViewCenterY <= minY) {
        render->DrawQuad2D(ui_book_button4_off, pViewport.topLeft() + Pointi(408, 150));
    } else {
        render->DrawQuad2D(ui_book_button4_on, pViewport.topLeft() + Pointi(399, 150));
    }

    if (_bookButtonClicked && _bookButtonAction == BOOK_SCROLL_RIGHT || viewparams->sViewCenterX >= maxX) {
        render->DrawQuad2D(ui_book_button5_off, pViewport.topLeft() + Pointi(408, 188));
    } else {
        render->DrawQuad2D(ui_book_button5_on, pViewport.topLeft() + Pointi(397, 188));
    }

    if (_bookButtonClicked && _bookButtonAction == BOOK_SCROLL_LEFT || viewparams->sViewCenterX <= minX) {
        render->DrawQuad2D(ui_book_button6_off, pViewport.topLeft() + Pointi(408, 226));
    } else {
        render->DrawQuad2D(ui_book_button6_on, pViewport.topLeft() + Pointi(397, 226));
    }

    if (_bookButtonClicked == BOOK_BUTTON_PRESSED_FRAMES) {
        if (_bookButtonAction == BOOK_ZOOM_IN && viewparams->uMapBookMapZoom / 128 < 12) {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            viewparams->CenterOnPartyZoomIn();
        } else if (_bookButtonAction == BOOK_ZOOM_OUT && viewparams->uMapBookMapZoom / 128 > 3) {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            viewparams->CenterOnPartyZoomOut();
        } else if (_bookButtonAction == BOOK_SCROLL_UP && viewparams->sViewCenterY < maxY) {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            viewparams->MapViewUp();
        } else if (_bookButtonAction == BOOK_SCROLL_DOWN && viewparams->sViewCenterY > minY) {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            viewparams->MapViewDown();
        } else if (_bookButtonAction == BOOK_SCROLL_RIGHT && viewparams->sViewCenterX < maxX) {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            viewparams->MapViewRight();
        } else if (_bookButtonAction == BOOK_SCROLL_LEFT && viewparams->sViewCenterX > minX) {
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            viewparams->MapViewLeft();
        }
    }

    if (_bookButtonClicked)
        _bookButtonClicked--;

    render->DrawQuad2D(ui_book_map_frame, {75, 22});
    DrawBook_Map_sub(97, 49, 361, 313);
    render->ResetUIClipRect();


    Recti map_window = pViewport;
    if (engine->_currentLoadedMapId != MAP_INVALID)
        DrawTitleText(assets->pFontBookTitle.get(), -14, 12, ui_book_map_title_color, pMapTable->pInfos[engine->_currentLoadedMapId].name, 3, map_window);

    auto party_coordinates = localization->format(LSTR_X_D_Y_D, static_cast<int>(pParty->pos.x), static_cast<int>(pParty->pos.y));

    map_window.x = 0;
    DrawTitleText(assets->pFontComic.get(), 0, 320, ui_book_map_coordinates_color, party_coordinates, 0, map_window);
}
