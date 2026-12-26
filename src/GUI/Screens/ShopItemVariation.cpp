#include "ShopItemVariation.h"

#include <algorithm>
#include <initializer_list>
#include <vector>

/**
 * @param itemClass                     Class of an item that a shop sells.
 * @return                              The topic that teaches the skill for it, or `DIALOGUE_NULL` when shops don't
 *                                      teach that.
 */
static DialogueId learnSkillTopic(RandomItemType itemClass) {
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

std::vector<DialogueId> learnableSkillTopics(std::initializer_list<ShopItemVariation> shelves) {
    std::vector<DialogueId> result;
    for (const ShopItemVariation &shelf : shelves) {
        for (RandomItemType itemClass : shelf.itemClass) {
            DialogueId topic = learnSkillTopic(itemClass);
            if (topic != DIALOGUE_NULL && !std::ranges::contains(result, topic))
                result.push_back(topic);
        }
    }
    return result;
}
