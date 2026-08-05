//
// Created by Loboda Alexey on 21.05.2020.
//

#include <string>
#include <new>
#include <jni.h>
#include "codec/CodecOpus.h"
#include "utils/SamplesConverter.h"
#include "utils/logger.h"

static const char *TAG = "CodecOpus";

static CodecOpusEncoder *asEncoder(jlong handle) {
    return reinterpret_cast<CodecOpusEncoder *>(handle);
}

static CodecOpusDecoder *asDecoder(jlong handle) {
    return reinterpret_cast<CodecOpusDecoder *>(handle);
}

// Mirrors the message the previous implementation logged, so existing log filters and
// troubleshooting notes still apply.
static void logNotInitialised(const char *methodName, bool isEncoder) {
    const char *typeName = isEncoder ? "encoder" : "decoder";
    LOGE(TAG, "[%s] %s wasn't initialized you must call %sInit() first", methodName, typeName, typeName);
}

//
// Encoding
//

extern "C"
JNIEXPORT jlong JNICALL
Java_com_theeasiestway_opus_Opus_nativeEncoderCreate(JNIEnv *env, jobject thiz, jint sample_rate, jint num_channels, jint application) {
    CodecOpusEncoder *codec = new(std::nothrow) CodecOpusEncoder();
    if (!codec) {
        LOGE(TAG, "[encoderInit] couldn't allocate encoder wrapper");
        return 0L;
    }

    if (codec->init(sample_rate, num_channels, application) != 0) {
        delete codec;
        return 0L;   // init() has already logged the opus error
    }

    return reinterpret_cast<jlong>(codec);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_theeasiestway_opus_Opus_nativeEncoderDestroy(JNIEnv *env, jobject thiz, jlong handle) {
    if (!handle) return;
    delete asEncoder(handle);
}

extern "C"
JNIEXPORT jint JNICALL
Java_com_theeasiestway_opus_Opus_nativeEncoderSetBitrate(JNIEnv *env, jobject thiz, jlong handle, jint bitrate) {
    if (!handle) {
        logNotInitialised("encoderSetBitrate", true);
        return -1;
    }
    return asEncoder(handle)->setBitrate(bitrate);
}

extern "C"
JNIEXPORT jint JNICALL
Java_com_theeasiestway_opus_Opus_nativeEncoderSetComplexity(JNIEnv *env, jobject thiz, jlong handle, jint complexity) {
    if (!handle) {
        logNotInitialised("encoderSetComplexity", true);
        return -1;
    }
    return asEncoder(handle)->setComplexity(complexity);
}

extern "C"
JNIEXPORT jbyteArray JNICALL
Java_com_theeasiestway_opus_Opus_nativeEncodeBytes(JNIEnv *env, jobject thiz, jlong handle, jbyteArray bytes, jint frame_size) {
    if (!handle) {
        logNotInitialised("encode", true);
        return nullptr;
    }

    jbyte *nativeBytes = env->GetByteArrayElements(bytes, 0);
    if (!nativeBytes) return nullptr;

    std::vector<uint8_t> encodedData = asEncoder(handle)->encode((uint8_t *) nativeBytes, frame_size);
    env->ReleaseByteArrayElements(bytes, nativeBytes, JNI_ABORT);

    int encodedSize = encodedData.size();
    if (encodedSize <= 0) return nullptr;

    jbyteArray result = env->NewByteArray(encodedSize);
    if (!result) return nullptr;
    env->SetByteArrayRegion(result, 0, encodedSize, (jbyte *) encodedData.data());

    return result;
}

extern "C"
JNIEXPORT jshortArray JNICALL
Java_com_theeasiestway_opus_Opus_nativeEncodeShorts(JNIEnv *env, jobject thiz, jlong handle, jshortArray shorts, jint frame_size) {
    if (!handle) {
        logNotInitialised("encode", true);
        return nullptr;
    }

    jshort *nativeShorts = env->GetShortArrayElements(shorts, 0);
    if (!nativeShorts) return nullptr;
    jint length = env->GetArrayLength(shorts);

    std::vector<short> encodedData = asEncoder(handle)->encode(nativeShorts, length, frame_size);
    env->ReleaseShortArrayElements(shorts, nativeShorts, JNI_ABORT);

    int encodedSize = encodedData.size();
    if (encodedSize <= 0) return nullptr;

    jshortArray result = env->NewShortArray(encodedSize);
    if (!result) return nullptr;
    env->SetShortArrayRegion(result, 0, encodedSize, encodedData.data());

    return result;
}

//
// Decoding
//

extern "C"
JNIEXPORT jlong JNICALL
Java_com_theeasiestway_opus_Opus_nativeDecoderCreate(JNIEnv *env, jobject thiz, jint sample_rate, jint num_channels) {
    CodecOpusDecoder *codec = new(std::nothrow) CodecOpusDecoder();
    if (!codec) {
        LOGE(TAG, "[decoderInit] couldn't allocate decoder wrapper");
        return 0L;
    }

    if (codec->init(sample_rate, num_channels) != 0) {
        delete codec;
        return 0L;   // init() has already logged the opus error
    }

    return reinterpret_cast<jlong>(codec);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_theeasiestway_opus_Opus_nativeDecoderDestroy(JNIEnv *env, jobject thiz, jlong handle) {
    if (!handle) return;
    delete asDecoder(handle);
}

extern "C"
JNIEXPORT jbyteArray JNICALL
Java_com_theeasiestway_opus_Opus_nativeDecodeBytes(JNIEnv *env, jobject thiz, jlong handle, jbyteArray bytes, jint frame_size, jint fec) {
    if (!handle) {
        logNotInitialised("decode", false);
        return nullptr;
    }

    jbyte *nativeBytes = env->GetByteArrayElements(bytes, 0);
    if (!nativeBytes) return nullptr;
    jint length = env->GetArrayLength(bytes);

    std::vector<uint8_t> decodedData = asDecoder(handle)->decode((uint8_t *) nativeBytes, length, frame_size, fec);
    env->ReleaseByteArrayElements(bytes, nativeBytes, JNI_ABORT);

    int decodedSize = decodedData.size();
    if (decodedSize <= 0) return nullptr;

    jbyteArray result = env->NewByteArray(decodedSize);
    if (!result) return nullptr;
    env->SetByteArrayRegion(result, 0, decodedSize, (jbyte *) decodedData.data());

    return result;
}

extern "C"
JNIEXPORT jshortArray JNICALL
Java_com_theeasiestway_opus_Opus_nativeDecodeShorts(JNIEnv *env, jobject thiz, jlong handle, jshortArray shorts, jint frame_size, jint fec) {
    if (!handle) {
        logNotInitialised("decode", false);
        return nullptr;
    }

    jshort *nativeShorts = env->GetShortArrayElements(shorts, 0);
    if (!nativeShorts) return nullptr;
    jint length = env->GetArrayLength(shorts);

    std::vector<short> decodedData = asDecoder(handle)->decode(nativeShorts, length, frame_size, fec);
    env->ReleaseShortArrayElements(shorts, nativeShorts, JNI_ABORT);

    int decodedSize = decodedData.size();
    if (decodedSize <= 0) return nullptr;

    jshortArray result = env->NewShortArray(decodedSize);
    if (!result) return nullptr;
    env->SetShortArrayRegion(result, 0, decodedSize, decodedData.data());

    return result;
}

//
// Utils -- stateless, no handle needed.
//

extern "C"
JNIEXPORT jshortArray JNICALL
Java_com_theeasiestway_opus_Opus_convert___3B(JNIEnv *env, jobject thiz, jbyteArray bytes) {
    uint8_t *nativeBytes = (uint8_t *) env->GetByteArrayElements(bytes, 0);
    if (!nativeBytes) return nullptr;
    jint length = env->GetArrayLength(bytes);

    std::vector<short> shorts = SamplesConverter::convert(&nativeBytes, length);
    env->ReleaseByteArrayElements(bytes, (jbyte *) nativeBytes, JNI_ABORT);

    int size = shorts.size();
    if (!size) return nullptr;

    jshortArray result = env->NewShortArray(size);
    if (!result) return nullptr;
    env->SetShortArrayRegion(result, 0, size, shorts.data());

    return result;
}

extern "C"
JNIEXPORT jbyteArray JNICALL
Java_com_theeasiestway_opus_Opus_convert___3S(JNIEnv *env, jobject thiz, jshortArray shorts) {
    short *nativeShorts = env->GetShortArrayElements(shorts, 0);
    if (!nativeShorts) return nullptr;
    jint length = env->GetArrayLength(shorts);

    std::vector<uint8_t> bytes = SamplesConverter::convert(&nativeShorts, length);
    env->ReleaseShortArrayElements(shorts, nativeShorts, JNI_ABORT);

    int size = bytes.size();
    if (!size) return nullptr;

    jbyteArray result = env->NewByteArray(size);
    if (!result) return nullptr;
    env->SetByteArrayRegion(result, 0, size, (jbyte *) bytes.data());

    return result;
}
