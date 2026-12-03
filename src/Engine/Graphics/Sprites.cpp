#include "Engine/Graphics/Sprites.h"

#include <cassert>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <iterator>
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
 * @param frame                         Frame that has an image per octant, so not a `SPRITE_FRAME_IMAGE1` one.
 * @param octant                        Octant that the frame is seen from, in [0, 7].
 * @return                              Name of the image in sprites.lod that the frame shows from `octant`.
 */
static std::string octantImageName(const SpriteFrame &frame, int octant) {
    assert(!(frame.flags & SPRITE_FRAME_IMAGE1));

    // Octants go around the sprite, so octant 8 - i is the same angle from the other side, and a mirrored octant
    // draws that one flipped.
    int imageOctant = frame.flags & mirrorFlagForOctant(octant) ? (8 - octant) % 8 : octant;
    return fmt::format("{}{}", frame.textureName, imageOctant);
}

//----- (0044D513) --------------------------------------------------------
void SpriteFrameTable::InitializeSprite(int spriteId) {
    if (spriteId < 0 || spriteId >= std::ssize(pSpriteSFrames))
        return;

    SpriteFrame *frame = &pSpriteSFrames[spriteId];
    if (frame->flags & SPRITE_FRAME_LOADED)
        return;
    frame->flags |= SPRITE_FRAME_LOADED;

    for (;; ++frame) {
        if (frame->flags & SPRITE_FRAME_IMAGE1) {
            frame->sprites.fill(assets->getSprite(frame->textureName));
        } else {
            for (int octant = 0; octant < 8; octant++)
                frame->sprites[octant] = assets->getSprite(octantImageName(*frame, octant));
        }

        if (std::ranges::contains(frame->sprites, nullptr))
            MM_WARNING("Sprite {} not loaded!", frame->textureName);

        if (!(frame->flags & SPRITE_FRAME_HAS_MORE))
            break;
    }
}

std::vector<std::string> SpriteFrameTable::imageNames(int spriteId) const {
    std::vector<std::string> result;
    if (spriteId < 0 || spriteId >= std::ssize(pSpriteSFrames))
        return result;

    for (const SpriteFrame *frame = &pSpriteSFrames[spriteId];; ++frame) {
        if (frame->flags & SPRITE_FRAME_IMAGE1) {
            result.push_back(frame->textureName);
        } else {
            for (int octant = 0; octant < 8; octant++)
                result.push_back(octantImageName(*frame, octant));
        }

        if (!(frame->flags & SPRITE_FRAME_HAS_MORE))
            break;
    }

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
