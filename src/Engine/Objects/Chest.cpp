#include "Engine/Objects/Chest.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <ranges>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/AssetsManager.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/Random/Random.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Item.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Party.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Tables/ChestTable.h"

#include "GUI/UI/UIChest.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/ItemGrid.h"

#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Logger/Logger.h"

std::vector<Chest> vChests;

static Vec3f faceCenter(Pid facePid) {
    bool outdoor = uCurrentlyLoadedLevelType == LEVEL_OUTDOOR;
    const std::vector<Vec3f> &vertices = outdoor ? pOutdoor->vertices : pIndoor->vertices;
    const BLVFace &face = outdoor ? pOutdoor->faces[facePid.id()] : pIndoor->faces[facePid.id()];
    auto points = face.vertexIds | std::views::transform([&](int vertexId) { return vertices[vertexId]; });
    return BBoxf::forPoints(points).center(); // Door faces move, and their stored bounding boxes span the whole travel.
}

/**
 * @param chestPoint                    Point on the chest to start from.
 * @return                              Where a trap on the chest explodes, between `chestPoint` and the party's eyes.
 *                                      That's halfway, but at most 256 units from `chestPoint`, and it moves no
 *                                      nearer than 64 to the eyes.
 */
static Vec3f trapExplosionPoint(Vec3f chestPoint) {
    Vec3f toEyes = pParty->pos + Vec3f(0, 0, pParty->eyeLevel) - chestPoint;
    float distance = toEyes.length();
    if (distance <= 64)
        return chestPoint;
    float step = std::min({distance / 2, 256.0f, distance - 64}); // Within 64 of the eyes, the sprite's bottom can be nearer than the near clip distance, and the renderer skips the sprite.
    return chestPoint + toEyes * (step / distance);
}

bool Chest::open(int uChestID, Pid objectPid) {
    bool flag_shout;
    SpriteId pSpriteID[4];
    SpriteObject pSpellObject;

    assert(uChestID < 20);
    if ((uChestID < 0) || (uChestID >= 20))
        return false;
    Chest *chest = &vChests[uChestID];

    if (!chest->Initialized() || engine->config->gameplay.ChestTryPlaceItems.value() == 1)
        Chest::PlaceItems(uChestID);

    if (!pParty->hasActiveCharacter())
        return false;
    flag_shout = false;
    if (chest->Trapped() && engine->_currentLoadedMapId != MAP_INVALID) {
        if (pParty->activeCharacter().GetDisarmTrap() < 2 * pMapTable->pInfos[engine->_currentLoadedMapId].disarmDifficulty) {
            pSpriteID[0] = SPRITE_TRAP_FIRE;
            pSpriteID[1] = SPRITE_TRAP_LIGHTNING;
            pSpriteID[2] = SPRITE_TRAP_COLD;
            pSpriteID[3] = SPRITE_TRAP_BODY;
            int pRandom = grng->random(4); // Not sure if this should be grng or vrng, so we'd rather err on the side of safety.
            int objId = objectPid.id();

            Vec3f chestPoint;
            if (objectPid.type() == OBJECT_Decoration) {
                chestPoint = pLevelDecorations[objId].vPosition +
                    Vec3f(0, 0, pDecorationTable->decoration(pLevelDecorations[objId].uDecorationDescID)->uDecorationHeight / 2);
            } else if (objectPid.type() == OBJECT_Face) {
                chestPoint = faceCenter(objectPid);
            }
            Vec3f explosionPoint = trapExplosionPoint(chestPoint);

            pSpellObject.containing_item.Reset();
            pSpellObject.spell_skill = MASTERY_NONE;
            pSpellObject.spell_level = 0;
            pSpellObject.uSpellID = SPELL_NONE;
            pSpellObject.field_54 = 0;
            pSpellObject.spriteId = pSpriteID[pRandom];
            pSpellObject.uObjectDescID = pObjectTable->ObjectIDByItemID(pSpellObject.spriteId);

            SpriteFrame *frame = pSpellObject.spriteFrame();
            pSpellObject.vPosition = explosionPoint;
            if (!(frame->flags & SPRITE_FRAME_CENTER))
                pSpellObject.vPosition.z -= frame->scale * frame->sprites[0]->height() / 2; // The renderer draws these up from their position.

            // TODO(captainurist): draw SPRITE_NO_Z_BUFFER sprites without the depth test, nothing reads the flag now.
            //                     A tall cabinet the party stands against can hide part of the explosion.
            pSpellObject.uAttributes = SPRITE_IGNORE_RANGE | SPRITE_NO_Z_BUFFER;
            pSpellObject.uSectorID = pIndoor->GetSector(explosionPoint); // The sprite's own position can sit under the floor.
            pSpellObject.timeSinceCreated = 0_ticks;
            pSpellObject.spell_caster_pid = Pid();
            pSpellObject.spell_target_pid = Pid();
            pSpellObject.uFacing = 0;
            pSpellObject.Create(0, 0, 0, 0);
            // TODO(Nik-RE-dev): chest is originator in this case
            pAudioPlayer->playSound(SOUND_fireBall, SOUND_MODE_UI);
            pSpellObject.explosionTraps();
            chest->flags &= ~CHEST_TRAPPED;
            if (pParty->hasActiveCharacter() && !OpenedTelekinesis)
                pParty->setDelayedReaction(SPEECH_TRAP_EXPLODED, pParty->activeCharacterIndex());
            OpenedTelekinesis = false;
            return false;
        }
        chest->flags &= ~CHEST_TRAPPED;
        flag_shout = true;
    }
    pAudioPlayer->playUISound(SOUND_openchest0101);
    if (flag_shout == true && !OpenedTelekinesis)
        pParty->activeCharacter().playReaction(SPEECH_TRAP_DISARMED);
    OpenedTelekinesis = false;

    pGUIWindow_CurrentChest = std::make_unique<GUIWindow_Chest>(uChestID);

    return true;
}

bool Chest::ChestUI_WritePointedObjectStatusString() {
    Chest *chest = &vChests[pGUIWindow_CurrentChest->chestId()];

    Pointi mousePos = mouse->position();
    // TODO(captainurist): need to use mouse->pickedItemOffset here?
    Pointi inventoryPos = mapToInventoryGrid(mousePos, chestTable[chest->chestTypeId].inventoryOffset);

    InventoryEntry entry = chest->inventory.entry(inventoryPos);
    if (entry) {
        engine->_statusBar->setPermanent(entry->GetDisplayName());
        uLastPointedObjectID = Pid::dummy();
        return 1;
    } else {
        return 0;
    }
}

void Chest::PlaceItems(int uChestID) { // only used for setup
    Chest &chest = vChests[uChestID];

    char chest_cells_map[144];

    int uChestArea = chestTable[chest.chestTypeId].size.w * chestTable[chest.chestTypeId].size.h;
    memset(chest_cells_map, 0, 144);
    // fill cell map at random positions
    for (int items_counter = 0; items_counter < uChestArea; ++items_counter) {
        // get random position in chest
        int random_chest_pos = 0;
        do {
            random_chest_pos = grng->random(256);
        } while (random_chest_pos >= uChestArea);
        // if this pos occupied move to next
        while (chest_cells_map[random_chest_pos]) {
            ++random_chest_pos;
            if (random_chest_pos == uChestArea) random_chest_pos = 0;
        }
        chest_cells_map[random_chest_pos] = items_counter;
    }

    Sizei chestSize = chest.inventory.gridSize();
    for (InventoryEntry entry : chest.inventory.entries()) {
        if (entry.zone() != INVENTORY_ZONE_STASH)
            continue;

        assert(!isRandomItem(entry->itemId) && "Checking that generated items are valid");

        Sizei itemSize = entry->inventorySize();
        for (int i = 0; i < uChestArea; i++) {
            Pointi pos(chest_cells_map[i] % chestSize.w, chest_cells_map[i] / chestSize.w);

            if (chest.inventory.canAdd(pos, itemSize)) {
                // TODO(captainurist): this is a weird place to call postGenerate, and we won't call it for items that
                //                     end up buried. But it's here b/c we don't want to break the traces, at least now.
                //                     Redo this properly and write a small test.
                entry->postGenerate(ITEM_SOURCE_CHEST);
                if (chest.flags & CHEST_OPENED)
                    entry->SetIdentified();
                entry = chest.inventory.add(pos, chest.inventory.take(entry));
                break;
            }
        }

        if (entry.zone() == INVENTORY_ZONE_STASH)
            MM_TRACE("Cannot place item with id {} in the chest!", std::to_underlying(entry->itemId));
    }

    chest.SetInitialized(true);
}

void Chest::toggleFlag(int uChestID, ChestFlag uFlag, bool bValue) {
    if (uChestID >= 0 && uChestID <= 19) {
        if (bValue) {
            vChests[uChestID].flags |= uFlag;
        } else {
            vChests[uChestID].flags &= ~uFlag;
        }
    }
}

void Chest::OnChestLeftClick() {
    int uChestID = pGUIWindow_CurrentChest->chestId();
    Chest *chest = &vChests[uChestID];

    Pointi mousePos = mouse->position();
    Pointi inventoryPos = mapToInventoryGrid(mousePos + mouse->pickedItemOffset, chestTable[chest->chestTypeId].inventoryOffset, &pParty->pPickedItem);

    if (pParty->pPickedItem.itemId != ITEM_NULL) {  // item held
        std::optional<Pointi> pos;
        if (chest->inventory.canAdd(inventoryPos, pParty->pPickedItem)) {
            pos = inventoryPos;
        } else {
            pos = chest->inventory.findSpace(pParty->pPickedItem);
        }

        if (pos) {
            chest->inventory.add(*pos, pParty->takeHoldingItem());
        } else {
            engine->_statusBar->setEvent(LSTR_THE_CHEST_IS_FULL);
            pAudioPlayer->playUISound(SOUND_error);
        }
    } else {
        if (InventoryEntry entry = chest->inventory.entry(inventoryPos)) {
            Item item = chest->inventory.take(entry);

            if (item.isGold()) {
                pParty->partyFindsGold(item.goldAmount, GOLD_RECEIVE_SHARE);
            } else {
                Pointi offset = mousePos + mouse->pickedItemOffset - chestTable[chest->chestTypeId].inventoryOffset - (inventoryPos * 32);

                std::shared_ptr<GraphicsImage> tex = assets->getIcon(item.GetIconName());
                offset -= Pointi(itemOffset(tex->width()), itemOffset(tex->height()));

                pParty->setHoldingItem(item, -offset);
            }

            if (engine->config->gameplay.ChestTryPlaceItems.value() == 2)
                Chest::PlaceItems(uChestID);
        }
    }
}

void Chest::GrabItem(bool all) {  // new function to grab items from chest using spacebar
    if (pParty->pPickedItem.itemId != ITEM_NULL || !pParty->hasActiveCharacter())
        return;

    int InventSlot;
    int grabcount = 0;
    int goldcount = 0;
    int goldamount = 0;
    bool packFull = false;

    int chestId = pGUIWindow_CurrentChest->chestId();
    Chest *chest = &vChests[chestId];

    for (InventoryEntry entry : chest->inventory.entries()) {
        if (entry->isGold()) {
            pParty->partyFindsGold(entry->goldAmount, GOLD_RECEIVE_SHARE);
            goldamount += entry->goldAmount;
            goldcount++;
        } else {
            Character *receiver = nullptr;
            std::optional<Pointi> pos;
            if (gameType() == GAME_TYPE_MM8) {  // active member first, then the rest of the party in turn
                for (int i = 0; i < pParty->activeCharacterCount() && !pos; i++) {
                    receiver = &pParty->pCharacters[(pParty->activeCharacterIndex() + i) % pParty->activeCharacterCount()];
                    pos = receiver->inventory.findSpace(*entry);
                }
            } else {
                receiver = &pParty->activeCharacter();
                pos = receiver->inventory.findSpace(*entry);
            }

            if (pos) {  // can place
                receiver->inventory.add(*pos, *entry);
                grabcount++;
                engine->_statusBar->setEvent(LSTR_YOU_FOUND_AN_ITEM_S, pItemTable->items[entry->itemId].unidentifiedName);
            } else {  // no room so set as holding item
                packFull = true;
                pParty->setHoldingItem(*entry);
                chest->inventory.take(entry);
                break;
            }
        }
        chest->inventory.take(entry);
        if (all == false)  // only grab 1 item
            break;
    }

    if (engine->config->gameplay.ChestTryPlaceItems.value() == 2)
        Chest::PlaceItems(chestId);

    if (packFull) {
        engine->_statusBar->setEvent(LSTR_PACK_IS_FULL);
        if (pParty->activeCharacter().CanAct()) {
            pParty->activeCharacter().playReaction(SPEECH_NO_ROOM);
        } else {
            pAudioPlayer->playUISound(SOUND_error);
        }
    } else if (grabcount > 1 || goldcount > 1) {  // found items
        engine->_statusBar->setEvent(fmt::format("You found {} item(s) and {} Gold!", grabcount, goldamount));
    } else if (grabcount == 0 && goldcount == 0) {
        engine->_statusBar->setEvent(LSTR_NOTHING_HERE);
    }
}

void GenerateItemsInChest() {
    MapData *mapData = &pMapTable->pInfos[engine->_currentLoadedMapId];
    for (int i = 0; i < 20; ++i) {
        for (InventoryEntry entry : vChests[i].inventory.entries()) {
            if (!isRandomItem(entry->itemId))
                continue;

            ItemTreasureLevel resultTreasureLevel = grng->randomSample(
                RemapTreasureLevel(randomItemTreasureLevel(entry->itemId), mapData->mapTreasureLevel));

            if (resultTreasureLevel == ITEM_TREASURE_LEVEL_7) {
                // TODO(captainurist): GenerateArtifact calls Reset on failure, this messes up inventory state. Rewrite properly.
                Item item;
                if (item.GenerateArtifact()) {
                    *entry = item;
                } else {
                    vChests[i].inventory.take(entry);
                }
                continue;
            }

            int itemCount = grng->randomInSegment(1, 5);
            for (int k = 0; k < itemCount; k++) {
                Item item;
                int whatToGenerateProb = grng->random(100);
                if (whatToGenerateProb < 20) {
                    // Do nothing.
                } else if (whatToGenerateProb < 60) {  // generate gold
                    item.generateGold(resultTreasureLevel);
                } else {
                    pItemTable->generateItem(resultTreasureLevel, RANDOM_ITEM_ANY, &item);
                }
                if (item.itemId != ITEM_NULL) {
                    if (entry) {
                        *entry = item;
                        entry = {};
                    } else {
                        vChests[i].inventory.stash(item);
                    }
                }
            }
            if (entry) // We didn't generate anything.
                vChests[i].inventory.take(entry);
        }
    }
}
