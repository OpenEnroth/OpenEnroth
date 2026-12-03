#include "Engine/Graphics/Sprites.h"

#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <iterator>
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

//----- (0044D4F6) --------------------------------------------------------
void SpriteFrameTable::resetLoadedSprites() {
    for (SpriteFrame &spriteFrame : pSpriteSFrames) {
        spriteFrame.flags &= ~SPRITE_FRAME_LOADED;
        spriteFrame.sprites.fill(nullptr);
    }
}

/**
 * @param frames                        Frames of all animations. Can be const.
 * @param spriteId                      Index of an animation's first frame in `frames`.
 * @return                              Frames of that animation. Empty if the index is outside of `frames`.
 */
template<class Frame>
static std::span<Frame> animationFrames(std::span<Frame> frames, int spriteId) {
    if (spriteId < 0 || spriteId >= std::ssize(frames))
        return {};

    int last = spriteId;
    while (frames[last].flags & SPRITE_FRAME_HAS_MORE)
        last++;
    return frames.subspan(spriteId, last - spriteId + 1);
}

/**
 * Calls `visitor(sprites, name)` once for a single-image frame, and once per octant for any other frame:
 * - `sprites` is a span of the elements of `frame.sprites` that the call is for, all eight or one.
 * - `name` is the name in sprites.lod of the image that belongs in them. A mirrored octant shows the image of another
 *   octant, so a name can come up more than once.
 *
 * @param frame                         Frame to walk. Can be const.
 * @param visitor                       Visitor to call.
 */
template<class Frame, class Visitor>
static void visitImages(Frame &frame, Visitor &&visitor) {
    if (frame.flags & SPRITE_FRAME_IMAGE1) {
        visitor(std::span(frame.sprites), frame.textureName);
        return;
    }

    for (int octant = 0; octant < 8; octant++) {
        // Octants go around the sprite, so 1 and 7, 2 and 6, and 3 and 5 are the same angle from either side. A
        // mirrored octant draws the image of its counterpart, flipped.
        int imageOctant = frame.flags & mirrorFlagForOctant(octant) ? (8 - octant) % 8 : octant;
        visitor(std::span(frame.sprites).subspan(octant, 1), fmt::format("{}{}", frame.textureName, imageOctant));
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

    for (SpriteFrame &frame : animationFrames(std::span(pSpriteSFrames), spriteId)) {
        visitImages(frame, [](std::span<std::shared_ptr<GraphicsImage>> sprites, const std::string &name) {
            std::ranges::fill(sprites, assets->getSprite(name));
        });

        if (std::ranges::contains(frame.sprites, nullptr))
            MM_WARNING("Sprite {} not loaded!", frame.textureName);
    }
}

std::vector<std::string> SpriteFrameTable::imageNames(int spriteId) const {
    std::vector<std::string> result;
    for (const SpriteFrame &frame : animationFrames(std::span(pSpriteSFrames), spriteId))
        visitImages(frame, [&](auto, const std::string &name) { result.push_back(name); });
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
