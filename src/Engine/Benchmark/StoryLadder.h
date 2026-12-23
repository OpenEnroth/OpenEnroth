#pragma once

#include <functional>
#include <span>
#include <string_view>
#include <vector>

namespace bench {

/**
 * One rung of the benchmark's story ladder: a main-story fact the engine can read off the party state alone.
 *
 * A rung is held when every bit of `allBits` is set and, if `anyBits` is not empty, at least one of them is set (the
 * two sides of an alliance fork). An item rung (`item != 0`) is held while the party carries that item, or once
 * `itemOrBit` is set (the item is handed in at the turn-in, which sets that bit), so a rung never depends on history:
 * the same state always holds the same rungs, and a replay re-derives them from its own states.
 */
struct StoryRung {
    std::string_view id;
    std::string_view name;
    std::vector<int> allBits;
    std::vector<int> anyBits;
    int item = 0;
    int itemOrBit = 0;
};

/** The main story of MM8 from the first letter to the winner's certificate, 28 rungs, the last one the victory bit. */
std::span<const StoryRung> storyLadder();

/** The quest bit the engine sets for the winner's certificate (out02 ev3, `QBits[228]`). */
inline constexpr int kVictoryQuestBit = 228;

using QuestBitTest = std::function<bool(int bit)>;
using ItemTest = std::function<bool(int itemId)>;

[[nodiscard]] bool isRungHeld(const StoryRung &rung, const QuestBitTest &hasBit, const ItemTest &hasItem);

/** Ids of the rungs held in a state, in ladder order. */
[[nodiscard]] std::vector<std::string_view> heldRungs(const QuestBitTest &hasBit, const ItemTest &hasItem);

/** Index of a rung by id, or -1. */
[[nodiscard]] int rungIndex(std::string_view id);

} // namespace bench
