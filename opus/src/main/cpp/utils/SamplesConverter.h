//
// Created by Loboda Alexey on 22.05.2020.
//

#ifndef OPUS_SAMPLESCONVERTER_H
#define OPUS_SAMPLESCONVERTER_H

#include <cstdint>
#include <vector>

/**
 * Converts 16-bit PCM between an array of samples and its little-endian byte layout.
 *
 * This is PCM interop only -- it must never be used on an encoded Opus packet, which is a
 * byte string of arbitrary length and has no representation as 16-bit samples.
 */
class SamplesConverter {

public:
    /** @param count number of samples readable at @p samples. */
    static std::vector<uint8_t> toBytes(const int16_t *samples, int count);

    /** @param length bytes readable at @p bytes; a trailing odd byte is dropped. */
    static std::vector<int16_t> toSamples(const uint8_t *bytes, int length);
};

#endif //OPUS_SAMPLESCONVERTER_H
