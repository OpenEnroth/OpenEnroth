#pragma once

#include <string>
#include <optional>

#include "Engine/Data/HouseEnums.h"
#include "Engine/Objects/ItemEnums.h"
#include "Engine/Objects/ItemEnumFunctions.h"
#include "Engine/Objects/CharacterEnums.h"
#include "Engine/MapEnums.h"

#include "Core/Time/Time.h"

#include "Library/Geometry/Size.h"

#include "Utility/IndexedArray.h"

class Character;

struct Item {
    static void PopulateSpecialBonusMap();
    static void PopulateArtifactBonusMap();

    void GetItemBonusArtifact(const Character *owner, Attribute attrToGet, int *bonusSum) const;
    void GetItemBonusSpecialEnchantment(const Character *owner, Attribute attrToGet, int *additiveBonus, int *halfSkillBonus) const;

    inline void ResetEnchantAnimation() { flags &= ~ITEM_ENCHANT_ANIMATION_MASK; }
    inline bool ItemEnchanted() const { // TODO(captainurist): rename to isGlowing(), this isn't about having an enchantment.
        return flags & ITEM_ENCHANT_ANIMATION_MASK;
    }
    inline bool AuraEffectRed() const {
        return (flags & ITEM_ENCHANT_ANIMATION_MASK) == ITEM_AURA_EFFECT_RED;
    }
    inline bool AuraEffectBlue() const {
        return (flags & ITEM_ENCHANT_ANIMATION_MASK) == ITEM_AURA_EFFECT_BLUE;
    }
    inline bool AuraEffectGreen() const {
        return (flags & ITEM_ENCHANT_ANIMATION_MASK) == ITEM_AURA_EFFECT_GREEN;
    }
    inline bool AuraEffectPurple() const {
        return (flags & ITEM_ENCHANT_ANIMATION_MASK) == ITEM_AURA_EFFECT_PURPLE;
    }

    inline bool IsBroken() const { return flags & ITEM_BROKEN; }
    inline void SetBroken() { flags |= ITEM_BROKEN; }
    inline void SetRepaired() { flags &= ~ITEM_BROKEN; }
    inline bool IsIdentified() const { return flags & ITEM_IDENTIFIED; }
    inline void SetIdentified() { flags |= ITEM_IDENTIFIED; }
    inline bool IsStolen() const { return flags & ITEM_STOLEN; }
    inline void SetStolen() { flags |= ITEM_STOLEN; }

    /**
     * @offset 0x4505CC
     */
    [[nodiscard]] bool GenerateArtifact();
    void generateGold(ItemTreasureLevel treasureLevel);

    /**
     * @offset 0x456442
     */
    int GetValue() const;

    /**
     * @offset 0x456499
     */
    std::string GetDisplayName() const;

    /**
     * @offset 0x4564B3
     */
    std::string GetIdentifiedName() const;

    /**
     * @offset 0x458260
     */
    void UpdateTempBonus(Time time);

    /**
     * @offset 0x402F07
     */
    void Reset();

    /**
     * @offset 0x439DF3
     */
    int _439DF3_get_additional_damage(DamageType *a2, bool *vampiyr);

    /**
     * @return                          Character skill needed to wear this item. Will return `CHARACTER_SKILL_MISC`
     *                                  for items that are not worn or don't have an associated skill (scrolls, gems,
     *                                  boots, potions, reagents, etc).
     */
    Skill skill() const;
    const std::string& GetIconName() const;
    uint8_t GetDamageDice() const;
    uint8_t GetDamageRoll() const;
    uint8_t GetDamageMod() const;
    int GetReagentPower() const;

    /**
     * @offset 0x4BDAAF
     */
    bool canSellRepairIdentifyAt(HouseId houseId);

    bool isGold() const {
        return type() == ITEM_TYPE_GOLD;
    }
    bool isShield() const {
        return type() == ITEM_TYPE_SHIELD;
    }
    bool isWand() const {
        return type() == ITEM_TYPE_WAND;
    }
    bool isPotion() const {
        return type() == ITEM_TYPE_POTION;
    }
    bool isBook() const {
        return type() == ITEM_TYPE_BOOK;
    }
    bool isReagent() const {
        return type() == ITEM_TYPE_REAGENT;
    }
    bool isSpellScroll() const {
        return type() == ITEM_TYPE_SPELL_SCROLL;
    }
    bool isMessageScroll() const {
        return type() == ITEM_TYPE_MESSAGE_SCROLL;
    }

    bool isMeleeWeapon() const {
        return type() == ITEM_TYPE_SINGLE_HANDED || type() == ITEM_TYPE_TWO_HANDED;
    }
    bool isWeapon() const {
        return ::isWeapon(type());
    }
    bool isArmor() const {
        return ::isArmor(type());
    }
    bool isPassiveEquipment() const {
        return ::isPassiveEquipment(type());
    }

    ItemType type() const;

    ItemRarity rarity() const;

    /**
     * @return                          This item's size in inventory slots.
     */
    Sizei inventorySize() const;

    /**
     * Does post-processing for items, filling in special enchantments for items that should have them, and potion power
     * and wand charges if those are not set.
     *
     * @param source                    Where the item is coming from. MM7 used different item generation code for items
     *                                  in chests / lying on the floor / carried by monsters.
     */
    void postGenerate(ItemSource source);

    /**
     * @return                          Whether the item will work if equipped. Must not be broken, and must have
     *                                  charges if it's a wand.
     */
    bool isFunctional() const;

    ItemId itemId = ITEM_NULL;
    int potionPower = 0; // Only for potions.
    int goldAmount = 0; // Only for gold.

    // TODO(captainurist): introduce ATTRIBUTE_NULL?
    std::optional<Attribute> standardEnchantment; // Standard (attribute) enchantment, if any.
    int standardEnchantmentStrength = 0; // Attribute enchantment strength - bonus value for the attribute.
    ItemEnchantment specialEnchantment = ITEM_ENCHANTMENT_NULL; // Special named enchantment, if any.
    int numCharges = 0; // Number of wand charges, wand disappears when this gets down to 0.
    int maxCharges = 0; // Max charges in a wand. This is used when recharging.
    ItemFlags flags = 0; // Item flags.
    int lichJarCharacterIndex = -1; // Only for full lich jars. 0-based index of the character whose earthly remains are stored in it.
                                    // Or whatever it is that's in the lich jar.
    Time enchantmentExpirationTime; // Enchantment expiration time, if this item is temporarily enchanted. Note that
                                    // both special and attribute enchantments can be temporary, but in MM7 we only have
                                    // special temporary enchantments.
};

/**
 * @offset 0x43C91D
 */
std::string GetItemTextureFilename(ItemId item_id, int index, int shoulder);

Segment<ItemTreasureLevel> RemapTreasureLevel(ItemTreasureLevel itemTreasureLevel, MapTreasureLevel mapTreasureLevel);

extern Item *ptr_50C9A4_ItemToEnchant;
