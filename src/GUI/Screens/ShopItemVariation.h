#pragma once

#include <array>
#include <vector>

#include "Engine/Objects/ItemEnums.h"

#include "GUI/GUIDialogues.h"

/**
 * What a weapon or an armor shop has on a shelf.
 */
struct ShopItemVariation {
    ItemTreasureLevel treasureLevel; // Level that the items are generated at.
    std::array<RandomItemType, 4> itemClass; // Classes to pick from, the same one more than once to get it more often.
};

/**
 * @param variation                     What a shelf has.
 * @param[in,out] classes               List to add the classes to that it doesn't have yet.
 */
void addUniqueItemClasses(const ShopItemVariation &variation, std::vector<RandomItemType> *classes);

/**
 * @param itemClass                     Class of an item that a shop sells.
 * @return                              The topic that teaches the skill for it, or `DIALOGUE_NULL` when shops don't
 *                                      teach that.
 */
[[nodiscard]] DialogueId learnSkillTopic(RandomItemType itemClass);
