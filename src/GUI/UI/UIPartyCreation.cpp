#include <cstdlib>
#include <algorithm>
#include <vector>
#include <tuple>
#include <array>
#include <memory>
#include <string>
#include <utility>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Timer.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIPartyCreation.h"
#include "GUI/Widgets/Picture.h"
#include "GUI/Widgets/CanvasPanel.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Button.h"
#include "GUI/UiPresentation.h"
#include "GUI/UI/ParchmentBox.h"
#include "GUI/UI/ScrollingSky.h"
#include "GUI/UI/UIPopup.h"

#include "Io/Mouse.h"
#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Logger/Logger.h"

static Duration errorMessageExpireTime; // expiration time (anim timer) of error message

static const int ARROW_SPIN_PERIOD_MS = 475;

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

void CreateParty_EventLoop() {
    UIMessageType msg;
    int param, param2;
    while (engine->_messageQueue->popMessage(&msg, &param, &param2)) {
        switch (msg) {
        case UIMSG_Escape:
            if (!(engineFlags & ENGINE_ESCAPE_ENABLED)) break;
            if (GetCurrentMenuID() == MENU_MAIN ||
                GetCurrentMenuID() == MENU_MMT_MAIN_MENU ||
                GetCurrentMenuID() == MENU_CREATEPARTY ||
                GetCurrentMenuID() == MENU_NAMEPANELESC) {
                engine->_messageQueue->addCommandCurrentFrame([] { uGameState = GAME_FINISHED; });
            }
            break;
        default:
            break;
        }
    }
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

/**
 * Tree of party creation: the screen's art with the four characters, their stats and skills, the classes and the
 * skills to pick from, laid out where vanilla has them. The buttons are in the order vanilla makes them, so that the
 * keyboard's place in the stats is the same.
 */
static constexpr Recti AVAILABLE_SKILLS_BOX(6, 395, 311, 79); // Inside of the box of available skills in makeme.pcx.

static Recti availableSkillCell(int k, int row) {
    int column = k / 3;
    int left = AVAILABLE_SKILLS_BOX.x + AVAILABLE_SKILLS_BOX.w * column / 3;
    int right = AVAILABLE_SKILLS_BOX.x + AVAILABLE_SKILLS_BOX.w * (column + 1) / 3;
    return Recti(left, 417 + row * (k % 3), right - left, row);
}

class PartyCreationGui : public Gui, public PopupHost {
 public:
    /**
     * @param window                    The party creation window, whose keyboard state the buttons change.
     */
    explicit PartyCreationGui(GUIWindow_PartyCreation *window);
    virtual ~PartyCreationGui() override;

    /**
     * @return                          The buttons in the order vanilla makes them.
     */
    [[nodiscard]] std::vector<Button *> buttons();

    /**
     * Brings the widgets up to date with the party and the window's keyboard state, then paints them. It also gives a
     * character the name the player confirmed for it.
     *
     * @param window                    The party creation window.
     */
    void draw(GUIWindow_PartyCreation *window);

    /**
     * @param window                    The party creation window.
     * @param point                     Mouse position in the window.
     * @return                          Title and text of the popup for the point. The text is empty where there's
     *                                  none.
     */
    [[nodiscard]] std::pair<std::string, std::string> popupAt(const GUIWindow_PartyCreation *window, Pointi point) const;

    /**
     * @param anchor                    Makes no difference, party creation keeps vanilla's layout on its screen.
     * @return                          The top left corner of the 640x480 screen, which vanilla has at the origin.
     */
    [[nodiscard]] virtual Pointi popupOffset(PopupAnchor anchor) const override {
        return _screen.rect().topLeft();
    }

 private:
    void updateColumn(GUIWindow *window, int i);

 private:
    struct Column {
        Picture portrait;
        Picture classIcon;
        Label className;
        Label race;
        Label name;
        Label skillsHeader;
        std::array<Label, 7> statNames;
        std::array<Label, 7> statValues;
        std::array<Label, 4> skills;
        Button nameButton;
        Button faceLeft;
        Button faceRight;
        Button voiceLeft;
        Button voiceRight;
        std::array<Button, 4> skillButtons;
        Button select;
        std::array<Button, 7> stats;
    };

    std::shared_ptr<GraphicsImage> _backgroundImage;
    std::array<std::shared_ptr<GraphicsImage>, 9> _classIcons;
    std::array<std::shared_ptr<GraphicsImage>, 22> _portraits;
    std::array<std::shared_ptr<GraphicsImage>, 19> _arrowlFrames;
    std::array<std::shared_ptr<GraphicsImage>, 19> _arrowrFrames;
    std::unique_ptr<GUIFont> _titleFont;

    Picture _background;
    ScrollingSky _sky;
    CanvasPanel _screen;
    Picture _top;
    Label _title;
    std::array<Column, 4> _columns;
    Picture _frame;
    Picture _arrowLeft;
    Picture _arrowRight;
    Label _availableSkillsHeader;
    std::array<Label, 9> _availableSkills;
    std::array<Button, 9> _availableSkillButtons;
    Label _classHeader;
    std::array<Label, 9> _classNames;
    std::array<Button, 9> _classButtons;
    Label _bonusHeader;
    Label _bonus;
    Button _ok;
    Button _clear;
    Button _minus;
    Button _plus;
    ParchmentBox _error;
};

static constexpr std::array<int, 4> faceLeftX = {10, 169, 327, 486};
static constexpr std::array<int, 4> faceRightX = {74, 233, 391, 549};
static constexpr std::array<int, 4> selectX = {5, 163, 321, 479};
static constexpr std::array<int, 4> frameX = {12, 171, 329, 488};
static constexpr std::array<int, 3> classX = {323, 388, 453};
static constexpr std::array<Class, 9> classesByButton = {CLASS_KNIGHT, CLASS_PALADIN, CLASS_RANGER, CLASS_CLERIC, CLASS_DRUID,
                                                         CLASS_SORCERER, CLASS_ARCHER, CLASS_MONK, CLASS_THIEF};
static constexpr std::array<Attribute, 7> statsInRows = {ATTRIBUTE_MIGHT, ATTRIBUTE_INTELLIGENCE, ATTRIBUTE_PERSONALITY, ATTRIBUTE_ENDURANCE,
                                                         ATTRIBUTE_ACCURACY, ATTRIBUTE_SPEED, ATTRIBUTE_LUCK};

static void selectCharacter(GUIWindow_PartyCreation *window, int characterIndex) {
    window->pCurrentPosActiveItem = (window->pCurrentPosActiveItem - window->pStartingPosActiveItem) % 7 + window->pStartingPosActiveItem + 7 * characterIndex;
    pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
}

static void previousVoice(int characterIndex) {
    Character &character = pParty->pCharacters[characterIndex];
    Sex sex = character.GetSexByVoice();
    do {
        if (character.uVoiceID == 0) {
            character.uVoiceID = 19;
        } else {
            --character.uVoiceID;
        }
    } while (character.GetSexByVoice() != sex);
    pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
    pAudioPlayer->stopVoiceSounds();
    character.playReaction(SPEECH_PICK_ME);
}

static void nextVoice(int characterIndex) {
    Character &character = pParty->pCharacters[characterIndex];
    Sex sex = character.GetSexByVoice();
    do {
        character.uVoiceID = (character.uVoiceID + 1) % 20;
    } while (character.GetSexByVoice() != sex);
    pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
    pAudioPlayer->stopVoiceSounds();
    character.playReaction(SPEECH_PICK_ME);
}

static void previousFace(GUIWindow_PartyCreation *window, int characterIndex) {
    Character &character = pParty->pCharacters[characterIndex];
    if (!character.uCurrentFace) {
        character.uCurrentFace = 19;
    } else {
        character.uCurrentFace -= 1;
    }
    character.uVoiceID = character.uCurrentFace;
    character.SetInitialStats();
    character.SetSexByVoice();
    character.RandomizeName();
    selectCharacter(window, characterIndex);
    pAudioPlayer->stopVoiceSounds();
    character.playReaction(SPEECH_PICK_ME);
}

static void nextFace(GUIWindow_PartyCreation *window, int characterIndex) {
    Character &character = pParty->pCharacters[characterIndex];
    int face = (char)((int)character.uCurrentFace + 1) % 20;
    character.uCurrentFace = face;
    character.uVoiceID = face;
    character.SetInitialStats();
    character.SetSexByVoice();
    character.RandomizeName();
    selectCharacter(window, characterIndex);
    pAudioPlayer->stopVoiceSounds();
    character.playReaction(SPEECH_PICK_ME);
}

static void increaseAttribute(GUIWindow_PartyCreation *window) {
    pParty->pCharacters[window->selectedCharacter()].IncreaseAttribute(
        static_cast<Attribute>((window->pCurrentPosActiveItem - window->pStartingPosActiveItem) % 7));
    pAudioPlayer->playUISound(SOUND_ClickMinus);
}

static void decreaseAttribute(GUIWindow_PartyCreation *window) {
    pParty->pCharacters[window->selectedCharacter()].DecreaseAttribute(
        static_cast<Attribute>((window->pCurrentPosActiveItem - window->pStartingPosActiveItem) % 7));
    pAudioPlayer->playUISound(SOUND_ClickPlus);
}

/**
 * Makes an available skill one of the selected character's skills, if the character has a skill to choose left.
 *
 * @param window                        The party creation window.
 * @param index                         Place of the skill among the available ones.
 */
static void chooseAvailableSkill(GUIWindow_PartyCreation *window, int index) {
    Character &character = pParty->pCharacters[window->selectedCharacter()];
    if (character.GetSkillIdxByOrder(3) == SKILL_INVALID)
        character.pActiveSkills[character.GetSkillIdxByOrder(index + 4)] = CombinedSkillValue::novice();
    pAudioPlayer->playUISound(SOUND_ClickSkill);
}

static void changeClass(GUIWindow_PartyCreation *window, Class classType) {
    pParty->pCharacters[window->selectedCharacter()].ChangeClass(classType);
    pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
}

static void acceptParty() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    if (CharacterCreation_GetUnspentAttributePointCount() || !PlayerCreation_Choose4Skills()) {
        errorMessageExpireTime = animTimer->time() + Duration::fromRealtimeSeconds(4); // show message for 4 seconds
    } else {
        uGameState = GAME_STATE_STARTING_NEW_GAME;
    }
}

static void resetParty() {
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
    pParty->Reset();
}

/**
 * Moves the keyboard to a character's column, keeping its row, and takes away one of the skills the player chose for
 * the character.
 *
 * @param window                        The party creation window.
 * @param characterIndex                The character.
 * @param order                         Place of the skill in the character's column, 2 or 3.
 */
static void removeSkill(GUIWindow_PartyCreation *window, int characterIndex, int order) {
    window->pCurrentPosActiveItem = (window->pCurrentPosActiveItem - window->pStartingPosActiveItem) % 7 + window->pStartingPosActiveItem + 7 * characterIndex;
    Character &character = pParty->pCharacters[characterIndex];
    if (character.GetSkillIdxByOrder(order) != SKILL_INVALID)
        character.pActiveSkills[character.GetSkillIdxByOrder(order)] = CombinedSkillValue::none();
}

static void editName(GUIWindow_PartyCreation *window, int characterIndex) {
    pAudioPlayer->playUISound(SOUND_ClickSkill);
    uPlayerCreationUI_NameEditCharacter = characterIndex;
    keyboardInputHandler->StartTextInput(TEXT_INPUT_TEXT, 15, window);
}

PartyCreationGui::PartyCreationGui(GUIWindow_PartyCreation *window) {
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
    root().setRow(0, {.stretch = 1});
    root().setRow(2, {.stretch = 1});
    root().setColumn(0, {.stretch = 1});
    root().setColumn(2, {.stretch = 1});
    _background.setImage(_backgroundImage);
    _screen.setSize(LEGACY_UI_SIZE);
    root().addChild(&_background.layoutBox(), 1, 1);
    root().addChild(&_sky.layoutBox(), 1, 1);
    root().addChild(&_screen.layoutBox(), 1, 1);
    addWidget(&_background);
    addWidget(&_sky);
    addWidget(&_screen);

    _top.setImage(assets->getIcon("MAKETOP"));
    _screen.addChild(&_top, {0, 0});
    _title.setFont(_titleFont.get());
    _title.setColor(colorTable.White);
    _title.setFixedWidth(640);
    _title.setAlignment(LABEL_ALIGN_CENTER);
    _title.setText(std::string(localization->str(LSTR_C_R_E_A_T_E_P_A_R_T_Y)));
    _screen.addChild(&_title, {1, 0});

    auto label = [&](Label &label, Color color, int width, LabelAlignment alignment, Pointi position) {
        label.setFont(font);
        label.setColor(color);
        if (width > 0)
            label.setFixedWidth(width);
        label.setAlignment(alignment);
        _screen.addChild(&label, position);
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
        label(column.className, colorTable.White, 0, LABEL_ALIGN_LEFT, {91 + 159 * i, 100});
        label(column.race, colorTable.White, 0, LABEL_ALIGN_LEFT, {90 + 159 * i, row + 12});
        label(column.name, colorTable.White, 130, LABEL_ALIGN_LEFT, {18 + 159 * i, 124});
        column.name.setTruncated(true);
        label(column.skillsHeader, colorTable.Tacha, 150, LABEL_ALIGN_CENTER, {8 + 158 * i, 291});
        column.skillsHeader.setText(skillsHeader);
        for (int k = 0; k < 7; ++k) {
            label(column.statNames[k], colorTable.White, 0, LABEL_ALIGN_LEFT, {32 + 158 * i, 169 + k * row});
            column.statNames[k].setText(std::string(localization->attributeName(statsInRows[k])));
            label(column.statValues[k], colorTable.White, 40, LABEL_ALIGN_RIGHT, {98 + 158 * i, 169 + k * row});
        }
        for (int k = 0; k < 4; ++k)
            label(column.skills[k], colorTable.White, 150, LABEL_ALIGN_CENTER, {8 + 158 * i, 311 + k * row});
    }

    label(_availableSkillsHeader, colorTable.Tacha, AVAILABLE_SKILLS_BOX.w, LABEL_ALIGN_CENTER, {AVAILABLE_SKILLS_BOX.x, 395});
    _availableSkillsHeader.setText(std::string(localization->str(LSTR_AVAILABLE_SKILLS)));
    for (int k = 0; k < 9; ++k) {
        Recti cell = availableSkillCell(k, row);
        label(_availableSkills[k], colorTable.White, cell.w, LABEL_ALIGN_CENTER, cell.topLeft());
    }

    std::string classHeader(localization->str(LSTR_CLASS));
    for (char &c : classHeader)
        c = toupper(c); // TODO(captainurist): #unicode this won't work for Russian localization.
    label(_classHeader, colorTable.Tacha, 193, LABEL_ALIGN_CENTER, {324, 395});
    _classHeader.setText(classHeader);
    for (int k = 0; k < 9; ++k) {
        label(_classNames[k], colorTable.White, 65, LABEL_ALIGN_CENTER, {classX[k / 3], 417 + row * (k % 3)});
        _classNames[k].setText(std::string(localization->className(classesByButton[k])));
    }

    label(_bonusHeader, colorTable.Tacha, 70, LABEL_ALIGN_CENTER, {543, 394}); // Between the minus and plus buttons.
    _bonusHeader.setText(std::string(localization->str(LSTR_BONUS_1)));
    label(_bonus, colorTable.White, 70, LABEL_ALIGN_CENTER, {543, 410});

    // Buttons, the ones vanilla checks first on top: stats under the columns, the columns under the rest.
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 7; ++k) {
            Button &button = _columns[i].stats[k];
            button.setSize({120, 20});
            _screen.addChild(&button, {23 + 158 * i, 169 + k * row});
        }
    }
    static constexpr std::array<InputAction, 4> selectActions = {INPUT_ACTION_SELECT_CHAR_1, INPUT_ACTION_SELECT_CHAR_2,
                                                                 INPUT_ACTION_SELECT_CHAR_3, INPUT_ACTION_SELECT_CHAR_4};
    for (int i = 0; i < 4; ++i) {
        Button &select = _columns[i].select;
        select.setId(fmt::format("PartyCreation_Character_{}", i));
        select.clicked().connect(this, [window, i] { selectCharacter(window, i); });
        select.setAction(selectActions[i]);
        select.setSize({153, 365});
        _screen.addChild(&select, {selectX[i], 21});
    }
    std::shared_ptr<GraphicsImage> left = assets->getIcon("presleft");
    std::shared_ptr<GraphicsImage> right = assets->getIcon("presrigh");
    for (int i = 0; i < 4; ++i) {
        Column &column = _columns[i];
        column.nameButton.setId(fmt::format("PartyCreation_Name_{}", i));
        column.nameButton.clicked().connect(this, [window, i] { editName(window, i); });
        column.nameButton.setSize({145, 25});
        _screen.addChild(&column.nameButton, {8 + 158 * i, 120});
        for (auto [button, id, image, x, y] : {std::tuple(&column.faceLeft, "FaceLeft", left, faceLeftX[i], 32),
                                               std::tuple(&column.faceRight, "FaceRight", right, faceRightX[i], 32),
                                               std::tuple(&column.voiceLeft, "VoiceLeft", left, faceLeftX[i], 103),
                                               std::tuple(&column.voiceRight, "VoiceRight", right, faceRightX[i], 103)}) {
            button->setId(fmt::format("PartyCreation_{}_{}", id, i));
            button->setSize({11, 13});
            button->setPressedImage(image);
            _screen.addChild(button, {x, y});
        }
        column.faceLeft.clicked().connect(this, [window, i] { previousFace(window, i); });
        column.faceRight.clicked().connect(this, [window, i] { nextFace(window, i); });
        column.voiceLeft.clicked().connect(this, [i] { previousVoice(i); });
        column.voiceRight.clicked().connect(this, [i] { nextVoice(i); });
        for (int k = 0; k < 4; ++k) {
            Button &button = column.skillButtons[k];
            if (k >= 2) {
                button.setId(fmt::format("PartyCreation_RemoveSkill{}_{}", k + 1, i));
                button.clicked().connect(this, [window, i, k] { removeSkill(window, i, k); });
            }
            button.setSize({150, row});
            _screen.addChild(&button, {8 + 158 * i, 311 + k * row}); // On the skill's text.
        }
    }
    for (int k = 0; k < 9; ++k) {
        _classButtons[k].setId(fmt::format("PartyCreation_Class{}", std::to_underlying(classesByButton[k])));
        _classButtons[k].clicked().connect(this, [window, classType = classesByButton[k]] { changeClass(window, classType); });
        _classButtons[k].setSize({65, row});
        _screen.addChild(&_classButtons[k], {classX[k / 3], 417 + row * (k % 3)});
    }
    for (int k = 0; k < 9; ++k) {
        Recti cell = availableSkillCell(k, row);
        _availableSkillButtons[k].setId(fmt::format("PartyCreation_AvailableSkill{}", k));
        _availableSkillButtons[k].clicked().connect(this, [window, k] { chooseAvailableSkill(window, k); });
        _availableSkillButtons[k].setSize(cell.size());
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
        spec.button->setAction(spec.action);
        spec.button->setSize(spec.size);
        spec.button->setPressedImage(assets->getIcon(spec.image));
        _screen.addChild(spec.button, spec.position);
    }
    _ok.clicked().connect(this, [] { acceptParty(); });
    _clear.clicked().connect(this, [] { resetParty(); });
    _minus.clicked().connect(this, [window] { decreaseAttribute(window); });
    _plus.clicked().connect(this, [window] { increaseAttribute(window); });

    _screen.addChild(&_error, {170, 140});
}

PartyCreationGui::~PartyCreationGui() {
    _background.setImage(nullptr); // The assets manager keeps an image someone else holds.
    assets->evict(std::move(_backgroundImage));
}

std::vector<Button *> PartyCreationGui::buttons() {
    std::vector<Button *> result;
    for (Column &column : _columns)
        result.push_back(&column.nameButton);
    for (Button Column::*button : {&Column::faceLeft, &Column::faceRight, &Column::voiceLeft, &Column::voiceRight})
        for (Column &column : _columns)
            result.push_back(&(column.*button));
    for (Column &column : _columns)
        for (Button &button : column.skillButtons)
            result.push_back(&button);
    for (Column &column : _columns)
        result.push_back(&column.select);
    for (Column &column : _columns)
        for (Button &button : column.stats)
            result.push_back(&button);
    for (Button &button : _classButtons)
        result.push_back(&button);
    for (Button &button : _availableSkillButtons)
        result.push_back(&button);
    for (Button *button : {&_ok, &_clear, &_minus, &_plus})
        result.push_back(button);
    return result;
}

void PartyCreationGui::updateColumn(GUIWindow *window, int i) {
    Column &column = _columns[i];
    Character &character = pParty->pCharacters[i];
    column.portrait.setImage(_portraits[character.uCurrentFace]);
    column.classIcon.setImage(_classIcons[std::to_underlying(character.classType) / 4]);
    column.className.setText(localization->expand(localization->className(character.classType)));
    column.race.setText(character.GetRaceName());

    std::string name = character.name;
    if (window->keyboard_input_status != WINDOW_INPUT_NONE && uPlayerCreationUI_NameEditCharacter == i) {
        if (window->keyboard_input_status == WINDOW_INPUT_IN_PROGRESS) {
            bool cursor = platform->tickCount() % 1000 > 500;
            name = keyboardInputHandler->GetTextInput() + (cursor ? "_" : "");
        } else if (window->keyboard_input_status == WINDOW_INPUT_CONFIRMED) {
            window->keyboard_input_status = WINDOW_INPUT_NONE;
            const std::string &input = keyboardInputHandler->GetTextInput();
            if (!input.empty() && std::ranges::count(input, ' ') != std::ssize(input))
                character.name = input;
            name = character.name;
        }
    }
    column.name.setText(name);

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

void PartyCreationGui::draw(GUIWindow_PartyCreation *window) {
    Character &selected = pParty->pCharacters[window->selectedCharacter()];

    _screen.moveChild(&_frame, {frameX[window->selectedCharacter()], 29});
    int stat = window->pCurrentPosActiveItem - window->pStartingPosActiveItem;
    Pointi statPosition = {23 + 158 * (stat / 7), 169 + (assets->pFontCreate->GetHeight() - 2) * (stat % 7)};
    // Cycle the arrows backwards.
    int frame = _arrowlFrames.size() - 1 - (animTimer->time().realtimeMilliseconds() % ARROW_SPIN_PERIOD_MS) / (ARROW_SPIN_PERIOD_MS / _arrowlFrames.size());
    _arrowLeft.setImage(_arrowrFrames[frame]); // Vanilla draws arrowr left of the stat and arrowl right of it.
    _arrowRight.setImage(_arrowlFrames[frame]);
    _screen.moveChild(&_arrowLeft, statPosition - Pointi(12, 0));
    _screen.moveChild(&_arrowRight, statPosition + Pointi(120 - 4, 0));

    for (int i = 0; i < 4; ++i)
        updateColumn(window, i);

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

    _error.setVisible(errorMessageExpireTime > animTimer->time());
    if (_error.isVisible()) {
        _error.setText(std::string(bonus < 0 ? localization->str(LSTR_YOU_CANT_SPEND_MORE_THAN_50_POINTS)
                                             : localization->str(LSTR_CREATE_PARTY_CANNOT_BE_COMPLETED_UNLESS)), 300);
    }

    relayout();
    paint();
}

std::pair<std::string, std::string> PartyCreationGui::popupAt(const GUIWindow_PartyCreation *window, Pointi point) const {
    auto isAt = [&](const Button &button) { return button.isVisible() && button.hitRect().contains(point); };

    // A skill of a column has the popup over the buttons after it in `buttons()`.
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 4; ++k) {
            if (!isAt(_columns[i].skillButtons[k]))
                continue;
            Skill skill = pParty->pCharacters[i].GetSkillIdxByOrder(k);
            if (skill == SKILL_INVALID)
                return {};
            return {std::string(localization->skillName(skill)), CharacterUI_GetSkillDescText(i, skill)};
        }
    }

    // Of the others, the last one at the point in `buttons()` has it.
    std::string title;
    std::string text;
    for (int i = 0; i < 4; ++i) {
        if (isAt(_columns[i].select)) {
            title = pParty->pCharacters[i].name;
            text = localization->classDescription(pParty->pCharacters[i].classType);
        }
    }
    for (const Column &column : _columns) {
        for (int k = 0; k < 7; ++k) {
            if (isAt(column.stats[k])) {
                title = localization->attributeName(statsInRows[k]);
                text = localization->attributeDescription(statsInRows[k]);
            }
        }
    }
    for (int k = 0; k < 9; ++k) {
        if (isAt(_classButtons[k])) {
            title = localization->expand(localization->className(classesByButton[k]));
            text = localization->classDescription(classesByButton[k]);
        }
    }
    Character &selected = pParty->pCharacters[window->selectedCharacter()];
    for (int k = 0; k < 9; ++k) {
        if (isAt(_availableSkillButtons[k])) {
            Skill skill = selected.GetSkillIdxByOrder(k + 4);
            title = localization->skillName(skill);
            text = localization->skillDescription(skill);
        }
    }
    for (auto [button, buttonTitle, buttonText] : {std::tuple(&_ok, LSTR_OK_BUTTON, LSTR_CLICK_HERE_TO_ACCEPT_THIS_PARTY_AND),
                                                   std::tuple(&_clear, LSTR_CLEAR_BUTTON, LSTR_CLEARS_ALL_PARTY_STATS_AND_SKILLS),
                                                   std::tuple(&_minus, LSTR_SUBTRACT, LSTR_SUBTRACTS_A_POINT_FROM_THE_HIGHLIGHTED),
                                                   std::tuple(&_plus, LSTR_ADD, LSTR_ADDS_A_POINT_FROM_THE_HIGHLIGHTED_SKILL)}) {
        if (isAt(*button)) {
            title = localization->str(buttonTitle);
            text = localization->str(buttonText);
        }
    }
    return {title, text};
}

//----- (0049695A) --------------------------------------------------------
GUIWindow_PartyCreation::GUIWindow_PartyCreation() :
    GUIWindow(WINDOW_PARTY_CREATION, {0, 0}, render->GetRenderDimensions()) {
    engine->_messageQueue->clear();
    errorMessageExpireTime = Duration(); // Clear any lingering error popup from previous session.

    current_screen_type = SCREEN_PARTY_CREATION;

    _gui = std::make_unique<PartyCreationGui>(this);
    for (Button *button : _gui->buttons())
        addWidgetButton(button);
    setKeyboardControlGroup(28, true, 7, 40);
}

GUIWindow_PartyCreation::~GUIWindow_PartyCreation() = default;

//----- (00495B39) --------------------------------------------------------
void GUIWindow_PartyCreation::Update() {
    _gui->draw(this);
}

Gui *GUIWindow_PartyCreation::gui() {
    return _gui.get();
}

int GUIWindow_PartyCreation::selectedCharacter() const {
    return (pCurrentPosActiveItem - pStartingPosActiveItem) / 7;
}

std::pair<std::string, std::string> GUIWindow_PartyCreation::popupAt(Pointi point) const {
    return _gui->popupAt(this, point);
}

//----- (00497526) --------------------------------------------------------
bool PartyCreationUI_LoopInternal() {
    Item item;
    bool party_not_creation_flag;

    party_not_creation_flag = false;

    pGUIWindow_CurrentMenu->keyboard_input_status = WINDOW_INPUT_NONE;
    SetCurrentMenuID(MENU_CREATEPARTY);
    while (GetCurrentMenuID() == MENU_CREATEPARTY) {
        MessageLoopWithWait();

        animTimer->tick(); // This one is used for animations.

        // PlayerCreationUI_Draw();
        // MainMenu_EventLoop();
        CreateParty_EventLoop();
        updateUiPresentation();
        render->ClearTarget(); // The screen doesn't cover a bigger window.
        render->BeginScene2D();
        GUI_UpdateWindows();
        render->Present();
        if (uGameState ==
            GAME_FINISHED) {  // if click Esc in PlayerCreation Window
            party_not_creation_flag = true;
            SetCurrentMenuID(MENU_MAIN);
            continue;
        }
        if (uGameState ==
            GAME_STATE_STARTING_NEW_GAME) {  // if click OK in PlayerCreation
                                             // Window
            uGameState = GAME_STATE_PLAYING;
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
