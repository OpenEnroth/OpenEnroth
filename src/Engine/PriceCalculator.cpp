#include <algorithm>

#include "Engine/PriceCalculator.h"

#include "Engine/Data/HouseData.h"
#include "Engine/GameType.h"
#include "Engine/Graphics/LocationFunctions.h"
#include "Engine/Objects/Item.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Party.h"

int PriceCalculator::baseItemIdentifyPrice(float priceMultiplier) {
    int baseCost = priceMultiplier * 50;

    if (baseCost < 1)  // min price
        baseCost = 1;

    return baseCost;
}

int PriceCalculator::baseItemRepairPrice(int realValue, float priceMultiplier) {
    int baseCost = realValue / (6.0f - priceMultiplier);

    if (baseCost < 1)  // min price
        baseCost = 1;

    return baseCost;
}

int PriceCalculator::baseItemBuyingPrice(int realValue, float priceMultiplier) {
    int baseCost = realValue * priceMultiplier;

    if (baseCost < 1)  // min price
        baseCost = 1;

    return baseCost;
}

int PriceCalculator::baseItemSellingPrice(int realValue, float priceMultiplier) {
    int baseCost = realValue / (priceMultiplier + 2.0f);

    if (baseCost < 1)  // min price
        baseCost = 1;

    return baseCost;
}

int PriceCalculator::itemRepairPriceForPlayer(const Character *player, int realValue, float priceMultiplier) {
    int baseCost = realValue / (6.0f - priceMultiplier);
    int actualCost = applyMerchantDiscount(player, baseCost);

    if (actualCost < baseCost / 3)  // min price
        actualCost = baseCost / 3;

    return std::max(1, actualCost);
}

int PriceCalculator::itemIdentificationPriceForPlayer(const Character *player, float priceMultiplier) {
    int baseCost = priceMultiplier * 50;
    int actualCost = applyMerchantDiscount(player, baseCost);

    if (actualCost < baseCost / 3)  // minimum price
        actualCost = baseCost / 3;

    return std::max(1, actualCost);
}

int PriceCalculator::itemBuyingPriceForPlayer(const Character *player, int realValue, float priceMultiplier) {
    int price = applyMerchantDiscount(player, realValue * priceMultiplier);

    if (price < realValue)  // price should always be at least item value
        price = realValue;

    return price;
}

int PriceCalculator::itemSellingPriceForPlayer(const Character *player, const Item &item, float priceMultiplier) {
    int realValue = item.GetValue();
    int result = static_cast<int>((realValue / (priceMultiplier + 2.0)) + realValue * playerMerchant(player) / 100.0);

    if (realValue) {
        // can't get less than 1 gold or more than item is actually worth
        result = std::clamp(result, 1, realValue);
    } else {
        // TODO(Nik-RE-dev): blaster price is 0 and we can sell it for 1 gold because of the code below, but this is probably not how it should work
        result = 1;
    }

    if (item.IsBroken())
        result = 1;

    return result;
}

int PriceCalculator::templeHealingCostForPlayer(const Character *player, float priceMultiplier) {
    Condition conditionIdx = player->GetMajorConditionIdx();  // get worst condition
    int conditionTimeMultiplier = 1;
    int baseConditionMultiplier = 1;  // condition good unless otherwise, base price for health and mana

    if (conditionIdx >= CONDITION_DEAD && conditionIdx <= CONDITION_ERADICATED) {  // dead, petri, erad - serious
        if (conditionIdx <= CONDITION_PETRIFIED) {
            baseConditionMultiplier = 5;  // dead or petri
        } else {
            baseConditionMultiplier = 10;  // erad
        }

        conditionTimeMultiplier = player->GetConditionDaysPassed(conditionIdx);
    } else if (conditionIdx < CONDITION_DEAD) {  // all other conditions
        // get worst afflicted time of any other condition
        int highestTimeMultiplier;
        for (int i = 0; i <= 13; i++) {
            highestTimeMultiplier = player->GetConditionDaysPassed(static_cast<Condition>(i));

            if (highestTimeMultiplier > conditionTimeMultiplier)
                conditionTimeMultiplier = highestTimeMultiplier;
        }
    }

    int result = ((double)conditionTimeMultiplier * baseConditionMultiplier * priceMultiplier);  // calc heal price

    // handle min-max costs
    result = std::clamp(result, 1, 10000);

    return result;
}

// mm8.exe's GetMerchantTotalSkill (0x49028F) multiplies only the base level, adds the Glamour and item bonuses after
// that, reads the location's reputation alone and does not cap the result.
static int playerMerchantMM8(const Character *player) {
    CombinedSkillValue merchantSkill = player->getActualSkillValue(SKILL_MERCHANT);

    if (merchantSkill.mastery() == MASTERY_GRANDMASTER) {
        return 100;
    }

    int rep = currentLocationInfo().reputation;

    if (merchantSkill.level() == 0) {
        return -rep;
    }

    int baseLevel = player->pActiveSkills[SKILL_MERCHANT].level();
    int multiplier = player->GetMultiplierForSkillLevel(SKILL_MERCHANT, 1, 2, 3, 5);
    int bonus = merchantSkill.level() - baseLevel;
    return multiplier * baseLevel + bonus + 7 - rep;
}

int PriceCalculator::playerMerchant(const Character *player) {
    if (gameType() == GAME_TYPE_MM8) {
        return playerMerchantMM8(player);
    }

    CombinedSkillValue merchantSkill = player->getActualSkillValue(SKILL_MERCHANT);
    int multiplier = player->GetMultiplierForSkillLevel(SKILL_MERCHANT, 1, 2, 3, 5);

    if (merchantSkill.mastery() == MASTERY_GRANDMASTER)  // gm merchant
        return 100;

    int rep = pParty->GetPartyReputation();
    int bonus = multiplier * merchantSkill.level();

    if (bonus == 0)  // no skill so trading on rep alone
        return -rep;

    return std::min(bonus - rep + 7, 100);
}

int PriceCalculator::applyMerchantDiscount(const Character *player, int goldAmount) {
    return goldAmount * (100 - playerMerchant(player)) / 100;
}

int PriceCalculator::applyMerchantDiscount(const Character *player, float goldAmount) {
    return goldAmount * (100 - playerMerchant(player)) / 100;
}

int PriceCalculator::skillLearningCostForPlayer(const Character *player, const HouseData &house) {
    bool isGuild = house.uType >= HOUSE_TYPE_FIRE_GUILD && house.uType <= HOUSE_TYPE_SELF_GUILD;
    // guilds use different multiplier for skill learning
    int baseTeachPrice = (isGuild ? house.fPriceMultiplier : house.flt_24) * 500.0;
    if (house.uType == HOUSE_TYPE_MERCENARY_GUILD)
        baseTeachPrice = 250;
    int effectivePrice = applyMerchantDiscount(player, baseTeachPrice);
    if (effectivePrice < baseTeachPrice / 3)
        effectivePrice = baseTeachPrice / 3;
    return effectivePrice;
}

int PriceCalculator::transportCostForPlayer(const Character *player, const HouseData &house) {
    // boats are 2 times pricier than stables
    int basePrice = house.uType == HOUSE_TYPE_STABLE ? 25 : 50;

    int price = applyMerchantDiscount(player, basePrice * house.fPriceMultiplier);
    if (price < basePrice / 3)
        price = basePrice / 3;
    return price;
}

int PriceCalculator::tavernRoomCostForPlayer(const Character *player, const HouseData &house) {
    float houseMult = house.fPriceMultiplier;

    int roomPrice = applyMerchantDiscount(player, houseMult * houseMult / 10), minRoomPrice = ((houseMult * houseMult) / 10) / 3;

    if (roomPrice < minRoomPrice)
        roomPrice = minRoomPrice;

    if (roomPrice <= 0)
        roomPrice = 1;

    return roomPrice;
}

namespace {
// Real MM8 taverns ("Type" == "Tavern") carry a 6-60 `fPriceMultiplier` "quality tier" -
// e.g. Pirate's Rest's 60 reproduces its documented 360-gold room exactly via the formula below.
// MM8's generic "The Adventurer's Inn" houses instead carry 1.5, the small scale MM8 uses for ship
// fares on this same shared column - below every real tavern's tier (minimum 6, "The Grog and
// Grub"), it rounds down to a single day of food, which the default new-game party (7 food) is
// already past, so the purchase is permanently a no-op. No MM8 source gives this house type its
// own tavern-quality tier, so this floor is a documented approximation, not a decompiled retail
// value: round enough above default starting food to be observably useful, and to price cleanly
// (10^3/100 = 10 gold flat) via the same formula real taverns already use unmodified.
constexpr float kGenericAdventurersInnFoodMultiplier = 10.0f;

float tavernFoodMultiplier(const HouseData &house) {
    return house.isGenericAdventurersInn
        ? std::max(house.fPriceMultiplier, kGenericAdventurersInnFoodMultiplier)
        : house.fPriceMultiplier;
}
} // namespace

int PriceCalculator::tavernFoodCostForPlayer(const Character *player, const HouseData &house) {
    float houseMult = tavernFoodMultiplier(house);

    int foodPrice = applyMerchantDiscount(player, static_cast<float>(std::pow(houseMult, 3) / 100)), minFoodPrice = std::pow(houseMult, 3) / 300;
    if (foodPrice < minFoodPrice)
        foodPrice = minFoodPrice;

    if (foodPrice <= 0)
        foodPrice = 1;
    return foodPrice;
}

int PriceCalculator::tavernFoodDaysForHouse(const HouseData &house) {
    return static_cast<int>(tavernFoodMultiplier(house));
}

int PriceCalculator::trainingCostForPlayer(const Character *player, const HouseData &house) {
    int trainPrice = 0;
    uint64_t expForNextLevel = 1000ull * player->uLevel * (player->uLevel + 1) / 2;
    if (player->experience >= expForNextLevel) { // can train
        int playerClassTier = classTierForClass(player->classType);
        int baseTrainPrice = player->uLevel * house.fPriceMultiplier * (double)playerClassTier;
        trainPrice = applyMerchantDiscount(player, baseTrainPrice);
        if (trainPrice < baseTrainPrice / 3)
            trainPrice = baseTrainPrice / 3;
    }
    return trainPrice;
}
