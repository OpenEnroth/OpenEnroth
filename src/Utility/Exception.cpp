#include "Exception.h"

#ifdef _WINDOWS
#   define WIN32_LEAN_AND_MEAN
#   include <Windows.h>
#endif

#include <cassert>
#include <string>
#include <string_view>
#include <system_error>

#include "Utility/ScopeGuard.h"
#include "Utility/String/Encoding.h"

static std::string errorMessage(std::error_code error) {
#ifdef _WINDOWS
    if (error.category() == std::system_category()) {
        // std::system_category formats with FormatMessageA, which gives the ANSI code page and not UTF-8.
        wchar_t *buffer = nullptr;
        DWORD length = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                                      nullptr,
                                      static_cast<DWORD>(error.value()),
                                      0,
                                      reinterpret_cast<wchar_t *>(&buffer),
                                      0,
                                      nullptr);
        MM_AT_SCOPE_EXIT(LocalFree(buffer));
        std::wstring_view message(buffer, length);
        message = message.substr(0, message.find_last_not_of(L" \t\r\n") + 1); // The message ends with a line break. MSVC's system_category trims trailing whitespace from it too.
        if (!message.empty())
            return txt::wideToUtf8(message);
    }
#endif
    return error.message();
}

void Exception::throwFromErrno(int error, std::string_view arg) {
    throwFromErrorCode(std::error_code(error, std::generic_category()), arg); // On Windows system_category is for GetLastError() codes.
}

void Exception::throwFromErrc(std::errc error, std::string_view arg) {
    throwFromErrorCode(std::make_error_code(error), arg);
}

void Exception::throwFromErrorCode(std::error_code error, std::string_view arg) {
    assert(error);

    throw Exception("{}: {}", arg, errorMessage(error));
}

#ifdef _WINDOWS
void Exception::throwFromWin32Error(unsigned long error, std::string_view arg) {
    throwFromErrorCode(std::error_code(static_cast<int>(error), std::system_category()), arg);
}
#endif
