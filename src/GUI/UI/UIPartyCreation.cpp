#include "GUI/UI/UIPartyCreation.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Localization.h"
#include "Engine/mm7_data.h"
#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Timer.h"

#include "GUI/GUIFont.h"
#include "GUI/UiPresentation.h"
#include "GUI/Widgets/Gui.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Logger/Logger.h"
#include "Library/Platform/Interface/Platform.h"

static const int ARROW_SPIN_PERIOD_MS = 475;

static constexpr Recti AVAILABLE_SKILLS_BOX(6, 395, 311, 79); // Inside of the box of available skills in makeme.pcx.

static Recti availableSkillCell(int k, int row) {
    int column = k / 3;
    int left = AVAILABLE_SKILLS_BOX.x + AVAILABLE_SKILLS_BOX.w * column / 3;
    int right = AVAILABLE_SKILLS_BOX.x + AVAILABLE_SKILLS_BOX.w * (column + 1) / 3;
    return Recti(left, 417 + row * (k % 3), right - left, row);
}

static constexpr std::array<int, 4> faceLeftX = {10, 169, 327, 486};
static constexpr std::array<int, 4> faceRightX = {74, 233, 391, 549};
static constexpr std::array<int, 4> selectX = {5, 163, 321, 479};
static constexpr std::array<int, 4> frameX = {12, 171, 329, 488};
static constexpr std::array<int, 3> classX = {323, 388, 453};
static constexpr std::array<Class, 9> classesByButton = {CLASS_KNIGHT, CLASS_PALADIN, CLASS_RANGER, CLASS_CLERIC, CLASS_DRUID,
                                                         CLASS_SORCERER, CLASS_ARCHER, CLASS_MONK, CLASS_THIEF};
static constexpr std::array<Attribute, 7> statsInRows = {ATTRIBUTE_MIGHT, ATTRIBUTE_INTELLIGENCE, ATTRIBUTE_PERSONALITY, ATTRIBUTE_ENDURANCE,
                                                         ATTRIBUTE_ACCURACY, ATTRIBUTE_SPEED, ATTRIBUTE_LUCK};

bool PartyCreationUI_LoopInternal();

bool PlayerCreation_Choose4Skills() {
    for (const auto& character : pParty->pCharacters) {
        int skills_count = 0;
        for (Skill i : allVisibleSkills())
            if (character.pActiveSkills[i])
                ++skills_count;

        if (skills_count != 4) return false;
    }

    return true;
}

/**
 * @param characterIndex                Index of the character.
 * @return                              Where the character's name goes on the screen.
 */
static Pointi namePosition(int characterIndex) {
    return {18 + 159 * characterIndex, 124};
}

void CreateParty_EventLoop() {
    gui()->runTimers();
}

bool PartyCreationUI_Loop() {
    pAudioPlayer->MusicStop();
    gameTimer->setPaused(true);

    // This call is here b/c otherwise Character::timeToRecovery will be overwritten in the main loop from the
    // turn-based queue if we're currently in turn-based combat.
    pTurnEngine->End(false);

    pParty->Reset();
    pParty->createDefaultParty();

    pNPCStats->pNPCData = pNPCStats->pOriginalNPCData;
    pNPCStats->pGroups = pNPCStats->pOriginalGroups;
    pNPCStats->pNPCData[3].flags |= NPC_HIRED; // Lady Margaret.

    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_PartyCreation>();
    return !PartyCreationUI_LoopInternal();
}

//----- (0049695A) --------------------------------------------------------
GUIWindow_PartyCreation::GUIWindow_PartyCreation() :
    GUIWindow(WINDOW_PARTY_CREATION, {0, 0}, render->GetRenderDimensions()) {
    showAsRootPage();
    takeEscape();
    current_screen_type = SCREEN_PARTY_CREATION;

    _backgroundImage = assets->getIcon("makeme.pcx");
    static constexpr std::array<std::string_view, 9> classIconNames = {"IC_KNIGHT", "IC_THIEF", "IC_MONK", "IC_PALAD", "IC_ARCH",
                                                                      "IC_RANGER", "IC_CLER", "IC_DRUID", "IC_SORC"};
    for (int i = 0; i < 9; ++i)
        _classIcons[i] = assets->getIcon(classIconNames[i]);
    for (int i = 0; i < 22; ++i)
        _portraits[i] = assets->getIcon(fmt::format("{}01", pPlayerPortraitsNames[i]));
    for (int i = 0; i < 19; ++i) {
        _arrowlFrames[i] = assets->getIcon(fmt::format("arrowl{}", i + 1));
        _arrowrFrames[i] = assets->getIcon(fmt::format("arrowr{}", i + 1));
    }
    _titleFont = GUIFont::LoadFont("cchar.fnt");

    GUIFont *font = assets->pFontCreate.get();
    int row = font->GetHeight() - 2;

    // The screen in the middle of the window.
    page()->grid()->centerMiddleCell();
    _background.setImage(_backgroundImage);
    _screen.setFixedSize(LEGACY_UI_SIZE);
    page()->addChild(&_background, 1, 1);
    page()->addChild(&_sky, 1, 1);
    page()->addChild(&_screen, 1, 1);

    _top.setImage(assets->getIcon("MAKETOP"));
    _screen.addChild(&_top, {0, 0});
    _title.setFont(_titleFont.get());
    _title.setColor(colorTable.White);
    _title.setFixedWidth(640);
    _title.setAlignment(LABEL_ALIGN_CENTER);
    _title.setText(std::string(localization->str(LSTR_C_R_E_A_T_E_P_A_R_T_Y)));
    _screen.addChild(&_title, {1, 0});

    auto label = [&](Label *label, Color color, int width, LabelAlignment alignment, Pointi position) {
        label->setFont(font);
        label->setColor(color);
        if (width > 0)
            label->setFixedWidth(width);
        label->setAlignment(alignment);
        _screen.addChild(label, position);
    };

    for (int i = 0; i < 4; ++i)
        _screen.addChild(&_columns[i].portrait, {17 + 159 * i, 35});
    _frame.setImage(assets->getIcon("aframe1"));
    _screen.addChild(&_frame, {frameX[0], 29});
    _screen.addChild(&_arrowLeft, {0, 0});
    _screen.addChild(&_arrowRight, {0, 0});

    std::string skillsHeader(localization->str(LSTR_SKILLS));
    for (char &c : skillsHeader)
        c = toupper(c); // TODO(captainurist): #unicode this won't work with a Russian localization.
    for (int i = 0; i < 4; ++i) {
        Column &column = _columns[i];
        _screen.addChild(&column.classIcon, {95 + 159 * i, 50});
        label(&column.className, colorTable.White, 0, LABEL_ALIGN_LEFT, {91 + 159 * i, 100});
        label(&column.race, colorTable.White, 0, LABEL_ALIGN_LEFT, {90 + 159 * i, row + 12});
        label(&column.name, colorTable.White, 130, LABEL_ALIGN_LEFT, namePosition(i));
        column.name.setTruncated(true);
        label(&column.skillsHeader, colorTable.Tacha, 150, LABEL_ALIGN_CENTER, {8 + 158 * i, 291});
        column.skillsHeader.setText(skillsHeader);
        for (int k = 0; k < 7; ++k) {
            label(&column.statNames[k], colorTable.White, 0, LABEL_ALIGN_LEFT, {32 + 158 * i, 169 + k * row});
            column.statNames[k].setText(std::string(localization->attributeName(statsInRows[k])));
            label(&column.statValues[k], colorTable.White, 40, LABEL_ALIGN_RIGHT, {98 + 158 * i, 169 + k * row});
        }
        for (int k = 0; k < 4; ++k)
            label(&column.skills[k], colorTable.White, 150, LABEL_ALIGN_CENTER, {8 + 158 * i, 311 + k * row});
    }

    label(&_availableSkillsHeader, colorTable.Tacha, AVAILABLE_SKILLS_BOX.w, LABEL_ALIGN_CENTER, {AVAILABLE_SKILLS_BOX.x, 395});
    _availableSkillsHeader.setText(std::string(localization->str(LSTR_AVAILABLE_SKILLS)));
    for (int k = 0; k < 9; ++k) {
        Recti cell = availableSkillCell(k, row);
        label(&_availableSkills[k], colorTable.White, cell.w, LABEL_ALIGN_CENTER, cell.topLeft());
    }

    std::string classHeader(localization->str(LSTR_CLASS));
    for (char &c : classHeader)
        c = toupper(c); // TODO(captainurist): #unicode this won't work for Russian localization.
    label(&_classHeader, colorTable.Tacha, 193, LABEL_ALIGN_CENTER, {324, 395});
    _classHeader.setText(classHeader);
    for (int k = 0; k < 9; ++k) {
        label(&_classNames[k], colorTable.White, 65, LABEL_ALIGN_CENTER, {classX[k / 3], 417 + row * (k % 3)});
        _classNames[k].setText(std::string(localization->className(classesByButton[k])));
    }

    label(&_bonusHeader, colorTable.Tacha, 70, LABEL_ALIGN_CENTER, {543, 394}); // Between the minus and plus buttons.
    _bonusHeader.setText(std::string(localization->str(LSTR_BONUS_1)));
    label(&_bonus, colorTable.White, 70, LABEL_ALIGN_CENTER, {543, 410});

    // Buttons, the ones vanilla checks first on top: the columns under the rest. A stat is over its column, and a click
    // on it does what the column's does.
    static constexpr std::array<InputAction, 4> selectActions = {INPUT_ACTION_SELECT_CHAR_1, INPUT_ACTION_SELECT_CHAR_2,
                                                                 INPUT_ACTION_SELECT_CHAR_3, INPUT_ACTION_SELECT_CHAR_4};
    for (int i = 0; i < 4; ++i) {
        Button &select = _columns[i].select;
        select.setId(fmt::format("PartyCreation_Character_{}", i));
        select.clicked().connect(this, [this, i] { selectCharacter(i); });
        select.setActions({selectActions[i]});
        select.setFixedSize({153, 365});
        _screen.addChild(&select, {selectX[i], 21});
    }
    _stats.setFixedSize(LEGACY_UI_SIZE);
    _stats.setCount(4 * 7);
    _stats.setColumnRows(7);
    _stats.setEnterActivates(false); // It's the key of the OK button.
    _screen.addChild(&_stats, {0, 0});
    _stats.setFocus();
    int overlap = std::max(0, 21 - row); // Vanilla's stats cover 21 rows, as a button includes its bottom row, and are a row of text apart. The stat above takes the rows they share.
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 7; ++k) {
            ListItemButton &button = _columns[i].stats[k];
            int shared = k == 0 ? 0 : overlap;
            button.setId(fmt::format("PartyCreation_Stat{}_{}", k, i));
            button.clicked().connect(this, [this, i] { selectCharacter(i); });
            button.setFixedSize({120, 20 - shared});
            _stats.addChild(&button, {23 + 158 * i, 169 + k * row + shared});
            _stats.setItemButton(7 * i + k, &button);
        }
    }
    std::shared_ptr<GraphicsImage> left = assets->getIcon("presleft");
    std::shared_ptr<GraphicsImage> right = assets->getIcon("presrigh");
    for (int i = 0; i < 4; ++i) {
        Column &column = _columns[i];
        column.nameButton.setId(fmt::format("PartyCreation_Name_{}", i));
        column.nameButton.clicked().connect(this, [this, i] { editName(i); });
        column.nameButton.setFixedSize({145, 25});
        _screen.addChild(&column.nameButton, {8 + 158 * i, 120});
        for (auto [button, id, image, x, y] : {std::tuple(&column.faceLeft, "FaceLeft", left, faceLeftX[i], 32),
                                               std::tuple(&column.faceRight, "FaceRight", right, faceRightX[i], 32),
                                               std::tuple(&column.voiceLeft, "VoiceLeft", left, faceLeftX[i], 103),
                                               std::tuple(&column.voiceRight, "VoiceRight", right, faceRightX[i], 103)}) {
            button->setId(fmt::format("PartyCreation_{}_{}", id, i));
            button->setFixedSize({11, 13});
            button->setPressedImage(image);
            _screen.addChild(button, {x, y});
        }
        column.faceLeft.clicked().connect(this, [this, i] { stepFace(i, -1); });
        column.faceRight.clicked().connect(this, [this, i] { stepFace(i, 1); });
        column.voiceLeft.clicked().connect(this, [this, i] { stepVoice(i, -1); });
        column.voiceRight.clicked().connect(this, [this, i] { stepVoice(i, 1); });
        for (int k = 0; k < 4; ++k) {
            Button &button = column.skillButtons[k];
            if (k >= 2) {
                button.setId(fmt::format("PartyCreation_RemoveSkill{}_{}", k + 1, i));
                button.clicked().connect(this, [this, i, k] { removeSkill(i, k); });
            }
            button.setFixedSize({150, row});
            _screen.addChild(&button, {8 + 158 * i, 311 + k * row}); // On the skill's text.
        }
    }
    for (int k = 0; k < 9; ++k) {
        _classButtons[k].setId(fmt::format("PartyCreation_Class{}", k));
        _classButtons[k].clicked().connect(this, [this, classType = classesByButton[k]] { changeClass(classType); });
        _classButtons[k].setFixedSize({65, row});
        _screen.addChild(&_classButtons[k], {classX[k / 3], 417 + row * (k % 3)});
    }
    for (int k = 0; k < 9; ++k) {
        Recti cell = availableSkillCell(k, row);
        _availableSkillButtons[k].setId(fmt::format("PartyCreation_AvailableSkill{}", k));
        _availableSkillButtons[k].clicked().connect(this, [this, k] { chooseAvailableSkill(k); });
        _availableSkillButtons[k].setFixedSize(cell.size());
        _screen.addChild(&_availableSkillButtons[k], cell.topLeft());
    }
    struct Spec {
        Button *button;
        std::string_view id;
        Pointi position;
        Sizei size;
        InputAction action;
        std::string_view image;
    };
    for (const Spec &spec : {Spec{&_ok, "PartyCreation_OK", {580, 431}, {51, 39}, INPUT_ACTION_PARTY_CREATION_DONE, "BUTTMAKE"},
                             Spec{&_clear, "PartyCreation_Clear", {527, 431}, {51, 39}, INPUT_ACTION_PARTY_CREATION_CLEAR, "BUTTMAKE2"},
                             Spec{&_minus, "PartyCreation_Minus", {523, 393}, {20, 35}, INPUT_ACTION_PARTY_CREATION_DEC, "buttminu"},
                             Spec{&_plus, "PartyCreation_Plus", {613, 393}, {20, 35}, INPUT_ACTION_PARTY_CREATION_INC, "buttplus"}}) {
        spec.button->setId(std::string(spec.id));
        spec.button->setActions({spec.action});
        spec.button->setFixedSize(spec.size);
        spec.button->setPressedImage(assets->getIcon(spec.image));
        _screen.addChild(spec.button, spec.position);
    }
    for (Button *button : {&_minus, &_plus})
        button->setRepeat(true);
    _ok.clicked().connect(this, &GUIWindow_PartyCreation::tryAcceptParty);
    _clear.clicked().connect(this, &GUIWindow_PartyCreation::resetParty);
    _minus.clicked().connect(this, &GUIWindow_PartyCreation::decreaseAttribute);
    _plus.clicked().connect(this, &GUIWindow_PartyCreation::increaseAttribute);

    _nameEdit.setId("PartyCreation_Name");
    _nameEdit.setFont(font);
    _nameEdit.setFixedWidth(130);
    _nameEdit.setMaxLength(15);
    _nameEdit.setVisible(false);
    _nameEdit.accepted().connect(this, &GUIWindow_PartyCreation::acceptName);
    _nameEdit.cancelled().connect(this, [this] { _nameEdit.setVisible(false); });
    _screen.addChild(&_nameEdit, {0, 0});

    _screen.addChild(&_error, {170, 140});
    updateWidgets();
}

GUIWindow_PartyCreation::~GUIWindow_PartyCreation() {
    _background.setImage(nullptr); // The assets manager keeps an image someone else holds.
    assets->evict(std::move(_backgroundImage));
}

void GUIWindow_PartyCreation::setSelectedCharacter(int characterIndex) {
    _stats.setCurrentIndex(7 * characterIndex + selectedRow());
}

Attribute GUIWindow_PartyCreation::selectedAttribute() const {
    return statsInRows[selectedRow()];
}

//----- (00495B39) --------------------------------------------------------
void GUIWindow_PartyCreation::updateWidgets() {
    Character &selected = pParty->pCharacters[selectedCharacter()];

    _screen.moveChild(&_frame, {frameX[selectedCharacter()], 29});
    Pointi statPosition = {23 + 158 * selectedCharacter(), 169 + (assets->pFontCreate->GetHeight() - 2) * selectedRow()};
    // Cycle the arrows backwards.
    int frame = _arrowlFrames.size() - 1 - (animTimer->time().realtimeMilliseconds() % ARROW_SPIN_PERIOD_MS) / (ARROW_SPIN_PERIOD_MS / _arrowlFrames.size());
    _arrowLeft.setImage(_arrowrFrames[frame]); // Vanilla draws arrowr left of the stat and arrowl right of it.
    _arrowRight.setImage(_arrowlFrames[frame]);
    _screen.moveChild(&_arrowLeft, statPosition - Pointi(12, 0));
    _screen.moveChild(&_arrowRight, statPosition + Pointi(120 - 4, 0));

    for (int i = 0; i < 4; ++i)
        updateColumn(i);

    for (int k = 0; k < 9; ++k)
        _classNames[k].setColor(selected.classType == classesByButton[k] ? colorTable.Aqua : colorTable.White);

    for (int k = 0; k < 9; ++k) {
        Skill skill = selected.GetSkillIdxByOrder(k + 4);
        std::string text(localization->skillName(skill));
        // Trim skills that are too long.
        if (text.size() > 13)
            text.resize(12);
        if (text == "Body Building")
            text = "Body Build";
        if (text.starts_with(' '))
            text.clear();
        _availableSkills[k].setText(text);
        _availableSkills[k].setColor(selected.pActiveSkills[skill] ? colorTable.Aqua : colorTable.White);
    }

    int bonus = CharacterCreation_GetUnspentAttributePointCount();
    _bonus.setText(std::to_string(bonus));

    _error.setVisible(_errorExpireTime > animTimer->time());
    if (_error.isVisible()) {
        _error.setText(std::string(bonus < 0 ? localization->str(LSTR_YOU_CANT_SPEND_MORE_THAN_50_POINTS)
                                             : localization->str(LSTR_CREATE_PARTY_CANNOT_BE_COMPLETED_UNLESS)), 300);
    }
}

void GUIWindow_PartyCreation::escape() {
    if (!(engineFlags & ENGINE_ESCAPE_ENABLED))
        return;
    cancel();
}

void GUIWindow_PartyCreation::acceptName() {
    if (_nameEdit.text().find_first_not_of(' ') != std::string::npos)
        pParty->pCharacters[_nameEditCharacter].name = _nameEdit.text();
    _nameEdit.setVisible(false);
}

std::pair<std::string, std::string> GUIWindow_PartyCreation::popupAt(Pointi point) const {
    auto isAt = [&](const Button &button) { return button.isVisible() && button.hitRect().contains(point); };

    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 4; ++k) {
            if (!isAt(_columns[i].skillButtons[k]))
                continue;
            Skill skill = pParty->pCharacters[i].GetSkillIdxByOrder(k);
            if (skill == SKILL_INVALID)
                return {};
            return {localization->skillName(skill), CharacterUI_GetSkillDescText(i, skill)};
        }
        for (int k = 0; k < 7; ++k)
            if (isAt(_columns[i].stats[k]))
                return {localization->attributeName(statsInRows[k]), localization->attributeDescription(statsInRows[k])};
    }
    for (int k = 0; k < 9; ++k)
        if (isAt(_classButtons[k]))
            return {localization->expand(localization->className(classesByButton[k])), localization->classDescription(classesByButton[k])};
    Character &selected = pParty->pCharacters[selectedCharacter()];
    for (int k = 0; k < 9; ++k) {
        if (isAt(_availableSkillButtons[k])) {
            Skill skill = selected.GetSkillIdxByOrder(k + 4);
            return {localization->skillName(skill), localization->skillDescription(skill)};
        }
    }
    for (auto [button, title, text] : {std::tuple(&_ok, LSTR_OK_BUTTON, LSTR_CLICK_HERE_TO_ACCEPT_THIS_PARTY_AND),
                                       std::tuple(&_clear, LSTR_CLEAR_BUTTON, LSTR_CLEARS_ALL_PARTY_STATS_AND_SKILLS),
                                       std::tuple(&_minus, LSTR_SUBTRACT, LSTR_SUBTRACTS_A_POINT_FROM_THE_HIGHLIGHTED),
                                       std::tuple(&_plus, LSTR_ADD, LSTR_ADDS_A_POINT_FROM_THE_HIGHLIGHTED_SKILL)})
        if (isAt(*button))
            return {localization->str(title), localization->str(text)};
    for (int i = 0; i < 4; ++i) // A column's button is under its stats and skills.
        if (isAt(_columns[i].select))
            return {pParty->pCharacters[i].name, localization->classDescription(pParty->pCharacters[i].classType)};
    return {};
}

void GUIWindow_PartyCreation::updateColumn(int i) {
    Column &column = _columns[i];
    Character &character = pParty->pCharacters[i];
    column.portrait.setImage(_portraits[character.uCurrentFace]);
    column.classIcon.setImage(_classIcons[std::to_underlying(character.classType) / 4]);
    column.className.setText(localization->expand(localization->className(character.classType)));
    column.race.setText(character.GetRaceName());

    column.name.setText(character.name);
    column.name.setVisible(!_nameEdit.isVisible() || _nameEditCharacter != i);

    for (int k = 0; k < 7; ++k) {
        Color color = character.GetStatColor(statsInRows[k]);
        column.statNames[k].setColor(color);
        column.statValues[k].setColor(color);
        column.statValues[k].setText(std::to_string(character.GetActualStat(statsInRows[k])));
    }

    for (int k = 0; k < 4; ++k) {
        Skill skill = character.GetSkillIdxByOrder(k);
        column.skills[k].setText(std::string(localization->skillName(skill)));
        Color color = colorTable.White;
        if (k >= 2)
            color = skill == SKILL_INVALID ? colorTable.Aqua : colorTable.Green;
        column.skills[k].setColor(color);
    }
}

bool GUIWindow_PartyCreation::StatList::keyPressEvent(const PlatformKeyEvent *event) {
    int column = currentIndex() / columnRows();
    if (!ListPanel::keyPressEvent(event))
        return false;
    if (currentIndex() / columnRows() != column)
        pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
    return true;
}

void GUIWindow_PartyCreation::selectCharacter(int characterIndex) {
    setSelectedCharacter(characterIndex);
    pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
}

void GUIWindow_PartyCreation::stepFace(int characterIndex, int step) {
    Character &character = pParty->pCharacters[characterIndex];
    character.uCurrentFace = (character.uCurrentFace + 20 + step) % 20;
    character.uVoiceID = character.uCurrentFace;
    character.SetInitialStats();
    character.SetSexByVoice();
    character.RandomizeName();
    selectCharacter(characterIndex);
    pAudioPlayer->stopVoiceSounds();
    character.playReaction(SPEECH_PICK_ME);
}

void GUIWindow_PartyCreation::stepVoice(int characterIndex, int step) {
    Character &character = pParty->pCharacters[characterIndex];
    Sex sex = character.GetSexByVoice();
    do {
        character.uVoiceID = (character.uVoiceID + 20 + step) % 20;
    } while (character.GetSexByVoice() != sex);
    pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
    pAudioPlayer->stopVoiceSounds();
    character.playReaction(SPEECH_PICK_ME);
}

void GUIWindow_PartyCreation::increaseAttribute() {
    pParty->pCharacters[selectedCharacter()].IncreaseAttribute(selectedAttribute());
    pAudioPlayer->playUISound(SOUND_ClickMinus); // Vanilla MM7 plays the minus click for the plus button.
}

void GUIWindow_PartyCreation::decreaseAttribute() {
    pParty->pCharacters[selectedCharacter()].DecreaseAttribute(selectedAttribute());
    pAudioPlayer->playUISound(SOUND_ClickPlus); // Vanilla MM7 plays the plus click for the minus button.
}

void GUIWindow_PartyCreation::chooseAvailableSkill(int index) {
    Character &character = pParty->pCharacters[selectedCharacter()];
    if (character.GetSkillIdxByOrder(3) == SKILL_INVALID) // The character has a skill left to choose.
        character.pActiveSkills[character.GetSkillIdxByOrder(index + 4)] = CombinedSkillValue::novice();
    pAudioPlayer->playUISound(SOUND_ClickSkill);
}

void GUIWindow_PartyCreation::changeClass(Class classType) {
    pParty->pCharacters[selectedCharacter()].ChangeClass(classType);
    pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
}

void GUIWindow_PartyCreation::tryAcceptParty() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    if (CharacterCreation_GetUnspentAttributePointCount() || !PlayerCreation_Choose4Skills()) {
        _errorExpireTime = animTimer->time() + Duration::fromRealtimeSeconds(4);
    } else {
        accept();
    }
}

void GUIWindow_PartyCreation::resetParty() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    pParty->Reset();
}

void GUIWindow_PartyCreation::removeSkill(int characterIndex, int order) {
    assert(order == 2 || order == 3);
    setSelectedCharacter(characterIndex);
    Character &character = pParty->pCharacters[characterIndex];
    if (character.GetSkillIdxByOrder(order) != SKILL_INVALID)
        character.pActiveSkills[character.GetSkillIdxByOrder(order)] = CombinedSkillValue::none();
}

void GUIWindow_PartyCreation::editName(int characterIndex) {
    pAudioPlayer->playUISound(SOUND_ClickSkill);
    _nameEditCharacter = characterIndex;
    _nameEdit.setText("");
    _screen.moveChild(&_nameEdit, namePosition(characterIndex));
    _nameEdit.setVisible(true);
    _nameEdit.setFocus();
}

//----- (00497526) --------------------------------------------------------
bool PartyCreationUI_LoopInternal() {
    Item item;
    bool party_not_creation_flag;

    party_not_creation_flag = false;

    auto *window = static_cast<GUIWindow_PartyCreation *>(pGUIWindow_CurrentMenu.get());
    SetCurrentMenuID(MENU_CREATEPARTY);
    while (GetCurrentMenuID() == MENU_CREATEPARTY) {
        MessageLoopWithWait();

        animTimer->tick(); // This one is used for animations.

        // PlayerCreationUI_Draw();
        // MainMenu_EventLoop();
        CreateParty_EventLoop();
        presentFrame(drawBlackBackground);
        if (window->isCancelled()) {
            party_not_creation_flag = true;
            SetCurrentMenuID(MENU_MAIN);
            continue;
        }
        if (window->isAccepted()) {
            SetCurrentMenuID(MENU_NEWGAME);
            continue;
        }
    }

    pGUIWindow_CurrentMenu = nullptr;

    item.Reset();
    for (unsigned i = 0; i < 4; ++i) {
        if (pParty->pCharacters[i].classType == CLASS_KNIGHT)
            pParty->pCharacters[i].sResMagicBase = 10;
        // TODO(pskelton): why just CHARACTER_BUFF_RESIST_WATER?
        pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_RESIST_WATER].Reset();
        for (MagicSchool page : allMagicSchools()) {
            if (pParty->pCharacters[i].pActiveSkills[skillForMagicSchool(page)]) {
                pParty->pCharacters[i].lastOpenedSpellbookPage = page;
                break;
            }
        }
        pItemTable->generateItem(ITEM_TREASURE_LEVEL_2, RANDOM_ITEM_RING, &item);
        pParty->pCharacters[i].inventory.add(item);

        pParty->pCharacters[i].health = pParty->pCharacters[i].GetMaxHealth();
        pParty->pCharacters[i].mana = pParty->pCharacters[i].GetMaxMana();
        for (Skill j : allSkills()) {
            if (!pParty->pCharacters[i].pActiveSkills[j]) continue;

            switch (j) {
            case SKILL_STAFF:
                pParty->pCharacters[i].inventory.add(Item(ITEM_STAFF));
                break;
            case SKILL_SWORD:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CRUDE_LONGSWORD));
                break;
            case SKILL_DAGGER:
                pParty->pCharacters[i].inventory.add(Item(ITEM_DAGGER));
                break;
            case SKILL_AXE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CRUDE_AXE));
                break;
            case SKILL_SPEAR:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CRUDE_SPEAR));
                break;
            case SKILL_BOW:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CROSSBOW));
                break;
            case SKILL_MACE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_MACE));
                break;
            case SKILL_BLASTER:
                MM_ERROR("No blasters at startup :p");
                break;
            case SKILL_SHIELD:
                pParty->pCharacters[i].inventory.add(Item(ITEM_WOODEN_BUCKLER));
                break;
            case SKILL_LEATHER:
                pParty->pCharacters[i].inventory.add(Item(ITEM_LEATHER_ARMOR));
                break;
            case SKILL_CHAIN:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CHAIN_MAIL));
                break;
            case SKILL_PLATE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_PLATE_ARMOR));
                break;
            case SKILL_FIRE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_FIRE_BOLT));
                pParty->pCharacters[i].bHaveSpell[SPELL_FIRE_TORCH_LIGHT] = true;
                break;
            case SKILL_AIR:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_FEATHER_FALL));
                pParty->pCharacters[i].bHaveSpell[SPELL_AIR_WIZARD_EYE] = true;
                break;
            case SKILL_WATER:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_POISON_SPRAY));
                pParty->pCharacters[i].bHaveSpell[SPELL_WATER_AWAKEN] = true;
                break;
            case SKILL_EARTH:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_SLOW));
                pParty->pCharacters[i].bHaveSpell[SPELL_EARTH_STUN] = true;
                break;
            case SKILL_SPIRIT:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_BLESS));
                pParty->pCharacters[i].bHaveSpell[SPELL_SPIRIT_DETECT_LIFE] = true;
                break;
            case SKILL_MIND:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_MIND_BLAST));
                pParty->pCharacters[i].bHaveSpell[SPELL_MIND_REMOVE_FEAR] = true;
                break;
            case SKILL_BODY:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_HEAL));
                pParty->pCharacters[i].bHaveSpell[SPELL_BODY_CURE_WEAKNESS] = true;
                break;
            case SKILL_LIGHT:
            case SKILL_DARK:
                MM_ERROR("No light/dark magic at startup");
                break;
            case SKILL_DIPLOMACY:
                MM_ERROR("No diplomacy in mm7 (yet)");
                break;
            case SKILL_ITEM_ID:
            case SKILL_REPAIR:
            case SKILL_MEDITATION:
            case SKILL_PERCEPTION:
            case SKILL_TRAP_DISARM:
            case SKILL_LEARNING:
                pParty->pCharacters[i].inventory.add(Item(ITEM_POTION_BOTTLE));
                pParty->pCharacters[i].inventory.add(Item(grng->randomSample(allLevel1Reagents())));
                break;
            case SKILL_DODGE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_LEATHER_BOOTS));
                break;
            case SKILL_UNARMED:
                pParty->pCharacters[i].inventory.add(Item(ITEM_GAUNTLETS));
                break;
            case SKILL_CLUB:
                // pParty->pCharacters[i].inventory.add(Item(ITEM_CLUB));
                break;
            default:
                break;
            }

            for (InventoryEntry entry : pParty->pCharacters[i].inventory.entries())
                entry->SetIdentified();
        }
    }

    pAudioPlayer->stopSounds();
    return party_not_creation_flag;
}
