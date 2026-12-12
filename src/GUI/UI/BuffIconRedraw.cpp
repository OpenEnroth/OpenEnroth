#include "BuffIconRedraw.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <map>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include "Engine/Graphics/AtlasLayout.h"

#include "Library/Geometry/Vec.h"
#include "Library/PixelArt/Chains.h"
#include "Library/PixelArt/DouglasPeucker.h"
#include "Library/PixelArt/Field.h"
#include "Library/PixelArt/Fitting.h"
#include "Library/PixelArt/LineFits.h"
#include "Library/PixelArt/Masks.h"
#include "Library/PixelArt/Mirror.h"
#include "Library/PixelArt/PixelMath.h"
#include "Library/PixelArt/Raster.h"
#include "Library/PixelArt/Slopes.h"
#include "Library/PixelArt/Thinning.h"
#include "Library/PixelArt/Tracing.h"

static constexpr double scale = 1.5;
static constexpr double gridShift = 0.25 / scale; // A quarter of an output pixel, in source pixels.
static constexpr int canvasMargin = 3;
static constexpr int maxGradientIndex = 63;
static constexpr int frameCount = 126;

enum class RedrawMethod {
    REDRAW_METHOD_LOCAL_FIT,
    REDRAW_METHOD_SKULL,
    REDRAW_METHOD_BOLT,
    REDRAW_METHOD_STRAIGHT,
    REDRAW_METHOD_DROP,
    REDRAW_METHOD_CROSS,
    REDRAW_METHOD_SWORD,
    REDRAW_METHOD_SHIELD,
    REDRAW_METHOD_PENTAGRAM,
    REDRAW_METHOD_SUN,
};
using enum RedrawMethod;

/**
 * How each buff icon is redrawn, by icon index, `isn-01` first.
 */
static constexpr std::array<RedrawMethod, 14> redrawMethods = {{
    REDRAW_METHOD_LOCAL_FIT, // Feather Fall.
    REDRAW_METHOD_LOCAL_FIT, // Resist Fire.
    REDRAW_METHOD_BOLT, // Resist Air.
    REDRAW_METHOD_DROP, // Resist Water.
    REDRAW_METHOD_LOCAL_FIT, // Resist Mind.
    REDRAW_METHOD_STRAIGHT, // Resist Earth.
    REDRAW_METHOD_CROSS, // Resist Body.
    REDRAW_METHOD_SWORD, // Heroism.
    REDRAW_METHOD_LOCAL_FIT, // Haste.
    REDRAW_METHOD_SHIELD, // Shield.
    REDRAW_METHOD_STRAIGHT, // Stone Skin.
    REDRAW_METHOD_PENTAGRAM, // Protection from Magic.
    REDRAW_METHOD_SKULL, // Immolation.
    REDRAW_METHOD_SUN, // Day of the Gods.
}};

namespace {
/**
 * A buff icon at 1x with its line art found: the icon's outline index, the panel's painted outline where it touches
 * the icon, the rim of the icon's shape, and the pockets too small to stay open at any scale.
 */
struct IconArt {
    GrayscaleImageView pixels;
    Pointi position;
    Image<bool> inside; // Pixels with a gradient index.
    Image<bool> panelLine; // Pixels the panel has painted in the line color.
    Image<bool> stroke; // The line art.
    int strokeIndex = 0;

    [[nodiscard]] int width() const {
        return pixels.width();
    }

    [[nodiscard]] int height() const {
        return pixels.height();
    }

    [[nodiscard]] Image<bool> shape() const {
        Image<bool> result = Image<bool>::uninitialized(pixels.size());
        for (int y = 0; y < height(); y++)
            for (int x = 0; x < width(); x++)
                result[y][x] = inside[y][x] || stroke[y][x];
        return result;
    }
};

/**
 * The output pixels an icon is redrawn into, the icon's box scaled with a margin around it.
 */
struct Canvas {
    Pointi position; // The icon's top left corner in panel pixels.
    int left = 0; // Top left corner in output pixels.
    int top = 0;
    int width = 0;
    int height = 0;

    [[nodiscard]] double sourceX(int x, double offset = 0.0) const {
        return (x + left + 0.5 - offset) / scale + gridShift - position.x;
    }

    [[nodiscard]] double sourceY(int y, double offset = 0.0) const {
        return (y + top + 0.5 - offset) / scale + gridShift - position.y;
    }

    [[nodiscard]] Vec2d toOutput(Vec2d p) const {
        return Vec2d((p.x + position.x - gridShift) * scale - left, (p.y + position.y - gridShift) * scale - top);
    }

    [[nodiscard]] Image<bool> blank() const {
        return Image<bool>::solid(false, width, height);
    }

    void plot(Image<bool> *mask, std::span<const Pointi> pixels) const {
        for (Pointi p : pixels)
            if (p.x >= 0 && p.x < width && p.y >= 0 && p.y < height)
                (*mask)[p] = true;
    }
};

struct Drawing {
    Image<bool> outline;
    Image<bool> interior;
    Vec2d offset; // Shift of the drawing against the canvas grid, in output pixels, that the fill follows.
};

struct BoundingBox {
    int minX = 0;
    int maxX = 0;
    int minY = 0;
    int maxY = 0;
};

/**
 * A part of an icon to draw mirror symmetric: inside `box`, icon column `x` mirrors onto column `k - x`.
 */
struct MirrorBox {
    int k = 0;
    Recti box; // In icon pixels.
};

struct LocalFitOptions {
    bool thinSource = true; // Whether the art is thinned to one pixel before it's scaled.
    std::optional<MirrorBox> mirror;
};
} // namespace

static double sign(double value) {
    return value > 0 ? 1.0 : value < 0 ? -1.0 : 0.0;
}

static std::optional<Vec2d> intersectLines(Vec2d p1, Vec2d p2, Vec2d p3, Vec2d p4) {
    Vec2d d1 = p2 - p1;
    Vec2d d2 = p4 - p3;
    double den = d1.x * d2.y - d1.y * d2.x;
    if (std::abs(den) < 1e-9)
        return std::nullopt;
    double t = ((p3.x - p1.x) * d2.y - (p3.y - p1.y) * d2.x) / den;
    return p1 + d1 * t;
}

static Vec2d pixelCenter(Pointi p) {
    return Vec2d(p.x + 0.5, p.y + 0.5);
}

static BoundingBox boundingBox(ImageView<bool> mask) {
    BoundingBox result = {mask.width(), -1, mask.height(), -1};
    for (int y = 0; y < mask.height(); y++) {
        for (int x = 0; x < mask.width(); x++) {
            if (!mask[y][x])
                continue;
            result.minX = std::min(result.minX, x);
            result.maxX = std::max(result.maxX, x);
            result.minY = std::min(result.minY, y);
            result.maxY = std::max(result.maxY, y);
        }
    }
    assert(result.maxX >= 0);
    return result;
}

static std::vector<Vec2d> rimCenters(ImageView<bool> shape) {
    std::vector<Vec2d> result;
    for (const std::vector<Pointi> &loop : traceRims(shape))
        for (Pointi p : loop)
            result.push_back(pixelCenter(p));
    return result;
}

static IconArt findIconArt(const BuffIconSource &source, RgbaImageView panel, Color lineColor) {
    static constexpr int lineColorTolerance = 12;

    IconArt art;
    art.pixels = source.image;
    art.position = source.position;
    int w = art.width();
    int h = art.height();
    assert(Recti(0, 0, panel.width(), panel.height()).contains(Recti(source.position, source.image.size())));

    art.inside = Image<bool>::uninitialized(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            art.inside[y][x] = art.pixels[y][x] <= maxGradientIndex;

    // The outline is drawn in one index, the most common one along the edge of the icon.
    std::array<int, 256> counts = {};
    Image<bool> edge = borderPixels(art.inside);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (edge[y][x])
                counts[art.pixels[y][x]]++;
    art.strokeIndex = static_cast<int>(std::ranges::max_element(counts) - counts.begin());

    art.panelLine = Image<bool>::uninitialized(w, h);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            Color c = panel[source.position.y + y][source.position.x + x];
            int distance = std::abs(c.r - lineColor.r) + std::abs(c.g - lineColor.g) + std::abs(c.b - lineColor.b);
            art.panelLine[y][x] = distance <= lineColorTolerance;
        }
    }

    // The panel's painted outline counts where it touches the icon, the art leaves gaps in a few outlines.
    auto isInside = [&](int x, int y) {
        return x >= 0 && x < w && y >= 0 && y < h && art.inside[y][x];
    };
    art.stroke = Image<bool>::uninitialized(w, h);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            bool grown = isInside(x, y) || isInside(x - 1, y) || isInside(x + 1, y) || isInside(x, y - 1) || isInside(x, y + 1);
            art.stroke[y][x] = art.pixels[y][x] == art.strokeIndex || (art.panelLine[y][x] && grown);
        }
    }

    // The outline is closed where the art lets the fill touch the outside.
    Image<bool> rim = borderPixels(art.shape());
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            art.stroke[y][x] = art.stroke[y][x] || rim[y][x];

    // Pockets of one or two pixels enclosed by the outline are too small to stay open at any scale.
    Image<bool> seen = Image<bool>::solid(false, w, h);
    std::vector<Pointi> group;
    std::vector<Pointi> stack;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (art.stroke[y][x] || seen[y][x])
                continue;
            group.clear();
            stack.assign(1, Pointi(x, y));
            bool onEdge = false;
            while (!stack.empty()) {
                Pointi p = stack.back();
                stack.pop_back();
                if (p.x < 0 || p.x >= w || p.y < 0 || p.y >= h || seen[p] || art.stroke[p])
                    continue;
                seen[p] = true;
                group.push_back(p);
                onEdge = onEdge || p.x == 0 || p.y == 0 || p.x == w - 1 || p.y == h - 1;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++)
                        if (dx || dy)
                            stack.emplace_back(p.x + dx, p.y + dy);
            }
            if (group.size() <= 2 && !onEdge)
                for (Pointi p : group)
                    art.stroke[p] = true;
        }
    }
    return art;
}

static Canvas makeCanvas(const IconArt &art) {
    Canvas result;
    result.position = art.position;
    result.left = floorToInt((art.position.x - gridShift) * scale) - canvasMargin;
    result.top = floorToInt((art.position.y - gridShift) * scale) - canvasMargin;
    int right = ceilToInt((art.position.x + art.width() - gridShift) * scale) + canvasMargin;
    int bottom = ceilToInt((art.position.y + art.height() - gridShift) * scale) + canvasMargin;
    result.width = right - result.left;
    result.height = bottom - result.top;
    return result;
}

static Drawing withEnclosedInterior(Image<bool> outline, Vec2d offset) {
    Image<bool> outside = floodOutside(outline);
    Image<bool> interior = Image<bool>::uninitialized(outline.size());
    for (int y = 0; y < outline.height(); y++)
        for (int x = 0; x < outline.width(); x++)
            interior[y][x] = !outside[y][x] && !outline[y][x];
    return {std::move(outline), std::move(interior), offset};
}

/**
 * The icon's line art scaled with nearest neighbor, then thinned back to one pixel, preferring the pixels that lie on
 * straight lines fitted to the 1x art around each pixel: the box fit in a 5x5 window where it holds, and the straight
 * runs along the line where it doesn't, at corners and zigzags.
 *
 * @param art                       The icon.
 * @param canvas                    The output canvas.
 * @param options                   Whether the art is thinned first, and the part made symmetric.
 * @return                          The drawing.
 */
static Drawing drawLocalFit(const IconArt &art, const Canvas &canvas, const LocalFitOptions &options) {
    static constexpr int boxRadius = 2;
    static constexpr int maxRunLength = 5;
    static constexpr double fitTolerance = 0.45;
    static constexpr double tieBias = 1e-6; // A line can land exactly between two output pixels, all ties go one way.
    static constexpr double reachTolerance = 0.3;

    int w = canvas.width;
    int h = canvas.height;
    std::vector<double> sx(w);
    std::vector<double> sy(h);
    std::vector<int> ix(w);
    std::vector<int> iy(h);
    for (int x = 0; x < w; x++) {
        sx[x] = canvas.sourceX(x);
        ix[x] = floorToInt(sx[x]);
    }
    for (int y = 0; y < h; y++) {
        sy[y] = canvas.sourceY(y);
        iy[y] = floorToInt(sy[y]);
    }
    auto isOnArt = [&](int x, int y) {
        return ix[x] >= 0 && ix[x] < art.width() && iy[y] >= 0 && iy[y] < art.height();
    };

    Image<bool> skeleton = options.thinSource ? thinKeepingEnds(art.stroke) : thin(art.stroke);
    ImageView<bool> source = options.thinSource ? skeleton : art.stroke;
    Image<bool> nearest = canvas.blank();
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            nearest[y][x] = isOnArt(x, y) && source[iy[y]][ix[x]];

    auto toX = [&](double v) {
        return floorToInt((v + canvas.position.x - gridShift) * scale - canvas.left + tieBias);
    };
    auto toY = [&](double v) {
        return floorToInt((v + canvas.position.y - gridShift) * scale - canvas.top + tieBias);
    };

    std::vector<PixelLineFit> fits = localLineFits(skeleton, boxRadius, fitTolerance);
    Image<bool> fitted = Image<bool>::solid(false, skeleton.size());
    for (const PixelLineFit &fit : fits)
        fitted[fit.pixel] = true;
    auto isJunction = [&](Pointi p) {
        int count = 0;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
                if ((dx || dy) && p.x + dx >= 0 && p.x + dx < skeleton.width() && p.y + dy >= 0 && p.y + dy < skeleton.height() && skeleton[p.y + dy][p.x + dx])
                    count++;
        return count > 2;
    };
    for (const PixelLineFit &fit : runLineFits(skeleton, maxRunLength, fitTolerance))
        if (!fitted[fit.pixel] && !isJunction(fit.pixel))
            fits.push_back(fit);

    Image<bool> preferred = canvas.blank();
    for (const PixelLineFit &fit : fits) {
        int px = fit.pixel.x;
        int py = fit.pixel.y;
        Vec2d c = fit.center;
        Vec2d d = fit.direction;
        // A run that ends at the pixel, at a corner, only reaches to the pixel, not past it.
        auto reaches = [&](double qx, double qy) {
            return !fit.side || (qx - px - 0.5) * fit.side->x + (qy - py - 0.5) * fit.side->y >= -reachTolerance;
        };
        if (std::abs(d.x) >= std::abs(d.y)) {
            for (int x = toX(px); x <= toX(px + 1); x++) {
                if (x < 0 || x >= w || !(px <= sx[x] && sx[x] < px + 1))
                    continue;
                double yv = c.y + (sx[x] - c.x) * d.y / d.x;
                int y = toY(yv);
                if (y >= 0 && y < h && reaches(sx[x], yv))
                    preferred[y][x] = true;
            }
        } else {
            for (int y = toY(py); y <= toY(py + 1); y++) {
                if (y < 0 || y >= h || !(py <= sy[y] && sy[y] < py + 1))
                    continue;
                double xv = c.x + (sy[y] - c.y) * d.x / d.y;
                int x = toX(xv);
                if (x >= 0 && x < w && reaches(xv, sy[y]))
                    preferred[y][x] = true;
            }
        }
    }

    Image<bool> combined = canvas.blank();
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            combined[y][x] = nearest[y][x] || preferred[y][x];
    Image<bool> stroke = trimTails(thinPreferring(combined, preferred));

    if (options.mirror) {
        Recti box = options.mirror->box;
        double axis = ((options.mirror->k + 1) / 2.0 + canvas.position.x - gridShift) * scale - canvas.left;
        int k = roundHalfEven(2 * axis - 1);
        Image<bool> inBox = canvas.blank();
        Image<bool> half = canvas.blank();
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                inBox[y][x] = sx[x] >= box.x && sx[x] < box.x + box.w && sy[y] >= box.y && sy[y] < box.y + box.h;
                half[y][x] = stroke[y][x] && inBox[y][x];
            }
        }
        Image<bool> mirrored = mirrorMask(half, MIRROR_AXIS_VERTICAL, k);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                stroke[y][x] = inBox[y][x] ? mirrored[y][x] : stroke[y][x];
    }

    // Enclosed is not enough: a pixel the art leaves transparent stays transparent, like the knight's mouth.
    Image<bool> outside = floodOutside(stroke);
    Image<bool> interior = canvas.blank();
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            bool drawn = isOnArt(x, y) && (art.inside[iy[y]][ix[x]] || art.stroke[iy[y]][ix[x]]);
            interior[y][x] = !outside[y][x] && !stroke[y][x] && drawn;
        }
    }
    return {std::move(stroke), std::move(interior), Vec2d()};
}

/**
 * The outline of a lightning bolt as horizontal lines and slants in the bolt's direction, from lower left to upper
 * right. The loop of pixel edges goes down one side of the bolt and up the other. A slant steps left while going down
 * and right while going up, so a horizontal step the other way is a zig: each run of those is a horizontal line at
 * the row of its longest run of horizontal steps, and the one pixel turn at the zig's point goes with it. Each
 * stretch between zigs, or between a zig and the place where the loop turns from going down to going up, is a slant
 * on the nearest regular slope that runs the bolt's way. Two slants that only meet far past a flat end get a
 * horizontal line across the end.
 *
 * @param shape                     The bolt's shape.
 * @param[out] slopes               The slope of each edge.
 * @return                          The vertices, through the centers of the outline pixels, where neighboring lines
 *                                  meet.
 */
static std::vector<Vec2d> boltOutline(ImageView<bool> shape, std::vector<SlopeSnap> *slopes) {
    enum class LineKind { LINE_KIND_SLANT, LINE_KIND_ZIG, LINE_KIND_END };
    using enum LineKind;
    struct Line {
        Vec2d point;
        Vec2d direction;
        LineKind kind;
    };

    std::vector<std::vector<Pointi>> loops = traceCracks(shape);
    const std::vector<Pointi> &loop = *std::ranges::max_element(loops, std::less(), [](const std::vector<Pointi> &l) { return l.size(); });
    int n = loop.size();
    std::vector<Vec2d> steps(n);
    std::vector<Vec2d> centers(n);
    std::vector<int> vertical(n);
    for (int k = 0; k < n; k++) {
        Vec2d a(loop[k].x, loop[k].y);
        Vec2d b(loop[(k + 1) % n].x, loop[(k + 1) % n].y);
        steps[k] = b - a;
        centers[k] = (a + b) / 2.0 + Vec2d(-steps[k].y, steps[k].x) * 0.5;
        vertical[k] = static_cast<int>(sign(steps[k].y));
    }

    // The vertical direction each step is travelling in: its own, or the last vertical step's before it.
    std::vector<int> context(n);
    int last = *std::ranges::find_if(vertical.rbegin(), vertical.rend(), [](int v) { return v != 0; });
    for (int k = 0; k < n; k++) {
        if (vertical[k])
            last = vertical[k];
        context[k] = last;
    }

    // Start where the loop turns from going down to going up, or back.
    int start = 0;
    while (start < n && context[start] == context[(start + n - 1) % n])
        start++;

    struct Group {
        LineKind kind;
        std::vector<int> steps;
    };
    std::vector<Group> groups;
    for (int i = 0; i < n; i++) {
        int k = (start + i) % n;
        std::optional<LineKind> kind;
        if (!vertical[k])
            kind = sign(steps[k].x) * context[k] < 0 ? LINE_KIND_SLANT : LINE_KIND_ZIG;
        bool turned = !groups.empty() && context[k] != context[groups.back().steps.back()];
        if (groups.empty() || turned || (kind && *kind != groups.back().kind)) {
            groups.push_back({kind.value_or(LINE_KIND_SLANT), {k}});
        } else {
            groups.back().steps.push_back(k);
        }
    }

    auto meanOf = [&](std::span<const int> indices) {
        Vec2d sum;
        for (int k : indices)
            sum += centers[k];
        return sum / static_cast<double>(indices.size());
    };

    std::vector<Pointi> allowed;
    for (Pointi slope : regularSlopes())
        if (slope.y != 0 && slope.x * slope.y < 0)
            allowed.push_back(slope);

    std::vector<Line> lines;
    for (const Group &group : groups) {
        if (group.kind == LINE_KIND_ZIG) {
            std::vector<int> best;
            std::vector<int> run;
            for (int k : group.steps) {
                if (!vertical[k]) {
                    run.push_back(k);
                    if (run.size() > best.size())
                        best = run;
                } else {
                    run.clear();
                }
            }
            lines.push_back({meanOf(best), Vec2d(sign(steps[best[0]].x), 0.0), LINE_KIND_ZIG});
            continue;
        }

        // Horizontal steps before the first vertical one or after the last belong to a flat end, not the slant.
        auto first = std::ranges::find_if(group.steps, [&](int k) { return vertical[k] != 0; });
        auto lastVertical = std::ranges::find_if(group.steps.rbegin(), group.steps.rend(), [&](int k) { return vertical[k] != 0; });
        if (std::ranges::count_if(group.steps, [&](int k) { return vertical[k] != 0; }) < 2)
            continue;
        std::span<const int> core(first, lastVertical.base());
        Vec2d total;
        for (int k : core)
            total += steps[k];
        double angle = std::atan2(total.y, total.x);
        Pointi best = *std::ranges::min_element(allowed, std::less(), [&](Pointi q) {
            return std::abs(floorMod(std::atan2(q.y, q.x) - angle + std::numbers::pi, 2 * std::numbers::pi) - std::numbers::pi);
        });
        double length = std::hypot(best.x, best.y);
        lines.push_back({meanOf(core), Vec2d(best.x / length, best.y / length), LINE_KIND_SLANT});
    }

    double minY = std::ranges::min(centers, std::less(), &Vec2d::y).y;
    double maxY = std::ranges::max(centers, std::less(), &Vec2d::y).y;
    std::vector<Line> full;
    int count = lines.size();
    for (int k = 0; k < count; k++) {
        const Line &a = lines[(k + count - 1) % count];
        const Line &b = lines[k];
        if (a.kind == LINE_KIND_SLANT && b.kind == LINE_KIND_SLANT) {
            std::optional<Vec2d> x = intersectLines(a.point, a.point + a.direction, b.point, b.point + b.direction);
            double endY = a.direction.y > 0 ? maxY : minY;
            if (!x || std::abs(x->y - endY) > 2.5)
                full.push_back({Vec2d(0.0, endY), Vec2d(-sign(a.direction.y), 0.0), LINE_KIND_END});
        }
        full.push_back(b);
    }

    int m = full.size();
    std::vector<Vec2d> result;
    slopes->clear();
    for (int k = 0; k < m; k++) {
        const Line &a = full[(k + m - 1) % m];
        const Line &b = full[k];
        std::optional<Vec2d> x = intersectLines(a.point, a.point + a.direction, b.point, b.point + b.direction);
        result.push_back(x ? *x : (a.point + b.point) / 2.0);
        Pointi slope = *std::ranges::min_element(regularSlopes(), std::less(), [&](Pointi q) {
            double length = std::hypot(q.x, q.y);
            return std::hypot(q.x / length - b.direction.x, q.y / length - b.direction.y);
        });
        slopes->push_back({slope, true});
    }
    return result;
}

static Drawing drawPolygon(const Canvas &canvas, std::span<const Pointi> vertices) {
    Image<bool> outline = canvas.blank();
    int m = vertices.size();
    for (int i = 0; i < m; i++)
        canvas.plot(&outline, linePixels(pixelCenter(vertices[i]), pixelCenter(vertices[(i + 1) % m])));
    return withEnclosedInterior(std::move(outline), Vec2d());
}

/**
 * @param canvas                    The output canvas.
 * @param vertices                  Points in icon pixels.
 * @return                          The points on the canvas, in units where a whole number is a pixel center.
 */
static std::vector<Vec2d> idealVertices(const Canvas &canvas, std::span<const Vec2d> vertices) {
    std::vector<Vec2d> result;
    for (Vec2d v : vertices)
        result.push_back(canvas.toOutput(v) - Vec2d(0.5, 0.5));
    return result;
}

static Drawing drawBolt(const IconArt &art, const Canvas &canvas) {
    std::vector<SlopeSnap> slopes;
    std::vector<Vec2d> vertices = boltOutline(art.shape(), &slopes);
    std::optional<std::vector<Pointi>> placed = placeOnSlopes(idealVertices(canvas, vertices), slopes);
    assert(placed);
    return drawPolygon(canvas, *placed);
}

/**
 * An outline of straight segments only, like the mountains: the outline traced coarsely into its corners, each edge
 * snapped to a regular slope with its corners on whole pixels, and the lines inside as straight segments between the
 * corners of their own traces.
 *
 * @param art                       The icon.
 * @param canvas                    The output canvas.
 * @return                          The drawing.
 */
static Drawing drawStraight(const IconArt &art, const Canvas &canvas) {
    static constexpr double outlineEpsilon = 1.0;
    static constexpr double lineEpsilon = 0.8;
    static constexpr double rimShare = 0.7;

    Image<bool> shape = art.shape();
    std::vector<std::vector<Pointi>> rims = traceRims(shape);
    const std::vector<Pointi> &rim = *std::ranges::max_element(rims, std::less(), [](const std::vector<Pointi> &l) { return l.size(); });
    std::vector<Vec2d> loop;
    for (Pointi p : insertConcaveCorners(rim, shape))
        loop.push_back(pixelCenter(p));
    std::vector<Vec2d> corners;
    for (int i : douglasPeuckerLoop(loop, outlineEpsilon))
        corners.push_back(loop[i]);

    int m = corners.size();
    std::vector<Vec2d> ideal = idealVertices(canvas, corners);
    std::vector<SlopeSnap> slopes;
    for (int i = 0; i < m; i++)
        slopes.push_back(snapToSlope(corners[(i + 1) % m] - corners[i]));
    std::optional<std::vector<Pointi>> placed = placeOnSlopes(ideal, slopes);
    if (!placed) {
        placed.emplace();
        for (Vec2d v : ideal)
            placed->emplace_back(roundHalfEven(v.x), roundHalfEven(v.y));
    }

    Image<bool> stroke = canvas.blank();
    auto draw = [&](Pointi a, Pointi b) {
        canvas.plot(&stroke, linePixels(pixelCenter(a), pixelCenter(b)));
    };
    for (int i = 0; i < m; i++)
        draw((*placed)[i], (*placed)[(i + 1) % m]);
    Image<bool> outline = Image<bool>::copy(stroke);

    // Lines inside: chains of the art thinned to one pixel that don't run along the rim.
    Image<bool> skeleton = thinKeepingEnds(art.stroke);
    Image<int> depth = distanceToOutside(shape);
    auto toPixel = [&](Vec2d p) {
        Vec2d q = canvas.toOutput(p);
        return Pointi(floorToInt(q.x), floorToInt(q.y));
    };
    for (const PixelChain &chain : pixelChains(skeleton)) {
        int nearRim = std::ranges::count_if(chain.pixels, [&](Pointi p) { return depth[p] <= 2; });
        if (nearRim >= rimShare * chain.pixels.size())
            continue;
        std::vector<Vec2d> points;
        for (Pointi p : chain.pixels)
            points.push_back(pixelCenter(p));
        std::vector<int> keep = douglasPeucker(points, lineEpsilon);
        for (size_t i = 0; i + 1 < keep.size(); i++)
            draw(toPixel(points[keep[i]]), toPixel(points[keep[i + 1]]));
    }

    Image<bool> outside = floodOutside(outline);
    Image<bool> interior = canvas.blank();
    for (int y = 0; y < canvas.height; y++) {
        for (int x = 0; x < canvas.width; x++) {
            stroke[y][x] = outline[y][x] || (stroke[y][x] && !outside[y][x]);
            interior[y][x] = !outside[y][x] && !stroke[y][x];
        }
    }
    return {std::move(stroke), std::move(interior), Vec2d()};
}

/**
 * A drop: a circle fitted to the lower part of the outline, a point on the axis at the top, and the two lines from
 * the point that touch the circle.
 *
 * @param art                       The icon.
 * @param canvas                    The output canvas.
 * @return                          The drawing.
 */
static Drawing drawDrop(const IconArt &art, const Canvas &canvas) {
    static constexpr double lowerShare = 0.45;

    Image<bool> shape = art.shape();
    BoundingBox box = boundingBox(shape);
    std::vector<Vec2d> lower;
    for (Vec2d p : rimCenters(shape))
        if (p.y >= box.maxY + 0.5 - lowerShare * (box.maxY - box.minY))
            lower.push_back(p);
    CircleFit fit = fitCircle(lower);

    double axisX = (box.minX + box.maxX) / 2.0 + 0.5;
    Vec2d c = canvas.toOutput(Vec2d(axisX, fit.center.y));
    Pointi centerPixel(floorToInt(c.x), roundHalfEven(c.y - 0.5));
    Vec2d center = pixelCenter(centerPixel);
    Vec2d offset = center - c;
    int radius = roundHalfEven(fit.radius * scale);
    double tipY = canvas.toOutput(Vec2d(axisX, box.minY + 0.5)).y + offset.y;
    double cosTangent = std::min(radius / (center.y - tipY), 0.999);
    double sinTangent = std::sqrt(1 - cosTangent * cosTangent);
    double tangentY = center.y - radius * cosTangent;

    Image<bool> lines = canvas.blank();
    for (int side : {-1, 1})
        canvas.plot(&lines, linePixels(Vec2d(center.x, tipY), Vec2d(center.x + side * radius * sinTangent, tangentY)));
    for (Pointi p : circlePixels(centerPixel, radius))
        if (p.y + 0.5 >= tangentY)
            canvas.plot(&lines, std::span(&p, 1));
    return withEnclosedInterior(mirrorMask(lines, MIRROR_AXIS_VERTICAL, 2 * centerPixel.x), offset);
}

/**
 * A sun: a disc with five rays, each ray a triangle standing on the disc, the first one straight up. The disc is
 * fitted to the outline pixels around the middle, the rays reach as far as the icon does.
 *
 * @param art                       The icon.
 * @param canvas                    The output canvas.
 * @return                          The drawing.
 */
static Drawing drawSun(const IconArt &art, const Canvas &canvas) {
    static constexpr double discInner = 3.0;
    static constexpr double discOuter = 6.5;
    static constexpr double rayHalfAngle = 24.0;

    Image<bool> shape = art.shape();
    BoundingBox box = boundingBox(shape);
    double axisX = (box.minX + box.maxX) / 2.0 + 0.5;
    double sumY = 0;
    int count = 0;
    for (int y = 0; y < shape.height(); y++) {
        for (int x = 0; x < shape.width(); x++) {
            if (shape[y][x]) {
                sumY += y;
                count++;
            }
        }
    }
    double centerY = sumY / count + 0.5;
    std::vector<Vec2d> disc;
    for (int y = 0; y < art.height(); y++) {
        for (int x = 0; x < art.width(); x++) {
            if (!art.stroke[y][x])
                continue;
            Vec2d p = pixelCenter(Pointi(x, y));
            double distance = std::hypot(p.x - axisX, p.y - centerY);
            if (distance > discInner && distance < discOuter)
                disc.push_back(p);
        }
    }
    CircleFit fit = fitCircle(disc);

    double cos18 = std::cos(toRadians(18));
    double cos36 = std::cos(toRadians(36));
    double rayLength = std::min({(axisX - box.minX - 0.5) / cos18, (box.maxX + 0.5 - axisX) / cos18, fit.center.y - box.minY - 0.5,
                                 (box.maxY + 0.5 - fit.center.y) / cos36});
    Vec2d c = canvas.toOutput(Vec2d(axisX, fit.center.y));
    Pointi centerPixel(floorToInt(c.x), roundHalfEven(c.y - 0.5));
    Vec2d center = pixelCenter(centerPixel);
    int radius = roundHalfEven(fit.radius * scale);

    Image<bool> lines = canvas.blank();
    canvas.plot(&lines, circlePixels(centerPixel, radius));
    double half = toRadians(rayHalfAngle);
    for (int k = 0; k < 5; k++) {
        double a = -std::numbers::pi / 2 + k * 2 * std::numbers::pi / 5;
        Vec2d tip(center.x + rayLength * scale * std::cos(a), center.y + rayLength * scale * std::sin(a));
        for (int side : {-1, 1}) {
            Vec2d base(center.x + radius * std::cos(a + side * half), center.y + radius * std::sin(a + side * half));
            canvas.plot(&lines, linePixels(base, tip));
        }
    }
    return withEnclosedInterior(mirrorMask(lines, MIRROR_AXIS_VERTICAL, 2 * centerPixel.x), center - c);
}

/**
 * A pentagram in a circle: the circle fitted to the outline, and the star's points on the circle.
 *
 * @param art                       The icon.
 * @param canvas                    The output canvas.
 * @return                          The drawing.
 */
static Drawing drawPentagram(const IconArt &art, const Canvas &canvas) {
    CircleFit fit = fitCircle(rimCenters(art.shape()));
    Vec2d c = canvas.toOutput(fit.center);
    Pointi centerPixel(floorToInt(c.x), floorToInt(c.y));
    Vec2d center = pixelCenter(centerPixel);
    int radius = roundHalfEven(fit.radius * scale);

    Image<bool> lines = canvas.blank();
    canvas.plot(&lines, circlePixels(centerPixel, radius));
    std::array<Vec2d, 5> tips;
    for (int k = 0; k < 5; k++) {
        double a = -std::numbers::pi / 2 + k * 2 * std::numbers::pi / 5;
        tips[k] = Vec2d(center.x + (radius + 0.5) * std::cos(a), center.y + (radius + 0.5) * std::sin(a));
    }
    for (int k = 0; k < 5; k++)
        canvas.plot(&lines, linePixels(tips[k], tips[(k + 2) % 5]));
    return withEnclosedInterior(mirrorMask(lines, MIRROR_AXIS_VERTICAL, 2 * centerPixel.x), center - c);
}

/**
 * A Greek cross: the bounding box and the arm thickness are measured on the icon, then rounded at the output scale
 * to sizes of one parity, so that the cross is centered on a pixel and mirrors exactly about both axes.
 *
 * @param art                       The icon.
 * @param canvas                    The output canvas.
 * @return                          The drawing.
 */
static Drawing drawCross(const IconArt &art, const Canvas &canvas) {
    Image<bool> shape = art.shape();
    BoundingBox box = boundingBox(shape);
    int x0 = box.minX;
    int x1 = box.maxX + 1;
    int y0 = box.minY;
    int y1 = box.maxY + 1;
    std::vector<int> cols;
    for (int x = 0; x < shape.width(); x++)
        if (shape[y0][x])
            cols.push_back(x);
    std::vector<int> rows;
    for (int y = 0; y < shape.height(); y++)
        if (shape[y][x0])
            rows.push_back(y);
    int verticalArm = cols.back() + 1 - cols.front();
    int horizontalArm = rows.back() + 1 - rows.front();

    // The output size closest to the scaled arm overhang, of the parity of the scaled arm.
    auto pick = [](int total, int arm) {
        int scaledArm = roundHalfEven(arm * scale);
        int lo = floorToInt(total * scale);
        int hi = ceilToInt(total * scale);
        std::optional<int> best;
        double bestError = 0;
        for (int n : {lo - 1, lo, hi, hi + 1}) {
            if ((n - scaledArm) % 2 != 0)
                continue;
            double error = std::abs((n - scaledArm) / 2.0 - (total - arm) / 2.0 * scale);
            if (!best || error < bestError || (error == bestError && n > *best)) {
                best = n;
                bestError = error;
            }
        }
        return std::pair(*best, scaledArm);
    };
    auto [width, verticalWidth] = pick(x1 - x0, verticalArm);
    auto [height, horizontalHeight] = pick(y1 - y0, horizontalArm);

    // The center on a pixel center for odd sizes, on a pixel corner for even ones.
    Vec2d c = canvas.toOutput(Vec2d((x0 + x1) / 2.0, (y0 + y1) / 2.0));
    double cx = width % 2 ? std::floor(c.x) + 0.5 : roundHalfEven(c.x);
    double cy = height % 2 ? std::floor(c.y) + 0.5 : roundHalfEven(c.y);

    Image<bool> filled = canvas.blank();
    for (int y = 0; y < canvas.height; y++) {
        for (int x = 0; x < canvas.width; x++) {
            double px = std::abs(x + 0.5 - cx);
            double py = std::abs(y + 0.5 - cy);
            filled[y][x] = (px < verticalWidth / 2.0 && py < height / 2.0) || (px < width / 2.0 && py < horizontalHeight / 2.0);
        }
    }
    auto isFilled = [&](int x, int y) {
        return x >= 0 && x < canvas.width && y >= 0 && y < canvas.height && filled[y][x];
    };
    Image<bool> outline = canvas.blank();
    Image<bool> interior = canvas.blank();
    for (int y = 0; y < canvas.height; y++) {
        for (int x = 0; x < canvas.width; x++) {
            bool inner = true;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                    inner = inner && isFilled(x + dx, y + dy);
            outline[y][x] = filled[y][x] && !inner;
            interior[y][x] = inner;
        }
    }
    return {std::move(outline), std::move(interior), Vec2d(cx - c.x, cy - c.y)};
}

/**
 * A shape symmetric about the diagonal, like the sword: its half-width at each step along the axis is measured on
 * the icon, and the output pixels inside are those whose distance from the axis is within the scaled half-width,
 * which makes every edge an exact 45 degree line.
 *
 * @param art                       The icon.
 * @param canvas                    The output canvas.
 * @return                          The drawing.
 */
static Drawing drawSword(const IconArt &art, const Canvas &canvas) {
    Image<bool> shape = art.shape();
    std::optional<MirrorSymmetry> symmetry = findMirrorSymmetry(shape, art.stroke);
    assert(symmetry && symmetry->axis == MIRROR_AXIS_RISING_DIAGONAL);
    int axis = symmetry->k;

    std::map<int, int> profile;
    for (int y = 0; y < shape.height(); y++) {
        for (int x = 0; x < shape.width(); x++) {
            if (!shape[y][x])
                continue;
            auto [pos, inserted] = profile.try_emplace(x - y, -1);
            pos->second = std::max(pos->second, std::abs(x + y - axis));
        }
    }
    // Pixels along a 45 degree edge alternate between two distances, the edge runs between them.
    auto profileAt = [&](int k) {
        auto pos = profile.find(k);
        return pos == profile.end() ? -9 : pos->second;
    };
    std::map<int, int> halfWidth;
    for (auto [k, width] : profile)
        halfWidth[k] = std::max(width, std::min(profileAt(k - 1), profileAt(k + 1)));

    // Half a pixel of placement on both axes puts the axis on output pixel centers.
    double phase = ((canvas.left + canvas.top + 1) / scale + 2 * gridShift - canvas.position.x - canvas.position.y - 1 - axis) * scale;
    double offset = (phase - roundHalfEven(phase)) / 2;

    Image<bool> inside = canvas.blank();
    for (int y = 0; y < canvas.height; y++) {
        for (int x = 0; x < canvas.width; x++) {
            double xi = canvas.sourceX(x, offset) - 0.5;
            double yi = canvas.sourceY(y, offset) - 0.5;
            int along = roundHalfEven(xi - yi);
            int across = roundHalfEven((xi + yi - axis) * scale);
            auto pos = halfWidth.find(along);
            double limit = pos == halfWidth.end() ? -1.0 : scale * (pos->second + 0.5) - 0.25;
            inside[y][x] = std::abs(across) <= limit;
        }
    }
    Image<bool> outline = borderPixels(inside);
    Image<bool> interior = canvas.blank();
    for (int y = 0; y < canvas.height; y++)
        for (int x = 0; x < canvas.width; x++)
            interior[y][x] = inside[y][x] && !outline[y][x];
    return {std::move(outline), std::move(interior), Vec2d(offset, offset)};
}

/**
 * A shield crossed by a band: straight top with the corners cut, straight sides, sides at 45 degrees down to a flat
 * bottom, and the band as two 45 degree lines with the art's gap between them. The sizes are measured on the icon
 * and rounded so that the outline mirrors exactly.
 *
 * @param art                       The icon.
 * @param canvas                    The output canvas.
 * @return                          The drawing.
 */
static Drawing drawShield(const IconArt &art, const Canvas &canvas) {
    Image<bool> shape = art.shape();
    BoundingBox box = boundingBox(shape);
    int bottomLeft = shape.width();
    int bottomRight = -1;
    for (int x = 0; x < shape.width(); x++) {
        if (shape[box.maxY][x]) {
            bottomLeft = std::min(bottomLeft, x);
            bottomRight = std::max(bottomRight, x);
        }
    }

    int width = roundHalfEven((box.maxX - box.minX + 1) * scale);
    if (width % 2 == 0)
        width++;
    int height = roundHalfEven((box.maxY - box.minY + 1) * scale);
    int bottom = roundHalfEven((bottomRight - bottomLeft + 1) * scale);
    if ((width - bottom) % 2)
        bottom++;
    int diagonal = (width - bottom) / 2;
    int left = roundHalfEven((box.minX + canvas.position.x - gridShift) * scale - canvas.left);
    int top = roundHalfEven((box.minY + canvas.position.y - gridShift) * scale - canvas.top);

    Image<bool> filled = canvas.blank();
    for (int r = 0; r < height; r++) {
        int inset = std::max(0, r - (height - diagonal - 1));
        int lo = r == 0 ? 1 : inset;
        int hi = r == 0 ? width - 2 : width - 1 - inset;
        for (int x = lo; x <= hi; x++)
            filled[top + r][left + x] = true;
    }
    Image<bool> outline = borderPixels(filled);

    // The band's edges: the two diagonals that hold the most outline pixels inside the shield.
    std::map<int, int> diagonalCounts;
    for (int y = box.minY + 1; y < box.maxY; y++)
        for (int x = box.minX + 1; x < box.maxX; x++)
            if (art.stroke[y][x])
                diagonalCounts[x + y]++;
    std::vector<std::pair<int, int>> ranked(diagonalCounts.begin(), diagonalCounts.end());
    std::ranges::stable_sort(ranked, std::greater(), &std::pair<int, int>::second);
    assert(ranked.size() >= 2);
    int k1 = std::min(ranked[0].first, ranked[1].first);
    int k2 = std::max(ranked[0].first, ranked[1].first);
    int band1 = roundHalfEven((k1 + 1 + canvas.position.x + canvas.position.y - 2 * gridShift) * scale - canvas.left - canvas.top - 1);
    int band2 = band1 + roundHalfEven((k2 - k1 - 1) * scale) + 1;

    Image<bool> stroke = canvas.blank();
    Image<bool> interior = canvas.blank();
    for (int y = 0; y < canvas.height; y++) {
        for (int x = 0; x < canvas.width; x++) {
            bool gap = filled[y][x] && x + y > band1 && x + y < band2;
            bool band = filled[y][x] && (x + y == band1 || x + y == band2);
            stroke[y][x] = (outline[y][x] && !gap) || band;
            interior[y][x] = filled[y][x] && !stroke[y][x] && !gap;
        }
    }
    return {std::move(stroke), std::move(interior), Vec2d()};
}

/**
 * Resamples the icon's gradient onto the canvas. The fill's indices are extended over the outline and the outside
 * first, so the gradient runs on smoothly up to wherever the redrawn outline lands.
 *
 * @param art                       The icon.
 * @param canvas                    The output canvas.
 * @param offset                    Shift of the drawing against the canvas grid, in output pixels.
 * @return                          The gradient index of every canvas pixel.
 */
static GrayscaleImage sampleIndex(const IconArt &art, const Canvas &canvas, Vec2d offset) {
    Image<double> field = Image<double>::uninitialized(art.pixels.size());
    Image<bool> known = Image<bool>::uninitialized(art.pixels.size());
    for (int y = 0; y < art.height(); y++) {
        for (int x = 0; x < art.width(); x++) {
            field[y][x] = art.pixels[y][x];
            known[y][x] = art.inside[y][x] && !art.stroke[y][x];
        }
    }
    Image<double> extended = extendField(field, known);

    GrayscaleImage result = GrayscaleImage::uninitialized(canvas.width, canvas.height);
    for (int y = 0; y < canvas.height; y++) {
        for (int x = 0; x < canvas.width; x++) {
            double value = sampleBilinear(extended, canvas.sourceX(x, offset.x), canvas.sourceY(y, offset.y));
            result[y][x] = std::clamp(roundHalfEven(value), 0, maxGradientIndex);
        }
    }
    return result;
}

RedrawnBuffIcon redrawBuffIcon(int iconIndex, const BuffIconSource &source, RgbaImageView panel, Color lineColor) {
    assert(iconIndex >= 0 && iconIndex < static_cast<int>(redrawMethods.size()));

    IconArt art = findIconArt(source, panel, lineColor);
    Canvas canvas = makeCanvas(art);
    Drawing drawing;
    switch (redrawMethods[iconIndex]) {
    case REDRAW_METHOD_LOCAL_FIT: drawing = drawLocalFit(art, canvas, {}); break;
    // The skull's teeth are drawn two pixels wide, thinning would merge them. The skull is symmetric, its flames aren't.
    case REDRAW_METHOD_SKULL: drawing = drawLocalFit(art, canvas, {.thinSource = false, .mirror = MirrorBox(21, Recti(5, 7, 12, 14))}); break;
    case REDRAW_METHOD_BOLT: drawing = drawBolt(art, canvas); break;
    case REDRAW_METHOD_STRAIGHT: drawing = drawStraight(art, canvas); break;
    case REDRAW_METHOD_DROP: drawing = drawDrop(art, canvas); break;
    case REDRAW_METHOD_CROSS: drawing = drawCross(art, canvas); break;
    case REDRAW_METHOD_SWORD: drawing = drawSword(art, canvas); break;
    case REDRAW_METHOD_SHIELD: drawing = drawShield(art, canvas); break;
    case REDRAW_METHOD_PENTAGRAM: drawing = drawPentagram(art, canvas); break;
    case REDRAW_METHOD_SUN: drawing = drawSun(art, canvas); break;
    }

    RedrawnBuffIcon result;
    result.rect = Recti(canvas.left, canvas.top, canvas.width, canvas.height);
    result.index = sampleIndex(art, canvas, drawing.offset);
    result.outline = std::move(drawing.outline);
    result.interior = std::move(drawing.interior);
    result.outlineIndex = art.strokeIndex;
    return result;
}

RgbaImage eraseBuffIconOutlines(RgbaImageView panel, std::span<const BuffIconSource> sources, Color lineColor) {
    Image<bool> known = Image<bool>::solid(true, panel.size());
    for (const BuffIconSource &source : sources) {
        IconArt art = findIconArt(source, panel, lineColor);
        for (int y = 0; y < art.height(); y++)
            for (int x = 0; x < art.width(); x++)
                if (art.stroke[y][x] || art.panelLine[y][x])
                    known[source.position.y + y][source.position.x + x] = false;
    }

    RgbaImage result = RgbaImage::copy(panel.pixels().data(), panel.size());
    Image<double> channel = Image<double>::uninitialized(panel.size());
    for (uint8_t Color::*component : {&Color::r, &Color::g, &Color::b}) {
        for (int y = 0; y < panel.height(); y++)
            for (int x = 0; x < panel.width(); x++)
                channel[y][x] = panel[y][x].*component;
        Image<double> extended = extendField(channel, known);
        for (int y = 0; y < panel.height(); y++)
            for (int x = 0; x < panel.width(); x++)
                result[y][x].*component = static_cast<uint8_t>(std::clamp(roundHalfEven(extended[y][x]), 0, 255));
    }
    return result;
}

static int foldedGradientIndex(int index) {
    index %= 2 * maxGradientIndex;
    return index >= maxGradientIndex ? 2 * maxGradientIndex - index : index;
}

RgbaImage buffIconAtlas(const RedrawnBuffIcon &icon, const Palette &palette) {
    AtlasLayout layout({16, 8}, icon.rect.size());
    RgbaImage result = RgbaImage::solid(Color(0, 0, 0, 0), layout.geometry().size());
    for (int frame = 0; frame < frameCount; frame++) {
        Recti cell = layout[frame];
        Color outlineColor = palette.colors[foldedGradientIndex(icon.outlineIndex + frame)];
        for (int y = 0; y < cell.h; y++) {
            for (int x = 0; x < cell.w; x++) {
                if (icon.outline[y][x]) {
                    result[cell.y + y][cell.x + x] = outlineColor;
                } else if (icon.interior[y][x]) {
                    result[cell.y + y][cell.x + x] = palette.colors[foldedGradientIndex(icon.index[y][x] + frame)];
                }
            }
        }
    }
    return result;
}

RgbaImage buffIconOffImage(const RedrawnBuffIcon &icon, Color lineColor) {
    RgbaImage result = RgbaImage::solid(Color(0, 0, 0, 0), icon.rect.size());
    for (int y = 0; y < icon.rect.h; y++)
        for (int x = 0; x < icon.rect.w; x++)
            if (icon.outline[y][x])
                result[y][x] = lineColor;
    return result;
}
