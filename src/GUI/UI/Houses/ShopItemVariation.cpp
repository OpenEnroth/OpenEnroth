#include "ShopItemVariation.h"

#include <algorithm>
#include <vector>

void addUniqueItemClasses(const ShopItemVariation &variation, std::vector<RandomItemType> &set) {
    for (RandomItemType itemClass : variation.itemClass)
        if (std::find(set.begin(), set.end(), itemClass) == set.end())
            set.push_back(itemClass);
}

DialogueId getSkillLearnDialogueForItemClass(RandomItemType itemClass) {
    switch (itemClass) {
      case RANDOM_ITEM_SWORD:
        return DIALOGUE_LEARN_SWORD;
      case RANDOM_ITEM_DAGGER:
        return DIALOGUE_LEARN_DAGGER;
      case RANDOM_ITEM_AXE:
        return DIALOGUE_LEARN_AXE;
      case RANDOM_ITEM_SPEAR:
        return DIALOGUE_LEARN_SPEAR;
      case RANDOM_ITEM_BOW:
        return DIALOGUE_LEARN_BOW;
      case RANDOM_ITEM_MACE:
        return DIALOGUE_LEARN_MACE;
      case RANDOM_ITEM_STAFF:
        return DIALOGUE_LEARN_STAFF;
      case RANDOM_ITEM_LEATHER_ARMOR:
        return DIALOGUE_LEARN_LEATHER;
      case RANDOM_ITEM_CHAIN_ARMOR:
        return DIALOGUE_LEARN_CHAIN;
      case RANDOM_ITEM_PLATE_ARMOR:
        return DIALOGUE_LEARN_PLATE;
      case RANDOM_ITEM_SHIELD:
        return DIALOGUE_LEARN_SHIELD;
      default:
        return DIALOGUE_NULL;
    }
}
