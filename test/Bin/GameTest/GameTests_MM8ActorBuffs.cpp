#include <string>
#include <utility>
#include <vector>

#include "GameTestCommon.h"

#include "Testing/Game/GameTest.h"

#include "Engine/GameType.h"
#include "Engine/SaveLoad.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/Snapshots/EntitySnapshots.h"
#include "Library/Snapshots/CommonSnapshots.h"
#include "Library/Snapshots/SnapshotSerialization.h"

// A save from before MM8 buff order kept a monster's Berserk at engine index 8, so loading it put Berserk on Mass Distortion.
GAME_TEST(MM8, LegacyActorBuffsLoadOntoTheirMonsters) {
    REQUIRE_MM8();

    game.startNewGame();
    game.tick(1);
    Blob saved = game.saveGame();

    SaveGame state;
    deserialize(Blob::copy(saved), &state, tags::via<SaveGame_MM7>);
    // Engine order: index `i` holds engine buff `i + 1`, so Berserk (9) is at index 8 and Halved Armor (8) at index 7.
    std::vector<Actor_MM8> legacyActors(1);
    legacyActors[0].buffs[8].power = 5;
    legacyActors[0].buffs[7].power = 6;
    state.mapDeltas.erase(std::string(kMm8LiveActorsKey));
    Blob legacyBlob;
    serialize(legacyActors, &legacyBlob);
    state.mapDeltas[std::string(kMm8LegacyLiveActorsKey)] = std::move(legacyBlob);
    Blob legacySave;
    serialize(state, &legacySave, tags::via<SaveGame_MM7>);

    game.loadGame(legacySave);

    ASSERT_EQ(pActors.size(), 1u);
    EXPECT_EQ(pActors[0].buffs[ACTOR_BUFF_BERSERK].power, 5);
    EXPECT_EQ(pActors[0].buffs[ACTOR_BUFF_HALVED_ARMOR].power, 6);
    EXPECT_EQ(pActors[0].buffs[ACTOR_BUFF_MASS_DISTORTION].power, 0);
}
