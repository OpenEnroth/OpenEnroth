#include "GUI/UI/UIPartyCreation.h"

#include <array>
#include <cassert>
#include <memory>
#include <optional>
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
#include "GUI/UI/Popups/SkillPopup.h"
#include "GUI/UI/Popups/TextPopup.h"

#include "Media/Audio/AudioPlayer.h"

#include "Io/InputEnums.h"

#include "Library/Logger/Logger.h"
#include "Library/Color/ColorTable.h"
#include "Library/Geometry/Size.h"
#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"

static const int ARROW_SPIN_PERIOD_MS = 475;

static constexpr std::array<int, 4> faceLeftX = {10, 169, 327, 486}; // Left edges of the arrows to the previous face and voice.
static constexpr std::array<int, 4> faceRightX = {74, 233, 391, 549}; // Of the arrows to the next ones.
static constexpr std::array<int, 4> selectX = {5, 163, 321, 479}; // Of the button that selects the character.
static constexpr std::array<int, 4> frameX = {12, 171, 329, 488}; // Of the frame around the selected portrait.
static constexpr std::array<Class, 9> classesByButton = {CLASS_KNIGHT, CLASS_PALADIN, CLASS_RANGER, CLASS_CLERIC, CLASS_DRUID,
                                                         CLASS_SORCERER, CLASS_ARCHER, CLASS_MONK, CLASS_THIEF};
static constexpr std::array<Attribute, 7> statsInRows = {ATTRIBUTE_MIGHT, ATTRIBUTE_INTELLIGENCE, ATTRIBUTE_PERSONALITY, ATTRIBUTE_ENDURANCE,
                                                         ATTRIBUTE_ACCURACY, ATTRIBUTE_SPEED, ATTRIBUTE_LUCK};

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

//----- (0049695A) --------------------------------------------------------
PartyCreationScreen::PartyCreationScreen() {
    showAsRootPage();
    takeEscape();
    setScreenType(SCREEN_PARTY_CREATION);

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

    page()->grid()->centerMiddleCell();
    _background.setImage(_backgroundImage);
    _canvas.setFixedSize(LEGACY_SCREEN_SIZE);
    page()->addChild(&_background, 1, 1);
    page()->addChild(&_sky, 1, 1);
    page()->addChild(&_canvas, 1, 1);

    _top.setImage(assets->getIcon("MAKETOP"));
    _canvas.addChild(&_top, {0, 0});
    _title.setFont(_titleFont.get());
    _title.setColor(colorTable.White);
    _title.setFixedWidth(640);
    _title.setAlignment(LABEL_ALIGN_CENTER);
    _title.setText(std::string(localization->str(LSTR_C_R_E_A_T_E_P_A_R_T_Y)));
    _canvas.addChild(&_title, {0, 0});

    auto label = [&](Label *label, Color color, int width, LabelAlignment alignment, Pointi position) {
        label->setFont(font);
        label->setColor(color);
        if (width > 0)
            label->setFixedWidth(width);
        label->setAlignment(alignment);
        _canvas.addChild(label, position);
    };

    for (int i = 0; i < 4; ++i)
        _canvas.addChild(&_columns[i].portrait, {17 + 159 * i, 35});
    _frame.setImage(assets->getIcon("aframe1"));
    _canvas.addChild(&_frame, {frameX[0], 29});
    _canvas.addChild(&_arrowLeft, {0, 0});
    _canvas.addChild(&_arrowRight, {0, 0});

    std::string skillsHeader(localization->str(LSTR_SKILLS));
    for (char &c : skillsHeader)
        c = toupper(c); // TODO(captainurist): #unicode this won't work with a Russian localization.
    for (int i = 0; i < 4; ++i) {
        Column &column = _columns[i];
        _canvas.addChild(&column.classIcon, {95 + 159 * i, 50});
        label(&column.className, colorTable.White, 67, LABEL_ALIGN_CENTER, {89 + 159 * i, 100}); // In the stone box beside the portrait.
        label(&column.race, colorTable.White, 67, LABEL_ALIGN_CENTER, {89 + 159 * i, row + 12});
        label(&column.name, colorTable.White, 130, LABEL_ALIGN_LEFT, namePosition(i));
        column.name.setTruncated(true);
    }

    // The columns go under the other controls. A click on a stat also does what a click on its column does.
    static constexpr std::array<InputAction, 4> selectActions = {INPUT_ACTION_SELECT_CHAR_1, INPUT_ACTION_SELECT_CHAR_2,
                                                                 INPUT_ACTION_SELECT_CHAR_3, INPUT_ACTION_SELECT_CHAR_4};
    for (int i = 0; i < 4; ++i) {
        Button &select = _columns[i].select;
        select.setId(fmt::format("PartyCreation_Character{}", i));
        select.clicked().connect(this, [this, i] { selectCharacter(i); });
        select.setActions({selectActions[i]});
        select.setFixedSize({153, 365});
        _canvas.addChild(&select, {selectX[i], 21});
    }

    auto cell = [&](GridWidget *container, Label *label, Color color, LabelAlignment alignment, int row, int column, int columnSpan = 1) {
        label->setFont(font);
        label->setLineSpacing(2);
        label->setStacked(true);
        label->setColor(color);
        label->setAlignment(alignment);
        label->setTruncated(true);
        container->addChild(label, row, column, 1, columnSpan);
    };
    auto table = [&](GridWidget *container, const Recti &rect, int columns, int headerHeight) {
        container->setBackgroundTransparentForMouseEvents(true);
        container->setFixedWidth(rect.w);
        container->grid()->setRow(0, {.minSize = headerHeight});
        for (int column = 0; column < columns; ++column)
            container->grid()->setColumn(column, {.stretch = 1});
        _canvas.addChild(container, rect.topLeft());
    };
    table(&_skillsTable, {8, 291, 4 * 150 + 3 * 8, 0}, 4, 20);
    _skillsTable.grid()->setColumnSpacing(8);
    for (int i = 0; i < 4; ++i) {
        cell(&_skillsTable, &_columns[i].skillsHeader, colorTable.Tacha, LABEL_ALIGN_CENTER, 0, i);
        _columns[i].skillsHeader.setText(skillsHeader);
        for (int k = 0; k < 4; ++k)
            cell(&_skillsTable, &_columns[i].skills[k], colorTable.White, LABEL_ALIGN_CENTER, k + 1, i);
    }

    table(&_availableSkillsTable, {8, 395, 307, 0}, 3, 22);
    _availableSkillsTable.grid()->setColumn(2, {.minSize = 108}); // Fits "Body Building".
    cell(&_availableSkillsTable, &_availableSkillsHeader, colorTable.Tacha, LABEL_ALIGN_CENTER, 0, 0, 3);
    _availableSkillsHeader.setText(std::string(localization->str(LSTR_AVAILABLE_SKILLS)));
    for (int k = 0; k < 9; ++k)
        cell(&_availableSkillsTable, &_availableSkills[k], colorTable.White, LABEL_ALIGN_CENTER, k % 3 + 1, k / 3);

    std::string classHeader(localization->str(LSTR_CLASS));
    for (char &c : classHeader)
        c = toupper(c); // TODO(captainurist): #unicode this won't work for Russian localization.
    table(&_classTable, {323, 395, 195, 0}, 3, 22);
    cell(&_classTable, &_classHeader, colorTable.Tacha, LABEL_ALIGN_CENTER, 0, 0, 3);
    _classHeader.setText(classHeader);
    for (int k = 0; k < 9; ++k) {
        cell(&_classTable, &_classNames[k], colorTable.White, LABEL_ALIGN_CENTER, k % 3 + 1, k / 3);
        _classNames[k].setText(std::string(localization->className(classesByButton[k])));
    }

    label(&_bonusHeader, colorTable.Tacha, 70, LABEL_ALIGN_CENTER, {543, 394}); // Between the minus and plus buttons.
    _bonusHeader.setText(std::string(localization->str(LSTR_BONUS_1)));
    label(&_bonus, colorTable.White, 70, LABEL_ALIGN_CENTER, {543, 410});

    // Where two buttons overlap, the one added later takes the click.
    _stats.grid()->setColumnSpacing(158 - 120);
    _stats.setCount(4 * 7);
    _stats.setColumnRows(7);
    _stats.setEnterActivates(false); // It's the key of the OK button.
    _canvas.addChild(&_stats, {23, 169});
    _stats.setFocus();
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 7; ++k) {
            ListEntryButton &button = _columns[i].stats[k];
            button.setId(fmt::format("PartyCreation_Stat{}_{}", k, i));
            button.clicked().connect(this, [this, i] { selectCharacter(i); });
            button.setFixedWidth(120);
            _stats.addChild(&button, k, i);
            _stats.setEntryButton(7 * i + k, &button);
            cell(&_stats, &_columns[i].statNames[k], colorTable.White, LABEL_ALIGN_LEFT, k, i);
            _columns[i].statNames[k].layout()->setMargins({9, 0, 0, 0});
            _columns[i].statNames[k].setText(std::string(localization->attributeName(statsInRows[k])));
            cell(&_stats, &_columns[i].statValues[k], colorTable.White, LABEL_ALIGN_RIGHT, k, i);
            _columns[i].statValues[k].layout()->setMargins({0, 0, 5, 0});
        }
    }
    std::shared_ptr<GraphicsImage> left = assets->getIcon("presleft");
    std::shared_ptr<GraphicsImage> right = assets->getIcon("presrigh");
    for (int i = 0; i < 4; ++i) {
        Column &column = _columns[i];
        column.nameButton.setId(fmt::format("PartyCreation_NameButton{}", i));
        column.nameButton.clicked().connect(this, [this, i] { editName(i); });
        column.nameButton.setFixedSize({145, 25});
        _canvas.addChild(&column.nameButton, {8 + 158 * i, 120});
        for (auto [button, id, image, x, y] : {std::tuple(&column.faceLeft, "FaceLeft", left, faceLeftX[i], 32),
                                               std::tuple(&column.faceRight, "FaceRight", right, faceRightX[i], 32),
                                               std::tuple(&column.voiceLeft, "VoiceLeft", left, faceLeftX[i], 103),
                                               std::tuple(&column.voiceRight, "VoiceRight", right, faceRightX[i], 103)}) {
            button->setId(fmt::format("PartyCreation_{}{}", id, i));
            button->setFixedSize({11, 13});
            button->setPressedImage(image);
            _canvas.addChild(button, {x, y});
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
            _skillsTable.addChild(&button, k + 1, i);
        }
    }
    for (int k = 0; k < 9; ++k) {
        _classButtons[k].setId(fmt::format("PartyCreation_Class{}", k));
        _classButtons[k].clicked().connect(this, [this, classType = classesByButton[k]] { changeClass(classType); });
        _classTable.addChild(&_classButtons[k], k % 3 + 1, k / 3);
    }
    for (int k = 0; k < 9; ++k) {
        _availableSkillButtons[k].setId(fmt::format("PartyCreation_AvailableSkill{}", k));
        _availableSkillButtons[k].clicked().connect(this, [this, k] { chooseAvailableSkill(k); });
        _availableSkillsTable.addChild(&_availableSkillButtons[k], k % 3 + 1, k / 3);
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
        _canvas.addChild(spec.button, spec.position);
    }
    for (Button *button : {&_minus, &_plus})
        button->setRepeat(true);
    _ok.clicked().connect(this, &PartyCreationScreen::tryAcceptParty);
    _clear.clicked().connect(this, &PartyCreationScreen::resetParty);
    _minus.clicked().connect(this, &PartyCreationScreen::decreaseAttribute);
    _plus.clicked().connect(this, &PartyCreationScreen::increaseAttribute);

    _nameEdit.setId("PartyCreation_Name");
    _nameEdit.setFont(font);
    _nameEdit.setFixedWidth(130);
    _nameEdit.setTruncated(true);
    _nameEdit.setMaxLength(15);
    _nameEdit.setVisible(false);
    _nameEdit.accepted().connect(this, &PartyCreationScreen::acceptName);
    _nameEdit.cancelled().connect(this, [this] { _nameEdit.setVisible(false); });
    _canvas.addChild(&_nameEdit, {0, 0});

    _error.setTransparentForMouseEvents(true);
    _canvas.addChild(&_error, {170, 140});
    updateWidgets();
}

PartyCreationScreen::~PartyCreationScreen() {
    _background.setImage(nullptr); // `evict()` only frees an image that nobody else holds.
    assets->evict(std::move(_backgroundImage));
}

void PartyCreationScreen::setSelectedCharacter(int characterIndex) {
    _stats.setCurrentIndex(7 * characterIndex + selectedRow());
}

Attribute PartyCreationScreen::selectedAttribute() const {
    return statsInRows[selectedRow()];
}

//----- (00495B39) --------------------------------------------------------
void PartyCreationScreen::updateWidgets() {
    Character &selected = pParty->pCharacters[selectedCharacter()];

    _canvas.moveChild(&_frame, {frameX[selectedCharacter()], 29});
    Pointi statPosition = {23 + 158 * selectedCharacter(), 169 + (assets->pFontCreate->GetHeight() - 2) * selectedRow()};
    // Cycle the arrows backwards.
    int frame = _arrowlFrames.size() - 1 - (animTimer->time().realtimeMilliseconds() % ARROW_SPIN_PERIOD_MS) / (ARROW_SPIN_PERIOD_MS / _arrowlFrames.size());
    _arrowLeft.setImage(_arrowrFrames[frame]); // Vanilla draws arrowr left of the stat and arrowl right of it.
    _arrowRight.setImage(_arrowlFrames[frame]);
    _canvas.moveChild(&_arrowLeft, statPosition - Pointi(12, 0));
    _canvas.moveChild(&_arrowRight, statPosition + Pointi(120 - 4, 0));

    for (int i = 0; i < 4; ++i)
        updateColumn(i);

    for (int k = 0; k < 9; ++k)
        _classNames[k].setColor(selected.classType == classesByButton[k] ? colorTable.Aqua : colorTable.White);

    for (int k = 0; k < 9; ++k) {
        Skill skill = selected.GetSkillIdxByOrder(k + 4);
        std::string text(localization->skillName(skill));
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

void PartyCreationScreen::escape() {
    _cancelled.emit();
}

void PartyCreationScreen::acceptName() {
    if (_nameEdit.text().find_first_not_of(' ') != std::string::npos)
        pParty->pCharacters[_nameEditCharacter].name = _nameEdit.text();
    _nameEdit.setVisible(false);
}

std::optional<PopupSubject> PartyCreationScreen::popupSubjectAt(Pointi point) {
    auto isAt = [&](const Button &button) { return button.isVisible() && button.rect().contains(point); };

    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 4; ++k) {
            if (!isAt(_columns[i].skillButtons[k]))
                continue;
            Skill skill = pParty->pCharacters[i].GetSkillIdxByOrder(k);
            return skill != SKILL_INVALID ? std::optional(skillSubject(i, skill)) : std::nullopt;
        }
        for (int k = 0; k < 7; ++k)
            if (isAt(_columns[i].stats[k]))
                return textSubject(localization->attributeName(statsInRows[k]), localization->attributeDescription(statsInRows[k]));
    }
    for (int k = 0; k < 9; ++k)
        if (isAt(_classButtons[k]))
            return textSubject(localization->expand(localization->className(classesByButton[k])), localization->classDescription(classesByButton[k]));
    for (int k = 0; k < 9; ++k) {
        if (!isAt(_availableSkillButtons[k]))
            continue;
        Skill skill = pParty->pCharacters[selectedCharacter()].GetSkillIdxByOrder(k + 4);
        if (skill == SKILL_INVALID)
            return std::nullopt;
        return textSubject(localization->skillName(skill), localization->skillDescription(skill));
    }
    for (auto [button, title, text] : {std::tuple(&_ok, LSTR_OK_BUTTON, LSTR_CLICK_HERE_TO_ACCEPT_THIS_PARTY_AND),
                                       std::tuple(&_clear, LSTR_CLEAR_BUTTON, LSTR_CLEARS_ALL_PARTY_STATS_AND_SKILLS),
                                       std::tuple(&_minus, LSTR_SUBTRACT, LSTR_SUBTRACTS_A_POINT_FROM_THE_HIGHLIGHTED),
                                       std::tuple(&_plus, LSTR_ADD, LSTR_ADDS_A_POINT_FROM_THE_HIGHLIGHTED_SKILL)})
        if (isAt(*button))
            return textSubject(localization->str(title), localization->str(text));
    for (int i = 0; i < 4; ++i) // A column's button is under its stats and skills.
        if (isAt(_columns[i].select))
            return textSubject(pParty->pCharacters[i].name, localization->classDescription(pParty->pCharacters[i].classType));
    return std::nullopt;
}

void PartyCreationScreen::updateColumn(int i) {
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

bool PartyCreationScreen::StatList::keyPressEvent(const PlatformKeyEvent *event) {
    int column = currentIndex() / columnRows();
    if (!ListWidget::keyPressEvent(event))
        return false;
    if (currentIndex() / columnRows() != column)
        pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
    return true;
}

void PartyCreationScreen::selectCharacter(int characterIndex) {
    setSelectedCharacter(characterIndex);
    pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
}

void PartyCreationScreen::stepFace(int characterIndex, int step) {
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

void PartyCreationScreen::stepVoice(int characterIndex, int step) {
    Character &character = pParty->pCharacters[characterIndex];
    Sex sex = character.GetSexByVoice();
    do {
        character.uVoiceID = (character.uVoiceID + 20 + step) % 20;
    } while (character.GetSexByVoice() != sex);
    pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
    pAudioPlayer->stopVoiceSounds();
    character.playReaction(SPEECH_PICK_ME);
}

void PartyCreationScreen::increaseAttribute() {
    pParty->pCharacters[selectedCharacter()].IncreaseAttribute(selectedAttribute());
    pAudioPlayer->playUISound(SOUND_ClickPlus);
}

void PartyCreationScreen::decreaseAttribute() {
    pParty->pCharacters[selectedCharacter()].DecreaseAttribute(selectedAttribute());
    pAudioPlayer->playUISound(SOUND_ClickMinus);
}

void PartyCreationScreen::chooseAvailableSkill(int index) {
    Character &character = pParty->pCharacters[selectedCharacter()];
    if (character.GetSkillIdxByOrder(3) == SKILL_INVALID) // The character has a skill left to choose.
        character.pActiveSkills[character.GetSkillIdxByOrder(index + 4)] = CombinedSkillValue::novice();
    pAudioPlayer->playUISound(SOUND_ClickSkill);
}

void PartyCreationScreen::changeClass(Class classType) {
    pParty->pCharacters[selectedCharacter()].ChangeClass(classType);
    pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
}

void PartyCreationScreen::tryAcceptParty() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    if (CharacterCreation_GetUnspentAttributePointCount() || !PlayerCreation_Choose4Skills()) {
        _errorExpireTime = animTimer->time() + Duration::fromRealtimeSeconds(4);
    } else {
        _accepted.emit();
    }
}

void PartyCreationScreen::resetParty() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    pParty->Reset();
}

void PartyCreationScreen::removeSkill(int characterIndex, int order) {
    assert(order == 2 || order == 3);
    setSelectedCharacter(characterIndex);
    Character &character = pParty->pCharacters[characterIndex];
    if (character.GetSkillIdxByOrder(order) != SKILL_INVALID)
        character.pActiveSkills[character.GetSkillIdxByOrder(order)] = CombinedSkillValue::none();
}

void PartyCreationScreen::editName(int characterIndex) {
    pAudioPlayer->playUISound(SOUND_ClickSkill);
    _nameEditCharacter = characterIndex;
    _canvas.moveChild(&_nameEdit, namePosition(characterIndex));
    _nameEdit.startEdit("");
}
