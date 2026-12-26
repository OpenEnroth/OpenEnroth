#pragma once

#include <array>
#include <vector>

#include "Engine/Objects/ItemEnums.h"

#include "GUI/GUIDialogues.h"

struct ShopItemVariation {
    ItemTreasureLevel treasureLevel;
    std::array<RandomItemType, 4> itemClass;
};

void addUniqueItemClasses(const ShopItemVariation &variation, std::vector<RandomItemType> &set);

DialogueId getSkillLearnDialogueForItemClass(RandomItemType itemClass);
