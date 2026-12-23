#include <fmt/format.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "Testing/Game/GameTest.h"

#include "Engine/Engine.h"
#include "Engine/GameType.h"
#include "Engine/Party.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Tables/ItemTable.h"
#include "Library/Logger/Logger.h"

#include "Library/Json/Json.h"

// the engine knew gold by MM7's item numbers (197-199) alone. MM8's own piles are items 187-189; the ones its maps
// place in chests and on bodies went into the packs as things (about 60 of them lay in the party's packs, worth nothing in a
// shop). A pile of 250 on a body goes to the purse and no pack grows.
GAME_TEST(MM8, Walls9509_AnMm8GoldPileGoesToThePurse) {
    REQUIRE_MM8();
    game.startNewGame();
    game.tick(5);
    for (int id : {187, 188, 189, 197, 198, 199}) {
        Item pile;
        pile.itemId = static_cast<ItemId>(id);
        EXPECT_TRUE(pile.isGold()) << "item " << id;
    }
    Actor *body = game.spawnMonster(pParty->pos + Vec3f(0, 80, 0), MONSTER_RAT_A, SPAWN_DUMMY);
    ASSERT_NE(body, nullptr);
    for (Item &item : body->items)
        item.Reset();
    body->carriedItemId = ITEM_NULL;
    body->attributes |= ACTOR_HAS_ITEM;
    body->items[3].itemId = static_cast<ItemId>(187);
    body->items[3].goldAmount = 250;
    auto packEntries = []() {
        int total = 0;
        for (int i = 0; i < pParty->activeCharacterCount(); i++)
            total += static_cast<int>(std::ranges::distance(pParty->pCharacters[i].inventory.entries()));
        return total;
    };
    const int goldBefore = pParty->GetGold();
    const int entriesBefore = packEntries();

    body->LootActor();

    MM_INFO("[WALLS9509] a pile of 250 (item 187) on a body: gold {} -> {}, pack entries {} -> {}", goldBefore, pParty->GetGold(), entriesBefore, packEntries());
    EXPECT_EQ(pParty->GetGold(), goldBefore + 250);
    EXPECT_EQ(packEntries(), entriesBefore);
}
