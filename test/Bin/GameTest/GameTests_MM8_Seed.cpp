#include <tuple>
#include <utility>
#include <vector>

#include "GameTestCommon.h"

#include "Testing/Game/GameTest.h"

#include "Engine/Benchmark/RunRecord.h"
#include "Engine/Objects/Item.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"

#include "Library/Json/Json.h"

// A benchmark run on the accepted retail data records that set's hash and its file list.
GAME_TEST(MM8, Bench_AcceptedDataSetHash) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(1);

    bench::RunConfig config;
    config.outDir = "bench_accepted_data_set";
    config.category = "budget";
    config.chapter = "new-game";
    bench::RunRecord::instance().begin(config);
    auto record = bench::RunRecord::instance().toJson();
    bench::RunRecord::instance().finish("quit");

    EXPECT_EQ(record["game_data_sha256"], "7fa031f291ec16d3b366efe56088e468c0004a26161f922af77018f35f15b1b7");
    EXPECT_EQ(record["game_data_files"], 40);
    EXPECT_EQ(record["game_data_manifest"].size(), 40u);
}

// A benchmark run replayed on another game seed has to roll different loot and combat dice from the same start state.
GAME_TEST(MM8, Bench_SeedChangesRolls) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(1);

    auto rolls = [](int seed) {
        bench::seedGame(seed);
        std::vector<std::tuple<int, int, int, int>> result;
        for (int i = 0; i < 32; i++) {
            Item item;
            pItemTable->generateItem(ITEM_TREASURE_LEVEL_4, RANDOM_ITEM_ANY, &item);
            result.emplace_back(std::to_underlying(item.itemId), std::to_underlying(item.specialEnchantment), item.standardEnchantmentStrength, grng->random(100));
        }
        return result;
    };

    auto a = rolls(1001);
    EXPECT_EQ(a, rolls(1001));
    EXPECT_NE(a, rolls(2002));
    EXPECT_NE(rolls(2002), rolls(3003));
}
