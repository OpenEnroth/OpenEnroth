#include "PathResolver.h"

#include <span>
#include <string>
#include <utility>
#include <vector>

#include "Library/Logger/Logger.h"
#include "Library/Environment/Interface/Environment.h"
#include "Library/FileSystem/Native/NativeFileSystem.h"
#include "Library/FileSystem/Lowercase/LowercaseFileSystem.h"

#include "Utility/System/Fs.h"

static const std::vector<std::string_view> globalValidateList = {
    {"anims/magic7.vid"},
    {"anims/might7.vid"},
    {"data/bitmaps.lod"},
//    {"data/d3dbitmap.hwl"}, // We're not using HWL textures, so these are not required.
//    {"data/d3dsprite.hwl"},
    {"data/events.lod"},
    {"data/games.lod"},
    {"data/icons.lod"},
    {"data/sprites.lod"},
    {"sounds/audio.snd"}
};

static constexpr const char *mm6RegistryKeys[] = {
    "HKEY_LOCAL_MACHINE/SOFTWARE/GOG.com/Games/1207661253/PATH",
    "HKEY_LOCAL_MACHINE/SOFTWARE/GOG.com/GOGMM6/PATH",
    "HKEY_LOCAL_MACHINE/SOFTWARE/New World Computing/Might and Magic\xC2\xAE VI/1.0/AppPath", // \xC2\xAE is (R) in utf-8.
    "HKEY_LOCAL_MACHINE/SOFTWARE/WOW6432Node/GOG.com/Games/1207661253/PATH",
    "HKEY_LOCAL_MACHINE/SOFTWARE/WOW6432Node/GOG.com/GOGMM6/PATH",
    "HKEY_LOCAL_MACHINE/SOFTWARE/WOW6432Node/New World Computing/Might and Magic\xC2\xAE VI/1.0/AppPath",
};

static constexpr const char *mm7RegistryKeys[] = {
    "HKEY_LOCAL_MACHINE/SOFTWARE/GOG.com/Games/1207658916/Path",
    "HKEY_LOCAL_MACHINE/SOFTWARE/GOG.com/GOGMM7/PATH",
    "HKEY_LOCAL_MACHINE/SOFTWARE/New World Computing/Might and Magic VII/1.0/AppPath",
    "HKEY_LOCAL_MACHINE/SOFTWARE/WOW6432Node/GOG.com/Games/1207658916/Path",
    "HKEY_LOCAL_MACHINE/SOFTWARE/WOW6432Node/GOG.com/GOGMM7/PATH",
    "HKEY_LOCAL_MACHINE/SOFTWARE/WOW6432Node/New World Computing/Might and Magic VII/1.0/AppPath",
};

static constexpr const char *mm8RegistryKeys[] = {
    "HKEY_LOCAL_MACHINE/SOFTWARE/GOG.com/GOGMM8/PATH",
    "HKEY_LOCAL_MACHINE/SOFTWARE/New World Computing/Might and Magic Day of the Destroyer/1.0/AppPath",
    "HKEY_LOCAL_MACHINE/SOFTWARE/WOW6432Node/GOG.com/GOGMM8/PATH",
    "HKEY_LOCAL_MACHINE/SOFTWARE/WOW6432Node/New World Computing/Might and Magic Day of the Destroyer/1.0/AppPath",
};

static std::vector<Path> resolvePaths(Environment *environment, const char *overrideEnvKey, std::span<const char *const> registryKeys) {
    // If we have a path override then it'll be the only path we'll check.
    std::string envPath = environment->getenv(overrideEnvKey);
    if (!envPath.empty()) {
        MM_INFO("Path override provided, '{}={}'.", overrideEnvKey, envPath);
        return {Path(std::move(envPath))};
    }

    std::vector<Path> result;

    // Otherwise we check PWD first, but not on Android, where the game data goes into app storage and never into the
    // working directory.
#ifndef __ANDROID__
    result.push_back(fs::cwd());
#endif

    // Then we check paths from registry on Windows,...
    for (const char *registryKey : registryKeys) {
        std::string registryPath = environment->queryRegistry(registryKey);
        if (!registryPath.empty())
            result.push_back(Path(std::move(registryPath)));
    }

#ifdef __ANDROID__
    // ...Android storage paths on Android,...
    std::string externalPath = environment->path(PATH_ANDROID_STORAGE_EXTERNAL);
    if (!externalPath.empty())
        result.push_back(Path(std::move(externalPath)));
    std::string internalPath = environment->path(PATH_ANDROID_STORAGE_INTERNAL);
    if (!internalPath.empty())
        result.push_back(Path(std::move(internalPath)));
#endif

#ifdef __APPLE__
    // ...or Library/Application Support in home on macOS.
    std::string home = environment->path(PATH_HOME);
    if (!home.empty())
        result.push_back(Path(std::move(home)) / "Library/Application Support/OpenEnroth");
#endif

    return result;
}

std::vector<Path> resolveMm6Paths(Environment *environment) {
    return resolvePaths(environment, mm6PathOverrideKey, mm6RegistryKeys);
}

std::vector<Path> resolveMm7Paths(Environment *environment) {
    return resolvePaths(environment, mm7PathOverrideKey, mm7RegistryKeys);
}

std::vector<Path> resolveMm8Paths(Environment *environment) {
    return resolvePaths(environment, mm8PathOverrideKey, mm8RegistryKeys);
}

bool validateMm7Path(PathView dataPath, std::string *missingFile) {
    NativeFileSystem dirFs(dataPath);
    LowercaseFileSystem lowerFs(&dirFs);

    for (std::string_view entry : globalValidateList) {
        if (!lowerFs.exists(entry)) {
            *missingFile = entry;
            return false;
        }
    }

    return true;
}

Path resolveMm7UserPath(Environment *environment) {
#ifdef _WINDOWS
    std::string savedGames = environment->path(PATH_WINDOWS_SAVED_GAMES);
    if (savedGames.empty())
        return fs::cwd(); // Shouldn't really happen.
    return Path(std::move(savedGames)) / "OpenEnroth";
#elif __ANDROID__
    return Path(environment->path(PATH_ANDROID_STORAGE_INTERNAL)) / ".openenroth";
#else // Mac & linux
    return Path(environment->path(PATH_HOME)) / ".openenroth";
#endif
}
