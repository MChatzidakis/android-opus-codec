//
// Created by Loboda Alexey on 22.05.2020.
//

#include "SamplesConverter.h"

std::vector<uint8_t> SamplesConverter::toBytes(const int16_t *samples, int count) {
    std::vector<uint8_t> result;
    if (!samples || count <= 0) return result;

    result.reserve((size_t) count * 2);
    for (int i = 0; i < count; ++i) {
        result.push_back((uint8_t) (samples[i] & 0xFF));
        result.push_back((uint8_t) ((samples[i] >> 8) & 0xFF));
    }
    return result;
}

std::vector<int16_t> SamplesConverter::toSamples(const uint8_t *bytes, int length) {
    std::vector<int16_t> result;
    if (!bytes || length <= 0) return result;

    result.reserve((size_t) length / 2);
    // i + 1 < length, not i < length: each iteration reads two bytes, so an odd `length`
    // would read one byte past the end of the caller's buffer. The trailing byte of an
    // odd input cannot be represented as a sample and is dropped.
    for (int i = 0; i + 1 < length; i += 2) {
        result.push_back((int16_t) (bytes[i + 1] << 8 | bytes[i]));
    }
    return result;
}
