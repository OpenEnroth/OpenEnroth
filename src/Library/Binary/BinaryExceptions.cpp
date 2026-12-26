#include "BinaryExceptions.h"

#include "Utility/Exception.h"

[[noreturn]] void throwBinarySerializationNoMoreDataError(int64_t bytesRead, int64_t bytesExpected, std::string_view typeName) {
    throw Exception("Could not read '{}' from binary stream: expected {} bytes, got only {}", typeName, bytesExpected, bytesRead);
}

[[noreturn]] void throwBinarySerializationLeftoverDataError(int64_t bytesRead, int64_t bytesLeft, std::string_view typeName) {
    throw Exception("Unexpected data left in binary stream after reading '{}': {} bytes read, {} bytes left", typeName, bytesRead, bytesLeft);
}
