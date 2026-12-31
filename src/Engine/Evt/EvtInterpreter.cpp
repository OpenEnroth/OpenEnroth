#include <algorithm>
#include <expected>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <tl/generator.hpp>

#include "Engine/Evt/EvtInterpreter.h"
#include "Engine/Evt/EvtEnumFunctions.h"
#include "Engine/Evt/EvtInstruction.h"
#include "Engine/Evt/EvtVariables.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Party.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Weather.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Monsters.h"
#include "Engine/PartyPlacement.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Engine.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Tables/NPCTable.h"
#include "Engine/Tables/PortraitFrameTable.h"
#include "Engine/mm7_data.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Utility/Math/TrigLut.h"
#include "Utility/String/Ascii.h"
#include "Utility/String/Transformations.h"

#include "GUI/GUIProgressBar.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIBranchlessDialogue.h"
#include "GUI/UI/UITransition.h"
#include "GUI/UI/UIStatusBar.h"

#include "Library/Logger/Logger.h"

/**
 * @offset 0x4465DF
 */
static bool checkSeason(Season season) {
    int monthPlusOne = pParty->uCurrentMonth + 1;
    int daysPlusOne = pParty->uCurrentDayOfMonth + 1;

    switch (season) {
        case SEASON_WINTER: // winter 12.21 -> 3.20
            return (monthPlusOne == 12 && daysPlusOne >= 21 ||
                    monthPlusOne == 1 || monthPlusOne == 2 ||
                    monthPlusOne == 3 && daysPlusOne <= 20);

        case SEASON_AUTUMN: // autumn/fall 9.21 -> 12.20
            return (monthPlusOne == 9 && daysPlusOne >= 21 ||
                    monthPlusOne == 10 || monthPlusOne == 11 ||
                    monthPlusOne == 12 && daysPlusOne <= 20);

        case SEASON_SUMMER: // summer 6.21 -> 9.20
            return (monthPlusOne == 6 && daysPlusOne >= 21 ||
                    monthPlusOne == 7 || monthPlusOne == 8 ||
                    monthPlusOne == 9 && daysPlusOne <= 20);

        case SEASON_SPRING: // spring 3.21 -> 6.20
            return (monthPlusOne == 3 && daysPlusOne >= 21 ||
                    monthPlusOne == 4 || monthPlusOne == 5 ||
                    monthPlusOne == 6 && daysPlusOne <= 20);

        default:
            assert(false);
            return false;
    }
}

void spawnMonsters(int encounterIndex, MonsterTier tier, int countOverride, Vec3f pos, int group, int uniqueNameIndex) {
    if (engine->_currentLoadedMapId == MAP_INVALID || engine->config->debug.NoActors.value())
        return;

    SpawnPoint spawn;
    spawn.position = pos;
    spawn.group = group;
    spawn.type = OBJECT_Actor;
    spawn.encounterIndex = encounterIndex;
    spawn.fixedMonsterTier = tier;

    int oldNumActors = pActors.size();
    SpawnEncounter(pMapTable->pInfos[engine->_currentLoadedMapId], spawn, countOverride);

    AIDirection direction;
    Actor::GetDirectionInfo(pos, pParty->pos + Vec3f(0, 0, pParty->eyeLevel), &direction);
    for (int i = oldNumActors; i < pActors.size(); ++i) { // TODO(captainurist): Monsters that AllocateActor puts into removed slots at the actor limit don't get the yaw or the name.
        pActors[i].yawAngle = direction.uYawAngle;
        pActors[i].uniqueNameIndex = uniqueNameIndex;
    }
}

static tl::generator<Character &> iterateCharacters(EvtTargetCharacter who, RandomEngine *rng) {
    if (isSingleCharacter(who)) {
        co_yield pParty->pCharacters[std::to_underlying(who)];
    } else if (who == CHOOSE_ACTIVE) {
        if (pParty->hasActiveCharacter()) {
            co_yield pParty->activeCharacter();
        } else {
            co_yield pParty->pCharacters[rng->random(4)]; // Nobody is active while all four characters recover.
        }
    } else if (who == CHOOSE_PARTY) {
        for (Character &player : pParty->pCharacters)
            co_yield player;
    } else {
        assert(who == CHOOSE_RANDOM);
        co_yield pParty->pCharacters[rng->random(4)];
    }
}

/**
 * @param who                           Characters that a variable command targets.
 * @param variable                      Variable of the command.
 * @param rng                           Random engine for `CHOOSE_RANDOM`.
 * @return                              Characters to run the command for. For a party variable this is just the first
 *                                      targeted character, since the whole party shares one value.
 */
static tl::generator<Character &> iterateCharacters(EvtTargetCharacter who, EvtVariable variable, RandomEngine *rng) {
    for (Character &character : iterateCharacters(who, rng)) {
        co_yield character;
        if (isPartyVariable(variable))
            co_return;
    }
}

/**
 * @param name                          Name of a `MoveToMap` instruction.
 * @return                              Whether it names a map. An empty name and "0" stand for the current map.
 */
static bool namesMap(std::string_view name) {
    return !name.empty() && !name.starts_with('0');
}

/**
 * @param ir                            Instruction to look at.
 * @return                              Whether it asks the player something and pauses the event until the answer.
 */
static bool asksPlayer(const EvtInstruction &ir) {
    const auto &move = ir.data.move_map_descr;
    return ir.opcode == EVENT_PressAnyKey || (ir.opcode == EVENT_MoveToMap && (move.house_id != HOUSE_INVALID || move.exit_pic_id));
}

/**
 * @return                              Whether a dialogue is open that an event waits on. Any other dialogue would
 *                                      replace it, and the event would never go on.
 */
static bool isEventWaiting() {
    return pGUIWindow_BranchlessDialogue || (pDialogueWindow && pDialogueWindow->eWindowType == WINDOW_INDOOR_ENTRY_EXIT);
}

/**
 * @param ir                            MoveToMap instruction.
 * @return                              Where it sends the party. An all-zero position means the script isn't placing
 *                                      the party itself - on the current map it stays put, which is how the MM6
 *                                      castle doors open their throne rooms without a teleport, and on another map
 *                                      it arrives at Party Start. Yaw, pitch and speed are ignored in that case, and
 *                                      every shipped record with a zero position has them at zero anyway.
 */
static MapDestination moveToMapDestination(const EvtInstruction &ir) {
    const auto &descr = ir.data.move_map_descr;

    MapId map = namesMap(ir.str) ? pMapTable->GetMapInfo(ir.str) : MAP_INVALID;
    if (descr.x || descr.y || descr.z)
        return MapDestination(map, PartyPlacement(Vec3f(descr.x, descr.y, descr.z),
                                                  descr.yaw != -1 ? (descr.yaw & TrigLUT.uDoublePiMask) : -1, descr.pitch, descr.zspeed));
    if (map != MAP_INVALID)
        return MapDestination(map, MAP_START_POINT_PARTY); // Shipped MM6 doors name the map and nothing else.
    return {};
}

void EvtInterpreter::prepare(EvtContext context) {
    _context = context;

    const EvtProgram &program = context.source == EVT_SOURCE_GLOBAL ? engine->_globalEventMap : engine->_localEventMap;
    program.dump(context.eventId, context.source);

    _isValid = program.hasEvent(context.eventId);
    _instructions.clear();
    if (_isValid)
        _instructions = program.function(context.eventId);
}

void EvtInterpreter::prepareHandler(EvtContext context) {
    assert(context.scriptFrame != 0);
    _context = context;
    _instructions.clear();
}

EvtTransition EvtInterpreter::execute(int startStep) {
    assert(startStep >= 0);

    if (!_context.eventId || !_instructions.size())
        return EVT_TRANSITION_NONE;

    int step = startStep;

    _who = !pParty->hasActiveCharacter() ? CHOOSE_RANDOM : CHOOSE_ACTIVE;

    while (step != -1)
        step = executeStep(step);

    return _transition;
}

bool EvtInterpreter::canShowTopic() {
    if (!_context.eventId)
        return false;

    int step = 0;
    while (step != -1)
        step = checkTopicStep(step);

    return _canShowTopic;
}

bool EvtInterpreter::isValid() {
    return _isValid;
}

std::expected<EvtFlow, std::string> EvtInterpreter::executeInstruction(const EvtInstruction &ir) {
    if (std::expected<void, std::string> check = checkInstruction(ir); !check)
        return std::unexpected(std::move(check.error()));
    return runCheckedInstruction(ir);
}

// TODO(captainurist): take a const reference once the MoveToMap data hacks below stop patching `ir`.
EvtFlow EvtInterpreter::runCheckedInstruction(EvtInstruction ir) {
    switch (ir.opcode) {
        case EVENT_Exit:
            return {EVT_FLOW_STOP};
        case EVENT_SpeakInHouse:
            if (enterHouse(ir.data.house_id)) {
                pAudioPlayer->playHouseSound(SOUND_enter, false);
                HouseId houseId = HOUSE_JAIL;
                if (uCurrentHouse_Animation != 167) // TODO: magic number
                    houseId = ir.data.house_id;
                createHouseUI(houseId);
            }
            break;
        case EVENT_PlaySound:
            // TODO(captainurist): ir.data.sound_descr.x, ir.data.sound_descr.y used to be passed in.
            pAudioPlayer->playSound(ir.data.sound_descr.sound_id, SOUND_MODE_UI);
            break;
        case EVENT_MouseOver:
        case EVENT_LocationName:
            assert(false); // EvtProgram keeps these out of the instructions of an event.
            break;
        case EVENT_MoveToMap:
        {
            if (asksPlayer(ir)) {
                // TODO(pskelton): Fix #1890 this should be a data mod
                if (engine->_indoor->filename == "d20.blv" && _context.eventId == 501)
                    ir.data.move_map_descr.z = 3088;

                pDialogueWindow = std::make_unique<GUIWindow_IndoorEntryExit>(ir.data.move_map_descr.house_id, ir.data.move_map_descr.exit_pic_id,
                                                                             moveToMapDestination(ir), ir.str, continuation(ir.step + 1));
                return {EVT_FLOW_YIELD};
            }

            MapDestination destination = moveToMapDestination(ir);
            if (destination.map() == MAP_INVALID) { // teleport within map
                if (std::optional<PartyPlacement> placement = destination.resolvePlacement()) {
                    placeParty(*placement);
                    pAudioPlayer->playUISound(SOUND_teleport);
                }
                break;
            }

            pGameLoadingUI_ProgressBar->Initialize(_context.source == EVT_SOURCE_GLOBAL ? GUIProgressBar::TYPE_Fullscreen : GUIProgressBar::TYPE_Box);
            startMapTransition(destination);

            // TODO(captainurist): this should be a data mod. The Emerald Island ship sails to Harmondale for a week, and
            //                     the week passes after the autosave that startMapTransition writes.
            if (engine->_currentLoadedMapId == MAP_EMERALD_ISLAND && destination.map() == MAP_HARMONDALE) {
                Rest(Duration::fromDays(7));
                pParty->restAndHeal();
                pParty->days_played_without_rest = 0;
            }

            _transition = EVT_TRANSITION_STARTED;
            if (current_screen_type == SCREEN_HOUSE) {
                if (uGameState == GAME_STATE_CHANGE_LOCATION) {
                    houseDialogueGoBackToTop();
                    pMediaPlayer->Unload();
                    window_SpeakInHouse = nullptr;
                    engine->_messageQueue->clear();
                    current_screen_type = SCREEN_GAME;
                    pDialogueWindow = nullptr;
                }
                return {EVT_FLOW_STOP};
            }
            break;
        }
        case EVENT_OpenChest:
            if (!Chest::open(ir.data.chest_id, _context.objectPid))
                return {EVT_FLOW_STOP};
            break;
        case EVENT_ShowFace:
            for (Character &character : iterateCharacters(ir.who, vrng))
                character.playEmotion(ir.data.portrait_id, 0_ticks);
            break;
        case EVENT_ReceiveDamage:
            for (Character &character : iterateCharacters(ir.who, grng))
                character.receiveDamage(ir.data.damage_descr.damage, ir.data.damage_descr.damage_type);
            break;
        case EVENT_SetSnow:
            if (!ir.data.snow_descr.is_nop)
                pWeather->bRenderSnow = ir.data.snow_descr.is_enable;
            break;
        case EVENT_SetTexture:
            setTexture(ir.data.sprite_texture_descr.cog, ir.str);
            break;
        case EVENT_ShowMovie:
        {
            std::string movieName = trimRemoveQuotes(ir.str);
            if (movieName.length() == 0)
                break;
            if (pMediaPlayer->IsMoviePlaying())
                pMediaPlayer->Unload();

            // Restore the screen type after the movie has played in case we are already in a house
            auto saveScreenType = current_screen_type;
            pMediaPlayer->PlayFullscreenMovie(movieName);
            current_screen_type = saveScreenType;

            if (!movieName.compare("arbiter good")) { // change alignment to good
                pParty->alignment = PartyAlignment::PartyAlignment_Good;
                SetUserInterface(pParty->alignment);
            } else if (!movieName.compare("arbiter evil")) { // change alignment to evil
                pParty->alignment = PartyAlignment::PartyAlignment_Evil;
                SetUserInterface(pParty->alignment);
            }

            // is this block is needed anymore?
            if (!ir.data.movie_unknown_field || current_screen_type == SCREEN_BOOKS) {
                if (current_screen_type == SCREEN_BOOKS)
                    pGameLoadingUI_ProgressBar->Initialize(GUIProgressBar::TYPE_Fullscreen);

                if (current_screen_type == SCREEN_HOUSE)
                    pMediaPlayer->OpenHouseMovie(pAnimatedRooms[uCurrentHouse_Animation].video_name);
            }
            break;
        }
        case EVENT_SetSprite:
            setDecorationSprite(ir.data.sprite_texture_descr.cog, ir.data.sprite_texture_descr.is_visible, ir.str);
            break;
        case EVENT_Compare:
            for (Character &character : iterateCharacters(_who, ir.data.variable_descr.type, grng))
                if (compareEvtVariable(character, ir.data.variable_descr.type, ir.data.variable_descr.value))
                    return {EVT_FLOW_JUMP, ir.target_step};
            break;
        case EVENT_ChangeDoorState:
            switchDoorAnimation(ir.data.door_descr.door_id, ir.data.door_descr.door_action);
            break;
        case EVENT_Add:
            for (Character &character : iterateCharacters(_who, ir.data.variable_descr.type, grng))
                addEvtVariable(character, ir.data.variable_descr.type, ir.data.variable_descr.value);
            break;
        case EVENT_Subtract: {
            bool isShort = false; // The party had less than the script asked for, e.g. gold.
            // We had a couple issues with quest items not being removed from inventory, and the reason was that the
            // character target wasn't properly set in the script. Thus, we don't even check `_who` here and just try
            // to take the item from all characters. See issues #1808 and #1912.
            if (ir.data.variable_descr.type == VAR_PlayerItemInHands/* && (_who == CHOOSE_PARTY || _who == CHOOSE_ACTIVE)*/) {
                ItemId itemId = static_cast<ItemId>(ir.data.variable_descr.value);
                for (Character &character : pParty->pCharacters) {
                    if (pParty->pPickedItem.itemId == itemId || character.inventory.find(itemId)) {
                        if (!subtractEvtVariable(character, ir.data.variable_descr.type, ir.data.variable_descr.value))
                            isShort = true;
                        break; // Only take one item.
                    }
                }
            } else {
                for (Character &character : iterateCharacters(_who, ir.data.variable_descr.type, grng))
                    if (!subtractEvtVariable(character, ir.data.variable_descr.type, ir.data.variable_descr.value))
                        isShort = true;
            }
            if (isShort)
                return {EVT_FLOW_STOP};
            break;
        }
        case EVENT_Set:
            for (Character &character : iterateCharacters(_who, ir.data.variable_descr.type, grng))
                setEvtVariable(character, ir.data.variable_descr.type, ir.data.variable_descr.value);
            break;
        case EVENT_SummonMonsters: {
            const auto &summon = ir.data.monster_descr;
            int countOverride = summon.count > 0 ? summon.count : -1;
            spawnMonsters(summon.encounter - 1, summon.tier, countOverride, Vec3f(summon.x, summon.y, summon.z),
                          summon.group, summon.uniqueNameIndex);
            break;
        }
        case EVENT_CastSpell:
            eventCastSpell(ir.data.spell_descr.spell_id, ir.data.spell_descr.spell_mastery, ir.data.spell_descr.spell_level,
                         Vec3f(ir.data.spell_descr.fromx, ir.data.spell_descr.fromy, ir.data.spell_descr.fromz),
                         Vec3f(ir.data.spell_descr.tox, ir.data.spell_descr.toy, ir.data.spell_descr.toz));
            break;
        case EVENT_SpeakNPC:
            if (!_context.duringMapLoad) {
                // TODO(pskeltonm): Fix #2223 stop tutorial message spam - should be data mod
                if (engine->_currentLoadedMapId == MAP_EMERALD_ISLAND && _context.eventId >= 200 && _context.eventId <= 218) {
                    if (engine->_OE_transientVariables[_context.eventId - 200])
                        break;
                    engine->_OE_transientVariables[_context.eventId - 200] = 1;
                }

                initializeNPCDialogue(ir.data.npc_descr.npc_id, false);
            } else {
                bDialogueUI_InitializeActor_NPC_ID = ir.data.npc_descr.npc_id;
            }
            break;
        case EVENT_SetFacesBit:
            setFacesBit(ir.data.faces_bit_descr.cog, ir.data.faces_bit_descr.face_bit, ir.data.faces_bit_descr.is_on);
            break;
        case EVENT_ToggleActorFlag:
            Actor::toggleFlag(ir.data.actor_flag_descr.id, ir.data.actor_flag_descr.attr, ir.data.actor_flag_descr.is_set);
            break;
        case EVENT_RandomGoTo:
            return {EVT_FLOW_JUMP, ir.data.random_goto_descr.random_goto[grng->random(ir.data.random_goto_descr.random_goto_len)]};
        case EVENT_InputString:
            // Originally starting step was checked to ensure skipping this command when returning from dialogue.
            // Changed to using "step + 1" to go to next event
            //
            // TODO(Nik-RE-dev): this event is not used in MM7. In GrayFace's data it's called "Question" and must have additional arguments
            // that control where events executions must be continued on correct/incorrect input.
            assert(false);
#if 0
            game_ui_status_bar_event_string = levelString(ir.data.text_id);
            startBranchlessDialogue(EVENT_InputString, continuation(ir.step + 1));
#endif
            return {EVT_FLOW_STOP};
        case EVENT_StatusText:
            if (_context.source == EVT_SOURCE_GLOBAL) {
                if (!_context.objectPid) // An NPC topic.
                    current_npc_text = pNPCTopics[ir.data.text_id - 1].pText;
                if (!_context.duringMapLoad)
                    engine->_statusBar->setEvent(pNPCTopics[ir.data.text_id - 1].pText);
            } else {
                if (!_context.duringMapLoad)
                    engine->_statusBar->setEvent(levelString(ir.data.text_id));
            }
            break;
        case EVENT_ShowMessage:
            branchless_dialogue_str.clear();
            if (_context.source == EVT_SOURCE_GLOBAL) {
                current_npc_text = pNPCTopics[ir.data.text_id - 1].pText;
            } else {
                branchless_dialogue_str = levelString(ir.data.text_id);
            }
            break;
        case EVENT_OnTimer:
            // Trigger, must be skipped but can be encountered in vanilla
            return {EVT_FLOW_STOP};
        case EVENT_ToggleIndoorLight:
            pIndoor->toggleLight(ir.data.light_descr.light_id, ir.data.light_descr.is_enable);
            break;
        case EVENT_PressAnyKey:
            startBranchlessDialogue(EVENT_PressAnyKey, continuation(ir.step + 1));
            return {EVT_FLOW_YIELD};
        case EVENT_SummonItem:
            SpriteObject::dropItemAt(ir.data.summon_item_descr.sprite, Vec3f(ir.data.summon_item_descr.x, ir.data.summon_item_descr.y, ir.data.summon_item_descr.z),
                                     ir.data.summon_item_descr.speed, ir.data.summon_item_descr.count, ir.data.summon_item_descr.random_rotate);
            break;
        case EVENT_ForPartyMember:
            _who = ir.who;
            break;
        case EVENT_Jmp:
            return {EVT_FLOW_JUMP, ir.target_step};
        case EVENT_OnMapReload:
            // Trigger, must be skipped but can be encountered in vanilla
            return {EVT_FLOW_STOP};
        case EVENT_OnLongTimer:
            // Trigger, must be skipped but can be encountered in vanilla
            return {EVT_FLOW_STOP};
        case EVENT_SetNPCTopic:
        {
            NPCData *npc = &pNPCStats->pNPCData[ir.data.npc_topic_descr.npc_id];
            if (ir.data.npc_topic_descr.index == 0) npc->dialogue_1_evt_id = ir.data.npc_topic_descr.event_id;
            if (ir.data.npc_topic_descr.index == 1) npc->dialogue_2_evt_id = ir.data.npc_topic_descr.event_id;
            if (ir.data.npc_topic_descr.index == 2) npc->dialogue_3_evt_id = ir.data.npc_topic_descr.event_id;
            if (ir.data.npc_topic_descr.index == 3) npc->dialogue_4_evt_id = ir.data.npc_topic_descr.event_id;
            if (ir.data.npc_topic_descr.index == 4) npc->dialogue_5_evt_id = ir.data.npc_topic_descr.event_id;
            if (ir.data.npc_topic_descr.index == 5) npc->dialogue_6_evt_id = ir.data.npc_topic_descr.event_id;
            if (ir.data.npc_topic_descr.npc_id == 8) {
                if (ir.data.npc_topic_descr.event_id == 78) {
                    houseDialogueGoBack();
                    window_SpeakInHouse = nullptr;
                    if (enterHouse(HOUSE_DARK_GUILD_PIT)) {
                        createHouseUI(HOUSE_DARK_GUILD_PIT);
                        current_npc_text = pNPCTopics[90].pText;
                    }
                }
            }
            break;
        }
        case EVENT_MoveNPC:
            pNPCStats->pNPCData[ir.data.npc_move_descr.npc_id].house = ir.data.npc_move_descr.location_id;
            // TODO(Nik-RE-dev): Looks like it's artifact of MM6
#if 0
            if (window_SpeakInHouse) {
                if (window_SpeakInHouse->houseId() == HOUSE_BODY_GUILD_MASTER_ERATHIA) {
                    houseDialogueGoBack();
                    pMediaPlayer->Unload();
                    window_SpeakInHouse->Release();
                    if (enterHouse(HOUSE_BODY_GUILD_MASTER_ERATHIA)) {
                        pAudioPlayer->playUISound(SOUND_Invalid);
                        window_SpeakInHouse = new GUIWindow_House({0, 0}, render->GetRenderDimensions(), HOUSE_BODY_GUILD_MASTER_ERATHIA, "");
                        window_SpeakInHouse->DeleteButtons();
                    }
                }
            }
#endif
            break;
        case EVENT_GiveItem:
        {
            Item item;
            item.Reset();
            pItemTable->generateItem(ir.data.give_item_descr.treasure_level, ir.data.give_item_descr.treasure_type, &item);
            if (ir.data.give_item_descr.item_id != ITEM_NULL)
                item.itemId = ir.data.give_item_descr.item_id;
            pParty->setHoldingItem(item);
            break;
        }
        case EVENT_ChangeEvent:
        {
            // The operand is the absolute id of the global event to run on the next click, and the byte in decorVars
            // stores it relative to the dispatch base of 380. The -124 is -380 folded through the mod-256 store.
            // TODO(captainurist): spell it as -380.
            LevelDecoration &decoration = pLevelDecorations[_context.objectPid.id()];
            if (ir.data.event_id) {
                engine->_persistentVariables.decorVars[decoration.eventVarId] = ir.data.event_id - 124;
            } else {
                engine->_persistentVariables.decorVars[decoration.eventVarId] = 0;
                decoration.uFlags |= LEVEL_DECORATION_INVISIBLE;
            }
            break;
        }
        case EVENT_CheckSkill: {
            assert(_who != CHOOSE_PARTY); // TODO(Nik-RE-dev): original code for this option is dubious
            const auto &check = ir.data.check_skill_descr;
            for (Character &character : iterateCharacters(_who, grng)) {
                CombinedSkillValue val = character.getSkillValue(check.skill_type);
                // TODO(captainurist): == for mastery is wrong, a grandmaster should pass a check for master. Vanilla
                //                     compares masteries exactly too, and shipped scripts only ever check for grandmaster.
                if (val.level() >= check.skill_level && (check.skill_mastery == MASTERY_NONE || val.mastery() == check.skill_mastery))
                    return {EVT_FLOW_JUMP, ir.target_step};
            }
            break;
        }
        case EVENT_SetNPCGroupNews:
            pNPCStats->pGroups[ir.data.npc_groups_descr.groups_id] = ir.data.npc_groups_descr.group;
            break;
        case EVENT_SetActorGroup:
            // TODO: enconunter and process
            assert(false);
#if 0
            *(&pActors[0].uGroup + 0x11000000 * _evt->v8 +
              209 * (_evt->v5 +
                     ((_evt->v6 + ((unsigned)_evt->v7 << 8)) << 8))) =
                EVT_DWORD(_evt->v9);
#endif
            break;
        case EVENT_NPCSetItem:
            npcSetItem(ir.data.npc_item_descr.id, ir.data.npc_item_descr.item, ir.data.npc_item_descr.is_give);
            break;
        case EVENT_SetNPCGreeting:
            pNPCStats->pNPCData[ir.data.npc_descr.npc_id].flags &= ~NPC_GREETED_FIRST;
            pNPCStats->pNPCData[ir.data.npc_descr.npc_id].flags &= ~NPC_GREETED_SECOND;
            pNPCStats->pNPCData[ir.data.npc_descr.npc_id].greetingIndex = ir.data.npc_descr.greeting;
            break;
        case EVENT_IsActorKilled:
            if (Actor::isActorKilled(ir.data.actor_descr.policy, ir.data.actor_descr.param, ir.data.actor_descr.num))
                return {EVT_FLOW_JUMP, ir.target_step};
            break;
        case EVENT_OnMapLeave:
            // Trigger, must be skipped but can be encountered in vanilla
            return {EVT_FLOW_STOP};
        case EVENT_ChangeGroup:
            // TODO: enconunter and process
            assert(false);
#if 0
            v38 = EVT_DWORD(_evt->v5);
            v39 = EVT_DWORD(_evt->v9);
            for (unsigned actor_id = 0; actor_id < pActors.size(); actor_id++)
                if (pActors[actor_id].uGroup == v38)
                    pActors[actor_id].uGroup = v39;
#endif
            break;
        case EVENT_ChangeGroupAlly:
            // TODO: enconunter and process
            assert(false);
#if 0
            v42 = EVT_DWORD(_evt->v5);
            v43 = EVT_DWORD(_evt->v9);
            for (unsigned actor_id = 0; actor_id < pActors.size(); actor_id++)
                if (pActors[actor_id].uGroup == v42)
                    pActors[actor_id].uAlly = v43;
#endif
            break;
        case EVENT_CheckSeason:
            if (checkSeason(ir.data.season))
                return {EVT_FLOW_JUMP, ir.target_step};
            break;
        case EVENT_ToggleActorGroupFlag:
            toggleActorGroupFlag(ir.data.actor_flag_descr.id, ir.data.actor_flag_descr.attr, ir.data.actor_flag_descr.is_set);
            break;
        case EVENT_ToggleChestFlag:
            Chest::toggleFlag(ir.data.chest_flag_descr.chest_id, ir.data.chest_flag_descr.flag, ir.data.chest_flag_descr.is_set);
            break;
        case EVENT_CharacterAnimation:
            for (Character &character : iterateCharacters(ir.who, vrng))
                character.playReaction(ir.data.speech_id);
            break;
        case EVENT_SetActorItem:
            Actor::giveItem(ir.data.npc_item_descr.id, ir.data.npc_item_descr.item, ir.data.npc_item_descr.is_give);
            break;
        // None of these appear in MM7 data.
        case EVENT_OnDateTimer:
        case EVENT_EnableDateTimer:
        case EVENT_StopAnimation:
        case EVENT_CheckItemsCount:
        case EVENT_RemoveItems:
        case EVENT_SpecialJump:
        case EVENT_IsTotalBountyHuntingAwardInRange:
        case EVENT_IsNPCInParty:
            assert(false);
            break;
        default:
            break;
    }

    return {EVT_FLOW_NEXT};
}

int EvtInterpreter::executeStep(int step) {
    const EvtInstruction *ir = instructionAt(step);
    if (!ir)
        return -1;

    std::expected<EvtFlow, std::string> flow = executeInstruction(*ir);
    if (!flow) {
        logSkipped(*ir, flow.error());
        return asksPlayer(*ir) ? -1 : step + 1; // What follows a question is for a player who said yes.
    }

    switch (flow->type) {
    default: assert(false); [[fallthrough]];
    case EVT_FLOW_STOP:
    case EVT_FLOW_YIELD: return -1; // The dialogue the instruction opened holds the rest of the event.
    case EVT_FLOW_NEXT: return step + 1;
    case EVT_FLOW_JUMP: return flow->target;
    }
}

int EvtInterpreter::checkTopicStep(int step) {
    const EvtInstruction *ir = instructionAt(step);
    if (!ir)
        return -1;

    switch (ir->opcode) {
    case EVENT_Exit:
    case EVENT_EndCanShowDialogItem:
        return -1;
    case EVENT_OnCanShowDialogItemCmp:
        if (std::expected<void, std::string> check = checkInstruction(*ir); !check) {
            logSkipped(*ir, check.error());
            break;
        }
        for (Character &player : pParty->pCharacters)
            if (compareEvtVariable(player, ir->data.variable_descr.type, ir->data.variable_descr.value))
                return ir->target_step;
        break;
    case EVENT_SetCanShowDialogItem:
        _canShowTopic = ir->data.can_show_npc_dialogue;
        break;
    case EVENT_CanShowTopic_IsActorKilled:
        // TODO: enconunter and process
        assert(false);
#if 0
        if (Actor::isActorKilled(ir->data.actor_descr.policy, ir->data.actor_descr.param, ir->data.actor_descr.num))
            return ir->target_step;
#endif
        break;
    default:
        break;
    }
    return step + 1;
}

EvtContinuation EvtInterpreter::continuation(int step) {
    _context.duringMapLoad = false; // The loading screen is gone by the time the dialogue closes.
    return EvtContinuation(_context, step);
}

std::expected<void, std::string> EvtInterpreter::checkInstruction(const EvtInstruction &ir) const {
    auto isIndex = [](int index, const auto &table) { return index >= 0 && index < std::ssize(table); };
    auto known = [](bool isKnown, std::string_view what, const auto &value) -> std::expected<void, std::string> {
        if (isKnown)
            return {};
        return std::unexpected(fmt::format("there is no {} {}", what, value));
    };
    auto checkNpc = [&](int npc) { return known(isIndex(npc, pNPCStats->pNPCData), "NPC", npc); };
    auto checkChest = [&](int chest) { return known(isIndex(chest, vChests), "chest", chest); };

    if (!isKnownTarget(ir.who))
        return known(false, "player", std::to_underlying(ir.who));
    if (isEventWaiting() && (asksPlayer(ir) || ir.opcode == EVENT_SpeakNPC || ir.opcode == EVENT_SpeakInHouse))
        return std::unexpected("another event is waiting for the player's answer");

    const auto &data = ir.data;
    switch (ir.opcode) {
    case EVENT_SpeakInHouse: {
        bool isEnding = data.house_id == HOUSE_THRONEROOM_WIN_GOOD || data.house_id == HOUSE_THRONEROOM_WIN_EVIL;
        return known(isEnding || houseTable.indices().contains(data.house_id), "house", std::to_underlying(data.house_id));
    }
    case EVENT_MoveToMap:
        if (namesMap(ir.str) && std::ranges::find(pMapTable->pInfos, ascii::toLower(ir.str), &MapData::fileName) == pMapTable->pInfos.end())
            return std::unexpected(fmt::format("there is no map '{}'", ir.str));
        return known(isIndex(data.move_map_descr.exit_pic_id, pHouse_ExitPictures), "exit picture", data.move_map_descr.exit_pic_id);
    case EVENT_OpenChest:
        return checkChest(data.chest_id);
    case EVENT_ToggleChestFlag:
        return checkChest(data.chest_flag_descr.chest_id);
    case EVENT_ShowFace:
        return known(pPortraitFrameTable->animationDuration(data.portrait_id) != 0_ticks, "face animation", std::to_underlying(data.portrait_id));
    case EVENT_SummonMonsters:
        return known(isIndex(data.monster_descr.uniqueNameIndex, pMonsterStats->uniqueNames), "unique name", data.monster_descr.uniqueNameIndex);
    case EVENT_IsActorKilled:
        if (data.actor_descr.policy != KILL_CHECK_ACTORID)
            return {};
        return known(isIndex(data.actor_descr.param, pActors), "actor", data.actor_descr.param);
    case EVENT_SpeakNPC:
        return checkNpc(data.npc_descr.npc_id);
    case EVENT_MoveNPC:
        return checkNpc(data.npc_move_descr.npc_id);
    case EVENT_SetNPCGreeting:
        return checkNpc(data.npc_descr.npc_id).and_then([&] {
            return known(isIndex(data.npc_descr.greeting, pNPCStats->pNPCGreetings), "greeting", data.npc_descr.greeting);
        });
    case EVENT_SetNPCTopic:
        return checkNpc(data.npc_topic_descr.npc_id).and_then([&] {
            return known(isIndex(data.npc_topic_descr.event_id, pNPCTopics), "topic", data.npc_topic_descr.event_id);
        });
    case EVENT_SetNPCGroupNews:
        return known(isIndex(data.npc_groups_descr.groups_id, pNPCStats->pGroups), "NPC group", data.npc_groups_descr.groups_id).and_then([&] {
            return known(isIndex(data.npc_groups_descr.group, pNPCStats->pCatchPhrases), "news", data.npc_groups_descr.group);
        });
    case EVENT_ChangeEvent:
        if (_context.objectPid.type() != OBJECT_Decoration || pLevelDecorations[_context.objectPid.id()].uEventID ||
            !pLevelDecorations[_context.objectPid.id()].IsInteractive()) // The others have no byte in `decorVars`.
            return std::unexpected("only a decoration without an event of the map can change its event");

        // A byte holds the ids from 380 to 635, and 380 would be the 0 of a decoration that is gone. The non-zero ids
        // of MM6 and MM7 are in [383, 443]. MM8 uses 268-289 and 531-570, and its engine maps them piecewise - states
        // 0-21 are events 268-289, states 23-62 are events 531-570, everything else passes through unchanged. Read out
        // of the PS2 SLPS_250.31 binary at 0xa33e0 and 0xa3418, the PC MM8.exe is presumed to match.
        // TODO(captainurist): make the state<->event mapping per-game before feeding MM8 data through here.
        return known(!data.event_id || (data.event_id >= 381 && data.event_id <= 635), "decoration event", data.event_id);
    case EVENT_StatusText:
    case EVENT_ShowMessage:
        if (_context.source != EVT_SOURCE_GLOBAL)
            return {};
        return known(isIndex(data.text_id - 1, pNPCTopics), "topic text", data.text_id);
    case EVENT_CheckSkill:
        if (_who == CHOOSE_PARTY)
            return std::unexpected("a skill check takes one player, not the whole party");
        return {};
    case EVENT_Compare:
    case EVENT_OnCanShowDialogItemCmp:
    case EVENT_Set:
    case EVENT_Add:
    case EVENT_Subtract:
        if (isEvtVariableValueValid(ir.opcode, data.variable_descr.type, data.variable_descr.value))
            return {};
        return std::unexpected(fmt::format("value {} is out of range for evt variable {}", data.variable_descr.value,
                                           std::to_underlying(data.variable_descr.type)));
    default:
        return {};
    }
}

void EvtInterpreter::logSkipped(const EvtInstruction &ir, std::string_view reason) const {
    MM_ERROR("Skipping step {} of evt event {}, {}", ir.step, _context.eventId, reason);
}

const EvtInstruction *EvtInterpreter::instructionAt(int step) const {
    auto pos = std::ranges::find(_instructions, step, &EvtInstruction::step);
    return pos == _instructions.end() ? nullptr : &*pos;
}
