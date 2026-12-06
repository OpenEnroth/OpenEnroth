#pragma once

#include "Library/StackTrace/StackTraceOnCrash.h"

#include "Utility/System/Path.h"

/**
 * Crash log that outlives the process. Every crash chunk is appended to the file as it arrives, so that a
 * crash in a process with no console (a mac app bundle launched from finder, say) still leaves its trace
 * somewhere. A started line goes in at construction and an exit line at destruction, so a started line with
 * neither an exit line nor a trace after it reads as a death no handler sees, like a kill signal, Ctrl+C, a
 * closed console window, OOM or power loss.
 *
 * The file is written with raw writes to a descriptor that stays open for the life of the process.
 *
 * One per process, constructed on the main thread before any other thread is spawned.
 */
class Blackbox {
 public:
    /**
     * Opens the crash log, rotating it to `.old` first if it has grown past a megabyte, writes the started
     * line, and registers a crash callback that appends every chunk to the file before handing it on to
     * `callback`. When the file can't be opened, `callback` sees every chunk with nothing written to disk.
     *
     * @param path                      Path of the crash log, `crash.log` under the user path for the game.
     * @param callback                  Callback to hand each chunk on to once the file has it.
     */
    Blackbox(PathView path, CrashCallback callback);

    /**
     * Writes the exit line, a clean exit or an exit with an exception when the destructor runs during
     * unwinding. The file stays open and the callback stays registered, because static destructors can crash
     * too, and their trace then follows the exit line.
     */
    ~Blackbox();

    Blackbox(const Blackbox &) = delete; // The state is process-wide, so a copy's destructor would write a second exit line.
    Blackbox &operator=(const Blackbox &) = delete;

    /**
     * @return                          Whether the crash log is open. False means the file couldn't be opened
     *                                  and nothing is being logged.
     */
    bool isLogging() const;
};
