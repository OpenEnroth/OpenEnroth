#pragma once

#include <memory>
#include <span>

#include <alc.h> // NOLINT: not a C system header.

#include "Library/Audio/Interface/AudioContext.h"

#include "OpenALDeleters.h"

class OpenALSharedState;

/**
 * Audio context that plays through OpenAL Soft. OpenAL's current context is global to the process, so only one of these
 * can exist at a time.
 *
 * @see https://www.openal.org/documentation/OpenAL_Programmers_Guide.pdf
 */
class OpenALContext : public AudioContext {
 public:
    explicit OpenALContext(std::unique_ptr<OpenALSharedState> state);
    virtual ~OpenALContext();

    /**
     * @param device                    Open OpenAL device.
     * @param attributes                Context attributes for `alcCreateContext`, zero-terminated.
     * @return                          New context on `device`, or `nullptr` on error.
     */
    static std::unique_ptr<OpenALContext> create(std::unique_ptr<ALCdevice, OpenALDeviceDeleter> device,
                                                 std::span<const ALCint> attributes);

    virtual Vec3f listenerPosition() const override;
    virtual void setListenerPosition(Vec3f position) override;

    virtual Vec3f listenerForward() const override;
    virtual Vec3f listenerUp() const override;
    virtual void setListenerOrientation(Vec3f forward, Vec3f up) override;

    virtual std::shared_ptr<AudioBuffer> createBuffer(const PcmData &pcm) override;
    virtual std::unique_ptr<AudioSource> createSource() override;

 private:
    std::unique_ptr<OpenALSharedState> _state;
};
