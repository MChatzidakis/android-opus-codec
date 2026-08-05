//
// Created by Loboda Alexey on 21.05.2020.
//

#include "CodecOpus.h"
#include "../utils/SamplesConverter.h"
#include "../utils/logger.h"

// Largest packet a single Opus frame can produce.
static const int MAX_OPUS_PACKET_BYTES = 1276;

//
// Encoder
//

int CodecOpusEncoder::init(int sampleRate, int numChannels, int application) {

    if (numChannels != 1 && numChannels != 2) LOGE(TAG, "[encoderInit] numChannels is incorrect: %d - it must be either 1 or 2, otherwise the encoder may works incorrectly", numChannels);

    // Re-initialising the same instance would otherwise leak the previous encoder.
    if (encoder) {
        opus_encoder_destroy(encoder);
        encoder = nullptr;
    }

    int error = OPUS_OK;
    encoder = opus_encoder_create(sampleRate, numChannels, application, &error);

    if (!encoder || error != OPUS_OK) {
        LOGE(TAG, "[encoderInit] couldn't init encoder ret: %d; error: %s", error, opus_strerror(error));
        if (encoder) {
            opus_encoder_destroy(encoder);
            encoder = nullptr;
        }
        return error != OPUS_OK ? error : -1;
    }

    LOGD(TAG, "[encoderInit] encoder successfully initialized");
    return 0;
}

int CodecOpusEncoder::setBitrate(int bitrate) {
    return opus_encoder_ctl(encoder, OPUS_SET_BITRATE(bitrate));
}

int CodecOpusEncoder::setComplexity(int complexity) {
    return opus_encoder_ctl(encoder, OPUS_SET_COMPLEXITY(complexity));
}

std::vector<short> CodecOpusEncoder::encode(short *shorts, int length, int frameSize) {
    std::vector<uint8_t> bytes = SamplesConverter::convert(&shorts, length);
    std::vector<uint8_t> encoded = encode(bytes.data(), frameSize);
    uint8_t *data = encoded.data();
    return SamplesConverter::convert(&data, encoded.size());
}

std::vector<uint8_t> CodecOpusEncoder::encode(uint8_t *bytes, int frameSize) {
    std::vector<uint8_t> result;

    // Sized for the worst case; a fixed 1024 could return OPUS_BUFFER_TOO_SMALL for
    // large frames at high bitrates.
    std::vector<unsigned char> outBuffer((size_t) MAX_OPUS_PACKET_BYTES);

    int resultLength = opus_encode(encoder, (opus_int16 *) bytes, frameSize, outBuffer.data(), MAX_OPUS_PACKET_BYTES);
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

    if (channels != 1 && channels != 2) LOGE(TAG, "[decoderInit] numChannels is incorrect: %d - it must be either 1 or 2, otherwise the decoder may works incorrectly", channels);

    // Re-initialising the same instance would otherwise leak the previous decoder.
    if (decoder) {
        opus_decoder_destroy(decoder);
        decoder = nullptr;
    }
    numChannels = 0;

    int error = OPUS_OK;
    decoder = opus_decoder_create(sampleRate, channels, &error);

    if (!decoder || error != OPUS_OK) {
        LOGE(TAG, "[decoderInit] couldn't init decoder ret: %d; error: %s", error, opus_strerror(error));
        if (decoder) {
            opus_decoder_destroy(decoder);
            decoder = nullptr;
        }
        return error != OPUS_OK ? error : -1;
    }

    numChannels = channels;

    LOGD(TAG, "[decoderInit] decoder successfully initialized");
    return 0;
}

std::vector<short> CodecOpusDecoder::decode(short *shorts, int length, int frameSize, int fec) {
    std::vector<uint8_t> bytes = SamplesConverter::convert(&shorts, length);
    std::vector<uint8_t> decoded = decode(bytes.data(), bytes.size(), frameSize, fec);
    uint8_t *data = decoded.data();
    return SamplesConverter::convert(&data, decoded.size());
}

std::vector<uint8_t> CodecOpusDecoder::decode(uint8_t *bytes, int length, int frameSize, int fec) {
    std::vector<uint8_t> result;

    if (frameSize <= 0) {
        LOGE(TAG, "[decode] frameSize must be positive, got: %d", frameSize);
        return result;
    }

    int channels = numChannels > 0 ? numChannels : 1;

    // opus_decode may write up to frameSize * channels samples -- notably when fec is
    // set, where it generates a full frameSize of concealment audio. A fixed
    // 1024-sample buffer overflowed whenever frameSize * channels exceeded it.
    std::vector<opus_int16> outBuffer((size_t) frameSize * (size_t) channels);

    int resultLength = opus_decode(decoder, bytes, length, outBuffer.data(), frameSize, fec);
    if (resultLength <= 0) {
        if (resultLength < 0) LOGE(TAG, "[decode] error: %s", opus_strerror(resultLength));
        return result;
    }

    opus_int16 *out = outBuffer.data();
    return SamplesConverter::convert(&out, resultLength * channels);
}

CodecOpusDecoder::~CodecOpusDecoder() {
    if (decoder) opus_decoder_destroy(decoder);
    decoder = nullptr;
    numChannels = 0;
}
