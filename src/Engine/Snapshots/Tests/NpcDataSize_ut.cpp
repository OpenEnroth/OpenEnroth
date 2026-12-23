#include "Testing/Unit/UnitTest.h"

#include "Engine/Snapshots/CompositeSnapshots.h"

UNIT_TEST(NpcDataSize, Mm7NpcdataBinHas501Records) {
    EXPECT_EQ(npcDataRecordCount(GAME_TYPE_MM7), 501u);
    EXPECT_EQ(npcDataRecordCount(GAME_TYPE_MM8), 551u);

    std::array<NPCData_MM7, 551> npcData = {};
    Blob blob = npcDataToBlob(npcData, npcDataRecordCount(GAME_TYPE_MM7));
    EXPECT_EQ(blob.size(), 501u * sizeof(NPCData_MM7));

    std::array<NPCData_MM7, 551> loaded = {};
    npcDataFromBlob(blob, &loaded); // Used to throw a size error.
    EXPECT_EQ(npcDataToBlob(loaded, 501).size(), blob.size());
    EXPECT_EQ(npcDataToBlob(npcData, npcDataRecordCount(GAME_TYPE_MM8)).size(), 551u * sizeof(NPCData_MM7));
}

UNIT_TEST(NpcDataSize, BadSizeThrows) {
    std::array<NPCData_MM7, 551> loaded = {};
    EXPECT_ANY_THROW(npcDataFromBlob(Blob::copy(loaded.data(), 500 * sizeof(NPCData_MM7)), &loaded));
}
