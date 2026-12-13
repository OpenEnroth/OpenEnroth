#include <cerrno>
#include <system_error>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Exception.h"

UNIT_TEST(Exception, ThrowFromErrno) {
    // throwFromErrno should describe EACCES as permission denied.
    errno = EACCES;
    EXPECT_THROW_MESSAGE(Exception::throwFromErrno("file.txt"), std::make_error_code(std::errc::permission_denied).message());
}
