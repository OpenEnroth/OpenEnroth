#include "Render.h"

#include <algorithm>
#include <cstdint>
#include <climits>
#include <expected>
#include <span>
#include <string>
#include <utility>

#include "Library/Font/FontBuilder.h"

#include "Utility/Exception.h"
#include "Utility/String/Format.h"

std::string RenderSettings::toString() const {
    std::string gray = mode == RASTER_MONO ? "" : fmt::format(" --gray --threshold {}", threshold);
    std::string spacing;
    if (inkOffset != 0)
        spacing += fmt::format(" --ink-offset {}", inkOffset);
    if (extraAdvance != 0)
        spacing += fmt::format(" --extra-advance {}", extraAdvance);
    return fmt::format("--ppem {}{}{}{} --baseline {} --height {}{}", ppem, gray, bold ? " --bold" : "",
                       oblique ? " --oblique" : "", baseline, height, spacing);
}

InkMask makeInkMask(const RenderedGlyph &glyph, int threshold, bool bold) {
    InkMask result;
    result.left = glyph.left;
    result.top = glyph.top;
    result.rows = glyph.rows;
    result.width = glyph.width + (bold && glyph.width > 0 ? 1 : 0);
    result.advance = glyph.advance + (bold ? 1 : 0);
    result.pixels.assign(static_cast<size_t>(result.width) * result.rows, 0);

    for (int y = 0; y < glyph.rows; y++) {
        for (int x = 0; x < glyph.width; x++) {
            if (glyph.coverage[y * glyph.width + x] < threshold)
                continue;
            result.pixels[y * result.width + x] = 1;
            if (bold)
                result.pixels[y * result.width + x + 1] = 1;
        }
    }

    return result;
}

static GrayscaleImage blankCell(int width, int height) {
    if (static_cast<int64_t>(width) * height > INT_MAX)
        throw Exception("A glyph cell of {}x{} pixels is too big for an image", width, height);
    return GrayscaleImage::solid(0, width, height);
}

Font renderFont(FreeTypeFace &face, std::u32string_view characters, const RenderSettings &settings,
                RenderProblems *problems) {
    FontBuilder builder(settings.height, settings.baseline);

    for (char32_t c : characters) {
        auto glyph = face.render(c, settings.mode, settings.oblique);
        if (!glyph) {
            if (face.hasGlyph(c)) {
                problems->failed[glyph.error()] += c;
            } else {
                problems->missing += c;
            }
            continue;
        }
        InkMask mask = makeInkMask(*glyph, settings.mode == RASTER_MONO ? 1 : settings.threshold, settings.bold);

        if (mask.width == 0) {
            int advance = mask.advance + settings.extraAdvance;
            if (advance > 0) {
                builder.add(c, GlyphMetrics(0, advance, 0), blankCell(advance, settings.height));
            } else {
                builder.add(c, GlyphMetrics(0, 0, advance), GrayscaleImage());
            }
            continue;
        }

        GrayscaleImage image = blankCell(mask.width, settings.height);
        bool cropped = false;
        for (int y = 0; y < mask.rows; y++) {
            int cellY = settings.baseline - mask.top + y;
            if (cellY < 0 || cellY >= settings.height) {
                cropped |= std::ranges::contains(std::span(mask.pixels).subspan(y * mask.width, mask.width), 1);
                continue;
            }
            for (int x = 0; x < mask.width; x++)
                image[cellY][x] = mask.pixels[y * mask.width + x];
        }
        if (cropped)
            problems->cropped += c;

        int left = mask.left + settings.inkOffset;
        int right = mask.advance + settings.extraAdvance - left - mask.width;
        builder.add(c, GlyphMetrics(left, mask.width, right), image);
    }

    return std::move(builder).build();
}

int selectBitmapSize(FreeTypeFace &face, PathView path, int faceIndex) {
    std::string name = faceIndex > 0 ? fmt::format("'{}' face {}", path.displayString(), faceIndex) : fmt::format("'{}'", path.displayString());
    auto height = face.selectFirstStrike();
    if (!height)
        throw Exception("Can't select the size of bitmap font {}: {}", name, height.error());
    if (face.strikeCount() > 1) {
        fmt::println(stderr, "Bitmap font {} has {} sizes, only the first one, {} pixels high, is used.", name,
                     face.strikeCount(), *height);
    }
    return *height;
}
