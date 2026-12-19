#pragma once

#include <span>

#include "Library/Color/Color.h"
#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Image/Image.h"
#include "Library/Image/Palette.h"

/**
 * A party buff icon of the right panel, `isn-01` to `isn-14` in `icons.lod`, and where the panel has its inactive
 * outline painted in.
 */
struct BuffIconSource {
    GrayscaleImageView image; // Gradient indices 0..63, anything above is transparent.
    Pointi position; // Top left corner in panel pixels.
};

/**
 * A buff icon redrawn for the right panel scaled 1.5 times. The outline and the lines inside it are drawn one pixel
 * wide, and the fill carries the icon's gradient resampled. Output pixel `X` has its center at panel coordinate
 * `(X + 0.5) / 1.5 + 1/6`, on the grid of the panel's own scaling, which is shifted by a quarter of an output pixel.
 */
struct RedrawnBuffIcon {
    Recti rect; // In output pixels, relative to the top left corner of the scaled panel.
    Image<bool> outline; // The outline and the lines inside it.
    Image<bool> interior; // The fill.
    GrayscaleImage index; // Gradient index 0..63 of every pixel, used where `interior` is set.
    int outlineIndex = 0; // Gradient index of the outline.
};

/**
 * Redraws a party buff icon at 1.5x. The cross, the sword, the shield, the pentagram, the sun and the drop are drawn
 * from geometry fitted to the icon, the bolt, the mountains and the helmet with straight lines on regular slopes,
 * and the rest is the icon's line art scaled with nearest neighbor and straightened where it runs along a line.
 *
 * @param iconIndex                     Index of the icon, 0 for `isn-01` to 13 for `isn-14`.
 * @param source                        The icon.
 * @param panel                         The right panel at 1x, with the inactive outlines painted in.
 * @param lineColor                     Color of the inactive outlines in `panel`.
 * @return                              The redrawn icon.
 */
RedrawnBuffIcon redrawBuffIcon(int iconIndex, const BuffIconSource &source, RgbaImageView panel, Color lineColor);

/**
 * Erases the inactive outlines of the buff icons from the right panel, filling them in from the stone around them,
 * so that the panel can be scaled without them and the redrawn outlines drawn over it.
 *
 * @param panel                         The right panel at 1x, with the inactive outlines painted in.
 * @param sources                       All the buff icons.
 * @param lineColor                     Color of the inactive outlines in `panel`.
 * @return                              The panel without the outlines.
 */
RgbaImage eraseBuffIconOutlines(RgbaImageView panel, std::span<const BuffIconSource> sources, Color lineColor);

/**
 * Builds the animation of an active buff icon, laid out like the atlas `Buff_LOD_Loader` builds from the icon at 1x:
 * 126 frames in 16 columns and 8 rows, frame `i` coloring gradient index `g` with palette entry `g + i` folded back
 * into 0..63.
 *
 * @param icon                          The redrawn icon.
 * @param palette                       The icon's palette.
 * @return                              The atlas, its cells the size of `icon.rect`, transparent outside the icon.
 */
RgbaImage buffIconAtlas(const RedrawnBuffIcon &icon, const Palette &palette);

/**
 * @param icon                          The redrawn icon.
 * @param lineColor                     Color of the inactive outlines.
 * @return                              The inactive icon, its outline in `lineColor` and the rest transparent, the size
 *                                      of `icon.rect`.
 */
RgbaImage buffIconOffImage(const RedrawnBuffIcon &icon, Color lineColor);
