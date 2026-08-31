#include <cstdio>
#include <cassert>
#include <utility>
#include <ranges>
#include <vector>
#include <string>
#include <string_view>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <optional>

#ifdef _WINDOWS
#   include <conio.h> // NOLINT: not a C++ system header.
#   include <io.h> // NOLINT: not a C++ system header.
#elif defined(__APPLE__)
#   include <unistd.h> // NOLINT: not a C++ system header.
#   include <CoreFoundation/CoreFoundation.h> // NOLINT: not a C++ system header.
#endif

#include "Application/Startup/GameStarter.h"
#include "Application/Startup/PathResolver.h"

#include "Engine/Components/Control/EngineController.h"
#include "Engine/Components/Trace/EngineTraceSimplePlayer.h"
#include "Engine/Components/Trace/EngineTraceRecorder.h"
#include "Engine/Components/Trace/EngineTraceStateAccessor.h"
#include "Engine/Components/Trace/EngineTracePlayer.h"
#include "Engine/Engine.h"

#include "Core/Trace/EventTrace.h"

#include "Library/Blackbox/Blackbox.h"
#include "Library/Environment/Interface/Environment.h"
#include "Library/StackTrace/StackTraceOnCrash.h"
#include "Library/Platform/Application/PlatformApplication.h"

#include "Utility/Streams/FileOutputStream.h"
#include "Utility/String/Format.h"
#include "Utility/UnicodeCrt.h"
#include "Utility/String/Transformations.h"

#include "OpenEnrothOptions.h"

int runRetrace(const OpenEnrothOptions &options) {
    GameStarter starter(options);

    starter.runInstrumented([options, application = starter.application()] (EngineController *game) {
        EngineTraceSimplePlayer *player = application->component<EngineTraceSimplePlayer>();
        EngineTraceRecorder *recorder = application->component<EngineTraceRecorder>();

        for (const Path &tracePath : options.retrace.traces) {
            fmt::println(stderr, "Retracing '{}'...", tracePath);
            auto startTime = std::chrono::steady_clock::now();

            Path savePath = tracePath.withExtension(".mm7");
            Blob oldTraceBlob = Blob::fromFile(tracePath);
            Blob oldSaveBlob = Blob::fromFile(savePath);

            EventTrace oldTrace = EventTrace::fromJsonBlob(oldTraceBlob, application->window());

            EngineTraceStateAccessor::prepareForPlayback(engine->config.get(), oldTrace.header.config);
            recorder->startRecording(game, oldSaveBlob);
            engine->config->graphics.FPSLimit.setValue(0);
            player->playTrace(game, std::move(oldTrace.events), tracePath.displayString(), TRACE_PLAYBACK_SKIP_RANDOM_CHECKS | TRACE_PLAYBACK_SKIP_STATE_CHECKS);
            EngineTraceRecording recording = recorder->finishRecording(game);

            auto endTime = std::chrono::steady_clock::now();
            fmt::println(stderr, "Retraced in {}ms.", std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count());

            std::string oldTraceJson = EventTrace::normalizeJson(oldTraceBlob.str());
            std::string newTraceJson = EventTrace::normalizeJson(recording.trace.str());
            if (oldTraceJson != newTraceJson) {
                oldTraceBlob = Blob(); // Close old trace file
                FileOutputStream(tracePath).write(recording.trace);
            }
        }
    });

    return 0;
}

int runPlay(const OpenEnrothOptions &options) {
    GameStarter starter(options);

    starter.runInstrumented([options, application = starter.application()] (EngineController *game) {
        EngineTracePlayer *player = application->component<EngineTracePlayer>();

        for (const Path &tracePath : options.play.traces) {
            fmt::println(stderr, "Playing back '{}'...", tracePath);

            Path savePath = tracePath.withExtension(".mm7");

            EngineTraceRecording recording;
            recording.save = Blob::fromFile(savePath);
            recording.trace = Blob::fromFile(tracePath);

            player->playTrace(game, recording, TRACE_PLAYBACK_SKIP_RANDOM_CHECKS | TRACE_PLAYBACK_SKIP_STATE_CHECKS , [&] {
                int fps = options.play.speed * 1000 / engine->config->debug.TraceFrameTimeMs.value();
                engine->config->graphics.FPSLimit.setValue(std::max(1, fps));
            });
        }
    });

    return 0;
}

int runOpenEnroth(const OpenEnrothOptions &options) {
    GameStarter(options).run();
    return 0;
}

#ifdef _WINDOWS
static void waitForAnyKey() {
    // Raw write, stdio might be locked by the thread that was printing when it died. _getch takes the key as
    // it's pressed, getchar would wait for the enter after it.
    constexpr std::string_view prompt = "[Press any key to close this window]";
    _write(2, prompt.data(), static_cast<unsigned>(prompt.size()));
    _getch();
}
#elif defined(__APPLE__)
static const bool stderrIsTerminal = isatty(STDERR_FILENO); // A terminal user already sees the trace, and must not be blocked by a modal dialog.
static std::atomic<CFStringRef> crashDialogText = CFSTR("OpenEnroth has crashed."); // Replaced once the crash log path is known.

static void showCrashDialog() {
    if (stderrIsTerminal)
        return;

    // A bundle launched from finder has no console, stderr goes nowhere, so this points the user at the crash
    // log instead. The alert is rendered out of process by the system - no app object, no run loop, no main
    // thread, all of which a cocoa alert would want from a crashed worker thread. A zero timeout blocks until
    // the dialog is dismissed, and the re-raise that gets the system its own crash report happens after that.
    CFOptionFlags response;
    CFUserNotificationDisplayAlert(0, kCFUserNotificationStopAlertLevel, nullptr, nullptr, nullptr,
                                   CFSTR("OpenEnroth crashed"), crashDialogText.load(std::memory_order_relaxed),
                                   nullptr, nullptr, nullptr, &response);
}

static void pointCrashDialogAt(const NativePath &crashLogPath) {
    std::string text = fmt::format("OpenEnroth has crashed.\nA crash log was written to:\n{}", crashLogPath.displayString());
    crashDialogText.store(CFStringCreateWithCString(nullptr, text.c_str(), kCFStringEncodingUTF8), std::memory_order_relaxed); // Never released, it's for the crash.
}
#endif

static void appCrashCallback(std::string_view text, bool final) {
    printCrashChunk(text, final);
    if (!final)
        return;

    // Whatever makes the crash visible comes last, once every sink has the whole trace - a key wait holds the
    // console window open for good, and a dialog can fail in a broken process.
#ifdef _WINDOWS
    waitForAnyKey();
#elif defined(__APPLE__)
    showCrashDialog();
#endif
}

static NativePath crashLogPath(const OpenEnrothOptions &options) {
    NativePath userPath = options.userPath;
    if (userPath.isEmpty())
        userPath = resolveMm7UserPath(Environment::createStandardEnvironment().get()); // The same call GameStarter makes later, so both land in the same folder.
    return userPath / NativePath("crash.log");
}

int openEnrothMain(int argc, char **argv) {
    try {
        initStackTraceOnCrash(&appCrashCallback);
        UnicodeCrt _(argc, argv);
        OpenEnrothOptions options = OpenEnrothOptions::parse(argc, argv);
        if (options.helpPrinted)
            return 1;

        // Spans the whole run, so that the exit line goes in on every way out, exceptions included. The modes
        // that promise not to touch the disk - retrace, play - get none, and stderr is visible there anyway.
        std::optional<Blackbox> blackbox;
        if (!options.ramFsUserData) {
            NativePath path = crashLogPath(options);
            blackbox.emplace(path);
#ifdef __APPLE__
            pointCrashDialogAt(path);
#endif
        }

        switch (options.subcommand) {
        default: assert(false); [[fallthrough]];
        case OpenEnrothOptions::SUBCOMMAND_GAME: return runOpenEnroth(options);
        case OpenEnrothOptions::SUBCOMMAND_PLAY: return runPlay(options);
        case OpenEnrothOptions::SUBCOMMAND_RETRACE: return runRetrace(options);
        }
    } catch (const std::exception &e) {
        fmt::print(stderr, "{}\n", e.what());
        return 1;
    }
}

int platformMain(int argc, char **argv) {
    int result = openEnrothMain(argc, argv);

#ifdef _WINDOWS
    if (result != 0)
        waitForAnyKey();
#elif __ANDROID__
    // TODO: on android without this it won't close application properly until it finishes music track?!
    // Something is not closing and preventing proper teardown?
    exit(0);
#endif

    return result;
}
