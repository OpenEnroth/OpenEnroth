#include "UIDialogue.h"

#include <memory>
#include <vector>
#include <string>

#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/Pid.h"
#include "Engine/mm7_data.h"
#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Graphics/Viewport.h"

#include "GUI/GUIFont.h"
#include "GUI/GUIButton.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/NPCTopics.h"

#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/String/Ascii.h"

int speakingNpcId;
Actor *currentSpeakingActor = nullptr;

static const IndexedArray<std::string, PartyAlignment_Good, PartyAlignment_Evil> dialogueBackgroundResourceByAlignment = {
    {PartyAlignment_Good, "evt02-b"},
    {PartyAlignment_Neutral, "evt02"},
    {PartyAlignment_Evil, "evt02-c"}
};

const std::shared_ptr<GraphicsImage> &dialogueBackground(PartyAlignment alignment) {
    return assets->getIcon(dialogueBackgroundResourceByAlignment[alignment]);
}

void initializeNPCDialogue(int npcId, int bPlayerSaysHello, Actor *actor) {
    // A free-roam dialogue and a house dialogue share houseNpcs / currentHouseNpc / game_ui_dialogue_background.
    // A script (EVENT_SpeakNPC) can open this one while a house window is open. Close the house window first,
    // so its portraits are not freed under it.
    if (gameType() == GAME_TYPE_MM8 && window_SpeakInHouse) {
        window_SpeakInHouse = nullptr;
        current_screen_type = SCREEN_GAME;
    }

    // A dialogue can already be open when a script opens another (EVENT_SpeakNPC). Close it first, as Escape
    // does, or its destructor clears the houseNpcs entry pushed below.
    if (gameType() == GAME_TYPE_MM8 && pDialogueWindow) {
        pDialogueWindow = nullptr;
    }

    pNPCStats->dword_AE336C_LastMispronouncedNameFirstLetter = -1;
    gameTimer->setPaused(true);
    animTimer->setPaused(true);
    speakingNpcId = npcId;
    currentSpeakingActor = actor;
    NPCData *pNPCInfo = getNPCData(npcId);
    if (!(pNPCInfo->flags & NPC_GREETED_SECOND)) {
        if (pNPCInfo->flags & NPC_GREETED_FIRST) {
            pNPCInfo->flags &= ~NPC_GREETED_FIRST;
            pNPCInfo->flags |= NPC_GREETED_SECOND;
        } else {
            pNPCInfo->flags |= NPC_GREETED_FIRST;
        }
    }

    currentHouseNpc = 0;

    HouseNpcDesc desc;
    desc.type = HOUSE_NPC;
    desc.label = localization->format(LSTR_CONVERSE_WITH_S, pNPCInfo->name);
    desc.icon = assets->getImage_ColorKey(npcPortraitTextureName(pNPCInfo->portraitId));
    desc.npc = pNPCInfo;

    houseNpcs.push_back(desc);

    // TODO(Nik-RE-dev): this looks like checks for NPC that only talk if party has enough fame
    //                   which is a thing only for MM8 if I remember correctly
#if 0
    int pNumberContacts = 0;
    int v9 = 0;
    if (!pNPCInfo->Hired() && pNPCInfo->house >= 0) {
        if (pParty->fame() <= pNPCInfo->fame ||
            (pNumberContacts = pNPCInfo->flags & 0xFFFFFF7F,
             (pNumberContacts & 0x80000000u) != 0)) {
            v9 = 1;
        } else if (pNumberContacts > 1) {
            if (pNumberContacts == 2) {
                v9 = 3;
            } else if (pNumberContacts != 3) {
                if (pNumberContacts != 4) v9 = 1;
            } else {
                v9 = 2;
            }
        } else if (pNPCInfo->rep) {
            v9 = 2;
        }
    }
    if (speakingNpcId < 0) v9 = 4;
#endif

    pDialogueWindow = std::make_unique<GUIWindow_Dialogue>(DIALOG_WINDOW_FULL);

    if (bPlayerSaysHello && pParty->hasActiveCharacter() && !pNPCInfo->Hired()) {
        if (pParty->uCurrentHour < 5 || pParty->uCurrentHour > 21) {
            pParty->activeCharacter().playReaction(SPEECH_GOOD_EVENING);
        } else {
            pParty->activeCharacter().playReaction(SPEECH_GOOD_DAY);
        }
    }
}

GUIWindow_Dialogue::GUIWindow_Dialogue(DialogWindowType type) : GUIWindow(WINDOW_DIALOGUE, {0, 0}, render->GetRenderDimensions()) {
    prev_screen_type = current_screen_type;
    current_screen_type = SCREEN_NPC_DIALOGUE;
    _dialogueBackground = dialogueBackground(pParty->alignment);
    auto [exitCancelPos, exitCancelSize] = exitCancelButtonGeometry();
    pBtn_ExitCancel = CreateButton("NpcDialogue_Exit", exitCancelPos, exitCancelSize, BUTTON_TYPE_NORMAL, 0, UIMSG_Escape, 0, INPUT_ACTION_INVALID,
                                   localization->str(LSTR_EXIT_DIALOGUE), {ui_exit_cancel_button_background});

    int text_line_height = assets->pFontArrus->GetHeight() - 3;
    NPCData *speakingNPC = getNPCData(speakingNpcId);
    std::vector<DialogueId> optionList;

    if (type == DIALOG_WINDOW_FULL) {
        if (getNPCType(speakingNpcId) == NPC_TYPE_QUEST) {
            optionList = prepareScriptedNPCDialogueTopics(speakingNPC);
        } else if (speakingNPC->canJoin) {
            optionList = {DIALOGUE_PROFESSION_DETAILS, DIALOGUE_HIRE_FIRE};
        }
        if (speakingNPC->Hired() && !speakingNPC->hasUsedAbility) {
            if (speakingNPC->profession == NPC_PROFESSION_HEALER || speakingNPC->profession == NPC_PROFESSION_EXPERT_HEALER ||
                speakingNPC->profession == NPC_PROFESSION_MASTER_HEALER || speakingNPC->profession == NPC_PROFESSION_COOK ||
                speakingNPC->profession == NPC_PROFESSION_CHEF || speakingNPC->profession == NPC_PROFESSION_WIND_MASTER ||
                speakingNPC->profession == NPC_PROFESSION_WATER_MASTER || speakingNPC->profession == NPC_PROFESSION_GATE_MASTER ||
                speakingNPC->profession == NPC_PROFESSION_CHAPLAIN ||
                speakingNPC->profession == NPC_PROFESSION_PIPER || speakingNPC->profession == NPC_PROFESSION_FALLEN_WIZARD) {
                optionList.push_back(DIALOGUE_USE_HIRED_NPC_ABILITY);
                // TODO(Nik-RE-dev): this is for compatability. Previously when NPC can use ability, dialogue allocated 4 buttons unconditionally.
                //                   Without it many test will fail because of changed buttons positions.
                optionList.push_back(DIALOGUE_NULL);
            }
        }
    } else {
        assert(type == DIALOG_WINDOW_HIRE_FIRE_SHORT);
        if (!pNPCStats->pProfessions[speakingNPC->profession].pBenefits.empty())
            optionList.push_back(DIALOGUE_PROFESSION_DETAILS);
        optionList.push_back(DIALOGUE_HIRE_FIRE);
    }
    for (int i = 0; i < optionList.size(); i++) {
        CreateButton(fmt::format("NpcDialogue_Option{}", i), {480, 130 + i * text_line_height}, {140, text_line_height}, BUTTON_TYPE_NORMAL, 0,
                     UIMSG_SelectNPCDialogueOption, std::to_underlying(optionList[i]), INPUT_ACTION_INVALID, "");
    }
    setKeyboardControlGroup(optionList.size(), false, 0, 1);

    CreateCharacterButtons();
}

GUIWindow_Dialogue::~GUIWindow_Dialogue() {
    houseNpcs.clear();

    current_screen_type = prev_screen_type;
    currentSpeakingActor = nullptr;
    pParty->switchToNextActiveCharacter();
}

// The text the message panel shows for the open NPC conversation while `displayed` is the topic on screen:
// the greeting, a profession line, an arena line, or the NPC's reply to a scripted topic.
std::string npcDialoguePanelText(DialogueId displayed) {
    NPCData *pNPC = getNPCData(speakingNpcId);
    NpcType npcType = getNPCType(speakingNpcId);

    std::string dialogue_string;
    switch (displayed) {
        case DIALOGUE_13_hiring_related:
            dialogue_string = BuildDialogueString(pNPCStats->pProfessions[pNPC->profession].pJoinText, 0, pNPC);
            break;

        case DIALOGUE_PROFESSION_DETAILS: {
            if (dialogue_show_profession_details) {
                dialogue_string = BuildDialogueString(pNPCStats->pProfessions[pNPC->profession].pBenefits, 0, pNPC);
            } else if (pNPC->Hired()) {
                dialogue_string = BuildDialogueString(pNPCStats->pProfessions[pNPC->profession].pDismissText, 0, pNPC);
            } else {
                dialogue_string = BuildDialogueString(pNPCStats->pProfessions[pNPC->profession].pJoinText, 0, pNPC);
            }
            break;
        }

        case DIALOGUE_ARENA_WELCOME:
            dialogue_string = localization->str(LSTR_WELCOME_TO_THE_ARENA_OF_LIFE_AND_DEATH);
            break;

        case DIALOGUE_ARENA_FIGHT_NOT_OVER_YET:
            dialogue_string = localization->str(LSTR_GET_BACK_IN_THERE_YOU_WIMPS);
            break;

        case DIALOGUE_ARENA_REWARD:
            dialogue_string = localization->format(LSTR_CONGRATULATIONS_ON_YOUR_WIN_HERES_YOUR, gold_transaction_amount);
            break;

        case DIALOGUE_ARENA_ALREADY_WON:
            dialogue_string = localization->str(LSTR_YOU_ALREADY_WON_THIS_TRIP_TO_THE_ARENA);
            break;

        default:
            if (displayed >= DIALOGUE_SCRIPTED_LINE_1 && displayed < DIALOGUE_SCRIPTED_LINE_6 &&
                branchless_dialogue_str.empty()) {
                dialogue_string = current_npc_text;
            } else if (npcType == NPC_TYPE_QUEST) {
                if (pNPC->greetingIndex) {
                    if (pNPC->flags & NPC_GREETED_SECOND) {
                        dialogue_string = pNPCStats->pNPCGreetings[pNPC->greetingIndex].pGreeting2;
                    } else {
                        dialogue_string = pNPCStats->pNPCGreetings[pNPC->greetingIndex].pGreeting1;
                    }
                }
            } else if (npcType == NPC_TYPE_HIREABLE) {
                NPCProfession *prof = &pNPCStats->pProfessions[pNPC->profession];

                if (pNPC->Hired()) {
                    dialogue_string = BuildDialogueString(prof->pDismissText, 0, pNPC);
                } else {
                    dialogue_string = BuildDialogueString(prof->pJoinText, 0, pNPC);
                }
            }
            break;
    }

    // MM8 peasants resolve none of the strings above - they have no
    // profession row (EnglishT.lod ships no npcdist.txt, so generated NPCs keep
    // NPC_PROFESSION_LAST with empty JoinText) and no quest greeting. In the original they speak
    // their monster group's catch-phrase in this panel.
    if (gameType() == GAME_TYPE_MM8 && dialogue_string.empty() && currentSpeakingActor &&
        currentSpeakingActor->group < pNPCStats->pGroups.size()) {
        size_t groupIdx = pNPCStats->pGroups[currentSpeakingActor->group];
        if (groupIdx < pNPCStats->pCatchPhrases.size() && !pNPCStats->pCatchPhrases[groupIdx].empty())
            dialogue_string = pNPCStats->pCatchPhrases[groupIdx];
    }
    return dialogue_string;
}

void GUIWindow_Dialogue::Update() {
    if (!pDialogueWindow)
        return;

    // Window title
    NPCData *pNPC = getNPCData(speakingNpcId);
    render->DrawQuad2D(_dialogueBackground, {477, 0});
    render->DrawQuad2D(game_ui_right_panel_frame, {468, 0});
    render->DrawQuad2D(game_ui_evtnpc, {pNPCPortraits_x[0][0] - 4, pNPCPortraits_y[0][0] - 4});
    render->DrawQuad2D(houseNpcs[0].icon, {pNPCPortraits_x[0][0], pNPCPortraits_y[0][0]});

    Recti titleWindow = pDialogueWindow->frameRect;
    titleWindow.w -= 10;
    DrawTitleText(assets->pFontArrus.get(), SIDE_TEXT_BOX_POS_X, SIDE_TEXT_BOX_POS_Y, ui_game_dialogue_npc_name_color, NameAndTitle(pNPC), 3, titleWindow);

    // Message window
    pDialogueWindow->DrawDialoguePanel(npcDialoguePanelText(_displayedDialogue));

    // Right panel
    for (int i = pDialogueWindow->pStartingPosActiveItem; i < pDialogueWindow->pStartingPosActiveItem + pDialogueWindow->pNumPresenceButton; ++i) {
        GUIButton *pButton = pDialogueWindow->GetControl(i);
        if (!pButton)
            break;

        DialogueId topic = (DialogueId)pButton->msg_param;
        pButton->label = npcDialogueOptionString(topic, pNPC);
        if (pButton->label.empty() && topic >= DIALOGUE_SCRIPTED_LINE_1 && topic <= DIALOGUE_SCRIPTED_LINE_6)
            pButton->msg_param = 0;

        if (pParty->arenaState == ARENA_STATE_FIGHTING) {
            int num_dead_actors = 0;
            for (const Actor &actor : pActors) {
                if (actor.aiState == Dead ||
                    actor.aiState == Removed ||
                    actor.aiState == Disabled) {
                    ++num_dead_actors;
                } else if (actor.summonerId.type() == OBJECT_Character) {
                    ++num_dead_actors;
                }
            }
            if (num_dead_actors == pActors.size())
                pButton->label = localization->str(LSTR_COLLECT_PRIZE);
        }
    }

    // Button layout
    Recti window = pDialogueWindow->frameRect;
    window.x = SIDE_TEXT_BOX_POS_X;
    window.w = SIDE_TEXT_BOX_WIDTH;
    int index = 0;
    int all_text_height = 0;
    for (int i = pDialogueWindow->pStartingPosActiveItem; i < pDialogueWindow->pStartingPosActiveItem + pDialogueWindow->pNumPresenceButton; ++i) {
        GUIButton *pButton = pDialogueWindow->GetControl(i);
        if (!pButton)
            break;
        all_text_height += assets->pFontArrus->CalcTextHeight(pButton->label, window.w, 0);
        index++;
    }

    if (index) {
        int v45 = (SIDE_TEXT_BOX_BODY_TEXT_HEIGHT - all_text_height) / index;
        if (v45 > SIDE_TEXT_BOX_MAX_SPACING)
            v45 = SIDE_TEXT_BOX_MAX_SPACING;
        int v42 = (SIDE_TEXT_BOX_BODY_TEXT_HEIGHT - v45 * index - all_text_height) / 2 - v45 / 2 + SIDE_TEXT_BOX_BODY_TEXT_OFFSET;
        for (int i = pDialogueWindow->pStartingPosActiveItem; i < pDialogueWindow->pNumPresenceButton + pDialogueWindow->pStartingPosActiveItem; ++i) {
            GUIButton *pButton = pDialogueWindow->GetControl(i);
            if (!pButton)
                break;
            pButton->rect.y = v45 + v42;
            int pTextHeight = assets->pFontArrus->CalcTextHeight(pButton->label, window.w, 0);
            pButton->rect.h = pTextHeight + 1;
            v42 = pButton->rect.y + pTextHeight - 1;
            Color pTextColor = ui_game_dialogue_option_normal_color;
            if (pDialogueWindow->pCurrentPosActiveItem == i)
                pTextColor = ui_game_dialogue_option_highlight_color;
            DrawTitleText(assets->pFontArrus.get(), 0, pButton->rect.y, pTextColor, pButton->label, 3, window);
        }
    }
    render->DrawQuad2D(ui_exit_cancel_button_background, exitCancelButtonGeometry().first);
}

void BuildHireableNpcDialogue() {
    pDialogueWindow = std::make_unique<GUIWindow_Dialogue>(DIALOG_WINDOW_HIRE_FIRE_SHORT);

    // The outgoing window's destructor clears `houseNpcs`. Repopulate it for the same NPC.
    NPCData *pNPCInfo = getNPCData(speakingNpcId);
    HouseNpcDesc desc;
    desc.type = HOUSE_NPC;
    desc.label = localization->format(LSTR_CONVERSE_WITH_S, pNPCInfo->name);
    desc.icon = assets->getImage_ColorKey(npcPortraitTextureName(pNPCInfo->portraitId));
    desc.npc = pNPCInfo;
    houseNpcs.push_back(desc);
}

void selectNPCDialogueOption(DialogueId option) {
    NPCData *speakingNPC = getNPCData(speakingNpcId);

    ((GUIWindow_Dialogue*)pDialogueWindow.get())->setDisplayedDialogueType(option);

    if (!speakingNPC->flags)
        speakingNPC->flags = NPC_GREETED_FIRST;

    if (option >= DIALOGUE_SCRIPTED_LINE_1 && option <= DIALOGUE_SCRIPTED_LINE_6) {
        DialogueId newTopic = handleScriptedNPCTopicSelection(option, speakingNPC);

        if (newTopic != DIALOGUE_MAIN) {
            std::vector<DialogueId> topics = listNPCDialogueOptions(newTopic);
            ((GUIWindow_Dialogue*)pDialogueWindow.get())->setDisplayedDialogueType(newTopic);
            pDialogueWindow->DeleteButtons();
            auto [exitCancelPos, exitCancelSize] = exitCancelButtonGeometry();
            pBtn_ExitCancel = pDialogueWindow->CreateButton("NpcDialogue_Exit", exitCancelPos, exitCancelSize, BUTTON_TYPE_NORMAL, 0, UIMSG_Escape, 0, INPUT_ACTION_INVALID,
                                                            localization->str(LSTR_EXIT_DIALOGUE), {ui_exit_cancel_button_background});

            for (int i = 0; i < topics.size(); i++) {
                pDialogueWindow->CreateButton(fmt::format("NpcDialogue_Option{}", i), {480, 160 + i * 30}, {140, 30}, BUTTON_TYPE_NORMAL, 0,
                                              UIMSG_SelectNPCDialogueOption, std::to_underlying(topics[i]), INPUT_ACTION_INVALID, "");
            }
            pDialogueWindow->setKeyboardControlGroup(topics.size(), false, 0, 1);

            pDialogueWindow->CreateCharacterButtons();
        }
        return;
    }

    if (option == DIALOGUE_13_hiring_related) {
        if (!speakingNPC->Hired()) {
            BuildHireableNpcDialogue();
            dialogue_show_profession_details = false;
        } else {
            for (unsigned i = 0; i < (signed int)pNPCStats->uNumNewNPCs; ++i)
                if (pNPCStats->pNPCData[i].Hired() && speakingNPC->name == pNPCStats->pNPCData[i].name)
                    pNPCStats->pNPCData[i].flags &= ~NPC_HIRED;
            if (ascii::noCaseEquals(pParty->pHirelings[0].name, speakingNPC->name)) { // TODO(captainurist): #unicode this is not ascii
                pParty->pHirelings[0] = NPCData();
            } else if (ascii::noCaseEquals(pParty->pHirelings[1].name, speakingNPC->name)) { // TODO(captainurist): #unicode this is not ascii
                pParty->pHirelings[1] = NPCData();
            }
            pParty->hirelingScrollPosition = 0;
            pParty->CountHirelings();
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, 1, 0);
        }
        return;
    }

    selectSpecialNPCTopicSelection(option, speakingNPC);

    if (option == DIALOGUE_HIRE_FIRE && speakingNPC->Hired() && currentSpeakingActor && currentSpeakingActor->npcId >= 0)
        currentSpeakingActor->aiState = Removed;
}
