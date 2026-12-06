#include "Blackbox.h"

#include <cassert>
#include <ctime>
#include <exception>
#include <string>
#include <string_view>

#include <fcntl.h> // NOLINT: not a C++ system header.
#ifdef _WINDOWS
#   include <io.h> // NOLINT: not a C++ system header.
#   include <process.h> // NOLINT: not a C++ system header.
#   include <sys/stat.h> // NOLINT: not a C++ system header.
#else
#   include <unistd.h> // NOLINT: not a C++ system header.
#endif

#include "Library/BuildInfo/BuildInfo.h"
#include "Library/StackTrace/StackTraceOnCrash.h"

#include "Utility/String/Format.h"
#include "Utility/System/Fs.h"
#include "Utility/Exception.h"

// Not members, because the crash callback is a plain function pointer. Written by the constructor before any
// other thread is spawned, read-only after that.
static int crashLogFd = -1;
static CrashCallback chainedCallback = &printCrashChunk;

static void blackboxCrashCallback(std::string_view text, bool final) {
    // File first. The callback chained to may never return from the final chunk (a crash dialog, a console
    // wait), or may die trying to show it, and the trace has to be on disk by then.
    if (crashLogFd >= 0)
        writeCrashChunk(crashLogFd, text);
    chainedCallback(text, final);
}

static std::string localTimestamp() {
    return fmt::format("{:%Y-%m-%dT%H:%M:%S}", fmt::localtime(std::time(nullptr)));
}

Blackbox::Blackbox(PathView path, CrashCallback callback) {
    assert(callback);

    static bool constructed = false;
    assert(!constructed); // The descriptor and the callback are process-wide, a second instance would fight the first over both.
    constructed = true;

    chainedCallback = callback; // Before registering, or a crash in between would go to the default printer instead.
    initStackTraceOnCrash(&blackboxCrashCallback);

    // A log that can't be rotated or opened is skipped, and the chained callback then handles a crash on its own.
    try {
        fs::mkdirs(path.parent());
        if (fs::stat(path).size > 1024 * 1024)
            fs::rename(path, Path(std::string(path.str()) + ".old")); // Replaces the previous .old.
    } catch (const Exception &) {}

    auto nativePath = path.native();
#ifdef _WINDOWS
    int fd = _wopen(nativePath.c_str(), _O_WRONLY | _O_APPEND | _O_CREAT | _O_BINARY | _O_NOINHERIT, _S_IREAD | _S_IWRITE);
    int pid = _getpid();
#else
    int fd = open(nativePath.c_str(), O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0644);
    int pid = getpid();
#endif
    if (fd < 0)
        return;
    crashLogFd = fd;

    writeCrashChunk(fd, fmt::format("--- started {} pid={} revision={} ---", localTimestamp(), pid, gitRevision()));
}

Blackbox::~Blackbox() {
    if (crashLogFd < 0)
        return;

    // Runs during unwinding too, and that's not a clean exit.
    const char *how = std::uncaught_exceptions() > 0 ? "exiting with exception" : "clean exit";
    try {
        writeCrashChunk(crashLogFd, fmt::format("--- {} {} ---", how, localTimestamp()));
    } catch (...) {
        // Formatting allocates, and a destructor is noexcept.
    }
}

bool Blackbox::isLogging() const {
    return crashLogFd >= 0;
}
