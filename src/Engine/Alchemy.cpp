#include "Alchemy.h"

#include <algorithm>
#include <utility>

#include "Engine/Engine.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/ItemEnumFunctions.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"

#include "GUI/GUIWindow.h"
#include "GUI/Screens/OpenScreens.h"
#include "GUI/Widgets/ItemGrid.h"
#include "GUI/Widgets/StatusBar.h"

#include "Media/Audio/AudioPlayer.h"

/**
 * @param potion                        Result of a mixture.
 * @param mastery                       Alchemy mastery of the character who mixes it.
 * @return                              How badly the mixture explodes, from 1 to 4, or 0 if it doesn't.
 */
static int explosionLevel(ItemId potion, Mastery mastery) {
    if (!isPotion(potion))
        return std::to_underlying(potion); // The table of mixtures has the level in place of a potion.
    if (potion >= ITEM_POTION_CURE_DISEASE && potion <= ITEM_POTION_AWAKEN && mastery == MASTERY_NONE)
        return 1;
    if (potion >= ITEM_POTION_HASTE && potion <= ITEM_POTION_CURE_INSANITY && mastery <= MASTERY_NOVICE)
        return 2;
    if (potion >= ITEM_POTION_MIGHT_BOOST && potion <= ITEM_POTION_BODY_RESISTANCE && mastery <= MASTERY_EXPERT)
        return 3;
    if (potion >= ITEM_POTION_STONE_TO_FLESH && mastery <= MASTERY_MASTER)
        return 4;
    return 0;
}

static void explode(InventoryEntry entry, int level) {
    Character &character = pParty->activeCharacter();
    character.inventory.take(entry);

    if (level == 1) {
        character.receiveDamage(grng->random(11) + 10, DAMAGE_FIRE);
    } else if (level == 2) {
        character.receiveDamage(grng->random(71) + 30, DAMAGE_FIRE);
        character.ItemsPotionDmgBreak(1); // Break 1.
    } else if (level == 3) {
        character.receiveDamage(grng->random(201) + 50, DAMAGE_FIRE);
        character.ItemsPotionDmgBreak(5); // Break 5.
    } else {
        character.SetCondition(CONDITION_ERADICATED, 0);
        character.ItemsPotionDmgBreak(0); // Break everything.
    }

    pAudioPlayer->playUISound(SOUND_fireBall);
    Vec3f pos = pParty->pos + Vec3f(0, 0, pParty->eyeLevel) + Vec3f::fromPolar(64, pParty->_viewYaw, pParty->_viewPitch);
    SpriteObject::dropItemAt(SPRITE_SPELL_FIRE_FIREBALL_IMPACT, pos, 0);
    if (character.CanAct())
        character.playReaction(SPEECH_POTION_EXPLODE);
    engine->_statusBar->setEvent(LSTR_OOOPS);
    pParty->takeHoldingItem();
    escapeTopScreen();
}

/**
 * Mixes the held potion with another one, which can blow up.
 *
 * @param entry                         Potion to mix it with.
 * @return                              False for two of the same potion, which don't mix.
 */
static bool mixPotions(InventoryEntry entry) {
    Character &character = pParty->activeCharacter();
    const Item &held = pParty->pPickedItem;
    ItemId first = entry->itemId;
    ItemId second = held.itemId;

    ItemId result = ITEM_POTION_CATALYST;
    if (first != ITEM_POTION_CATALYST && second != ITEM_POTION_CATALYST)
        result = pItemTable->potionCombination[second][first];
    if (result == ITEM_NULL)
        return false; // Two of the same potion.

    if (int level = explosionLevel(result, character.getActualSkillValue(SKILL_ALCHEMY).mastery())) {
        explode(entry, level);
        return true;
    }

    if (first == ITEM_POTION_CATALYST && second == ITEM_POTION_CATALYST) {
        entry->potionPower = std::max(entry->potionPower, held.potionPower);
    } else if (first == ITEM_POTION_CATALYST) { // A catalyst gives the other potion its power.
        entry->itemId = second;
    } else if (second == ITEM_POTION_CATALYST) {
        entry->potionPower = held.potionPower;
    } else {
        entry->itemId = result;
        entry->potionPower = (held.potionPower + entry->potionPower) / 2;
        // Can be zero even for a valid combination, when the resulting potion is of a lower grade than its components.
        // Example: "Cure Paralysis(white) + Cure Wounds(red) = Cure Wounds(red)".
        if (pItemTable->potionNotes[first][second] != 0)
            character.giveAutonote(pItemTable->potionNotes[first][second]);
    }
    if (!pItemTable->items[entry->itemId].identifyAndRepairDifficulty)
        entry->flags |= ITEM_IDENTIFIED;

    character.playReaction(SPEECH_POTION_SUCCESS);
    pParty->takeHoldingItem();
    Item bottle(ITEM_POTION_BOTTLE);
    bottle.flags = ITEM_IDENTIFIED;
    if (!character.inventory.tryAdd(bottle))
        pParty->setHoldingItem(bottle);
    return true;
}

/**
 * Recharges a wand with the held potion.
 *
 * @param entry                         Item under the mouse.
 * @return                              Whether the potion goes with the item, also when that only made an error sound.
 */
static bool rechargeWand(InventoryEntry entry) {
    if (!entry->isWand())
        return false;

    int maxChargesDecreasePercent = std::max(0, 70 - pParty->pPickedItem.potionPower);
    float invMaxChargesDecrease = (100 - maxChargesDecreasePercent) * 0.01;
    int newCharges = entry->maxCharges * invMaxChargesDecrease;
    if (newCharges <= entry->numCharges) { // The wand would lose charges.
        engine->_statusBar->setEvent(LSTR_WAND_ALREADY_CHARGED);
        pAudioPlayer->playUISound(SOUND_spellfail0201);
    } else {
        entry->maxCharges = entry->numCharges = newCharges;
        startEnchantmentAnimation(entry.get(), ITEM_AURA_EFFECT_GREEN);
        pAudioPlayer->playSpellSound(SPELL_WATER_RECHARGE_ITEM, false, SOUND_MODE_UI);
    }
    pParty->takeHoldingItem();
    return true;
}

/**
 * Hardens an item with the held potion.
 *
 * @param entry                         Item under the mouse.
 * @return                              Whether the potion goes with the item, also when that only made an error sound.
 */
static bool hardenItem(InventoryEntry entry) {
    if (entry->IsBroken() || isArtifact(entry->itemId)) {
        pAudioPlayer->playUISound(SOUND_error);
        return true;
    }
    if (!entry->isWeapon() && !entry->isPassiveEquipment() && !entry->isWand())
        return false;

    entry->flags |= ITEM_HARDENED;
    startEnchantmentAnimation(entry.get(), ITEM_AURA_EFFECT_RED);
    pAudioPlayer->playSpellSound(SPELL_WATER_ENCHANT_ITEM, false, SOUND_MODE_UI);
    pParty->takeHoldingItem();
    return true;
}

/**
 * Enchants a weapon for a while with the held potion.
 *
 * @param entry                         Item under the mouse.
 * @return                              Whether the potion goes with the item, also when that only made an error sound.
 */
static bool enchantWeapon(InventoryEntry entry) {
    if (entry->IsBroken() || isArtifact(entry->itemId) || entry->isPassiveEquipment() || entry->isWand() || isAncientWeapon(entry->itemId)) {
        pAudioPlayer->playUISound(SOUND_error);
        return true;
    }
    if (!entry->isWeapon())
        return false;
    entry->UpdateTempBonus(pParty->GetPlayingTime());
    if (entry->specialEnchantment != ITEM_ENCHANTMENT_NULL || entry->standardEnchantment) {
        pAudioPlayer->playUISound(SOUND_error);
        return true;
    }

    entry->specialEnchantment = potionEnchantment(pParty->pPickedItem.itemId);
    entry->enchantmentExpirationTime = pParty->GetPlayingTime() + Duration::fromMinutes(30 * pParty->pPickedItem.potionPower);
    entry->flags |= ITEM_TEMP_BONUS;
    startEnchantmentAnimation(entry.get(), ITEM_AURA_EFFECT_RED);
    pAudioPlayer->playSpellSound(SPELL_WATER_ENCHANT_ITEM, false, SOUND_MODE_UI);
    pParty->takeHoldingItem();
    return true;
}

/**
 * Makes a potion of the held reagent.
 *
 * @param entry                         Item under the mouse.
 * @return                              Whether it's an empty bottle.
 */
static bool brewPotion(InventoryEntry entry) {
    if (entry->itemId != ITEM_POTION_BOTTLE)
        return false;

    Character &character = pParty->activeCharacter();
    entry->potionPower = character.getActualSkillValue(SKILL_ALCHEMY).level() + pParty->pPickedItem.GetReagentPower();
    switch (pParty->pPickedItem.itemId) {
        case ITEM_REAGENT_WIDOWSWEEP_BERRIES:
        case ITEM_REAGENT_CRUSHED_ROSE_PETALS:
        case ITEM_REAGENT_VIAL_OF_TROLL_BLOOD:
        case ITEM_REAGENT_RUBY:
        case ITEM_REAGENT_DRAGONS_EYE:
            entry->itemId = ITEM_POTION_CURE_WOUNDS;
            break;
        case ITEM_REAGENT_PHIRNA_ROOT:
        case ITEM_REAGENT_METEORITE_FRAGMENT:
        case ITEM_REAGENT_HARPY_FEATHER:
        case ITEM_REAGENT_MOONSTONE:
        case ITEM_REAGENT_ELVISH_TOADSTOOL:
            entry->itemId = ITEM_POTION_MAGIC;
            break;
        case ITEM_REAGENT_POPPYSNAPS:
        case ITEM_REAGENT_FAE_DUST:
        case ITEM_REAGENT_SULFUR:
        case ITEM_REAGENT_GARNET:
        case ITEM_REAGENT_VIAL_OF_DEVIL_ICHOR:
            entry->itemId = ITEM_POTION_CURE_WEAKNESS;
            break;
        case ITEM_REAGENT_MUSHROOM:
        case ITEM_REAGENT_OBSIDIAN:
        case ITEM_REAGENT_VIAL_OF_OOZE_ENDOPLASM:
        case ITEM_REAGENT_MERCURY:
        case ITEM_REAGENT_PHILOSOPHERS_STONE:
            entry->itemId = ITEM_POTION_CATALYST;
            break;
        default:
            break;
    }

    character.playReaction(SPEECH_POTION_SUCCESS);
    pParty->takeHoldingItem();
    return true;
}

bool useHeldItemOn(InventoryEntry entry) {
    ItemId held = pParty->pPickedItem.itemId;
    if (held == ITEM_NULL || held == ITEM_POTION_BOTTLE || !pParty->activeCharacter().CanAct())
        return false;
    if (!pParty->activeCharacter().inventory.contains(entry))
        return false; // Another character became active since the last frame.
    if (isPotion(held) && isPotion(entry->itemId))
        return mixPotions(entry);
    if (held == ITEM_POTION_RECHARGE_ITEM)
        return rechargeWand(entry);
    if (held == ITEM_POTION_HARDEN_ITEM)
        return hardenItem(entry);
    if (isEnchantingPotion(held))
        return enchantWeapon(entry);
    if (isReagent(held))
        return brewPotion(entry);
    return false;
}
