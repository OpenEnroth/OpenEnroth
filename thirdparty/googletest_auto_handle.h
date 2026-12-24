#pragma once

#include <windows.h>

namespace testing::internal {

/**
 * Owner of a Windows handle. Googletest's Windows death tests use this class, but googletest declares it only when it's
 * built thread-safe.
 */
class AutoHandle {
 public:
    AutoHandle() = default;
    explicit AutoHandle(HANDLE handle) : _handle(handle) {}
    ~AutoHandle() { Reset(); }

    AutoHandle(const AutoHandle &) = delete;
    AutoHandle &operator=(const AutoHandle &) = delete;

    HANDLE Get() const { return _handle; }

    void Reset(HANDLE handle = INVALID_HANDLE_VALUE) {
        if (_handle != nullptr && _handle != INVALID_HANDLE_VALUE)
            CloseHandle(_handle);
        _handle = handle;
    }

 private:
    HANDLE _handle = INVALID_HANDLE_VALUE;
};

} // namespace testing::internal
