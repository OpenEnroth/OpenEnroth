#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Snapshots/CompositeSnapshots.h"
#include "Engine/Objects/Actor.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/BlobInputStream.h"

/**
 * Writes the faces, the decorations, one `Actor_MM8` and the empty sprite objects and chests that follow it.
 *
 * @param[out] out                      Stream the delta is written to.
 * @param      actorHp                  Written as both `Actor::hp` and `MonsterInfo::hp`.
 * @param      actorResFire             Written as `MonsterInfo_MM8::resFire`.
 * @param      monsterInfoId            Written as `MonsterInfo::id`.
 */
inline void writeMM8DeltaFacesThroughChests(BlobOutputStream *out, int16_t actorHp, uint16_t actorResFire,
                                            MonsterId monsterInfoId) {
    std::vector<uint32_t> faceAttributes(1, 0); // presized by ctx to 1 face.
    serialize(faceAttributes, out, tags::unsized);

    std::vector<uint16_t> decorationFlags(1, 0); // presized by ctx to 1 decoration.
    serialize(decorationFlags, out, tags::unsized);

    Actor_MM8 actor = {};
    actor.hp = actorHp;
    actor.monsterInfo.hp = static_cast<uint32_t>(actorHp);
    actor.monsterInfo.resFire = actorResFire; // MM8-only 2-byte-wide field - verifies it round-trips at its offset.
    actor.monsterInfo.id = std::to_underlying(monsterInfoId);
    actor.pos = Vec3s(100, 200, 50);
    std::vector<Actor_MM8> actors = {actor};
    serialize(actors, out);

    std::vector<SpriteObject_MM7> spriteObjects; // empty
    serialize(spriteObjects, out);

    std::vector<Chest_MM7> chests; // empty
    serialize(chests, out);
}

/**
 * Writes the event variables, the last visit time, the weather and the fixed-size `MapNote_MM8` block of an MM8 delta.
 *
 * @param[out] out                      Stream the delta is written to.
 */
inline void writeMM8DeltaEventsAndMapNotes(BlobOutputStream *out) {
    PersistentVariables_MM7 eventVariables = {};
    serialize(eventVariables, out);

    int64_t lastVisitTime = 0;
    serialize(lastVisitTime, out);
    MapWeather_MM7 weather = {};
    serialize(weather, out);

    std::array<MapNote_MM8, 100> mapNotes = {};
    mapNotes[0].x = 32767; // Sentinel value seen in MM8 `.dlv` and `.ddm` files - just needs to round-trip.
    mapNotes[0].y = 32767;
    serialize(mapNotes, out);
}

/**
 * Deserializes a delta against `ctx` and checks the one actor written by `writeMM8DeltaFacesThroughChests`.
 *
 * @param      blob                     Delta produced by an MM8 fixture maker.
 * @param      ctx                      Location the delta is read against.
 */
template<class DeltaT, class LocationT>
inline void expectReconstructsMM8Actor(const Blob &blob, const LocationT &ctx) {
    DeltaT delta;
    deserialize(blob, &delta, tags::context(ctx));
    ASSERT_EQ(delta.actors.size(), 1u);

    Actor actor;
    reconstruct(delta.actors[0], &actor);

    EXPECT_EQ(actor.hp, 30);
    EXPECT_EQ(actor.monsterInfo.id, MONSTER_TROLL_A);
    // MM8's resistance fields are 2 bytes wide (`MonsterInfo_MM8::resFire`), but the runtime `MonsterInfo` struct
    // is still `uint8_t` - same as what MM7 data always provided - so this must narrow, not overflow/truncate
    // unexpectedly, for values that fit in a byte.
    EXPECT_EQ(actor.monsterInfo.resFire, 15);
    EXPECT_EQ(actor.pos.x, 100);
    EXPECT_EQ(actor.pos.y, 200);
    EXPECT_EQ(actor.pos.z, 50);
}

/**
 * Serializes `writtenIn` with one actor, then deserializes it against `ctx` and checks that actor.
 *
 * @param      writtenIn                Delta with its location-specific fields already set. Faces, decorations and the actor are filled in here.
 * @param      ctx                      Location the delta is written for and read against.
 * @param[out] read                     Delta read back from the serialized bytes.
 */
template<class DeltaT, class LocationT>
inline void expectDeltaRoundTrips(const DeltaT &writtenIn, const LocationT &ctx, DeltaT *read) {
    DeltaT written = writtenIn;
    written.faceAttributes = {0};
    written.decorationFlags = {0};
    Actor_MM8 actor = {};
    actor.hp = 42;
    actor.monsterInfo.id = std::to_underlying(MONSTER_TROLL_A);
    written.actors = {actor};

    Blob blob;
    BlobOutputStream out(&blob);
    serialize(written, &out);
    out.close();

    EXPECT_NO_THROW(deserialize(blob, read, tags::context(ctx)));

    ASSERT_EQ(read->actors.size(), 1u);
    EXPECT_EQ(static_cast<int16_t>(read->actors[0].hp), 42);
    EXPECT_EQ(static_cast<uint16_t>(read->actors[0].monsterInfo.id), std::to_underlying(MONSTER_TROLL_A));
}

/**
 * Deserializes a delta written by `writeMM8DeltaFacesThroughChests` and `writeMM8DeltaEventsAndMapNotes`, then checks every field it holds.
 *
 * @param      blob                     Delta produced by an MM8 fixture maker.
 * @param      ctx                      Location the delta is read against.
 * @param[out] delta                    Delta read from `blob`, for location-specific checks.
 */
template<class DeltaT, class LocationT>
inline void expectDeltaFixtureDecoded(const Blob &blob, const LocationT &ctx, DeltaT *delta) {
    EXPECT_NO_THROW(deserialize(blob, delta, tags::context(ctx)));

    ASSERT_EQ(delta->actors.size(), 1u);
    EXPECT_EQ(static_cast<int16_t>(delta->actors[0].hp), 30);
    EXPECT_EQ(static_cast<uint16_t>(delta->actors[0].monsterInfo.resFire), 15u); // Cast: a reference into a packed struct is misaligned.
    EXPECT_EQ(static_cast<uint16_t>(delta->actors[0].monsterInfo.id), std::to_underlying(MONSTER_TROLL_A));
    EXPECT_TRUE(delta->spriteObjects.empty());
    EXPECT_TRUE(delta->chests.empty());
    EXPECT_EQ(static_cast<int16_t>(delta->mapNotes[0].x), 32767);
    EXPECT_EQ(static_cast<int16_t>(delta->mapNotes[0].y), 32767);
}
