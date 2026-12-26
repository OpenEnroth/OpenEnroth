#pragma once

#include <string>
#include <string_view>

#include "Engine/Data/HouseEnums.h"

#include "GUI/GUIEnums.h"

#include "Core/Time/Duration.h"
#include "Core/Time/Time.h"

struct Item;
struct NPCData;

/**
 * @param time                          Time span.
 * @return                              The span in days and hours, with minutes when it's under a day and seconds
 *                                      when it's under an hour, like "2 Days 3 Hours".
 */
[[nodiscard]] std::string MakeDateTimeString(Duration time);

/**
 * @offset 0x495461
 */
std::string BuildDialogueString(std::string_view str, int uPlayerID, NPCData *npc,
                                Item *item = nullptr, HouseId houseId = HOUSE_INVALID, ShopAction shopAction = SHOP_ACTION_INVALID,
                                Time *a6 = nullptr);
