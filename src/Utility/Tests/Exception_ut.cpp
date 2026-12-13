#include <cerrno>
#include <system_error>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Exception.h"
#include "Utility/ScopedRollback.h"

UNIT_TEST(Exception, ThrowFromErrno) {
    // throwFromErrno should give the path, then EACCES described as permission denied.
    ScopedRollback<int> rollback(&errno, EACCES);
    EXPECT_THROW_MESSAGE(Exception::throwFromErrno("file.txt"), "file.txt: " + std::make_error_code(std::errc::permission_denied).message());
}
