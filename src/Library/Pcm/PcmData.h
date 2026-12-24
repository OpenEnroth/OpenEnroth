#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>

#include "Utility/Memory/FreeDeleter.h"

#include "PcmEnums.h"

/**
 * Like `Image`, but for audio, and unlike `Image` doesn't lift the data type into a template parameter.
 */
class PcmData {
 public:
    PcmData() = default;
    PcmData(const PcmData &) = delete;
    PcmData(PcmData &&) = default;
    PcmData &operator=(const PcmData &) = delete;
    PcmData &operator=(PcmData &&) = default;

    /**
     * @param bitness                   Bits per sample.
     * @param channels                  Channel layout.
     * @param frequency                 Sample rate in Hz, must be positive.
     * @param samples                   Number of samples per channel.
     * @return                          PCM data with uninitialized contents, or an empty `PcmData` if `samples` is
     *                                  zero.
     */
    static PcmData uninitialized(PcmBitness bitness, PcmChannels channels, int frequency, int samples);

    /**
     * @param chunks                    PCM data to join, all of the same bitness, channels and frequency.
     * @return                          Contents of the chunks one after another, or an empty `PcmData` if there are
     *                                  none.
     */
    static PcmData concat(std::span<const PcmData> chunks);

    [[nodiscard]] PcmBitness bitness() const {
        return _bitness;
    }

    [[nodiscard]] PcmChannels channels() const {
        return _channels;
    }

    [[nodiscard]] int frequency() const {
        return _frequency;
    }

    /**
     * @return                          Number of samples per channel.
     */
    [[nodiscard]] int samples() const {
        return _samples;
    }

    [[nodiscard]] std::span<uint8_t> data() {
        return {static_cast<uint8_t *>(_data.get()), calculateSize(_bitness, _channels, _samples)};
    }

    [[nodiscard]] std::span<const uint8_t> data() const {
        return const_cast<PcmData &>(*this).data();
    }

    explicit operator bool() const {
        return static_cast<bool>(_data);
    }

 private:
    static size_t calculateSize(PcmBitness bitness, PcmChannels channels, int samples) {
        return std::to_underlying(bitness) / 8 * std::to_underlying(channels) * samples;
    }

 private:
    PcmBitness _bitness = PCM_8BIT;
    PcmChannels _channels = PCM_MONO;
    int _frequency = 0;
    int _samples = 0;
    std::unique_ptr<void, FreeDeleter> _data;
};
