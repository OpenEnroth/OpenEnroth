#include "SpellbookScreen.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/Spells/CastSpellInfo.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"

#include "GUI/GUIEnums.h"
#include "GUI/Widgets/PressSound.h"
#include "GUI/Widgets/SpellPopup.h"

#include "OpenScreens.h"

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
    pGUIWindow_CurrentMenu = nullptr; // spellbook close
    gameTimer->setPaused(false);
    pushSpellUnlessPartyMoves(spell, pParty->activeCharacterIndex(), CombinedSkillValue::none(), 0);
}

/**
 * @param spell                         Spell that has an icon in the spellbook.
 * @param kind                          Letter for the kind of icon in the names of the images.
 * @return                              The icon.
 */
static std::shared_ptr<GraphicsImage> spellIcon(SpellId spell, char kind) {
    MagicSchool school = magicSchoolForSpell(spell);
    int number = pSpellbookSpellIndices[school][spellIndexInMagicSchool(spell) + 1];
    return assets->getIcon(fmt::format("SB{}{}{:02}", spellbook_texture_filename_suffices[school], kind, number));
}

static std::shared_ptr<GraphicsImage> plainSpellIcon(SpellId spell) {
    return spellIcon(spell, 'S');
}

static std::shared_ptr<GraphicsImage> selectedSpellIcon(SpellId spell) {
    return spellIcon(spell, 'C');
}

SpellbookScreen::SpellbookScreen() {
    setScreenType(SCREEN_SPELL_BOOK);
    gameTimer->setPaused(true);
    pAudioPlayer->playUISound(SOUND_openbook);

    _page.turned().connect(this, &SpellbookScreen::cyclePage);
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
        button->setImage(assets->getIcon(fmt::format("tab{}a", std::to_underlying(school) + 1)), closedTabPositions[school] - tabPositions[school]);
        button->setCheckedImage(assets->getIcon(fmt::format("tab{}b", std::to_underlying(school) + 1)), openTabPositions[school] - tabPositions[school]);
        view()->addChild(button.get(), tabPositions[school]); // Before the spells, which win where they overlap the tabs.
    }
    _page.setColumnRows(1); // Left and right go to the previous and the next spell too.
    _page.currentIndexChanged().connect(this, &SpellbookScreen::updateSpellImages);
    _icons.setBackgroundTransparentForMouseEvents(true);
    _page.addChild(&_icons, 0, 0);
    view()->addChild(&_page, {0, 0});
    _page.setFocus();

    _quickSpell.setId("SpellBook_QuickSpell");
    _quickSpell.clicked().connect(this, &SpellbookScreen::installOrRemoveQuickSpell);
    _quickSpell.setHintFunction([this] { return quickSpellHint(); });
    _quickSpell.setImage(assets->getIcon("ib-m6-u"));
    _quickSpell.setPressedImage(assets->getIcon("ib-m6-d"));
    addPressSound(&_quickSpell);
    _lower.addChild(&_quickSpell, {8, 136});
    _close.clicked().connect(this, &SpellbookScreen::escape);
    _close.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _close.setImage(assets->getIcon("ib-m5-u"));
    _close.setPressedImage(assets->getIcon("ib-m5-d"));
    _lower.addChild(&_close, {93, 136});
    setLowerPanel(&_lower);

    openSpellbook();
    // Sound 48 is absent in MM7
    pAudioPlayer->playUISound(SOUND_48);
}

SpellbookScreen::~SpellbookScreen() = default;

void SpellbookScreen::close() {
    InGameScreen::close();
    clearPage();
    pAudioPlayer->playUISound(SOUND_closebook);
}

void SpellbookScreen::escape() {
    onEscape();
}

SpellId SpellbookScreen::selectedSpell() const {
    int index = _page.currentIndex();
    return index >= 0 ? _spells[index].first : SPELL_NONE;
}

/**
 * @param spell                         A spell of the open page.
 * @return                              What the spell's popup is about, at the active character's mastery, or nothing
 *                                      when nobody is active.
 */
static std::optional<PopupSubject> activeCharacterSpellSubject(SpellId spell) {
    if (!pParty->hasActiveCharacter())
        return std::nullopt;

    Mastery mastery = pParty->activeCharacter().getSkillValue(skillForSpell(spell)).mastery();
    if (mastery == MASTERY_NONE) {
        assert(engine->config->debug.AllMagic.value() && "Character doesnt have this magic skill!");
        mastery = MASTERY_GRANDMASTER;
    }
    return spellSubject(spell, mastery);
}

void SpellbookScreen::openSpellbook() {
    const Character &player = pParty->activeCharacter();
    MagicSchool chapter = player.lastOpenedSpellbookPage;
    std::shared_ptr<GraphicsImage> background = assets->getIcon(texNames[chapter]);
    _icons.setFixedSize(background->size());
    view()->setBackground(std::move(background));
    for (MagicSchool school : allMagicSchools())
        if (_schools[school])
            _schools[school]->setChecked(school == chapter);

    for (SpellId spell : spellsForMagicSchool(chapter)) {
        if (!player.bHaveSpell[spell] && !engine->config->debug.AllMagic.value())
            continue;

        int index = spellIndexInMagicSchool(spell);
        SpellBookIconPos &iconPos = pIconPos[chapter][pSpellbookSpellIndices[chapter][index + 1]];
        PopupButton *button = _spells.emplace_back(spell, std::make_unique<PopupButton>()).second.get();
        button->setId(fmt::format("SpellBook_Spell{}", index));
        button->clicked().connect(this, [this, i = std::ssize(_spells) - 1] { clickSpell(i); });
        button->setHintFunction([this, spell] {
            if (!pParty->hasActiveCharacter())
                return std::string();
            return localization->format(selectedSpell() == spell ? LSTR_CAST_S : LSTR_SELECT_S, pSpellStats->pInfos[spell].name);
        });
        button->setPopup([spell] { return activeCharacterSpellSubject(spell); });
        button->setFixedSize(plainSpellIcon(spell)->size());
        button->setHoverImage(selectedSpellIcon(spell));
        _icons.addChild(button, {iconPos.Xpos, iconPos.Ypos});
    }
    _page.setCount(std::ssize(_spells));
    for (int i = 0; i < _page.count(); i++)
        _page.setEntryButton(i, _spells[i].second.get());

    auto quickSpell = std::ranges::find(_spells, player.uQuickSpell, &decltype(_spells)::value_type::first);
    _page.setCurrentIndex(quickSpell != _spells.end() ? quickSpell - _spells.begin() : -1);
    updateSpellImages();
}

void SpellbookScreen::clearPage() {
    _page.setCount(0);
    _spells.clear();
}

void SpellbookScreen::openSpellbookPage(MagicSchool page) {
    clearPage();
    pParty->activeCharacter().lastOpenedSpellbookPage = page;
    openSpellbook();
    playPageTurnSound();
}

void SpellbookScreen::openSchool(MagicSchool school) {
    if (pTurnEngine->turn_stage == TE_MOVEMENT || !pParty->hasActiveCharacter() || school == pParty->activeCharacter().lastOpenedSpellbookPage)
        return;
    openSpellbookPage(school);
}

void SpellbookScreen::cyclePage() {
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

void SpellbookScreen::clickSpell(int index) {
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

void SpellbookScreen::installOrRemoveQuickSpell() {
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

void SpellbookScreen::updateSpellImages() {
    for (const auto &[spell, button] : _spells)
        button->setImage(spell == selectedSpell() ? selectedSpellIcon(spell) : plainSpellIcon(spell));
}

std::string SpellbookScreen::quickSpellHint() const {
    if (!pParty->hasActiveCharacter())
        return {};
    if (selectedSpell() != SPELL_NONE && selectedSpell() != pParty->activeCharacter().uQuickSpell)
        return localization->format(LSTR_SET_S_AS_THE_READY_SPELL, pSpellStats->pInfos[selectedSpell()].name);
    if (pParty->activeCharacter().uQuickSpell != SPELL_NONE)
        return localization->str(LSTR_CLICK_HERE_TO_REMOVE_YOUR_QUICK_SPELL);
    return localization->str(LSTR_SELECT_A_SPELL_THEN_CLICK_HERE_TO_SET_A);
}
