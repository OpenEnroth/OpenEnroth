#include "OefSnapshots.h"

#include <algorithm>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

#include "Library/Binary/BinarySerialization.h"
#include "Library/Compression/ZlibInputStream.h"
#include "Library/Compression/ZlibOutputStream.h"
#include "Library/Font/Font.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobInputStream.h"
#include "Utility/String/Unicode.h"

static_assert(Font::MAX_HEIGHT <= std::numeric_limits<decltype(OefHeader::height)>::max());
static_assert(Font::MAX_GLYPH_WIDTH <= std::numeric_limits<decltype(OefGlyph::width)>::max());
static_assert(Font::MIN_GLYPH_SPACING >= std::numeric_limits<decltype(OefGlyph::leftSpacing)>::min());
static_assert(Font::MAX_GLYPH_SPACING <= std::numeric_limits<decltype(OefGlyph::leftSpacing)>::max());

void snapshot(const Font &src, OefSnapshot *dst) {
    dst->glyphs.clear();
    for (int i = 0; i < src.size(); i++) {
        const GlyphMetrics &metrics = src.metrics(i);
        OefGlyph &glyph = dst->glyphs.emplace_back();
        glyph.codePoint = src.character(i);
        glyph.leftSpacing = static_cast<int8_t>(metrics.leftSpacing);
        glyph.width = static_cast<uint8_t>(metrics.width);
        glyph.rightSpacing = static_cast<int8_t>(metrics.rightSpacing);
        glyph.pixelOffset = src._offsets[i];
    }

    uint64_t payloadSize = uint64_t(src.size()) * sizeof(OefGlyph) + src._pixels.size();
    assert(payloadSize <= std::numeric_limits<uint32_t>::max()); // The format stores it in 32 bits.

    std::ranges::copy(OEF_SIGNATURE, dst->header.signature.begin());
    dst->header.version = OEF_VERSION;
    dst->header.height = static_cast<uint8_t>(src.height());
    dst->header.glyphCount = src.size();
    dst->header.decompressedSize = payloadSize;
    dst->pixels = Blob::share(src._pixels);
}

void reconstruct(const OefSnapshot &src, Font *dst) {
    std::vector<char32_t> characters;
    std::vector<GlyphMetrics> metrics;
    std::vector<size_t> offsets;
    for (const OefGlyph &glyph : src.glyphs) {
        characters.push_back(glyph.codePoint);
        metrics.push_back(GlyphMetrics(glyph.leftSpacing, glyph.width, glyph.rightSpacing));
        offsets.push_back(glyph.pixelOffset);
    }

    *dst = Font::fromData(src.header.height, std::move(characters), std::move(metrics), std::move(offsets),
                          Blob::share(src.pixels));
}

void serialize(const OefSnapshot &src, OutputStream *dst) {
    serialize(src.header, dst);

    ZlibOutputStream payload(dst);
    serialize(src.glyphs, &payload, tags::unsized);
    payload.write(src.pixels);
    payload.close();
}

void deserialize(const Blob &src, OefSnapshot *dst) {
    BlobInputStream stream(src);
    deserialize(stream, &dst->header);

    const OefHeader &header = dst->header;
    if (std::string_view(header.signature.data(), header.signature.size()) != OEF_SIGNATURE)
        throw Exception("Cannot decode font '{}': not an OpenEnroth font file", src.displayPath());
    if (header.version != OEF_VERSION)
        throw Exception("Cannot decode font '{}': unsupported OpenEnroth font version {}", src.displayPath(),
                        header.version);
    if (header.height == 0 && header.glyphCount != 0)
        throw Exception("Cannot decode font '{}': invalid font height {}", src.displayPath(), header.height);

    uint64_t compressedSize = src.size() - stream.position();
    uint64_t glyphTableSize = uint64_t(header.glyphCount) * sizeof(OefGlyph);
    uint64_t payloadSizeLimit = compressedSize * 1032; // Deflate's maximum ratio.
    if (header.decompressedSize < glyphTableSize || header.decompressedSize > payloadSizeLimit)
        throw Exception("Cannot decode font '{}': invalid font data size {}", src.displayPath(),
                        header.decompressedSize);

    ZlibInputStream payload(&stream);
    deserialize(payload, &dst->glyphs, tags::presized(header.glyphCount));
    dst->pixels = Blob::read(&payload, header.decompressedSize - glyphTableSize);
    payload.close(); // Checks the zlib checksum.

    detail::UnicodeMap<bool> seen(false);
    for (const OefGlyph &glyph : dst->glyphs) {
        uint32_t codePoint = glyph.codePoint; // Glyph fields can be unaligned, and Exception takes references.
        if (codePoint == 0 || codePoint > unicode::MAX_CODE_POINT || seen.value(codePoint))
            throw Exception("Cannot decode font '{}': invalid code point U+{:04X} in glyph table", src.displayPath(),
                            codePoint);

        size_t size = static_cast<size_t>(glyph.width) * header.height;
        if (glyph.pixelOffset > dst->pixels.size() || size > dst->pixels.size() - glyph.pixelOffset)
            throw Exception("Cannot decode font '{}': invalid glyph data for U+{:04X}", src.displayPath(), codePoint);

        seen.insert(codePoint, true);
    }
}
