#pragma once

#include <alc.h> // NOLINT: not a C system header.

struct OpenALDeviceDeleter {
    void operator()(ALCdevice *device) const;
};

/**
 * Leaves the process without a current OpenAL context.
 */
struct OpenALContextDeleter {
    void operator()(ALCcontext *context) const;
};
