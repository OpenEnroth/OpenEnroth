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
 * @param frames                        Frames of all animations, const or not.
 * @param spriteId                      Index of an animation's first frame in `frames`.
 * @return                              Frames of that animation. Empty if the index is outside of `frames`.
 */
template<class Frame>
static std::span<Frame> animationFrames(std::span<Frame> frames, int spriteId) {
    if (spriteId < 0 || spriteId >= std::ssize(frames))
        return {};

    size_t size = 1;
    while (frames[spriteId + size - 1].flags & SPRITE_FRAME_HAS_MORE)
        size++;
    return frames.subspan(spriteId, size);
}

/**
 * Calls a function for each image that a frame shows. A single-image frame has one image, any other frame has an
 * image per octant.
 *
 * @param frame                         Frame to go through, const or not.
 * @param function                      Called as `function(sprites, name)`, where `sprites` is a span of the elements
 *                                      of `frame.sprites` that the image belongs in, and `name` is the image's name
 *                                      in sprites.lod.
 */
template<class Frame, class Function>
static void forEachImage(Frame &frame, Function function) {
    if (frame.flags & SPRITE_FRAME_IMAGE1) {
        function(std::span(frame.sprites), frame.textureName);
        return;
    }

    for (int octant = 0; octant < 8; octant++) {
        // Octants go around the sprite, so octant 8 - i is the same angle from the other side, and a mirrored octant
        // draws that one flipped.
        int imageOctant = frame.flags & mirrorFlagForOctant(octant) ? (8 - octant) % 8 : octant;
        function(std::span(frame.sprites).subspan(octant, 1), fmt::format("{}{}", frame.textureName, imageOctant));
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
        forEachImage(frame, [](std::span<std::shared_ptr<GraphicsImage>> sprites, const std::string &name) {
            std::ranges::fill(sprites, assets->getSprite(name));
        });

        if (std::ranges::contains(frame.sprites, nullptr))
            MM_WARNING("Sprite {} not loaded!", frame.textureName);
    }
}

std::vector<std::string> SpriteFrameTable::imageNames(int spriteId) const {
    std::vector<std::string> result;
    for (const SpriteFrame &frame : animationFrames(std::span(pSpriteSFrames), spriteId))
        forEachImage(frame, [&](auto, const std::string &name) { result.push_back(name); });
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
