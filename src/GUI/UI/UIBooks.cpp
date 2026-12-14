#include <cassert>
#include <memory>
#include <string>
#include <utility>

#include "Engine/Localization.h"
#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Timer.h"

#include "GUI/GUIFont.h"
#include "GUI/UI/UIBooks.h"

#include "Media/Audio/AudioPlayer.h"

GUIWindow_Book::GUIWindow_Book(WindowType type, std::shared_ptr<GraphicsImage> background, std::shared_ptr<GraphicsImage> tome,
                               Pointi tomePosition) : GameScreenOverlay(type, CHARACTERS_INACTIVE) {
    initializeFonts();
    view().setBackground(std::move(background));

    // The panel of the four buttons is at (468, 314) in vanilla coordinates.
    _exitArt.setImage(ui_exit_cancel_button_background);
    lower().addChild(&_exitArt, {3, 131});
    _exit.setMessage(UIMSG_Escape);
    _exit.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _exit.setSize({158, 34});
    lower().addChild(&_exit, {7, 131});
    addWidgetButton(&_exit);
    if (tome) {
        _tome.setImage(std::move(tome));
        lower().addChild(&_tome, tomePosition - Pointi(468, 314));
    }

    current_screen_type = SCREEN_BOOKS;
    gameTimer->setPaused(true);
}

GUIWindow_Book::~GUIWindow_Book() {
    pAudioPlayer->playUISound(SOUND_closebook);
}

void GUIWindow_Book::initializeFonts() {
    pAudioPlayer->playUISound(SOUND_openbook);

    ui_book_map_frame = assets->getIcon("mapbordr");

    if (!assets->pFontBookCalendar)
        assets->pFontBookCalendar = GUIFont::LoadFont("book.fnt");
    if (!assets->pFontBookTitle)
        assets->pFontBookTitle = GUIFont::LoadFont("book2.fnt");
    if (!assets->pFontBookOnlyShadow)
        assets->pFontBookOnlyShadow = GUIFont::LoadFont("autonote.fnt");
    if (!assets->pFontBookLloyds)
        assets->pFontBookLloyds = GUIFont::LoadFont("spell.fnt");
}

void GUIWindow_Book::bookButtonClicked(BookButtonAction action) {
    _bookButtonClicked = BOOK_BUTTON_PRESSED_FRAMES;
    _bookButtonAction = action;
}

Button &GUIWindow_Book::addButton(Pointi position, Sizei size, BookButtonAction action, InputAction hotkey, std::string_view hint) {
    assert(_buttonCount < _buttons.size());
    Button &button = _buttons[_buttonCount++];
    button.setMessage(UIMSG_ClickBooksBtn, std::to_underlying(action));
    button.setAction(hotkey);
    button.setHint(std::string(hint));
    button.setSize(size);
    view().addChild(&button, position);
    addWidgetButton(&button);
    return button;
}

Pointi GUIWindow_Book::origin() {
    return view().rect().topLeft();
}

Recti GUIWindow_Book::viewRect() {
    return Recti(origin(), LEGACY_VIEWPORT.size());
}
