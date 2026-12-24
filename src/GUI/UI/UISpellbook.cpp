#include "GUI/UI/UISpellbook.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Random/Random.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Timer.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"
#include "GUI/UI/Popups/SpellPopup.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/KeyLookup.h"

static constexpr IndexedArray<const char *, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> spellbook_texture_filename_suffices = {
    {MAGIC_SCHOOL_FIRE,   "f"},
    {MAGIC_SCHOOL_AIR,    "a"},
    {MAGIC_SCHOOL_WATER,  "w"},
    {MAGIC_SCHOOL_EARTH,  "e"},
    {MAGIC_SCHOOL_SPIRIT, "s"},
    {MAGIC_SCHOOL_MIND,   "m"},
    {MAGIC_SCHOOL_BODY,   "b"},
    {MAGIC_SCHOOL_LIGHT,  "l"},
    {MAGIC_SCHOOL_DARK,   "d"}
};

static constexpr IndexedArray<std::array<unsigned char, 12>, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> pSpellbookSpellIndices = {{
    {MAGIC_SCHOOL_FIRE,     {0, 3, 1, 8, 11, 7, 4, 10, 6, 2, 5, 9}},
    {MAGIC_SCHOOL_AIR,      {0, 11, 2, 9, 6, 8, 5, 10, 3, 7, 1, 4}},
    {MAGIC_SCHOOL_WATER,    {0, 4, 8, 9, 1, 10, 3, 11, 7, 6, 2, 5}},
    {MAGIC_SCHOOL_EARTH,    {0, 7, 10, 8, 2, 11, 1, 5, 3, 6, 4, 9}},
    {MAGIC_SCHOOL_SPIRIT,   {0, 5, 10, 11, 7, 2, 8, 1, 4, 9, 3, 6}},
    {MAGIC_SCHOOL_MIND,     {0, 5, 9, 8, 3, 7, 6, 4, 1, 11, 2, 10}},
    {MAGIC_SCHOOL_BODY,     {0, 1, 6, 9, 3, 5, 8, 11, 7, 10, 4, 2}},
    {MAGIC_SCHOOL_LIGHT,    {0, 1, 10, 11, 9, 4, 3, 6, 5, 7, 8, 2}},
    {MAGIC_SCHOOL_DARK,     {0, 9, 3, 7, 1, 5, 2, 10, 11, 8, 6, 4}}
}};

static constexpr IndexedArray<const char *, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> texNames = {
    {MAGIC_SCHOOL_FIRE,   "SBFB00"},
    {MAGIC_SCHOOL_AIR,    "SBAB00"},
    {MAGIC_SCHOOL_WATER,  "SBWB00"},
    {MAGIC_SCHOOL_EARTH,  "SBEB00"},
    {MAGIC_SCHOOL_SPIRIT, "SBSB00"},
    {MAGIC_SCHOOL_MIND,   "SBMB00"},
    {MAGIC_SCHOOL_BODY,   "SBBB00"},
    {MAGIC_SCHOOL_LIGHT,  "SBLB00"},
    {MAGIC_SCHOOL_DARK,   "SBDB00"}
};

/**
 * Where the art of an open school's tab goes on the pages.
 */
static constexpr IndexedArray<Pointi, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> openTabPositions = {{
    {MAGIC_SCHOOL_FIRE,     {398, 1}},
    {MAGIC_SCHOOL_AIR,      {398, 38}},
    {MAGIC_SCHOOL_WATER,    {398, 76}},
    {MAGIC_SCHOOL_EARTH,    {398, 113}},
    {MAGIC_SCHOOL_SPIRIT,   {399, 150}},
    {MAGIC_SCHOOL_MIND,     {397, 188}},
    {MAGIC_SCHOOL_BODY,     {397, 226}},
    {MAGIC_SCHOOL_LIGHT,    {397, 264}},
    {MAGIC_SCHOOL_DARK,     {397, 301}}
}};

/**
 * Where the art of a closed school's tab goes on the pages.
 */
static constexpr IndexedArray<Pointi, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> closedTabPositions = {{
    {MAGIC_SCHOOL_FIRE,     {407, 2}},
    {MAGIC_SCHOOL_AIR,      {407, 38}},
    {MAGIC_SCHOOL_WATER,    {407, 75}},
    {MAGIC_SCHOOL_EARTH,    {407, 113}},
    {MAGIC_SCHOOL_SPIRIT,   {407, 150}},
    {MAGIC_SCHOOL_MIND,     {408, 188}},
    {MAGIC_SCHOOL_BODY,     {408, 226}},
    {MAGIC_SCHOOL_LIGHT,    {408, 263}},
    {MAGIC_SCHOOL_DARK,     {408, 299}}
}};

/**
 * Where a school's tab takes clicks on the pages.
 */
static constexpr IndexedArray<Pointi, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> tabPositions = {{
    {MAGIC_SCHOOL_FIRE,     {391, 2}},
    {MAGIC_SCHOOL_AIR,      {391, 38}},
    {MAGIC_SCHOOL_WATER,    {391, 75}},
    {MAGIC_SCHOOL_EARTH,    {391, 113}},
    {MAGIC_SCHOOL_SPIRIT,   {391, 150}},
    {MAGIC_SCHOOL_MIND,     {392, 188}},
    {MAGIC_SCHOOL_BODY,     {392, 226}},
    {MAGIC_SCHOOL_LIGHT,    {392, 263}},
    {MAGIC_SCHOOL_DARK,     {392, 299}}
}};

static void playPageTurnSound() {
    pAudioPlayer->playUISound(vrng->randomBool() ? SOUND_TurnPage2 : SOUND_TurnPage1);
}

/**
 * Closes the spellbook and casts a spell of the active character.
 *
 * @param spell                         Spell to cast.
 */
static void castSpellFromBook(SpellId spell) {
    pGUIWindow_CurrentMenu = nullptr;  // spellbook close
    gameTimer->setPaused(false);
    pushSpellUnlessPartyMoves(spell, pParty->activeCharacterIndex(), CombinedSkillValue::none(), 0);
}

static void closeSpellbook() {
    onEscape();
}

bool SpellbookPage::keyPressEvent(const PlatformKeyEvent *event) {
    if (keyboardActionMapping->isBound(INPUT_ACTION_NEXT_CHAR, event->key)) {
        if (!event->isAutoRepeat)
            _turned.emit();
        return true;
    }
    return ListPanel::keyPressEvent(event) || // Left on the first spell and right on the last are no shortcuts either.
           gui()->keyLookup()->isNavigationKey(NAVIGATION_LEFT, event->key) || gui()->keyLookup()->isNavigationKey(NAVIGATION_RIGHT, event->key);
}

GUIWindow_Spellbook::GUIWindow_Spellbook() {
    setScreenType(SCREEN_SPELL_BOOK);
    gameTimer->setPaused(true);
    initializeTextures();

    _page.turned().connect(this, &GUIWindow_Spellbook::cyclePage);
    viewPanel()->setFrameStyle(VIEW_FRAME_CHAIN);

    const Character &player = pParty->activeCharacter();
    for (MagicSchool school : allMagicSchools()) {
        if (!player.pActiveSkills[skillForMagicSchool(school)] && !engine->config->debug.AllMagic.value())
            continue;
        std::unique_ptr<Button> &button = _schools[school];
        button = std::make_unique<Button>();
        button->setId(fmt::format("SpellBook_School{}", std::to_underlying(school)));
        button->clicked().connect(this, [this, school] { openSchool(school); });
        button->setHint(localization->spellSchoolName(school));
        button->setFixedSize({50, 36});
        button->setImage(ui_spellbook_school_tabs[school][0], closedTabPositions[school] - tabPositions[school]);
        button->setCheckedImage(ui_spellbook_school_tabs[school][1], openTabPositions[school] - tabPositions[school]);
        view()->addChild(button.get(), tabPositions[school]); // Before the spells, which win where they overlap the tabs.
    }
    _page.setColumnRows(1); // Left and right go to the previous and the next spell too.
    _page.setFollowMode(LIST_FOLLOWS_NOTHING);
    _page.currentIndexChanged().connect(this, &GUIWindow_Spellbook::updateSpellImages);
    _icons.setBackgroundTransparentForMouseEvents(true);
    _page.addChild(&_icons, 0, 0);
    view()->addChild(&_page, {0, 0});
    _page.setFocus();

    _quickSpell.setId("SpellBook_QuickSpell");
    _quickSpell.clicked().connect(this, &GUIWindow_Spellbook::installOrRemoveQuickSpell);
    _quickSpell.setHintFunction([this] { return quickSpellHint(); });
    _quickSpell.setImage(ui_spellbook_btn_quckspell);
    _quickSpell.setPressedImage(ui_spellbook_btn_quckspell_click);
    _lower.addChild(&_quickSpell, {8, 136});
    _close.clicked().connect(this, &GUIWindow_Spellbook::escape);
    _close.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _close.setImage(ui_spellbook_btn_close);
    _close.setPressedImage(ui_spellbook_btn_close_click);
    _lower.addChild(&_close, {93, 136});
    setLowerPanel(&_lower);

    openSpellbook();
    // Sound 48 is absent in MM7
    pAudioPlayer->playUISound(SOUND_48);
}

void GUIWindow_Spellbook::openSpellbookPage(MagicSchool page) {
    onCloseSpellBookPage();
    pParty->activeCharacter().lastOpenedSpellbookPage = page;
    openSpellbook();
    playPageTurnSound();
}

void GUIWindow_Spellbook::openSchool(MagicSchool school) {
    if (pTurnEngine->turn_stage == TE_MOVEMENT || !pParty->hasActiveCharacter() || school == pParty->activeCharacter().lastOpenedSpellbookPage)
        return;
    openSpellbookPage(school);
}

void GUIWindow_Spellbook::cyclePage() {
    if (!pParty->hasActiveCharacter()) return;
    std::array<MagicSchool, 9> spellbookPages = {};
    int skill_count = 0;
    int uAction = 0;
    for (MagicSchool page : allMagicSchools()) {
        if (_schools[page]) {
            if (pParty->activeCharacter().lastOpenedSpellbookPage == page)
                uAction = skill_count;
            spellbookPages[skill_count++] = page;
        }
    }
    if (!skill_count) {
        playPageTurnSound();
    } else {
        if (keyboardInputHandler->IsSpellBackcycleToggled()) {
            --uAction;
            if (uAction < 0)
                uAction = skill_count - 1;
        } else {
            ++uAction;
            if (uAction >= skill_count)
                uAction = 0;
        }
        openSpellbookPage(spellbookPages[uAction]);
    }
}

SpellId GUIWindow_Spellbook::selectedSpell() const {
    int index = _page.currentIndex();
    return index >= 0 ? _spells[index].first : SPELL_NONE;
}

void GUIWindow_Spellbook::clickSpell(int index) {
    if (pTurnEngine->turn_stage == TE_MOVEMENT)
        return;
    if (!pParty->hasActiveCharacter())
        return;

    if (_page.currentIndex() == index) {
        castSpellFromBook(_spells[index].first);
    } else {
        _page.setCurrentIndex(index);
    }
}

void GUIWindow_Spellbook::installOrRemoveQuickSpell() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    if (!pParty->hasActiveCharacter())
        return;
    Character *character = &pParty->activeCharacter();
    if (selectedSpell() == SPELL_NONE || selectedSpell() == character->uQuickSpell) {
        character->uQuickSpell = SPELL_NONE;
        _page.setCurrentIndex(-1);
        pAudioPlayer->playUISound(SOUND_fizzle);
        return;
    }
    character->uQuickSpell = selectedSpell();
    character->playReaction(SPEECH_SET_QUICK_SPELL);
}

void GUIWindow_Spellbook::updateSpellImages() {
    for (const auto &[spell, button] : _spells) {
        int index = spellIndexInMagicSchool(spell);
        button->setImage(spell == selectedSpell() ? SBPageCSpellsTextureList[index + 1] : SBPageSSpellsTextureList[index + 1]);
    }
}

void GUIWindow_Spellbook::openSpellbook() {
    const Character &player = pParty->activeCharacter();
    loadSpellbook();

    MagicSchool chapter = player.lastOpenedSpellbookPage;
    view()->setBackground(ui_spellbook_school_backgrounds[chapter]);
    _icons.setFixedSize(ui_spellbook_school_backgrounds[chapter]->size());
    for (MagicSchool school : allMagicSchools())
        if (_schools[school])
            _schools[school]->setChecked(school == chapter);

    for (SpellId spell : spellsForMagicSchool(chapter)) {
        if (!player.bHaveSpell[spell] && !engine->config->debug.AllMagic.value())
            continue;

        int index = spellIndexInMagicSchool(spell);
        SpellBookIconPos &iconPos = pIconPos[chapter][pSpellbookSpellIndices[chapter][index + 1]];
        ListItemButton *button = _spells.emplace_back(spell, std::make_unique<ListItemButton>()).second.get();
        button->setId(fmt::format("SpellBook_Spell{}", index));
        button->clicked().connect(this, [this, i = std::ssize(_spells) - 1] { clickSpell(i); });
        button->setHintFunction([this, spell] {
            if (!pParty->hasActiveCharacter())
                return std::string();
            return localization->format(selectedSpell() == spell ? LSTR_CAST_S : LSTR_SELECT_S, pSpellStats->pInfos[spell].name);
        });
        button->setFixedSize(SBPageSSpellsTextureList[index + 1]->size());
        button->setHoverImage(SBPageCSpellsTextureList[index + 1]);
        _icons.addChild(button, {iconPos.Xpos, iconPos.Ypos});
    }
    _page.setCount(std::ssize(_spells));
    for (int i = 0; i < _page.count(); i++)
        _page.setItemButton(i, _spells[i].second.get());

    auto quickSpell = std::ranges::find(_spells, player.uQuickSpell, &decltype(_spells)::value_type::first);
    _page.setCurrentIndex(quickSpell != _spells.end() ? quickSpell - _spells.begin() : -1);
    updateSpellImages();
}

SpellId GUIWindow_Spellbook::spellAt(Pointi point) {
    int index = _page.indexAt(point);
    return index >= 0 ? _spells[index].first : SPELL_NONE;
}

std::optional<PopupSubject> GUIWindow_Spellbook::popupSubjectAt(Pointi point) {
    SpellId spell = spellAt(point);
    if (spell == SPELL_NONE || !pParty->hasActiveCharacter())
        return std::nullopt;

    Mastery mastery = pParty->activeCharacter().getSkillValue(skillForSpell(spell)).mastery();
    if (mastery == MASTERY_NONE) {
        assert(engine->config->debug.AllMagic.value() && "Character doesnt have this magic skill!");
        mastery = MASTERY_GRANDMASTER;
    }
    return spellSubject(spell, mastery);
}

std::string GUIWindow_Spellbook::quickSpellHint() const {
    if (!pParty->hasActiveCharacter())
        return {};
    if (selectedSpell() != SPELL_NONE && selectedSpell() != pParty->activeCharacter().uQuickSpell)
        return localization->format(LSTR_SET_S_AS_THE_READY_SPELL, pSpellStats->pInfos[selectedSpell()].name);
    if (pParty->activeCharacter().uQuickSpell != SPELL_NONE)
        return localization->str(LSTR_CLICK_HERE_TO_REMOVE_YOUR_QUICK_SPELL);
    return localization->str(LSTR_SELECT_A_SPELL_THEN_CLICK_HERE_TO_SET_A);
}

GUIWindow_Spellbook::~GUIWindow_Spellbook() = default;

void GUIWindow_Spellbook::close() {
    GameScreenOverlay::close();
    onCloseSpellBookPage();
    onCloseSpellBook();
}

void GUIWindow_Spellbook::escape() {
    closeSpellbook();
}

void GUIWindow_Spellbook::loadSpellbook() {
    MagicSchool page = pParty->activeCharacter().lastOpenedSpellbookPage;
    for (SpellId spell : spellsForMagicSchool(page)) {
        if (pParty->activeCharacter().bHaveSpell[spell] || engine->config->debug.AllMagic.value()) {
            int index = spellIndexInMagicSchool(spell);
            std::string pContainer;

            pContainer = fmt::format("SB{}S{:02}", spellbook_texture_filename_suffices[page], pSpellbookSpellIndices[page][index + 1]);
            SBPageSSpellsTextureList[index + 1] = assets->getIcon(pContainer);

            pContainer = fmt::format("SB{}C{:02}", spellbook_texture_filename_suffices[page], pSpellbookSpellIndices[page][index + 1]);
            SBPageCSpellsTextureList[index + 1] = assets->getIcon(pContainer);
        }
    }
}


void GUIWindow_Spellbook::initializeTextures() {
    pAudioPlayer->playUISound(SOUND_openbook);

    ui_spellbook_btn_close = assets->getIcon("ib-m5-u");
    ui_spellbook_btn_close_click = assets->getIcon("ib-m5-d");
    ui_spellbook_btn_quckspell = assets->getIcon("ib-m6-u");
    ui_spellbook_btn_quckspell_click = assets->getIcon("ib-m6-d");

    for (MagicSchool page : allMagicSchools()) {
        ui_spellbook_school_backgrounds[page] = assets->getIcon(texNames[page]);
        ui_spellbook_school_tabs[page][0] = assets->getIcon(fmt::format("tab{}a", std::to_underlying(page) + 1));
        ui_spellbook_school_tabs[page][1] = assets->getIcon(fmt::format("tab{}b", std::to_underlying(page) + 1));
    }
}

void GUIWindow_Spellbook::onCloseSpellBook() {
    pAudioPlayer->playUISound(SOUND_closebook);
}

void GUIWindow_Spellbook::onCloseSpellBookPage() {
    SBPageCSpellsTextureList.fill(nullptr);
    SBPageSSpellsTextureList.fill(nullptr);
    _page.setCount(0);
    _spells.clear();
}
