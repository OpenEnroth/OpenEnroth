#pragma once

#include <cstdint>

#include "Utility/Memory/Blob.h"

#include "CompressionEnums.h"

namespace zlib {
/**
 * @param source                        Blob to compress.
 * @return                              Compressed blob.
 */
Blob compress(const Blob &source);

/**
 * @param source                        Blob to decompress.
 * @param sizeHint                      Expected decompressed size. If zero, a default heuristic is used.
 * @return                              Decompressed blob.
 * @throw Exception                     If the zlib header or stream is broken, or the checksum doesn't match the data.
 */
Blob uncompress(const Blob &source, size_t sizeHint = 0);

/**
 * Decompresses as much as it can, without throwing. A checksum that doesn't match is ignored, and a broken header or
 * stream gives whatever unpacks before the break, possibly nothing.
 *
 * @param source                        Blob to decompress.
 * @param sizeHint                      Expected decompressed size. If zero, a default heuristic is used.
 * @param[out] errors                   Set to the errors that were found.
 * @return                              Decompressed blob, possibly cut short.
 */
Blob uncompress(const Blob &source, size_t sizeHint, ZlibErrors *errors);

/**
 * Checks for a zlib header (RFC 1950) that zlib can decode at the start of `data`. The header has to:
 * - Use deflate, the only compression method zlib defines.
 * - Have a window size of at most 32K, the largest RFC 1950 allows.
 * - Not ask for a preset dictionary, which isn't stored in the stream and which we never have.
 * - Pass its header checksum.
 *
 * Only the two header bytes are checked, so random data passes about once in 2000 tries, and a caller should have
 * other evidence too.
 *
 * @param data                          Data to check.
 * @return                              Whether `data` starts with a zlib header that zlib can decode.
 */
bool detect(const Blob &data);

/**
 * @param data                          Data to get a checksum for.
 * @return                              CRC-32 checksum of `data`, the same on all platforms.
 */
uint32_t crc32(const Blob &data);
}; // namespace zlib
