//
// Created by Loboda Alexey on 21.05.2020.
//

#include "CodecOpus.h"
#include "../utils/logger.h"

// libopus's recommended upper bound for opus_encode's max_data_bytes.
//
// A *single* Opus frame is at most 1275 bytes, but the 40 ms and 60 ms frame sizes this
// API exposes (Constants.FrameSize) are emitted as multi-frame (code 3) packets, so a
// 1276-byte buffer would make libopus silently lower the bitrate to fit rather than
// honour OPUS_SET_BITRATE -- Constants.Bitrate.max() at _2880() would land around
// 170 kbps. opus_encode never writes more than it needs, so an oversized buffer costs
// only the transient allocation.
static const int MAX_OPUS_PACKET_BYTES = 4000;

//
// Encoder
//

int CodecOpusEncoder::init(int sampleRate, int numChannels, int application) {

    if (numChannels != 1 && numChannels != 2) LOGE(TAG, "[init] numChannels is incorrect: %d - it must be either 1 or 2, otherwise the encoder may works incorrectly", numChannels);

    int error = OPUS_OK;
    encoder = opus_encoder_create(sampleRate, numChannels, application, &error);

    if (!encoder || error != OPUS_OK) {
        LOGE(TAG, "[init] couldn't init encoder ret: %d; error: %s", error, opus_strerror(error));
        if (encoder) {
            opus_encoder_destroy(encoder);
            encoder = nullptr;
        }
        return error != OPUS_OK ? error : -1;
    }

    this->numChannels = numChannels;

    LOGD(TAG, "[init] encoder successfully initialized");
    return 0;
}

int CodecOpusEncoder::setBitrate(int bitrate) {
    return opus_encoder_ctl(encoder, OPUS_SET_BITRATE(bitrate));
}

int CodecOpusEncoder::setComplexity(int complexity) {
    return opus_encoder_ctl(encoder, OPUS_SET_COMPLEXITY(complexity));
}

std::vector<uint8_t> CodecOpusEncoder::encode(const uint8_t *pcm, int pcmBytes, int frameSize) {
    std::vector<uint8_t> result;

    if (frameSize <= 0) {
        LOGE(TAG, "[encode] frameSize must be positive, got: %d", frameSize);
        return result;
    }

    // opus_encode reads frameSize * channels samples of 2 bytes each from `pcm`,
    // regardless of how much the caller actually passed -- so a short input is a read
    // past the end of the caller's array, not a truncated packet.
    const long required = (long) frameSize * (long) numChannels * 2L;
    if ((long) pcmBytes < required) {
        LOGE(TAG, "[encode] input too short: %d bytes, need %ld for frameSize %d at %d channel(s)",
             pcmBytes, required, frameSize, numChannels);
        return result;
    }

    std::vector<uint8_t> outBuffer((size_t) MAX_OPUS_PACKET_BYTES);

    // Host-endian reinterpret, not a byte-order conversion: opus_int16 is the platform's
    // own 16-bit type and every Android ABI is little-endian, which is also the layout
    // AudioRecord/AudioTrack use for ENCODING_PCM_16BIT.
    int resultLength = opus_encode(encoder, reinterpret_cast<const opus_int16 *>(pcm), frameSize,
                                  outBuffer.data(), MAX_OPUS_PACKET_BYTES);
    if (resultLength <= 0) {
        if (resultLength < 0) LOGE(TAG, "[encode] error: %s", opus_strerror(resultLength));
        return result;
    }

    result.assign(outBuffer.begin(), outBuffer.begin() + resultLength);
    return result;
}

CodecOpusEncoder::~CodecOpusEncoder() {
    if (encoder) opus_encoder_destroy(encoder);
    encoder = nullptr;
}

//
// Decoder
//

int CodecOpusDecoder::init(int sampleRate, int channels) {

    if (channels != 1 && channels != 2) LOGE(TAG, "[init] numChannels is incorrect: %d - it must be either 1 or 2, otherwise the decoder may works incorrectly", channels);

    int error = OPUS_OK;
    decoder = opus_decoder_create(sampleRate, channels, &error);

    if (!decoder || error != OPUS_OK) {
        LOGE(TAG, "[init] couldn't init decoder ret: %d; error: %s", error, opus_strerror(error));
        if (decoder) {
            opus_decoder_destroy(decoder);
            decoder = nullptr;
        }
        return error != OPUS_OK ? error : -1;
    }

    numChannels = channels;

    LOGD(TAG, "[init] decoder successfully initialized");
    return 0;
}

std::vector<int16_t> CodecOpusDecoder::decode(const uint8_t *packet, int length, int frameSize, int fec) {
    std::vector<int16_t> result;

    if (frameSize <= 0) {
        LOGE(TAG, "[decode] frameSize must be positive, got: %d", frameSize);
        return result;
    }

    // opus_decode may write up to frameSize * channels samples -- notably when fec is
    // set, where it generates a full frameSize of concealment audio.
    result.resize((size_t) frameSize * (size_t) numChannels);

    int resultLength = opus_decode(decoder, packet, length,
                                   reinterpret_cast<opus_int16 *>(result.data()), frameSize, fec);
    if (resultLength <= 0) {
        if (resultLength < 0) LOGE(TAG, "[decode] error: %s", opus_strerror(resultLength));
        result.clear();
        return result;
    }

    // opus_decode reports samples per channel; the buffer holds every channel interleaved.
    result.resize((size_t) resultLength * (size_t) numChannels);
    return result;
}

CodecOpusDecoder::~CodecOpusDecoder() {
    if (decoder) opus_decoder_destroy(decoder);
    decoder = nullptr;
}
