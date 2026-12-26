#pragma once

/**
 * Sample size. Values are in bits.
 */
enum class PcmBitness {
    PCM_8BIT = 8,
    PCM_16BIT = 16
};
using enum PcmBitness;

/**
 * Channel layout. Values are channel counts.
 */
enum class PcmChannels {
    PCM_MONO = 1,
    PCM_STEREO = 2,
    PCM_4CH = 4,
    PCM_51CH = 6,
    PCM_61CH = 7,
    PCM_71CH = 8
};
using enum PcmChannels;
