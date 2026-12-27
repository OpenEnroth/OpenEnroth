#include "CharacterScreen.h"

#include <cassert>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Objects/Character.h"
#include "Engine/Party.h"
#include "Engine/Timer.h"

#include "GUI/GUIEnums.h"
#include "GUI/Widgets/InterfaceArt.h"
#include "GUI/Widgets/PressSound.h"
#include "GUI/Widgets/StatusBar.h"

#include "Media/Audio/AudioPlayer.h"

#include "GameScreen.h"
#include "OpenScreens.h"
#include "PaperdollClicks.h"

static CharacterPage reopenPage = CHARACTER_PAGE_STATS; // The page the next character screen opens on.

static void leaveShopInventory() {
    PlayButtonClickSound();
    pGUIWindow_CurrentMenu = nullptr;
}

/**
 * Makes the first character active if nobody is, like when everyone is recovering.
 */
static void ensureActiveCharacter() {
    if (!pParty->hasActiveCharacter())
        pParty->setActiveCharacterIndex(0);
}

static void raiseSkill(Skill skill) {
    if (!pParty->hasActiveCharacter())
        return;
    Character *character = &pParty->activeCharacter();
    CombinedSkillValue skillValue = character->getSkillValue(skill);
    if (!skillValue.level())
        return; // Another character became active since the last frame.
    int cost = skillValue.level() + 1;

    if (character->uSkillPoints < cost) {
        engine->_statusBar->setEvent(LSTR_YOU_DONT_HAVE_ENOUGH_SKILL_POINTS);
    } else if (skillValue.level() < skills_max_level[skill]) {
        character->setSkillValue(skill, CombinedSkillValue::increaseLevel(skillValue));
        character->uSkillPoints -= cost;
        character->playReaction(SPEECH_SKILL_INCREASE);
        pAudioPlayer->playUISound(SOUND_quest);
    } else {
        engine->_statusBar->setEvent(LSTR_YOU_HAVE_ALREADY_MASTERED_THIS_SKILL);
    }
}

CharacterScreen::CharacterScreen(ScreenType screen, std::optional<CharacterPage> page) {
    ensureActiveCharacter();
    gameTimer->setPaused(true);
    CharacterUI_LoadPaperdollTextures();
    setScreenType(screen);

    aroundView()->addChild(&_around, 0, 0);

    view()->setFixedSize({460, 344});
    for (CharacterPageWidget *widget : std::initializer_list<CharacterPageWidget *>{&_statsPage, &_skillsPage, &_awardsPage})
        view()->addChild(widget, {0, 0});
    _skillsPage.skillClicked().connect(this, raiseSkill);

    _inventory.setId("CharacterScreen_InventoryGrid");
    _inventory.setFixedSize({460, 344});
    _inventory.setGridOrigin({6, 9});
    _inventory.setLook(INVENTORY_GRID_MARKED);
    _inventory.setUsesHeldItem(true);
    _inventoryPage.setFixedSize({460, 344});
    _inventoryPage.setBackground(ui_character_inventory_background);
    _inventoryPage.addChild(&_inventory, {0, 0});
    view()->addChild(&_inventoryPage, {0, 0});

    struct Tab {
        Button *button;
        CharacterPage page; // `CHARACTER_PAGE_NONE` for the exit.
        std::string_view id;
        int x;
        InputAction action;
        LstrId hint;
        std::string_view pressedImage;
    };
    for (const Tab &tab : {Tab{&_statsTab, CHARACTER_PAGE_STATS, "CharacterScreen_Stats", 12, INPUT_ACTION_OPEN_STATS, LSTR_STATS, "ib-cd1-d"},
                           Tab{&_skillsTab, CHARACTER_PAGE_SKILLS, "CharacterScreen_Skills", 102, INPUT_ACTION_OPEN_SKILLS, LSTR_SKILLS, "ib-cd2-d"},
                           Tab{&_inventoryTab, CHARACTER_PAGE_INVENTORY, "CharacterScreen_Inventory", 192, INPUT_ACTION_OPEN_INVENTORY, LSTR_INVENTORY,
                               "ib-cd3-d"},
                           Tab{&_awardsTab, CHARACTER_PAGE_AWARDS, "CharacterScreen_Awards", 282, INPUT_ACTION_OPEN_AWARDS, LSTR_AWARDS, "ib-cd4-d"},
                           Tab{&_exit, CHARACTER_PAGE_NONE, "CharacterScreen_Exit", 371, INPUT_ACTION_INVALID, LSTR_EXIT_DIALOGUE, "ib-cd5-d"}}) {
        tab.button->setId(std::string(tab.id));
        tab.button->setActions({tab.action});
        tab.button->setHint(localization->str(tab.hint));
        tab.button->setPressedImage(assets->getIcon(tab.pressedImage));
        addPressSound(tab.button);
        if (tab.page != CHARACTER_PAGE_NONE) {
            tab.button->setCheckedImage(assets->getIcon(tab.pressedImage)); // A page tab shows pressed while its page is open.
            tab.button->setShowsPress(false); // `showPage()` shows it pressed.
            tab.button->clicked().connect(this, [this, page = tab.page] { showPage(page); });
        }
        view()->addChild(tab.button, {tab.x, 308});
    }
    _exit.clicked().connect(this, &CharacterScreen::escape);
    auto inventoryClicked = [this] {
        if (_page == CHARACTER_PAGE_INVENTORY && pParty->hasActiveCharacter()) // The border of the 3D view takes clicks on every page.
            pParty->activeCharacter().OnInventoryLeftClick(_inventory.mousePoint());
    };
    gameScreen()->viewBorder()->clicked().connect(this, inventoryClicked);
    _around.clicked().connect(this, inventoryClicked);
    _inventory.clicked().connect(this, inventoryClicked);

    setColumn(&_column);
    _paperdoll.addTo(_column.opening(), _column.top(), "CharacterScreen_Paperdoll");
    _detail.setId("CharacterScreen_Detail");
    _detail.clicked().connect(this, &CharacterScreen::toggleRingView);
    _detail.setHint(localization->str(LSTR_DETAIL_TOGGLE));
    placeDetailButton();
    _paperdoll.leftClicked().connect(this, OnPaperdollLeftClick);

    if (screen != SCREEN_SHOP_INVENTORY)
        _sharedShortcuts.emplace(columnPage());

    setPage(page.value_or(reopenPage));
}

CharacterScreen::~CharacterScreen() = default;

CharacterScreen *characterScreen() {
    return dynamic_cast<CharacterScreen *>(pGUIWindow_CurrentMenu.get());
}

void setCharacterScreenPage(CharacterPage page) {
    reopenPage = page;
}

void openInventory() {
    pGUIWindow_CurrentMenu = std::make_unique<CharacterScreen>(SCREEN_CHARACTERS);
    characterScreen()->showPage(CHARACTER_PAGE_INVENTORY);
}

void CharacterScreen::updateWidgets() {
    ensureActiveCharacter(); // Nobody is active after the last ready character casts a quick spell in the frame in which the screen opens.
    Character *player = &pParty->activeCharacter();

    switch (_page) {
    case CHARACTER_PAGE_STATS:
        _statsPage.setCharacter(player);
        break;
    case CHARACTER_PAGE_SKILLS:
        _skillsPage.setCharacter(player);
        break;
    case CHARACTER_PAGE_AWARDS:
        _awardsPage.setCharacter(player);
        break;
    case CHARACTER_PAGE_INVENTORY:
        _inventory.setInventory(&player->inventory);
        break;
    default:
        assert(false);
        break;
    }
    _paperdoll.setCharacter(player);
}

void CharacterScreen::escape() {
    if (screenType() == SCREEN_SHOP_INVENTORY) {
        leaveShopInventory();
    } else {
        onEscape();
    }
}

bool CharacterScreen::wheelEvent(const PlatformWheelEvent *event) {
    if (!_awardsPage.isVisible())
        return false;
    return _awardsPage.scrollBar()->event(event);
}

void CharacterScreen::showPage(CharacterPage page) {
    setPage(page);
    pageTab(page)->showPressed();
    _awardsPage.scrollBar()->setValue(0);
}

void CharacterScreen::setPage(CharacterPage page) {
    _page = page;
    reopenPage = page;

    _around.setEnabled(page == CHARACTER_PAGE_STATS || page == CHARACTER_PAGE_INVENTORY);
    _inventoryPage.setVisible(page == CHARACTER_PAGE_INVENTORY);
    _statsPage.setVisible(page == CHARACTER_PAGE_STATS);
    _skillsPage.setVisible(page == CHARACTER_PAGE_SKILLS);
    _awardsPage.setVisible(page == CHARACTER_PAGE_AWARDS);
    _statsTab.setChecked(page == CHARACTER_PAGE_STATS);
    _skillsTab.setChecked(page == CHARACTER_PAGE_SKILLS);
    _inventoryTab.setChecked(page == CHARACTER_PAGE_INVENTORY);
    _awardsTab.setChecked(page == CHARACTER_PAGE_AWARDS);
    updateWidgets();
}

Button *CharacterScreen::pageTab(CharacterPage page) {
    switch (page) {
    case CHARACTER_PAGE_STATS:
        return &_statsTab;
    case CHARACTER_PAGE_SKILLS:
        return &_skillsTab;
    case CHARACTER_PAGE_INVENTORY:
        return &_inventoryTab;
    default:
        assert(page == CHARACTER_PAGE_AWARDS);
        return &_awardsTab;
    }
}

void CharacterScreen::placeDetailButton() {
    if (_detail.parent())
        _detail.parent()->removeChild(&_detail);
    if (_paperdoll.isRingViewShown()) {
        _detail.setImage(ui_exit_cancel_button_background); // The Close bar of the ring view.
        _detail.setFixedSize(ui_exit_cancel_button_background->size());
        _column.bottom()->addChild(&_detail, {3, 93}); // Over the four buttons of the right column, at (471, 445) in vanilla coordinates.
    } else {
        _detail.setImage(nullptr);
        _detail.setFixedSize({30, 30});
        _column.top()->addChild(&_detail, {132, 300});
    }
}

void CharacterScreen::toggleRingView() {
    _paperdoll.setRingViewShown(!_paperdoll.isRingViewShown());
    placeDetailButton();
}
