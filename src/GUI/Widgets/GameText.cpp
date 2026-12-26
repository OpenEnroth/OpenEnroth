#include "GameText.h"

#include <array>
#include <cassert>
#include <string>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/Localization.h"
#include "Engine/Objects/Character.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/PriceCalculator.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/AwardTable.h"
#include "Engine/Tables/HouseTable.h"
#include "Engine/Tables/MapTable.h"
#include "Engine/Tables/NPCTable.h"

#include "Library/Color/ColorTable.h"

#include "Utility/String/Ascii.h"
#include "Utility/String/Format.h"

static constexpr std::array<int, 28> possibleAddressingAwardBits = {{
    1, 2, 3, 4, 5, 7, 32, 33, 36, 37, 38, 40, 41, 42, 43, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 60
}};

std::string MakeDateTimeString(Duration time) {
    CivilDuration d = time.toCivilDuration();

    std::string str;
    if (d.days) {
        auto day_str = localization->str(LSTR_DAYS);
        if (d.days <= 1) day_str = localization->str(LSTR_DAY_CAPITALIZED);

        str += fmt::format("{} {} ", d.days, day_str);
    }

    if (d.hours) {
        auto hour_str = localization->str(LSTR_HOURS);
        if (d.hours <= 1) hour_str = localization->str(LSTR_HOUR);

        str += fmt::format("{} {} ", d.hours, hour_str);
    }

    if (d.minutes && !d.days) {
        auto minute_str = localization->str(LSTR_MINUTES);
        if (d.minutes <= 1) minute_str = localization->str(LSTR_MINUTE);

        str += fmt::format("{} {} ", d.minutes, minute_str);
    }

    if (d.seconds && !d.hours && !d.days) {
        auto seconds_str = localization->str(LSTR_SECONDS);
        if (d.seconds <= 1) seconds_str = localization->str(LSTR_SECOND);

        str += fmt::format("{} {} ", d.seconds, seconds_str);
    }

    if (!str.empty() && str.back() == ' ')
        str.pop_back();

    return str;
}

std::string BuildDialogueString(std::string_view str, int uPlayerID, NPCData *npc, Item *item, HouseId houseId, ShopAction shopAction, Time *a6) {
    std::string v1;
    Character *pPlayer;       // ebx@3
    int v29;               // eax@68
    std::vector<AwardId> addressingBits;
    CivilTime time;
    std::string result;

    pPlayer = &pParty->pCharacters[uPlayerID];

    for (int i = 0, dst = 0; i < str.length(); ++i) {
        char c = str[i];  // skip through string till we find insertion point
        bool isCode = c == '%' && i + 2 < str.length() && ascii::isDigit(str[i + 1]) && ascii::isDigit(str[i + 2]);
        if (!isCode) {
            result += c;  // add char to result string
        } else {
            int mask = 10 * (int)(str[i + 1] - '0') + str[i + 2] - '0';  // mask tells what the gap needs filling with
            i += 2;

            switch (mask) {
            case 1:
                result += npc->name;
                break;
            case 2:
                result += pPlayer->name;
                i += 2;
                break;
            case 3:
            case 4:
                result += v1;
                break;
            case 5:
                time = pParty->GetPlayingTime().toCivilTime();
                if (time.hour >= 11 && time.hour < 20) {
                    result += localization->str(LSTR_DAY_LOWERCASE);
                } else if (time.hour >= 5 && time.hour < 11) {
                    result += localization->str(LSTR_MORNING);
                } else {
                    result += localization->str(LSTR_EVENING);
                }
                // TODO(captainurist): ^ and what about night?
                break;
            case 6:
                if (pPlayer->uSex == SEX_FEMALE) {
                    result += localization->str(LSTR_LADY_LOWERCASE);
                } else {
                    result += localization->str(LSTR_SIR_LOWERCASE);
                }
                break;
            case 7:
                if (pPlayer->uSex == SEX_FEMALE) {
                    result += localization->str(LSTR_LADY_CAPITALIZED);
                } else {
                    result += localization->str(LSTR_SIR_CAPITALIZED);
                }
                break;
            case 8:
                // #mm6 remnant, this code simply won't work in mm7, relevant bits don't look like they are related
                // to titles.
                assert(false);
                for (int bit : possibleAddressingAwardBits)
                    if (pPlayer->_achievedAwardsBits[static_cast<AwardId>(bit)])
                        addressingBits.push_back(static_cast<AwardId>(bit));
                if (!addressingBits.empty()) {
                    AwardId currentAddressingAwardBit = addressingBits[vrng->random(addressingBits.size())];
                    result += pAwards[currentAddressingAwardBit].pText;
                } else {
                    result += pNPCTopics[55].pText; // #mm6 remnant, in mm7 that's a dialogue text for Thieves to Rogues promotion.
                }
                break;
            case 9:
                if (npc->sex == SEX_FEMALE) {
                    result += localization->str(LSTR_HER);
                } else {
                    result += localization->str(LSTR_HIS);
                }
                break;
            case 10:
                if (pPlayer->uSex == SEX_FEMALE) {
                    result += localization->str(LSTR_LADY_CAPITALIZED);
                } else {
                    result += localization->str(LSTR_LORD);
                }
                break;
            case 11:
                result += GetReputationString(pParty->GetPartyReputation());
                break;
            case 12:
                result += GetReputationString(npc->rep);
                break;
            case 13:
                result += pNPCStats->sub_495366_MispronounceName(pPlayer->name[0], pPlayer->uSex);
                break;
            case 14:
                if (npc->sex == SEX_FEMALE) {
                    result += localization->str(LSTR_SISTER);
                } else {
                    result += localization->str(LSTR_BROTHER);
                }
                break;
            case 15:
                result += localization->str(LSTR_DAUGHTER);
                break;
            case 16:
                if (npc->sex == SEX_FEMALE) {
                    result += localization->str(LSTR_SISTER);
                } else {
                    result += localization->str(LSTR_BROTHER);
                }
                break;
            case 17:  // hired npc text
            {
                unsigned pay_percentage = pNPCStats->pProfessions[npc->profession].uHirePrice / 100;
                if (pay_percentage == 0) pay_percentage = 1;
                v1 = fmt::format("{}", pay_percentage);
                result += v1;
                break;
            }
            case 18:
            case 19:
            case 20:
            case 21:
            case 22:
            case 26:
                v1 = str.substr(i + 1, 2);
                if (v1.starts_with('0'))
                    v1 = v1.substr(1);
                result += v1;
                break;
            case 23:
                if (engine->_currentLoadedMapId != MAP_INVALID) {
                    result += pMapTable->pInfos[engine->_currentLoadedMapId].name;
                } else {
                    result += localization->str(LSTR_UNKNOWN);
                }
                break;

            case 24:  // item name
                v1 = fmt::format("{::}{}\f00000\n", colorTable.PaleCanary.tag(), item->GetDisplayName());
                result += v1;
                break;

            case 25:  // base prices
                switch (shopAction) {
                case SHOP_ACTION_INVALID:
                    assert(false);
                    [[fallthrough]];
                case SHOP_ACTION_BUY:
                    v29 = PriceCalculator::baseItemBuyingPrice(item->GetValue(), houseTable[houseId].fPriceMultiplier);
                    break;
                case SHOP_ACTION_SELL:
                    v29 = PriceCalculator::baseItemSellingPrice(item->GetValue(), houseTable[houseId].fPriceMultiplier);
                    break;
                case SHOP_ACTION_IDENTIFY:
                    v29 = PriceCalculator::baseItemIdentifyPrice(houseTable[houseId].fPriceMultiplier);
                    break;
                case SHOP_ACTION_REPAIR:
                    v29 = PriceCalculator::baseItemRepairPrice(item->GetValue(), houseTable[houseId].fPriceMultiplier);
                    break;
                case SHOP_ACTION_SELL_FOR_CHEAP:
                    v29 = PriceCalculator::baseItemSellingPrice(item->GetValue(), houseTable[houseId].fPriceMultiplier) / 2;
                    break;
                }
                v1 = fmt::format("{}", v29);
                result += v1;
                break;

            case 27:  // actual price
                v29 = PriceCalculator::itemBuyingPriceForPlayer(pPlayer, item->GetValue(), houseTable[houseId].fPriceMultiplier);
                if (shopAction == SHOP_ACTION_SELL) {
                    v29 = PriceCalculator::itemSellingPriceForPlayer(pPlayer, *item, houseTable[houseId].fPriceMultiplier);
                    v1 = fmt::format("{}", v29);
                    result += v1;
                    break;
                }
                if (shopAction != SHOP_ACTION_IDENTIFY) {
                    if (shopAction == SHOP_ACTION_REPAIR) {
                    v29 = PriceCalculator::itemRepairPriceForPlayer(
                        pPlayer, item->GetValue(),
                        houseTable[houseId].fPriceMultiplier);
                    } else if (shopAction == SHOP_ACTION_SELL_FOR_CHEAP) {
                        // TODO(captainurist): encapsulate this logic in PriceCalculator
                        v29 = PriceCalculator::itemSellingPriceForPlayer(pPlayer, *item, houseTable[houseId].fPriceMultiplier) / 2;
                        if (!v29)  // cannot be 0
                            v29 = 1;
                        v1 = fmt::format("{}", v29);
                        result += v1;
                        break;
                    }
                    v1 = fmt::format("{}", v29);
                    result += v1;
                    break;
                }
                v1 = fmt::format("{}", PriceCalculator::itemIdentificationPriceForPlayer(pPlayer, houseTable[houseId].fPriceMultiplier));
                result += v1;
                break;

            case 28:  // shop type - blacksmith ect..
                result += houseTable[houseId].pProprieterTitle;
                break;

            case 29:  // identify cost
                v1 = fmt::format("{}", PriceCalculator::itemIdentificationPriceForPlayer(pPlayer, houseTable[houseId].fPriceMultiplier));
                result += v1;
                break;
            case 30:
                if (!a6) {
                    // result += eventId;
                    assert(false); // should never get here?
                    break;
                }
                time = a6->toCivilTime();
                result += localization->format(LSTR_S_D_D, localization->monthName(time.month - 1), time.day, time.year);
                break;
            case 31:
            case 32:
            case 33:
            case 34:
                result += pParty->pCharacters[mask - 31].name;
                break;
            default:
                if (mask <= 50 || mask > 70) {
                    v1 = str.substr(i + 1, 2);
                    if (v1.starts_with('0'))
                        v1 = v1.substr(1);
                    result += v1;
                    break;
                }
                if (mask - 51 >= 20) {
                    // result += eventId;
                    assert(false); // should never get here?
                    break;
                }

                time = pParty->PartyTimes._s_times[mask - 51].toCivilTime();
                result += localization->format(LSTR_S_D_D, localization->monthName(time.month - 1), time.day, time.year);
                break;
            }
        }
    }

    return result;
}
