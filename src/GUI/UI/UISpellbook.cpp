#include "GUI/UI/UISpellbook.h"

#include <memory>
#include <ranges>
#include <string>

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

#include "GUI/GUIMessageQueue.h"

#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"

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

SpellId spellbookSelectedSpell;

static void installOrRemoveQuickSpell() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    if (!pParty->hasActiveCharacter())
        return;
    Character *character = &pParty->activeCharacter();
    if (spellbookSelectedSpell == SPELL_NONE || spellbookSelectedSpell == character->uQuickSpell) {
        character->uQuickSpell = SPELL_NONE;
        spellbookSelectedSpell = SPELL_NONE;
        pAudioPlayer->playUISound(SOUND_fizzle);
        return;
    }
    pParty->activeCharacter().uQuickSpell = spellbookSelectedSpell;
    if (pParty->hasActiveCharacter())
        character->playReaction(SPEECH_SET_QUICK_SPELL);
}

/**
 * Selects a spell of the open page, or closes the book and casts the spell in the next frame if it's selected already.
 *
 * @param selectedSpell                 Spell of the clicked icon.
 */
static void selectSpell(SpellId selectedSpell) {
    if (pTurnEngine->turn_stage == TE_MOVEMENT)
        return;
    if (!pParty->hasActiveCharacter())
        return;

    Character *character = &pParty->activeCharacter();
    if (character->bHaveSpell[selectedSpell] || engine->config->debug.AllMagic.value()) {
        if (spellbookSelectedSpell == selectedSpell) {
            pGUIWindow_CurrentMenu = nullptr;  // spellbook close
            gameTimer->setPaused(false);
            current_screen_type = SCREEN_GAME;
            // Processing must happen on next frame because need to close spell book and update
            // drawing object list which is used to count actors for some spells
            engine->_messageQueue->addCommandNextFrame([selectedSpell, casterIndex = pParty->activeCharacterIndex()] {
                if (pTurnEngine->turn_stage != TE_MOVEMENT)
                    pushSpellOrRangedAttack(selectedSpell, casterIndex, CombinedSkillValue::none(), 0);
            });
        } else {
            spellbookSelectedSpell = selectedSpell;
        }
    }
}

GUIWindow_Spellbook::GUIWindow_Spellbook() : GameScreenOverlay(WINDOW_SPELL_BOOK, CHARACTERS_INACTIVE) {
    current_screen_type = SCREEN_SPELL_BOOK;
    gameTimer->setPaused(true);
    initializeTextures();

    _nextPage.clicked().connect(this, [this] { openNextPage(); });
    _nextPage.setAction(INPUT_ACTION_NEXT_CHAR);
    view().addChild(&_nextPage, {0, 0});
    setViewFrameStyle(VIEW_FRAME_CHAIN);

    _quickSpell.clicked().connect(this, [] { installOrRemoveQuickSpell(); });
    _quickSpell.setHintFunction(&quickSpellHint);
    _quickSpell.setImage(ui_spellbook_btn_quckspell);
    _quickSpell.setPressedImage(ui_spellbook_btn_quckspell_click);
    lower().addChild(&_quickSpell, {8, 136});
    _close.setMessage(UIMSG_Escape);
    _close.setHint(localization->str(LSTR_EXIT_DIALOGUE));
    _close.setImage(ui_spellbook_btn_close);
    _close.setPressedImage(ui_spellbook_btn_close_click);
    lower().addChild(&_close, {93, 136});

    openSpellbook();
    // Sound 48 is absent in MM7
    pAudioPlayer->playUISound(SOUND_48);
}

void GUIWindow_Spellbook::openSpellbookPage(MagicSchool page) {
    onCloseSpellBookPage();
    pParty->activeCharacter().lastOpenedSpellbookPage = page;
    openSpellbook();
    pAudioPlayer->playUISound(vrng->randomBool() ? SOUND_TurnPage2 : SOUND_TurnPage1);
}

void GUIWindow_Spellbook::openNextPage() {
    if (!pParty->hasActiveCharacter()) return;
    std::array<MagicSchool, 9> spellbookPages = {};
    int skill_count = 0;
    int uAction = 0;
    for (MagicSchool page : allMagicSchools()) {
        Skill skill = skillForMagicSchool(page);
        if (pParty->activeCharacter().pActiveSkills[skill] || engine->config->debug.AllMagic.value()) {
            if (pParty->activeCharacter().lastOpenedSpellbookPage == page)
                uAction = skill_count;
            spellbookPages[skill_count++] = page;
        }
    }
    if (!skill_count) {
        pAudioPlayer->playUISound(vrng->randomBool() ? SOUND_TurnPage2 : SOUND_TurnPage1);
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

void GUIWindow_Spellbook::openSpellbook() {
    const Character &player = pParty->activeCharacter();
    loadSpellbook();

    MagicSchool chapter = player.lastOpenedSpellbookPage;
    view().setBackground(ui_spellbook_school_backgrounds[chapter]);

    static constexpr IndexedArray<Pointi, MAGIC_SCHOOL_FIRST, MAGIC_SCHOOL_LAST> buttonPositions = {
        {MAGIC_SCHOOL_FIRE,     {391, 2}},
        {MAGIC_SCHOOL_AIR,      {391, 38}},
        {MAGIC_SCHOOL_WATER,    {391, 75}},
        {MAGIC_SCHOOL_EARTH,    {391, 113}},
        {MAGIC_SCHOOL_SPIRIT,   {391, 150}},
        {MAGIC_SCHOOL_MIND,     {392, 188}},
        {MAGIC_SCHOOL_BODY,     {392, 226}},
        {MAGIC_SCHOOL_LIGHT,    {392, 263}},
        {MAGIC_SCHOOL_DARK,     {392, 299}},
    };
    for (MagicSchool school : allMagicSchools()) {
        if (!player.pActiveSkills[skillForMagicSchool(school)] && !engine->config->debug.AllMagic.value())
            continue;
        Button &button = *_schools.emplace_back(school, std::make_unique<Button>()).second;
        button.setId(fmt::format("SpellBook_School{}", std::to_underlying(school)));
        button.clicked().connect(this, [this, school] {
            if (pTurnEngine->turn_stage == TE_MOVEMENT || !pParty->hasActiveCharacter() || school == pParty->activeCharacter().lastOpenedSpellbookPage)
                return;
            openSpellbookPage(school);
        });
        button.setHint(localization->spellSchoolName(school));
        button.setSize({50, 36});
        button.setImage(ui_spellbook_school_tabs[school][0], closedTabPositions[school] - buttonPositions[school]);
        button.setCheckedImage(ui_spellbook_school_tabs[school][1], openTabPositions[school] - buttonPositions[school]);
        view().addChild(&button, buttonPositions[school]); // Before the spells, which win where they overlap the tabs.
    }

    for (SpellId spell : spellsForMagicSchool(chapter)) {
        if (!player.bHaveSpell[spell] && !engine->config->debug.AllMagic.value())
            continue;

        int index = spellIndexInMagicSchool(spell);
        SpellBookIconPos &iconPos = pIconPos[chapter][pSpellbookSpellIndices[chapter][index + 1]];
        Button &button = *_spells.emplace_back(spell, std::make_unique<Button>()).second;
        button.setId(fmt::format("SpellBook_Spell{}", index));
        button.clicked().connect(this, [spell] { selectSpell(spell); });
        button.setHintFunction([spell] {
            if (!pParty->hasActiveCharacter())
                return std::string();
            return localization->format(spellbookSelectedSpell == spell ? LSTR_CAST_S : LSTR_SELECT_S, pSpellStats->pInfos[spell].name);
        });
        button.setSize(SBPageSSpellsTextureList[index + 1]->size());
        button.setHoverImage(SBPageCSpellsTextureList[index + 1]);
        view().addChild(&button, {iconPos.Xpos, iconPos.Ypos});
        addWidgetButton(&button);
    }

    addWidgetButton(&_nextPage);
    setKeyboardControlGroup(_spells.size(), true, 0, 0);

    for (const std::unique_ptr<Button> &button : std::views::values(_schools))
        addWidgetButton(button.get());
    addWidgetButton(&_quickSpell);
    addWidgetButton(&_close);
}

void GUIWindow_Spellbook::Update() {
    const Character &player = pParty->activeCharacter();

    MagicSchool page = MAGIC_SCHOOL_FIRE;
    if (pParty->hasActiveCharacter())
        page = player.lastOpenedSpellbookPage;
    view().setBackground(ui_spellbook_school_backgrounds[page]);

    for (const auto &[spell, button] : _spells) {
        int index = spellIndexInMagicSchool(spell);
        button->setImage(spellbookSelectedSpell == spell ? SBPageCSpellsTextureList[index + 1] : SBPageSSpellsTextureList[index + 1]);
    }

    for (const auto &[school, button] : _schools)
        button->setChecked(school == page);

    GameScreenOverlay::Update();
}

SpellId GUIWindow_Spellbook::hoveredSpell() const {
    for (const auto &[spell, button] : _spells)
        if (button->isHovered())
            return spell;
    return SPELL_NONE;
}

std::string GUIWindow_Spellbook::quickSpellHint() {
    if (spellbookSelectedSpell != SPELL_NONE && spellbookSelectedSpell != pParty->activeCharacter().uQuickSpell)
        return localization->format(LSTR_SET_S_AS_THE_READY_SPELL, pSpellStats->pInfos[spellbookSelectedSpell].name);
    if (pParty->activeCharacter().uQuickSpell != SPELL_NONE)
        return localization->str(LSTR_CLICK_HERE_TO_REMOVE_YOUR_QUICK_SPELL);
    return localization->str(LSTR_SELECT_A_SPELL_THEN_CLICK_HERE_TO_SET_A);
}

GUIWindow_Spellbook::~GUIWindow_Spellbook() {
    onCloseSpellBookPage();
    onCloseSpellBook();
}

void GUIWindow_Spellbook::loadSpellbook() {
    MagicSchool page = pParty->activeCharacter().lastOpenedSpellbookPage;
    if (pParty->activeCharacter().uQuickSpell != SPELL_NONE && magicSchoolForSpell(pParty->activeCharacter().uQuickSpell) == page) {
        spellbookSelectedSpell = pParty->activeCharacter().uQuickSpell;
    } else {
        spellbookSelectedSpell = SPELL_NONE;
    }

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
    removeWidgetButtons();
    _spells.clear();
    _schools.clear();
}
