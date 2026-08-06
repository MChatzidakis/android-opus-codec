//
// Created by Loboda Alexey on 21.05.2020.
//

#include <new>
#include <jni.h>
#include "codec/CodecOpus.h"
#include "utils/SamplesConverter.h"
#include "utils/logger.h"

static const char *TAG = "OpusCodec";

// Handles are opaque jlongs owned by the Kotlin OpusEncoder / OpusDecoder instance. The
// Kotlin side rejects a 0 handle (use after close()) while holding its read lock, so these
// functions are only ever reached with a live pointer and do not re-check it.
static CodecOpusEncoder *asEncoder(jlong handle) {
    return reinterpret_cast<CodecOpusEncoder *>(handle);
}

static CodecOpusDecoder *asDecoder(jlong handle) {
    return reinterpret_cast<CodecOpusDecoder *>(handle);
}

static jbyteArray toJavaBytes(JNIEnv *env, const std::vector<uint8_t> &data) {
    if (data.empty()) return nullptr;
    jbyteArray result = env->NewByteArray((jsize) data.size());
    if (!result) return nullptr;
    env->SetByteArrayRegion(result, 0, (jsize) data.size(),
                            reinterpret_cast<const jbyte *>(data.data()));
    return result;
}

static jshortArray toJavaShorts(JNIEnv *env, const std::vector<int16_t> &data) {
    if (data.empty()) return nullptr;
    jshortArray result = env->NewShortArray((jsize) data.size());
    if (!result) return nullptr;
    env->SetShortArrayRegion(result, 0, (jsize) data.size(),
                             reinterpret_cast<const jshort *>(data.data()));
    return result;
}

//
// OpusEncoder
//

extern "C"
JNIEXPORT jlong JNICALL
Java_com_theeasiestway_opus_OpusEncoder_nativeCreate(JNIEnv *env, jobject thiz, jint sample_rate, jint num_channels, jint application) {
    CodecOpusEncoder *codec = new(std::nothrow) CodecOpusEncoder();
    if (!codec) {
        LOGE(TAG, "[nativeCreate] couldn't allocate encoder wrapper");
        return 0L;
    }

    if (codec->init(sample_rate, num_channels, application) != 0) {
        delete codec;
        return 0L;   // init() has already logged the opus error
    }

    // Returns the handle, or 0 on failure. Never multiplex an error code by sign: on
    // arm64 the allocator hands out tagged pointers, so a valid pointer such as
    // 0xb4000075... is negative when read as a signed jlong.
    return reinterpret_cast<jlong>(codec);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_theeasiestway_opus_OpusEncoder_nativeDestroy(JNIEnv *env, jobject thiz, jlong handle) {
    delete asEncoder(handle);
}

extern "C"
JNIEXPORT jint JNICALL
Java_com_theeasiestway_opus_OpusEncoder_nativeSetBitrate(JNIEnv *env, jobject thiz, jlong handle, jint bitrate) {
    return asEncoder(handle)->setBitrate(bitrate);
}

extern "C"
JNIEXPORT jint JNICALL
Java_com_theeasiestway_opus_OpusEncoder_nativeSetComplexity(JNIEnv *env, jobject thiz, jlong handle, jint complexity) {
    return asEncoder(handle)->setComplexity(complexity);
}

extern "C"
JNIEXPORT jbyteArray JNICALL
Java_com_theeasiestway_opus_OpusEncoder_nativeEncodeBytes(JNIEnv *env, jobject thiz, jlong handle, jbyteArray pcm, jint frame_size) {
    jbyte *nativePcm = env->GetByteArrayElements(pcm, nullptr);
    if (!nativePcm) return nullptr;
    jint length = env->GetArrayLength(pcm);

    std::vector<uint8_t> packet =
            asEncoder(handle)->encode(reinterpret_cast<const uint8_t *>(nativePcm), length, frame_size);
    env->ReleaseByteArrayElements(pcm, nativePcm, JNI_ABORT);

    return toJavaBytes(env, packet);
}

extern "C"
JNIEXPORT jbyteArray JNICALL
Java_com_theeasiestway_opus_OpusEncoder_nativeEncodeShorts(JNIEnv *env, jobject thiz, jlong handle, jshortArray pcm, jint frame_size) {
    jshort *nativePcm = env->GetShortArrayElements(pcm, nullptr);
    if (!nativePcm) return nullptr;
    jint samples = env->GetArrayLength(pcm);

    // No conversion: samples are already in the host's 16-bit PCM layout, so the encoder
    // reads the same memory as a byte buffer twice as long.
    std::vector<uint8_t> packet =
            asEncoder(handle)->encode(reinterpret_cast<const uint8_t *>(nativePcm), samples * 2, frame_size);
    env->ReleaseShortArrayElements(pcm, nativePcm, JNI_ABORT);

    return toJavaBytes(env, packet);
}

//
// OpusDecoder
//

extern "C"
JNIEXPORT jlong JNICALL
Java_com_theeasiestway_opus_OpusDecoder_nativeCreate(JNIEnv *env, jobject thiz, jint sample_rate, jint num_channels) {
    CodecOpusDecoder *codec = new(std::nothrow) CodecOpusDecoder();
    if (!codec) {
        LOGE(TAG, "[nativeCreate] couldn't allocate decoder wrapper");
        return 0L;
    }

    if (codec->init(sample_rate, num_channels) != 0) {
        delete codec;
        return 0L;   // init() has already logged the opus error
    }

    // See the note on the encoder's nativeCreate: handle, or 0 -- never a signed error.
    return reinterpret_cast<jlong>(codec);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_theeasiestway_opus_OpusDecoder_nativeDestroy(JNIEnv *env, jobject thiz, jlong handle) {
    delete asDecoder(handle);
}

extern "C"
JNIEXPORT jshortArray JNICALL
Java_com_theeasiestway_opus_OpusDecoder_nativeDecodeToShorts(JNIEnv *env, jobject thiz, jlong handle, jbyteArray packet, jint frame_size, jint fec) {
    jbyte *nativePacket = env->GetByteArrayElements(packet, nullptr);
    if (!nativePacket) return nullptr;
    jint length = env->GetArrayLength(packet);

    std::vector<int16_t> pcm =
            asDecoder(handle)->decode(reinterpret_cast<const uint8_t *>(nativePacket), length, frame_size, fec);
    env->ReleaseByteArrayElements(packet, nativePacket, JNI_ABORT);

    return toJavaShorts(env, pcm);
}

extern "C"
JNIEXPORT jbyteArray JNICALL
Java_com_theeasiestway_opus_OpusDecoder_nativeDecodeToBytes(JNIEnv *env, jobject thiz, jlong handle, jbyteArray packet, jint frame_size, jint fec) {
    jbyte *nativePacket = env->GetByteArrayElements(packet, nullptr);
    if (!nativePacket) return nullptr;
    jint length = env->GetArrayLength(packet);

    std::vector<int16_t> pcm =
            asDecoder(handle)->decode(reinterpret_cast<const uint8_t *>(nativePacket), length, frame_size, fec);
    env->ReleaseByteArrayElements(packet, nativePacket, JNI_ABORT);

    return toJavaBytes(env, SamplesConverter::toBytes(pcm.data(), (int) pcm.size()));
}

//
// OpusPcm -- stateless PCM interop, no handle needed.
//

extern "C"
JNIEXPORT jshortArray JNICALL
Java_com_theeasiestway_opus_OpusPcm_toShorts(JNIEnv *env, jobject thiz, jbyteArray bytes) {
    jbyte *nativeBytes = env->GetByteArrayElements(bytes, nullptr);
    if (!nativeBytes) return nullptr;
    jint length = env->GetArrayLength(bytes);

    std::vector<int16_t> samples =
            SamplesConverter::toSamples(reinterpret_cast<const uint8_t *>(nativeBytes), length);
    env->ReleaseByteArrayElements(bytes, nativeBytes, JNI_ABORT);

    return toJavaShorts(env, samples);
}

extern "C"
JNIEXPORT jbyteArray JNICALL
Java_com_theeasiestway_opus_OpusPcm_toBytes(JNIEnv *env, jobject thiz, jshortArray shorts) {
    jshort *nativeShorts = env->GetShortArrayElements(shorts, nullptr);
    if (!nativeShorts) return nullptr;
    jint length = env->GetArrayLength(shorts);

    std::vector<uint8_t> bytes =
            SamplesConverter::toBytes(reinterpret_cast<const int16_t *>(nativeShorts), length);
    env->ReleaseShortArrayElements(shorts, nativeShorts, JNI_ABORT);

    return toJavaBytes(env, bytes);
}
