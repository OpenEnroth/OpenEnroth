#include "OpenALErrors.h"

#include <al.h> // NOLINT: not a C system header.

#include "Library/Logger/Logger.h"

static void logOpenALError(int code, const char *message, const char *functionName) {
    MM_ERROR("OpenAL error {:#x} in {}: {}", code, functionName, message ? message : "unknown error");
}

bool checkOpenALError(const char *functionName) {
    ALenum code = alGetError();
    if (code == AL_NO_ERROR)
        return true;

    logOpenALError(code, alGetString(code), functionName);
    return false;
}

bool checkOpenALDeviceError(ALCdevice *device, const char *functionName) {
    ALCenum code = alcGetError(device);
    if (code == ALC_NO_ERROR)
        return true;

    logOpenALError(code, alcGetString(device, code), functionName);
    return false;
}
