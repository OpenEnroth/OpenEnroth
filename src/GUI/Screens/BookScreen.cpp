#include "BookScreen.h"

#include <cassert>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Engine/Localization.h"
#include "Engine/AssetsManager.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Timer.h"

#include "GUI/GUIEnums.h"
#include "GUI/GUIFont.h"
#include "GUI/Toolkit/WheelNotches.h"
#include "GUI/Widgets/InterfaceArt.h"

#include "Media/Audio/AudioPlayer.h"

#include "OpenScreens.h"

BookScreen::BookScreen(BookType type, std::shared_ptr<GraphicsImage> background) : _type(type) {
    pAudioPlayer->playUISound(SOUND_openbook);
    initializeFonts();
    view()->setBackground(std::move(background));
    if (type != BOOK_TOWN_PORTAL)
        viewPanel()->setFrameStyle(VIEW_FRAME_CHAIN); // Town Portal's picture has the chain painted on.

    _exit.setId("Book_Exit");
    _exit.clicked().connect(this, &BookScreen::escape);
    _exit.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _exit.setImage(ui_exit_cancel_button_background);
    _lower.addChild(&_exit, {3, 131});
    setLowerPanel(&_lower);

    if (!window_SpeakInHouse)
        _sharedShortcuts.emplace(columnPage());

    setScreenType(SCREEN_BOOKS);
    gameTimer->setPaused(true);
}

BookScreen::~BookScreen() = default;

BookType currentBook() {
    auto *book = dynamic_cast<const BookScreen *>(pGUIWindow_CurrentMenu.get());
    return book ? book->type() : BOOK_NONE;
}

void BookScreen::close() {
    InGameScreen::close();
    pAudioPlayer->playUISound(SOUND_closebook);
}

void BookScreen::escape() {
    onEscape();
}

bool BookScreen::wheelEvent(const PlatformWheelEvent *event) {
    if (!_previousPageTab)
        return false;
    forEachNotch(event, [this] { _previousPageTab->press(); }, [this] { _nextPageTab->press(); });
    return true;
}

Button *BookScreen::addButton(Pointi position, Sizei size, InputAction action, std::string_view hint) {
    assert(_buttonCount < _buttons.size());
    Button *button = &_buttons[_buttonCount++];
    button->setActions({action});
    button->setHint(std::string(hint));
    button->setFixedSize(size);
    view()->addChild(button, position);
    return button;
}

Button *BookScreen::addTab(Pointi position, Sizei size, InputAction action, std::string_view hint, std::shared_ptr<GraphicsImage> up,
                           Pointi upPosition, std::shared_ptr<GraphicsImage> down, Pointi downPosition) {
    Button *button = addButton(position, size, action, hint);
    button->setImage(std::move(up), upPosition - position);
    button->setPressedImage(down, downPosition - position);
    button->setCheckedImage(std::move(down), downPosition - position);
    return button;
}

void BookScreen::addTabSound(Button *tab) {
    tab->pressed().connect(this, [tab] {
        if (!tab->isChecked())
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    });
}

void BookScreen::addPageTabs(std::string_view idPrefix, Sizei size) {
    _previousPageTab = addTab({398, 1}, size, INPUT_ACTION_DIALOG_LEFT, localization->str(LSTR_SCROLL_UP),
                              assets->getIcon("tab-an-6b"), {398, 1}, assets->getIcon("tab-an-6a"), {407, 2});
    _nextPageTab = addTab({398, 38}, size, INPUT_ACTION_DIALOG_RIGHT, localization->str(LSTR_SCROLL_DOWN),
                          assets->getIcon("tab-an-7b"), {398, 38}, assets->getIcon("tab-an-7a"), {407, 38});
    _previousPageTab->setId(fmt::format("{}_Previous", idPrefix));
    _nextPageTab->setId(fmt::format("{}_Next", idPrefix));
    _previousPageTab->clicked().connect(this, &BookScreen::previousPage);
    _nextPageTab->clicked().connect(this, &BookScreen::nextPage);
    for (Button *tab : {_previousPageTab, _nextPageTab})
        tab->setRepeat(true);
}

void BookScreen::setTitle(std::string text, const Recti &area) {
    if (!_title.parent()) {
        _title.setFont(assets->pFontBookTitle.get());
        _title.setAlignment(LABEL_ALIGN_CENTER);
        view()->addChild(&_title, area.topLeft());
    } else {
        view()->moveChild(&_title, area.topLeft());
    }
    _title.setFixedWidth(area.w);
    _title.setText(std::move(text));
}

void BookScreen::setEntries(std::vector<std::string> entries) {
    _entries = std::move(entries);
    _pageStarts = {0};
    showEntries();
}

void BookScreen::previousPage() {
    assert(!_pageStarts.empty()); // See `setEntries()`.

    if (_pageStarts.size() == 1)
        return;
    pAudioPlayer->playUISound(SOUND_openbook);
    _pageStarts.pop_back();
    showEntries();
}

void BookScreen::nextPage() {
    assert(!_pageStarts.empty()); // See `setEntries()`.

    int nextStart = _pageStarts.back() + std::ssize(_labels);
    if (nextStart >= std::ssize(_entries))
        return;
    pAudioPlayer->playUISound(SOUND_openbook);
    _pageStarts.push_back(nextStart);
    showEntries();
}

void BookScreen::initializeFonts() {
    if (!assets->pFontBookCalendar)
        assets->pFontBookCalendar = GUIFont::LoadFont("book.fnt");
    if (!assets->pFontBookTitle)
        assets->pFontBookTitle = GUIFont::LoadFont("book2.fnt");
    if (!assets->pFontBookOnlyShadow)
        assets->pFontBookOnlyShadow = GUIFont::LoadFont("autonote.fnt");
    if (!assets->pFontBookLloyds)
        assets->pFontBookLloyds = GUIFont::LoadFont("spell.fnt");
}

void BookScreen::showEntries() {
    for (std::unique_ptr<Label> &label : _labels)
        view()->removeChild(label.get());
    for (std::unique_ptr<ImageWidget> &divider : _dividers)
        view()->removeChild(divider.get());
    _labels.clear();
    _dividers.clear();

    // The entries are as wide as vanilla's and centered on the parchment, and a page takes the entries that fit before
    // the bottom of the parchment.
    constexpr int width = 360;
    constexpr int pageEnd = BOOK_PARCHMENT.h - 18;
    int left = BOOK_PARCHMENT.x + (BOOK_PARCHMENT.w - width) / 2;
    std::shared_ptr<GraphicsImage> dividerImage = assets->getIcon("divbar");
    int y = 62;
    for (int i = _pageStarts.back(); i < std::ssize(_entries); i++) {
        std::unique_ptr<Label> label = std::make_unique<Label>();
        label->setFont(assets->pFontBookOnlyShadow.get());
        label->setWordWrap(true);
        label->setFixedWidth(width);
        label->setText(_entries[i]);
        int height = label->textHeight(width);
        if (!_labels.empty() && y + height > pageEnd)
            break;
        view()->addChild(label.get(), {left, y});
        _labels.push_back(std::move(label));

        std::unique_ptr<ImageWidget> &divider = _dividers.emplace_back(std::make_unique<ImageWidget>());
        divider->setImage(dividerImage);
        view()->addChild(divider.get(), {BOOK_PARCHMENT.x + (BOOK_PARCHMENT.w - dividerImage->width()) / 2, y + height + 6});
        y += height + 18;
    }

    _previousPageTab->setChecked(_pageStarts.size() == 1);
    _nextPageTab->setChecked(_pageStarts.back() + std::ssize(_labels) >= std::ssize(_entries));
}
