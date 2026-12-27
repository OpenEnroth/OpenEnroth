#include "Interaction.h"

#include <cassert>
#include <string>

#include "Engine/Engine.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "GUI/GUIEnums.h"
#include "GUI/Screens/BranchlessDialogueScreen.h"
#include "GUI/Screens/DialogueScreen.h"
#include "GUI/Screens/OpenScreens.h"
#include "GUI/Widgets/StatusBar.h"

#include "Library/Logger/Logger.h"

std::string objectHint(const Vis_PIDAndDepth &object) {
    bool isInReach = object.depth < engine->config->gameplay.MouseInteractionDepth.value();
    int id = object.pid.id();
    switch (object.pid.type()) {
      case OBJECT_Sprite: {
        const SpriteObject &sprite = pSpriteObjects[id];
        if (pObjectTable->pObjects[sprite.uObjectDescID].uFlags & OBJECT_DESC_UNPICKABLE)
            return {};
        std::string name = sprite.containing_item.GetDisplayName();
        return isInReach && pParty->pPickedItem.itemId == ITEM_NULL ? localization->format(LSTR_GET_S, name) : name;
      }
      case OBJECT_Decoration: {
        const LevelDecoration &decoration = pLevelDecorations[id];
        if (decoration.uEventID)
            return getEventHintString(decoration.uEventID);
        if (decoration.IsInteractive())
            return pNPCTopics[engine->_persistentVariables.decorVars[decoration.eventVarId] + 380].pTopic; // 380 is the MM7 dispatch base, see EVENT_ChangeEvent.
        return pDecorationTable->decoration(decoration.uDecorationDescID)->hint;
      }
      case OBJECT_Face: {
        if (!isInReach)
            return {};
        int eventId = 0;
        if (uCurrentlyLoadedLevelType != LEVEL_INDOOR) {
            eventId = pOutdoor->faces[id].eventId;
        } else if (pIndoor->faces[id].attributes & FACE_INDICATE) {
            eventId = pIndoor->faces[id].eventId;
        }
        return eventId ? getEventHintString(eventId) : std::string();
      }
      case OBJECT_Actor:
        return pActors[id].GetDisplayName();
      default:
        return {};
    }
}

void ItemInteraction(int item_id) {
    if (pItemTable->items[pSpriteObjects[item_id].containing_item.itemId].type == ITEM_TYPE_GOLD) {
        pParty->partyFindsGold(pSpriteObjects[item_id].containing_item.goldAmount, GOLD_RECEIVE_SHARE);
    } else {
        if (pParty->pPickedItem.itemId != ITEM_NULL)
            return;

        engine->_statusBar->setEvent(LSTR_YOU_FOUND_AN_ITEM_S, pItemTable->items[pSpriteObjects[item_id].containing_item.itemId].unidentifiedName);

        // TODO(captainurist): #mm6 remnant. MM6 sets bits 184 and 185 when the party picks up the Devil Plans (506) and the
        //                     Dragon Claw (455), the seer's quest items. Vanilla MM7 kept the code with MM7's items 506
        //                     and 455, while its scripts use these bits for the Harmondale raid.
        if (pSpriteObjects[item_id].containing_item.itemId == ITEM_ARTIFACT_SPLITTER)
            pParty->_questBits.set(QBIT_CASTLE_HARMONDALE_RAIDERS_KILLED);
        if (pSpriteObjects[item_id].containing_item.itemId == ITEM_SPELLBOOK_REMOVE_FEAR)
            pParty->_questBits.set(QBIT_HARMONDALE_RAIDERS_KILLED);
        if (!pParty->addItemToParty(&pSpriteObjects[item_id].containing_item))
            pParty->setHoldingItem(pSpriteObjects[item_id].containing_item);
    }
    SpriteObject::Remove(item_id);
}

bool CanInteractWithActor(int id) {
    return pActors[id].GetActorsRelation(0) == HOSTILITY_FRIENDLY && pActors[id].ActorFriend() && pActors[id].CanAct();
}

void InteractWithActor(int id) {
    assert(CanInteractWithActor(id));

    Actor::AI_FaceObject(id, Pid::character(0), 0);
    if (pActors[id].npcId) {
        startActorDialogue(id);
    } else if (pNPCStats->pGroups[pActors[id].group]) {
        if (!pNPCStats->pCatchPhrases[pNPCStats->pGroups[pActors[id].group]].empty()) {
            branchless_dialogue_str = pNPCStats->pCatchPhrases[pNPCStats->pGroups[pActors[id].group]];
            startBranchlessDialogue(EVENT_Invalid, std::nullopt);
        }
    }
}

void DecorationInteraction(int id, Pid pid) {
    if (pLevelDecorations[id].uEventID) {
        runEvent(EvtContext(EVT_SOURCE_MAP, pLevelDecorations[id].uEventID, pid));
        pLevelDecorations[id].uFlags |= LEVEL_DECORATION_VISIBLE_ON_MAP;
    } else if (pLevelDecorations[id].IsInteractive()) {
        int eventId = engine->_persistentVariables.decorVars[pLevelDecorations[id].eventVarId] + 380; // 380 is the MM7 dispatch base, see EVENT_ChangeEvent.
        runEvent(EvtContext(EVT_SOURCE_GLOBAL, eventId, pid));
    }
}

//----- (0046A334) --------------------------------------------------------
void DoInteractionWithTopmostZObject(Pid pid) {
    auto id = pid.id();
    auto type = pid.type();

    // was SCREEN_BRANCHLESS_NPC_DIALOG
    if (currentScreenType() != SCREEN_GAME)
        return;

    switch (type) {
        case OBJECT_Sprite: { // take the item
            if (id >= pSpriteObjects.size() || pSpriteObjects[id].IsUnpickable() || !pSpriteObjects[id].uObjectDescID)
                return;

            ItemInteraction(id);
            break;
        }

        case OBJECT_Actor:
            if (pActors[id].aiState == Dying || pActors[id].aiState == Materializing)
                return;
            if (pActors[id].aiState == Dead) {
                pActors[id].LootActor();
            } else if (CanInteractWithActor(id)) {
                if (pParty->hasActiveCharacter()) {
                    InteractWithActor(id);
                } else {
                    engine->_statusBar->setEvent(LSTR_NOBODY_IS_IN_CONDITION);
                }
            }
            break;

        case OBJECT_Decoration:
            if (pParty->hasActiveCharacter()) {
                DecorationInteraction(id, pid);
            } else {
                engine->_statusBar->setEvent(LSTR_NOBODY_IS_IN_CONDITION);
            }
            break;

        case OBJECT_Face: {
            const BLVFace &face = uCurrentlyLoadedLevelType == LEVEL_OUTDOOR ? pOutdoor->faces[id] : pIndoor->faces[id];

            if (!face.Clickable()) {
                engine->_statusBar->nothingHere();
                return;
            }
            if (face.attributes & FACE_EVENT_IS_HINT || face.eventId == 0)
                return;

            if (pParty->hasActiveCharacter()) {
                runEvent(EvtContext(EVT_SOURCE_MAP, face.eventId, pid));
            } else {
                engine->_statusBar->setEvent(LSTR_NOBODY_IS_IN_CONDITION);
            }
            break;
        }

        default:
            MM_WARNING("Warning: Invalid ID reached!");
            break;
    }
}

//----- (0046A14B) --------------------------------------------------------
void interactWithPickedObject() {
    Pid pid = engine->PickKeyboard(engine->config->gameplay.KeyboardInteractionDepth.value(),
                                    &vis_decoration_noevent_filter, &vis_door_filter).pid;
    if (pid)
        DoInteractionWithTopmostZObject(pid);
}

static bool canActiveCharacterActNow() {
    if (!pParty->hasActiveCharacter())
        return false;
    if (!pParty->bTurnBasedModeOn)
        return true;
    return pTurnEngine->turn_stage != TE_WAIT && pTurnEngine->turn_stage != TE_MOVEMENT &&
           !(pTurnEngine->flags & TE_HAVE_PENDING_ACTIONS);
}

void attackWithActiveCharacter() {
    if (canActiveCharacterActNow())
        Character::_42ECB5_CharacterAttacksActor();
}

void stealFromActor(int actorId) {
    if (!canActiveCharacterActNow())
        return;
    if (pActors[actorId].aiState == AIState::Dead) {
        pActors[actorId].LootActor();
    } else {
        Actor::StealFrom(actorId);
    }
}
