#pragma once

#include <cstdint>
#include <string_view>

[[noreturn]] void throwBinarySerializationNoMoreDataError(int64_t bytesRead, int64_t bytesExpected, std::string_view typeName);
[[noreturn]] void throwBinarySerializationLeftoverDataError(int64_t bytesRead, int64_t bytesLeft, std::string_view typeName);
