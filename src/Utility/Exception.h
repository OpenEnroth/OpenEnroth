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

    [[noreturn]] static void throwFromErrno(int error, std::string_view arg);
    [[noreturn]] static void throwFromErrc(std::errc error, std::string_view arg);
    [[noreturn]] static void throwFromErrorCode(std::error_code error, std::string_view arg);
#ifdef _WINDOWS
    /**
     * Throws an `Exception` for a Windows error code, the kind that `GetLastError()` returns. The message is
     * `arg: text`, where the text is Windows' description of the code, in the user's language.
     *
     * @param error                     Nonzero Windows error code.
     * @param arg                       What the error is about, usually a path.
     */
    [[noreturn]] static void throwFromWin32Error(unsigned long error, std::string_view arg);
#endif
};
