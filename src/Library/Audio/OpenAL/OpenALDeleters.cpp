#include "OpenALDeleters.h"

#include "OpenALErrors.h"

void OpenALDeviceDeleter::operator()(ALCdevice *device) const {
    if (alcCloseDevice(device) != ALC_TRUE)
        checkOpenALDeviceError(device, "alcCloseDevice");
}

void OpenALContextDeleter::operator()(ALCcontext *context) const {
    alcMakeContextCurrent(nullptr);
    alcDestroyContext(context);
    checkOpenALDeviceError(nullptr, "alcDestroyContext");
}
