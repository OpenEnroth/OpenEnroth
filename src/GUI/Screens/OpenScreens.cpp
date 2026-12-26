#include "OpenScreens.h"

#include <cassert>
#include <memory>
#include <optional>
#include <ranges>

#include "Arcomage/Arcomage.h"

#include "Engine/Engine.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Timer.h"

#include "GUI/Toolkit/Gui.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/InterfaceArt.h"
#include "GUI/Widgets/PopupFilter.h"
#include "GUI/Widgets/StatusBar.h"

#include "Io/Mouse.h"

#include "Media/MediaPlayer.h"

#include "BranchlessDialogueScreen.h"
#include "ChestScreen.h"
#include "DialogueScreen.h"
#include "GameOverScreen.h"
#include "GameScreen.h"
#include "HouseScreen.h"
#include "InGameScreen.h"
#include "MovieScreen.h"
#include "Screen.h"
#include "SpellTargetScreen.h"

ScreenPtr<Screen> pPrimaryWindow;
ScreenPtr<Screen> pGUIWindow_CurrentMenu;
ScreenPtr<ChestScreen> pGUIWindow_CurrentChest;
ScreenPtr<HouseScreen> window_SpeakInHouse;
ScreenPtr<Screen> pDialogueWindow;
ScreenPtr<SpellTargetScreen> pGUIWindow_CastTargetedSpell;
ScreenPtr<GameOverScreen> pGameOverWindow;
ScreenPtr<BranchlessDialogueScreen> pGUIWindow_BranchlessDialogue;
ScreenPtr<MovieScreen> pMovieWindow;

/**
 * @param predicate                     Predicate on a `const Screen *`.
 * @return                              The topmost open screen that satisfies the predicate, or null.
 */
template<class Predicate>
static Screen *findScreen(Predicate predicate) {
    for (Widget *page : gui()->root()->children() | std::views::reverse) {
        Screen *screen = Screen::forPage(page);
        if (!screen)
            continue;
        if (screen == gameScreen())
            for (Screen *inner : gameScreen()->inGameScreens())
                if (predicate(inner))
                    return inner;
        if (predicate(screen))
            return screen;
    }
    return nullptr;
}

Screen *activeScreen() {
    return findScreen([](const Screen *screen) { return gui()->isLive(screen->page()); });
}

Screen *baseScreen() {
    return findScreen([](const Screen *screen) {
        const GridWidget *page = screen->page();
        return page->parent() == gui()->root() && page->isVisible() && gui()->root()->isOpaque(page);
    });
}

ScreenType currentScreenType() {
    const Screen *screen = findScreen([](const Screen *candidate) { return candidate->page()->isVisible() && candidate->screenType(); });
    return screen ? *screen->screenType() : SCREEN_VIDEO;
}

void escapeTopScreen() {
    if (Screen *screen = activeScreen())
        screen->escape();
}

void closeAllScreens() {
    // TODO(captainurist): Unload() un-pauses the game timer, which is not always the right thing to do.
    //                     So we hack. Find a better way.
    bool wasPaused = gameTimer->isPaused();

    popupFilter()->closePopup();
    pMovieWindow = nullptr;
    pDialogueWindow = nullptr;
    pGUIWindow_CastTargetedSpell = nullptr;
    pGameOverWindow = nullptr;
    pGUIWindow_BranchlessDialogue = nullptr;
    pArcomageGame->_screen = nullptr;
    window_SpeakInHouse = nullptr;
    pGUIWindow_CurrentChest = nullptr;
    pGUIWindow_CurrentMenu = nullptr;

    assert(gameScreen()->inGameScreens().empty() && "Leaking screens");

    pMediaPlayer->Unload();
    gameTimer->setPaused(wasPaused);
}

void closeTargetedSpellWindow() {
    if (pGUIWindow_CastTargetedSpell) {
        if (currentScreenType() == SCREEN_CHARACTERS) {
            mouse->SetCursorImage("MICON2");
        } else {
            pGUIWindow_CastTargetedSpell = nullptr;
            mouse->SetCursorImage("MICON1");
            engine->_statusBar->clearEvent();
            IsEnchantingInProgress = false;
            if (currentScreenType() == SCREEN_GAME)
                gameTimer->setPaused(false);
        }
    }
}

void onEscape() {
    closeTargetedSpellWindow();

    pParty->switchToNextActiveCharacter(); // A shop could leave a character who can't act active.

    window_SpeakInHouse = nullptr;
    pGUIWindow_CurrentMenu = nullptr;
    pGUIWindow_CurrentChest = nullptr;

    gameTimer->setPaused(false);
}

void DialogueEnding() {
    if (npcIdToDismissAfterDialogue) {
        pParty->hirelingScrollPosition = 0;
        pNPCStats->pNPCData[npcIdToDismissAfterDialogue].flags &= ~NPC_HIRED;
        pParty->CountHirelings();
        npcIdToDismissAfterDialogue = 0;
    }
    speakingNpcId = 0;
    pDialogueWindow = nullptr;
    animTimer->setPaused(false);
    gameTimer->setPaused(false);
}

void SetUserInterface(PartyAlignment alignment) {
    // TODO(captainurist): function-local static, the applied alignment should live next to the UI skin it caches.
    static std::optional<PartyAlignment> appliedAlignment;
    if (appliedAlignment == alignment)
        return;
    appliedAlignment = alignment;

    loadInterfaceArt(alignment);
    bFlashAutonotesBook = false;
    bFlashQuestBook = false;
    bFlashHistoryBook = false;
    if (!pPrimaryWindow) {
        pPrimaryWindow = std::make_unique<GameScreen>();
    } else {
        gameScreen()->applySkin();
    }
}
