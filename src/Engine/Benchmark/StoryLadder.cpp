#include "StoryLadder.h"

#include <algorithm>
#include <ranges>
#include <vector>

namespace bench {

namespace {

// Bits and items from the quest ledger of the private game-knowledge package (main quests M01-M20, the bits each
// quest's own turn-in sets, read from the decoded evt programs). Checked on the won game of the 2026-12-05 full run:
// every bit below is still set there except the unchosen fork sides (20, 22), so none of them is cleared later.
const std::vector<StoryRung> kLadder = {
    {"m01-letter", "Dadeross' letter delivered to Elgar Fellmoon", {4}, {}},
    {"m02-portal-crystal", "Brekish Onefang's portal crystal brought to Fredrick Talimere", {8}, {}},
    {"m04-blackmail", "Fellmoon's blackmail letter delivered to Arion Hunter", {10}, {}},
    {"m05-blackmail-report", "Blackmail success reported to Fellmoon", {24}, {}},
    {"m06-bastian", "Reported to Bastian Loudrin in Alvar", {12}, {}},
    {"m08-ashes", "Vilebite's ashes laid in the Troll Tomb", {62}, {}},
    {"m07-witness", "A witness to the lake of fire found (Overdune)", {63}, {}},
    {"m09-alliance-given", "The alliance quest given in Alvar", {59}, {}},
    {"m10-m11-shadowspire", "Alliance with the Necromancers' Guild or the Temple of the Sun", {}, {19, 20}},
    {"m12-m13-garrote", "Alliance with the Dragon hunters or the Dragons", {}, {21, 22}},
    {"m14-minotaurs", "Alliance with the Minotaurs", {23}, {}},
    {"m09-alliance-formed", "The alliance formed (report in the Alvar council chamber)", {34}, {}},
    {"m15-pirate-outpost", "The leader of the Regnan pirate outpost at Dagger Wound killed", {6}, {}},
    {"m16-fleet-sunk", "The Regnan fleet sunk", {37}, {}},
    {"m16-fleet-reported", "The sinking reported in the Ravenshore council chamber", {38}, {}},
    {"m03-xanthor", "Xanthor consulted about the Ravenshore crystal", {92}, {}},
    {"m17-heart-water", "Heart of Water taken", {}, {}, 607, 45},
    {"m17-heart-air", "Heart of Air taken", {}, {}, 608, 45},
    {"m17-heart-earth", "Heart of Earth taken", {}, {}, 609, 45},
    {"m17-heart-fire", "Heart of Fire taken", {}, {}, 606, 45},
    {"m17-hearts-delivered", "The four Elemental Hearts brought to Xanthor", {45}, {}},
    {"m18-escaton", "Escaton's riddles answered (Ring of Keys)", {47}, {}},
    {"m19-lord-air", "Shalwend, Lord of Air, freed", {55}, {}},
    {"m19-lord-water", "Acwalander, Lord of Water, freed", {53}, {}},
    {"m19-lord-earth", "Gralkor the Cruel, Lord of Earth, freed", {51}, {}},
    {"m19-lord-fire", "Pyrannaste, Lord of Fire, freed", {49}, {}},
    {"m19-all-lords", "All four Elemental Lords freed", {56}, {}},
    {"victory", "The winner's certificate in Ravenshore", {kVictoryQuestBit}, {}},
};

} // namespace

std::span<const StoryRung> storyLadder() {
    return kLadder;
}

bool isRungHeld(const StoryRung &rung, const QuestBitTest &hasBit, const ItemTest &hasItem) {
    if (rung.item != 0)
        return hasItem(rung.item) || (rung.itemOrBit != 0 && hasBit(rung.itemOrBit));
    if (!std::ranges::all_of(rung.allBits, hasBit))
        return false;
    return rung.anyBits.empty() || std::ranges::any_of(rung.anyBits, hasBit);
}

std::vector<std::string_view> heldRungs(const QuestBitTest &hasBit, const ItemTest &hasItem) {
    std::vector<std::string_view> result;
    for (const StoryRung &rung : kLadder)
        if (isRungHeld(rung, hasBit, hasItem))
            result.push_back(rung.id);
    return result;
}

int rungIndex(std::string_view id) {
    for (size_t i = 0; i < kLadder.size(); i++)
        if (kLadder[i].id == id)
            return static_cast<int>(i);
    return -1;
}

} // namespace bench
