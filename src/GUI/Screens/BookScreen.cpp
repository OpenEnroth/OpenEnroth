#include <cassert>
#include <functional>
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

#include "GUI/GUIWindow.h"
#include "GUI/GUIFont.h"

#include "Media/Audio/AudioPlayer.h"

#include "BookScreen.h"

static void closeBook() {
    gameTimer->setPaused(false);
    onEscape();
}

BookScreen::BookScreen(BookType type, std::shared_ptr<GraphicsImage> background) : _type(type) {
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
    closeBook();
}

void BookScreen::initializeFonts() {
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

bool BookScreen::wheelEvent(const PlatformWheelEvent *event) {
    if (!_previousPageTab)
        return false;
    _wheelNotches.turn(event, [this] { _previousPageTab->press(); }, [this] { _nextPageTab->press(); });
    return true;
}

Button *BookScreen::addButton(Pointi position, Sizei size, std::function<void()> onClick, InputAction action, std::string_view hint) {
    assert(_buttonCount < _buttons.size());
    Button *button = &_buttons[_buttonCount++];
    button->clicked().connect(this, std::move(onClick));
    button->setActions({action});
    button->setHint(std::string(hint));
    button->setFixedSize(size);
    view()->addChild(button, position);
    return button;
}

Button *BookScreen::addTab(Pointi position, Sizei size, std::function<void()> onClick, InputAction action, std::string_view hint,
                               std::shared_ptr<GraphicsImage> up, Pointi upPosition, std::shared_ptr<GraphicsImage> down,
                               Pointi downPosition) {
    Button *button = addButton(position, size, std::move(onClick), action, hint);
    button->setImage(std::move(up), upPosition - position);
    button->setPressedImage(down, downPosition - position);
    button->setCheckedImage(std::move(down), downPosition - position);
    return button;
}

void BookScreen::addPageTabs(std::string_view idPrefix, Sizei size, LstrId previousHint, LstrId nextHint,
                                 std::function<void()> previousPage, std::function<void()> nextPage) {
    _previousPageTab = addTab({398, 1}, size, std::move(previousPage), INPUT_ACTION_DIALOG_LEFT, localization->str(previousHint),
                              assets->getIcon("tab-an-6b"), {398, 1}, assets->getIcon("tab-an-6a"), {407, 2});
    _nextPageTab = addTab({398, 38}, size, std::move(nextPage), INPUT_ACTION_DIALOG_RIGHT, localization->str(nextHint),
                          assets->getIcon("tab-an-7b"), {398, 38}, assets->getIcon("tab-an-7a"), {407, 38});
    _previousPageTab->setId(fmt::format("{}_Previous", idPrefix));
    _nextPageTab->setId(fmt::format("{}_Next", idPrefix));
    for (Button *tab : {_previousPageTab, _nextPageTab})
        tab->setRepeat(true);
}

void BookScreen::setTitle(std::string text, Color color, const Recti &area) {
    if (!_title.parent()) {
        _title.setFont(assets->pFontBookTitle.get());
        _title.setAlignment(LABEL_ALIGN_CENTER);
        view()->addChild(&_title, area.topLeft());
    } else {
        view()->moveChild(&_title, area.topLeft());
    }
    _title.setFixedWidth(area.w);
    _title.setColor(color);
    _title.setText(std::move(text));
}

int BookScreen::showEntries(const std::vector<std::string> &entries, Color color) {
    for (std::unique_ptr<Label> &label : _entries)
        view()->removeChild(label.get());
    for (std::unique_ptr<ImageWidget> &divider : _dividers)
        view()->removeChild(divider.get());
    _entries.clear();
    _dividers.clear();

    // The entries are as wide as vanilla's and centered on the parchment, and a page takes the entries that fit before
    // the bottom of the parchment.
    constexpr int width = 360;
    constexpr int pageEnd = BOOK_PARCHMENT.h - 18;
    int left = BOOK_PARCHMENT.x + (BOOK_PARCHMENT.w - width) / 2;
    GUIFont *font = assets->pFontBookOnlyShadow.get();
    int y = 62;
    for (const std::string &text : entries) {
        std::unique_ptr<Label> label = std::make_unique<Label>();
        label->setFont(font);
        label->setWordWrap(true);
        label->setFixedWidth(width);
        label->setColor(color);
        label->setText(text);
        int height = label->textHeight(width);
        if (!_entries.empty() && y + height > pageEnd)
            break;
        view()->addChild(label.get(), {left, y});
        _entries.push_back(std::move(label));

        std::unique_ptr<ImageWidget> &divider = _dividers.emplace_back(std::make_unique<ImageWidget>());
        divider->setImage(ui_book_quest_div_bar);
        view()->addChild(divider.get(), {BOOK_PARCHMENT.x + (BOOK_PARCHMENT.w - ui_book_quest_div_bar->width()) / 2, y + height + 6});
        y += height + 18;
    }
    return _entries.size();
}
