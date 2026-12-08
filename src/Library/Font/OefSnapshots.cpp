#include "OefSnapshots.h"

#include <algorithm>
#include <limits>
#include <span>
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

static constexpr uint32_t MAX_CODE_POINT = 0x10FFFF;
static constexpr uint32_t MAX_INT = std::numeric_limits<int>::max();

void snapshot(const Font &src, OefSnapshot *dst) {
    dst->glyphs.clear();
    for (int i = 0; i < src.size(); i++) {
        const GlyphMetrics &metrics = src.metrics(i);
        OefGlyph &glyph = dst->glyphs.emplace_back();
        glyph.codePoint = src.character(i);
        glyph.leftSpacing = metrics.leftSpacing;
        glyph.width = metrics.width;
        glyph.rightSpacing = metrics.rightSpacing;
        glyph.pixelOffset = src._offsets[i];
    }

    uint64_t payloadSize = uint64_t(src.size()) * sizeof(OefGlyph) + src._pixels.size();
    assert(payloadSize <= std::numeric_limits<uint32_t>::max()); // The format stores it in 32 bits.

    std::ranges::copy(OEF_SIGNATURE, dst->header.signature.begin());
    dst->header.version = OEF_VERSION;
    dst->header.height = src.height();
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
    if (header.height > MAX_INT || (header.height == 0 && header.glyphCount != 0))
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
    char extra = 0;
    if (payload.read(&extra, 1) != 0) // A read that hits the end of the zlib stream also checks its checksum.
        throw Exception("Cannot decode font '{}': more font data than its header says", src.displayPath());
    if (stream.position() != src.size())
        throw Exception("Cannot decode font '{}': unexpected data after the font data", src.displayPath());

    detail::UnicodeMap<bool> seen(false);
    for (const OefGlyph &glyph : dst->glyphs) {
        if (glyph.codePoint == 0 || glyph.codePoint > MAX_CODE_POINT || seen.value(glyph.codePoint))
            throw Exception("Cannot decode font '{}': invalid code point U+{:04X} in glyph table", src.displayPath(),
                            glyph.codePoint);

        uint64_t size = uint64_t(glyph.width) * header.height;
        if (size > MAX_INT || glyph.pixelOffset > dst->pixels.size() || size > dst->pixels.size() - glyph.pixelOffset ||
            !std::ranges::all_of(std::span(static_cast<const uint8_t *>(dst->pixels.data()) + glyph.pixelOffset, size),
                                 [](uint8_t pixel) { return pixel <= Font::MAX_COLOR; }))
            throw Exception("Cannot decode font '{}': invalid glyph data for U+{:04X}", src.displayPath(),
                            glyph.codePoint);

        seen.insert(glyph.codePoint, true);
    }
}
