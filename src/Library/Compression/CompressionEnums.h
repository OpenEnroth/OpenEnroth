#pragma once

#include "Utility/Flags.h"

enum class ZlibError {
    ZLIB_CHECKSUM_ERROR = 0x1, // The adler32 checksum after the deflate stream doesn't match the data, or is missing.
    ZLIB_STREAM_ERROR = 0x2, // The zlib header or the deflate stream is broken or cut short.
};
using enum ZlibError;
MM_DECLARE_FLAGS(ZlibErrors, ZlibError)
MM_DECLARE_OPERATORS_FOR_FLAGS(ZlibErrors)
