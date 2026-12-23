#include <array>
#include <memory>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Objects/Actor.h"
#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/BlobInputStream.h"

#include "DeltaMM8TestFixture.h"

// MM8's `.ddm` outdoor delta save-state. Structural
// differences from `OutdoorDelta_MM7`: `actors` uses the wider `Actor_MM8` (972 bytes vs MM7's 836, its
// `monsterInfo` has 2-byte-wide resistances instead of MM7's 1-byte and a wider spell buffs array), and there's
// a trailing fixed-size 100-element `MapNote_MM8` block with no MM7 equivalent. Verified byte-for-byte against
// MM8's `out01.ddm` (232068 bytes, fully consumed, 0 leftover, 62 actors, 20 chests). This builds a
// minimal synthetic fixture with that same layout (one face, one decoration, one actor, no sprite objects/chests)
// to exercise `deserialize`/`reconstruct` without requiring game data.
namespace {

// `includeTrailer` models the difference between the `games.lod` template `.ddm` (no trailing dword past
// `mapNotes`) and one written by the original game's save (one trailing dword) - see `mapNotesTrailer`'s
// comment in CompositeSnapshots.h. `respawnCount`/`lastRespawnDay` are set to match: save-written files
// always have both non-zero, the template always has both zero.
Blob makeOutdoorDeltaMM8Blob(int16_t actorHp, uint16_t actorResFire, MonsterId monsterInfoId, bool includeTrailer = false) {
    Blob blob;
    BlobOutputStream out(&blob);

    LocationHeader_MM7 header = {};
    if (includeTrailer) {
        header.info.respawnCount = 1;
        header.info.lastRespawnDay = 1;
    }
    serialize(header, &out);

    std::array<std::array<uint8_t, 11>, 88> fullyRevealedCells = {};
    serialize(fullyRevealedCells, &out);

    std::array<std::array<uint8_t, 11>, 88> partiallyRevealedCells = {};
    serialize(partiallyRevealedCells, &out);

    writeMM8DeltaFacesThroughChests(&out, actorHp, actorResFire, monsterInfoId);

    writeMM8DeltaEventsAndMapNotes(&out);

    if (includeTrailer) {
        uint32_t mapNotesTrailer = 0; // Every real save examined reads this back as zero, see the struct comment.
        serialize(mapNotesTrailer, &out);
    }

    out.close();
    return blob;
}

// `OutdoorLocation_MM8` is ~300 KB, which overflows the 1 MB stack of a Windows main thread once copied a few times.
std::unique_ptr<OutdoorLocation_MM8> makeContext() {
    auto location = std::make_unique<OutdoorLocation_MM8>();

    BSPModelData_MM7 model = {};
    model.numFaces = 1;
    location->models = {model};

    LevelDecoration_MM7 decoration = {};
    location->decorations = {decoration};

    return location;
}

} // namespace

UNIT_TEST(OutdoorDeltaMM8, DeserializeConsumesEntireStreamWithNoLeftoverBytes) {
    OutdoorDelta_MM8 delta;
    expectDeltaFixtureDecoded(makeOutdoorDeltaMM8Blob(30, 15, MONSTER_TROLL_A), *makeContext(), &delta);
}

UNIT_TEST(OutdoorDeltaMM8, ReconstructsActorAndNarrowsMM8OnlyWideResistance) {
    expectReconstructsMM8Actor<OutdoorDelta_MM8>(makeOutdoorDeltaMM8Blob(30, 15, MONSTER_TROLL_A), *makeContext());
}

// A save-written `.ddm` (`header.info.lastRespawnDay != 0`) carries one more trailing `uint32_t`
// past `mapNotes` that the `games.lod` template above doesn't. This
// should decode with zero leftover bytes too, not throw and fall back to a fresh respawn.
UNIT_TEST(OutdoorDeltaMM8, DeserializeConsumesEntireStreamWhenSaveWriterTrailerIsPresent) {
    Blob blob = makeOutdoorDeltaMM8Blob(30, 15, MONSTER_TROLL_A, /* includeTrailer */ true);
    auto ctx = makeContext();

    OutdoorDelta_MM8 delta;
    EXPECT_NO_THROW(deserialize(blob, &delta, tags::context(*ctx)));

    const auto lastRespawnDay = delta.header.info.lastRespawnDay;
    EXPECT_EQ(lastRespawnDay, 1);
    ASSERT_EQ(delta.actors.size(), 1u);
    EXPECT_EQ(static_cast<int16_t>(delta.actors[0].hp), 30);
    EXPECT_EQ(delta.mapNotesTrailer, 0u);
}

// The conditional trailer read must not turn into "swallow whatever's left" - unmodeled
// data past the one known trailing dword should still be reported, not silently discarded.
UNIT_TEST(OutdoorDeltaMM8, DeserializeStillThrowsOnDataPastTheKnownTrailer) {
    Blob blob = makeOutdoorDeltaMM8Blob(30, 15, MONSTER_TROLL_A, /* includeTrailer */ true);
    Blob junk = Blob::copy("\0\0\0\0", 4); // Extra unmodeled bytes past `mapNotesTrailer`.
    Blob blobWithJunk = Blob::concat(blob, junk);
    auto ctx = makeContext();

    OutdoorDelta_MM8 delta;
    EXPECT_THROW(deserialize(blobWithJunk, &delta, tags::context(*ctx)), Exception);
}

// MM8 maps used to be written with `OutdoorDelta_MM7`'s layout. The writer's output must round-trip,
// including `mapNotesTrailer`.
UNIT_TEST(OutdoorDeltaMM8, SerializeRoundTripsThroughDeserializeWithNoLeftoverBytes) {
    OutdoorDelta_MM8 written = {};
    written.header.info.respawnCount = 1;
    written.header.info.lastRespawnDay = 1;

    OutdoorDelta_MM8 read;
    expectDeltaRoundTrips(written, *makeContext(), &read);

    EXPECT_EQ(read.mapNotesTrailer, 0u);
}
