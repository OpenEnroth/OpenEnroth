#include <array>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Objects/Actor.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/BlobInputStream.h"

#include "DeltaMM8TestFixture.h"

// MM8's `.dlv` indoor delta. Structural differences from
// `IndoorDelta_MM7`: `actors` uses the wider `Actor_MM8` (same widening as `OutdoorDelta_MM8`'s), and there's a
// trailing fixed-size 100-element `MapNote_MM8` block with no MM7 equivalent - identical in kind and position to
// `OutdoorDelta_MM8`'s. Verified byte-for-byte against all 47 MM8 `.dlv` dungeons (zero leftover bytes
// on every one). This builds a minimal synthetic fixture with that same layout (one face, one decoration, one
// actor, no doors/sprite objects/chests) to exercise `deserialize`/`reconstruct` without requiring real game data.
namespace {

Blob makeIndoorDeltaMM8Blob(int16_t actorHp, uint16_t actorResFire, MonsterId monsterInfoId) {
    Blob blob;
    BlobOutputStream out(&blob);

    LocationHeader_MM7 header = {};
    serialize(header, &out);

    std::array<char, 875> visibleOutlines = {};
    serialize(visibleOutlines, &out);

    writeMM8DeltaFacesThroughChests(&out, actorHp, actorResFire, monsterInfoId);

    std::vector<BLVDoor_MM7> doors; // empty, presized by ctx to 0 doors.
    serialize(doors, &out, tags::unsized);

    std::vector<int16_t> doorsData; // empty, presized by ctx's doorsDataSizeBytes=0.
    serialize(doorsData, &out, tags::unsized);

    writeMM8DeltaEventsAndMapNotes(&out);

    out.close();
    return blob;
}

IndoorLocation_MM8 makeContext() {
    IndoorLocation_MM8 location = {};

    BLVFace_MM7 face = {};
    location.faces = {face};

    LevelDecoration_MM7 decoration = {};
    location.decorations = {decoration};

    location.doorCount = 0;
    location.header.doorsDataSizeBytes = 0;

    return location;
}

} // namespace

UNIT_TEST(IndoorDeltaMM8, DeserializeConsumesEntireStreamWithNoLeftoverBytes) {
    IndoorDelta_MM8 delta;
    expectDeltaFixtureDecoded(makeIndoorDeltaMM8Blob(30, 15, MONSTER_TROLL_A), makeContext(), &delta);

    EXPECT_TRUE(delta.doors.empty());
}

UNIT_TEST(IndoorDeltaMM8, ReconstructsActorAndNarrowsMM8OnlyWideResistance) {
    expectReconstructsMM8Actor<IndoorDelta_MM8>(makeIndoorDeltaMM8Blob(30, 15, MONSTER_TROLL_A), makeContext());
}

// MM8 maps used to be written with `IndoorDelta_MM7`'s layout. The writer's output must round-trip through
// the reader with no leftover bytes.
UNIT_TEST(IndoorDeltaMM8, SerializeRoundTripsThroughDeserializeWithNoLeftoverBytes) {
    IndoorDelta_MM8 written = {};
    IndoorDelta_MM8 read;
    expectDeltaRoundTrips(written, makeContext(), &read);
}
