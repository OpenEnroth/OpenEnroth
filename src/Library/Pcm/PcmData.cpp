#include "PcmData.h"

#include <cassert>
#include <cstdlib>
#include <cstring>

PcmData PcmData::uninitialized(PcmBitness bitness, PcmChannels channels, int frequency, int samples) {
    assert(frequency > 0);
    assert(samples >= 0);

    if (samples == 0)
        return {};

    PcmData result;
    result._bitness = bitness;
    result._channels = channels;
    result._frequency = frequency;
    result._samples = samples;
    result._data.reset(malloc(calculateSize(bitness, channels, samples)));
    return result;
}

PcmData PcmData::concat(std::span<const PcmData> chunks) {
    if (chunks.empty())
        return {};

    int samples = 0;
    for (const PcmData &chunk : chunks) {
        assert(chunk.bitness() == chunks[0].bitness());
        assert(chunk.channels() == chunks[0].channels());
        assert(chunk.frequency() == chunks[0].frequency());
        samples += chunk.samples();
    }

    PcmData result = uninitialized(chunks[0].bitness(), chunks[0].channels(), chunks[0].frequency(), samples);
    uint8_t *data = result.data().data();
    for (const PcmData &chunk : chunks) {
        memcpy(data, chunk.data().data(), chunk.data().size());
        data += chunk.data().size();
    }
    return result;
}
