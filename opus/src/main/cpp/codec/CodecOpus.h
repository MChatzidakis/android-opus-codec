//
// Created by Loboda Alexey on 21.05.2020.
//

#ifndef OPUS_CODECOPUS_H
#define OPUS_CODECOPUS_H

#include <cstdint>
#include <vector>
#include <opus.h>

class CodecOpusEncoder {

private:
    const char *TAG = "CodecOpus";
    OpusEncoder *encoder = nullptr;

public:
    /** Returns 0 on success, or a negative opus error code. */
    int init(int sampleRate, int numChannels, int application);

    int setBitrate(int bitrate);
    int setComplexity(int complexity);

    std::vector<uint8_t> encode(uint8_t *bytes, int frameSize);
    std::vector<short> encode(short *shorts, int length, int frameSize);

    ~CodecOpusEncoder();
};

class CodecOpusDecoder {

private:
    const char *TAG = "CodecOpus";
    OpusDecoder *decoder = nullptr;
    int numChannels = 0;

public:
    /** Returns 0 on success, or a negative opus error code. */
    int init(int sampleRate, int numChannels);

    std::vector<uint8_t> decode(uint8_t *bytes, int length, int frameSize, int fec);
    std::vector<short> decode(short *shorts, int length, int frameSize, int fec);

    ~CodecOpusDecoder();
};

#endif //OPUS_CODECOPUS_H
