#include "Exception.h"

#include <cassert>
#include <cerrno>
#include <system_error>

void Exception::throwFromErrno(std::string_view arg) {
    assert(errno != 0);

    throw Exception("{}: {}", arg, std::generic_category().message(errno)); // On Windows system_category is for GetLastError() codes.
}

void Exception::throwFromErrc(std::errc error, std::string_view arg) {
    assert(error != std::errc());

    throw Exception("{}: {}", arg, std::make_error_code(error).message());
}

void Exception::throwFromErrorCode(std::error_code error, std::string_view arg) {
    assert(error);

    throw Exception("{}: {}", arg, error.message());
}
