#ifdef _WINDOWS
#   define WIN32_LEAN_AND_MEAN
#   include <Windows.h>
#endif

#include <cerrno>
#include <string>
#include <string_view>
#include <system_error>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Exception.h"

UNIT_TEST(Exception, ThrowFromErrno) {
    // throwFromErrno should give the path, then EACCES described as permission denied.
    EXPECT_THROW_MESSAGE(Exception::throwFromErrno(EACCES, "file.txt"), "file.txt: " + std::make_error_code(std::errc::permission_denied).message());
}

#ifdef _WINDOWS
UNIT_TEST(Exception, ThrowFromWin32Error) {
    // A Win32 error code should give the path, then the system's message without the line break it ends with.
    std::string message;
    try {
        Exception::throwFromWin32Error(ERROR_FILE_NOT_FOUND, "file.txt");
    } catch (const Exception &e) {
        message = e.what();
    }

    EXPECT_TRUE(message.starts_with("file.txt: "));
    EXPECT_NE(message, "file.txt: " + std::generic_category().message(ERROR_FILE_NOT_FOUND)); // Windows' text, not the errno text for the same number.
    ASSERT_GT(message.size(), std::string_view("file.txt: ").size());
    EXPECT_FALSE(std::string_view(" \t\r\n").contains(message.back()));
}
#endif
