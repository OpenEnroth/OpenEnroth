#pragma once

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

/**
 * Where art goes on the screen. An edge in the art is rounded to a pixel edge, and a size is the difference of two
 * rounded edges, so pictures that touch in the art and are placed with the same scale touch on the screen, with no gap
 * and no overlap, at any factor.
 */
struct ArtScale {
    Pointi origin; // Screen pixel at the top left corner of the art.
    float factor = 1.0f; // Screen pixels that one art pixel takes.

    /**
     * @param art                       Distance from the art's origin along either axis, in art pixels.
     * @return                          The distance in screen pixels.
     */
    [[nodiscard]] int edge(int art) const;

    /**
     * @param art                       Point of the art.
     * @return                          The screen pixel where it goes.
     */
    [[nodiscard]] Pointi point(Pointi art) const {
        return origin + Pointi(edge(art.x), edge(art.y));
    }

    /**
     * @param art                       Point of the art.
     * @return                          The same scale for art whose corner goes there. The corner is rounded, so a
     *                                  picture placed with it can be a pixel off one placed with this scale.
     */
    [[nodiscard]] ArtScale translated(Pointi art) const {
        return {point(art), factor};
    }

    /**
     * @param art                       Rectangle in the art.
     * @return                          The rectangle on the screen.
     */
    [[nodiscard]] Recti rect(const Recti &art) const;

    /**
     * @param position                  Where a picture goes in the art.
     * @param size                      Size of the picture.
     * @return                          The picture's rectangle on the screen.
     */
    [[nodiscard]] Recti rect(Pointi position, Sizei size) const {
        return rect(Recti(position, size));
    }

    /**
     * @param pixel                     Screen pixel.
     * @return                          Pixel of the art that shows there.
     */
    [[nodiscard]] Pointi toArt(Pointi pixel) const;

    /**
     * @param size                      Size in screen pixels.
     * @return                          Smallest size of art that covers it.
     */
    [[nodiscard]] Sizei coveringSize(Sizei size) const;

    [[nodiscard]] friend bool operator==(const ArtScale &l, const ArtScale &r) = default;
};
