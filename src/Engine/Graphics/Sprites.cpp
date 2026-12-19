#include "Engine/Graphics/Sprites.h"

#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <iterator>
#include <set>
#include <span>
#include <string>
#include <memory>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Data/DecorationData.h"
#include "Engine/Seasons.h"

#include "Library/Logger/Logger.h"

#include "Utility/String/Ascii.h"

SpriteFrameTable *pSpriteFrameTable;

// A missing sprite is requested again on every sprite-frame reload, so log each name once.
static void warnSpriteNotLoaded(const std::string &name) {
    static std::set<std::string> reported;
    if (reported.insert(name).second)
        MM_WARNING("Sprite {} not loaded!", name);
}

//----- (0044D4F6) --------------------------------------------------------
void SpriteFrameTable::resetLoadedSprites() {
    for (SpriteFrame &spriteFrame : pSpriteSFrames) {
        spriteFrame.flags &= ~SPRITE_FRAME_LOADED;
        spriteFrame.sprites.fill(nullptr);
    }
}

/**
 * Calls `visitor(frame, index, name)` for each of the eight sprites of each frame of an animation:
 * - `frame` is a pointer to the frame.
 * - `index` is the index of the sprite in `frame->sprites`.
 * - `name` is the name in sprites.lod of the image that belongs in that sprite. All sprites of a single-image frame
 *   get the same name, and a mirrored octant gets the name of its counterpart.
 *
 * @param frames                        Frames of all animations. Can be const.
 * @param spriteId                      Index of the animation's first frame in `frames`. Nothing is called if it's
 *                                      outside of `frames`.
 * @param visitor                       Visitor to call.
 */
template<class Frame, class Visitor>
static void visitImages(std::span<Frame> frames, int spriteId, Visitor &&visitor) {
    if (spriteId < 0 || spriteId >= std::ssize(frames))
        return;

    for (Frame *frame = &frames[spriteId];; frame++) {
        if (frame->flags & SPRITE_FRAME_IMAGE1) {
            for (int octant = 0; octant < 8; octant++)
                visitor(frame, octant, frame->textureName);
        } else {
            for (int octant = 0; octant < 8; octant++) {
                // Octants go around the sprite, so 1 and 7, 2 and 6, and 3 and 5 are the same angle from either
                // side. A mirrored octant draws the image of its counterpart, flipped.
                int imageOctant = frame->flags & mirrorFlagForOctant(octant) ? (8 - octant) % 8 : octant;
                visitor(frame, octant, fmt::format("{}{}", frame->textureName, imageOctant));
            }
        }

        if (!(frame->flags & SPRITE_FRAME_HAS_MORE))
            break;
    }
}

//----- (0044D513) --------------------------------------------------------
void SpriteFrameTable::InitializeSprite(int spriteId) {
    if (spriteId < 0 || spriteId >= std::ssize(pSpriteSFrames))
        return;

    SpriteFrame &first = pSpriteSFrames[spriteId];
    if (first.flags & SPRITE_FRAME_LOADED)
        return;
    first.flags |= SPRITE_FRAME_LOADED;

    visitImages(std::span(pSpriteSFrames), spriteId, [](SpriteFrame *frame, size_t index, std::string_view name) {
        frame->sprites[index] = assets->getSprite(name);
        if (!frame->sprites[index])
            warnSpriteNotLoaded(std::string(name)); // MM8 lacks some octant images MM7 shipped, so this repeats on reloads.
    });
}

std::vector<std::string> SpriteFrameTable::imageNames(int spriteId) const {
    std::vector<std::string> result;
    visitImages(std::span(pSpriteSFrames), spriteId, [&](const SpriteFrame *, size_t, std::string_view name) {
        result.emplace_back(name);
    });
    return result;
}

//----- (0044D813) --------------------------------------------------------
int SpriteFrameTable::FastFindSprite(std::string_view pSpriteName) {
    auto cmp = [this] (uint16_t index, std::string_view name) {
        return ascii::noCaseLess(pSpriteSFrames[index].spriteName, name);
    };

    auto pos = std::lower_bound(pSpriteEFrames.begin(), pSpriteEFrames.end(), pSpriteName, cmp);
    if (pos == pSpriteEFrames.end())
        return 0;

    return ascii::noCaseEquals(pSpriteSFrames[*pos].spriteName, pSpriteName) ? *pos : 0;
}

//----- (0044D8D0) --------------------------------------------------------
SpriteFrame *SpriteFrameTable::GetFrame(int uSpriteID, Duration uTime) {
    InitializeSprite(uSpriteID);
    SpriteFrame *first = &pSpriteSFrames[uSpriteID];
    SpriteFrame *v4 = first;
    if (!(v4->flags & SPRITE_FRAME_HAS_MORE) || !v4->animationLength)
        return v4;

    // uAnimLength / uAnimTime = actual number of frames in sprite
    for (Duration t = uTime % v4->animationLength; t >= v4->frameLength && (v4->flags & SPRITE_FRAME_HAS_MORE); ++v4)
        t -= v4->frameLength;

    // TODO(pskelton): investigate and fix properly - dragon breath is missing last two frames??
    // quick fix so it doesnt return empty sprite
    while (v4 != first && v4->sprites[0] == nullptr)
        --v4;

    return v4;
}

//----- (0044D91F) --------------------------------------------------------
SpriteFrame *SpriteFrameTable::GetFrameReversed(int uSpriteID, Duration time) {
    InitializeSprite(uSpriteID);
    SpriteFrame *sprite = &pSpriteSFrames[uSpriteID];
    if (!(sprite->flags & SPRITE_FRAME_HAS_MORE) || !sprite->animationLength)
        return sprite;

    for (Duration t = sprite->animationLength - time % sprite->animationLength; t >= sprite->frameLength && (sprite->flags & SPRITE_FRAME_HAS_MORE); ++sprite)
        t -= sprite->frameLength;

    return sprite;
}

SpriteFrame *LevelDecorationChangeSeason(const DecorationData *desc, Duration t, int month) {
    int spriteId = spriteIdForSeason(desc->uSpriteID, month);
    return pSpriteFrameTable->GetFrame(spriteId, t);
}
