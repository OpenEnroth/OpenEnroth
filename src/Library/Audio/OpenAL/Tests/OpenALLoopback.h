#pragma once

#include <al.h> // NOLINT: not a C system header.
#include <alc.h> // NOLINT: not a C system header.
#include <alext.h> // NOLINT: not a C system header.

#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "Library/Audio/OpenAL/OpenALContext.h"

class OpenALLoopback {
 public:
    static constexpr int FREQUENCY = 48000;

    OpenALLoopback() {
        // OpenAL Soft's loopback device has no sound card behind it, and plays only as much as it's told to render.
        auto openDevice = reinterpret_cast<LPALCLOOPBACKOPENDEVICESOFT>(alcGetProcAddress(nullptr, "alcLoopbackOpenDeviceSOFT"));
        _render = reinterpret_cast<LPALCRENDERSAMPLESSOFT>(alcGetProcAddress(nullptr, "alcRenderSamplesSOFT"));
        std::unique_ptr<ALCdevice, OpenALDeviceDeleter> device(openDevice(nullptr));
        _device = device.get();
        _context = OpenALContext::create(std::move(device), std::array<ALCint, 9> {
            ALC_FORMAT_CHANNELS_SOFT, ALC_STEREO_SOFT,
            ALC_FORMAT_TYPE_SOFT, ALC_SHORT_SOFT,
            ALC_FREQUENCY, FREQUENCY,
            ALC_HRTF_SOFT, ALC_FALSE,
            0
        });
    }

    AudioContext &context() {
        return *_context;
    }

    std::vector<int16_t> render(int ms) {
        // Returns interleaved stereo samples.
        int samples = ms * FREQUENCY / 1000;
        std::vector<int16_t> result(samples * 2);
        _render(_device, result.data(), samples);
        return result;
    }

 private:
    LPALCRENDERSAMPLESSOFT _render = nullptr;
    ALCdevice *_device = nullptr;
    std::unique_ptr<OpenALContext> _context;
};
