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
#include "Utility/ScopedRollback.h"

UNIT_TEST(Exception, ThrowFromErrno) {
    // throwFromErrno should give the path, then EACCES described as permission denied.
    ScopedRollback<int> rollback(&errno, EACCES);
    EXPECT_THROW_MESSAGE(Exception::throwFromErrno("file.txt"), "file.txt: " + std::make_error_code(std::errc::permission_denied).message());
}

#ifdef _WINDOWS
UNIT_TEST(Exception, ThrowFromWindowsErrorCode) {
    // A Windows error code should give the path, then the system's message without the line break it ends with.
    std::string message;
    try {
        Exception::throwFromErrorCode(std::error_code(ERROR_FILE_NOT_FOUND, std::system_category()), "file.txt");
    } catch (const Exception &e) {
        message = e.what();
    }

    EXPECT_TRUE(message.starts_with("file.txt: "));
    ASSERT_GT(message.size(), std::string_view("file.txt: ").size());
    EXPECT_FALSE(std::string_view(" \t\r\n").contains(message.back()));
}
#endif
