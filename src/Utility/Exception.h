#pragma once

#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>

#include "Utility/String/Format.h"

class Exception : public std::runtime_error {
 public:
    template<class... Args>
    explicit Exception(fmt::format_string<Args...> fmt, Args&&... args) : std::runtime_error(fmt::format(fmt, std::forward<Args>(args)...)) {}

    // TODO(captainurist): take the errno value as a parameter, so that every call site passes the one it saw, and add a
    //                     Windows twin that takes a GetLastError() code.
    [[noreturn]] static void throwFromErrno(std::string_view arg);
    [[noreturn]] static void throwFromErrc(std::errc error, std::string_view arg);
    [[noreturn]] static void throwFromErrorCode(std::error_code error, std::string_view arg);
};
