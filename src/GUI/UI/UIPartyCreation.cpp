#include <cstdlib>
#include <algorithm>
#include <vector>
#include <tuple>
#include <cmath>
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

#include "GUI/GUIButton.h"
#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIPartyCreation.h"
#include "GUI/Widgets/Picture.h"
#include "GUI/Widgets/Panel.h"
#include "GUI/Widgets/Label.h"
#include "GUI/Widgets/Gui.h"
#include "GUI/Widgets/Button.h"
#include "GUI/UiPresentation.h"
#include "GUI/UI/ParchmentBox.h"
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
    auto pPlayer = pParty->pCharacters.data();
    while (engine->_messageQueue->haveMessages()) {
        UIMessageType msg;
        int param, param2;
        engine->_messageQueue->popMessage(&msg, &param, &param2);

        switch (msg) {
        case UIMSG_PlayerCreation_SelectAttribute:
        {
            pGUIWindow_CurrentMenu->pCurrentPosActiveItem =
                (pGUIWindow_CurrentMenu->pCurrentPosActiveItem -
                    pGUIWindow_CurrentMenu->pStartingPosActiveItem) %
                7 +
                pGUIWindow_CurrentMenu->pStartingPosActiveItem + 7 * param;
            uPlayerCreationUI_SelectedCharacter = param;
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            break;
        }
        case UIMSG_PlayerCreation_VoicePrev:
        {
            Sex sex = pParty->pCharacters[param].GetSexByVoice();
            do {
                if (pParty->pCharacters[param].uVoiceID == 0) {
                    pParty->pCharacters[param].uVoiceID = 19;
                } else {
                    --pParty->pCharacters[param].uVoiceID;
                }
            } while (pParty->pCharacters[param].GetSexByVoice() != sex);
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            pAudioPlayer->stopVoiceSounds();
            pParty->pCharacters[param].playReaction(SPEECH_PICK_ME);
            break;
        }
        case UIMSG_PlayerCreation_VoiceNext:
        {
            Sex sex = pParty->pCharacters[param].GetSexByVoice();
            do {
                pParty->pCharacters[param].uVoiceID =
                    (pParty->pCharacters[param].uVoiceID + 1) % 20;
            } while (pParty->pCharacters[param].GetSexByVoice() != sex);
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            pAudioPlayer->stopVoiceSounds();
            pParty->pCharacters[param].playReaction(SPEECH_PICK_ME);
            break;
        }
        case UIMSG_PlayerCreation_FacePrev:
            // pPlayer = &pParty->pCharacters[pParam];
            if (!pParty->pCharacters[param].uCurrentFace) {
                pParty->pCharacters[param].uCurrentFace = 19;
            } else {
                pParty->pCharacters[param].uCurrentFace -= 1;
            }
            pParty->pCharacters[param].uVoiceID =
                pParty->pCharacters[param].uCurrentFace;
            pParty->pCharacters[param].SetInitialStats();
            pParty->pCharacters[param].SetSexByVoice();
            pParty->pCharacters[param].RandomizeName();
            pGUIWindow_CurrentMenu->pCurrentPosActiveItem =
                (pGUIWindow_CurrentMenu->pCurrentPosActiveItem -
                    pGUIWindow_CurrentMenu->pStartingPosActiveItem) %
                7 +
                pGUIWindow_CurrentMenu->pStartingPosActiveItem + 7 * param;
            uPlayerCreationUI_SelectedCharacter = param;
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            pAudioPlayer->stopVoiceSounds();
            pParty->pCharacters[param].playReaction(SPEECH_PICK_ME);
            break;
        case UIMSG_PlayerCreation_FaceNext:
            // pPlayer = &pParty->pCharacters[pParam];
            int v20;
            v20 =
                (char)((int)pParty->pCharacters[param].uCurrentFace + 1) % 20;
            pParty->pCharacters[param].uCurrentFace = v20;
            pParty->pCharacters[param].uVoiceID = v20;
            pParty->pCharacters[param].SetInitialStats();
            pParty->pCharacters[param].SetSexByVoice();
            pParty->pCharacters[param].RandomizeName();
            pGUIWindow_CurrentMenu->pCurrentPosActiveItem =
                (pGUIWindow_CurrentMenu->pCurrentPosActiveItem -
                    pGUIWindow_CurrentMenu->pStartingPosActiveItem) %
                7 +
                pGUIWindow_CurrentMenu->pStartingPosActiveItem + 7 * param;
            uPlayerCreationUI_SelectedCharacter = param;
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            pAudioPlayer->stopVoiceSounds();
            pParty->pCharacters[param].playReaction(SPEECH_PICK_ME);
            break;
        case UIMSG_PlayerCreationClickPlus:
            pPlayer[uPlayerCreationUI_SelectedCharacter].IncreaseAttribute(
                static_cast<Attribute>((pGUIWindow_CurrentMenu->pCurrentPosActiveItem - pGUIWindow_CurrentMenu->pStartingPosActiveItem) % 7));
            pAudioPlayer->playUISound(SOUND_ClickMinus);
            break;
        case UIMSG_PlayerCreationClickMinus:
            pPlayer[uPlayerCreationUI_SelectedCharacter].DecreaseAttribute(
                static_cast<Attribute>((pGUIWindow_CurrentMenu->pCurrentPosActiveItem - pGUIWindow_CurrentMenu->pStartingPosActiveItem) % 7));
            pAudioPlayer->playUISound(SOUND_ClickPlus);
            break;
        case UIMSG_PlayerCreationSelectActiveSkill:
            if (pPlayer[uPlayerCreationUI_SelectedCharacter].GetSkillIdxByOrder(3) == SKILL_INVALID)
                pParty->pCharacters[uPlayerCreationUI_SelectedCharacter].pActiveSkills[pPlayer[uPlayerCreationUI_SelectedCharacter]
                    .GetSkillIdxByOrder(param + 4)] = CombinedSkillValue::novice();
            pAudioPlayer->playUISound(SOUND_ClickSkill);
            break;
        case UIMSG_PlayerCreationSelectClass:
            pPlayer[uPlayerCreationUI_SelectedCharacter].ChangeClass((Class)param);
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            break;
        case UIMSG_PlayerCreationClickOK:
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            if (CharacterCreation_GetUnspentAttributePointCount() || !PlayerCreation_Choose4Skills()) {
                errorMessageExpireTime = animTimer->time() + Duration::fromRealtimeSeconds(4); // show message for 4 seconds
            } else {
                uGameState = GAME_STATE_STARTING_NEW_GAME;
            }
            break;
        case UIMSG_PlayerCreationClickReset:
            pAudioPlayer->playUISound(SOUND_StartMainChoice02);
            pParty->Reset();
            break;
        case UIMSG_PlayerCreationRemoveUpSkill:
        {
            int v4;
            v4 = pGUIWindow_CurrentMenu->pCurrentPosActiveItem - pGUIWindow_CurrentMenu->pStartingPosActiveItem;
            pGUIWindow_CurrentMenu->pCurrentPosActiveItem = v4 % 7 + pGUIWindow_CurrentMenu->pStartingPosActiveItem + 7 * param;
            if (pPlayer[param].GetSkillIdxByOrder(2) != SKILL_INVALID)
                pParty->pCharacters[param].pActiveSkills[pPlayer[param].GetSkillIdxByOrder(2)] = CombinedSkillValue::none();
            break;
        }
        case UIMSG_PlayerCreationRemoveDownSkill:
        {
            int v4;
            v4 = pGUIWindow_CurrentMenu->pCurrentPosActiveItem - pGUIWindow_CurrentMenu->pStartingPosActiveItem;
            pGUIWindow_CurrentMenu->pCurrentPosActiveItem = v4 % 7 + pGUIWindow_CurrentMenu->pStartingPosActiveItem + 7 * param;
            if (pPlayer[param].GetSkillIdxByOrder(3) != SKILL_INVALID)
                pParty->pCharacters[param].pActiveSkills[pPlayer[param].GetSkillIdxByOrder(3)] = CombinedSkillValue::none();
        } break;
        case UIMSG_PlayerCreationChangeName:
            pAudioPlayer->playUISound(SOUND_ClickSkill);
            uPlayerCreationUI_NameEditCharacter = param;
            keyboardInputHandler->StartTextInput(TEXT_INPUT_TEXT, 15, pGUIWindow_CurrentMenu.get());
            break;
        case UIMSG_Escape:
            if (!(engineFlags & ENGINE_ESCAPE_ENABLED)) break;
            if (GetCurrentMenuID() == MENU_MAIN ||
                GetCurrentMenuID() == MENU_MMT_MAIN_MENU ||
                GetCurrentMenuID() == MENU_CREATEPARTY ||
                GetCurrentMenuID() == MENU_NAMEPANELESC) {
                engine->_messageQueue->addMessageCurrentFrame(UIMSG_ChangeGameState, 0, 0);
            }
            break;
        case UIMSG_ChangeGameState:
            uGameState = GAME_FINISHED;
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

namespace {

/**
 * The sky that scrolls at the top of party creation's art.
 */
class ScrollingSky : public Widget {
 public:
    ScrollingSky() {
        setMouseTransparent(true);
        _sky = assets->getIcon("MAKESKY");
    }

    virtual void paint() override {
        Recti area = rect();
        double scroll = std::fmod(animTimer->time().realtimeSecondsFloat() * 640.0 / 20, 640.0);
        int units = static_cast<int>(scroll);
        Pointi pixels(static_cast<int>((scroll - units) * render->uiTransform().scale), 0); // The rest, so that the sky moves pixel by pixel.
        Recti all(Pointi(0, 0), _sky->size());
        render->SetUIClipRect(area);
        render->DrawQuad2D(_sky, all, Recti(Pointi(area.x + units - LEGACY_UI_SIZE.w, area.y + 2), _sky->size()), colorTable.White, pixels);
        render->DrawQuad2D(_sky, all, Recti(Pointi(area.x + units, area.y + 2), _sky->size()), colorTable.White, pixels);
        render->ResetUIClipRect();
    }


 private:
    std::shared_ptr<GraphicsImage> _sky;
};

} // namespace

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
    PartyCreationGui();
    virtual ~PartyCreationGui() override;

    /**
     * @return                          The buttons in the order vanilla makes them.
     */
    [[nodiscard]] std::vector<Button *> buttons();

    /**
     * Brings the widgets up to date with the party and the window's keyboard state, then paints them. It also selects
     * the character whose column the keyboard is in, and gives a character the name the player confirmed for it.
     *
     * @param window                    The party creation window.
     */
    void draw(GUIWindow *window);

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

PartyCreationGui::PartyCreationGui() {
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
            button.setMessage(UIMSG_0, 7 * i + k);
            button.setSize({120, 20});
            _screen.addChild(&button, {23 + 158 * i, 169 + k * row});
        }
    }
    static constexpr std::array<InputAction, 4> selectActions = {INPUT_ACTION_SELECT_CHAR_1, INPUT_ACTION_SELECT_CHAR_2,
                                                                 INPUT_ACTION_SELECT_CHAR_3, INPUT_ACTION_SELECT_CHAR_4};
    for (int i = 0; i < 4; ++i) {
        Button &select = _columns[i].select;
        select.setMessage(UIMSG_PlayerCreation_SelectAttribute, i);
        select.setAction(selectActions[i]);
        select.setSize({153, 365});
        _screen.addChild(&select, {selectX[i], 21});
    }
    std::shared_ptr<GraphicsImage> left = assets->getIcon("presleft");
    std::shared_ptr<GraphicsImage> right = assets->getIcon("presrigh");
    for (int i = 0; i < 4; ++i) {
        Column &column = _columns[i];
        column.nameButton.setMessage(UIMSG_PlayerCreationChangeName, i);
        column.nameButton.setSize({145, 25});
        _screen.addChild(&column.nameButton, {8 + 158 * i, 120});
        for (auto [button, message, image, x, y] : {std::tuple(&column.faceLeft, UIMSG_PlayerCreation_FacePrev, left, faceLeftX[i], 32),
                                                    std::tuple(&column.faceRight, UIMSG_PlayerCreation_FaceNext, right, faceRightX[i], 32),
                                                    std::tuple(&column.voiceLeft, UIMSG_PlayerCreation_VoicePrev, left, faceLeftX[i], 103),
                                                    std::tuple(&column.voiceRight, UIMSG_PlayerCreation_VoiceNext, right, faceRightX[i], 103)}) {
            button->setMessage(message, i);
            button->setSize({11, 13});
            button->setPressedImage(image);
            _screen.addChild(button, {x, y});
        }
        static constexpr std::array<UIMessageType, 4> skillMessages = {UIMSG_48, UIMSG_49, UIMSG_PlayerCreationRemoveUpSkill,
                                                                       UIMSG_PlayerCreationRemoveDownSkill};
        for (int k = 0; k < 4; ++k) {
            Button &button = column.skillButtons[k];
            if (k >= 2)
                button.setId(fmt::format("PartyCreation_RemoveSkill{}_{}", k + 1, i));
            button.setMessage(skillMessages[k], i);
            button.setSize({150, row});
            _screen.addChild(&button, {8 + 158 * i, 308 + k * row});
        }
    }
    static constexpr std::array<int, 9> classParams = {0, 0xC, 0x14, 0x18, 0x1C, 0x20, 0x10, 8, 4};
    for (int k = 0; k < 9; ++k) {
        _classButtons[k].setMessage(UIMSG_PlayerCreationSelectClass, classParams[k]);
        _classButtons[k].setSize({65, row});
        _screen.addChild(&_classButtons[k], {classX[k / 3], 417 + row * (k % 3)});
    }
    for (int k = 0; k < 9; ++k) {
        Recti cell = availableSkillCell(k, row);
        _availableSkillButtons[k].setMessage(UIMSG_PlayerCreationSelectActiveSkill, k);
        _availableSkillButtons[k].setSize(cell.size());
        _screen.addChild(&_availableSkillButtons[k], cell.topLeft());
    }
    struct Spec {
        Button *button;
        std::string_view id;
        Pointi position;
        Sizei size;
        UIMessageType message;
        int param;
        InputAction action;
        std::string_view image;
    };
    for (const Spec &spec : {Spec{&_ok, "PartyCreation_OK", {580, 431}, {51, 39}, UIMSG_PlayerCreationClickOK, 0, INPUT_ACTION_PARTY_CREATION_DONE, "BUTTMAKE"},
                             Spec{&_clear, "PartyCreation_Clear", {527, 431}, {51, 39}, UIMSG_PlayerCreationClickReset, 0, INPUT_ACTION_PARTY_CREATION_CLEAR, "BUTTMAKE2"},
                             Spec{&_minus, {}, {523, 393}, {20, 35}, UIMSG_PlayerCreationClickMinus, 0, INPUT_ACTION_PARTY_CREATION_DEC, "buttminu"},
                             Spec{&_plus, {}, {613, 393}, {20, 35}, UIMSG_PlayerCreationClickPlus, 1, INPUT_ACTION_PARTY_CREATION_INC, "buttplus"}}) {
        spec.button->setId(std::string(spec.id));
        spec.button->setMessage(spec.message, spec.param);
        spec.button->setAction(spec.action);
        spec.button->setSize(spec.size);
        spec.button->setPressedImage(assets->getIcon(spec.image));
        _screen.addChild(spec.button, spec.position);
    }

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

void PartyCreationGui::draw(GUIWindow *window) {
    uPlayerCreationUI_SelectedCharacter = (window->pCurrentPosActiveItem - window->pStartingPosActiveItem) / 7;
    Character &selected = pParty->pCharacters[uPlayerCreationUI_SelectedCharacter];

    _screen.moveChild(&_frame, {frameX[uPlayerCreationUI_SelectedCharacter], 29});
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

//----- (0049695A) --------------------------------------------------------
GUIWindow_PartyCreation::GUIWindow_PartyCreation() :
    GUIWindow(WINDOW_PARTY_CREATION, {0, 0}, render->GetRenderDimensions()) {
    engine->_messageQueue->clear();
    errorMessageExpireTime = Duration(); // Clear any lingering error popup from previous session.

    current_screen_type = SCREEN_PARTY_CREATION;
    uPlayerCreationUI_SelectedCharacter = 0;

    _gui = std::make_unique<PartyCreationGui>();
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
