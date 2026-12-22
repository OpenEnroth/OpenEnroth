#include "UIDialogue.h"

#include <memory>
#include <vector>
#include <string>
#include <utility>

#include "Engine/Graphics/Renderer/Renderer.h"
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

#include "GUI/GUIWindow.h"
#include "GUI/GUIFont.h"
#include "GUI/UI/UIGame.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/NPCTopics.h"

#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"

#include "Utility/String/Ascii.h"

#include "Library/Signals/DeferredCalls.h"

int speakingNpcId;
Actor *currentSpeakingActor = nullptr;

void initializeNPCDialogue(int npcId, int bPlayerSaysHello, Actor *actor) {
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
    desc.icon = assets->getIcon(fmt::format("npc{:03}", pNPCInfo->portraitId));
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

void startActorDialogue(int actorId) {
    if (pParty->hasActiveCharacter()) {
        deferredCalls().clearInput();

        initializeNPCDialogue(pActors[actorId].npcId, true, &pActors[actorId]);
    }
}

void BuildHireableNpcDialogue() {
    pDialogueWindow = std::make_unique<GUIWindow_Dialogue>(DIALOG_WINDOW_HIRE_FIRE_SHORT);
}

static void selectNPCDialogueOption(GUIWindow_Dialogue *dialogue, DialogueId option) {
    NPCData *speakingNPC = getNPCData(speakingNpcId);
    option = selectableNPCTopic(option, speakingNPC);

    dialogue->setDisplayedDialogueType(option);

    if (!speakingNPC->flags)
        speakingNPC->flags = NPC_GREETED_FIRST;

    if (option >= DIALOGUE_SCRIPTED_LINE_1 && option <= DIALOGUE_SCRIPTED_LINE_6) {
        DialogueId newTopic = handleScriptedNPCTopicSelection(option, speakingNPC, dialogue);

        if (newTopic != DIALOGUE_MAIN) {
            dialogue->setDisplayedDialogueType(newTopic);
            dialogue->setTopics(listNPCDialogueOptions(newTopic));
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
            dialogue->defer([dialogue] { dialogue->escape(); }, DEFERRED_CALL_INPUT);
        }
        return;
    }

    selectSpecialNPCTopicSelection(option, speakingNPC, dialogue);

    if (option == DIALOGUE_HIRE_FIRE && speakingNPC->Hired() && currentSpeakingActor && currentSpeakingActor->npcId >= 0)
        currentSpeakingActor->aiState = Removed;
}

static void endDialogue() {
    back_to_game();
    deferredCalls().clearInput();
    PlayButtonClickSound();
    if (npcIdToDismissAfterDialogue) {
        pParty->hirelingScrollPosition = 0;
        pNPCStats->pNPCData[npcIdToDismissAfterDialogue].flags &= ~NPC_HIRED;
        pParty->CountHirelings();
        npcIdToDismissAfterDialogue = 0;
    }
    DialogueEnding();
    current_screen_type = SCREEN_GAME;
}

GUIWindow_Dialogue::GUIWindow_Dialogue(DialogWindowType type) : GameScreenOverlay(WINDOW_DIALOGUE, CHARACTERS_ACTIVE) {
    prev_screen_type = current_screen_type;
    current_screen_type = SCREEN_NPC_DIALOGUE;

    showColumnTablet();

    _portrait.setPortrait(houseNpcs[0].icon);
    _portrait.button().setEnabled(false);
    columnTop().addChild(&_portrait, {pNPCPortraits_x[0][0] - 468 - 4, pNPCPortraits_y[0][0] - 4});
    _name.setFont(assets->pFontArrus.get());
    _name.setColor(ui_game_dialogue_npc_name_color);
    _name.setWordWrap(true);
    _name.setFixedWidth(146);
    _name.setAlignment(LABEL_ALIGN_CENTER);
    columnTop().addChild(&_name, {16, SIDE_TEXT_BOX_POS_Y});
    columnBody().addChild(&_options, {0, 0});
    _options.topicClicked().connect(this, [this](DialogueId topic) { selectNPCDialogueOption(this, topic); }); // The call can destroy this window.

    _exit.setId("NpcDialogue_Exit");
    _exit.clicked().connect(this, [this] { escape(); });
    _exit.setImage(ui_exit_cancel_button_background);
    _exit.setHint(std::string(localization->str(LSTR_EXIT_DIALOGUE)));
    columnBottom().addChild(&_exit, {3, 93});

    world().addChild(&_panel, 0, 0);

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
    setTopics(optionList);
}

GUIWindow_Dialogue::~GUIWindow_Dialogue() {
    houseNpcs.clear();

    current_screen_type = prev_screen_type;
    currentSpeakingActor = nullptr;
    pParty->switchToNextActiveCharacter();
}

bool GUIWindow_Dialogue::escape() {
    endDialogue(); // Destroys this window.
    return true;
}

void GUIWindow_Dialogue::setTopics(const std::vector<DialogueId> &topics) {
    _options.setOptions("NpcDialogue_Option", topics);

    removeWidgetButtons();
    addWidgetButton(&_exit);
    for (int i = 0; i < _options.size(); i++)
        addWidgetButton(&_options.button(i));
    setKeyboardControlGroup(topics.size(), false, 0, 1);
}

void GUIWindow_Dialogue::paintSpokenText(std::string_view text) {
    _panel.setText(std::string(text));
    gameScreen()->relayout();
    _panel.paint();
}

void GUIWindow_Dialogue::Update() {
    NPCData *pNPC = getNPCData(speakingNpcId);
    _name.setText(NameAndTitle(pNPC));
    _panel.setText(spokenText(pNPC));

    bool arenaWon = false;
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
        arenaWon = num_dead_actors == pActors.size();
    }

    std::vector<std::string> texts;
    for (int i = 0; i < _options.size(); i++) {
        std::string text = npcDialogueOptionString(_options.topic(i), pNPC);
        if (arenaWon)
            text = localization->str(LSTR_COLLECT_PRIZE);
        texts.push_back(std::move(text));
    }
    _options.update(texts, pCurrentPosActiveItem - pStartingPosActiveItem,
                    {.gap = 0, .buttonMargin = 1, .emptyOptionsTakeRoom = true, .color = ui_game_dialogue_option_normal_color,
                     .selectedColor = ui_game_dialogue_option_highlight_color, .textAsHint = true});

    GameScreenOverlay::Update();
}

std::string GUIWindow_Dialogue::spokenText(NPCData *pNPC) const {
    NpcType npcType = getNPCType(speakingNpcId);
    switch (_displayedDialogue) {
    case DIALOGUE_13_hiring_related:
        return BuildDialogueString(pNPCStats->pProfessions[pNPC->profession].pJoinText, 0, pNPC);

    case DIALOGUE_PROFESSION_DETAILS:
        if (dialogue_show_profession_details)
            return BuildDialogueString(pNPCStats->pProfessions[pNPC->profession].pBenefits, 0, pNPC);
        if (pNPC->Hired())
            return BuildDialogueString(pNPCStats->pProfessions[pNPC->profession].pDismissText, 0, pNPC);
        return BuildDialogueString(pNPCStats->pProfessions[pNPC->profession].pJoinText, 0, pNPC);

    case DIALOGUE_ARENA_WELCOME:
        return std::string(localization->str(LSTR_WELCOME_TO_THE_ARENA_OF_LIFE_AND_DEATH));

    case DIALOGUE_ARENA_FIGHT_NOT_OVER_YET:
        return std::string(localization->str(LSTR_GET_BACK_IN_THERE_YOU_WIMPS));

    case DIALOGUE_ARENA_REWARD:
        return localization->format(LSTR_CONGRATULATIONS_ON_YOUR_WIN_HERES_YOUR, gold_transaction_amount);

    case DIALOGUE_ARENA_ALREADY_WON:
        return std::string(localization->str(LSTR_YOU_ALREADY_WON_THIS_TRIP_TO_THE_ARENA));

    default:
        if (_displayedDialogue >= DIALOGUE_SCRIPTED_LINE_1 && _displayedDialogue < DIALOGUE_SCRIPTED_LINE_6 &&
            branchless_dialogue_str.empty()) {
            return current_npc_text;
        }
        if (npcType == NPC_TYPE_QUEST) {
            if (!pNPC->greetingIndex)
                return {};
            if (pNPC->flags & NPC_GREETED_SECOND)
                return pNPCStats->pNPCGreetings[pNPC->greetingIndex].pGreeting2;
            return pNPCStats->pNPCGreetings[pNPC->greetingIndex].pGreeting1;
        }
        if (npcType == NPC_TYPE_HIREABLE) {
            NPCProfession *prof = &pNPCStats->pProfessions[pNPC->profession];
            if (pNPC->Hired())
                return BuildDialogueString(prof->pDismissText, 0, pNPC);
            return BuildDialogueString(prof->pJoinText, 0, pNPC);
        }
        return {};
    }
}
