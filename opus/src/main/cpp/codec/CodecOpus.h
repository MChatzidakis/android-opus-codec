//
// Created by Loboda Alexey on 21.05.2020.
//

#ifndef OPUS_CODECOPUS_H
#define OPUS_CODECOPUS_H

#include <cstdint>
#include <vector>
#include <opus.h>

/**
 * One Opus encoder, i.e. one stream. init() is called exactly once on a freshly
 * constructed instance (see easyopus.cpp); to reconfigure, destroy and create another.
 */
class CodecOpusEncoder {

private:
    const char *TAG = "OpusEncoder";
    ::OpusEncoder *encoder = nullptr;
    int numChannels = 0;

public:
    /** Returns 0 on success, or a negative opus error code. */
    int init(int sampleRate, int numChannels, int application);

    int setBitrate(int bitrate);
    int setComplexity(int complexity);

    /**
     * @param pcm      interleaved 16-bit host-endian PCM
     * @param pcmBytes bytes readable at @p pcm; must cover frameSize * channels samples
     * @return the encoded Opus packet, or empty on error
     */
    std::vector<uint8_t> encode(const uint8_t *pcm, int pcmBytes, int frameSize);

    ~CodecOpusEncoder();
};

/**
 * One Opus decoder, i.e. one stream: it carries prediction and packet-loss-concealment
 * state, so packets must be fed in arrival order. Same init() contract as the encoder.
 */
class CodecOpusDecoder {

private:
    const char *TAG = "OpusDecoder";
    ::OpusDecoder *decoder = nullptr;
    int numChannels = 0;

public:
    /** Returns 0 on success, or a negative opus error code. */
    int init(int sampleRate, int numChannels);

    /**
     * @param packet    one Opus packet
     * @param length    bytes in @p packet
     * @param frameSize output capacity in samples per channel; must be at least as large
     *                  as the packet's frame, and is the full length generated when
     *                  @p fec requests concealment
     * @return interleaved 16-bit PCM, or empty on error
     */
    std::vector<int16_t> decode(const uint8_t *packet, int length, int frameSize, int fec);

    ~CodecOpusDecoder();
};

#endif //OPUS_CODECOPUS_H
