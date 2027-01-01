#pragma once

#include <array>
#include <span>

#include "Engine/Pid.h"

#include "Library/Color/Color.h"
#include "Library/Geometry/Vec.h"

#include "Utility/Ptr.h"

#include "RenderEntities.h"

class GraphicsImage;
struct Particle;
struct SpellFX_Billboard;

/**
 * The sprites, particles and spell sphere triangles to draw. Kept after a frame is drawn, because picking reads them.
 */
class BillboardList {
 public:
    static constexpr int MAX_SPRITES = 500;
    static constexpr int MAX_BILLBOARDS = 5000;

    void clear();

    /**
     * @return                          Sprites in view, in the order they were added.
     */
    std::span<RenderBillboard> sprites() {
        return std::span(_sprites).first(_numSprites);
    }

    /**
     * @return                          Everything in the list as it goes to the screen, at most `MAX_BILLBOARDS`.
     *                                  Farthest first once `SortBillboards()` was called.
     */
    std::span<const RenderBillboardD3D *const> billboards() const {
        return std::span(_sortedBillboards).first(_numBillboards);
    }

    /**
     * Adds a sprite to `sprites()`.
     *
     * @param sprite                    Image of the sprite.
     * @param palette                   Palette of the image, or 0 for none.
     * @param pos                       Middle of the sprite's lower edge.
     * @param scale                     World units per pixel of the sprite.
     * @param flags                     How to draw it, e.g. mirrored.
     * @param id                        Object that the sprite belongs to.
     * @param sector                    Sector that the object is in, for the light there. 0 outdoors.
     * @return                          Whether the sprite was added. It isn't when it's outside of the view or when
     *                                  there are `MAX_SPRITES` sprites already.
     */
    bool AddBillboardIfVisible(Ptr<GraphicsImage> sprite, int palette, const Vec3f& pos, const Vec2f& scale, BillboardFlags flags, Pid id, int sector = 0);

    /**
     * Adds all of `sprites()` to `billboards()`.
     */
    void TransformBillboards();

    void MakeParticleBillboardAndPush(const Particle& p);

    /**
     * Adds one triangle of a spell sphere to `billboards()`.
     *
     * @param a1                        Triangle, clipped and projected to the screen. Can have four corners after the
     *                                  clipping.
     * @param diffuse                   Color of the sphere, the same as in `a1`.
     *
     * @offset 0x4A4CC9
     */
    void BillboardSphereSpellFX(SpellFX_Billboard *a1, Color diffuse);

    void SortBillboards();

 private:
    RenderBillboardD3D *nextBillboard();
    void TransformBillboard(const RenderBillboard *pBillboard, int parent);

 private:
    std::array<RenderBillboard, MAX_SPRITES> _sprites;
    int _numSprites = 0;
    std::array<RenderBillboardD3D, MAX_BILLBOARDS> _billboards;
    std::array<const RenderBillboardD3D *, MAX_BILLBOARDS> _sortedBillboards = {};
    int _numBillboards = 0;
};
