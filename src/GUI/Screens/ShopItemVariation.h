#pragma once

#include <array>
#include <initializer_list>
#include <vector>

#include "Engine/GUIDialogues.h"
#include "Engine/Objects/ItemEnums.h"

/**
 * What a weapon or an armor shop has on a shelf.
 */
struct ShopItemVariation {
    ItemTreasureLevel treasureLevel; // Level that the items are generated at.
    std::array<RandomItemType, 4> itemClass; // Classes to pick from, the same one more than once to get it more often.
};

/**
 * @param shelves                       What the shelves of a shop have.
 * @return                              The topics that teach the skills for the items on them, each one once.
 */
[[nodiscard]] std::vector<DialogueId> learnableSkillTopics(std::initializer_list<ShopItemVariation> shelves);
